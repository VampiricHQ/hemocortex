# Performance investigation log

## 30 December 2026 · Sharing durable flushes

The [group commit study](../bench/commits/sync/) compares the same writes under both builds. Eight eligible embedded autocommits share one stable journal sync and one directory sync. In the final six alternating pairs, pooled p99 for all eight writes fell from 24.204 to 4.342 ms. Time in sync calls at p99 fell from 21.650 to 3.942 ms. With eight simultaneous clients, server reply p99 fell from 20.322 to 6.032 ms. Single-client results varied. One embedded write took 4.320 ms at p99, up from 4.014 ms. An individual flush can still stall. See the [publication rules](format.md#group-commit) and [process death tests](../engine/journal_process_tests.blood).

## 30 December 2026 · Write latency under long reads

The [controlled comparison](../bench/commits/tails/) records 29,440 durable writes in two schedules. In the longer schedule, p99 for a fixed-width update with a reader open fell from 10.659 to 1.637 ms. The slowest observed write across five workloads fell from 68.535 to 45.875 ms. Individual maxima for ordinary inserts and ranked updates increased. The [reliability checks](write-reliability.md) cover disk exhaustion, process termination, snapshot isolation and remaining risks.

## 30 December 2026 · Fresh indexed posts

The [insert comparison](../bench/commits/inserts/) isolates the work of adding a post when a reader still needs the old table. The earlier [HTTP investigation](https://github.com/VampiricHQ/vampiric.dev/tree/d3955694e7fad6bae2a774789944b19133d16c63/benchmarks/database/results/deferred-pages-v1) also found long pauses when a POST was the only outstanding action. The controlled experiment measures both schedules.

A first append can now keep one insertion position per index. A short-lived reader can use the inverse edits of a committed writer. The [snapshot rules](sql.md#statement-rollback-inside-a-transaction) explain when the engine must still copy a complete version. Both changes leave the journal, sync ordering and acknowledgement rules intact. The [process tests](../engine/journal_process_tests.blood) stop the native release child at seven points each for an autocommit update, a single indexed insert and a two-row insert. Each insert holds the previous version open through acknowledgement.

The median time spent by the writer fell in all six rounds for both schedules. With a reader active, the pooled median fell from 9.118 to 0.855 ms. Without an overlapping reader it fell from 1.439 to 0.857 ms. Disk waits remain variable. Even a much faster statement cannot eliminate a slow stable sync.

## 30 December 2026 · Nightwire duplicate votes

[How to run Nightwire](https://github.com/VampiricHQ/nightwire#run-locally) · [Commit measurements](../bench/commits/duplicates/) · [HTTP trials, graph and replay commands](https://github.com/VampiricHQ/vampiric.dev/tree/f27d111a185531dda482ceb07afed42a8067c328/benchmarks/database/results/duplicates-v1/)

### Why this case

An [earlier experiment](https://github.com/VampiricHQ/vampiric.dev/tree/0726359f74263bbe31170147f35dd1a95effc4ef/benchmarks/database/results/votes-v1/) sped up score changes but increased average latency for simultaneous votes on the server by about 8% in both pairs. The increase was concentrated in the page following the form submission. Both requests submit the same vote key. The first inserts one vote and updates one score. The other reaches `ON CONFLICT DO NOTHING`.

The server serializes database operations from its connections. The page can open a read transaction while the duplicate is committing. With a reader active, even an unchanged immediate writer used to copy the whole catalog before publication and free one copy when the last old reader finished. The prediction was that those two intervals would shrink for overlapping reads, while stable sync time and control runs without an overlapping read would change little.

### Change and limits

The [engine change](https://github.com/VampiricHQ/hemocortex/commit/bc7a0a4cf82acad02de6f2f0d74998df6f2be4f8) is confined to [private edits](../engine/writer.blood) and [publication](../engine/database.blood). It operates only on the logical SQL journal and only when the following conditions hold together.

1. The immediate writer still has a partial snapshot and a reader of the current version is active.
2. Every edited table has only an append suffix and every suffix is empty. This rules out a changed row, an actual append or an update to another table in the transaction.
3. None of the edited tables contains an identity column. A skipped row can consume an identity before the conflict is detected.

The database still serializes the mutation and advances its durable sequence. Publication still requires the existing syncs. Only after publication can current read-only transactions follow the identical catalog to its new sequence. Readers of older versions and deferred writers keep the original base sequence. A later real change retains the shared predecessor as usual.

Incorrectly recognizing a changed row as a duplicate could expose inconsistent snapshots or discard an update. The [regressions](../engine/writer_replay_tests.blood) cover both, check the stale writer conflict and inject a sync failure. To revert the optimization, select [the measured baseline](https://github.com/VampiricHQ/hemocortex/tree/129a5efde4be6102da9ac1737eb0c5840225c427) in a fresh build. The journal format and wire protocol are unchanged.

### Evidence

The targeted test first failed because the original writer retained one extra catalog. The two versions together ran the [768-commit experiment](../bench/commits/duplicates/). With an active reader, median durable commit time fell from 1.633 to 0.926 ms and median reader close fell from 0.610 ms to under 0.001 ms. Without that reader, commit medians differed by 0.3%. One 22.25 ms journal sync on the new engine made the control mean worse. All samples remain in the archive.

For the [four server trials](https://github.com/VampiricHQ/vampiric.dev/tree/f27d111a185531dda482ceb07afed42a8067c328/benchmarks/database/results/duplicates-v1/), the only binary that changed was the database process. Mean redirected GET latency improved by factors of 6.59 and 5.92. The complete paired vote improved by factors of 1.70 and 1.60. Overall p95 fell 2.6% in the first pair and rose 1.5% in the second. The 12 simultaneous actions per trial are a small subset of the 600 actions. The application traces establish overlap, while the engine test controls exactly when a reader opens.

### Running the updated applications

After the fixed-client comparison, we updated the [Vampiric adapter](https://github.com/VampiricHQ/vamp_hemocortex/tree/6f7f7bc57bc3c814ec057a7799df56be6ad95093) and each application's dependencies. All [six local browser journeys, two simultaneous-like checks and six restores](../bench/journeys/results/readers/) passed. To try it locally, follow the setup guide for [Nightwire](https://github.com/VampiricHQ/nightwire#run-locally), [Coven](https://github.com/VampiricHQ/coven#run-locally) or [Fangmates](https://github.com/VampiricHQ/fangmates#run-locally).

These exploratory measurements do not count toward a performance gate. The [six-configuration recovery archive](https://github.com/VampiricHQ/vampiric.dev/tree/32aee2c2172b7ba8baca4eb289979621f5925fd7/benchmarks/database/results/qualification-v1/) remains evidence for its original builds only. Before a scored study, repeat the [full checks](https://github.com/VampiricHQ/vampiric.dev/blob/f27d111a185531dda482ceb07afed42a8067c328/benchmarks/database/host/CAMPAIGN.md) on the selected candidate and isolated host. Compare all three applications and all three resource budgets.
