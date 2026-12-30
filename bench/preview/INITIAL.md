This initial five-configuration experiment used the driver and server in the [archived source](https://github.com/maplepreneur/hemocortex/tree/3fba80e03a9068e56333af81d539010a27029f7a/bench/preview). Use that revision for these instructions. See [updated results](README.md) for the optimized engine, MySQL and SurrealDB.

# First measurements from the Blood client

How long does one caller wait for a story, an empty result, ten consecutive stories or a committed score change? Each cell gives **p50 / p95** latency. Lower is faster. The first three columns are microseconds. The last one is milliseconds.

| Configuration | One story (µs) | Missing ID (µs) | Ten stories (µs) | Commit (ms) |
| --- | ---: | ---: | ---: | ---: |
| Hemocortex embedded | 1.873 / 1.953 | 1.382 / 1.433 | 5.470 / 5.651 | 1.916 / 2.502 |
| Hemocortex server | 13.295 / 15.449 | 12.664 / 14.217 | 16.851 / 20.579 | 2.382 / 2.585 |
| SQLite | 0.591 / 0.621 | 0.461 / 0.481 | 1.052 / 1.142 | 0.529 / 0.706 |
| PostgreSQL | 22.943 / 40.777 | 21.240 / 26.560 | 31.149 / 44.083 | 0.685 / 0.830 |
| MongoDB | 76.684 / 100.018 | 54.242 / 111.249 | 89.989 / 191.671 | 1.086 / 2.184 |

SQLite had the lowest median latency in every column. Among the three server configurations, Hemocortex had the lowest median read times and the highest median commit time. Differences include client code, statement preparation, serialization, process boundaries and networking. The data fits in memory. This run says little about concurrency, cold reads, capacity, replicated deployments or complete application performance.

![Point read and miss latency in microseconds on a log scale](lookups.svg)

![Ten-row read latency on a log scale and single durable updates on a linear scale](votes.svg)

## Audit the figures

[Raw records](evidence/) · [Digests](evidence.sha256) · [Round ranges and medians in nanoseconds](summary.csv) · [Blood reducer](report/main.blood)

On Linux with Blood 0.0.24, from this directory, without running any database services:

```sh
sha256sum --check evidence.sha256
mkdir -p tmp
(cd report && blood check --frozen && blood lint && blood test)
(cd report && blood run report.main -- ../evidence ../tmp) >tmp/recomputed.csv
cmp summary.csv tmp/recomputed.csv
cmp lookups.svg tmp/lookups.svg
cmp votes.svg tmp/votes.svg
```

There are 25 files. Each has 3,136 timed rows of `provider,operation,index,elapsed_ns`, optional version lines and a final verification marker from a second process. The reducer rejects missing or out-of-order samples, zero times and failed verification. It computes nearest-rank p50 and p95 **within each round**, then takes the median of each statistic over five rounds. The optional SVG output uses axes fixed for this dataset. Omit the second argument for CSV alone on a different machine.

Results varied on a shared development machine. For example, the five median times for a point hit spanned 1.273–2.445 µs embedded, 9.619–14.878 µs on the Hemocortex server, 0.581–1.042 µs on SQLite, 18.885–26.500 µs on PostgreSQL and 51.967–449.486 µs on MongoDB. All rounds are included. The write p95 is the 61st sample in a sorted set of just 64. Treat it as exploratory.

## The run

On December 29, 2026 the host was Linux 7.3.8-4-omarchy x86-64, AMD Ryzen AI 9 HX 370, Btrfs, Blood 0.0.24, native release builds. The client used logical CPU 2. The separate server processes each used logical CPU 0, a different physical core. Each ran alone with respect to the timed trace. PostgreSQL and MongoDB used local Docker volumes and loopback port forwarding. Hemocortex ran on the host. No combined CPU or memory quota was enforced. This is independent of the [application study](../../roadmap/07-benchmarks.md).

* The [driver](main.blood) and server use [Hemocortex 36de8ee](https://github.com/maplepreneur/hemocortex/tree/36de8ee33e7f0af83f65c41436eec59bcf43e743), the default in-memory SQL catalog with durable logical journal, in process or over one loopback TCP connection. The experimental paged catalog has a separate [storage experiment](../storage/README.md).
* [SQLite 3.54.1](sqlite.blood) uses the system C library through Blood FFI. It binds three reusable prepared statements, uses INTEGER PRIMARY KEY and verifies WAL and synchronous FULL. It checkpoints after seeding.
* PostgreSQL 18.6 uses Blood sql.pg with one pooled connection, TLS off on loopback, health checks on checkout disabled and BIGINT PRIMARY KEY. The driver checks fsync, synchronous_commit and full_page_writes. Image `postgres@sha256:74935e72241653ca55e0414067e6d8763aceb8a810eb51b452253ec3dcfc4336`.
* [MongoDB 8.0.40](mongo.blood) uses a single-member replica, one checked-out client, a unique index on value.id, majority reads and writes, journaling requested and retryable writes disabled. Its JSON/BSON conversions are timed. Seeding uses one transaction. [Vendored Blood adapter](vendor/vamp_mongodb/) includes the MIT license, transaction support and a matched-count check. Native libmongoc2 and libbson2 were 2.5.5. Image `mongo@sha256:409c6c0c62512e19f2b24460e17d5114ed147d555ef4b782d72c902cb816c81c`.

[The trace](trace.blood) seeds 1,024 stories with score equal to three times the ID. It warms each read 128 times. Then it times 1,024 hits, 1,024 misses, 1,024 ordered ten-row ranges and 64 individual autocommit updates. The same permutation visits every ID. Miss IDs are above the populated range. Requests include the driver call and typed row decoding. Timings exclude setup, correctness checks after each read and writing the samples to stdout. Affected row counts are checked by the write call. Every final score is checked twice, first on the existing connection, then by another client. The Hemocortex server is stopped and restarted between those checks. PostgreSQL and MongoDB stay up. This checks persistence and reconnection separately from [power-loss simulations](../../spec/isolation.md).

## Repeat the trace

Use disposable databases. The native build requires SQLite 3 and the MongoDB C driver 2 development libraries on the compiler and runtime search paths. Build the driver here and build hc_server.main at the exact engine revision above in a separate checkout. Only the driver workspace needs these native libraries.

```sh
mkdir -p tmp
blood check --frozen
blood lint
blood test --engine native
blood build hc_preview.main --release --frozen -o tmp/hc_preview
(cd replica && blood build replica.main --release --frozen -o ../tmp/init_replica)
```

In a new checkout of the engine revision, run `mkdir -p tmp` and `blood build hc_server.main --release --frozen -o tmp/hc_server`. Place both the native database files and the Docker volumes on persistent storage. Use fresh loopback-only instances with the image digests above, pinned with `--cpuset-cpus=0`. Supply generated passwords through the environment. Configure the following before timing.

1. Create a PostgreSQL role named `preview` with LOGIN and a new password. Give it ownership of five empty databases `preview1` through `preview5`. Supply that password to the client via `HC_PREVIEW_PG_PASSWORD`. Forward a loopback port to container port 5432.
2. Start MongoDB with `--replSet vamp_preflight --bind_ip_all` inside the isolated container. Publish its port only on 127.0.0.1. Use `tmp/init_replica PORT` on the new disposable instance. Wait for primary election. The client uses database hc_preview and a fresh collection per round.
3. Use one new file for each embedded and SQLite round. Start the standalone server for its turn with `taskset -c 0 tmp/hc_server NEW_FILE.hcx 0` from the engine checkout. Take the assigned port from READY. After timing, stop that process, wait for exit, then start again with the same file. Use the new port for verification.

Run the following two commands per configuration and round, adjusting the variables. Use the fresh file path for embedded and SQLite or the numeric loopback port for server, postgres and mongo. Both calls must exit successfully. Never append a failed attempt to a successful round.

```sh
mkdir -p tmp/repeat
taskset -c 2 tmp/hc_preview time "$provider" "$target" "$round" > "tmp/repeat/$round-$provider.csv"
# For server only, restart and update target before verification.
taskset -c 2 tmp/hc_preview verify "$provider" "$target" "$round" >> "tmp/repeat/$round-$provider.csv"
```

Start round 1 in this order — embedded, server, sqlite, postgres, mongo. Rotate left by one place each round through round 5. Stop and remove all test instances. Recalculate with `(cd report && blood run report.main -- ../tmp/repeat)`. Keep new results separate from the archived run.
