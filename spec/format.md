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

[S01](../roadmap/02-storage.md#s01-open-a-versioned-store-with-one-file-owner) introduces a separate directory format for the upcoming page journal. The running SQL engine continues to use the two files described above. Never point a page experiment at an existing database or reuse its files for SQL.

`PageFile.create(path, identity)` reserves a new directory with mode 0700 before the umask. The caller supplies a unique nonzero 64-bit identity and retains it outside the store. The owner creates `owner.lock` exclusively, takes a nonblocking exclusive lock on that descriptor and retains it until the data file closes. The lock file holds the eight ASCII bytes `HCXLOCK1` and the little-endian identity. It is never replaced. The owner writes `data.hcp` with a single page numbered zero in generation one, syncs both files, then syncs the directory and its parent. Only then does creation succeed.

`PageFile.open(path, identity)` requires both files. It takes the same lock before reading and compares both identities with the expected value. An unknown version, wrong generation, extra data, truncated file, bad padding or checksum fails closed. The implementation refuses short reads and writes. It repeats the syncs after full validation in case a previous creation failed on a flush. Failure can leave an incomplete directory for inspection. Opening never recreates either file. Use trusted parent directories on a local filesystem and never move or unlink any part of an open store.

### Page layout

Each page occupies 4,096 bytes. Numbers are unsigned and little-endian. Page numbers range from zero through 268,435,455, for a maximum addressable file of 1 TiB. Check the number before multiplying by 4,096. The first implementation accepts only the initial header on disk. The codec also tests future data pages independently.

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
