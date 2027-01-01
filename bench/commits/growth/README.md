# Does growing the journal in 64 KiB steps help?

**Keep the current write path.** Growing the file ahead of the append reduced the median in 18 of 32 pairs. At p95 the result split evenly. The journal sync itself had a lower median in only 17 pairs. The order of the runs affected the apparent benefit.

| Pooled latency | Current growth | 64 KiB steps |
| --- | ---: | ---: |
| Commit p50 | 1.310 ms | 1.271 ms |
| Commit p95 | 2.746 ms | 3.150 ms |
| Commit mean | 1.524 ms | 1.543 ms |
| Journal sync p50 | 0.675 ms | 0.659 ms |
| Journal sync p95 | 1.311 ms | 1.422 ms |

Each column pools 2,048 individually acknowledged updates. See the [raw samples](raw/) and [component summary](summary.csv).

## Paired results

The [per-pair differences](rounds.csv) subtract the baseline from the candidate. The median difference in commit p50 was −33.969 µs. The candidate was faster by 76.899 µs when run second and slower by 5.766 µs when run first, using the median difference in each order. Across 16 blocks of two adjacent pairs, the fourth and thirteenth sorted block averages were −111.004 and +29.881 µs. The median paired change in p95 was +9.758 µs. The [summary of paired differences](effects.csv) includes both orders, block averages and the number of wins. The pooled tail increased, but the paired evidence does not establish a consistent slowdown or speedup.

## Method and limits

On December 29, 2026, a [Blood runner](runner/main.blood) alternated the first variant across 32 consecutive pairs. Both used the same Blood 0.0.24 release binary on Linux x86-64, Btrfs and an AMD Ryzen AI 9 HX 370, pinned to logical CPU 2. Other processes shared the host. The one-minute load averages were 13.59 before and 16.91 after the run on 24 logical CPUs. Compare the two variants within this experiment.

Every fresh process seeded 1,024 stories and timed 64 individual updates. The [measurement layer](measure.blood.in) intercepted positional writes in both variants. In the candidate, the first timed write also checked the current file size and called `std.sys.Fs.truncate` to extend the journal to 65,536 bytes. The remaining writes fit inside the first window. This tests sparse file growth and changing the logical end of file. Physical block reservation and longer traces crossing multiple windows remain unmeasured.

Neither variant changed engine code. Both performed three writes per frame, a stable journal sync, the marker rename and a directory sync before acknowledgement. The candidate left 65,536 bytes on close, while the baseline left 18,760. Normal recovery trimmed the unpublished suffix. Each process reopened the file and checked all 1,024 scores. [All 32 pairs](pairs.csv) then matched byte for byte across the 18,760-byte journals, with identical zero-length marker files and checksummed boundaries at sequence 73. The timing excludes reopen and trimming. A change to the closed-file length would also affect tools that expect it to equal the committed boundary.

## Reproduce

From the repository root with Blood 0.0.30, the indicated Git history, tar and taskset, use a fresh directory on the target volume. The copy of the measurement code replaces only the benchmark entry point in the archive.

```sh
set -eu
study="$PWD/bench/commits/growth"
mkdir -p tmp
d=$(mktemp -d "$PWD/tmp/growth-replay-XXXXXXXX")
mkdir "$d/source"
git archive 387212a8cbf6cbb9de03fe8e026c143fd2f4fe69 | tar -C "$d/source" -xf -
cp "$study/measure.blood.in" "$d/source/bench/commits/main.blood"
cp -a "$study/runner" "$study/summary" "$d/"
cd "$d"
(
  cd source
  blood check --frozen bench/commits
  blood lint --frozen bench/commits
  blood test --engine native --frozen bench/commits
  blood build hc_commits.main --frozen --release -o ../measure
)
(cd runner && blood check --frozen && blood lint --frozen && blood test --engine native --frozen && blood build study.main --frozen --release -o ../runner-bin)
(cd summary && blood check --frozen && blood lint --frozen && blood test --engine native --frozen && blood build summarizer.main --frozen --release -o ../summary-bin)
./runner-bin
./summary-bin
```

To check the saved numbers offline from the repository root, use the [summarizer](summary/main.blood) on a disposable copy. It validates the sample order, timing totals and two required syncs. Per-round and pooled percentiles use nearest rank. The paired medians average the middle two values.

```sh
set -eu
study="$PWD/bench/commits/growth"
d=$(mktemp -d)
cp -a "$study/summary" "$study/raw" "$d/"
cd "$d"
(cd summary && blood build summarizer.main --frozen --release -o ../summary-bin)
./summary-bin
cmp "$study/summary.csv" summary.csv
cmp "$study/rounds.csv" rounds.csv
cmp "$study/effects.csv" effects.csv
```
