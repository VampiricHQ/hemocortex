# Release decisions and continued development

[Roadmap](../ROADMAP.md) · [Performance target](../PLAN.md#criteria-for-becoming-vampirics-default)

The prototype can ship with published limitations. It cannot skip the agreed durability tests. The later performance decision applies to the default for new Vampiric apps. A successful demonstration, a fast microbenchmark or a release tag alone never changes that default.

## R01 Release the opt-in prototype with reproducible evidence

**Verified work.** [Experimental release 0.0.1](../releases/0.0.1/).

**Requires** N04 V05 A07

**Files** In `hemocortex`, `README.md`, `CHANGELOG.md`, `spec/support.md` and `releases/<version>/manifest.json`. In each companion repository, the release guide and dependency locks.

1. Build the library and standalone server from a clean checkout. Record the Blood toolchain, host, build commands, artifact versions, file format, wire version and tested operating systems. List the extension, framework and three independent app revisions.
2. Run both native recovery suites and all 18 app/provider journeys. Include an actual bound insert, join, invalid foreign key, rollback, a committed write followed by restart and an ownership handoff. Confirm all setup instructions from an empty directory.
3. Publish the experimental support table, known limits and exact commands with the release candidate. Check a fresh consumer can install the same locked inputs before promoting public artifacts. Keep the previous working manifest available.

**Verify** Have a second clean environment replay an embedded and standalone commit, recovery and each app’s primary workflow from the manifest. Check the artifact versions and compare recovered logical records. Require passing evidence for both builds, the extension and the three apps. Record failures openly.

**Stop** No default change, public database listener or general production claim. If an acceptance case fails, keep the affected artifact experimental and the milestone open.

## R02 Prove restore, capacity and upgrade behavior

**Verified work.** [Offline recovery](../docs/operations.md).

**Requires** R01

**Files** In `hemocortex`, `engine/backup.blood`, `tools/maintenance/`, `test/{restore,upgrade,soak}_tests.blood` and `docs/operations.md`. In the three apps, disposable release fixtures.

1. Start with an offline backup under exclusive ownership after a verified checkpoint. Include the manifest, schema, required log segments and integrity metadata. Restore into a new empty location. Check every index and record, then compare app outcomes at the captured commit position.
2. Rehearse upgrading a copy of the previous format fixture. Test an unsupported newer file, a damaged backup and an interrupted conversion. Preserve the original. Specify when rollback requires restoring a compatible snapshot and how to account for writes since it was taken.
3. Propose a 24-hour mixed read/write soak per mode on the 1 GB profile plus pressure runs at 512 MB and 4 GB. Include a slow reader, connection churn, bounded overload, a full disk, restart and cleanup. Track memory, file size, pending operations, checkpoints and acknowledged commits.

**Verify** Restore a valid backup into both builds one at a time. Confirm a broken backup cannot replace live state. Report recovery duration, last recovered transaction and remaining capacity. Require zero lost acknowledged writes, duplicate matches, leaked private records or unexplained consistency errors. Verify service resumes after pressure clears.

The embedded journal engine now exposes `LiveStore.backup_live`. The capture keeps one committed prefix while an ordinary write can commit during archive output. The native tests cover legacy and marker journals, competing captures, uncertain publication, byte and time bounds, and interrupted output. The archive uses the existing offline verifier and restore path. Qualify the adapter pin, scheduled encrypted copies, and a production-capacity recovery rehearsal before enabling hosted catalogue backups.

**Stop** No live rollout if recovery requires deleting unexplained data, an untested manual repair or an unavailable source tree.

## R03 Improve measured bottlenecks without weakening guarantees

**Requires** B06 R02

**Files** In `hemocortex`, `bench/`, `engine/`, `server/`, `test/regressions/` and `spec/performance.md`. In `vampiric.dev`, a new versioned results directory per candidate.

1. Start with a losing or uncertain B05 case. Trace query plan, page misses, allocations, log bytes, sync waits, lock conflicts and transport overhead. Retain a reproducible baseline at the same revision and resource limits. If all targets pass, reproduce the narrowest win independently.
2. Change one measured cause at a time. Candidate experiments include reducing row copies, a covering index, batching durable commits behind one stable sync or improving page eviction. State the prediction, the downside and how to revert it. Re-run the matching correctness and fault tests before timing.
3. Freeze the candidate before running the complete B01–B05 protocol again. Retain both wins and regressions. Repeat R01 and R02 checks for the exact release candidate. Store new evidence separately and refresh the B06 report for the candidate under review.

**Verify** A second maintainer can recover the baseline and reproduce the change from the recorded revisions. Compare all apps and budgets. A throughput increase with a missed durability test, invalid trial, larger unexplained error rate or uncounted helper process fails review.

**Stop** Finish the experiment even if the score remains below target. Revert failed optimizations or retain them on an experimental branch. Never relax the original scoring rules after seeing results.

## R04 Decide whether new Vampiric apps should default to Hemocortex

**Requires** R03 B06 D06

**Files** In `hemocortex`, `releases/<version>/decision.md` and the support table. In `vampiric-web`, generated configuration, provider selection tests and release notes only after a separate adoption decision.

1. Match the evidence to the final engine, adapter, apps and benchmark protocol. Verify correctness, crash recovery, backup, restore and installation before considering speed. Review the actual shared and private demo behavior. Record unresolved operational risks.
2. Evaluate 36 direct comparisons from two builds, two baselines, three apps and three budgets. Apply the predeclared B05 rule to every comparison. Display each unmet criterion beside the relevant report. Keep MySQL and MongoDB results public alongside the two decision baselines.
3. Record a decision of “stay opt-in” or “eligible for adoption review”. For a passed candidate, propose the default mode for new projects, a release transition and a tested way to select the previous provider. Require explicit adoption approval before shipping the change.

**Verify** Replay the decision from archived evidence. Inject one missing baseline and one losing memory result into separate copies. Both must keep the current default. Test existing app locks, explicit database choices and new app creation with the proposed change and after reverting it.

**Stop** Keep the current default on a tie, incomplete evidence, regression or unmet target. Never convert an existing database as a side effect of upgrading Vampiric.
