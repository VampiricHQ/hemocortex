# Restore an offline Hemocortex database

Use this exercise with disposable local data on Linux. **Stop every writer first. Restore into a new directory. Keep the original until the restored application has passed its own checks.** The maintenance commands are available from this source tree after the 0.0.1 preview. The published 0.0.1 binary archive predates them.

[App restore results](../bench/journeys/RESTORE.md) · [Disk exhaustion and capacity](pressure.md) · [Evidence](operations-evidence/) · [Format](../spec/format.md)

## Try one backup

Use Blood 0.0.30 with native compilation. Run from the checkout root on a trusted filesystem with working file and directory sync. Keep the shell variables for the following exercises. No external services are required.

```sh
set -eu
mkdir -p tmp
work=$(mktemp -d "$PWD/tmp/recovery-XXXXXXXX")
maint="$work/hc_maintain"
example="$work/hc_example"
server="$work/hc_server"
blood build hc_maintain.main --frozen --release -o "$maint"
blood build hc_example.main --frozen --release -o "$example"
blood build hc_server_cli.main --frozen --release -o "$server"
"$example" "$work/live.hcx" init
"$example" "$work/live.hcx" reply
"$maint" backup "$work/live.hcx" "$work/snapshot" > "$work/capture.json"
"$maint" verify "$work/snapshot" > "$work/verified.json"
cmp "$work/capture.json" "$work/verified.json"
"$maint" restore "$work/snapshot" "$work/recovered" > "$work/restore.json"
cmp "$work/capture.json" "$work/restore.json"
"$example" "$work/recovered/database.hcx" read
"$example" "$work/recovered/database.hcx" reply
"$example" "$work/live.hcx" read
```

