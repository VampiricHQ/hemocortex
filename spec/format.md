# HCX SQL journal formats 1 and 2

A database consists of a local journal and a sibling path with the suffix `.head`. Keep the pair together. The journal owner holds a nonblocking exclusive advisory lock on the journal for the lifetime of the provider. Close the owner before copying, renaming or replacing any part of a database.

| Journal version | Example journal | Committed boundary | Syncs per publication |
| --- | --- | --- | ---: |
| 1, existing databases | `demo.hcx` | 32-byte file `demo.hcx.head` | 3 |
| 2, new databases | `demo.hcx` | Directory `demo.hcx.head/` with one empty file named for the boundary | 2 |

The engine reads and writes version 1 in place. Opening an existing database never changes its format. A version 1 reader rejects a version 2 journal. Tools that move, back up or remove a closed database must handle the entire version 2 directory, including the empty file and its exact name. Keep other files out of that directory.

## Offline copy from version 1

Stop the owner and keep both parent directories under your control for the duration of the copy. Use a fresh destination name. Symbolic links and `..` path components are refused. From the checkout root run

```sh
blood run hc_example.main -- --copy-v1 existing.hcx upgraded
```

[`copy_v1`](../engine/copy_v1.blood) takes an exclusive lock on the read-only source. It replays the committed history, leaves any unpublished suffix on the original and creates `upgraded/database.hcx` in a private directory. It syncs and replays the new journal before creating its single checked marker. It then syncs the marker directory, destination and parent. The command returns success only after checking the new boundary.

After success, verify the copy before pointing the application at `upgraded/database.hcx`. Keep the original pair as a backup. A failed or interrupted attempt can leave a partial directory. Leave the application on the original and use a fresh destination for any retry.

## Journal frames

All integers use little-endian byte order. The first 16 bytes are the ASCII string `HEMOCORTEX`, a zero byte, version byte 1 or 2, then `WAL` followed by LF. Both versions use the same frame layout and `HCX1` frame magic. Each frame contains one transaction. The maximum payload size is 16 MiB.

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

## Committed boundary

| Offset | Length in bytes | Field |
| --- | ---: | --- |
| 0 | 8 | ASCII `HCXHEAD1` or `HCXHEAD2`, matching the journal version |
| 8 | 8 | Committed end offset in the journal |
| 16 | 8 | Last committed sequence |
| 24 | 4 | Last committed payload CRC32C |
| 28 | 4 | CRC32C over the first 28 bytes |

The empty position is (16, 0, 0). In version 1 the boundary is the complete content of the `.head` file. For each transaction the owner syncs the journal, writes and syncs a new boundary file, atomically renames the file over the old one and syncs its parent directory before acknowledging.

Version 2 encodes all 32 bytes as 64 lowercase hexadecimal characters in the name of a zero-length regular file. Creation syncs the journal header, creates a private `.head` directory and syncs the empty marker file once. It then syncs the directory and its parent. The marker file's contents stay empty for the lifetime of the database.

For each version 2 publication the [owner](../engine/format.blood) performs these operations in order.

1. Append the complete transaction frames in sequence and sync the journal with `Stable`.
2. Atomically rename the existing marker from the old boundary name to the new one within the same directory.
3. Sync the `.head` directory. Only then can the owner expose the result and acknowledge the commit.

A crash before the rename leaves the previous boundary in force. Between the rename and directory sync, either name can survive. The journal already contains all data for either outcome. A publication error stops further work on that owner. Close it, reopen and reconcile using an application identity before retrying. See the [native operation traces and simulated crash results](crash-evidence.md).

## Group commit

An embedded `sql.Db.run_batch(.Auto, ops)` or the journal server can share a publication across 2–8 independent, already available `.Exec` requests. No timer waits for more work. Each accepted statement keeps its own sequence, CRC chain, parameters and trailer. The marker advances directly from the old position to the end of the last frame. Existing readers can replay the file without a format change. Version 1 still syncs its replacement head before the rename.

The [engine](../engine/group.blood) holds the owner mutex. It stages the requests in order, so later requests see earlier changes to data, indexes and identity counters. It reverses those changes before any file I/O. After the last required sync succeeds it installs the staged edits in order and releases the results. Recovery can observe either the previous group boundary or the complete published group, including after a crash between two frames. A client may receive only some replies. Reconcile any missing replies by application identity.

