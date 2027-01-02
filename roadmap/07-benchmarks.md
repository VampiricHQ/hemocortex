# Compare the same Vampiric apps on small servers

[Roadmap](../ROADMAP.md) · [Resource limits](../PLAN.md#benchmark-resource-profiles)

Measure what a visitor can do within a fixed budget for the whole application. The [brief](../PLAN.md) fixes the competitors and hardware profiles. The workload sizes, timings and scoring rules below are proposals to freeze before collecting results. All paths in this chapter are relative to the `vampiric.dev` repository. Use Blood 0.0.30 for the harness, verifier and site logic.

## B01 Freeze the workloads and comparison rules

**Verified work.** [Protocol v3](../spec/benchmark-v3/protocol.json).

**Requires** F03

**Files** `benchmarks/database/{README.md,protocol.json}`, `benchmarks/database/harness/{fixtures,trace,trace_tests}.blood`.

1. Define one reproducible HTTP trace per app. Use 100 fictional adults and 1,000 related records for quick checks. Score a larger fixture with 10,000 adults and 250,000 related records per app. Publish counts by entity, seed, timestamps, popular accounts and expected starting state. Keep the same logical records across schemas.
2. Shuffle blocks of 100 actions deterministically. In Nightwire read 70 ranked pages, cast 20 votes and post 10 replies. In Coven read 70 feeds and 10 posts, change 10 friendships and publish 10 posts. In Fangmates read 60 discovery pages, submit 30 decisions and open 10 matches. Include competing votes and simultaneous reciprocal likes. Define expected refusals separately.
3. Freeze the run order, load search, durability requirements and B05 scoring rules in the protocol. Record its digest with each run. Reserve a separate manifest for the exact software revisions tested.

**Verify** Generate the fixtures and traces twice. Compare digests, action counts, ordering and target IDs. A different seed must change the trace while preserving the mix.

**Stop** Keep exploratory runs separate. A change to the scored mix or scoring rules requires a new protocol version and a fresh comparison.

## B02 Bound the whole application and drive real requests

**Verified work.** [Resource enforcement and HTTP driver](https://github.com/VampiricHQ/vampiric.dev/blob/85a01bd/benchmarks/database/host/CONTROLS.md).

**Requires** B01

**Files** `benchmarks/database/harness/{package.blood,main.blood,host.blood,driver.blood,driver_tests.blood}`. Reuse the process lifecycle in `benchmarks/http/harness/main.blood`.

1. Launch fresh release processes with disposable storage. On one quiet Linux host put the app, workers, database and any helpers in one cgroup per trial. Apply 1 core with 512 MB, 1 core with 1 GB or 2 cores with 4 GB. Record exact byte limits, CPU affinity, swap policy, filesystem and hardware. Reserve separate cores for the load generator.
2. Schedule arrivals independently of completions. Use real sessions and forms. Time a logical action from its scheduled arrival through queueing, retries and the final response. Count each action once. Record the offered rate, active requests, client lag, errors, timeouts and retry count. Measure database calls separately.
3. Capture total CPU time, peak cgroup memory including charged file cache, disk footprint including logs, and memory limit events. Separate startup and fixture preparation from timed measurements.

**Verify** With a controlled slow responder, prove that delayed actions still count, a retry adds latency and an overloaded generator invalidates the trial. Verify an auxiliary database process contributes to the combined peak.

**Stop** Refuse an unenforced budget, an untracked server or any target using live demo traffic.

## B03 Prove equivalent outcomes before scoring

**Verified work.** [The 18 recovery checks](https://github.com/VampiricHQ/vampiric.dev/tree/0f22ecd56bdd369141a1ca125fc6c1fb4e9d00ec/benchmarks/database/profiles).

**Requires** B02 A07

**Files** `benchmarks/database/harness/{providers,preflight,reconcile,reconcile_tests}.blood`, `benchmarks/database/profiles/`.

1. Exercise all 18 app and backend pairs on the small fixture. Record the running backend, build, connector, schema, indexes, pool settings, isolation and effective commit guarantees. Check both Hemocortex modes, PostgreSQL, SQLite, MySQL and MongoDB. Require durable acknowledgements and equivalent atomic outcomes. Document native SQL or document operations and any differences.
2. Confirm Nightwire breaks tied ranks consistently for stories 7 and 42. Verify a former friend loses both feed and direct access to Coven post 42. Race reciprocal likes between members 11 and 22 in Fangmates and require one match after replaying either request.
3. Check HTTP outcomes and save expected changes by action ID. Reopen storage after each trial. Compare normalized application records against allowed transaction outcomes, including permissions, vote totals and unique matches. Capture expected and observed counts and digests plus any differences.

**Verify** Deliberately feed the verifier a duplicate vote, stale private post, missing acknowledged match and wrong backend identity. Require a specific failure for each.

**Stop** Exclude a failed or incompatible case from rankings. Keep its reason visible and continue independent cases. A skipped provider leaves the comparison incomplete.

## B04 Measure sustained capacity and equal-load costs

**Requires** B03 R01

**Files** `benchmarks/database/harness/{schedule,run,schedule_tests}.blood`, `benchmarks/database/results/<run>/`.

1. Pin the R01 candidate, app, framework, driver and database revisions in the run manifest. Enumerate 54 combinations of three apps, six configurations and three budgets. Pilot the larger fixture from 10 actions per second. Double the rate until overloaded, halving first if needed. Bisect until the failing rate is within 2% of the passing rate. Propose a p95 limit of 250 ms, a two-second timeout and at most 0.1% unexpected failures. Any correctness violation invalidates the run.
2. Within each app and budget, set a common load at half the lowest sustainable pilot rate among eligible providers. Freeze the schedule before scoring. Measure that load and each provider’s two capacity bounds. Rotate the six providers through all six starting positions over six paired rounds. Use the same seeds within a round.
3. Restore identical fixtures and restart for each trial. Warm up with the same 100 read requests, then measure for 60 seconds. Count late completions and failures against the original arrival window. Save raw action timings, resource samples, configuration and B03 evidence. Document interrupted trials.

**Verify** Check all 54 combinations have results or explicit failure records. If a capacity boundary fails to reproduce, mark it unresolved and repeat the affected comparison with a documented revised schedule.

**Stop** Never silently lower durability or raise a budget. Record out-of-memory exits and unsupported configurations separately.

## B05 Recalculate every result from public evidence

**Requires** B04

**Files** `benchmarks/database/harness/{verify,score,verify_tests}.blood`, `benchmarks/database/results/<run>/{manifest.json,summary.csv,results.json}`. Use `benchmarks/http/harness/verify.blood` as a reference.

1. Reconstruct the schedule and verify revisions, protocol digest, provider identity, settings, warmups, trial counts and persisted outcomes. Require a sample or documented failure for each trial. Reject gaps, duplicates and altered samples. Package public raw samples and a digest manifest without credentials, cookies or machine-specific private paths.
2. For each round calculate successful actions per second at the highest confirmed passing rate. At the common load calculate p50, p95, p99, peak memory, CPU time per successful action, disk usage, errors and retries. Publish medians and ranges across rounds. Include action-level breakdowns.
3. Compare each Hemocortex build separately against both SQLite and PostgreSQL for every app and budget. Propose a win only when throughput is over 5% higher and both equal-load p95 and peak memory are over 5% lower in every paired round. Report ties, mixed outcomes and missing evidence explicitly. Preserve MySQL and MongoDB results alongside these comparisons.

**Verify** Rebuild identical summaries offline from raw data. Test a tie, a narrow lead, one losing round, a missing trial and a corrupted digest.

**Stop** Keep R04 unproven if any required comparison lacks a clear win. Publish unsuccessful results too.

## B06 Feature Hemocortex and publish the database report

**Requires** B05

**Files** `BENCHMARKS.md`, `benchmarks/database/README.md`, `site/pages/{home,hemocortex,benchmarks}.html`, `site/ecosystem/app/views/{site,database_report}.blood` and exporter tests.

1. Link a dedicated Hemocortex page from the homepage and benchmark index. Explain embedded and server operation, experimental status, source repositories and setup. Present the database study separately from the existing HTTP server report.
2. Render accessible charts and tables from B05 results. Let readers select app, action, dataset, budget and load. Label the tiny dataset as a correctness check. Show matched-load latency and memory beside a separate capacity chart. Display variability, units, dates, errors and unsupported cases. Provide static links and table views without scripting.
3. Pin the verified JSON and CSV digests in the Blood exporter. Generate homepage claims from the same data. Link the archived samples, protocol, versioned reproduction commands and offline verification steps. Release the site and results together after verification and deployment approval. Check the public links and rehearse restoring the previous report.

**Verify** Follow `site/README.md` to build the site offline. Trace one displayed value per app to its raw trials. Alter a summary in a disposable copy and require the build to fail. Check links, keyboard navigation and narrow screens.

**Stop** Keep the previous report available until verification passes. Never convert missing results to zero or claim a default change from this report.
