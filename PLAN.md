# Hemocortex

Build a relational database from the ground up in Blood for applications with limited CPU and memory. Hemocortex must outperform both SQLite and PostgreSQL across all three example apps before it can become Vampiric’s default.

The [engineering roadmap](ROADMAP.md#milestones) covers 13 milestones and 80 tasks. The [first seven tasks on the path to N02](ROADMAP.md#what-to-prove-first) test whether the same small transaction can survive a restart across both builds. The [product priorities](ROADMAP.md#product-priorities) extend that test to recovering a complete application record with its files. The [adoption review](roadmap/08-releases.md#r04-decide-whether-new-vampiric-apps-should-default-to-hemocortex) uses separate evidence from the three apps.

## In scope

- Create a public Hemocortex repository separate from Vampiric Web.
- Implement storage, indexing, query execution and transactions in Blood.
- Ship both an embedded library and a standalone server in the first public prototype.
- Require full transaction durability and crash recovery in both builds from the first prototype. Implement a custom on-disk format, write-ahead log, atomic commit and rollback in Blood.
- Provide an opt-in Vampiric database extension. Keep current defaults during testing.
- Publish three independent vampire-themed Vampiric apps, each in its own public repository with its own schema, fixtures, tests and setup guide. Use them to test both the framework and its database adapters.
- Publish the three working demos as independent GitHub repositories with run instructions. Link the static Vampiric site to each guide. Use real Hemocortex reads and writes, fictional accounts, private data and automatic resets on the reader’s machine.
- Feature Hemocortex on vampiric.dev. Publish benchmarks against PostgreSQL, MySQL, MongoDB and SQLite using the same three Vampiric applications.
- Publish a feature roadmap that distinguishes experiments from supported features.

## Architecture

**One engine, two builds from the start.** The library runs inside a Vampiric application. In server mode a dedicated Blood process runs the same engine and handles requests from multiple clients. Both builds must work in the first public prototype.

**Proposed connection model.** Select the mode through the `vamp_hemocortex` extension at startup. Keep the models, application queries and transaction rules the same. Start the server on loopback for local tests. Use two independent clients to verify that committed changes become visible and that disconnecting during an uncommitted transaction releases its resources and rolls back its writes.

**Proposed concurrency tests.** Independent votes should be able to make progress at the same time. Simultaneous mutual likes should produce exactly one match. Test both inside one process and across client connections.

### Why this matters for Vampiric

Vampiric’s [worker tests](https://github.com/VampiricHQ/web/blob/main/roadmap/04-server.md#s03-dispatch-journal-requests-off-the-reactor) already exercise SQLite write contention. Its [cross-process tests](https://github.com/VampiricHQ/web/blob/main/roadmap/04-server.md#s09-propagate-invalidations-between-processes) use PostgreSQL to share committed changes between two servers.

[SQLite in WAL mode](https://sqlite.org/wal.html) permits one writer at a time. [DuckDB’s embedded engine](https://www.duckdb.org/docs/2.0/connect/concurrency) shows that multiple writers can work inside a single process. [PostgreSQL’s server model](https://www.postgresql.org/docs/current/tutorial-arch.html) addresses a separate need by letting clients on different hosts share one database.

## Transaction durability and crash recovery

Both builds must preserve every acknowledged commit after a crash. A transaction either takes effect in full or leaves no changes. Recovery must restore consistent rows, indexes and constraints, even if another crash interrupts recovery.

### Proposed acceptance test

Start with one like in Fangmates. Save the reciprocal like and the new match together in one transaction. Interrupt the process that owns the database at each point below, reopen the files and check the result through the app and the engine.

| Interruption | Required result |
| --- | --- |
| Before commit starts or after rollback | Only the original like exists. |
| During commit, before the client receives a reply | Either the original like alone or both likes and one match. The client must be able to check the outcome before retrying. |
| After the client receives success | Both likes and exactly one match survive. |
| During a checkpoint or recovery | Reopening again preserves the same committed state without duplicating any change. |

Repeat the request using the same pair of profiles. It must never create a second match. Test a disconnected server client separately from a crashed server.

### Proposed storage safeguards

Use one owner per database file. Hold an exclusive file lock while the embedded app or server owns it. This still allows concurrent transactions within the engine. Reject a competing owner before it can change the files.

Make the commit record and all preceding transaction records durable before reporting success. Keep enough log history to recover until the replacement checkpoint and its metadata are durable. A failed sync must never produce a success response. Distinguish an incomplete final write from corruption of committed data. Report unexplained corruption instead of silently discarding data.

Blood 0.0.24 provides `std.sys.Fs` locking, positional I/O, `std.os.SyncMode.Stable` and directory sync. Test abrupt process exits and simulate loss of unsynced writes, partial writes, failed syncs and disk exhaustion. Document the tested filesystems and assumptions about storage honoring flushes. Process termination alone cannot establish power-loss safety.

Run Blood’s `std.sim.sim_fs_cut_sweep` through `std.sys.SimFs` to interrupt storage operations at repeatable points. Separately, adapt the [Journal restart tests](https://github.com/VampiricHQ/web/blob/main/framework/test/journal_smoke_tests.blood) to terminate the embedded app or server at known commit stages. Track successful responses outside the database process so recovery can be checked independently.

## Vampiric compatibility

Blood 0.0.24’s `sql.Db` receives SQL text and bound values. Its dialect choices are SQLite, PostgreSQL, MySQL and DuckDB. The extension needs to support a documented subset of one dialect in either deployment mode.

Vampiric’s existing tests offer three starting points. The [adapter tests](https://github.com/VampiricHQ/web/blob/main/framework/web/database_tests.blood) check bound values and constraints. The [paging tests](https://github.com/VampiricHQ/web/blob/main/framework/journal/test/query_tests.blood) check stable ordering. The [transaction tests](https://github.com/VampiricHQ/web/blob/main/framework/journal/test/transaction_tests.blood) check nested rollback and notifications after commit.

## Example applications

Each app must run from a fresh checkout without the other two apps or a shared account service. Use fictional data and common testing conventions. The public repositories are [Nightwire](https://github.com/VampiricHQ/nightwire), [Coven](https://github.com/VampiricHQ/coven) and [Fangmates](https://github.com/VampiricHQ/fangmates).

| App | What a visitor can try | What the tests prove |
| --- | --- | --- |
| Nightwire, a community forum | Submit a link, vote, reply to a comment and page through ranked stories. | Only one vote counts per member and story. Tied stories have a stable order. Replies stay in the right thread. |
| Coven, a social network | Accept a friendship, publish a friends-only post and remove the friendship. | The post disappears from the former friend’s feed and direct lookup. Other friends retain access. |
| Fangmates, a matching app | Like or pass on fictional adult profiles. Two mutual likes create a match. | Simultaneous likes and repeated requests create one match. A one-sided like cannot open a conversation. |

## Hemocortex on vampiric.dev

Feature both Hemocortex builds alongside PostgreSQL, MySQL, MongoDB and SQLite. Show six configurations for each of the three apps. Keep embedded and server results separate. The comparison measures the whole Vampiric application, including its connector and database.

### Proposed website experience

Link a dedicated Hemocortex page from the homepage and benchmark index. Explain the two builds, experimental status and how to try the apps. Let readers choose an app, action, dataset size and resource limit, then compare results at the same concurrency. Show the run date, versions, method, raw measurements and reproduction commands next to the charts.

### Proposed benchmark method

1. Run the same Vampiric release and app revision for every backend. Replay a fixed sequence of HTTP requests against equivalent fictional data. Include feed reads and friendship changes in Coven, simultaneous likes and match creation in Fangmates, and ranked pages and competing votes in Nightwire.
2. Check responses and final database state against expected outcomes. Validate permissions, ordering, unique votes and atomic matches before comparing speed. Report failures, skipped runs and unsupported cases explicitly. Require passing runs on all six configurations before claiming a complete comparison.
3. Allow each backend its own schema, indexes and queries. Publish those differences, durability guarantees, connection limits and retry policies. Compare equivalent guarantees together. Run on isolated machines or under matched resource limits without public demo traffic.
4. Apply one CPU and memory budget to the app and all its database processes combined. Run the load generator separately. Warm up, repeat trials in varied order and publish the spread. Count completed user actions per second, latency at the median, 95th and 99th percentiles, errors, retries, CPU time, peak memory and disk footprint. Separate database timings from end-to-end latency.
5. Preserve raw runs with revision identifiers, machine details, seeds and configuration. Generate charts only from validated measurements. A missing result must never appear as zero.

### Proposed verification and publication

Keep the database results separate from the [existing HTTP report](https://github.com/VampiricHQ/vampiric.dev/tree/main/benchmarks/http). Start each trial with fresh processes and reset fixtures. Record the actual backend, version and durability settings at startup. Include retries in the time a visitor waits for a completed action. Reopen the database after each write workload and verify the committed results.

Adapt the [Blood verifier](https://github.com/VampiricHQ/vampiric.dev/blob/main/benchmarks/http/harness/verify.blood) to reconstruct the expected runs and recalculate summaries from raw samples. Have the site build verify the published JSON and CSV against their recorded digests. Generate the charts and homepage figures from the same verified dataset.

### Benchmark resource profiles

Focus the public comparison on resource-constrained systems. The Vampiric app and its database share each CPU and memory budget.

| Profile | CPU | Memory |
| --- | --- | --- |
| Micro | 1 core | 512 MB |
| Small VPS | 1 core | 1 GB |
| Standard VPS | 2 cores | 4 GB |

Three apps, six database configurations and three profiles give 54 combinations before varying the workload, dataset size, concurrency or repetition. Report when a configuration cannot start or finish a workload within its budget.

### Connector work

Vampiric’s [database test matrix](https://github.com/VampiricHQ/web/blob/main/roadmap/05-data.md#d03-run-one-model-suite-on-sqlite-and-postgresql) covers SQLite and PostgreSQL. The three apps use [vamp_mysql](https://github.com/VampiricHQ/vamp_mysql) with [MySQL-specific migrations](spec/integration.md#five-working-app-configurations).

The [native MongoDB models](spec/integration.md#native-mongodb-models) use [vamp_mongodb](https://github.com/VampiricHQ/vamp_mongodb) with pooled connections, indexed queries and transactions. The [18 application journeys](bench/journeys/) exercise the same forms and permissions on all six configurations, including MongoDB. Keep the full workflows in timed comparisons.

## Developer experience

With [Vamp CLI 0.0.2](https://github.com/VampiricHQ/cli/releases/tag/v0.0.2), `vamp new garden --full-stack --hemocortex --no-wasm` generates an app with [provider selection](spec/integration.md#generated-vampiric-provider) for the CLI, migrations and HTTP workers. SQLite remains the default. Choose a new `.hcx` file for embedded use or a trusted loopback server for standalone use.

In an existing app, preview `vamp add hemocortex --dry-run` before running `vamp add hemocortex`. This installs the [experimental adapter and a starter](spec/integration.md#installing-the-adapter-and-examples) and leaves the app’s existing database selection and data in place. The [extension guide](https://vampiric-web.voxel-north-technologies-inc.workers.dev/ecosystem/hemocortex/) also covers installing the tagged package directly with Blood.

For a complete example with sample data, follow the [restart tutorials](spec/integration.md#independent-restart-tutorials). The 0.0.2 CLI downloads pinned versions of Nightwire, Coven and Fangmates. The independent repositories include later live views and database changes.

## Local demonstrations

The static [framework site](https://github.com/VampiricHQ/vampiric.dev/blob/main/site/README.md) directs readers to the GitHub setup guides for [Nightwire](https://github.com/VampiricHQ/nightwire#run-locally), [Coven](https://github.com/VampiricHQ/coven#run-locally) and [Fangmates](https://github.com/VampiricHQ/fangmates#run-locally). Each app runs on loopback with local storage. There is no public demo service or remote account requirement.

Choose embedded Hemocortex for the quickstart or follow the separate server walkthrough. A [local systemd user service](spec/integration.md#self-run-examples) is optional. Restarting with the same database keeps unexpired data. Resetting restores the fictional starting data.

### Visitor experience

**Private sandbox by default.** Each visitor gets an independent copy of the fictional data. They can switch characters to see both sides of an interaction and reset their own sandbox. In Coven, one character sends a friend request, another accepts it and the first shares a friends-only post.

**Shared playground by choice.** Two browser profiles on the same machine can join a common space and interact in real time as fictional characters. Show which mode is active and who can see an action before the visitor posts. Joining leaves the private sandbox intact. Returning to it restores the visitor’s own progress.

### Checks for local sharing

Use the same [visibility rule](https://github.com/VampiricHQ/web/blob/main/roadmap/CONVENTIONS.md) for feeds, direct links and live updates. Give shared visitors distinct identities, provide reporting and moderation controls, cap storage and request volume, and show when the shared data will reset. A visitor can reset only their own private sandbox.

Vampiric’s [current event streams](https://github.com/VampiricHQ/web/blob/main/framework/server/streams.blood) publish refresh notices on public topics. Have the server select a separate audience for each sandbox and the shared playground. Send a refresh notice only after commit, then recheck access when fetching the updated page. End the previous subscription when a visitor changes modes or resets.

Extend the [two-reader test](https://github.com/VampiricHQ/web/blob/main/framework/test/browser/live_posts_tests.blood) using Nightwire. A private vote must send no notification and change no data for the other visitor. After both opt in, a shared vote must count once, including when one visitor disconnects and catches up on reconnect. Verify that leaving stops shared notifications and that a private reset preserves the shared score and the other visitor’s data.

The existing [browser checks](https://github.com/VampiricHQ/web/blob/main/framework/test/browser/README.md) verify automatic refresh in a dedicated WebKitGTK host. Verify automatic updates and reconnects in ordinary desktop and mobile browsers before advertising live interaction. Keep manual refresh available.

## Proposed first public milestone

Give each app one complete workflow on both builds and compare correctness across all six configurations. Require the durability tests above to pass on both builds. Keep the prototype experimental. The [release plan](roadmap/08-releases.md) separates the opt-in prototype from local demo verification, scored performance runs and a later decision on Vampiric’s default.

## Criteria for becoming Vampiric’s default

**Performance target.** Hemocortex must beat both SQLite and PostgreSQL on Coven, Fangmates and Nightwire. Publish results for each app so that a win on one cannot hide a loss on another. This target governs a future change to Vampiric’s default. The first prototype remains opt-in while testing continues.

**Reliability first.** Both builds must pass correctness and recovery tests. Proposed additional checks include restoring backups and running sustained mixed workloads without lost commits or inconsistent results. Keep existing applications on their selected database.

### Proposed scoring method

Publish the workload mix, dataset sizes, load levels and acceptable error rate before measuring. Score each Hemocortex build separately against both baselines on every resource profile. Use the same durability guarantees and include the database server in total resource use.

- Measure maximum sustained successful actions per second within the same latency and error limits.
- At the same offered load, compare 95th percentile response time and peak memory for the application and database together. Include retries in response time.
- Require higher throughput, lower latency and lower memory use than both baselines. Repeat trials and report uncertainty. A tie, missing result or difference within measurement noise leaves the win unproven.

For example, if Nightwire serves more votes per second but uses more memory than SQLite on the 512 MB profile, publish both results and keep Hemocortex opt-in. [B01–B05](roadmap/07-benchmarks.md) propose a numerical margin and repeated trials for review before measurements begin.