Eligible requests include a single-row append on a populated indexed table, possibly with `DO NOTHING`, and a fixed-width update of one row found through a unique lookup. The update must leave unique keys, local foreign keys and identity columns alone. The total admission budget is 256 KiB, charging SQL bytes, framing and a conservative allowance per binding. Appends also charge column definitions, default values and check expression steps and literals before staging. The server independently caps queued wire frames at 256 KiB per group. A table whose row-width estimate exceeds 256 KiB also falls back. Any active transaction, an unsupported operation or a constraint failure during staging makes the group ineligible.

Only a decline before I/O permits ordinary serial execution. Embedded batches preserve successful statements before the first SQL error and skip the remainder. On the server each peer remains independent. A storage error during publication poisons the owner and all affected requests receive an uncertain outcome. There is no automatic replay. Use an explicit transaction when the application requires all statements to succeed together.

See [group tests](../engine/group_tests.blood), [simulated interruptions](../engine/group_crash_tests.blood) and [native process stops](../engine/journal_process_tests.blood).

## Optional local publication history

The [archived owner](../engine/archived.blood) records a separate history for a single open of a logical journal. Formats 1 and 2, their sync barriers and existing clients are unchanged. The [live copier](../engine/live_backup.blood) pins a complete position, borrows the descriptor for at most 64 KiB per read and releases the owner between reads. A monotonic deadline is checked between I/O operations. A blocked system call can exceed the deadline. Replaying the detached WAL requires normal catalog memory.

- `base/` contains a complete logical backup through the first observed position. Earlier frames have no recoverable timestamps.
- `point-N.json` records format 1, engine and journal versions, a physical database fingerprint, a fresh lineage and the last complete position of one publication. The position includes sequence, offset, chain checksum, observed UTC nanoseconds and a SHA-256 digest. The first point binds the full backup. Later points bind the preceding receipt and their own segment.
- `segment-N.wal` contains exactly the bytes between the preceding and current offsets. A single segment may contain every frame of one commit group. The owner syncs and checks the segment before writing and syncing its point. A receipt hashes the canonical point file, including its final newline. The operator keeps the latest trusted receipt separately.

The first time is sampled under exclusive ownership. Later times are sampled when the owner observes a durable publication, before the next operation. They describe observation order on the owner's clock. Equal times resolve to the last complete publication with that time. A clock reversal, failed archive or exhausted budget freezes coverage. A reporting failure can leave a complete segment beyond the latest externally saved receipt. Only the trusted receipt and its predecessors establish coverage. Never infer a new tip from leftover files.

