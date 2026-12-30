# Bulk inserts and journal replay

How much work should one 128-row insert repeat for rows that already passed constraint checks? This [Blood benchmark](../append.blood) appends 64 batches to the same table inside one immediate transaction. Each of the 8,192 rows has an increasing primary key, an interleaved secondary index key and a foreign key to one of 128 existing threads. It commits once, closes the database, reopens it and checks the row count. SQL text generation, schema creation and the final row-by-row audit are outside the timed intervals.

**Median elapsed time in milliseconds, shorter is better.** Each column is the median of that interval over 16 fresh files per build. Load through commit is the median of the per-file sums. It can differ from the sum of two medians.

| Engine | Stage inserts | Commit alone | Load through commit | Reopen through count |
| --- | ---: | ---: | ---: | ---: |
| [Before](https://github.com/VampiricHQ/hemocortex/tree/d15838d57ca024d579cc5f6437981369c250d8a5) | 78.887 | 1.938 | 80.941 | 69.175 |
| Incremental references | 65.026 | 1.964 | 67.058 | 55.086 |
| Incremental indexes | 33.674 | 1.752 | 35.389 | 22.229 |
| Both | 18.913 | 1.708 | 20.672 | 7.923 |

In this workload the combined engine completed the load **3.92× faster** and reached the first count after reopen **8.73× faster**, using ratios of the full-precision medians. Across the [16 paired rounds](samples.csv), the corresponding ratios ranged from 3.73 to 3.99 and 7.12 to 9.04. All 64 journal files were byte-identical, SHA-256 `74172036a9ec96ef670b395e4280ffdad48d640b671abbab8a6a1d08a3bc4baa`. Each run checked all IDs and their thread assignments after reopening and rejected an orphan.

## Why this helps

On a pure append, existing parent keys are unchanged. [Foreign key validation](../../../engine/sql_catalog.blood) can check the new children against the final statement snapshot, including self-references to later rows in the same batch. An upsert that rewrites an earlier row still requires full validation. Parent key updates, deletes and catalog recovery retain their existing checks.

The [index code](../../../engine/index.blood) previously sorted the entire order again for each batch above 32 rows. An ordered suffix can now extend the existing vector directly. For interleaved keys it sorts the new ordinals and merges them backwards, preserving row order for ties. Full rebuilds still handle rewrites. The log format, stable syncs and commit marker are unchanged.

## Single-row control

The [individual update samples](single/) used the [original commit probe](../) for ten pairs of fresh files. The first build alternated each round. Both builds made 640 separately committed updates and verified every final row on reopen. Matched journals were identical. The pooled median moved from **0.956 ms to 0.967 ms**, about 1.2% higher. The nearest-rank p95 was 1.200 ms before and 1.197 ms after. There is no evidence of a single-row speedup here.

## Nightwire check

A separate [60-second diagnostic](nightwire.json) ran [Nightwire b8a4e05](https://github.com/VampiricHQ/nightwire/tree/b8a4e05/benchmark) with its pinned adapter 50d2324, this revision's release `hc_server.main` and the [Vampiric host](https://github.com/VampiricHQ/vampiric.dev/tree/85a01bd/benchmarks/database/host). The app and server shared one core and 1 GiB. It imported the large fixture in 44.56 seconds before measurement. Of 100 scheduled actions, 99 succeeded. The competing votes at IDs 5 and 6 overlapped. ID 5 received HTTP 503 after one database call and ID 6 succeeded. The missing acknowledgement was never retried. This run failed the control and is excluded. A direct comparison against the old server would require a matched baseline.

A [second run](nightwire-admission.json) kept the same server binary and used an isolated build with the [new adapter's admission loop](https://github.com/VampiricHQ/vamp_hemocortex/blob/140121bbd1ef667fa0e21f6da6fe627b0b3d103d/adapter.blood#L132). Two simultaneous votes reached the form handler. Each received a redirect and a successful follow-up GET. All 100 actions completed, with no HTTP retries. The driver observed p95 of 224.90 ms. The longest dispatch delay was 0.240 ms.

The adapter waits only on a definite refusal to start an immediate write transaction. After the initial attempt it can wait 8, 16, 32 and 64 ms outside the lock. Database call time includes that wait. Neither statements nor commits are resubmitted. [Two-session tests](https://github.com/VampiricHQ/vamp_hemocortex/blob/140121bbd1ef667fa0e21f6da6fe627b0b3d103d/server_tests.blood) release the writer at each boundary and check one stored row per transaction.

The [packaged run](nightwire-pinned.json) repeated the same trial using the published [Nightwire lockfile](https://github.com/VampiricHQ/nightwire/blob/9a0130479fbd6e50596890b9ace0abb9ea10b079/package.lock), its bundled server and the new adapter. It completed 100 of 100 actions, including both overlapping votes, with no HTTP retries. Imports took 45.52 seconds outside the measured window. The p95 was 223.04 ms, and the maximum dispatch delay was 1.35 ms. The two votes took 574.92 and 532.19 ms from their common scheduled arrival. The 120 ms limit covers intentional admission sleeps only.

These are exploratory checks of the HTTP paths. All three retain `state_checked: false`. Independent reconciliation after reopen and a quiet, repeated capacity study are still required. To repeat the packaged check, build [Nightwire's benchmark](https://github.com/VampiricHQ/nightwire/tree/9a0130479fbd6e50596890b9ace0abb9ea10b079/benchmark) and bundled `demo_db` in that checkout. From the [trial host directory](https://github.com/VampiricHQ/vampiric.dev/tree/85a01bd/benchmarks/database/host), set `TMPDIR` to local disk and use a CPU on a separate physical core for the driver.

```sh
taskset -c 8 "$build/db_host" --trial small-vps 0 nightwire "$app" server scored 1 100
```

The [six additional quick controls](apps/) used [Nightwire 9a01304](https://github.com/VampiricHQ/nightwire/tree/9a01304), [Coven 247993e](https://github.com/VampiricHQ/coven/tree/247993e) and [Fangmates e04efb3](https://github.com/VampiricHQ/fangmates/tree/e04efb3) with both embedded and standalone Hemocortex. Each ran `--exercise micro` with `quick 1 100`, one service core, a 512 MiB limit and swap disabled. All 600 HTTP actions succeeded with no HTTP retries or missed race pairs. Keep the [earlier failures](https://github.com/VampiricHQ/vampiric.dev/blob/85a01bd/benchmarks/database/host/CONTROLS.md) alongside these runs. Workload sizes and host load differed.

## Reproduce

Use Blood 0.0.24 and a new path on local storage. The run used a shared Linux x86-64 development machine, AMD Ryzen AI 9 HX 370, Btrfs and CPU 8. It did not simulate a power outage or compare competing databases. These are local embedded engine measurements. They do not establish application capacity or a hardware-independent speedup.

From the checkout root, choose a free CPU and a fresh file for every invocation.

```sh
mkdir -p tmp
blood build hc_commits.main --frozen --release -o tmp/commit-probe
taskset -c 8 tmp/commit-probe --append tmp/bulk.hcx
taskset -c 8 tmp/commit-probe tmp/single.hcx
(cd bench/commits/append/chart && blood run --frozen --) > tmp/append.svg
```

The first probe invocation prints load, commit and reopen nanoseconds. The second prints a row per update. The [chart generator](chart/) validates all 64 rows of the published CSV and renders the before and after medians.

To reconstruct the four builds, put this revision's `bench/commits/main.blood` and `bench/commits/append.blood` into four clean copies of d15838d. Use its unchanged engine for `before`. For `refs`, copy the new `engine/sql_catalog.blood` and `engine/sql_writes.blood`. For `index`, copy the new `engine/index.blood`. For `combined`, copy all three. Build each with the same command. Rotate the starting build one position per round in the order shown in the table. For 16 values take the arithmetic mean of sorted positions 8 and 9. Keep all samples.
