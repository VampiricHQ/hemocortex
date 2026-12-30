# Hemocortex 0.0.1 · Experimental preview

[Download](https://github.com/maplepreneur/hemocortex/releases/tag/v0.0.1) · [Try both modes](QUICKSTART.md) · [Manifest](manifest.json) · [SHA-256](SHA256SUMS) · [Support limits](../../spec/support.md)

Start with the [quickstart](QUICKSTART.md) to verify a download and recover your first transaction without a compiler. The main archive includes a compiled embedded example, loopback server, handoff probe and verifier. The embedded library itself ships as [Blood source](../../engine/). The optional second archive adds the three application binaries, launchers and workflow runner.

## What passed

| Test | Result | Evidence |
| --- | --- | --- |
| Engine and server workspace, uncached | 160/160 default and 160/160 native | [Default](evidence/default.txt) · [Native](evidence/native.txt) |
| Logical journal recovery | 368 v1 and 304 v2 simulated cuts. Seven process kills during an individual score change | [Journal](evidence/crash.txt) · [Score](evidence/release-update.txt) |
| Release processes | 16 interruption schedules, two writer rounds and admission pressure at 32 sockets | [Release checks](evidence/n04.txt) |
| Experimental page store | 14 WAL tests, 6 checkpoint tests and 4 crash matrix tests | [WAL](evidence/s02.txt) · [Checkpoint](evidence/s03.txt) · [Matrix](evidence/s04.txt) |
| Tagged adapter and server | Bound join, invalid reference, rollback, ownership transfer, SIGKILL after acknowledgement and second reopen | [Test](probe/) · [Expected UTF-8 records](evidence/records.json) |
| Three private app workflows | 18/18 with keyboard and touch. Six additional reciprocal-like races. The release replay matched both files byte for byte | [Matrix](../../bench/journeys/results/matrix.csv) · [Races](../../bench/journeys/results/pairs.csv) |
| Manifest replay | Each mode handled 22 Nightwire, 29 Coven and 33 Fangmates requests plus restart verification | [Build host](evidence/host-replay.txt) · [Ubuntu with bundled launchers](evidence/ubuntu-pinned.txt) · [Ubuntu with release server](evidence/ubuntu-candidate.txt) |
| Negative controls | Rejected a changed byte in the embedded executable and an unexpected journal version | [Output](evidence/ubuntu-negative.txt) |

The focused tests overlap the full suites. The [initial failed browser run](../../bench/journeys/results/initial.csv) exposed a concurrent MongoDB vote returning 409. Nightwire now spaces retries after definite aborts. We reran the entire matrix, without changing the expected redirects or final vote count. SurrealDB was in the [latency comparison](../../bench/preview/) only.

## Which sources ran

The [build host](evidence/host.txt) used Blood 0.0.24, store `e480e909`, Linux 7.3.8-4-omarchy, glibc 2.44 and Btrfs. The artifacts require x86-64-v3. A second [Ubuntu 26.04.1 runtime](ubuntu.md) used fresh non-root containers with glibc 2.43, overlayfs and loopback only. It shared the host kernel. The [runtime input digests](evidence/ubuntu-inputs.sha256) identify the libraries and binaries. That replay exercised HTTP without browser automation. Neither environment simulated a physical power cut.

- The main example, engine, server and journey runner came from [387212a](https://github.com/maplepreneur/hemocortex/tree/387212a8cbf6cbb9de03fe8e026c143fd2f4fe69). The release tag adds this evidence and two independent Blood packages, [probe](probe/) and [verify](verify/). Journal format 2 is the default for new files. The wire version is 1.
- [Adapter v0.0.1](https://github.com/maplepreneur/vamp_hemocortex/tree/80f44d0c6e953e8eaf6f032cc5328f6141d9adb7) locks the embedded library and its client to [860d7cd](https://github.com/maplepreneur/hemocortex/tree/860d7cdb43cec4db24e9a4a384fb1182da647bab). Each app uses those same dependencies and its own vendored Vampiric packages. The manifest's framework field identifies the [CLI base](https://github.com/maplepreneur/vampiric-web/tree/6358b3f12ecaee5fc05bef94d78c4d011d2a7100) for [local generator checks](../../spec/integration.md). No unpublished CLI changes are needed to run the apps.
- [Nightwire](https://github.com/maplepreneur/nightwire/blob/4c37cba/docs/hemocortex-0.0.1.md), [Coven](https://github.com/maplepreneur/coven/blob/529e43c/docs/hemocortex-0.0.1.md) and [Fangmates](https://github.com/maplepreneur/fangmates/blob/7cd13b6/docs/hemocortex-0.0.1.md) have individual guides. Use the full app revisions in the manifest for exact replay. The guides were added afterwards.

## Build and verify from source

Use Blood 0.0.24 with native compilation and Git. Start in an empty working directory. The tagged tree includes the verification packages. The second checkout fixes the implementation used for the main binaries.

```sh
set -eu
base="$PWD"
git clone --branch v0.0.1 https://github.com/maplepreneur/hemocortex.git release
git clone https://github.com/maplepreneur/hemocortex.git source
cd source
git checkout --detach 387212a8cbf6cbb9de03fe8e026c143fd2f4fe69
mkdir -p tmp/s04-disk "$base/bin"
export TMPDIR="$PWD/tmp/s04-disk" BLOOD_NO_VERDICT_CACHE=1
blood check --frozen
blood lint --frozen
blood test --frozen --show-output
blood test --engine native --frozen --show-output
blood test --engine native --release -k N04 --show-output
blood test --engine native --release -k 'single-row autocommit survives' --show-output
blood test --engine native --frozen --show-output engine/recovery_tests.blood engine/format_tests.blood engine/crash_tests.blood
for suite in S02 S03 S04; do
  blood test --engine native -k "$suite" --show-output
done
blood build hc_server.main --frozen --release -o "$base/bin/hc_server"
blood build hc_example.main --frozen --release -o "$base/bin/hc_example"
"$base/bin/hc_example" "$base/likes.hcx" init
"$base/bin/hc_example" "$base/likes.hcx" reply
"$base/bin/hc_example" "$base/likes.hcx" reply
"$base/bin/hc_example" "$base/likes.hcx" read
export HC_RELEASE_SERVER="$base/bin/hc_server"
cd "$base/release/releases/0.0.1"
for package in probe verify; do
  (
    cd "$package"
    blood pkg fetch --frozen
    blood check --frozen
    blood lint --frozen
    blood test --frozen
    blood test --frozen --engine native
  )
done
(cd probe && blood build hc_release_probe.main --frozen --release -o "$base/bin/hc_release_probe")
(cd verify && blood build hc_verify.main --frozen --release -o "$base/bin/hc_verify")
"$base/bin/hc_release_probe" "$HC_RELEASE_SERVER" > "$base/records.json"
cmp evidence/records.json "$base/records.json"
```

One like becomes two likes and one match. Repeating the reply leaves exactly one match. A clean consumer with the installed toolchain fetched four locked dependencies and reproduced the expected records. A separately compiled probe had a different binary digest. Compare logical records for source builds. Use `hc_verify` with the downloaded artifacts for byte-level validation.

To repeat the comparison on a trusted machine, follow the [application prerequisites and build commands](../../bench/journeys/README.md) in the `source` checkout. In `bench/journeys`, with `apps` and `init` from that guide, run the checks below. The full matrix uses Docker, Chromium and the named native drivers. There is no need to point it at a running database.

```sh
tmp/journeys --matrix "$apps" "$init" > tmp/matrix.csv
cmp results/matrix.csv tmp/matrix.csv
tmp/journeys --pairs "$apps" "$init" > tmp/pairs.csv
cmp results/pairs.csv tmp/pairs.csv
```

Keep a copy of this tag and its manifest for future compatibility checks. This is the first preview. No earlier released manifest exists.
