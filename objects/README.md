# Resumable local objects

`hc_objects` is a Blood 0.0.24 library for an embedded Hemocortex journal. It stores immutable, owner-private files outside SQL. The database holds project and owner IDs, upload offsets, reservations, exact versions, sizes, SHA-256 digests and block checksums. File bytes travel between the application and a dedicated directory.

## Set up a host

Add `Dep { name: "hc_objects", caps: [.Clock, .Fs] }` to the host package. Review [the catalog](catalog.blood) and call `sql.exec_script(hc_objects.SCHEMA)?` once on a fresh database. The library performs no migrations.

Give **each** database a new, empty directory with an absolute path, mode 0700 and stable, trusted parents. Keep it separate from the journal, backups, other databases and restored copies. The host must be the only writer. Store files are private, regular, single-link files with mode 0600. Use encrypted storage if the live originals require encryption at rest.

Bind `hc_objects.Host` to the authenticated session. Its `access(tx)` returns the trusted root, current project, owner and project-wide quota in bytes. Use `sql.InTx(tx)` for membership checks in that snapshot. Return `sql.Error.NotFound` for revoked access. Never take those values from the upload body. The [Local layer](objects.blood) is suitable when the host has already established this authority for one operation.

Use the top-level embedded database for upload operations. Each call owns its transaction. Do not wrap file mutations in a larger SQL transaction or use another connection to write the same files. SQL rollback cannot undo a filesystem operation. Keep direct catalog writes and operator APIs private.

## Upload and resume

The first adapter supports `application/octet-stream` from 1 byte through 64 MiB. Serve it as a download. It makes no inference about media safety. Use [inline assets](../assets/README.md) for small typed images and their placements. The two catalogs have independent identifiers.

```blood
namespace example

pub fn store_note() -> hc_objects.Original
    needs { sql.Db, hc_objects.Host, std.sys.Fs, std.sys.Clock } fails { sql.Error } {
    let bytes = b"Evening edition"
    let digest = std.enc.hex_32(std.crypto.sha256(bytes))
    let id = hc_objects.start(bytes.len().to_i64(), digest, "application/octet-stream", 3600)?
    let _ = hc_objects.append(id, 0, bytes)?
    hc_objects.finish(id)?
}
```

1. Supply the exact size, lowercase SHA-256 hex digest and lifetime in seconds from 1 through 86,400. Save the returned upload ID with its project. To create a new revision, supply `.Some(previous.object)` as the fifth argument to `start`. Only the current version can be replaced.
2. Send 1 through 65,536 bytes per `append(upload, offset, bytes)`. The result is the next offset. On an uncertain response, use `resume(upload)` and seek to that offset. SQL acknowledges a chunk only after a stable file sync and, for the first chunk, directory sync. A retry overwrites an unacknowledged tail. A short or missing acknowledged prefix blocks both resumption and further writes.
3. Call `finish(upload)` at the exact length. The library hashes the file in 64 KiB blocks, checks its digest, renames it privately, syncs the directory, rechecks the session and quota and commits the version. A failure before SQL commit may leave a sealed file. Retry the same upload ID. While the version remains published, a committed retry verifies the original and returns the same receipt, even after expiry or a subsequent version.
4. Use `read_range(receipt.object, offset, size)` for a positive, in-bounds range of up to 65,536 bytes. Every request checks the owner and validates the complete blocks it touches. A whole-object verification reads all blocks.

| Failure | Caller action |
| --- | --- |
| `NotFound` | Treat missing and inaccessible resources alike. |
| `Usage` | Check bounds, type, digest syntax and storage configuration. |
| `Transaction` | Check the acknowledged offset or refresh the version before starting another edit. |
| `Timeout` | Cancel the expired upload and start a new one. |
| `Constraint` | Check quota, catalog ownership of the directory and attempts to cancel a committed version. |
| `Decode` | Stop using the damaged content. For a wrong upload digest, cancel and start again. |
| `Connection` or `Busy` | Check storage and availability. Resume or retry the same operation after recovery. |

The quota reserves the declared size at start, including reservations by other owners. Committing converts it to a charge on that version. Replacements do not change prior charges. Expiration stops an unfinished upload but retains its reservation. The owner can call `cancel(upload)` to abandon an individual upload. Canceled IDs stay reserved. By default **all published versions stay pinned**, including unreferenced and superseded originals.

## Review expired uploads

Use [the cleanup API](expiry.blood) from a trusted host with the same authenticated `hc_objects.Host` as the uploader. For example, wait an extra hour after expiry and review up to 20 abandoned reservations.

```blood
let page = hc_objects.expired_uploads(3600, 20)?
```

