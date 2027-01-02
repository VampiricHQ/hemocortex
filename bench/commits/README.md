# Cost of a durable score update

## Local archive and recovery exercise

With Blood 0.0.24 on Linux, run the [history exercise](history.blood) from the repository root on private, disposable storage.

```sh
mkdir -p tmp
work=$(mktemp -d "$PWD/tmp/history-XXXXXXXX")
blood build --frozen --dev --opt 0 hc_commits.main -o "$work/hc_commits"
"$work/hc_commits" --history "$work/run"
```

The two databases start with identical 1,024-row fixtures. The driver runs 64 ordinary updates, then the same 64 updates under the archived provider. Timing ends at SQL return. The driver reads the receipt before issuing the next update. The publication-to-return interval starts at the UTC observation of the durable journal position. It includes local segment and receipt work and can be affected by wall-clock changes. Both paths retain the real sync calls.

In [one local Btrfs run](history-local.json) on a busy development machine, the median update took 3.31 ms with ordinary commits and 12.11 ms with synchronous archiving. The respective p95 values were 9.10 and 19.50 ms. Median publication-to-return time was 8.91 ms. All 64 positions were covered at return. The history used 78,779 logical bytes for an 18,760-byte journal, excluding filesystem allocation and the separate trusted status file. Restore and all 1,024 row checks took 63.45 ms. The restored receipt matched the independent control at sequence 73. This single, fixed-order development run gives no estimate of production cost or off-host recovery lag.

In a [repeat on the same machine](history-local-repeat.json), ordinary and archived medians were 1.80 and 12.55 ms. The respective p95 values were 7.45 and 35.51 ms. Median publication-to-return time was 9.36 ms. All 64 updates were covered at return. The file sizes and restored sequence matched the first run. Restore and validation of all 1,024 rows took 33.70 ms. The variation between these runs limits conclusions about tail latency and restore time.

## Other experiments

