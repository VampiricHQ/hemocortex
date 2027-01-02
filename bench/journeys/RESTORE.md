# Offline restore of three Vampiric applications

On December 29, 2026, the [release server](results/restore.csv) and the [app-pinned server](results/restore-pinned.csv) each read a restored copy of all three private fixtures. In each run the embedded app read that same copy first. Every read preserved the captured commit marker and every byte of the journal.

| App | Last transaction | Tables | Records | Indexes | Checkpoint bytes | Restore | Embedded ready | Standalone ready |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Nightwire | 11 | 12 | 21 | 20 | 6,342 | 7.43 ms | 5.95 ms | 9.79 ms |
| Coven | 13 | 10 | 15 | 16 | 4,716 | 8.42 ms | 5.92 ms | 9.05 ms |
| Fangmates | 15 | 11 | 20 | 19 | 6,333 | 10.39 ms | 6.63 ms | 9.56 ms |

The [checkpoint encoder](../../engine/backup_checkpoint.blood) writes each cell with its type and byte length. All three fixtures contain small rows. This run does not exercise a row larger than one journal frame.

The table shows one local run with the 0.0.1 release server on Linux and Btrfs. Each duration stands alone. Restore measures the maintenance process from launch to successful exit. Readiness starts at process launch and ends at HTTP `/ready`. Standalone includes both the database and application processes. The CSV files also record backup and verification times in nanoseconds. These tiny fixtures on a shared host cannot establish recovery time under load or storage capacity.

## What survived

The [runner](restore.blood) prepares a fresh journal twice and runs the [real HTTP journeys](journeys.blood) with two workers, including concurrent submissions. It keeps the original cookies in memory and checks the same facts through HTTP and SQL before backup and after each reopen.

- Nightwire keeps one vote for story 42, its lead over story 7 and both levels of the discussion. A separate visitor sees the original ranking and no private comments.
- Coven keeps the post and Ren's accepted friendship. Sol still cannot read the post through either the feed or its direct URL.
- Fangmates keeps four decisions, one reciprocal match and one delivered message. A separate visitor cannot read the chat.

After every owner exits, the runner compares the journal with the original offline capture. Backup, verify and restore must return matching metadata for format 1 and journal v2. The runner checks the manifest, recomputes SHA-256 over the original journal and checkpoint, and compares the archived journal bytes. Restore must create a different file in a new directory. After both readers stop, the runner checks that a valid archive cannot replace that directory. It truncates its disposable checkpoint and requires rejection at both a fresh and an occupied destination. The original and restored journals must stay intact.

## Replay

Use Blood 0.0.30, Git and the [MariaDB connector build dependencies](https://github.com/VampiricHQ/nightwire/blob/089b56ab8c0f8ffd3c5682e686ff9efc2459da26/MYSQL.md) for the shared journey executable. This path uses only Hemocortex, disposable local storage and IPv4 loopback. It needs no containers, browser or database service.

Follow [the release download checks](../../releases/0.0.1/QUICKSTART.md#verify-the-downloads) and [application setup](../../releases/0.0.1/QUICKSTART.md#optional-application-checks) through the first `hc_verify --apps` invocation. Leave the original `demo_db` files in place. Keep the absolute `root` and `apps` shell variables. From the root of the Hemocortex source containing this guide, build the newer maintenance and journey tools.

```sh
set -eu
mkdir -p tmp
blood build hc_maintain_cli.main --frozen --release -o tmp/hc_maintain
maint="$PWD/tmp/hc_maintain"
cd bench/journeys
mkdir -p tmp
blood build db_smoke.main --release --frozen -o tmp/journeys-restore
TMPDIR="$PWD/tmp" tmp/journeys-restore --restore "$apps" "$maint" "$root/bin/hc_server"
TMPDIR="$PWD/tmp" tmp/journeys-restore --restore "$apps" "$maint"
```

The optional third path selects an external server. The default uses each checkout's `tmp/demo_db`. The runner checks clean Git revisions, the process identity and protocol version. Check binary provenance separately against the [released binary hashes](../../releases/0.0.1/evidence/ubuntu-inputs.sha256). The recorded maintenance executable had SHA-256 `2b3ead40949c8d83f52aa6c4e4ae661747dfdd8282aac47a6855324a458724c8`. The [offline tests](restore_tests.blood) audit the saved receipts and reject altered fixture data. Run `blood test --frozen` and `blood test --frozen --engine native` from this directory.
