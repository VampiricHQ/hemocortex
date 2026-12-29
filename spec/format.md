# HCX journal format 1

A database consists of a local journal and a sibling file with the suffix `.head`. Keep them together. A process opens the journal for reading and writing and takes a nonblocking exclusive advisory lock for the lifetime of the provider. Never rename, copy over or unlink either file while open. Creation syncs the header, its parent directory and an initial boundary. An existing empty or unrecognized journal, or a missing boundary, is an error.

All integers use little-endian byte order. The first 16 bytes are the ASCII string `HEMOCORTEX`, a zero byte, version byte 1, then `WAL` followed by LF. Each subsequent frame contains one transaction. The maximum payload size is 16 MiB.

| Offset | Length in bytes | Field |
| --- | ---: | --- |
| 0 | 4 | Magic `HCX1` |
| 4 | 8 | Sequence number starting at 1 |
| 12 | 8 | Payload length N |
| 20 | 4 | Previous payload CRC32C, or zero for the first frame |
| 24 | 4 | Payload CRC32C |
| 28 | 4 | CRC32C over the first 28 bytes |
| 32 | N | Concatenated logical mutations |
| 32 + N | 4 | Commit marker `DONE` |
| 36 + N | 8 | Sequence repeated |
| 44 + N | 4 | Payload CRC32C repeated |

Each mutation starts with kind 1 for execution or 2 for a returning write, a length-prefixed UTF-8 statement, then a 16-bit parameter count. Value tags 0, 1 and 2 represent null, false and true. Tags 3 and 4 carry 64-bit signed integers and IEEE 754 doubles. Tags 5 and 6 carry UTF-8 text and raw bytes. All string and byte lengths are unsigned 32-bit byte counts.

The 32-byte boundary contains the ASCII magic `HCXHEAD1`, the 64-bit committed end offset, the 64-bit sequence, the final 32-bit payload checksum, then a CRC32C over its first 28 bytes. The empty position is (16, 0, 0). The owner syncs the complete frame, writes and syncs a replacement boundary, atomically renames it and syncs its parent before acknowledging. An error during publication requires closing, reopening and reconciling by application identity.

Recovery validates every frame up to the committed offset, checks the resulting position against the boundary, then truncates and syncs any extra bytes. A torn uncommitted append may contain arbitrary bytes. Damage within the committed prefix stops recovery. The checks cover accidental damage. They cannot detect a deliberate change or replacement of both files with an older pair. Only use trusted database files on a filesystem that honors file locks, atomic rename and sync.

This first format logs deterministic mutations with bound values. Replay depends on the engine version. The page images, checkpoints and bounded page cache in the roadmap are future work. Keep the entire journal and reopen with the same build.

## Experimental page store

