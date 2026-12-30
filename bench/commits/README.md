# Cost of a durable score update

Use `hc_commits` to time the [preview](../preview/) workload inside the embedded engine. It intercepts the filesystem calls for timing only. The real filesystem performs each operation. Use a new file on the target volume. The command refuses an existing path, seeds 1,024 rows, commits 64 separate updates and checks every row after reopening. It writes the CSV only after verification.

From the repository root, with Blood 0.0.24 and native release compilation available, run the following commands.

```sh
mkdir -p tmp
d=$(mktemp -d "$PWD/tmp/commit-XXXXXXXX")
blood build hc_commits.main --release --frozen -o "$d/measure"
"$d/measure" "$d/trial.hcx" > "$d/trace.csv"
```

Each row is in nanoseconds. The first stable file sync covers the journal. The next covers the replacement head when one is necessary. The directory sync makes the new name durable. Remaining wall time includes planning, snapshot work, writes, rename, execution, scheduling and the observer itself. It is not a CPU counter.

For a pair of nine-round runs named `1-v1.csv` through `9-v1.csv` and `1-v2.csv` through `9-v2.csv`, run `"$d/measure" --summarize DIRECTORY`. It checks sample numbering, expected sync categories and time accounting. Each configuration has 576 observations. The component means add to the total mean within rounding error. Component medians need not sum to the total median. Use the uninstrumented preview for cross-database comparisons.
