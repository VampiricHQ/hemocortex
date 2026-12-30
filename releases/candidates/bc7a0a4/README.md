# Hemocortex development build bc7a0a4

**[Decision and replay instructions](decision.md)** · Stay opt-in. The isolated performance comparisons are pending.

**30 December 2026 · Linux x86-64.** After changing how readers share snapshots during [duplicate votes](../../../spec/performance.md), we rebuilt the three apps with the [same engine](https://github.com/VampiricHQ/hemocortex/tree/bc7a0a4cf82acad02de6f2f0d74998df6f2be4f8) for embedded and server mode. The [manifest](manifest.json) records those builds, the [Vampiric adapter](https://github.com/VampiricHQ/vamp_hemocortex/tree/6f7f7bc57bc3c814ec057a7799df56be6ad95093), the framework and the tools used to check them.

This is a development snapshot. The [0.0.1 release](../../0.0.1/) and its original manifest remain available. Both builds report `0.0.1`, use journal version 2 for new files and speak wire version 1. The current [verifier](../../0.0.1/verify/) checks the exact public manifest and executable hashes and prints the development commit for this snapshot. The original download only verifies the original release.

## What survived a restart

| Run locally | Requests per mode | Restored transaction | Restored rows |
| --- | ---: | ---: | ---: |
| [Nightwire](https://github.com/VampiricHQ/nightwire#run-locally) | 22 | 11 | 21 |
| [Coven](https://github.com/VampiricHQ/coven#run-locally) | 29 | 13 | 15 |
| [Fangmates](https://github.com/VampiricHQ/fangmates#run-locally) | 33 | 15 | 20 |

The table covers small private fixtures. Each [local journey](recovery/manifest-replay.txt) checked the data again after reopening. Each backup restored into a fresh location, opened embedded and handed off to a server. Both [the app launcher](recovery/restore.csv) and [the standalone build](recovery/standalone.csv) read the same journal sizes, transaction positions and record counts. Timings are individual observations.

- **Shared access.** [Twelve two-reader HTTPS runs](shared/) passed on the direct and packaged builds. The live view closed when a reader left the board, lost a friendship or was blocked. The three projects run locally.
- **Committed records.** A [fresh consumer](consumer/) exercised bound queries, foreign keys, rollback, retry and exclusive ownership. Killing the server after commit and reopening returned the [same two joined rows](consumer/records.json) as the original release.
- **Full disk.** In [six runs](pressure/), a partial append filled a 1 MiB filesystem. Both acknowledged commits survived. One retry produced one match and 40 messages. The third member saw none. We tested both modes at 512 MiB, 1 GiB and 4 GiB of memory.
- **Second environment.** Two [offline Ubuntu replays](ubuntu/) ran all six app and mode combinations with different launchers. A third container confirmed that the verifier rejected a changed binary and an unexpected journal version. The containers shared the host kernel.
- **Other databases.** The [six-configuration study](https://github.com/VampiricHQ/vampiric.dev/tree/602e1088c0b4556a87a3a7fcd63e2f37df74b763/benchmarks/database/results/qualification-v2) used the same app revisions for 18 browser journeys, six simultaneous-like races, three worker handoffs and 18 crash checks. Its larger fixtures and 1,800 scheduled actions are separate from the table above.

These results cover simulated interruptions, process crashes and bounded disk exhaustion. They do not establish power-loss behavior, sustained capacity or a performance ranking. Keep [experimental support limits](../../../spec/support.md) in mind. Use fictional data and trusted loopback connections. SQLite remains the default for new Vampiric apps.

## Check the evidence offline

Start in a full checkout of Hemocortex with Blood 0.0.24. The native tests run the verifier against both published manifests and a substituted digest. The checksum lists cover the stored reports and input records.

```sh
set -eu
hc=$PWD
evidence="$hc/releases/candidates/bc7a0a4"
(cd "$evidence" && sha256sum -c SHA256SUMS)
for group in consumer pressure ubuntu shared; do
  (cd "$evidence/$group" && sha256sum -c SHA256SUMS)
done
cmp "$evidence/consumer/records.json" releases/0.0.1/evidence/records.json
(cd releases/0.0.1/verify && blood check --frozen && blood lint --frozen &&
 blood test --frozen && blood test --engine native --frozen)
```

## Repeat the recovery tests

In the same shell, use a disposable checkout of the engine revision. The [default](recovery/default.txt) and [explicit native](recovery/native.txt) runs each passed 230 tests. The focused commands below repeat parts of the suite. Their counts overlap.

```sh
umask 077
engine=$(mktemp -d)
git archive bc7a0a4cf82acad02de6f2f0d74998df6f2be4f8 | tar -x -C "$engine"
(
  cd "$engine"
  export BLOOD_NO_VERDICT_CACHE=1
  blood check --frozen
  blood lint --frozen
  blood test --frozen --show-output
  blood test --frozen --engine native --show-output
  blood test --frozen --engine native --release --show-output -k N04
  blood test --frozen --engine native --release --show-output -k 'single-row autocommit survives'
  blood test --frozen --engine native --show-output engine/recovery_tests.blood engine/format_tests.blood engine/crash_tests.blood
  for group in S02 S03 S04 R02; do
    blood test --frozen --engine native --show-output -k "$group"
  done
)
```

Inspect the [release owner](recovery/release_owners.txt), [single commit](recovery/release_commit.txt), [logical journal](recovery/journal.txt), [page log](recovery/storage_wal.txt), [checkpoint](recovery/checkpoints.txt), [crash](recovery/crash_matrix.txt) and [restore](recovery/restore.txt) results. One test interrupts a commit before the reply. An unacknowledged change can already be durable, so the caller must check the application key before retrying.

## Replay the development manifest

Run the [consumer build](consumer/#reproduce) first. Keep `base` and `hc` set in the same Bash shell. For app verification, also follow the [three app build instructions](../../../bench/journeys/results/readers/#reproduce-on-linux-x86-64) from `"$hc"`. Use `382e677e069435cb653c5cc41110f728647cd827:bench/journeys` for the runner archive to match this run. The builds leave `apps` and `work` set. Keep the source checkout intact for the verifier.

```sh
(cd "$base/engine" && blood build hc_example.main --frozen --release -o "$base/bin/hc_example")
(cd "$hc/releases/0.0.1/verify" && blood build hc_verify.main --frozen --release -o "$base/bin/hc_verify")
"$base/bin/hc_verify" "$evidence/manifest.json" "$base/bin"
"$base/bin/hc_verify" "$evidence/manifest.json" "$base/bin" --apps "$apps" "$work/check"
```

Compiler and CPU differences can change binary hashes. If the files differ, compare the [logical output](consumer/records.json) and run the source tests. The verifier accepts the recorded bytes only. For the isolated [Ubuntu replay](ubuntu/), set `release="$base"`, copy `"$base/records.json"` to `"$base/evidence/records.json"` in a new `evidence` directory, and set `staged="$apps"`, `journeys="$work/check"` and `verifier="$base/bin/hc_verify"`.
