# Verify a replica on a second storage host

Run this Linux rehearsal with **disposable data only**. It checks the encrypted artifacts produced by the [loopback replica driver](../group_server/README.md#measure-replica-lag). The source and recovery commands run independently. The recovery host needs no connection to the writer, the schedule, the first vault or the original trial directory.

A successful local run verifies the procedure. To qualify independent storage, a human operator must supply a separate host and storage, verify failure-domain separation independently and record how the original host was made unavailable. A second directory, a second mount or a success report alone cannot prove that separation.

## Prepare a source trial

Use Blood 0.0.24 from the workspace root. Build trusted binaries for each host from the same checkout. Keep the build, trial and recovery paths absolute and canonical. Use stable operator-owned 0700 directories and 0600 data files. Create a fresh source directory and run one trial.

```sh
umask 077
d=$(mktemp -d)
blood build --frozen --dev --opt 0 hc_storage_host.main -o "$d/host"
blood build --frozen --dev --opt 0 hc_group_server.main -o "$d/driver"
blood build --frozen --dev --opt 0 hc_server.main -o "$d/server"
blood build --frozen --dev --opt 0 hc_maintain_cli.main -o "$d/operator"
"$d/driver" --replica "$d/server" "$d/operator" "$d/trial" > "$d/report.json"
```

For a [full five-minute retention interval](../group_server/README.md#verify-a-full-five-minute-retention-interval), replace `--replica` with `--replica-retention-timer` in the last command. Allow at least six minutes. Use a successful, unmodified driver report and preserve its complete trial until staging finishes. The first and last receipts must still be available.

```sh
"$d/host" stage "$d/trial" "$d/report.json" "$d/trust" "$d/transfer"
```

Both output directories must be new and separate from the trial. You can put `transfer` directly on a dedicated, private mount with file and directory sync support. Stage reads only the copies needed for the two selected generations. It writes the sealed files, syncs them, reads them back and checks their lengths and SHA-256 digests. Keep the reported file and byte totals.

## Deliver three separate inputs

1. Put **only the contents of `transfer`** on the storage under test. Use the site's approved transport and preserve file permissions. These files are encrypted journal windows. No primary archive, key, receipt, observed SQL value or application identifier belongs on that transport.
2. Deliver **`trust` separately** through an authenticated channel under independent custody. It contains two generation manifests and `evidence.json` with the observed insert replies, expected journal hashes and generation IDs. The receiver relies on this evidence. A digest supplied by the storage being tested cannot establish its own authenticity.
3. Make the 32-byte fixture key from **`trial/key`** available as a separate, private regular file through the site's key recovery process. Never embed it in a command, report or shipment.

A recovery machine can mount the independently stored files read-only. It must have its own trusted builds of `hc_storage_host.main` and `hc_maintain_cli.main`. Disconnect access to the source and its working directories before verification. Keep the original test artifacts offline for diagnosis.

## Retrieve and recover

Set `host` and `operator` to the local executable paths. Set `trust`, `key` and `transfer` to the three delivered paths. Use a separate private parent for recovery. For a local rehearsal you can use the paths produced above, taking care to detach the key first.

```sh
umask 077
recovery=$(mktemp -d)
"$host" verify "$operator" "$trust" "$key" "$transfer" "$recovery/work"
```

Only accept exit zero with `status` equal to `verified`. Compare the shipment totals with the source. Record the host and storage arrangement, build revision, evidence custody and source isolation separately from the JSON. The verifier has no remote transport credentials. It retrieves from a filesystem supplied by the operator, using only fixed filenames pinned by the trusted receipts. It rejects unexpected transport entries, linked files, wrong permissions and altered bytes. Each manifest is limited to 16 history copies of 4 MiB each. Paired original payloads and arbitrary production backups are outside this fixture.

The receiver calls the actual maintenance operator with just the local mirror and key aliases. It checks the full timelines, restores three journals and compares each journal digest with the independent source observation. It reopens every result through embedded SQL and checks every ID and score, allowing a partially captured final burst. It also requires a missing ciphertext, a single changed bit and a point one nanosecond beyond the tip to fail with no restored target. Only a new working directory receives damaged copies.

| Observation | Fast trial | Timed trial |
| --- | --- | --- |
| First observed outage | 2 of 19 inserts, 17 missing | 8 of 152 inserts, 144 missing |
| Earlier point read from final generation | Original two-row publication | Exactly 300 seconds before the latest publication |
| Latest verified inserts | 19 of 19 | 936 of 936 |
| `checked_300s` | false | true |

`outage_lag_ns` uses the original client's monotonic clock at its outage sample and the earliest missing reply. It never compares clocks across hosts. `retrieved_ns` measures the receiver's sealed file retrieval, local sync and readback. It excludes prior transport to the storage host and later recovery. `checked_at_ns` is the requested historical UTC point. `selected_ns` is the last complete publication at or before it. Rows absent from an intentionally historical restore are separate from the outage loss count.

Failed runs can leave partial outputs. Use fresh paths for all retries. Keep the working directory private because it contains plaintext recovered journals. Discard all disposable data and key material under the site's cleanup procedure when finished.

## Verify sustained writes

For a [six-minute paced run](../group_server/README.md#sustain-writes-through-the-retention-window), use the sustained commands on matching builds. Check for `storage_sustained=1` with `--sustained-version`. Stage on the source side while the trial and its observer files are still available.

```sh
"$d/host" stage-sustained "$d/sustained" "$d/sustained.json" "$d/trust" "$d/transfer"
```

Use [the same three deliveries](#deliver-three-separate-inputs). This version writes six trusted generation manifests and a private `evidence.json` of up to 1 MiB. It binds all 5,768 observed writes, five export timings and seven journal digests to the trial. Each manifest may list up to 32 sealed windows of at most 4 MiB each. The encrypted shipment includes a shared file only once. Keep the separate `sustained/key` and trust directory out of that shipment.

Disconnect the source. On the recovery side, set the same five input paths as for [basic retrieval](#retrieve-and-recover) and use a new destination.

```sh
umask 077
recovery=$(mktemp -d)
"$host" verify-sustained "$operator" "$trust" "$key" "$transfer" "$recovery/work" > "$recovery/result.json"
jq -e '.version == 2 and .status == "verified" and (.captures | length) == 5 and
       .checked_300s and .acknowledged == 5768 and .recovered == .acknowledged' "$recovery/result.json"
```

Require both commands to succeed. The [receiver](active_transfer.blood) verifies all six timelines against one database and reopens the five intermediate journals, the requested cutoff and the latest journal. It checks the actual missing IDs and lag at each capture, then compares row values and journal digests. It must also refuse a missing file, an altered file and a request one nanosecond after the latest publication. Record source isolation and storage placement separately. [The local results](../../roadmap/PROGRESS.md#recover-a-full-window-during-sustained-writes) cover two filesystems on one machine.

## Focused native tests

Use the source build paths from above. The process test starts the loopback driver, detaches the key, removes the entire source fixture, then verifies both generations and rejects a wrong key. It skips when all three opt-in variables are absent. The input, routing and SQL comparison tests run without them.

```sh
HC_STORAGE_DRIVER="$d/driver" HC_STORAGE_SERVER="$d/server" HC_STORAGE_MAINTAIN="$d/operator" \
  blood test --engine native --frozen --slot storage-host bench/storage_host/
```