The grace period can be 0 through 31,536,000 seconds. The limit can be 1 through 64. The result contains only this owner's expired, unfinished uploads in the current project, ordered by upload ID. Show `page.items` for review. The totals apply to that page. An empty page at one instant cannot establish that all other owners have released their reservations.

| Field | Interpretation |
| --- | --- |
| `reserved_bytes` | The full size charged to quota. A six-byte reservation with two bytes uploaded still occupies six bytes of quota. |
| `received` | Number of bytes acknowledged to the client. |
| `staged_bytes` | Observed file length. An interrupted request can leave bytes past the acknowledged offset. Disk allocation can differ from length. |
| `sealed` | Finalization renamed an unpublished file before its SQL transaction completed. |
| `missing` | The file is absent or shorter than the acknowledged prefix. Investigate before releasing this reservation. |

After the owner selects an entry, pass the original in-memory item to `hc_objects.expire_upload(item)?`. Keep the review on the host. The operation rechecks access, the grace deadline, reservation and directory and file identities under a writer transaction. It removes only the reviewed unpublished bytes, syncs the directory and tombstones the upload. It returns `true` when it cancels the upload and `false` if the cancellation already committed. Each item commits independently. When `page.more` is true, supply the last reviewed upload ID as an optional third argument to `expired_uploads`. This lets you page past missing stages without clearing them. Start each new sweep at zero to include earlier IDs that have since expired.

A failed file removal, directory sync or SQL commit can leave a reservation with no file. [Retry with a fresh review](expiry_fault_tests.blood) after investigating a changed file or failed commit. An upload completed in the meantime is protected. This procedure runs only when invoked by the host. It never expires committed versions or releases recovery pins. See [the HTTP example](http/expiry_tests.blood) for a membership revocation during review.

## Reference a file from a table

The host authorizes and edits its own rows. A composite foreign key rejects unfinished uploads, wrong owners and nonexistent revisions. For example, the [recovery test](recovery_tests.blood) keeps this table's revision unchanged until the application explicitly repoints it.

```sql
CREATE TABLE guide_files (
    project INTEGER NOT NULL, guide_id INTEGER NOT NULL, owner INTEGER NOT NULL,
    object_id INTEGER NOT NULL, revision INTEGER NOT NULL,
    PRIMARY KEY(project,guide_id),
    FOREIGN KEY(project,object_id,owner,revision)
        REFERENCES hc_object_versions(project,object_id,owner,revision)
)
```

After `finish`, authorize the guide and write its exact reference in an application transaction. Match the expected row revision before changing it. A failed attachment can leave a committed, billable original. Protect guide access separately on reads.

## Retire an unlinked version

For an application that needs to reclaim space, install `hc_objects.RETIREMENT_SCHEMA` once after `hc_objects.SCHEMA`. Preserve the ledger permanently. Protect **every use** with a restrictive foreign key like the one above, including drafts and revisions. A bare ID in JSON, an external branch or a URL cannot prevent removal. Keep the default policy if those uses are untracked.