[S01](../roadmap/02-storage.md#s01-open-a-versioned-store-with-one-file-owner) introduces a separate directory format for the [page journal](wal.md). The running SQL engine continues to use the two files described above. Never point a page experiment at an existing database or reuse its files for SQL.

`PageFile.create(path, identity)` reserves a new directory with mode 0700 before the umask. The caller supplies a unique nonzero 64-bit identity and retains it outside the store. The owner creates `owner.lock` exclusively, takes a nonblocking exclusive lock on that descriptor and retains it until the data file closes. The lock file holds the eight ASCII bytes `HCXLOCK1` and the little-endian identity. It is never replaced. The owner writes `data.hcp` with a single page numbered zero in generation one, syncs both files, then syncs the directory and its parent. Only then does creation succeed.

`PageFile.open(path, identity)` requires both files. It takes the same lock before reading and compares both identities with the expected value. An unknown version, wrong generation, extra data, truncated file, bad padding or checksum fails closed. The implementation refuses short reads and writes. It repeats the syncs after full validation in case a previous creation failed on a flush. Failure can leave an incomplete directory for inspection. Opening never recreates either file. Use trusted parent directories on a local filesystem and never move or unlink any part of an open store.

### Page layout

Each page occupies 4,096 bytes. Numbers are unsigned and little-endian. Page numbers range from zero through 268,435,455, for a maximum addressable file of 1 TiB. Check the number before multiplying by 4,096. The base file currently holds only the initial header. Replacement pages live in the [page journal](wal.md).

| Offset | Bytes | Meaning |
| ---: | ---: | --- |
| 0 | 8 | ASCII magic and version `HCXPAGE1` |
| 8 | 8 | Database identity |
| 16 | 8 | Page number |
| 24 | 8 | Nonzero generation |
| 32 | 4 | Payload length, zero on page zero |
| 36 | 4 | Page size, exactly 4,096 |
| 40 | 4,052 | Payload followed by zero padding |
| 4,092 | 4 | CRC32C of bytes 0 through 4,091 including padding |

### Exercise ownership

Build `hc_example.main` as in the [quick start](../README.md#try-a-transaction). Choose an unused directory name for each run. The second command prints `READY` and holds the lock for up to 60 seconds. A second owner fails while it is running.

```sh
tmp/hc_example --create-pages tmp/first-generation 42
tmp/hc_example --hold-pages tmp/first-generation 42
```

Run `blood test --engine native engine/page_tests.blood engine/file_tests.blood engine/page_process_tests.blood`. The tests check independent byte fixtures, a full page, invalid metadata with recomputed checksums, truncated files, failed writes and syncs, simulated interruptions during creation and a live process killed while holding the lock.

## Checkpoint generations

The [page journal](wal.md) starts in generation one with an empty header in `data.hcp` and a log in `log.hcw`. The header and `owner.lock` remain in place throughout the store’s lifetime. The first [checkpoint](../engine/checkpoint.blood) writes a sorted page image in `base-b.hcp` and opens a new empty `log-b.hcw`. Later checkpoints alternate between that pair and `base-a.hcp` plus `log.hcw`.

The owner selects the last committed sequence, root, checksum and end offset. It streams the previous image in page-number order, merging the newest image of every changed page. Each number occurs once. All allocated page numbers remain live until a future allocator supports freeing pages. Sparse addresses take only one slot per actual page. The first page is the header, followed by complete 4 KiB pages in ascending order. The engine syncs the image and checks its length, checksums, ordering and root before syncing the new log and its directory.

The [manifest](../engine/manifest.blood) is the only authority for selecting a generation. Publication replaces `commit.hch` by atomic rename after a stable sync, then syncs its parent. An ambiguous publication error requires closing and reopening. A partial or newer-looking file never substitutes for an invalid active image.

### Manifest version 2

The first checkpoint replaces the 56-byte generation-one boundary with a 96-byte record. All numbers use little-endian byte order.

| Offset | Bytes | Meaning |
| ---: | ---: | --- |
| 0 | 8 | ASCII `HCXTIP02` |
| 8 | 8 | Store identity |
| 16 | 8 | Active generation |
| 24 | 8 | Committed end in the active log |
| 32 | 8 | Last committed sequence |
| 40 | 8 | Last committed root |
| 48 | 4 | Last committed frame checksum |
| 52 | 4 | Checksum of the frame that ended the preceding log |
| 56 | 8 | Sequence included in the checkpoint |
| 64 | 8 | Root included in the checkpoint |
| 72 | 8 | Exact byte boundary in the preceding log |
| 80 | 8 | Number of data pages, excluding the header |
| 88 | 4 | CRC32C of the first 4,092 bytes of each image page, including the header, in file order |
| 92 | 4 | CRC32C of bytes 0 through 91 of this manifest |

On reopen, [replay](../engine/replay.blood) validates the selected image and starts the active log at byte zero using the checkpoint’s sequence, root and preceding checksum. Validation must reproduce every current boundary field. Only then may recovery discard an unpublished suffix and collect the other file pair. Interrupted cleanup is safe to repeat. The next write continues the same sequence.

### Memory and reader lifetime

The suffix directory stores up to 4,096 distinct page offsets. A write that might exceed this bound checkpoints first. A legacy experimental log that already exceeds the limit returns `Busy` during open. The checkpoint streams page contents and sorts at most 4,096 keys. The single owner serializes publication and checkpoint building. An empty suffix needs no work. Base lookups use binary search on disk.

`pin()` registers a reader or backup with the current root and a bounded copy of the suffix directory. Use `pinned_root` and `read_pinned` on that same open owner, then `release` the token. A reader can span writes and one checkpoint. The engine retains the old files while anyone needs them. A checkpoint that would reuse them returns `Busy`. Each owner supports 32 pins. Closing the owner ends all reads. No external process may read or copy live storage files independently.

The [checkpoint tests](../engine/checkpoint_tests.blood) exercise sparse addresses, old readers, multiple generations and automatic compaction at 4,096 pages. The [failure tests](../engine/checkpoint_crash_tests.blood) verified 784 simulated recoveries across 24 mutation points, including interrupted cleanup and repeated open. A separate full-disk case failed after two pages of the new image, preserved the previous image and suffix, then succeeded after space was restored.
