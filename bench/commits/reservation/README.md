# Does reserving disk space make a single durable commit faster?

**Keep the existing write path.** Across two runs the reservation candidate had a lower median in 31 of 64 pairs. Its 95th percentile was lower in 32 of 64. The first run looked promising, especially for the slowest commits, but the effect reversed on the repeat. All 128 journals reopened with the same rows and bytes.

| Pooled elapsed time, lower is better | Baseline | With reservation | Pairs favoring reservation |
| --- | ---: | ---: | ---: |
| First run, median | 1.074 ms | 1.059 ms | 18/32 |
| First run, p95 | 1.809 ms | 1.592 ms | 20/32 |
| Repeat, median | 1.233 ms | 1.234 ms | 13/32 |
| Repeat, p95 | 1.860 ms | 1.985 ms | 12/32 |

Each cell pools 32,768 individual commits. The last column compares each pair separately. The median paired difference in p95 changed from −18.666 µs to +139.592 µs. Even the journal sync by itself varied. Its p95 favored reservation in 24 of 32 pairs, then 14 of 32. See the [first summary](summary.csv), [first paired effects](effects.csv), [repeat summary](repeat/summary.csv) and [repeat paired effects](repeat/effects.csv). The [repeat observations](repeat/raw/) and [pair log](repeat/pairs.csv) use the same format as the first.

We repeated the experiment after seeing the first result, using the same binaries and fresh files. Both runs used Blood 0.0.24 on Linux x86-64, Btrfs and an AMD Ryzen AI 9 HX 370 on December 29, 2026. Other programs ran during both measurements. The one-minute system load average went from 22.63 to 16.08 during the first run and from 15.46 to 14.30 during the repeat on a 24-thread system. Compare the variants within each run. These results cannot establish performance on an isolated host or a different filesystem.

The measurement binary had SHA-256 `8f9999801a5c4a7251139c1becf5e3077ef5e00409879002873057bf014ce442`. Both runs produced a recovered journal with SHA-256 `9457147329929cd09e84be2690409bed0f270b80650253b0168a8b80cc865042`. The first calibration rejected an incorrect assumed frame size of 110 bytes. The runner now checks all 112 bytes per update, including bound parameters. Calibration files contribute no timings to these tables.

The recovery check covers an orderly close and an unused tail. Reserving physical space can bring forward a full-disk error. This experiment does not qualify the candidate for power loss, a full disk, concurrent writers or public traffic.

## What changed

The [earlier file-growth test](../growth/) extended the logical end of a file without reserving physical storage. This experiment asks the filesystem to allocate space. It runs on the same [Hemocortex revision](https://github.com/VampiricHQ/hemocortex/tree/387212a8cbf6cbb9de03fe8e026c143fd2f4fe69) as the earlier experiment. The timing layer and its single Linux system interface live in the benchmark package. The engine and its on-disk format are unchanged.

Each fresh process creates 1,024 stories. The timed loop visits every story exactly once and commits each score change separately. Both variants write the journal frame, wait for a stable journal sync, rename the marker and wait for the directory sync before returning success. The [measurement layer](measure.blood.in) records elapsed nanoseconds. The two allocation calls, including their file size checks, count toward the candidate's elapsed time. Setup and reopening fall outside the timer.

- The baseline appends to the journal normally.
- The candidate calls `posix_fallocate` for the first 64 KiB on update 1 and the first 128 KiB on update 482. It aborts on a reservation error. The seeded length is 11,592 bytes and each update adds 112 bytes.

The candidate's file length is 131,072 bytes on close. The published boundary is 126,280 bytes. Normal recovery trims the unused 4,792 bytes. Both variants reopen their own store and verify every score. The [runner](runner/main.blood) validates the frame sequence and checksums on the reference journal and requires all other journals to match it byte for byte. Every marker must record the same boundary, sequence 1,033 and last frame checksum.

The [raw observations](raw/) cover 32 pairs per run. Each pair starts two fresh processes on logical CPU 2. In odd pairs the baseline runs first. In even pairs the candidate runs first. [The paired manifest](pairs.csv) records this order and the common marker. The [summarizer](summary/main.blood) computes pooled nearest-rank percentiles and [separate differences](rounds.csv) for each pair. [Effects](effects.csv) subtract baseline time from candidate time, so a negative value favors reservation. The ABBA columns average the differences from adjacent pairs in opposite orders, then report the median and the fourth and thirteenth sorted values of those 16 blocks. These are descriptive statistics.

## Reproduce

Use Blood 0.0.24, Linux x86-64, Git history containing the measured revision, tar and taskset. From the repository root, use a fresh directory on the volume under study.

```sh
set -eu
study="$PWD/bench/commits/reservation"
mkdir -p tmp
d=$(mktemp -d "$PWD/tmp/reservation-XXXXXXXX")
mkdir "$d/source"
git archive 387212a8cbf6cbb9de03fe8e026c143fd2f4fe69 | tar -C "$d/source" -xf -
cp "$study/measure.blood.in" "$d/source/bench/commits/main.blood"
cp "$study/package.blood.in" "$d/source/bench/commits/package.blood"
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
mkdir repeat
cp measure runner-bin summary-bin repeat/
(cd repeat && ./runner-bin && ./summary-bin)
```

To recalculate the archived tables without running database trials, start again at the repository root.

```sh
set -eu
study="$PWD/bench/commits/reservation"
d=$(mktemp -d)
cp -a "$study/summary" "$study/raw" "$study/pairs.csv" "$study/repeat" "$d/"
cd "$d"
(cd summary && blood build summarizer.main --frozen --release -o ../summary-bin)
./summary-bin
(cd repeat && ../summary-bin)
for table in summary.csv rounds.csv effects.csv; do
  cmp "$study/$table" "$table"
  cmp "$study/repeat/$table" "repeat/$table"
done
```