The [reader](../engine/history_plan.blood) walks back to the base, checks lineage, monotone times and position continuity, then selects the last publication at or before the requested time within the recorded range. [Recovery](../engine/history_restore.blood) checks the copied WAL ranges, replays the chosen prefix, regenerates and verifies the catalog checkpoint, and publishes the new head last. A new owner starts a new chain. Follow the [operator procedure](../docs/operations.md#recover-a-live-journal-at-a-recorded-time) for limits.

### Explicit rotation

The [embedded recorder](../engine/history_rotation.blood) can rotate a healthy chain during one owner lifetime. The successor starts with a complete new base at the predecessor's exact final publication, including its original timestamp. Its lineage is the lowercase SHA-256 hex of the canonical JSON string array containing `hc-history-rotation-1`, the database ID, the previous lineage, the encoded previous terminal receipt and the encoded successor base manifest. The two encoded structures are string elements. The point and transport formats stay unchanged.

The owner checks both archives and compares each old journal range, frame boundary and terminal checksum to the new base. A failed rotation leaves the prior owner in place. Readers require independently trusted receipts for both chains. A request before the boundary uses the first chain. A tie selects the second, including later publications at that timestamp. Independent restarts and recorded gaps cannot establish this relationship.

The [numbered recorder](../server/README.md#roll-a-local-journal-history) repeats this transition at a configured point count. Slot N has an archive directory named `N` and a status document named `N.json` under a separate trusted parent. The server publishes each terminal receipt before announcing the next base. A stopped process cannot continue the chain using directory names alone.

The [protection ledger](../tools/maintenance/protection_plan.blood) stores the active anchor and at most 64 retained encrypted copies in publication order. With time retention, adjacent exports must either reproduce the preceding receipt within one lineage or prove an exact rotation across lineages. The scheduled cutoff uses the newest verified publication time. At a tie, selection prefers the last applicable export. The newest complete export within a lineage already covers earlier points in that lineage. Retirement keeps the newest requested count independently of this time rule. A numbered handoff saves each verified step before advancing the schedule once for the whole run.

### Portable history export

The [bundle codec](../engine/history_bundle.blood) collects the base checkpoint, complete journal through the trusted receipt and a canonical timeline of up to 4,096 points. The temporary plaintext files have fixed names `base.bin`, `journal.wal` and `timeline.json`. The timeline carries the original engine, format, lineage, base manifest and group boundaries. Rebuilding the original point records must reproduce the separately held final receipt. Unpacking verifies the checkpoint, journal ranges and replay before publishing a fresh chain.

The [maintenance export](../tools/maintenance/history_sealed.blood) uses the existing authenticated three-file envelope with a distinct history context. It places the encrypted bytes and the trusted receipt in separate directories. The [operator exercise](../docs/operations.md#encrypt-a-recovery-window) covers manual export and recovery. No live file or publication format changes.

### Retired originals

The [optional retirement ledger](../objects/retirement.blood) uses ordinary SQL. There is no journal format change. An originals-aware export [replays each commit after the base](../engine/history_retired.blood). Each inserted retirement must match an exact published row deleted later in that commit, including the owner, digest and block map. Unpaired changes, reused keys, cascading attachment deletes and edits to protected rows fail validation. The ledger persists across rotations and quota release.

The [originals bundle](../objects/bundle.blood) contains `objects.bin`, `index.json` and `manifest.json`. A one-point copy or window without new retirements uses the eight-byte marker `HCOBJS01` and manifest format 1. Live files appear in ascending project and upload order. When replay finds retirements, format 2 uses `HCOBJS02` and appends those files in commit order, breaking ties by ledger insertion order. The combined limit is 4,096 versions and 1 GiB of payload. The manifest byte count includes the marker.

The reader recomputes both JSON files from the trusted SQL tip and verified replay before extracting into private scratch. Older readers reject format 2. A point restore copies just the selected publication's live files. A later base already excludes prior retirements. Preserve the earlier encrypted pair and key to recover those bytes.

The [offline collector](../tools/maintenance/original_collect.blood) stores one private format 1 record in `hc-original-PROJECT-UPLOAD.json` under the schedule state. It binds the approval to the directories, journal identity, schedule, exact file and report. The operator records `review` before unlinking and `collected` after syncing the directory. A missing file can finish a recorded intent with the matching approval. Never copy these records into a new schedule.

### Schedule membership

The [original registry](../tools/maintenance/original_registry.blood) stores a canonical JSON record plus LF in `hc-original-schedules.json` and its domain-separated digest plus LF in `hc-original-schedules.head`. Format 1 tracks database, media directory and ordered schedule identities. Each schedule pins the enrollment prefix ending at its own identity. Format 2 preserves those prefixes and adds ordered retirement stamps with the departing identity and the digest of its [receipt](../tools/maintenance/schedule_receipts.blood). Subtract these identities from the enrollment list to obtain the live membership. Never reuse an identity. The bounds are 16 registered members at a time, 256 retirements and 64 KiB for the registry.

[Retirement](../docs/operations.md#retire-a-cancelled-schedule) publishes a private receipt in the media directory, then the updated index, matching head and acknowledgement in the cancelled ledger. The index commits the change. A mismatched head blocks collection until the corresponding interrupted operation is reconciled. The receipt binds the prior index, group, journal, cancelled ledger, reviewed inputs and up to 4,096 collected project and upload keys. The operator checks its digest before permitting future collection. Keep both registry files and every referenced receipt together. The head detects incomplete publication, but cannot distinguish a coordinated rollback from the authentic earlier state.

### Replica generations

The [replica manifest](../tools/maintenance/replica_manifest.blood) is canonical UTF-8 JSON ending in a single LF, bounded to 1 MiB. Its format 1 fields are `format`, `retained_seconds` (zero for count-only retention) and `copies` in publication order. Each of the 1–64 entries preserves the original encrypted file identifiers, digests, sizes, key alias, checks and observed history status. Only the destination alias changes. The generation directory name is the lowercase hexadecimal SHA-256 digest of the manifest including the LF. Keep the expected digest independently trusted. A name supplied with an untrusted file cannot establish its origin.

[Managed retention](../docs/operations.md#manage-replica-retention) uses format 2. The additional `publication` field follows `format` and contains a positive 64-bit number assigned by the registry. Successive registrations increase this number. A repeat of the current transfer keeps its number and generation. Returning to earlier retention settings after another transfer can reuse ciphertexts while producing a distinct generation. Format 1 has no publication number. The same recovery commands accept both formats. A format 2 restore still needs only the portable generation, vault files and keys.

The operator [copies encrypted files](../tools/maintenance/replica_files.blood) in 64 KiB chunks, syncs and checks the private staged bytes, publishes by exclusive hard link and verifies the final file and directory. An existing file must match exactly. [Replication](../tools/maintenance/protection_replica.blood) replays the retrieved history and checks any paired originals before publishing `hc-recovery.json` in the trusted generation directory. It never copies the scheduler configuration, source paths or secret key material. A generation does not confer scheduling or cleanup authority. The same ciphertext may be required by several generations.

### Managed replica registry

The operator binds two initially empty private directories to the approved schedule, primary vault, database and replica alias. `hc-replica-owner` on the mirror contains the binding digest and one LF. The separately trusted [registry](../tools/maintenance/replica_registry.blood) in `hc-replicas.json` is canonical JSON with one LF, bounded to 64 KiB. It records up to 256 active manifest digests in publication order. A saved `adding` digest allows the next transfer to finish registering a published manifest after a lost reply. A missing manifest never grants permission to remove unregistered files.

Each [retirement](../tools/maintenance/replica_retirement.blood) binds the ordered membership, storage binding, selected and replacement recovery intervals and shared and exclusive sizes. A copy ID reused across generations must have identical sealed metadata. Only IDs absent from every surviving generation are candidates. The operator checks active reader locks and rehearses recovery before saving `pending`. It renames the selected directory to `.retired-GENERATION`, syncs the parent, verifies the binding again and [removes the exclusive encrypted files](../tools/maintenance/replica_reclaim.blood) before saving the completed registry. A retry tolerates missing selected files only after withdrawal. A retained generation must still verify. The latest completion receipt handles a repeated approval without another deletion.

[Discovery without the primary](../docs/operations.md#find-the-newest-replica-after-losing-the-primary) uses the trusted registry and an independently saved active generation digest. The owner marker must agree with the registry. Neither a mirror marker nor a directory listing establishes which data to trust. Discovery checks every registered manifest for the same database and destination, increasing publication numbers and consistent shared receipts. It refuses pending publication or retirement and verifies the latest generation from the mirror. The known digest sets a lower bound on the registrations that must be present. Only the operator can establish how current the separate registry is.

Writers take nonblocking exclusive locks on schedule, receipt root and mirror, then the selected directory. Discovery takes shared locks on the receipt root and mirror, then locks the latest generation for verification. Explicit recovery takes a generation lock and a shared vault lock. Separate hosts and unrelated writers must honor the same locks. In particular, file verification and unlink are separate operations. Cross-host locking and power-loss behavior on remote filesystems require independent qualification.

## Recovery and filesystem requirements

Use a trusted local filesystem that honors exclusive locks, stable file sync, crash-atomic same-directory rename and directory sync. The directory names must be durable after a successful directory sync. A crash during a rename must leave exactly the old or new name. Do not allow another process to change directory entries while the owner is running.

Reopening syncs the relevant directories again in case a previous sync failed. An empty or unrecognized journal, a missing boundary, a symbolic link in place of the boundary or marker, a mismatched version or an invalid checksum stops recovery. A version 2 directory with zero, multiple or malformed entries also stops recovery. The owner never guesses a winning marker.

Recovery validates every frame through the committed offset and requires the replayed position to match the complete boundary. Only then does it truncate any unpublished suffix and sync the journal. Such a suffix may contain arbitrary bytes. Damage inside the committed prefix stops recovery without discarding evidence.

The checks cover accidental damage. They cannot detect deliberate edits or the substitution of a valid older boundary matching a journal prefix. Both formats log deterministic mutations with bound values. Replay depends on the engine version. Keep the entire journal and reopen with the same build.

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
