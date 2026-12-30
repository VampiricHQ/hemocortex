# Hemocortex database comparisons

A Blood client waited for one operation at a time. The labels show which database took less time for each operation. **Shorter bars are faster.** The multiplier divides the longer median wait by the shorter one, using nanoseconds before display rounding. A 2× advantage means half the wait on that workload. Request throughput under load remains unmeasured.

## Comparing Embedded Databases

![Hemocortex embedded vs SQLite. Hemocortex returned reads faster. SQLite committed an update faster.](comparison/embedded.svg)

| Median wait | Hemocortex embedded | SQLite | Faster at p50 |
| --- | ---: | ---: | --- |
| One story | 0.351 µs | 0.691 µs | Hemocortex 1.97× |
| Missing ID | 0.191 µs | 0.541 µs | Hemocortex 2.83× |
| Ten ordered stories | 0.742 µs | 1.253 µs | Hemocortex 1.69× |
| Single commit | 1.837 ms | 0.603 ms | SQLite 3.04× |

## Comparing Server Databases

![Hemocortex server vs PostgreSQL, MySQL, MongoDB and SurrealDB for hits and misses](comparison/servers.svg)

![Ten-row ranges and individual score commits. PostgreSQL had the shortest commit time.](comparison/commits.svg)

| Server | One story (µs) | Missing ID (µs) | Ten ordered stories (µs) | Commit (ms) |
| --- | ---: | ---: | ---: | ---: |
| Hemocortex server | 18.394 | 18.024 | 19.527 | 1.821 |
| PostgreSQL | 37.460 | 35.366 | 43.081 | 0.657 |
| MySQL | 31.499 | 30.277 | 39.605 | 1.602 |
| MongoDB | 107.122 | 95.850 | 155.182 | 1.340 |
| SurrealDB | 88.417 | 85.401 | 565.234 | 1.928 |

Hemocortex led these server read medians. PostgreSQL committed a score change 2.77× faster than Hemocortex. The range against SurrealDB includes an ordered numeric record range and WebSocket JSON conversion. Its ratio only describes this exact client and query. Hemocortex and SurrealDB commit medians differed by 6%, with substantial overlap between rounds.

## What changed in Hemocortex

