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
