# Hemocortex database comparisons

A Blood client waited for one operation at a time. **Shorter bars are faster.** A 2× advantage means half the median wait for this operation. Ratios use unrounded nanoseconds. The data set fits in memory, and client code and connection paths differ. These measurements describe single-client latency. Concurrent throughput remains unmeasured.

## What changed for durable commits

![Single-commit latency in both modes before and after the write optimization](durable/writes.svg)

| One committed score change | Previous p50 → new p50 | Previous p95 → new p95 | Faster at p50 |
| --- | --- | --- | --- |
| Hemocortex embedded | 1.615 → 0.999 ms | 2.266 → 1.559 ms | 1.62× |
| Hemocortex server | 1.929 → 1.108 ms | 3.346 → 2.255 ms | 1.74× |

[Engine 860d7cd](https://github.com/VampiricHQ/hemocortex/tree/860d7cdb43cec4db24e9a4a384fb1182da647bab) runs the same SQL and commits each update separately. New databases sync the journal, rename a pre-synced marker and sync its directory before replying. Both modes also use the unique index to prepare just the replacement row for eligible updates. The [four-build experiment](../commits/) separates these changes. Existing v1 databases retain their three syncs and gain the SQL change. See [file compatibility](../../spec/format.md) and [recovery tests](../../spec/crash-evidence.md).

The [previous engine fe67d89](https://github.com/VampiricHQ/hemocortex/tree/fe67d896f6329e5911885aa32f963a9dbc2be930) ran in the same rotation. These commits needed less time at both p50 and p95. Some round distributions overlapped. Read medians moved in both directions. For example the embedded lookup took 0.210 µs on the previous build and 0.230 µs on this one. [Compare every operation](durable/summary.csv).

## Comparing Embedded Databases

![Hemocortex embedded vs SQLite. Hemocortex returned reads faster. SQLite committed an update faster.](durable/embedded.svg)

| Median wait | Hemocortex embedded | SQLite | Faster at p50 |
| --- | ---: | ---: | --- |
| One story | 0.230 µs | 0.621 µs | Hemocortex 2.70× |
| Missing ID | 0.121 µs | 0.471 µs | Hemocortex 3.89× |
| Ten ordered stories | 0.491 µs | 1.132 µs | Hemocortex 2.31× |
| Single commit | 0.999 ms | 0.607 ms | SQLite 1.65× |

## Comparing Server Databases

![Hemocortex server vs PostgreSQL, MySQL, MongoDB and SurrealDB for hits and misses](durable/servers.svg)

![Ten ordered stories and individual score commits. PostgreSQL had the shortest median commit time.](durable/commits.svg)

| Server | One story (µs) | Missing ID (µs) | Ten ordered stories (µs) | Commit (ms) |
| --- | ---: | ---: | ---: | ---: |
| Hemocortex server | 16.291 | 18.094 | 17.523 | 1.108 |
| PostgreSQL | 37.511 | 36.298 | 43.261 | 0.769 |
| MySQL | 29.375 | 27.412 | 35.878 | 1.573 |
| MongoDB | 105.809 | 91.472 | 149.391 | 1.575 |
| SurrealDB | 80.652 | 78.197 | 625.037 | 2.160 |

Hemocortex led the server read medians. For a single commit PostgreSQL was 1.44× faster than Hemocortex. Hemocortex was 1.42× faster than MySQL and MongoDB and 1.95× faster than SurrealDB. The SurrealDB path includes numeric record ranges and JSON conversion over a persistent WebSocket. These ratios apply only to this workload and these clients.

## Recompute the charts

[All 81 input files](durable/) · [Checksums](durable/inputs.sha256) · [p50, p95 and round ranges](durable/summary.csv) · [Blood calculations](report/main.blood) · [Graph generator](report/direct.blood)

From this directory, use Blood 0.0.30 without installing any comparison database.

```sh
mkdir -p tmp
sha256sum --check durable/inputs.sha256
(cd report && blood check --frozen && blood lint && blood test)
(cd report && blood run report.main -- ../durable ../tmp --servers) > tmp/results.csv
cmp durable/summary.csv tmp/results.csv
for chart in embedded servers commits revisions writes; do
  cmp "durable/$chart.svg" "tmp/$chart.svg"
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

Build the driver here with the SQLite 3, MariaDB Connector/C and MongoDB C Driver 2 development libraries and runtime libraries available. For the control build, use the server at fe67d896f6329e5911885aa32f963a9dbc2be930 and the client from [the previous comparison](https://github.com/VampiricHQ/hemocortex/tree/e90aa0287241088531ff8733f22b52781b2d0cef/bench/preview). The trace and SQL calls are identical.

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
| Hemocortex embedded and server | Same [journal engine](../../spec/format.md), in process or over loopback TCP on the host. Build `hc_server_cli.main` in this checkout, or `hc_server.main` on revisions that still expose that entry. Use separate file names for the two builds. |
| [SQLite 3.54.1](sqlite.blood) | In process through the system C API. INTEGER PRIMARY KEY, three reusable prepared statements, WAL and FULL synchronous, checkpoint after seeding. |
| [PostgreSQL 18.6](main.blood) | Docker loopback port, TLS disabled, one pooled connection, no checkout probe. BIGINT PRIMARY KEY. Checks fsync, synchronous_commit and full_page_writes. |
| [MySQL 8.4.13](mysql.blood) | One native connection via a dedicated Unix socket, Docker networking disabled, skip_networking=1. InnoDB, binary logging, sync_binlog=1, innodb_flush_log_at_trx_commit=1 and autocommit enabled. |
| [MongoDB 8.0.40](mongo.blood) | Docker loopback port, one replica member, majority reads and journaled majority writes, retries off. One checked-out client, unique value.id index, JSON/BSON conversion and matched-count check. |
| [SurrealDB 4.1.5](SURREAL.md) | Docker loopback port, one authenticated JSON RPC WebSocket, numeric record IDs and ordered ranges. SurrealKV on disk. The startup log confirmed synchronization at every commit. The update returns the ID and score. |

PostgreSQL and MongoDB image digests are in the [original manifest](INITIAL.md#the-run). MySQL used `mysql@sha256:40cbe63f35f4ebcf8261d4bf3eceabce8a7d0043fef38b36315206a0c91a60ea`. Give MySQL's disposable `preview` user access to empty databases preview1 through preview9. Set `HC_PREVIEW_MYSQL_PASSWORD` in the client environment and supply the absolute socket path as the target. Follow [SurrealDB setup](SURREAL.md) for the exact image, volume, health check and startup log. These connection paths differ. Do not read the chart as a ranking of storage engines alone.

Start with embedded, server, sqlite, postgres, mysql, mongo, surreal, old-embedded and old-server. Rotate left one position after every round. Invoke `taskset -c 2 tmp/hc_preview time PROVIDER TARGET ROUND` and then `verify` with the same arguments. Use the matching prior binary and ordinary embedded or server label for the last two. Combine stdout into one file per round and configuration. Stop on an error. Remove only the disposable services and their volumes.

## Earlier observations

The [initial comparison](INITIAL.md) used five rounds and the earlier engine. The [intermediate eight-round check](direct/summary.csv) included MySQL, ran the servers on CPU 0 and observed much larger variation, especially on MongoDB. Its embedded hit ratio against SQLite was 3.70×. The [first nine-round run](https://github.com/VampiricHQ/hemocortex/tree/e90aa0287241088531ff8733f22b52781b2d0cef/bench/preview) compared a bounded query-plan cache against the original scan path and reported 1.97× against SQLite. Its [samples](comparison/) are preserved. This write-focused rerun observed 2.70×. These are separate runs. All prior samples remain available. Replay the intermediate check with `(cd report && blood run report.main -- ../direct ../tmp --direct)`.
