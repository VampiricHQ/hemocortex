# Private image renditions

A story can reuse one immutable portrait for a square thumbnail and a wide hero. Each placement has its own key, crop, focal point, alt text and caption. The host can supply credit and regional overrides. Editing the portrait's placement leaves the original available to other uses.

This API works with the existing inline PNG catalog. It installs no tables and changes no stored placement or rich document format. A host supplies its own authenticated request boundary, editorial storage, private cache and worker transport.

## Host flow

1. Bind `hc_assets.Host` to the authenticated session and `hc_assets.ImageHost` to the trusted editorial store. Use `hc_assets.DefaultImages` for the stored placement alone. A rich field also needs `hc_assets.RichHost`.
2. Construct an `hc_assets.ImageRequest` with the parent `target`, placement `key`, `recipe` and optional `locale`. Call `hc_assets.image_input(request)` for an ordinary field or `hc_assets.rich_image_input(request)` for an inline image. This read checks the current row, every sibling placement and its exact version in one snapshot. A rich read also checks the canonical document and every linked row. The result supplies a private task and plan without fetching original bytes.
3. Look in the database's private cache under `input.task.cache_key`. On a miss, repeat the lookup with `include_original` set to `true`. This verifies the actual bytes against catalog metadata and digest. Use the second task and its matching bytes together. The key can change between reads.
4. Pass only the task and verified PNG bytes to the trusted worker. In a separate worker process call `hc_image_worker.render(task, bytes)`. Store the returned `hc_schema.ImageResult` under its own key. A worker error yields no response. A retry can reuse the same verified inputs.
5. For both hits and misses call `hc_assets.deliver_image(request, result)` or `hc_assets.deliver_rich_image(request, result)`. These recheck the current session, permissions, placement, editorial data and cache identity. Only return the resulting `ImageResponse` for that request. It includes the resolved plan, an RGBA color placeholder and PNG bytes. Look up each named size separately and use the actual output dimensions in the rendered page.

The host code for an ordinary cache miss can obtain the worker inputs as follows.

```blood
let request = hc_assets.ImageRequest {
    target: hc_assets.Target { table: "stories", row: 4, field: "gallery" },
    key: "mobile", recipe: .Thumbnail, locale: "fr-CA"
}
let input = hc_assets.image_input(request, true)?
let original = input.bytes ?? fail sql.Error.Decode
```

The worker receives `input.task` and `original`. The task has a strict JSON representation. Send the original as a separate bounded byte string. The worker package has no runtime database, clock, network or filesystem dependency. Its image codec comes from the pinned Blood `image` package. The native [integration test](worker/png_tests.blood) runs both sides in one process for reproducibility.

Keep the cache, queue and result envelopes private and authenticated. Use a separate cache namespace for each database and installation. A task key covers the owner audience, project, owner, row identity and revision, field, ordinary or rich path, placement key, immutable asset version, original SHA-256, requested and resolved locale, resolved text, crop, focal point and full versioned transform. Replacing one use does not advance a sibling's pinned asset version. A row edit invalidates all keys for that row.

A key or digest grants no access. The PNG checksum and structural checks catch damage but cannot authenticate a worker. Accept results only from trusted infrastructure. Never accept user-supplied results or serve cached bytes, original bytes, placeholders or text directly by key. Keep external responses private and prevent shared or persistent client caching when revocation matters. Reauthorization applies at the next delivery snapshot. It cannot retract bytes already sent.

## Editorial rules

`ImageHost.styles(tx, who, target, key, asset)` returns `hc_schema.ImageStyles`. Fetch values in `sql.InTx(tx)` for that exact project, owner, parent, placement and asset version. The host owns edit permissions and the storage and backup of these additional values.

* Supply a base credit and up to eight unique `ImageLocale` records. Each can override alt text, decorative status, caption, credit, crop and focal point. Absent fields inherit the base placement or credit.
* The empty request locale selects the base. Use a two- or three-letter lowercase ASCII language with an optional uppercase two-letter region. For `fr-CA`, try `fr-CA`, then `fr`, then the base. Only one variant is applied to the base. The plan reports the requested tag and the matched tag, which is empty on base fallback.
* The resolved image requires nonempty alt text or an explicit decorative flag. Required-alt fields disallow decorative images. When switching a labeled image to decorative, explicitly clear alt text. Bound alt text to 512 bytes, caption to 1,024 and credit to 256. Treat all three as plain text and escape them for the destination.
* Crop and focal coordinates use integer ten-thousandths of the original. A translation can narrow a placement crop. The focal point must fall inside the resolved crop, including its edges.

## Version 1 recipes

| Recipe | Exact aspect | Maximum output |
| --- | --- | --- |
| `.Thumbnail` | 1 to 1 | 128 × 128 |
| `.Card` | 3 to 2 | 480 × 320 |
| `.Hero` | 16 to 9 | 640 × 360 |

`hc_schema.image_transform` rounds crop boundaries inward to whole pixels. It chooses the largest exact-aspect window inside that region, centers on the focal point or region midpoint, clamps to the crop and rounds ties toward the lower coordinate. It never enlarges. The source must fit at least one exact ratio unit. `hc_schema.image_plan` combines that transform with a validated placement, authorized metadata and editorial overrides.

The worker recomputes the transform, checks the source digest and decoded dimensions, crops before resampling and encodes a lossless PNG. The placeholder is the opacity-weighted mean of the output RGB bytes with mean alpha. Fully transparent pixels have zero RGB. The ordinary catalog accepts only 8-bit, non-interlaced grayscale or RGB PNGs with optional alpha and no ancillary chunks. Images with orientation, GPS, profile or animation chunks must be normalized before ingestion. This path cannot rotate arbitrary uploads. It emits no location metadata.

Originals are bounded to 32,768 bytes, 4,096 pixels per axis and 262,144 total pixels. Returned PNGs are bounded to 1,100,000 bytes. No external object store, arbitrary width, quality parameter, public URL, CDN cache, background queue, Studio editor or HTTP route is included.

## Failures and verification

The planner and worker report `hc_schema.ImageProblem` for unsupported inputs, bounds, invalid placements or locales, insufficient crop size, integrity failures and codec errors. The host maps invalid plans to `sql.Error.Usage`. Denied and missing placements should both yield `NotFound`. A stale result yields `Transaction` and requires a fresh lookup. Corrupt bytes or a damaged result yield `Decode`. Propagate operational errors and never serve a previous result after a failed check.

Run from the workspace root with Blood 0.0.24.

```sh
blood test --frozen --engine native schema/renditions_tests.blood assets/renditions_tests.blood assets/worker/
```

The tests cover two crops of one portrait, exact decoded pixels, changed placement while processing, deterministic retry, prior versions, alt and locale rules, transparent color removal, damaged cache entries and revoked ordinary and rich access.
