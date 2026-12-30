# Would a single journal write reduce latency?

**Keep the current implementation.** The candidate won 8 of 32 paired median comparisons. Time outside the two sync calls, the part this change targeted, split 16 wins to 16 losses. The median paired change there was a saving of only 0.311 µs. This experiment gives us no reliable reason to change the engine.

The [candidate](candidate.patch) combines the prefix, payload and trailer in one buffer for version 2 frames up to 4,096 bytes. A single positional write saves two system calls at the cost of a copy. Both versions require a complete write and preserve the ordering of journal sync, marker rename, directory sync and acknowledgement. Version 1 and larger frames use the original path.

## What we measured

On December 29, 2026, the [runner](runner/main.blood) alternated which release build went first for 32 pairs on Btrfs, Linux x86-64 and a Ryzen AI 9 HX 370, with each client pinned to logical CPU 2. Each fresh process seeded 1,024 rows, timed 64 separately acknowledged updates, and checked all 1,024 rows on reopen. [All 32 pairs](pairs.csv) produced identical 18,760-byte journals and matching committed boundaries. All 64 processes passed.

| Build | Updates | Median | p95 |
| --- | ---: | ---: | ---: |
| [860d7cd](https://github.com/maplepreneur/hemocortex/tree/860d7cdb43cec4db24e9a4a384fb1182da647bab) | 2,048 | 1.428 ms | 3.837 ms |
| One write for small frames | 2,048 | 1.514 ms | 3.974 ms |

Shorter is better. These are [pooled latencies](summary.csv) from an instrumented run. The CPU was shared. One-minute system load averaged 25.62 at the start and 22.81 at the end on 24 logical CPUs. Avoid comparing these absolute times with the [earlier nine-round database comparison](../../preview/).

The [raw samples](raw/) include every run. In the [paired results](rounds.csv), negative differences favor the candidate. The [summary of differences](effects.csv) shows a median increase of 77.836 µs in the per-round medians. Grouping adjacent pairs into 16 blocks balances the order. Across those blocks the fourth and thirteenth sorted differences were −73 and +220 µs. The variation leaves the size and direction of any general effect uncertain.

The initial crash test failed because it numbered the old individual writes, including setup. The [test changes](candidate-tests.patch) target the new write positions and exercise short writes at 110, 4,096 and 4,097 bytes, an interrupted UPDATE and repeated recovery. All 21 targeted native checks passed after this correction. Neither patch is installed in the engine.

## Reproduce

Run from the repository root with Blood 0.0.24, Git history including 860d7cd, tar, patch and taskset. Use a fresh directory for each run.

```sh
set -eu
study="$PWD/bench/commits/coalescing"
mkdir -p tmp
d=$(mktemp -d "$PWD/tmp/single-replay-XXXXXXXX")
mkdir "$d/baseline" "$d/candidate"
git archive 860d7cdb43cec4db24e9a4a384fb1182da647bab | tar -C "$d/baseline" -xf -
cp -a "$d/baseline/." "$d/candidate/"
patch --directory="$d/candidate" --strip=2 < "$study/candidate.patch"
patch --directory="$d/candidate" --strip=2 < "$study/candidate-tests.patch"
cp -a "$study/runner" "$study/summary" "$d/"
cd "$d"
(cd baseline && blood build hc_commits.main --release --frozen -o ../base-measure)
(cd candidate && blood build hc_commits.main --release --frozen -o ../single-measure)
(
  cd candidate
  blood check --frozen
  blood lint --frozen
  BLOOD_NO_VERDICT_CACHE=1 blood test --engine native --frozen --show-output \
    engine/crash_tests.blood engine/format_tests.blood engine/autocommit_update_tests.blood \
    engine/recovery_tests.blood engine/small_write_tests.blood bench/commits/report.blood
)
(cd runner && blood check --frozen && blood lint --frozen && blood build study.main --release --frozen -o ../runner-bin)
./runner-bin > execution.log
(cd summary && blood check --frozen && blood lint --frozen && blood test --frozen && blood build summarizer.main --frozen -o ../summary-bin)
./summary-bin
```


To verify the saved data offline, copy the [summary package](summary/) and [raw directory](raw/) into a fresh directory and run the last two commands there. The summarizer validates sample order, both sync durations, the absence of a replacement file sync and the time balance for each sample.