The [write latency experiment](tails/) measures five operations with 102,400 starting rows and either eight or forty commits in each block. It records flush times, old-reader probes and the time to release the snapshot. The [reproduction instructions](tails/#reproduce-from-the-repository-root) include resource limits and an audit of every timing sample.

The [duplicate vote experiment](duplicates/) measures a commit that changes no rows while a reader holds a snapshot. It includes the costs of committing, looking up the original vote and releasing the reader.

The [fresh insert experiment](inserts/) writes one new indexed post per transaction and alternates when the reader opens. See the [driver instructions](#fresh-inserts-with-an-overlapping-reader) to collect a new trace.

The [bulk insert and recovery experiment](append/) measured a different workload. Maintaining indexes and references incrementally reduced time to commit an 8,192-row load and to reopen its journal. The separate one-row update control showed no improvement.

Three further experiments kept the durability protocol intact. [Combining three small writes into one](coalescing/) won only 8 of 32 paired rounds. [Growing the file in 64 KiB steps](growth/) won 18 of 32 median comparisons and 16 of 32 p95 comparisons. The apparent benefit depended on run order. [Reserving physical space](reservation/) won 31 of 64 median comparisons and 32 of 64 p95 comparisons across 131,072 commits. We retained the existing path.

Use `hc_commits` to time the [preview](../preview/) workload inside the embedded engine. It intercepts the filesystem calls for timing only. The real filesystem performs each operation. Use a new file on the target volume. The command refuses an existing path, seeds 1,024 rows, commits 64 separate updates and checks every row after reopening. It writes the CSV only after verification.

From the repository root, with Blood 0.0.24 and native release compilation available, run the following commands.

```sh
mkdir -p tmp
d=$(mktemp -d "$PWD/tmp/commit-XXXXXXXX")
blood build hc_commits.main --release --frozen -o "$d/measure"
"$d/measure" "$d/trial.hcx" > "$d/trace.csv"
```

Each row is in nanoseconds. The first stable file sync covers the journal. The next covers the replacement head when one is necessary. The directory sync makes the new name durable. Remaining wall time includes planning, snapshot work, writes, rename, execution, scheduling and the observer itself. It is not a CPU counter.

For a pair of nine-round runs named `1-v1.csv` through `9-v1.csv` and `1-v2.csv` through `9-v2.csv`, run `"$d/measure" --summarize DIRECTORY`. It checks sample numbering, expected sync categories and time accounting. Each configuration has 576 observations. The component means add to the total mean within rounding error. Component medians need not sum to the total median. Use the uninstrumented preview for cross-database comparisons.

## Where the time went

On December 29, 2026, we ran four release builds on the same Linux Btrfs volume with the client pinned to logical CPU 2 of a Ryzen AI 9 HX 370. Nine rounds rotated the first build in this order. Each configuration used a fresh database, one client and 576 separately acknowledged transactions across the rounds. The only change to journal frame bytes across configurations was the journal version in the file header. We compared every round's frame region byte for byte and reopened each database for validation.

| Changes from baseline | Samples | p50 | p95 | Median speedup |
| --- | --- | ---: | ---: | ---: |
| [Baseline 2c0a313](https://github.com/VampiricHQ/hemocortex/tree/2c0a3131a94139ba1be8bcc17fba59895a81999a) | [combined v1](combined/) | 1.598 ms | 2.027 ms | 1.00× |
| New marker only | [isolated v2](isolated/) | 1.055 ms | 1.581 ms | 1.52× |
| [SQL changes only 71dfd82](https://github.com/VampiricHQ/hemocortex/tree/71dfd826cc5661a1f76748fbcac0267c6e5f5279) | [isolated v1](isolated/) | 1.470 ms | 1.924 ms | 1.09× |
| [Both changes 860d7cd](https://github.com/VampiricHQ/hemocortex/tree/860d7cdb43cec4db24e9a4a384fb1182da647bab) | [combined v2](combined/) | 0.927 ms | 1.160 ms | 1.72× |

The marker-only build applies the changes to `engine/format.blood` and the replay cursor in `engine/database.blood` from 860d7cd to the baseline. Build the same `hc_commits.main` in each checkout. The [isolated summary](isolated/summary.csv) pairs SQL-only with marker-only so both files still use their actual format label. The [combined summary](combined/summary.csv) pairs the original with the final build.

| Time per transaction, arithmetic mean | Baseline | Both changes |
| --- | ---: | ---: |
| Sync journal data | 537 µs | 520 µs |
| Sync replacement head file | 461 µs | 0 µs |
| Sync directory | 476 µs | 442 µs |
| All other work | 202 µs | 35 µs |
| Total | 1,676 µs | 997 µs |

About 88% of the original mean wait came from syncs. New databases reuse a pre-synced, empty marker and encode the committed position in its filename. The engine syncs the journal, renames the marker within its directory and syncs that directory before acknowledging. The [format](../../spec/format.md) requires a local filesystem supporting durable, atomic same-directory rename. The existing format still requires three syncs. Both are covered by [recovery tests](../../spec/crash-evidence.md).

For a supported point UPDATE with no other open transaction, Hemocortex resolves the unique key, prepares one replacement row, checks the constraints and prepares any RETURNING result. It installs the row under the same lock only after durable publication. Changes to indexes, identities or foreign keys and more complex predicates keep snapshot protection. An unresolved publication error still requires a fresh open and reconciliation.

These are medians over pooled samples. The [uninstrumented comparison](../preview/) instead reports the median of round medians. The number of timed operations, driver and scheduling differ. Use that comparison for client latency and this experiment for attribution.

## Fresh inserts with an overlapping reader

Use the release build above with a new file on the volume being measured.

```sh
"$d/measure" --inserts "$d/posts.hcx" > "$d/posts.csv"
```

The [driver](inserts.blood) seeds 102,400 posts with a primary key on world and ID and a second index on world, author and ID. It runs 32 pairs of immediate transactions. Each transaction appends one distinct post and waits for durable commit. A pinned reader starts just before commit and must see only the preceding post in a two-post range. An unpinned reader starts just after commit and must see both posts. The order flips every pair. A fresh lookup must find the new post in either case. Reopening and reading by author must reproduce every expected ID and body before the driver prints the CSV. Use `--inserts-smoke` to check the same sequence with 4,096 initial posts and two pairs.

The phases are wall-clock nanoseconds on a single client. Lower is better. The commit includes the stable journal sync and directory sync. `commit_other_ns` subtracts these waits and still includes scheduling, writes, rename and publication. `reader_close_ns` includes releasing the reader's view. Compare the same reader schedule between builds and retain outliers. The schedule controls snapshot overlap without introducing thread contention. It cannot establish HTTP throughput or identify the cause of an individual web request delay.
