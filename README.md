<a href="https://hemocortex.com/brand/"><img src="hemocortex.svg" width="64" height="64" alt="Hemocortex brand kit"></a>

# Hemocortex

[Hemocortex](https://hemocortex.com/) is an experimental relational database written in Blood. Run the same engine inside an application or in a separate server process. We want to measure how much useful work a complete [Vampiric](https://github.com/VampiricHQ/web) app can do on 512 MB to 4 GB of memory.

[Run the examples locally](#run-the-examples-locally) · [Engineering roadmap](ROADMAP.md) · [Design brief](PLAN.md) · [Journal format](spec/format.md) · [SQL subset](spec/sql.md) · [Crash evidence](spec/crash-evidence.md)

## Current status

**[Hemocortex Studio](studio/README.md)** is an open-source database GUI under the [MIT license](LICENSE). [Install Vamp CLI](https://vampiric.dev/cli/#install) and run `vamp db studio` to inspect a local database, edit rows, import CSV and run read-only SQL. Your app can share the running server. The standalone server also runs independently of Studio.

With [Vamp CLI 0.0.19](https://github.com/VampiricHQ/cli/releases/tag/v0.0.19) and its bundled Studio, [`vamp db studio --backend`](studio/backend/README.md) opens a dedicated local database for typed tables, access policies, app users, private files and an HTTP API. Try a public read in the API explorer or compare an empty staging schema before applying additions. Both modes run on loopback without an account.

**[Connect an existing Next.js, JavaScript or Rails app](docs/app-clients.md#set-up-the-integration-files)** with the development CLI and client previews. Try [private notes and public posts](examples/backend/README.md) in a disposable sandbox or [create an isolated preview](docs/app-clients.md#create-an-isolated-preview) from your schema and access file with the private Cloud runtime. [Run it over HTTPS](docs/app-clients.md#test-a-dedicated-backend-over-https) with a one-day local certificate and [connect by directory](docs/app-clients.md#connect-by-preview-directory) to review generated files without copying a port. [Manage registrations over HTTPS](docs/app-clients.md#manage-a-backend-over-https) with the same Vamp CLI.

**[Create a backend with Vamp](docs/app-clients.md#create-a-backend-with-vamp)** in a local development Cloud editor. Review [schema additions](docs/app-clients.md#transfer-a-reviewed-schema) and [API access](docs/app-clients.md#deploy-api-access-with-vamp) separately. Use `vamp cloud backend create` for a project in the editor's shared journal or [run a dedicated backend](docs/app-clients.md#run-a-dedicated-backend) with its own private Cloud runtime and directory. With the development tools, [recover a checkpoint](docs/app-clients.md#recover-a-dedicated-backend) into a fresh directory and test app access before switching over.

With the [Linux developer preview](docs/app-clients.md#install-from-the-linux-preview), install the included npm package or Rails gem and test your app against a disposable backend.

[Manage staging and production](docs/app-clients.md#manage-staging-and-production) from the development CLI and Cloud Settings. After `vamp cloud backend enter`, [set up an app and deploy its schema](docs/app-clients.md#connect-and-deploy-using-the-entered-environment) using the project number and environment. Vamp checks the registration and uses the saved CA. Each environment has a separate HTTPS URL and journal. This preview runs locally on a trusted machine with the private Cloud editor.

Before changing a managed backend, [request a checkpoint](docs/app-clients.md#checkpoint-a-managed-environment) of the suspended slot with `vamp cloud backend checkpoint`. Save the verified ID from Settings or the CLI. The operator can restore a separate copy without changing the source.

**[Duplicate votes on Nightwire](spec/performance.md).** When two requests submit the same vote, a reader can keep its snapshot across the unchanged commit. The redirected page loaded 6.59× and 5.92× faster on average in two server comparisons. The complete paired vote improved by factors of 1.70 and 1.60. Overall p95 moved in opposite directions. [Inspect the graph and all four runs](https://github.com/VampiricHQ/vampiric.dev/tree/f27d111a185531dda482ceb07afed42a8067c328/benchmarks/database/results/duplicates-v1/).

**Local app measurements.** Both modes have completed 600 actions in one minute on [Nightwire](https://github.com/VampiricHQ/vampiric.dev/tree/0726359f74263bbe31170147f35dd1a95effc4ef/benchmarks/database/results/votes-v1/), [Coven and Fangmates](https://github.com/VampiricHQ/vampiric.dev/tree/0d2e4d07f95a2fca93e2f5e230f0b661e540dfcb/benchmarks/database/results/communities-v1/). The app and database shared one CPU and 512 MiB. Compared with the [previous writer](https://github.com/VampiricHQ/vampiric.dev/tree/7a2519f4f468c0acea7aefae2df5cff3f76b6437/benchmarks/database/results/appends-v1/), embedded vote p95 improved by 1.92–1.94× and timed peak memory fell by about 45 MiB. Server vote p95 improved by 1.02–1.44×, but simultaneous votes took longer on average. These exploratory runs used development revisions after the release below.

**Opt-in PostgreSQL wire loopback endpoint.** Build `hc_pgwire` from `hc_pgwire_cli.main` to connect local `psql` or libpq clients over a [bounded PostgreSQL v3 subset](docs/pgwire.md) on `127.0.0.1`. It has no TLS and no password authentication, supports either journal or `--pages` stores, bounded text/CSV `COPY FROM STDIN` / `COPY TO STDOUT` (no server files or `PROGRAM`), two allowlisted `pg_catalog.pg_type` introspection patterns for `postgres.js` default type loading and Ruby `pg` basic type maps (not general `pg_catalog`), and `statement_timeout` read timeouts plus startup `options` overrides, and must be stopped before opening the same store in another mode. Build and verify with Blood 0.0.30: `blood build hc_pgwire_cli.main --release -o tmp/hc_pgwire`, then `tmp/hc_pgwire tmp/demo.hcx 0`. The separate `hc_server` above keeps speaking Hemocortex wire v1.

**New in the source tree.** [Offline backup, verification and restore](docs/operations.md) cover both logical journal formats and the experimental SQL page store. The [application replays](bench/journeys/RESTORE.md) check records and permissions after restoring the same file into both modes. [Full-disk trials](docs/pressure.md) cover six resource configurations. Build the maintenance tool from source.
**New in the source tree.** [Offline backup, verification and restore](docs/operations.md) cover both logical journal formats and the experimental SQL page store. Start with the [Daily policy file](examples/backup/daily.json) and [set up encrypted backups](docs/operations.md#schedule-encrypted-offline-backups). It requests a copy at 02:00 UTC, keeps the latest 14 successful copies and runs a weekly restore drill. To protect recent copies by age as well, [choose both limits](docs/operations.md#choose-when-daily-copies-expire) or start with the [seven-day policy](examples/backup/daily-week.json). You supply the timer and close the database for capture. Run `vamp db backup expiry STATE` with the matching development CLI to [review each projected expiry in Studio](studio/backend/README.md#review-daily-expiry). The [application replays](bench/journeys/RESTORE.md) check records and permissions after restoring the same file into both modes. [Full-disk trials](docs/pressure.md) cover six resource configurations. Build the maintenance tool from source.

When permissions have changed since capture, [prepare a private copy with current access](docs/operations.md#prepare-a-copy-with-current-access). The operator can invalidate standalone Studio sessions and download links or replace embedded memberships and shares from your own trusted list. You can also [find deleted rows by table or exact title](docs/operations.md#find-deleted-studio-rows) and [recover a deleted Studio row](docs/operations.md#recover-a-deleted-studio-row) into a new copy while preserving later edits to its neighbors. Embedded apps can [recover a deleted SQL child](docs/operations.md#recover-a-related-sql-row) while retaining its parent’s newer revision. To recover several rows together, [find incoming links](docs/operations.md#find-incoming-links-before-selecting-rows) and [check which parents are missing](docs/operations.md#find-the-parents-a-row-needs) before you [select a group of SQL rows](docs/operations.md#recover-a-graph-of-related-rows).

Try the [story recovery tutorial](docs/operations.md#recover-a-story-after-replacing-its-cover) on fictional data. Attach a [versioned image](assets/README.md), reuse it in [structured text](assets/README.md#structured-story-bodies), replace the cover and recover either revision after deletion. [Repair the story in a working copy](docs/operations.md#recover-one-story-in-the-example-app) and export its [Portable Text](schema/portable-text.md). When a file has been retired, [recover its bytes under a fresh ID](docs/operations.md#repair-a-story-after-the-download-was-retired) without reviving old shares. [Upload and save a PNG](studio/backend/README.md#upload-a-png-and-save) with its placement or [recover an ordered gallery](docs/operations.md#recover-an-ordered-gallery) with shared originals, crops and captions. [Edit the saved field in a terminal](examples/reader/README.md#edit-a-saved-field) and compare the Portable Text export with Studio. For SQL rows, [find a deleted story through its comment](docs/operations.md#discover-links-without-integer-ids), [recover the story by its primary key](docs/operations.md#recover-rows-without-integer-ids) and reconnect a selected comment. You can [encrypt a recovery window](docs/operations.md#encrypt-a-recovery-window) for transport. The live server keeps plaintext history on a trusted local filesystem.

For a single example that protects both the journal and the attachments, [try the story policy with a replica](docs/operations.md#protect-a-story-and-require-a-replica).

[Schedule encrypted history exports](docs/operations.md#schedule-encrypted-history-exports), [retain a period across rotations](docs/operations.md#retain-a-period-across-journal-rotations) and [replicate backups](docs/operations.md#replicate-encrypted-backups) to a second destination. [Check the recorded backlog](docs/operations.md#monitor-protection-lag) even while the mirror is offline. [Measure file allocation](docs/operations.md#measure-file-allocation-before-removal) and [manage replica retention](docs/operations.md#manage-replica-retention) to retire older recovery points while keeping shared encrypted files. [Hold the original files for a branch](docs/operations.md#hold-originals-for-a-branch) at a specific recovery point or [expire a managed local preview](docs/operations.md#expire-a-managed-branch-hold) after a deadline. You can [retire a cancelled schedule](docs/operations.md#retire-a-cancelled-schedule) once its successor covers the same history. Before removing a retired file, [verify every schedule that protects it](docs/operations.md#collect-an-original-across-schedules) and [review the recovery copies in Studio](studio/backend/README.md#review-a-retired-original). If the primary is lost, [find the latest managed generation](docs/operations.md#find-the-newest-replica-after-losing-the-primary) or [restore a known replica](docs/operations.md#restore-from-a-replica). Check the [last protected write](roadmap/PROGRESS.md#lose-the-primary-during-disconnection) before recovery.

The [local object store](objects/README.md) supports resumable writes, pinned versions, authorized range reads and [cleanup of expired uploads](objects/README.md#review-expired-uploads). With the optional retirement ledger, [collect one unlinked file offline](docs/operations.md#collect-one-retired-original) and recover its earlier version from encrypted history. [Transactional jobs](jobs/README.md) start disabled after restore. A trusted Linux host can [run an approved handler in a child process](jobs/handler/README.md). [Inspect the queue](docs/operations.md#inspect-jobs-without-starting-a-worker) from a backup in the operator, Vamp CLI or Studio. These development tools run locally.

An authenticated app can [mount a cover and gallery editor](studio/backend/README.md#edit-a-cover-or-gallery-in-an-app), search authorized PNG versions and check where they appear. Try [the native Linux reader](examples/reader/README.md) to compare a saved story, private link and pinned inline image before and after a Daily restore.

Before a migration, [check a PostgreSQL schema](docs/postgresql-preflight.md) for supported declarations, required translations and unsupported dependencies. Try [exact application values](docs/postgresql-preflight.md#preserve-scalar-values-in-an-application), [inspect a query plan](docs/query-diagnostics.md), [explain a ranked feed](spec/sql.md#explaining-a-ranked-feed) or [test an index](docs/query-diagnostics.md#try-an-index-without-changing-the-database) in memory on a verified backup.

Use [embedded access policies](docs/app-access.md) for [text and typo search](search/README.md), [exact vector ranking](search/vector.md) or [nearby venues](search/geography.md). These optional Blood APIs scan bounded, authorized results. See the comparison reports for PostgreSQL differences.

In standalone Studio, [prepare the policy](studio/backend/README.md#prepare-a-backup-policy), [review protection lag](studio/backend/README.md#review-protection-lag), [review a timed restore](studio/backend/README.md#review-a-restore-drill), [preview access changes](studio/backend/README.md#preview-access-changes), [compare replica coverage](studio/backend/README.md#review-replica-retention) and [preview a story repair](studio/backend/README.md#preview-a-story-repair). The operator retains the keys, approvals and files. The [feature checklist](roadmap/PROGRESS.md) separates verified local workflows from open work.

Try the [content schema example](schema/README.md#review-a-content-schema-v2) to declare a rich story, gallery, cover and file together. Inspect the declaration in Studio or validate individual values from the command line. Studio's database importer still uses schema v1.

For embedded applications, try [revocable read sharing](docs/app-access.md), [text search](search/README.md), [exact vector search](search/vector.md), [private PNG renditions](assets/renditions.md) and [localized story revisions](publishing/README.md). These are opt-in Blood libraries. The host owns user authentication, delivery and any background processes.

Hemocortex has published experimental pre-releases (all keep SQLite as Vampiric's default):

- **[Try Hemocortex 0.0.12](releases/0.0.12/QUICKSTART.md)** — latest preview: `hc_pgwire` adds transactional `timezone` and `intervalstyle` GUCs with `GUC_REPORT` `ParameterStatus` sync and read-only `SHOW` GUCs, verified differentially against PostgreSQL 18 on both stores ([evidence](releases/0.0.12/)).
- [0.0.11](releases/0.0.11/QUICKSTART.md) — SQL `PREPARE` / `EXECUTE` sharing the wire prepared-statement namespace ([evidence](releases/0.0.11/)).
- [0.0.10](releases/0.0.10/QUICKSTART.md) — transactional `statement_timeout` with read-query deadline enforcement and startup GUC/`options` overrides ([evidence](releases/0.0.10/)).
- [0.0.9](releases/0.0.9/QUICKSTART.md) — bounded `pg_catalog.pg_type` projection so `postgres.js` works with default `fetch_types: true` and Ruby `pg` basic type maps initialize ([evidence](releases/0.0.9/)).
- [0.0.8](releases/0.0.8/QUICKSTART.md) — bounded PostgreSQL `COPY FROM STDIN` and `COPY TO STDOUT` (text and CSV, simple and extended protocol, both stores) ([evidence](releases/0.0.8/)).
- [0.0.7](releases/0.0.7/QUICKSTART.md) — PostgreSQL transactional GUC semantics and 7 client stacks ([evidence](releases/0.0.7/)).
- [0.0.6](releases/0.0.6/QUICKSTART.md) — connection-pool lifecycle fidelity (`Close` idempotency, `DISCARD ALL` GUC reset, `25001` handling) and pool churn stress ([evidence](releases/0.0.6/)).
- [0.0.5](releases/0.0.5/QUICKSTART.md) — session GUCs, `SET TRANSACTION` / `SET SESSION CHARACTERISTICS` and idle-in-transaction timeout ([evidence](releases/0.0.5/)).
- [0.0.4](releases/0.0.4/QUICKSTART.md) — PostgreSQL 18 differential checks, extended-protocol crash and recovery fixes ([evidence](releases/0.0.4/)).
- [0.0.3](releases/0.0.3/QUICKSTART.md) — idle-safe cancels, OID metadata and C libpq / Ruby `pg` / Bun.SQL driver suites ([evidence](releases/0.0.3/)).
- [0.0.2](releases/0.0.2/QUICKSTART.md) — first `hc_pgwire` PostgreSQL v3 loopback preview ([evidence](releases/0.0.2/)). See the [pgwire guide](docs/pgwire.md).
- [0.0.1](releases/0.0.1/QUICKSTART.md) — first prototype with native server, embedded example and app browser journeys ([evidence](releases/0.0.1/)).

The native library and loopback server share one SQL parser, catalog, transaction manager and durable journal. An [ordered index](spec/sql.md#ordered-indexes) accelerates matching equality filters, joins and reference checks. Eligible unique-key UPDATE statements prepare a single replacement row. Other writes use private snapshots. The engine serializes publication. Restart replays the entire logical journal. There is no stable file format or production release. Use disposable fictional data.

All three example apps passed [browser and restart checks](bench/journeys/) with both Hemocortex modes, SQLite, PostgreSQL, MySQL and MongoDB. In [672 simulated recoveries](spec/crash-evidence.md), every acknowledged match survived. A separate [4 KiB page store](spec/wal.md) supports atomic batches of up to 64 pages, [checkpoints](spec/format.md#checkpoint-generations) and pinned readers. See the [process crash matrix](spec/failure-matrix.md) and [session protocol](spec/protocol.md). SQL still uses the logical journal.

The [ordered page tree](spec/ordered-tree.md) supports point lookups, range scans, atomic batches, page reuse and an independent consistency check. [Concurrent transactions](spec/isolation.md) validate reads, ranges and staged edits before publication. The [crash tests](engine/tree_crash_tests.blood) cover root splits and retired-page reuse.

The experimental [page catalog](spec/catalog.md) stores typed rows, schema and index order in that tree. It currently materializes at most 4,095 chunks for a catalog snapshot. Try [constrained SQL writes](spec/writes.md) and [indexed or reference reads](spec/reads.md) through [page-backed SQL in either mode](server/README.md#experimental-page-backed-sql). The default SQL provider still uses the logical journal described above.

[Comparing embedded and server databases](bench/preview/README.md) covers nine rounds and 254,016 individual operations, including two previous-build controls. A median lookup took 0.230 µs embedded and 16.291 µs on the server. [Two write optimizations](bench/commits/) cut single-commit latency by 38% embedded and 43% on the server. SQLite and PostgreSQL led their groups on single commits. Read the raw results and limitations before applying these numbers to a workload. The full web application study remains open.

The first [storage baseline](bench/storage/README.md) contains the reproduction command, enforced limits, measured timings and write volume. It exercises the experimental page store independently of the web applications.

## Try a transaction

On Linux x86-64 with Blood 0.0.30 and its native compiler, run from the repository root.

```sh
mkdir -p tmp
blood build hc_example.main --release -o tmp/hc_example
blood build hc_server_cli.main --release -o tmp/hc_server
tmp/hc_example --version
tmp/hc_server --version
tmp/hc_example tmp/demo.hcx init
tmp/hc_example tmp/demo.hcx reply
tmp/hc_example tmp/demo.hcx reply
tmp/hc_example tmp/demo.hcx read
```

The [embedded program](examples/main.blood) opens and closes the database on each invocation. On a fresh database the first like yields `likes=1 matches=0`. Sol’s reply and its retry both yield `likes=2 matches=1`. A composite primary key protects the pair across restarts. Keep the journal and its entire `.head` directory together. Version 1 databases retain their original `.head` file. Older builds cannot open new databases.

Start the [server](server/README.md) on the same closed store with `tmp/hc_server tmp/demo.hcx 0`. It prints the loopback port once recovery succeeds. Use a trusted machine. Any local client with access to that port can run SQL. Stop it with Ctrl+C before opening the database directly again.

Both `hemocortex.Open(path)` and `hc_client.Open(port)` provide Blood’s `sql.Db`. The client only depends on Blood’s SQL interfaces. The engine uses the Postgres dialect setting for placeholder generation. It implements a subset of SQL and a separate binary protocol. See [SQL examples](engine/sql_engine_tests.blood), [transaction tests](engine/contracts_tests.blood), [fault injection](engine/crash_tests.blood) and [process tests](server/process_tests.blood).

Each transaction sees a stable snapshot. For plain inserts, an [immediate writer](spec/sql.md#statement-rollback-inside-a-transaction) can keep just the new rows and private index and schema state. A conflict at commit returns `Busy` and requires rollback. Read-only transactions reject writes. Use savepoints for partial rollback. A lost commit confirmation requires a fresh connection and a lookup by a durable application key. See [outcomes](spec/outcomes.md).

## Try the faster commit path on an older database

Both modes use version 2 for new databases. An existing version 1 journal keeps its three-sync protocol. To try the two-sync protocol on a copy, stop the owner and choose a new directory in a trusted location.

```sh
tmp/hc_example --copy-v1 tmp/old.hcx tmp/upgraded
```

The [offline copy](spec/format.md#offline-copy-from-version-1) validates the committed history and returns `tmp/upgraded/database.hcx`. Verify your data there before switching. Keep the original file and its `.head` file intact. Subsequent writes to either copy are independent.

## Check the project

Use Blood 0.0.30 from the checkout root.

```sh
blood check --frozen
blood lint
blood test
blood test --engine native
```

## Run the examples locally

Clone one of the repositories below. Each guide uses Git and Blood 0.0.30 on Linux x86-64 to start a private example with embedded Hemocortex. You can also run all three at once on different loopback ports. The data stays on your machine.

- [vamp_hemocortex](https://github.com/VampiricHQ/vamp_hemocortex) connects the two modes to Blood’s SQL interface.
- [Nightwire](https://github.com/VampiricHQ/nightwire#run-locally) exercises voting, stable ranks and nested replies.
- [Coven](https://github.com/VampiricHQ/coven#run-locally) exercises friendship changes and post visibility.
- [Fangmates](https://github.com/VampiricHQ/fangmates#run-locally) exercises mutual likes and exactly one match per pair.

The setup guides above select embedded Hemocortex explicitly. Each app runs on your computer and listens on loopback. SQLite remains the framework default. The [tested revisions](releases/candidates/bc7a0a4/) passed [18 browser journeys and 18 process-crash checks](https://github.com/VampiricHQ/vampiric.dev/tree/602e1088c0b4556a87a3a7fcd63e2f37df74b763/benchmarks/database/results/qualification-v2) across embedded Hemocortex, Hemocortex server, SQLite, PostgreSQL, MySQL and MongoDB.

The [earlier six-provider comparison](https://github.com/VampiricHQ/vampiric.dev/tree/6117ec8acbd8e6e37e1df54aab7f5794cbef2b6a/benchmarks/database/results/snapshots-v1) shows which Nightwire runs passed at 512 MiB. In a [separate development build](https://github.com/VampiricHQ/vampiric.dev/tree/6117ec8acbd8e6e37e1df54aab7f5794cbef2b6a/benchmarks/database/results/seek-v1), embedded Hemocortex completed all 600 actions with one glibc arena and verified 260,174 records on reopen. With the normal allocator the service ran out of memory. Both server attempts returned two HTTP errors.

We [reproduced those errors and tested the fix](https://github.com/VampiricHQ/vampiric.dev/tree/d50339eb19c9294d56f819ac3334ded97d2f0c7b/benchmarks/database/results/burst-v1). The server now keeps processing commits when another client asks to write. All four follow-up runs completed 600 actions and passed recovery. With that fix in both builds, copying fewer tables and updating ranking indexes in place made Nightwire p95 **1.83× and 2.02× faster** at ten actions per second.

In the [new comparison with the public app builds](https://github.com/VampiricHQ/vampiric.dev/tree/22f4d297b65753224447ad0f7769c43091c42597/benchmarks/database/results/writer-v1), Hemocortex Server, SQLite, PostgreSQL and MongoDB completed all 600 actions and verified all 260,174 records. PostgreSQL had the quickest server p95. Embedded Hemocortex and MySQL reached the 512 MiB limit. [Limiting glibc to one arena](https://github.com/VampiricHQ/vampiric.dev/tree/22f4d297b65753224447ad0f7769c43091c42597/benchmarks/database/results/writer-v1#separate-allocator-experiment) let both embedded databases finish. SQLite was faster and used less memory. The [full study](roadmap/07-benchmarks.md) remains open.

Both Hemocortex modes completed all 600 actions without retries on [Coven](https://github.com/VampiricHQ/vampiric.dev/tree/0d2e4d07f95a2fca93e2f5e230f0b661e540dfcb/benchmarks/database/results/communities-v1#coven) and [Fangmates](https://github.com/VampiricHQ/vampiric.dev/tree/0d2e4d07f95a2fca93e2f5e230f0b661e540dfcb/benchmarks/database/results/communities-v1#fangmates). We verified 260,120 and 260,186 records respectively after reopening. SQLite and PostgreSQL had the lowest p95 in their groups. The linked archives include every attempted database, the exclusions and commands to verify the measurements offline. These fixed loads tell us how quickly the apps responded at ten actions per second. Maximum throughput remains unmeasured.

In a [separate test on Fangmates](https://github.com/VampiricHQ/vampiric.dev/tree/823fd5bfb2df8ad81ed12d2692c095085e7f7346/benchmarks/database/results/joins-v1/), the planner used the visitor handle index before checking room access. Whole-app p95 improved by 1.63× and 1.64× embedded and 1.57× and 1.63× on the server. Each measurement included 180 decisions, including six simultaneous pairs of likes. All eight runs verified the same 260,186 records after reopening. The updated build still needs a full comparison against the other databases.

## Contributing

Use Blood for implementation, tests and tooling. Include a small reproducer, the exact compiler and host versions, and output from the checks above. Keep fixtures fictional and exclude database files and secrets. See [the license](LICENSE).