1. In an authorized session, remove or repoint each application reference. Finish or cancel pending replacements. Retire older versions before the head to keep revision numbers increasing.
2. Call [`hc_objects.retire(object, grace_seconds)`](retirement.blood) while recording history. Supply 0 to 31,536,000 seconds. Save the returned upload ID. The transaction verifies the bytes and owner, logs the exact version and removes it from the published catalog. Existing foreign key references roll back the transaction. A cascading foreign key pointing at the versions table also blocks retirement, even when empty.
3. Access and new links stop immediately. Grace delays **physical removal** only. For a positive grace period the operator counts from the recorded publication rounded up to a whole UTC second, or the SQL timestamp if later. The original still counts against project quota. A retry with the same grace returns the saved ID. Keep the file in place for [encrypted capture and offline collection](../docs/operations.md#collect-one-retired-original).
4. After checking the operator's `collected` receipt, call `hc_objects.release_retired(upload)` as the owner. This verifies the delay, the missing stage and original, and the session before releasing the reservation. It returns `true` once, then `false`. The host must check the receipt separately. File absence on its own cannot prove a backup succeeded.

If several backup schedules protect this directory, [review all schedules together](../docs/operations.md#collect-an-original-across-schedules). Every schedule must verify the same retirement and a replacement that excludes the retired bytes. A cancelled schedule keeps its claim until the operator [verifies its successor and retires the schedule](../docs/operations.md#retire-a-cancelled-schedule).

Before a read-only branch depends on a shared original, [hold the exact snapshot](../docs/operations.md#hold-originals-for-a-branch). The [inventory tests](branch_tests.blood) use a restored SQL catalog to identify live versions even after retirement on the parent. Each hold lasts until a reviewed release. Only collection checks these holds. Enforce row access separately and keep branch writes isolated.

The [owner tests](retirement_tests.blood) cover stale grants, cross-project IDs, revision gaps and lost commit replies. The HTTP adapter does not grant collection authority.

## Back up and restore

**A database-only backup omits the external bytes.** Use a verified SQL snapshot and preserve the originals separately. The operator APIs take the SQL snapshot from the provided `sql.Db`. They return counts of versions visible at the selected point and withhold incomplete uploads.

- `verify_originals(root)` checks each version, its receipt and the complete file.
- `copy_originals(root, destination)` selects exactly the versions present in that snapshot and checks the durable copies. The destination must be new.
- `pack_originals(root, destination)` creates a private **plaintext** directory with `objects.bin`, `index.json` and `manifest.json`. Transport limits are 4,096 versions and 1 GiB of file content. An empty set still has an eight-byte payload marker. Use the [maintenance sealer](../tools/maintenance/history_originals.blood) for authentication, encryption and binding to the SQL history.
- `unpack_originals(source, destination)` requires the trusted SQL tip used to pack. It derives every ID, offset and filename from SQL, compares the exact index and manifest, and checks all restored bytes.
- For a history window use [`pack_history_originals` and `unpack_history_originals`](history_set.blood) with the verified archive and tip receipt. The private intermediate store includes versions retired since the base. Open the requested SQL snapshot and call `copy_originals` into a new directory to expose only its versions. Both transport limits apply to the combined set.
- On a **private writable restore**, call `cancel_incomplete()` before application traffic. It tombstones ordinary unfinished uploads across all projects and releases those reservations. It refuses a pending selective repair. Finish that repair or discard the isolated target first. This changes SQL, so keep the untouched recovery point for audit. Never use this operation on a live store.

Use only successful outputs. Failed attempts can leave a partial private directory. Never publish it or reuse it as a new destination.

## Recover a retired version under a new ID

Use the [selective recovery API](recover_retired.blood) with two isolated, verified recovery points. Keep both closed to application traffic. The earlier point supplies an authorized published original. The working point must contain the same project's matching retirement, owner, upload receipt and block map. Use separate private directories. A missing live file, unverified retirement or different owner stops the operation.

| When | Host action |
| --- | --- |
| Select | Bind the earlier database and authorized host. Call `recovery_source(object)` and keep its private descriptor in memory. `metadata()` gives the original identity, size, digest and type. |
| Review | In a working database transaction, authorize the current owner and call `recovery_id(tx, source)`. Review the fresh ID, version 1 and full extra charge. A pending retirement still consumes its old quota. |
| Reserve | After approval, begin an immediate transaction. Check the selection, target, permissions and application revisions again. Call `reserve_recovery(tx, source, id)` and commit the host's intent in that same transaction. |
| Publish | In a **second immediate transaction**, check that only the approved reservation has committed. Call `publish_recovery(tx, source, id)`, link the returned version and commit the business changes and final receipt. Propagate every error. |

The host controls both transactions. Never combine reservation and publication into one outer transaction. The reservation must survive a failed copy. The [example application](../examples/story_repair.blood) binds its approval to the destination journal, object directory, selection, current linked revision and proposed IDs. Its [intent](../examples/story_intent.blood) allows one extra journal commit for reservation. The [operator walkthrough](../docs/operations.md#repair-a-story-after-the-download-was-retired) shows the complete workflow.

After a restart, reopen the earlier point and reconstruct the descriptor. Keep the target private. Retry only the original approved intent or start over in a new isolated copy. The copier verifies a partial prefix against the source, handles a sealed file from a rolled-back publication and checks the complete digest before linking. A successful retry of the business operation should read the host's final receipt. The copier alone cannot establish that a story was repaired.

The unpublished reservation uses phase 0 and the maximum signed 64-bit expiry value. Ordinary upload, cancellation and restore cleanup calls cannot take it over. After publication the new version follows the normal read and replacement rules. The retired identity stays unavailable.

## Verification and limits

From the workspace root run `blood check objects/`, `blood lint objects/` and `blood test --engine native objects/`. The [restart test](restart_tests.blood) exits a child process with its journal open and resumes a 1,179,665-byte upload. The [transaction tests](upload_tests.blood) cut a reply before and after SQL commit. [Filesystem tests](fault_tests.blood) inject short writes and failed directory syncs. [Recovery tests](recovery_tests.blood) remove the live originals, restore two points and reject damaged transports.

This is a local library with an [optional HTTP adapter](http/README.md). Broader tus interoperability, S3-compatible storage, unattended cleanup, collection across multiple hosts and Studio integration remain separate work. The writer is held during finalization. The tests cover targeted failures and do not establish production throughput or an atomic commit across independent stores.
