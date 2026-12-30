# Write reliability in the development engine

**Decision on 30 December 2026 — keep Hemocortex experimental.** The revised write paths preserved all expected outcomes in the tests below. One durable commit still took 334 ms on the smaller profile. No power interruption of the physical host was attempted. This is evidence for the source tree containing this report, separate from the [0.0.1 download](support.md).

## What survived

| Check | Outcome |
| --- | --- |
| [Journal publication](../engine/journal_process_tests.blood) | Five write shapes × seven process stops. Two new processes reopened the journal after each of 35 stops. The original or complete new state matched the expected publication stage every time. |
| [Repeated owner death](../server/repeated_owner_tests.blood) | One database, 16 successive server kills. The client kept its own ledger. All 48 acknowledged three-statement transactions survived. The 12 transactions interrupted after one to three statements left no partial rows. A second owner was refused each round. Two final embedded opens agreed. |
| [Pressure and rollback](../engine/journal_pressure_tests.blood) | 124 publications with readers that close out of order, 31 cancellations and 62 stale commits refused. Reaching the 32-transaction ceiling returned `Busy`. Slot reuse, later commits, index order and two reopens matched the model. |
| [Old views](../engine/tail_tests.blood) | Results before writes matched the same snapshot after 100 appends. Checks include a self join, grouped and scalar aggregates, ranked and ordered index pages, an unindexed filter, errors, a stale upgrade and a subsequent delete. Alternating point edits crossed the 32-edit limit and recovered correctly. |
| [Real storage exhaustion](../bench/commits/tails/pressure/ubuntu.jsonl) | Six of six bounded runs recovered both earlier commits. Embedded and server each ran at 512 MiB, 1 GiB and 4 GiB with swap disabled. |
| [Relational corpus](../test/corpus/) | For seeds [606](../bench/commits/tails/reliability/provider-606.txt), [42](../bench/commits/tails/reliability/provider-42.txt) and [7357](../bench/commits/tails/reliability/provider-7357.txt), Hemocortex, SQLite 3.54.1 and PostgreSQL 18.6 each matched the model on 254 accepted and 130 rejected steps plus 1,152 reopened reads. These are SQL checks only. |

The [release log](../bench/commits/tails/reliability/release.txt) also records lost-reply, competing writer, checkpoint, restore and simulated interruption schedules. All 267 tests passed independently in default, native debug and native release runs. A focused set of 51 tests passed under [AddressSanitizer](../bench/commits/tails/reliability/asan.txt) and [UndefinedBehaviorSanitizer](../bench/commits/tails/reliability/ubsan.txt). The tests ran under a two-CPU, 4 GiB Linux user scope with swap disabled.

The journal tests stop before writing, after one byte, after append, after stable file sync, after rename, after directory sync and after reply. Process death leaves the kernel running. A renamed marker can be visible after a kill even without the final directory sync. The sync remains mandatory before success. **A missing reply does not prove a rollback.** Reopen and reconcile with an application receipt before retrying an uncertain operation.

## Long run on a small machine profile

The [paired latency study](../bench/commits/tails/) used two CPUs and 4 GiB. A separate unscored check ran a single growing database at **one CPU, 1 GiB, zero swap** on the same Btrfs host. We used the same [driver](../bench/commits/tails.blood) with the endurance block count changed from 64 to 512 in a temporary source export. All 102,400 writes returned successfully with both syncs recorded. After close and reopen the audit verified 143,360 records against expected values. The journal ended at 23,635,172 bytes with SHA-256 `a5a609c92f09de0542e1784cae5168d7a66f895eb66c277d3765ab2c7ea14922`.

The [full trace](../bench/commits/tails/reliability/one-gib.csv.gz) has a median of 1.058 ms, p99 of 3.825 ms and a maximum of 333.720 ms across the five workloads. Six transactions exceeded 100 ms. In all six, measured time outside the two flush calls was less than 1 ms. These are wall-clock waits, including possible scheduling delays. Release tests overlapped this run on separate CPUs. There is no 1 GiB baseline and no claim of an improvement at this size.

## Disk-full procedure

The [pressure harness](../releases/candidates/bc7a0a4/pressure/) ran against the current engine and release-built server using a temporary Blood workspace with local engine, client, server and pressure packages. The [binary digests](../bench/commits/tails/pressure/builds.sha256) and [cgroup readings](../bench/commits/tails/pressure/limits.csv) identify these runs. Each used an isolated 1 MiB tmpfs. CPU quotas were 1, 1 and 2 respectively. The driver occupied 32 slots, checked eight overload refusals and cycled 64 readers. Actual Linux `ENOSPC` caused a partial append from 575 to 4,096 bytes. The committed marker stayed at sequence 2. After releasing the embedded owner or killing the server and freeing the filler, the driver checked the recovered receipts. A single retry then produced sequence 3, one match and 40 notes. Repeating the receipt caused no duplicate. The third participant saw no notes. Never fill the host filesystem to repeat this test.

## Recheck

Use a disposable Btrfs temporary directory on Linux x86-64 and the pinned Blood 0.0.24 compiler. From the checkout root, run the following commands. The optional [provider checks](../test/corpus/#required-provider-comparison) use local SQLite and a disposable loopback PostgreSQL container. The runs here added `--memory=1g --memory-swap=1g --cpus=1` to its Docker creation arguments in a temporary export.

```sh
export BLOOD_NO_VERDICT_CACHE=1 BLOOD_JOBS=2
blood check --frozen
blood lint --frozen
blood test --frozen
blood test --frozen --engine native
blood test --frozen --engine native --release --show-output
for mode in asan ubsan; do
  blood test --frozen --engine native --"$mode" engine/{tail_tests,journal_pressure_tests,sparse_tests,writer_tests,writer_replay_tests,writer_suffix_tests,writer_point_tests,point_order_tests,autocommit_update_tests,deferred_tests,pinned_read_tests}.blood
done
for seed in 606 42 7357; do
  blood run hc_reference.main -- --providers "$seed" 128
done
(cd bench/commits/tails/pressure && sha256sum -c SHA256SUMS)
(cd bench/commits/tails/reliability && sha256sum -c SHA256SUMS)
```

## Remaining production risks

* The single writer can block other operations during a slow flush or a catalog copy. Distinct snapshots, large edits and changes outside the proven paths still incur copies. The catalog must fit in memory. The logical journal grows and recovery replays it.
* The server is for trusted loopback use with a 32-peer limit. Remote authentication, TLS and safe admission under prolonged overload remain open.
* The [release roadmap](../roadmap/08-releases.md) calls for substantially longer mixed-load evidence. Before relying on this build for production, qualify both modes over at least 24 hours under constrained memory, include sustained parallel clients and long readers, and measure memory growth, disk use, restart and restore times against service targets.
* Test physical power loss and controller behavior on the intended storage stack. Exercise backup, restore and version changes on production-sized disposable copies. Keep recovery drills separate from live data.
