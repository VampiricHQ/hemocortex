# When the same voter submits twice

A redirected read on Nightwire can start while the server is finishing a duplicate vote. The insert skips the duplicate, yet the original writer copied the whole catalog for the reader. The last reader then paid to free it. This experiment isolates both costs in the file-backed engine used by both builds.

**An overlapping read made the difference.** Median commit time fell from 1.633 to 0.926 ms, a factor of **1.76×**. With a reader that started just after the commit, the medians were 0.937 and 0.939 ms. These timings describe a duplicate insert with 32,768 unrelated notes. They cannot predict throughput for a complete application.

## What was measured

On 30 December 2026 we ran six paired rounds with Blood 0.0.24 native release binaries on one pinned CPU of an AMD Ryzen AI 9 HX 370, Linux 7.3.8 and Btrfs. This was a shared workstation. Each binary used a new database for every round. We alternated which build ran first and, within each round, which reader started first. Each cell below includes all 192 observations. Times are in milliseconds and **lower is better**.

| Reader at commit | Build | Median commit | p95 commit | Median journal sync | Median directory sync | Median other commit work | Median reader close |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Active | Before | 1.633 | 2.156 | 0.509 | 0.403 | 0.709 | 0.610 |
| Active | After | 0.926 | 1.079 | 0.486 | 0.409 | 0.030 | <0.001 |
| Starts later | Before | 0.937 | 1.080 | 0.496 | 0.402 | 0.035 | <0.001 |
| Starts later | After | 0.939 | 1.088 | 0.495 | 0.408 | 0.031 | <0.001 |

The [raw samples](SHA256SUMS) record each interval separately. Other commit work is elapsed commit time minus the two measured syncs for that sample. It includes allocation, journal encoding, writes, rename and scheduling. The separate medians do not add up. The [summary](summary.csv) uses nearest-rank percentiles and nanoseconds. Its `commit_and_close` column sums only those two intervals for each sample.

The slowest control commit on the updated build took 22.86 ms, including a 22.25 ms journal sync. That sample raises the mean for readers starting later from 0.964 ms before to 1.063 ms after. The median and p95 for that control changed by less than 1%. The timings do not establish the cause of the slow sync.

The [probe](../replay.blood) inserts one real vote, then submits the same key with a different timestamp using `ON CONFLICT DO NOTHING`. Each duplicate affects zero rows. The probe requires a growing journal, a stable journal sync and a directory sync for every commit. Every reader must see the original timestamp. Reopening must recover exactly that one vote and every note, including its text. An earlier invocation without `--replay` measured the ordinary score update. Those files have a different header and are excluded.

## Why sharing is safe here

The [updated writer](../../../engine/writer.blood) checks the complete set of private changes. It requires only append operations, no appended rows and no identity columns. A skipped insert can consume an identity. On any doubt, the writer preserves a separate catalog. The [commit path](../../../engine/database.blood) still writes and syncs the journal and publishes the durable marker. Only after success can the current read-only transactions share the identical published catalog. Older snapshots stay pinned and stale deferred transactions still conflict.

The [regression tests](../../../engine/writer_replay_tests.blood) include multiple reader generations, a later real write, mixed changes, an identity gap, rollback and a failed flush. The original engine retained one unnecessary catalog in the first test. The updated engine retains none until a real change arrives.

## Replay the numbers

From the current Hemocortex checkout, use Blood 0.0.30. The verifier checks file hashes, paired order, sample counts and sync accounting.

```sh
set -eu
dir=bench/commits/duplicates
(cd "$dir" && sha256sum -c SHA256SUMS)
blood test --frozen -k 'duplicate benchmark'
blood run hc_commits.main --frozen -- --summarize-replay "$dir" d7f694524def055d9c8e7a8077b51f97d66fc8d99cc481d0d3ae5946ca310826 | cmp - "$dir/summary.csv"
```

## Repeat the experiment

The [baseline](https://github.com/VampiricHQ/hemocortex/tree/129a5efde4be6102da9ac1737eb0c5840225c427) and [updated engine](https://github.com/VampiricHQ/hemocortex/tree/bc7a0a4cf82acad02de6f2f0d74998df6f2be4f8) use the same probe source. Start at the root of a full clone. Pick a disk-backed working directory and a suitable CPU for your machine. A new run will have its own checksums.

```sh
set -eu
umask 077
work=$(mktemp -d "$HOME/duplicate-votes.XXXXXXXX")
for version in before after; do
  rev=129a5efde4be6102da9ac1737eb0c5840225c427
  if test "$version" = after; then rev=bc7a0a4cf82acad02de6f2f0d74998df6f2be4f8; fi
  mkdir "$work/src-$version"
  git archive "$rev" | tar -x -C "$work/src-$version"
  (cd "$work/src-$version" && blood build hc_commits.main --frozen --release -o "$work/$version")
done
sha256sum "$work/before" "$work/after"
mkdir "$work/data"
for r in 1 2 3 4 5 6; do
  order="before after"
  if test $((r % 2)) = 0; then order="after before"; fi
  for version in $order; do
    taskset -c 0 "$work/$version" --replay "$work/$r-$version.hcx" > "$work/data/$r-$version.csv"
  done
done
(cd "$work/data" && sha256sum *.csv > SHA256SUMS)
pin=$(sha256sum "$work/data/SHA256SUMS" | cut -d' ' -f1)
blood run hc_commits.main --frozen -- --summarize-replay "$work/data" "$pin"
```

| Release probe | SHA-256 |
| --- | --- |
| Before | `4f4fffcbbd54ec06c0f917ccce9b2587db336c4a5180f101c59714a6b0c0b34f` |
| After | `94bd72f206cf96ad9c6a43dfa2577536bf639ec1156babac9b65e29183d9bc8d` |
