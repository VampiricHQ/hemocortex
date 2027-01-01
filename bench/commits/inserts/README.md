# Durable inserts with and without an overlapping reader

**December 30, 2026.** Each transaction inserted one new indexed post into an existing collection of 102,400. The commit waited for the stable journal sync, the atomic marker rename and the directory sync. Every release build used the same journal format and limits. All 12 trials reopened successfully and produced identical journal bytes and the same marker.

The [driver](../inserts.blood) alternates two schedules. For *pinned*, the reader starts after the insert statement and before commit. The old view must survive the commit. For *unpinned*, the reader starts after the commit. The benchmark uses a single thread to control the overlap. It measures one writer with a real reader snapshot, without lock contention or HTTP.

| Reader at commit | Original median | New median | Median ratio | Original p95 | New p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Pinned | 9.118 ms | 0.855 ms | 10.67× | 10.816 ms | 0.977 ms |
| None | 1.439 ms | 0.857 ms | 1.68× | 1.912 ms | 0.967 ms |

Lower times are better. The ratio divides original by new using unrounded values. The [summary](summary.csv) reports wall time in nanoseconds. `writer_total` sums BEGIN, statement and COMMIT for each individual insert, excluding the separate reader operations. The median and p95 use nearest ranks 96 and 183 of 192 observations for each schedule and binary. Both the median and p95 improved in every paired round. This is an unscored experiment on a shared Linux workstation. It does not measure peak throughput or predict application latency.

## What changed

The [writer](../../../engine/writer.blood) records the insertion positions for a first single-row append and moves the affected part of each sorted index in one operation. A writer that publishes with a short-lived reader can retain the edits needed to restore that reader's version. It previously copied the whole catalog. A reader that survives another change can still require that copy. [SQL snapshot rules](../../../spec/sql.md#statement-rollback-inside-a-transaction) describe the boundaries and fallback paths.

With an old reader, median time inside commit excluding the two syncs fell from 7.727 ms to 0.028 ms. Median reader close fell from 5.365 ms to 230 ns. Without an old reader, median statement time fell from 377 µs to 9 µs. The journal and directory waits varied too. Their combined median in the unpinned case fell from 0.956 to 0.818 ms, so attributing the entire difference to index work would overstate the gain. The slowest optimized pinned write took 7.16 ms, including 7.13 ms in syncs. Every recorded sample counts, including outliers.

## Check the results offline

Run from the Hemocortex workspace root with Blood 0.0.30. The [reader](../replay_report.blood) checks the pinned manifest, all sample hashes, alternating pair order, positive sync times and time accounting before calculating percentiles.

```sh
set -eu
dir=bench/commits/inserts
(cd "$dir" && sha256sum -c SHA256SUMS)
blood run hc_commits.main -- --summarize-inserts "$dir" \
  06190b987c26458b22e31b9533a830912b3645e29334428bd0b68ae813cba659 | cmp - "$dir/summary.csv"
```

## Run the comparison again

Use Bash on Linux with Docker, a writable Btrfs directory, a native release compiler and the Ubuntu image below already available. We used two logical CPUs, a 4 GiB memory limit and no swap. Each run used a new database on disk. Odd rounds started with the original engine, even rounds with the optimized engine. Only the measurement driver was added to the [original engine](https://github.com/VampiricHQ/hemocortex/tree/a993be2c5b4285a44b0d15cbc3bcae486d74be88). The summary command and archive test were added after collection. They do not run in the timed path. Setup, import and verification are outside the reported phases. The script leaves results in a new private directory.

```sh
set -eu
umask 077
d=$(mktemp -d "$HOME/hemocortex-inserts.XXXXXXXX")
echo "$d"
mkdir "$d/before"
git archive a993be2c5b4285a44b0d15cbc3bcae486d74be88 | tar -xC "$d/before"
cp bench/commits/{main,inserts,replay_report}.blood "$d/before/bench/commits/"
(cd "$d/before" && blood build hc_commits.main --release --frozen -o "$d/before-inserts")
blood build hc_commits.main --release --frozen -o "$d/after-inserts"
for round in 1 2 3 4 5 6; do
  builds="before after"
  if [ "$((round%2))" = 0 ]; then builds="after before"; fi
  for build in $builds; do
    run="$d/$round-$build"
    mkdir "$run"
    docker run --rm --pull=never --network=none --read-only --pids-limit=512 \
      --memory=4g --memory-swap=4g --cpus=2 --cpuset-cpus=0-1 \
      --cap-drop=ALL --security-opt=no-new-privileges --user "$(id -u):$(id -g)" \
      --workdir /host -v "$d/$build-inserts:/measure:ro" -v "$run:/data:rw" \
      ubuntu@sha256:59ece4bf6b7ecc5850550e13c2703fd252715fa4b0108bddb402651f68274c4c \
      /measure --inserts /data/trial.hcx > "$run.csv"
    cmp "$d/1-before/trial.hcx" "$run/trial.hcx"
    test "$(ls "$d/1-before/trial.hcx.head")" = "$(ls "$run/trial.hcx.head")"
  done
done
(cd "$d" && for n in 1 2 3 4 5 6; do sha256sum "$n-after.csv" "$n-before.csv"; done > SHA256SUMS)
pin=$(sha256sum "$d/SHA256SUMS" | cut -d' ' -f1)
"$d/after-inserts" --summarize-inserts "$d" "$pin"
```

The original journal SHA-256 was `837a9c2fc211194b62742b6d8cf3f0376637bd7158bfa7a78cbf22389d5f16e5`. Its marker was `48435848454144322ee38b000000000042000000000000009e9f46113997b705`. The [forced process exits](../../../engine/journal_process_tests.blood) and [simulated faults](../../../engine/crash_tests.blood) exercise recovery separately. Reopening after a benchmark is only an orderly restart.
