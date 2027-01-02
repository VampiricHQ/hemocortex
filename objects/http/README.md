# Resumable local object HTTP adapter

`hc_object_http` exposes the [local object catalog](../README.md) to a trusted Blood application. It starts no listener, installs no routes in Studio and has no public storage endpoint. Use a private loopback listener and a dedicated database with its own private object directory.

## Mount explicitly

Bind `sql.Db`, `std.sys.Fs`, `std.sys.Clock` and an implementation of `hc_object_http.Application`. Then provide `hc_object_http.Adapter` as `http.App`. To share an existing router, call `hc_object_http.routes(mut router)?` and dispatch its matching route IDs 25001 through 25007 to `hc_object_http.handle(req)`.

The application must implement both operations.

* `authenticate(req)` verifies the expected Host, origin, session and request proof before returning the active project and owner as `hc_object_http.Subject`. Apply this gate to every operation, including discovery, status and reads. Deny with `sql.Error.NotFound`. Never infer the subject from the route, upload ID or object metadata.
* `access(tx, who)` rechecks membership and permissions in `sql.InTx(tx)` and supplies the dedicated storage root and current quota through `hc_objects.Access`. The returned project and owner must match the authenticated session. Finalization can invoke this more than once. Deny revoked membership with `NotFound`.

The host owns request rate limits, connection deadlines and session management. Set `http.Config.max_body` to 65,536, `max_head` to 8,192 and `max_headers` to 32. The router also limits each endpoint body. Allow storage time for a full-file verification during finalization. Each call uses synchronous embedded SQL and filesystem operations. Keep this adapter on a dedicated execution path if other handlers need low latency.

## Transfer one version

Use the path prefix `/hc/objects/{project}`. IDs are positive decimal integers. Send proof and authentication only through the application's protected headers. Use no query parameters. Each upload request other than discovery carries `Tus-Resumable: 1.0.0`.

| Method and suffix | Request | Success |
| --- | --- | --- |
| `OPTIONS /uploads` | Empty | 204 with version and size limits |
| `POST /uploads` | Empty with `Upload-Length` and lowercase hex `HC-SHA256` | 201 with a relative `Location` and zero offset |
| `HEAD /uploads/{upload}` | Empty | 200 with `Upload-Offset` and `Upload-Length` |
| `PATCH /uploads/{upload}` | `Upload-Offset`, `Content-Type: application/offset+octet-stream` and 1 through 65,536 raw bytes | 204 with the next acknowledged offset |
| `POST /uploads/{upload}/finish` | Empty | 200 with a JSON `hc_objects.Original` receipt |
| `DELETE /uploads/{upload}` | Empty | 204 after abandoning an unpublished stage |
| `GET /versions/{id}/{version}` | Empty with one inclusive `Range: bytes=first-last` | 206 attachment with verified bytes and `Content-Range` |

The first POST reserves 1 through 67,108,864 bytes of project quota for a binary original. The upload expires after one hour. To append a new revision of an existing object include both `HC-Previous-ID` and `HC-Previous-Version` on that POST. Preserve the returned upload location. Creation allocates a new reservation each time. If a PATCH response is lost, issue HEAD and continue at the acknowledged offset. If a finish response is lost, repeat finish with the same upload ID. A completed offset alone does not publish a version.

This is a restricted profile using [tus 1.0 offset and patch semantics](https://tus.io/protocols/resumable-upload). It requires an application digest on creation, explicit completion, fixed-length requests and the real HTTP methods. It rejects method overrides, duplicate headers, deferred lengths, upload metadata, checksum and concatenation extensions. Generic tus clients may require adaptation. This adapter does not advertise unrestricted tus compatibility.

The read endpoint requires one [byte range](https://www.rfc-editor.org/rfc/rfc9110.html#section-14.4) entirely inside the immutable version, with explicit endpoints and at most 65,536 bytes. Use the receipt's size for the last segment. `hc_objects.segment` returns both the checked data and total size from a single authorized snapshot. `hc_objects.progress` does the same for acknowledged and declared sizes. Responses are private and marked no-store. An object ID grants no parent-row access.

## Retry and recovery

A rejected session or proof yields 403. Missing or inaccessible uploads and versions both yield 404. Malformed requests yield 400, incompatible protocol versions 412, oversized requests 413, incorrect PATCH media types 415 and unsupported ranges 416. On 409, check the offset, quota and version before retrying. On 410, cancel the expired stage and restart. On 422, stop using the affected data and investigate the digest or stored bytes. During a storage outage, retain the upload location and retry status or finalization after recovery.

Cancellation releases an unfinished reservation. If a client never returns, the authenticated host can [review expired uploads](../README.md#review-expired-uploads) after a grace period. The [cleanup test](expiry_tests.blood) verifies that revoked membership blocks cancellation and that the prior published download remains readable. The HTTP routes expose no bulk cleanup action. All committed revisions remain pinned. Use the [external object recovery process](../README.md#back-up-and-restore) alongside the SQL backup.

From the workspace root run `blood test --frozen --engine native objects/http/`. The HTTP/1.1 tests exercise the real parser and router with temporary private storage. The [loopback test](loopback_tests.blood) also uses a live local listener on an ephemeral port. The test gate is fictional and must never be used to authenticate an application.