[Engine fe67d89](https://github.com/maplepreneur/hemocortex/tree/fe67d896f6329e5911885aa32f963a9dbc2be930) reuses up to eight [bounded plans](../../spec/reads.md#repeated-integer-key-reads) per journal store. It uses the unique integer index to reach the selected rows and projects requested columns directly. The cached plan never contains answers or bound values. A published change invalidates the plans. Other query shapes and explicit transactions take the regular execution path. The durable commit path is unchanged.

![Prior embedded engine vs optimized embedded engine, including writes](comparison/revisions.svg)

We ran [engine 36de8ee](https://github.com/maplepreneur/hemocortex/tree/36de8ee33e7f0af83f65c41436eec59bcf43e743) alongside the new revision. An embedded hit went from 2.284 to 0.351 µs, a 6.51× improvement. The server hit moved from 20.178 to 18.394 µs, or 1.10×. Server commits increased from 1.782 to 1.821 ms. The two builds' commit results overlap. There is no evidence of a general write speedup.

## Recompute the charts

[All 81 input files](comparison/) · [Checksums](comparison/inputs.sha256) · [p50, p95 and round ranges](comparison/summary.csv) · [Blood calculations](report/main.blood) · [Graph generator](report/direct.blood)

From this directory, use Blood 0.0.24 without installing any comparison database.

```sh
mkdir -p tmp
sha256sum --check comparison/inputs.sha256
(cd report && blood check --frozen && blood lint && blood test)
(cd report && blood run report.main -- ../comparison ../tmp --servers) > tmp/results.csv
cmp comparison/summary.csv tmp/results.csv
for chart in embedded servers commits revisions; do
  cmp "comparison/$chart.svg" "tmp/$chart.svg"
done
```

The values are the median of nine per-round nearest-rank p50s and p95s. The bars use p50, scaled linearly from zero to the largest median in each operation. Every raw line contains provider, task, index and elapsed nanoseconds, except for version and final verification lines. The reducer checks the exact sequence and counts. Raw file names beginning with the round followed by `old-` identify the former Hemocortex build. The client still reports its actual execution mode inside each file.

## Scope and procedure

On December 29, 2026 the shared host ran Linux 7.3.8-4-omarchy x86-64, AMD Ryzen AI 9 HX 370, Btrfs and native Blood 0.0.24 release builds. The client used logical CPU 2. A separate server used logical CPU 4 on a different physical core. The servers shared that CPU but handled timed work one at a time. Storage used host files and disk-backed Docker volumes. There was no combined resource quota. Workstation activity, scheduler variation and clock overhead matter, particularly below a microsecond. This is independent of the [full application study](../../roadmap/07-benchmarks.md).

* [The trace](trace.blood) creates 1,024 stories with integer IDs and scores. It warms each read type 128 times. A fixed permutation supplies 1,024 hits, 1,024 misses above the maximum key, 1,024 half-open ordered ten-row ranges and 64 individual score updates, each with its own commit.
* Each client includes its driver, transport and decoding. Setup, loading and the loop checking every read happen outside the timer. The write call checks the affected row or returned record. A second client checks every final score after the first client does so. The Hemocortex server is restarted before that second check. The other servers keep running.
* Nine rounds rotate the starting position of nine configurations. Each occupies each position once. Seven current configurations contribute 197,568 timings and two previous-build controls contribute another 56,448, for **254,016 operations**. A fresh file, collection or database is used each time.
* The data fits in memory. Web requests, concurrent throughput, failover and power-loss testing are outside this measurement. The separate [native recovery tests](../../spec/release-evidence.md) cover process interruption.

## Repeat the experiment

Build the driver here with the SQLite 3, MariaDB Connector/C and MongoDB C Driver 2 development libraries and runtime libraries available. The two reference builds require separate copies. For the previous Hemocortex controls use the linked 36de8ee server checkout and a copy of the client with the two Hemocortex revisions set to 36de8ee33e7f0af83f65c41436eec59bcf43e743. Refresh that copy with `blood pkg lock`. The archived previous client predates addition of the SurrealDB branch. It used the identical Hemocortex SQL path and trace.

```sh
mkdir -p tmp
blood check --frozen
blood lint
blood test --engine native
blood build hc_preview.main --release --frozen -o tmp/hc_preview
(cd replica && blood build replica.main --release --frozen -o ../tmp/init_replica)
```

Use fresh disposable services and unique credentials. Keep servers on loopback and on persistent volumes. The [initial setup guide](INITIAL.md#repeat-the-trace) describes the database names and client calls for the original five configurations. For this comparison use rounds **1 through 9**, CPU 4 for every server, CPU 2 for the client, and the following settings.

| Configuration | Connection, storage and commit checks |
| --- | --- |
| Hemocortex embedded and server | Same [journal engine](../../spec/format.md), in process or over loopback TCP on the host. Build hc_server.main at each revision. Use separate file names for the two builds. |
| [SQLite 3.54.1](sqlite.blood) | In process through the system C API. INTEGER PRIMARY KEY, three reusable prepared statements, WAL and FULL synchronous, checkpoint after seeding. |
| [PostgreSQL 18.6](main.blood) | Docker loopback port, TLS disabled, one pooled connection, no checkout probe. BIGINT PRIMARY KEY. Checks fsync, synchronous_commit and full_page_writes. |
| [MySQL 8.4.13](mysql.blood) | One native connection via a dedicated Unix socket, Docker networking disabled, skip_networking=1. InnoDB, binary logging, sync_binlog=1, innodb_flush_log_at_trx_commit=1 and autocommit enabled. |
| [MongoDB 8.0.40](mongo.blood) | Docker loopback port, one replica member, majority reads and journaled majority writes, retries off. One checked-out client, unique value.id index, JSON/BSON conversion and matched-count check. |
| [SurrealDB 4.1.5](SURREAL.md) | Docker loopback port, one authenticated JSON RPC WebSocket, numeric record IDs and ordered ranges. SurrealKV on disk. The startup log confirmed synchronization at every commit. The update returns the ID and score. |

PostgreSQL and MongoDB image digests are in the [original manifest](INITIAL.md#the-run). MySQL used `mysql@sha256:40cbe63f35f4ebcf8261d4bf3eceabce8a7d0043fef38b36315206a0c91a60ea`. Give MySQL's disposable `preview` user access to empty databases preview1 through preview9. Set `HC_PREVIEW_MYSQL_PASSWORD` in the client environment and supply the absolute socket path as the target. Follow [SurrealDB setup](SURREAL.md) for the exact image, volume, health check and startup log. These connection paths differ. Do not read the chart as a ranking of storage engines alone.

Start with embedded, server, sqlite, postgres, mysql, mongo, surreal, old-embedded and old-server. Rotate left one position after every round. Invoke `taskset -c 2 tmp/hc_preview time PROVIDER TARGET ROUND` and then `verify` with the same arguments. Use the matching prior binary and ordinary embedded or server label for the last two. Combine stdout into one file per round and configuration. Stop on an error. Remove only the disposable services and their volumes.

## Earlier observations

The [initial comparison](INITIAL.md) used five rounds and the earlier engine. The [intermediate eight-round check](direct/summary.csv) included MySQL, ran the servers on CPU 0 and observed much larger variation, especially on MongoDB. Its embedded hit ratio against SQLite was 3.70×. The nine-round comparison above includes SurrealDB and reports 1.97×. These are separate runs. All prior samples remain available. Replay the intermediate check with `(cd report && blood run report.main -- ../direct ../tmp --direct)`.
