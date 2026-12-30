# Durable write latency with overlapping readers

On 30 December 2026, the new engine reduced writes above 10 ms from **116 to 20 per 12,800** in the longer run. For a fixed-width update while a reader held an earlier snapshot, p99 fell from 10.659 to 1.637 ms. The slowest write across all five workloads still took 45.875 ms. Of that, 44.329 ms went to the directory sync and 0.494 ms to the journal sync.

These are unscored, single-writer observations on a shared Linux workstation. They measure the embedded SQL journal path common to both modes. The tests omit network time, HTTP, lock queues from parallel clients, and user think time. No percentile is a latency guarantee. See the [recovery results and limits](../../../spec/write-reliability.md) for server and embedded correctness.

## Forty consecutive commits per reader

Times are milliseconds. **Lower is better.** Each cell uses 2,560 transactions per build and workload, across 64 blocks. The updated build ran first in this one longer pair. The maximum is the slowest observed commit including its statement.

| Write | Earlier p99 | New p99 | Earlier max | New max | Earlier >10 ms | New >10 ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Insert without reader | 1.771 | 1.652 | 13.174 | 20.874 | 1 | 5 |
| Insert with reader | 5.368 | 1.589 | 23.536 | 22.082 | 1 | 2 |
| Update with reader | 10.659 | 1.637 | 68.535 | 45.875 | 52 | 4 |
| Explicit update | 9.736 | 1.559 | 66.578 | 14.674 | 21 | 3 |
| Ranked update | 10.710 | 1.662 | 16.310 | 30.963 | 41 | 6 |

The slowest ranked update and the slowest insert without a reader both regressed. The 30.963 ms ranked update spent 30.166 ms syncing the journal. Sync variability still dominates some individual requests. The original and updated builds made the same durability calls. Both used a stable file sync and a directory sync for every recorded transaction. Neither acknowledged a write early.

## Eight consecutive commits per reader

Six pairs alternated which build ran first. Each build ran eight blocks per workload per round, yielding 384 observations per row per build. This is a separate sample with shorter overlaps. Times are milliseconds. **Lower is better.**

| Write | Earlier p99 | New p99 | Earlier max | New max | Earlier >10 ms | New >10 ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Insert without reader | 2.360 | 5.003 | 2.517 | 7.123 | 0 | 0 |
| Insert with reader | 25.927 | 5.033 | 26.726 | 6.874 | 7 | 0 |
| Update with reader | 21.038 | 2.344 | 22.389 | 3.928 | 34 | 0 |
| Explicit update | 10.218 | 2.962 | 13.136 | 9.234 | 4 | 0 |
| Ranked update | 10.549 | 4.739 | 43.597 | 19.796 | 4 | 1 |

Insert p99 without a reader increased here. The p99 time outside both syncs for that control went from 0.525 to 0.116 ms. Compare the full [summary](summary.csv) for medians, p95, p99 and maxima of each phase. The sum of two independently ranked percentiles can differ from the percentile of their sum.

## Why the distribution changed

* Previously the second insert while the same reader remained open could clone every table under the lock. For a run of single-row appends on one table the engine now saves the original index order once. The old reader sees only the immutable prefix. At 40 writes per block, p99 outside both flushes dropped from 4.295 to 0.161 ms. Median old-reader lookup rose from 2.354 to 3.256 µs. Median reader close fell from 2.868 ms to 2.946 µs.
* A pilot bounded append history at 32 rows. This moved the full copy to the 33rd write and produced a 23.622 ms insert in the longer pilot. The final implementation avoids transferring the suffix entirely in that case. The 33rd insert's largest non-sync interval across the final 64 blocks was 0.186 ms. The earlier, unmodified build paid for its copy on the second insert.
* [Fixed-width point updates](../../../engine/writer.blood) borrow untouched indexes. Old readers can use an earlier row image. An [eligible ranked autocommit](../../../engine/point_order.blood) plans movement in nonunique indexes and applies those positions only after publication. [Snapshot rules](../../../spec/sql.md#statement-rollback-inside-a-transaction) describe the remaining full-copy cases.

## Protocol

The [driver](../tails.blood) starts each run with 102,400 posts, a primary key and an index on author and ID. It rotates the first workload each block. Inserts create new rows. Pinned and explicit updates increment the same row repeatedly within a block. An explicit update includes opening, executing and committing an immediate transaction. A ranked update moves an author key across roughly half the secondary index and the next write restores it. Other writes use autocommit.

The driver prepares inputs before timing. It times one statement through durable return, then independently checks the live value and, where applicable, the pinned snapshot. It records old reads and closes separately. The non-sync interval includes scheduling, other I/O and instrumentation. It is not a CPU measure. After reopening, the driver checks every ID, author, score and body through the secondary index before emitting any CSV.

We compared [57d2f07](https://github.com/VampiricHQ/hemocortex/tree/57d2f07c2cd5c5a3f2ccc3b18e2c1541ab379c1b) with the engine in this commit using the same driver. The summary command was added after timing. Every earlier and updated journal matched byte for byte within the same schedule, including the final marker name. The 12 shorter trials yielded SHA-256 `e40be280225fdff158ebf3662d0303ebb0bd42e5bd7e78db8a065b7673fe66e3`. The two longer trials yielded `3ba7d9b64aba950efd27614769d06733d9a126807ee13c2c1c3c1dcb905ec843`. The host used local Btrfs, Linux x86-64, Blood 0.0.24 and release compilation. Docker limited each run to two logical CPUs, 4 GiB RAM, zero swap and no network. Setup, seeding and reopen were outside the measurement.

## Reproduce from the repository root

Use a disposable directory on the test volume. For the earlier build, export the revision with `git archive` and copy the current `bench/commits/{main,tails,tail_report}.blood` files into that export before building. Run the following for each build with distinct paths and a new empty data directory per trial. Use `--endurance` in place of `--tails` for 40-write blocks. Select two available logical CPUs on the host.

```sh
d=$(mktemp -d "$PWD/write-trial-XXXXXXXX")
mkdir "$d/data"
blood build hc_commits.main --release --frozen -o "$d/measure"
docker run --rm --pull=never --network=none --memory=4g --memory-swap=4g \
  --cpus=2 --cpuset-cpus=0-1 --pids-limit=512 --read-only --cap-drop=ALL \
  --security-opt=no-new-privileges --user "$(id -u):$(id -g)" --workdir /host \
  -v "$d/measure:/measure:ro" -v "$d/data:/data:rw" \
  ubuntu@sha256:59ece4bf6b7ecc5850550e13c2703fd252715fa4b0108bddb402651f68274c4c \
  /measure --tails /data/trial.hcx > "$d/run.csv"
```

The archived [manifest](SHA256SUMS) covers all 29,440 observations. To replay the [Blood summary](../tail_report.blood), run the following in the current checkout. The summary validates ordering, per-row timing arithmetic, positive sync durations, reader lifetime and unique file digests. Percentiles use nearest rank. No observations were trimmed.

```sh
dir=bench/commits/tails
(cd "$dir" && sha256sum -c SHA256SUMS)
"$d/measure" --summarize-tails "$dir" ef4edf1cfd15e06fa2861f347f122e6e5f96f42ff6ca9d283165f73042a2a253 > "$d/summary.csv"
cmp "$d/summary.csv" "$dir/summary.csv"
```

For a fresh study, name the raw files `1-before.csv`, `1-after.csv` through round 6, and `endurance-before.csv`, `endurance-after.csv`. Use `LC_ALL=C sha256sum [1-6]-*.csv endurance-*.csv > SHA256SUMS` inside that directory and supply the new manifest's SHA-256 digest to the command.
