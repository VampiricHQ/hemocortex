# Committing a batch of pages

The [page journal](../engine/wal.blood) is an experimental storage API for [S02](../roadmap/02-storage.md#s02-make-one-multi-page-transaction-durable) and [checkpoint generations](format.md#checkpoint-generations). The SQL library, server and example apps still use [the logical journal](format.md).

## Try the recovery example

Use Blood 0.0.24 and a new directory name. Each invocation opens a fresh handle and exits.

```sh
mkdir -p tmp
blood build hc_example.main --release -o tmp/hc_example
tmp/hc_example --create-pages tmp/first-pair 42
tmp/hc_example --read-pages tmp/first-pair 42
tmp/hc_example --checkpoint-pages tmp/first-pair 42
tmp/hc_example --reply-pages tmp/first-pair 42
tmp/hc_example --reply-pages tmp/first-pair 42
tmp/hc_example --checkpoint-pages tmp/first-pair 42
tmp/hc_example --read-pages tmp/first-pair 42
```

Creation puts Mira’s like on page 1. The initial read returns `sequence=1 likes=1 matches=0`. The reply adds Sol’s like on page 2 and the match on page 3 in one commit. The reply, retry and final read each return `sequence=2 likes=2 matches=1`. The [example](../examples/main.blood) checks the individual records on every read. Use this fixed identity and sequence convention only in the isolated example.

## Publication

The exclusive owner creates an empty `log.hcw`, syncs the file and its directory, and durably publishes an empty `commit.hch`. Opening an existing journal requires the lock, data file, log and boundary. A batch holds private copies of 1 to 64 distinct pages. Dropping it aborts the work. It must include the new root, which can reuse an existing page number. No write replaces a committed page in place.

1. Validate the batch, assign the next sequence and encode all replacement pages.
2. Append the frame at the committed end and sync the log with stable durability.
3. Write the next boundary to a temporary file. Sync the file, rename it atomically and sync the directory.
4. Publish the new in-memory page offsets and root, then return success.

An invalid batch leaves the previous state usable. Any write or flush error after publication begins blocks reads and writes on the handle. The outcome may be unknown. Close it and reopen the same directory with the expected identity. Check the application record before deciding whether to retry.

## Frame layout

Integers are unsigned little-endian values. The [batch codec](../engine/batch.blood) validates the header before using the declared size. A frame occupies 4,168 to 262,216 bytes. The maximum log length is 1 TiB.

| Offset | Bytes | Value |
| ---: | ---: | --- |
| 0 | 8 | ASCII `HCXBATCH` |
| 8 | 8 | Database identity |
| 16 | 8 | Base generation, starting at 1 |
| 24 | 8 | Sequence starting at 1 |
| 32 | 8 | New root page number |
| 40 | 4 | Previous frame checksum or zero for the first |
| 44 | 4 | Page count N |
| 48 | 4 | Complete size including trailer |
| 52 | 4 | CRC32C of the first 52 bytes |
| 56 | 4,096 × N | Complete numbered page images |
| 56 + 4,096 × N | 4 | ASCII `CMIT` |
| 60 + 4,096 × N | 8 | Sequence repeated |
| 68 + 4,096 × N | 4 | Frame CRC32C |

Compute the frame CRC32C over the first 52 header bytes, the first 4,092 bytes of each page in order and the first 12 trailer bytes. Check the header and each page CRC32C separately. An early version included those checksums in the input. Two different histories ending with the same page then produced identical boundaries. The [regression test](../engine/wal_tests.blood) varies an earlier page and verifies that copying the other history’s boundary fails.

## Recovery

The initial 56-byte boundary holds ASCII `HCXTIP01`, five 64-bit fields for identity, base generation, committed end, sequence and root, the final 32-bit frame checksum and a CRC32C over the first 52 bytes. The empty boundary uses zero for the last four fields before the CRC. [Manifest version 2](format.md#manifest-version-2) also records the baseline for replay after the first checkpoint.

Validate the boundary, then walk every committed frame in order and reconstruct the latest offset of each numbered page. Require the exact expected identity, generation, sequence and previous checksum. The final computed position, sequence, root and checksum must match the boundary. Preserve the files on a validation error. Once validation succeeds, discard any unpublished suffix and sync the truncation. A complete frame beyond the boundary is still unpublished.

This design checks accidental damage. Restoring a consistent older copy of every file can also roll back its boundary. Keep the directory private. Recovery validates the complete checkpoint and traverses its committed suffix. A bounded page cache and integration with the SQL catalog remain open.

## Evidence

Run `BLOOD_NO_VERDICT_CACHE=1 blood test --engine native -k S02` in the repository root.

- [Frame tests](../engine/batch_tests.blood) use independently assembled bytes and checksums. They cover malformed metadata, duplicate pages and the maximum batch.
- [Recovery tests](../engine/wal_crash_tests.blood) cover 8,264 distinct short lengths of a published two-page transaction and all 8,265 possible lengths of its unpublished append, including zero and the complete frame. Each case reopens twice. A simulated crash sweep checks old and new contents and acknowledgement survival.
- [File tests](../engine/wal_tests.blood) remove, reorder and damage committed frames and transplant records across stores. A refused open must preserve the evidence.
- [I/O tests](../engine/wal_failure_tests.blood) check exhausted space, short writes and failed flushes through the final directory sync. The failed handle cannot publish another batch.

These experiments use native processes and a simulated filesystem. They provide no physical power-loss certification.
