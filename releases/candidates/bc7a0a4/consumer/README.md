# Consumer compatibility check · 30 December 2026

The [Blood consumer](https://github.com/VampiricHQ/hemocortex/tree/bc7a0a4cf82acad02de6f2f0d74998df6f2be4f8/releases/0.0.1/probe) used the [development adapter](https://github.com/VampiricHQ/vamp_hemocortex/tree/6f7f7bc57bc3c814ec057a7799df56be6ad95093) and a separately compiled server from the same engine revision as the client. Only the adapter selection and the regenerated lock changed in the consumer. See [resolved dependencies](dependencies.jsonl).

Both the [default run](default.json) and the [explicit native run](native.json) passed four tests with no skips or cached verdicts. The default selected native for all four. Two tests exercise the consumer and two come from the engine dependency. The JSON files retain selected fields from Blood's test reports. The test name mentioning a tagged adapter comes from the original probe.

In each mode the probe rejected an invalid foreign key, verified both table counts and a bound join, rolled back a pair and committed it on retry. The two modes denied concurrent ownership of the journal in both directions. After acknowledging the second commit, the server received SIGKILL. Its replacement recovered both joined rows and shut down cleanly. A final embedded reopen returned the same [132 UTF-8 bytes](records.json) as the [original 0.0.1 records](https://github.com/VampiricHQ/hemocortex/blob/c0f9876b51c73887761eb2336da110378df93c40/releases/0.0.1/evidence/records.json). This tests local process failure on a running host. The development builds have no new release tag.

## Reproduce

Use Linux x86-64 with Git and Blood 0.0.24 including native compilation. Start in a full Hemocortex checkout. Run in Bash.

```sh
set -euo pipefail
umask 077
base=$(mktemp -d)
mkdir "$base/bin" "$base/tmp" "$base/engine" "$base/probe"
rev=bc7a0a4cf82acad02de6f2f0d74998df6f2be4f8
adapter=6f7f7bc57bc3c814ec057a7799df56be6ad95093
git archive "$rev" | tar -x -C "$base/engine"
git archive "$rev:releases/0.0.1/probe" | tar -x -C "$base/probe"
cd "$base"
export TMPDIR="$base/tmp" BLOOD_NO_VERDICT_CACHE=1 BLOOD_JOBS=2
export HC_RELEASE_SERVER="$base/bin/hc_server"
sed -i "s/tag: \"v0.0.1\"/rev: \"$adapter\"/" probe/package.blood
(cd engine && blood build hc_server.main --frozen --release -o ../bin/hc_server)
(
  cd probe
  blood pkg lock
  blood pkg fetch --frozen
  blood check --frozen
  blood lint --frozen
  blood test --frozen --show-output
  blood test --frozen --engine native --show-output
  blood build hc_release_probe.main --frozen --release -o ../bin/hc_release_probe
)
bin/hc_release_probe "$HC_RELEASE_SERVER" > records.json
cmp engine/releases/0.0.1/evidence/records.json records.json
```

The [input hashes](inputs.sha256) are relative to the temporary build directory. Binaries can differ across compilers and CPUs. Compare the logical records when rebuilding. To check the archived evidence itself, run `sha256sum -c SHA256SUMS` in this evidence directory.
