# Storage baseline

This Blood program measures the experimental [page tree](../../spec/ordered-tree.md) and [transaction coordinator](../../spec/isolation.md) on a local filesystem. It runs no SQL, web server or other database. It produces no comparative application score.

## Repeat on Linux

Build from the repository root with Blood 0.0.24. Use an unused directory on the filesystem being studied. The following command requires a user systemd manager with CPU and memory accounting and permission to run on CPU 0.

```sh
mkdir -p tmp
blood build hc_storage.main --release --frozen -o tmp/hc_storage
run=$(mktemp -d "$PWD/tmp/pressure.XXXXXXXX")
systemd-run --user --wait --pipe -p CPUQuota=100% -p CPUAffinity=0 \
  -p MemoryMax=512M -p MemorySwapMax=0 -p RuntimeMaxSec=180s \
  "$PWD/tmp/hc_storage" "$run/store"
```

The run creates a fresh store and leaves it available for inspection. It fails on admission errors outside the expected pressure cases, an inconsistent tree or a missing record. [Workloads](workloads.blood) use ascending 8-byte keys and 8-byte values, 64 initial commits of 16 rows, 4,096 deterministic point lookups, 128 ordered reads of 32 rows, 128 single-key updates and 32 pairs of competing writers. An old reader then holds a checkpoint while eight writes commit and eight checkpoint attempts encounter backpressure. Releasing that reader permits cleanup and a final checkpoint. The last step reopens and checks every stored value.

## Initial observation

One exploratory Linux x86-64 release run on Btrfs used the command above on a shared development machine. The service finished in 1.210 seconds and systemd reported a peak of 7.7M with zero swap. Host scheduling and other work affect latencies. There was no external load generator. The run used 1,024 keys across 337 allocated pages. Cache occupancy reached its limit of eight pages.

| Measurement | Observed |
| --- | ---: |
| 4,096 point reads, including transaction handling | 420,648,173 ns |
| 128 range reads including record checks | 50,763,362 ns |
| 128 small commits, p50 / p95 / p99 | 2,525,049 / 4,908,012 / 6,297,154 ns |
| Logical bytes / journal bytes for those commits | 2,048 / 3,154,944 |
| Commit syncs for those commits | 384 |
| 32 writer pairs, including worker setup and barriers | 91,506,849 ns |
| Conflicts / expected checkpoint refusals | 32 / 8 |
| Explicit checkpoints / combined duration | 3 / 34,030,138 ns |
| Node loads / evictions | 19,088 / 17,938 |
| Peak staged payload / peak range buffer | 256 bytes / 32 rows |
| Peak pinned snapshots / peak active log | 2 / 3,943,680 bytes |
| Final active log / records verified after reopen | 0 bytes / 1,024 |

The small-commit timer surrounds validation, staging the changed pages and durable publication. It does not isolate the kernel’s sync latency. Each confirmed commit entails one stable log sync and the manifest replacement’s file and parent-directory sync. The journal wrote 1,540.5 bytes per logical byte for this path. Each update rewrote six 4 KiB pages plus the 72-byte frame overhead. The next experiment should avoid logging unchanged ancestors before considering group commit. Preserve the existing flush order and repeat crash sweeps for any optimization.

## Follow-up on unchanged ancestors

The initial observation above used [68eaef3](https://github.com/maplepreneur/hemocortex/tree/68eaef3), before the replacement optimization. A replacement now stages only the leaf and the format-required root header. Splits, inserts and deletions still propagate changed high keys. The [replacement tests](../../engine/replacement_tests.blood) include mixed batches and 1,504 simulated interruption cases around single and multiple replacements with recovery and checkpointing.

The follow-up repeated the same release workload and resource limits on Btrfs. The 128 small commits still published 2,048 logical bytes with 384 required syncs. They logged 1,057,792 bytes, down 2,097,152 bytes (66.47%). Each replacement now logs 8,264 bytes, or 516.5 times the 16-byte logical operation. All 1,024 records verified after reopening.

Small-commit p50, p95 and p99 were 2,487,569, 3,817,722 and 4,137,993 ns. Range reads took 64,857,446 ns, the writer races took 110,202,580 ns, and three checkpoints took 40,994,139 ns. Those last three durations increased. These single runs on a shared host establish the frame-size change only. No application speedup follows from them.

## Admission and counters

`TreeStore.resources()` reports the configured transaction budget, cache occupancy and limit, active snapshots, pinned directory entries, retained history keys, dirty offsets, current and retained log lengths and cumulative [counters](../../engine/stats.blood). This workload sets 4 snapshots, 16 edits per transaction, 128 observations, 8 history entries, 32 returned rows and 8 MiB per log. The general default is 64 MiB per log, configurable from one two-page batch through the format limit. A single oversized batch fails before append. The active log is checkpointed before it would exceed the limit. A reader can retain a second generation and temporarily block that rollover.

The counters measure staged key and value bytes, result rows including temporary overlays and node loads on cache miss or pinned descent. They exclude object overhead, the operating system’s page cache, metadata reads, checkpoint I/O and internal binary searches within a checkpoint image. The sync counter accounts for the three required syncs per confirmed journal commit. Explicit checkpoint timing excludes automatic rollover. Run `blood test --engine native -k S07` for separate [pressure tests](../../engine/pressure_tests.blood) with a one-page cache, two pending writes and a log cap of one two-page batch.
