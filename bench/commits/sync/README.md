# Sharing durable syncs across ready writes

**Eight eligible embedded writes shared one stable journal sync and one directory sync.** Before group commit, the same writes needed eight of each. Each write still gets its own journal frame. Both builds wait for the committed boundary to reach stable storage before acknowledging success.

These are unscored measurements on a shared Linux x86-64 workstation on 30 December 2026. The reference build is [9ebb94a](https://github.com/VampiricHQ/hemocortex/tree/9ebb94a675977b126dfebe9dba2d1261a72bbd5d). The main comparison used Blood 0.0.24 release binaries, a fresh local Btrfs database and a Docker container capped at two logical CPUs (0–1), 4 GiB of memory and zero swap. The server and its clients shared that budget with only loopback networking. Six pairs per experiment alternated the first build. No observation was discarded.

## Final build on two CPUs and 4 GiB

After the first comparison, we capped queued wire bytes and accounted for large schema literals before staging appends. We repeated all 24 trials, including the reference runs. The [final measurements](confirm/summary.csv) are separate because host load changed. Both experiments used the same workloads described below. Each row has 768 samples per build except the eight-client row, which has 6,144. Times are in milliseconds. **Shorter is better.**

| Measurement | Median before → after | p99 before → after | Maximum before → after |
| --- | ---: | ---: | ---: |
| 1 embedded write, including syncs | 1.649 → 1.558 | 4.014 → 4.320 | 27.079 → 6.837 |
| 2 embedded writes, including syncs | 3.383 → 1.612 | 7.731 → 4.447 | 163.673 → 7.383 |
| 4 embedded writes, including syncs | 7.009 → 1.685 | 12.140 → 4.101 | 86.215 → 4.881 |
| 8 embedded writes, including syncs | 14.218 → 1.756 | 24.204 → 4.342 | 31.998 → 4.901 |
| 8 embedded writes, syncs alone | 12.739 → 1.468 | 21.650 → 3.942 | 28.978 → 4.528 |
| 1 client, individual reply | 1.542 → 1.488 | 3.938 → 3.547 | 10.509 → 8.004 |
| 8 clients, individual reply | 12.178 → 2.102 | 20.322 → 6.032 | 95.070 → 16.781 |

Across all six pairs, p99 improved for embedded batches of two, four and eight writes and for eight-client replies. The pooled eight-write sync time at p99 fell by a factor of 5.49. With eight clients, replies over 10 ms fell from 4,260 to 8. All 12 embedded journals again matched the hash below and all 12 server restarts recovered the expected rows. A lone embedded write regressed at p99 by 0.306 ms. A single write still requires both syncs and can still stall.

### One CPU and 1 GiB

We repeated all six pairs with the same release binaries, one CPU, 1 GiB of memory and zero swap. To reproduce these [smaller runs](small/summary.csv), substitute `--memory=1g --memory-swap=1g --cpus=1 --cpuset-cpus=0` in both Docker commands. Compare builds within a profile. The experiments ran at different times on a shared host.

| Measurement | Median before → after | p99 before → after | Maximum before → after |
| --- | ---: | ---: | ---: |
| 1 embedded write, including syncs | 1.382 → 1.431 | 3.699 → 3.720 | 8.956 → 8.513 |
| 2 embedded writes, including syncs | 2.824 → 1.454 | 6.589 → 3.671 | 11.131 → 4.992 |
| 4 embedded writes, including syncs | 5.852 → 1.519 | 13.236 → 4.291 | 42.110 → 9.728 |
| 8 embedded writes, including syncs | 11.889 → 1.586 | 31.693 → 3.537 | 120.107 → 7.804 |
| 8 embedded writes, syncs alone | 10.681 → 1.328 | 29.757 → 3.195 | 118.202 → 7.521 |
| 1 client, individual reply | 1.378 → 1.371 | 3.427 → 3.706 | 15.397 → 7.827 |
| 8 clients, individual reply | 11.532 → 1.593 | 24.007 → 4.575 | 113.642 → 14.950 |

All six pairs improved p99 for the grouped widths and for concurrent replies. Eight-client replies exceeding 10 ms fell from 4,767 to 8. Both single-write controls got slightly worse at p99. All embedded journals and markers matched the 4 GiB trials. Each server trial passed the same kill, restart and full state check.

### Where a single write waits

For the final build, sum `stable_ns` and `dir_ns` over the 768 width-one rows in each profile's six `embedded/*-after.csv` files. Divide by the sum of `elapsed_ns` for those same rows. Together the two syncs took 89.6% of elapsed time on the 4 GiB profile and 89.2% on the 1 GiB profile. For the eight slowest single writes by elapsed time in each run set, that share reached 95.1% and 93.4%, respectively.

Both waits matter. Directory sync took longer than journal sync in six of the eight slowest single writes at 4 GiB and four of eight at 1 GiB. The journal sync protects the bytes. The directory sync protects which bytes recovery treats as committed. A design that removes either wait needs an independently tested way to preserve both properties.

## First comparison on two CPUs and 4 GiB

### Embedded batches

Each observation covers the whole call to `sql.Db.run_batch(.Auto, ops)`. Every operation independently moves an indexed score. The [driver](../group_sync.blood) rotates the order of batch sizes over 128 rounds per trial. Each row below has 768 observations per build. Times are milliseconds. **Shorter is better.**

| Writes | Sync pairs before → after | Median before → after | p99 before → after | Maximum before → after |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 1 → 1 | 0.944 → 0.893 | 2.571 → 2.374 | 5.308 → 14.194 |
| 2 | 2 → 1 | 1.900 → 0.904 | 4.349 → 2.407 | 7.355 → 3.692 |
| 4 | 4 → 1 | 3.828 → 0.919 | 7.738 → 2.858 | 26.691 → 44.627 |
| 8 | 8 → 1 | 7.686 → 0.944 | 14.341 → 2.260 | 20.504 → 4.351 |

For eight writes, median time inside the sync calls fell from 7.371 to 0.878 ms and p99 from 13.682 to 1.963 ms. That is the sum of the actual flush waits for each batch, ranked after summing. Timing includes descheduling. The slowest four-write batch got worse, spending 42.945 of its 44.627 ms in the sync calls. This change cannot eliminate a slow physical flush.

We checked every response, queried each index key on the live owner, and reopened each database to verify all 1,024 rows. Across all 12 trials the final journals were byte-identical, with SHA-256 `5167f19ddf07cdfc78bcd0bb01ebed7281cb9dcdc5b16254bdc2689fad8f451d` and the same marker name. Each build performed 11,520 timed writes. The earlier one made 11,520 sync pairs. The new one made 3,072.

### Independent clients

The [loopback driver](../../group_server/) sent requests before collecting replies. It checked sequence numbers, verified one affected row per request and never retried. After each trial it killed the server, reopened the journal with a new server and checked the score of every row through a read-only client. Request arrival order can differ, so server comparisons use logical state. The server accepts only complete commands already available during a poll turn. It can publish a burst in multiple groups.

| Clients and measurement | Samples per build | Median before → after | p99 before → after | Maximum before → after |
| --- | ---: | ---: | ---: | ---: |
| 1 · reply | 768 | 1.496 → 1.327 | 4.045 → 3.920 | 15.340 → 8.251 |
| 8 · individual reply | 6,144 | 12.043 → 1.677 | 25.481 → 5.692 | 40.613 → 8.906 |
| 8 · all replies received | 768 | 12.417 → 1.762 | 26.501 → 6.201 | 40.630 → 8.932 |

All six pairs improved p99 with eight clients. The pooled reduction was 4.48×. Individual replies above 10 ms fell from 4,952 to zero in those runs. This closed-loop test does not predict open-loop capacity or a service-level guarantee.

In an [earlier pilot](pilot/summary.csv), a lone event also went through the pending queue. Its single-client p99 went from 1.846 to 2.852 ms. We added a direct dispatch path for lone events and repeated all six pairs, including the reference build. The reference timings also changed substantially. The pilot's eight-client p99 went from 13.895 to 4.619 ms. Both experiments support a benefit under concurrency. Neither establishes a reliable single-client speedup.

## Storage layout control

On the same volume we disabled Btrfs compression only in new disposable trial directories. Copy-on-write and checksums stayed enabled. The [layout experiment](layout/results.csv) used the unchanged reference build with `--tails`, 1,920 writes per setting in six alternating pairs. The [extent and journal checks](layout/journals.csv) confirmed the layout difference and identical journal bytes and markers. Pooled write p99 went from 1.369 to 1.358 ms. Combined sync p99 improved in only three pairs. Each setting had one write over 10 ms. We retained the original storage configuration.

## Reliability and limits

[Group commit](../../../spec/format.md#group-commit) preserves independent frames, checksums, stable file sync, publication by rename and directory sync. The engine undoes tentative changes before performing I/O. Readers cannot see the group until it is durable. An ineligible group declines before writing. A publication failure instead stops the owner and requires reopening and reconciliation. The [group tests](../../../engine/group_tests.blood) include duplicate keys, a late failure after a successful prefix, short writes, sync errors, pinned readers, explicit rollback, identity counters and reordered indexes.

The [process tests](../../../engine/journal_process_tests.blood) added 19 group stops across both formats, including a complete first frame and a partial second frame. The [simulator](../../../engine/group_crash_tests.blood) exercised 1,056 interruption cases for dependent ranked updates. Each recovery was checked twice. These tests do not qualify physical power-loss behavior. The [prior 1 GiB result](../../../spec/write-reliability.md) remains relevant to single-writer stalls.

All 281 tests passed in the [default](reliability/default.txt), [native debug](reliability/native.txt) and [native release](reliability/release.txt) runs. A focused set of 43 tests passed with [AddressSanitizer](reliability/asan.txt) and [UndefinedBehaviorSanitizer](reliability/ubsan.txt). These test processes used two-CPU Linux scopes with 4 GiB of memory and swap disabled. The timing trials used Docker.

## Repeat and audit

Export the reference revision into a new directory. Copy `bench/commits/{main,group_sync,group_report}.blood` from this checkout into its matching directory to build the identical embedded driver. From each root build `hc_commits.main` and the server entry (`hc_server_cli.main` in this checkout, `hc_server.main` on the reference revision) with `blood build TARGET --frozen --release -o OUTPUT`. Keep the [same server driver](../../group_server/README.md) for both. For embedded, repeat the following with a fresh directory and the corresponding executable, using `--serial` on the reference and `--grouped` on the candidate. The flags select the expected barrier counts. Both execute the same SQL batch API.

```sh
d=$(mktemp -d "$PWD/sync-trial-XXXXXXXX")
mkdir "$d/data"
blood build hc_commits.main --frozen --release -o "$d/measure"
docker run --rm --pull=never --network=none --cpus=2 --cpuset-cpus=0-1 \
  --memory=4g --memory-swap=4g --pids-limit=512 --read-only --cap-drop=ALL \
  --security-opt=no-new-privileges --user "$(id -u):$(id -g)" --workdir /host \
  -v "$d/measure:/measure:ro" -v "$d/data:/data:rw" \
  ubuntu@sha256:59ece4bf6b7ecc5850550e13c2703fd252715fa4b0108bddb402651f68274c4c \
  /measure --grouped /data/trial.hcx > "$d/run.csv"
```

The [summary](summary.csv) contains individual pairs and pooled results (pair 0). All percentiles use nearest rank. The [Blood verifier](../group_report.blood) checks hashes, schedule, sync counts, per-sample arithmetic, request IDs, row IDs and response ordering. The archive test also checks the pilot against the same embedded captures. Run from the current checkout root.

```sh
dir=bench/commits/sync
(cd "$dir" && sha256sum -c SHA256SUMS)
(cd "$dir/layout" && sha256sum -c SHA256SUMS)
"$d/measure" --summarize-groups "$dir" 2b2dbade1875706c187b29a86746ba84b436399a0df6a5a5e41325386980e0b5 > "$d/results.csv"
cmp "$d/results.csv" "$dir/summary.csv"
(cd "$dir/confirm" && sha256sum -c SHA256SUMS)
"$d/measure" --summarize-groups "$dir/confirm" 18547779827910fdaba51b881cc609d20b296f82f1cda7888d29d56e3dbe610a > "$d/final.csv"
cmp "$d/final.csv" "$dir/confirm/summary.csv"
(cd "$dir/small" && sha256sum -c SHA256SUMS)
"$d/measure" --summarize-groups "$dir/small" e48d7daa403498099bc746e5eca581eebc9f3eb197962409c876f56a8a5dd922 > "$d/small.csv"
cmp "$d/small.csv" "$dir/small/summary.csv"
blood test --frozen --engine native bench/commits/group_report.blood
```

For fresh data, use `embedded/1-before.csv`, `embedded/1-after.csv` through pair 6 and matching `server/` files. From that directory generate `LC_ALL=C sha256sum embedded/*.csv server/*.csv > SHA256SUMS` and pass the digest of the new manifest.