All three final invocations must show `likes=2 matches=1`. Each releases ownership when it exits. To try server ownership, run `"$server" "$work/recovered/database.hcx" 0`. A successful open prints `READY` and a loopback port. Stop the process before reopening locally. For full HTTP checks, use the [three application fixtures](../bench/journeys/RESTORE.md#replay).

The tool prints a canonical JSON receipt for each successful journal command. Record the receipt and application request IDs separately. An exit code of 2 indicates usage or a rejected path. Other failures return 1. Never promote a partial attempt, even if some files exist. Preserve it for inspection and use a fresh destination for another attempt.

## What is in a logical backup

The [backup implementation](../engine/backup.blood) locks a regular journal for exclusive use, checks the header against its marker and syncs the observed directory decision. It leaves the source bytes intact, including any tail beyond the committed offset. The archive uses three fixed names.

| File | Contents and checks |
| --- | --- |
| `checkpoint.bin` | Checked commit position and a [deterministic checkpoint](../engine/backup_checkpoint.blood) of the DDL, identity counters, typed records and ordered index entries. Large rows can span several transactions. |
| `committed.wal` | Original journal header and every complete frame up to the marker. The SQL engine requires this history for replay. Unpublished trailing bytes stay behind. |
| `manifest.json` | Last file written. Archive version, original journal format, committed sequence, byte counts, table, record and physical index counts and SHA-256 digests of both binary files. Keep its exact bytes, including the newline. |

Every record must satisfy its schema, checks and references. Each declared key and index must have an order covering all rows once, sorted by key and ordinal with uniqueness where required. Verification replays the committed history, recreates the checkpoint and compares it byte for byte. Restore verifies the archive **before** reserving the target, then repeats the comparison on the synced copy before publishing its head. A version 1 archive restores a version 1 file and marker. Version 2 restores a journal and its entire sibling `.head` directory.

The digests detect accidental changes. An archive and a matching manifest from an untrusted source cannot establish authenticity. Keep a separately trusted capture receipt. The source, parents and archive must remain private and stable during maintenance. The tool refuses links along the paths, existing destinations and new directories directly inside reserved marker, database or backup metadata. It creates a private destination rather than merging with an empty directory. Keep unrelated files out of all database and backup directories.

Budget for the committed journal, materialized checkpoint, manifest and filesystem overhead on the backup volume, plus the restored journal and marker at the destination. During verification the SQL catalog is in memory. Verification time scales with the entire history. This backup does not truncate the live journal. The checkpoint witnesses its logical contents and cannot replace the WAL. Keep both.

## Upgrade and rollback

The [fixture](../test/fixtures/) came from an older build with two likes and a single match. Restore the old format first. Change only that copy.

```sh
cp test/fixtures/likes-v1.bin "$work/old.hcx"
cp test/fixtures/likes-v1-head.bin "$work/old.hcx.head"
"$maint" backup "$work/old.hcx" "$work/original" > "$work/old.json"
"$maint" restore "$work/original" "$work/rollback" > "$work/old-copy.json"
cmp "$work/old.json" "$work/old-copy.json"
"$maint" upgrade-v1 "$work/rollback/database.hcx" "$work/upgraded"
"$example" "$work/upgraded/database.hcx" read
cmp test/fixtures/likes-v1.bin "$work/old.hcx"
cmp test/fixtures/likes-v1-head.bin "$work/old.hcx.head"
cmp "$work/old.hcx" "$work/rollback/database.hcx"
cmp "$work/old.hcx.head" "$work/rollback/database.hcx.head"
```

Expect transaction 4, three tables, four records, three orders, two likes and one match. The [conversion](../engine/copy_v1.blood) preserves committed frames and produces a new version 2 header and marker. Unknown newer headers fail closed. There is no automatic downgrade.

Before allowing writes on a replacement, compare the captured transaction, known request IDs, application records and access rules. If validation fails while writes are paused, keep the old database and reopen it with the compatible build. If writes have resumed, pause them again, retain a verified copy of the **new** state and reconcile every later acknowledged or uncertain request against receipts and base records. A sequence alone cannot recover those requests. Reapply only confirmed missing operations through a compatible application with stable IDs, then verify counts and permissions. If an operation cannot be accounted for, stop the cutover. Do not discard a newer database, guess which marker belongs to it or replay unknown commits blindly.

## Checkpoint the experimental page store

Use a separate directory and its known nonzero identity. Stop each server with Ctrl+C after its readiness line before proceeding to the next command.

```sh
"$server" --create-pages "$work/pages" 74 0
"$maint" backup-pages "$work/pages" 74 "$work/pages-snapshot"
"$maint" restore-pages "$work/pages-snapshot" 74 "$work/pages-recovered"
"$server" --pages "$work/pages-recovered" 74 0
```

The [page backup](../engine/page_backup.blood) is for a SQL-only page tree. A normal recovery and checkpoint under exclusive ownership can advance the source generation. The committed sequence and SQL state must stay the same. The checkpoint absorbs the entire committed suffix, so the archive contains `image.hcp`, the exact `commit.hch` boundary and a 72-byte `manifest.hcb` seal. The seal binds the identity, generation, commit sequence, image length, canonical boundary and image bytes. Restore checks the image, builds a new empty log, walks the tree and validates the catalog before atomically publishing a boundary. Both commands report the same identity and sequence. Use a disposable restore and open it to verify this archive. Logical `verify` only accepts journal backups.

## Recovery evidence and limits

The [three app replays](../bench/journeys/RESTORE.md) read the recovered copy in both modes and checked the captured position again afterwards. The [bounded pressure runs](pressure.md) exercised full storage, a pinned reader, admission limits and session churn in six isolated Linux environments. All recovered through sequence 2, retried once and reopened at sequence 3 with 1,028,096 bytes available on a 1 MiB test volume. Those numbers are specific to that fixture and filesystem.

A [short mixed workload](../test/soak_tests.blood) covers 96 committed operations, 24 rollbacks, six checkpoints and cold restores. The [24-hour workload and longer pressure trials](pressure.md#proposed-endurance-run) remain proposals. There is no production rollout, online snapshot support or evidence of hardware power-loss survival.
