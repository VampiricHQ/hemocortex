# Hemocortex engineering roadmap

[Planning brief](PLAN.md) · [First task](roadmap/01-foundation.md#f01-pin-the-workspace-and-build-both-entry-points) · [Prototype criteria](roadmap/08-releases.md#r01-release-the-opt-in-prototype-with-reproducible-evidence) · [Default decision](roadmap/08-releases.md#r04-decide-whether-new-vampiric-apps-should-default-to-hemocortex)

Build one relational engine from scratch in Blood. The first public prototype must support both a library embedded in a Vampiric app and a standalone database server. Both must recover committed data after a crash. The first test of that promise is a pair of likes that creates exactly one match.

**[0.0.1 experimental preview](https://github.com/VampiricHQ/hemocortex/releases/tag/v0.0.1) is available.** [Try the two builds](releases/0.0.1/QUICKSTART.md) and read the [support limits](spec/support.md). The first 49 cards cover the original release and adoption plan. See [verified work](#verified-work) for the subset with evidence. The [single-client comparison](bench/preview/README.md) is exploratory. The application study has no scores yet.

**[Vampiric Studio](studio/README.md)** now runs locally through the development `vamp db studio` command. It includes a table editor, a read-only SQL console and a local data API. Track the remaining local and hosted work in [H01–H06](roadmap/09-studio.md).

## What to prove first

Take one transaction through both builds before investing in the full SQL surface. Mira likes Sol. When Sol likes Mira back, the second like and the match must commit together. Lose the confirmation, restart the database and retry. The app must find exactly one match. Start with two page changes, then repeat through SQL, HTTP and the browser.

The shortest path to the first cross-process proof is **F01 → F03 + F04 + S01 → S02 + N01 → N02**. Tasks joined by a plus can proceed in parallel. F02 can establish the independent public projects alongside this path. [S04](roadmap/02-storage.md#s04-sweep-crash-points-and-repeat-recovery) and [N04](roadmap/04-delivery.md#n04-repeat-crash-and-concurrency-tests-on-release-binaries) add the recovery evidence required for release.

## Milestones

Each row identifies an outcome to review. Use the individual task’s **Requires** list for exact dependencies. The numbered milestones can overlap.

| Milestone | Review when | What must be observable |
| --- | --- | --- |
| 1. Build the two entry points | [F01–F04](roadmap/01-foundation.md) | A clean consumer links the library, a second process answers a version probe and the examples share deterministic expectations. |
| 2. Commit across both modes | [N02](roadmap/04-delivery.md#n02-prove-one-durable-operation-across-a-process-boundary) | The embedded host and server can take turns opening the same files and reconcile a missing reply. |
| 3. Recover relational state | [S01–S07](roadmap/02-storage.md), [Q01–Q06](roadmap/03-relational.md), [N04](roadmap/04-delivery.md#n04-repeat-crash-and-concurrency-tests-on-release-binaries) | Schema, indexes and rows agree after rollback, concurrent writes, checkpoint interruption and a second crash during recovery. |
| 4. Run the public prototype | [V01–V05](roadmap/04-delivery.md#v01-map-bloods-sql-interface-to-hemocortex), [A01–A07](roadmap/05-applications.md), [R01](roadmap/08-releases.md#r01-release-the-opt-in-prototype-with-reproducible-evidence) | A clean checkout runs each app through six configurations. All 18 journeys pass. Both Hemocortex modes remain opt-in. |
| 5. Run the examples locally | [D01–D06](roadmap/06-live-demos.md), [R02](roadmap/08-releases.md#r02-prove-restore-capacity-and-upgrade-behavior) | A visitor can switch between a private sandbox and shared play, reconnect and reset without affecting someone else’s private state. Restore and rollback have been rehearsed. |
| 6. Publish the comparison | [B01–B06](roadmap/07-benchmarks.md) | Readers can trace vampiric.dev’s charts to verified public measurements for 54 app, database and hardware combinations, including failed attempts. |
| 7. Decide on adoption | [R03–R04](roadmap/08-releases.md#r03-improve-measured-bottlenecks-without-weakening-guarantees) | A reviewer can reproduce every comparison with SQLite and PostgreSQL and identify exactly which criteria passed or failed. |
| 8. Run Studio locally and online | [H01–H06](roadmap/09-studio.md) | Edit records in the running app, promote schema changes to an isolated hosted project and recover a previous commit. |

## Work that can proceed in parallel

- **Engine and server.** After F01, design the page format and the process lifecycle separately. Share the transaction vocabulary in F03. Join the paths at N02. Continue the SQL parser while the storage team tests faults.
- **Applications.** After A01, each app can develop its first complete workflow on SQLite while the other provider implementations take shape. A07 runs the very same actions on all six configurations.
- **Demos and experiments.** Start designing benchmark traces after F03. Build private and shared app experiences after A02–A04. Timed trials use separate, isolated instances. No public visitor traffic enters the measurements.
- **Release.** R01 covers 34 tasks including its prerequisites. Local demo guides and the scored benchmark campaign have separate paths after R01. Both feed the later adoption review.

## Ownership and handoff

These are public GitHub projects under [VampiricHQ](https://github.com/VampiricHQ). Each app owns its data, tests and installation. The existing projects keep their current responsibilities.

| Repository | Deliverable | First task |
| --- | --- | --- |
| `hemocortex` | Engine, on-disk format, server, client, common contracts and recovery tools | F01 |
| `vamp_hemocortex` | Optional Blood `sql.Db` extension with embedded and client providers | F02, V01 |
| `nightwire` | Ranked stories, one vote per member and nested replies | A01, A02 |
| `coven` | Friendship transitions and a visibility-aware feed | A01, A03 |
| `fangmates` | Reciprocal likes, one match per pair and conversation access | A01, A04 |
| [Vampiric Web](https://github.com/VampiricHQ/web) | Runtime, migration support, worker ownership and browser tests | V03 |
| [Vamp CLI](https://github.com/VampiricHQ/cli) | Provider templates, database commands, extension installation and pinned examples | V03, V05 |
| [vamp_mongodb](https://github.com/VampiricHQ/vamp_mongodb) | Document queries, reusable clients and atomic application operations | A06 |
| [vampiric.dev](https://github.com/VampiricHQ/vampiric.dev) | Example tutorials, extension listing, live links and reproducible database reports | B01, D05 |

Each task names files relative to its repository. Use the existing [MySQL extension](https://github.com/VampiricHQ/vamp_mysql) with the migration path in A05. Keep new project code, generators, harnesses, tests and browser logic in Blood 0.0.24. Native dependencies used by reference connectors belong to their comparison builds. Use fictional public fixtures throughout.

## How to run the plan

The nine numbered Markdown chapters are the task source. Read a card, verify its prerequisites, reproduce the missing behavior, implement the smallest change and run the named checks. A handoff should include the task ID, affected repositories, exact revisions, command output, observed results and any unresolved limitations.

With a sibling `vampiric-web` checkout, the following **read-only roadmap commands work today** from the Hemocortex root. The helper’s single-task prompt is specific to Vampiric Web. Read the linked Hemocortex chapter for the actual task instructions.

```sh
blood run ../vampiric-web/tools/roadmap/main.blood -- --check
blood run ../vampiric-web/tools/roadmap/main.blood -- --next
blood run ../vampiric-web/tools/roadmap/main.blood -- --path R01
blood run ../vampiric-web/tools/roadmap/main.blood -- --path R04
```

For code changes, check unfamiliar APIs with `blood show`. In each affected Blood package or workspace run `blood check`, `blood lint` and `blood test`. Exercise native I/O and process tests with the native engine. For framework changes run from `framework/` and follow the existing template regeneration and smoke checks. A requested live test that silently skips cannot count as proof.

## Verified work

- [x] F01 [Native consumer and server](README.md#try-a-transaction) built from a clean Linux x86-64 checkout of 1eda77f. Both printed the same version outside the source tree. All 35 release tests passed.
- [x] F02 [Five public checkouts](spec/integration.md) build independently with pinned dependencies. Each app includes the same loopback database launcher and exercises real HTTP requests with its own fixtures.
- [x] F03 [Versioned traces](spec/workloads.md) and [outcome rules](spec/outcomes.md) are checked by [five independent tests](engine/outcomes_tests.blood), including three deliberate violations.
- [x] F04 [Lifecycle tests](server/process_tests.blood) run a release binary with an ephemeral loopback listener. They check ownership failure, a wrong wire version, identity, disconnect, graceful stop, forced exit and restart.
- [x] S01 [Page files](spec/format.md#experimental-page-store) validate identity, generation, size and integrity under one stable lock. [File tests](engine/file_tests.blood) cover interrupted creation and rejected opens. A [process test](engine/page_process_tests.blood) kills the owner and reacquires the same files.
- [x] S02 [Multi-page publication](spec/wal.md) commits a reciprocal like and match together. [Recovery tests](engine/wal_crash_tests.blood) check both published and unpublished appends at every byte. The page API remains separate from the SQL engine.
- [x] S03 [Checkpoint generations](spec/format.md#checkpoint-generations) preserve pinned views and replay only the selected suffix. [Fault tests](engine/checkpoint_crash_tests.blood) cover interrupted publication, cleanup, rejected manifests and a full disk.
- [x] S04 [Crash matrix](spec/failure-matrix.md) covers 400 seed and cut combinations, seven native termination schedules, repeated interruptions and an early-acknowledgement negative control.
- [x] S05 [Ordered pages](spec/ordered-tree.md) passed reference, eviction, snapshot, structural corruption and interrupted split and reuse tests.
- [x] S06 [Concurrent transactions](spec/isolation.md) passed five barrier schedules, savepoint rollback, stale history, task ownership and 624 interrupted two-writer checks.
- [x] S07 [Storage pressure and baseline](bench/storage/README.md) verified bounded admission and log rollover, then reopened 1,024 keys after a one-core run under a 512 MiB memory ceiling.
- [x] Q01 [Typed SQL trees](engine/sql_parser.blood) are built before writer reservation. The [language specification](spec/sql.md) and [parser tests](engine/sql_parser_tests.blood) cover scripts, limits, dialect boundaries and typed bindings.
- [x] Q02 [Page catalog](spec/catalog.md) stores typed records, schema, index order and identity counters together. Binding, rollback, checkpoint, reopen and corruption tests pass.
- [x] Q03 [Atomic constrained edits](spec/writes.md) cover failed batches, provisional results, competing votes and reciprocal decisions on disk.
- [x] Q04 [Read execution](spec/reads.md) checks bounded indexed and reference scans, grouped counts, nulls, empty results, ranking and friendship visibility against explicit expected rows.
- [x] Q05 [Plan inspection](bench/queries/README.md) compares a 10,000-row in-memory fixture against forced scans. The separate page-backed tests charge the complete catalog read and verify conflict tracking.
- [x] Q06 [Differential tests](test/corpus/README.md) replayed seed 606 against the engine, SQLite and PostgreSQL with 23 accepted and 9 rejected operations each. Independent catalog checks covered 1,008 recovery cases and detected a deliberately damaged index.
- [x] N01 [Session contract](spec/protocol.md) covers ownership, read-only access, savepoints, explicit unknown outcomes and closure. [Parity tests](server/session_tests.blood) use the codec, recording transport and actual dispatcher.
- [x] N02 [Two-process handoff](spec/protocol.md) opens the same page store from either process. [Integration tests](pair_probe/two_modes_tests.blood) recover a two-page operation after a lost reply and reconcile retries by operation ID.
- [x] N03 [Page-backed SQL](server/README.md#experimental-page-backed-sql) runs through the embedded provider and a release server. [Mode tests](server/sql_modes_tests.blood) check admission, expiry, transaction isolation, result limits, interrupted connections and restart.
- [x] N04 [Native restart and concurrency tests](spec/release-evidence.md) cover 16 crash schedules, writer conflicts, a slow reader and bounded admission in release builds.
- [x] V01 [SQL adapter](spec/integration.md#adapter-and-transaction-receipts) checks binding, ownership, result limits, error categories and non-retryable unknown outcomes.
- [x] V02 [Migration and receipt tests](spec/integration.md#adapter-and-transaction-receipts) cover atomic DDL, checksums, savepoints, rollback and event claims.
- [x] V03 [Generated provider verification](spec/integration.md#generated-vampiric-provider) covers boot, CLI, named tasks, jobs, two HTTP workers and restart in a local Vampiric checkout. SQLite remains the default.
- [x] V04 [Framework provider parity](spec/integration.md#framework-provider-parity) passed the SQLite and PostgreSQL controls and four generated cases covering both Hemocortex transports in the local framework checkout.
- [x] V05 [Adapter installation and example verification](spec/integration.md#installing-the-adapter-and-examples) passed for the public v0.0.1 adapter and all six app and transport combinations with the development CLI. [Vamp CLI 0.0.2](https://github.com/VampiricHQ/cli/releases/tag/v0.0.2) includes the three [tested starters](spec/integration.md#independent-restart-tutorials). The [extension catalog](https://vampiric-web.voxel-north-technologies-inc.workers.dev/ecosystem/hemocortex/) also documents direct package installation.
- [x] A01 [Independent app replays](spec/integration.md#application-fixtures) submit real forms with a fixed clock, verify the stored records and repeat the seed after restart and reset.
- [x] A02 [Nightwire](spec/integration.md#concurrent-application-checks) covers article submissions, concurrent votes, ranking, nested replies and cross-story refusal.
- [x] A03 [Coven](spec/integration.md#concurrent-application-checks) checks independent readers before and after rollback, removal and restart.
- [x] A04 [Fangmates](spec/integration.md#concurrent-application-checks) checks reciprocal likes, match creation, message retries and access control. Swipes preview a choice and require explicit confirmation.
- [x] A05 [Application SQL providers](spec/integration.md#five-working-app-configurations) passed all 100 native tests from the public checkouts with PostgreSQL and MySQL enabled, including interrupted MySQL migrations.
- [x] A06 [Native MongoDB models](spec/integration.md#native-mongodb-models) passed all nine tests on disposable replicas with transaction and visibility checks.
- [x] A07 [All eighteen app journeys](bench/journeys/) passed on clean public builds. Additional checks cover six simultaneous reciprocal-like races, three embedded worker handoffs and a dropped standalone writer in each app. The report includes the original failed MongoDB vote and the corrected run.
- [x] D01 [Private sandbox verification](spec/integration.md#private-sandbox-verification) covers independent visitors, colliding record IDs, direct links, reload, persisted state and cross-session forms in all three apps.
- [x] D02 [Moderated local playgrounds](spec/integration.md#moderated-local-playgrounds) cover private and shared audiences, permissions, quotas, reporting, hiding, blocking and an independent pause control.
- [x] D03 [Reset and expiry checks](spec/integration.md#demo-expiry-and-restart) cover simultaneous cleanup workers, stale requests, rollback and a server killed during a reset. All three apps exercise embedded and standalone Hemocortex.
- [x] D04 [Two-reader live views](spec/integration.md#two-reader-live-views) passed all six app and transport cases in desktop and touch-emulated Chromium. Physical phones and other browser engines remain unverified.
- [x] D05 [Independent restart tutorials](spec/integration.md#independent-restart-tutorials) cover both builds from clean Git checkouts and the three bundled Vamp CLI starters.
- [x] D06 [Self-run examples](spec/integration.md#self-run-examples) link to each app’s GitHub instructions. Clean clones and all three optional Linux user services passed startup and restart checks on loopback. The [local HTTPS rehearsal](spec/integration.md#local-https-release-rehearsal) covered both modes in all three apps. The demonstrations stay on the reader’s machine.
- [x] B01 [Protocol v3](spec/benchmark-v3/protocol.json) fixes the workloads and comparison rules. The [published Blood generator](https://github.com/VampiricHQ/vampiric.dev/tree/85a01bd/benchmarks/database/harness) reproduced all [20 digests](spec/benchmark-v3/inputs.sha256) including the 54-case matrix. These are inputs only.
- [x] B02 [Resource enforcement and HTTP driver](https://github.com/VampiricHQ/vampiric.dev/blob/85a01bd/benchmarks/database/host/CONTROLS.md) recorded 36 exploratory controls across all three apps and resource profiles on embedded and standalone Hemocortex, SQLite and PostgreSQL. The verifier retained 19 failed controls including two HTTP failures. The driver rejects missing limits, untracked database processes, incomplete timings and excessive dispatch delay. The shared development machine produced no scores.
- [x] B03 [The 18 recovery checks](https://github.com/VampiricHQ/vampiric.dev/tree/0f22ecd56bdd369141a1ca125fc6c1fb4e9d00ec/benchmarks/database/profiles) verified 1,800 HTTP actions and 174 additional probes. After process crashes, all six configurations recovered identical logical records for each app. The verifier rejected six deliberately altered archives. These small-fixture checks carry no performance score.
- [x] R01 [Experimental release 0.0.1](releases/0.0.1/) passed the recovery suites and all 18 browser journeys. A second Linux environment recovered the same joined rows and verified all three apps with both server launchers. A fresh download replayed both modes with the [published manifest](releases/0.0.1/manifest.json). SQLite remains the default.
- [x] R02 [Offline recovery](docs/operations.md) verified both journal formats, the SQL page store, upgrades on copies, 15 process interruptions and 3,824 simulated storage checks. [Restored app fixtures](bench/journeys/RESTORE.md) passed in both modes. [Six full-disk trials](docs/pressure.md) recovered and resumed writes. The longer endurance runs are proposed and remain unmeasured.

For B04, [twelve short controls](https://github.com/VampiricHQ/vampiric.dev/blob/b205dae8747a8aca9c781e59efb2f2f4e6003c09/benchmarks/database/host/CONTROLS.md#checks-after-a-clean-restart) replayed 1,200 actions on embedded and standalone Hemocortex, native SQLite and PostgreSQL. Each app recovered the same logical rows across all four configurations.

The [large restart checks](https://github.com/VampiricHQ/vampiric.dev/blob/815cb80ef9c043db4ce5d99380a11b62f53a491e/benchmarks/database/host/CONTROLS.md#large-fixture-restart-checks) recovered 260,029 Nightwire rows, 260,020 Coven rows and 260,031 Fangmates rows with standalone Hemocortex. The first Nightwire export failed and stays excluded. Its rerun missed the proposed p95 threshold.

[MySQL and MongoDB](https://github.com/VampiricHQ/vampiric.dev/blob/a5c60886241a2cbd35a39055793143da88f3d958/benchmarks/database/host/NATIVE.md) now share the app budget. All 18 new quick controls recovered their expected records. A MongoDB read returned 503 on the 512 MiB Nightwire run, excluding it. Three earlier catalog audit failures remain visible.

In a separate [paired Nightwire experiment](https://github.com/VampiricHQ/vampiric.dev/blob/a5c60886241a2cbd35a39055793143da88f3d958/benchmarks/database/host/RANK.md), the server stopped checking unchanged foreign keys on a score update. P95 latency fell from 135.1 to 95.2 ms and from 137.2 to 94.5 ms with the order reversed. Both pairs kept the same sync policy and recovered 260,029 records. Peak memory increased by 10.0 MiB in the first pair and 0.1 MiB in the second. These fixed-load controls carry no capacity score.

The [read and restart verifier](https://github.com/VampiricHQ/vampiric.dev/blob/98829a992c77bf78b012d520f20039036cb91f3a/benchmarks/database/host/VIEWS.md) found a transaction order consistent with the pages and persisted records in all 18 short app and database runs. At [ten actions per second](https://github.com/VampiricHQ/vampiric.dev/blob/98829a992c77bf78b012d520f20039036cb91f3a/benchmarks/database/host/TRAFFIC.md) on one core and 1 GiB, Nightwire and Fangmates each completed 600 of 600 actions on Hemocortex server. Coven lost 171 actions to HTTP 503. Its reopened records matched the acknowledged writes, but missing pages excluded the run.

The [paired Coven experiment](https://github.com/VampiricHQ/vampiric.dev/blob/98829a992c77bf78b012d520f20039036cb91f3a/benchmarks/database/host/COVEN.md) repeated the load with the [indexed integer IN plan](spec/reads.md). The original build completed 439 and 433 of 600 actions. The updated server completed 600 in both runs with no retries. P95 was 71.7 and 70.7 ms. Both runs recovered the same 260,120 records. Peak memory rose in one pair and fell in the other. The original runs remain excluded. The isolated pilots, frozen comparison and adoption decision remain open.

At [512 MiB](https://github.com/VampiricHQ/vampiric.dev/blob/d704af984afe73b59074b0e62db7a6f1976a45cd/benchmarks/database/host/MICRO.md), Coven and Fangmates each completed all 600 scheduled actions. Nightwire reached its memory ceiling and returned two HTTP errors. Sharing read-only snapshots eliminated the ceiling events in two follow-ups. Both recovered 260,174 records and returned every page. The first follow-up remains excluded because the driver was 37.3 ms late. The repeat peaked at 416.4 MiB with a p95 of 76.3 ms. These results do not establish a capacity ranking.

The [B04 campaign runner](https://github.com/VampiricHQ/vampiric.dev/blob/097974b08533d3a9e2c5404b6124c9252118e2d9/benchmarks/database/host/CAMPAIGN.md) now records an ordered journal and checks each measurement against the application build, environment, preflight and workload. [Thirty exploratory windows](https://github.com/VampiricHQ/vampiric.dev/tree/097974b08533d3a9e2c5404b6124c9252118e2d9/benchmarks/database/results/controls-v1) have downloadable per-action breakdowns, including five exclusions.

In a [separate rehearsal with the public apps](https://github.com/VampiricHQ/vampiric.dev/tree/097974b08533d3a9e2c5404b6124c9252118e2d9/benchmarks/database/results/rehearsal-v1), all 18 recovery cases passed. The apps still pinned [e68344c](https://github.com/VampiricHQ/hemocortex/tree/e68344cb275d5faeff741c2b19ef74a5cbe32e75), before the shared snapshot change. At 512 MiB the kernel stopped embedded Nightwire. The server reached the limit with 577 of 600 successful actions. SQLite completed 600. The verifier retained both exclusions and refused a ranking. B04 and B05 still need a consistent candidate, isolated pilots and all six rounds.

The three public examples adopted [shared read snapshots](https://github.com/VampiricHQ/hemocortex/commit/17437aef3e80d4a6dae3296966b1d8513d4c45b0). The [earlier six-provider comparison](https://github.com/VampiricHQ/vampiric.dev/tree/6117ec8acbd8e6e37e1df54aab7f5794cbef2b6a/benchmarks/database/results/snapshots-v1) passed 18 small recovery cases. At the larger Nightwire load only SQLite and PostgreSQL passed all checks. A [separate MongoDB export fix](https://github.com/VampiricHQ/vampiric.dev/tree/6117ec8acbd8e6e37e1df54aab7f5794cbef2b6a/benchmarks/database/results/mongo-export-v1) recovered all 260,174 rows on a fresh run.

The [next development build](https://github.com/VampiricHQ/vampiric.dev/tree/6117ec8acbd8e6e37e1df54aab7f5794cbef2b6a/benchmarks/database/results/seek-v1) narrowed statement rollback copies and added [mixed-direction index seeks](spec/sql.md#mixed-sort-directions). Embedded Nightwire completed 600 of 600 actions with one glibc arena and exceeded the memory limit with the usual allocator. Both server attempts returned HTTP 503 on actions 434 and 557.

The [server trace and four follow-up runs](https://github.com/VampiricHQ/vampiric.dev/tree/d50339eb19c9294d56f819ac3334ded97d2f0c7b/benchmarks/database/results/burst-v1) reproduced both HTTP failures and isolated 14 waits of at least 120 ms in the database loop. The [new server entry point](server/README.md) lets clients wait while the server processes the active writer’s commit. With that launcher in both builds, reducing rollback and index work cut Nightwire p95 from 46.06 to 25.15 ms and from 48.07 to 23.83 ms in reverse order. All four runs completed 600 actions and verified 260,174 records after restart.

[All three published app revisions](https://github.com/VampiricHQ/vampiric.dev/tree/22f4d297b65753224447ad0f7769c43091c42597/benchmarks/database/results/writer-v1#what-survived-the-restart) now use the updated launcher and engine. All 18 small recovery cases passed. For the large Nightwire fixture the server passed at 512 MiB with 24.88 ms p95. PostgreSQL reached 18.45 ms and MongoDB 23.24 ms. Embedded Hemocortex and MySQL ran out of memory. In a separate one-arena check, embedded Hemocortex completed the same work with a 268.9 MiB peak and SQLite with 41.3 MiB. Verify the allocator effect on a second host before recommending a setting. B04 and B05 still need isolated pilots and the full schedule.

In the [Coven and Fangmates comparison](https://github.com/VampiricHQ/vampiric.dev/tree/0d2e4d07f95a2fca93e2f5e230f0b661e540dfcb/benchmarks/database/results/communities-v1/), both Hemocortex modes finished each 600-action run without retries and verified all recovered records. Embedded Coven reached 511.50 MiB, within 0.50 MiB of its limit. On Fangmates a decision took 132.64 ms at p95 embedded and 95.56 ms on the server. Profile that path separately from discovery and match reads. Compare the time spent in queries, transaction syncs and HTTP processing before choosing an optimization. Keep the same budgets and durability settings. These observations cover one fixed load on a shared machine. B04 still needs the isolated capacity trials.

The [Fangmates follow-up](https://github.com/VampiricHQ/vampiric.dev/tree/823fd5bfb2df8ad81ed12d2692c095085e7f7346/benchmarks/database/results/joins-v1/) isolated the session lookup. A successful lookup now visits two rows in the 20,000-visitor fixture. The original plan visited 40,000. Across four pairs the improved plan reduced whole-app p95 by a factor of 1.57 to 1.64 while keeping the commit and recovery paths intact. The largest mean reduction came from loading the page after saving the decision. Next, profile the remaining work in discovery separately from the match list and keep the simultaneous requests in the comparison. These fixed-rate runs leave the B04–B06 and R03–R04 gates open.

The [MySQL follow-up](https://github.com/VampiricHQ/vampiric.dev/tree/c68ba14e6a2cc9d73b45558660070d8bcc03a20e/benchmarks/database/results/mysql-v1/) reproduced memory pressure during import on all three apps. With Performance Schema disabled, MySQL retained the 128 MiB pool, commit flush and binary log sync. Each app finished 600 actions under 512 MiB and verified every record after restart. All 18 small recovery checks passed on the same app revisions. Keep the earlier exclusions visible. The new one-minute trials establish that this MySQL configuration can handle the fixed load. B04 still requires isolated pilots and balanced rounds before comparing capacity.

The [Nightwire append experiment](https://github.com/VampiricHQ/vampiric.dev/tree/7a2519f4f468c0acea7aefae2df5cff3f76b6437/benchmarks/database/results/appends-v1/) changed the writer and kept the load generator fixed. The earlier embedded build ran out of memory twice. Both updated attempts completed with the usual allocator. On the server, reply p95 improved by factors of 1.99 and 1.69. Vote latency moved in the other direction. Profile the indexed score update and keep the slower votes and second-pair p99 visible.

The [Nightwire vote follow-up](https://github.com/VampiricHQ/vampiric.dev/tree/0726359f74263bbe31170147f35dd1a95effc4ef/benchmarks/database/results/votes-v1/) keeps one private row for an eligible indexed score change. All eight repeat runs finished 600 actions and verified 260,174 records after reopening. Vote p95 improved by 1.92–1.94× embedded and 1.02–1.44× on the server. Two votes arriving together still took about 8% longer on average on the server, with more time spent on the follow-up page. Measure the wait for a read after both submissions and separate queueing, snapshot creation and query work. Preserve the earlier 503 and late driver as exclusions. These fixed-load experiments leave B04–B06 and R03–R04 open.

The [driver controls](https://github.com/VampiricHQ/vampiric.dev/tree/7a2519f4f468c0acea7aefae2df5cff3f76b6437/benchmarks/database/results/client-pool-v1/) exercise the revised 16–64 client pool. Neither the quick controls nor the single-rate app measurements count as B04 pilots. Confirm driver headroom on the isolated host before starting the full study.

The [30 December recovery checks](https://github.com/VampiricHQ/vampiric.dev/tree/32aee2c2172b7ba8baca4eb289979621f5925fd7/benchmarks/database/results/qualification-v1/) tie the public app revisions to [4e07c23](https://github.com/VampiricHQ/hemocortex/tree/4e07c238b1190094b04fd7dcc5ac42a7da5bd6d0). All 18 browser journeys, six simultaneous-like checks, three worker handoffs and 18 process-crash checks passed. Run [Nightwire](https://github.com/VampiricHQ/nightwire#run-locally), [Coven](https://github.com/VampiricHQ/coven#run-locally) and [Fangmates](https://github.com/VampiricHQ/fangmates#run-locally) on your own machine. B04 still needs a new run on an isolated host. The [driver](https://github.com/VampiricHQ/vampiric.dev/blob/7ca7eca84d4638e4ef896ce79d00de56a1308209/benchmarks/database/host/CAMPAIGN.md) checks the builds before reserving a measurement and records missed performance criteria by round. B05 and R04 remain unproven.

The [duplicate vote investigation](spec/performance.md) resolved the earlier simultaneous vote slowdown in two paired server comparisons. With a reader already active, the median duplicate commit fell from 1.633 to 0.926 ms while keeping both syncs. The complete paired action improved by factors of 1.70 and 1.60. The overall p95 and CPU results were mixed. These development runs cover Nightwire on one budget. They cannot replace the isolated B04 trials or establish eligibility for adoption.

The [updated app revisions](bench/journeys/results/readers/) now use that engine in both builds. Six local browser journeys, two simultaneous-like checks and six restores passed. Each repository includes its own local run instructions and optional systemd setup.

The [benchmark runner](https://github.com/VampiricHQ/vampiric.dev/blob/f92a06bced93928e293df07f086091dd5f7506e3/benchmarks/database/host/CAMPAIGN.md) now checks nine database executables and the MySQL socket path before reserving a trial. The [read-order tests](https://github.com/VampiricHQ/vampiric.dev/blob/f92a06bced93928e293df07f086091dd5f7506e3/benchmarks/database/harness/visibility_tests.blood) reproduce a valid 2,000-action Nightwire history that exhausted the earlier search. The updated verifier also replayed 18 recorded histories covering 1,800 actions and 2,280 transactions. In a [separate offline export test](https://github.com/VampiricHQ/vampiric.dev/blob/f92a06bced93928e293df07f086091dd5f7506e3/benchmarks/database/host/BUNDLE.md), 54 simulated interruptions produced a reproducible archive with no scores. Changing the CSV and replacing its checksum still failed replay. B04 and B05 remain open until real trials run on an isolated host and their evidence is published.

The [development build after the duplicate vote change](releases/candidates/bc7a0a4/) passed both recovery suites and six disk exhaustion checks. Two isolated Ubuntu replays verified all three apps with both launchers. The [matching app and driver records](https://github.com/VampiricHQ/vampiric.dev/tree/602e1088c0b4556a87a3a7fcd63e2f37df74b763/benchmarks/database/results/qualification-v2) now cover 18 browser journeys, six simultaneous-like races, three worker handoffs and 18 process crashes across 1,800 scheduled actions. A separate driver rebuild reproduced the executable digest. These are correctness results. B04 still needs capacity pilots and measured windows on an isolated host. B05, B06, R03 and R04 remain open.

The [candidate review](releases/candidates/bc7a0a4/decision.md) matched all three public application builds. It found no measured windows and left Hemocortex opt-in. The [static report exporter](https://github.com/VampiricHQ/vampiric.dev/blob/45eb6a37120a08d8a031526fcd68372f76074959/site/README.md#capacity-study) now accepts reviewed per-load summaries. Private test data exercised 117 pages, a missing baseline and a rejected CSV change. Those tests supplied no database scores. Publish the capacity pages only after independent replay of the actual study.

## What counts as a win

Test the same user journeys with Hemocortex embedded, Hemocortex server, SQLite, PostgreSQL, MySQL and MongoDB. Count the app and its database together under **1 core / 512 MB**, **1 core / 1 GB** and **2 cores / 4 GB**. A machine that cannot finish a trial earns a published explanation.

Changing the default requires outperforming **both SQLite and PostgreSQL across all three apps**. The proposed [scoring protocol](roadmap/07-benchmarks.md#b05-recalculate-every-result-from-public-evidence) evaluates each Hemocortex mode separately. That makes 36 direct comparisons. Higher sustained throughput, lower p95 latency and lower peak memory must coexist with equivalent durability and correct results. Review the numerical thresholds before capturing scored measurements.

An experimental release can miss the speed target. A failed durability test blocks that release. Missing evidence, a tie or a missed performance target keeps the current default. R04 records the outcome for review and never migrates an existing app automatically.
