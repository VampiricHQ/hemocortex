# Keep Hemocortex opt-in

**30 December 2026 · Development build [bc7a0a4](https://github.com/VampiricHQ/hemocortex/tree/bc7a0a4cf82acad02de6f2f0d74998df6f2be4f8)**

SQLite remains the default for new Vampiric applications. Existing app locks and database selections stay in place. Hemocortex is available explicitly in embedded and server modes through the same adapter. This is an interim decision for the [tested build](manifest.json). The final [R04 review](../../../roadmap/08-releases.md#r04-decide-whether-new-vampiric-apps-should-default-to-hemocortex) remains open.

**0 of 36 performance comparisons evaluated.** The [review record](review.json) shows a verified preflight with zero pilot attempts and zero measured windows. No result in this archive establishes relative speed. The earlier [local performance experiments](../../../spec/performance.md) studied individual operations and fixed loads.

| Evidence | Finding |
| --- | --- |
| [Application builds](https://github.com/VampiricHQ/vampiric.dev/tree/602e1088c0b4556a87a3a7fcd63e2f37df74b763/benchmarks/database/results/qualification-v2/reference/builds.json) | The engine, adapter, framework, three app revisions, lock, launcher, private app binaries and journey runner match the candidate manifest. |
| [Browser and recovery checks](https://github.com/VampiricHQ/vampiric.dev/tree/602e1088c0b4556a87a3a7fcd63e2f37df74b763/benchmarks/database/results/qualification-v2) | All 18 browser journeys and 18 process-crash checks passed. Two simultaneous likes produced one match in all six configurations. |
| [Installation and recovery](consumer/) | A clean consumer recovered the two original joined records. [Ubuntu](ubuntu/) exercised both server launchers on a second user space sharing the host kernel. |
| [Restore](README.md#what-survived-a-restart) and [full disk](pressure/) | All six application restores and six storage pressure cases passed. The tests do not simulate physical power loss or a long production workload. |
| [Private and shared play](shared/) | All 12 local HTTPS runs passed across three apps, two build types and both Hemocortex modes. The source suites passed 40 access, moderation and lifecycle tests and five restart tutorials. Each [self-run example](../../../spec/integration.md#self-run-examples) links to its repository. |
| [Capacity and eligibility](https://github.com/VampiricHQ/vampiric.dev/blob/0bdbb21739f33792106c1762b3261c70fc1d1b5f/benchmarks/database/host/CAMPAIGN.md#check-a-hemocortex-candidate) | The shared development host cannot supply the required isolated measurements. There is no scored bundle. |

A review needs 36 wins across two Hemocortex modes, two baselines, three apps and three budgets. Each paired round requires over 5% more successful actions per second and over 5% less equal-load P95 latency and peak memory. MySQL and MongoDB stay in the study alongside SQLite and PostgreSQL. The separate SurrealDB preview does not enter this rule.

The [support limits](../../../spec/support.md) include an experimental file format, exclusive ownership, whole-journal replay and an unauthenticated loopback server. Passing the performance threshold alone cannot authorize a switch. The project still needs the isolated campaign, verified report, candidate retest and an explicit adoption decision.

## Reproduce the decision

Use Bash, Git and Blood 0.0.24 on Linux. Start at the root of a Hemocortex checkout containing this document. Set `site` to the absolute path of a full [VampiricHQ/vampiric.dev](https://github.com/VampiricHQ/vampiric.dev) checkout containing the revision below. The commands read both repositories and build the verifier in a new temporary directory. No running database is required.

```sh
set -euo pipefail
umask 077
candidate="$PWD/releases/candidates/bc7a0a4"
work=$(mktemp -d)
revision=0bdbb21739f33792106c1762b3261c70fc1d1b5f
git -C "$site" archive "$revision:benchmarks/database" | tar -x -C "$work"
cd "$work/host"
blood build db_host.main --release --frozen -o "$work/db_host"
pins=e0f11f1d4a6f2cdc36dcfb3ad2cbbda54c30691eb14102351a3e61cc901d61f8
journal=e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855
manifest=92994686dc8f7bf670ee8d03aa629b057a06a6ab874e83e0ca739ce4cc9b016a
"$work/db_host" --review-candidate ../results/qualification-v2 "$pins" "$journal" \
  "$candidate/manifest.json" "$manifest" > "$work/review.json"
cmp "$candidate/review.json" "$work/review.json"
blood test --frozen --engine native -k R04
```

A successful `cmp` reproduces this record byte for byte. The empty journal digest is intentional. The [tests](https://github.com/VampiricHQ/vampiric.dev/blob/0bdbb21739f33792106c1762b3261c70fc1d1b5f/benchmarks/database/harness/performance_check_tests.blood) include a missing PostgreSQL baseline and one losing memory result after 35 winning pairs. Both keep the candidate opt-in. The [host checks](https://github.com/VampiricHQ/vampiric.dev/blob/0bdbb21739f33792106c1762b3261c70fc1d1b5f/benchmarks/database/host/candidate_tests.blood) also reject mismatched builds and a modified summary in a completed bundle.
