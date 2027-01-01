# Recovering from a full disk and a busy database

**All six bounded runs recovered the two acknowledged commits.** Each then accepted one retry, reopened at journal sequence 3 and returned one match and 40 intact notes to Mira and Sol. Ren’s visibility query returned zero. These are SQL fixtures for the experimental logical journal. The [application comparison](../bench/journeys/) covers HTTP permissions separately.

## What ran

The [Blood 0.0.24 pressure tool](../tools/pressure/) pins the engine and client to [387212a](https://github.com/VampiricHQ/hemocortex/tree/387212a8cbf6cbb9de03fe8e026c143fd2f4fe69). The standalone process is the [0.0.1 release server](../releases/0.0.1/manifest.json). Each row used its own non-root Ubuntu 26.04.1 container on Linux x86-64, one 1 MiB database tmpfs, cgroup v2 CPU quotas, the listed memory ceiling and no swap. There was no external network or host mount.

| Mode | CPU quota | Memory limit | Owner peak at failure¹ | Owner peak after reopen¹ | Reopen and verify |
| --- | ---: | ---: | ---: | ---: | ---: |
| Embedded | 1 | 512 MiB | 3,232 KiB | 3,248 KiB | 196 µs |
| Server | 1 | 512 MiB | 3,068 KiB | 3,080 KiB | 3,471 µs |
| Embedded | 1 | 1 GiB | 3,112 KiB | 3,128 KiB | 177 µs |
| Server | 1 | 1 GiB | 3,140 KiB | 3,152 KiB | 2,013 µs |
| Embedded | 2 | 4 GiB | 3,112 KiB | 3,128 KiB | 189 µs |
| Server | 2 | 4 GiB | 3,136 KiB | 3,204 KiB | 2,633 µs |

¹ [Recorded results](../tools/pressure/evidence/ubuntu.jsonl) use Linux `VmHWM` sampled just after the failed append and after the retry. Embedded uses the same process throughout and its peak includes the tool. The two server samples use different server processes and exclude the client. CPU quotas do not pin cores. Each duration is one observation from opening the database through checking the recovered rows, including process startup and the handshake in server mode. The runs test admission and space exhaustion under memory limits. They do not exhaust RAM, measure throughput, simulate power loss or complete the planned 24-hour soak.

### Failure and recovery sequence

1. [Admission](../tools/pressure/limits.blood) holds 32 read transactions in embedded mode or 32 handshaken peers on the server. Eight extra attempts must each return `Busy`. After those slots are released, a read snapshot stays open through Mira's committed like and for another 100 ms. It still sees the old result. A fresh reader sees the new one. Exercise 64 more read transactions or 64 new client connections.
2. [Storage pressure](../tools/pressure/disk.blood) requires an empty, dedicated 1 MiB tmpfs at `/pressure` under UID 65534. The tool separately caps allocation attempts at 1 MiB. It reserves 1,044,480 bytes in a new filler file and requires an actual Linux `ENOSPC` (errno 28). A 2 MiB mount was rejected before creating files.
3. [The transaction](../tools/pressure/pairs.blood) stages Sol’s reciprocal like, the match, 40 bound messages and a receipt. It verifies all of them inside the transaction. The commit must return `Connection`. The journal grew from 575 to 4,096 bytes, leaving a 3,521-byte partial append. The checked version 2 marker stayed at sequence 2, offset 575.
4. [Recovery](../tools/pressure/main.blood) closes the embedded owner or kills the standalone server with `SIGKILL`. The tool removes **only its own filler** before reopening. The engine trims the unpublished tail. The tool verifies the exact original like and receipt, no reciprocal like, no match and no notes before retrying. A generic `Connection` error alone never authorizes a retry.
5. The retry commits and a repeat finds the existing receipt without mutating. After a second reopen the journal is 17,696 bytes at sequence 3. All message IDs, bodies, both receipts and the two directions agree. With the owner closed, a second capped allocation measured **1,028,096 bytes free** in whole 4 KiB blocks. The tool removes its test directory and checks that the private mount is empty before printing a success receipt. This is an expendable test volume. Never create a filler file on a live database filesystem.

## Repeat the bounded runs

Use Linux x86-64 with a native Blood 0.0.30 toolchain, Git, Docker, cgroup v2 and the Ubuntu image below already present. Start in the Hemocortex checkout. The offline tests use ordinary temporary fixtures and never fill a filesystem. For the live tests use the verified `hc_server` from the [release quickstart](../releases/0.0.1/QUICKSTART.md). Set `HC_SERVER` to its absolute path.

```sh
set -eu -o pipefail
out=$(mktemp -d)
(
  cd tools/pressure
  blood check --frozen
  blood lint --frozen
  blood test --frozen
  BLOOD_NO_VERDICT_CACHE=1 blood test --engine native --frozen
  blood build hc_pressure.main --release --frozen -o "$out/hc_pressure"
)
install -m755 "$HC_SERVER" "$out/hc_server"
cd "$out"
echo "c05073c8bf1766db428e9ac34cdc7d1575b3b87bf86998b122252839b71db10e  hc_server" | sha256sum -c -
image=ubuntu@sha256:59ece4bf6b7ecc5850550e13c2703fd252715fa4b0108bddb402651f68274c4c
export DOCKER_HOST=unix:///var/run/docker.sock
for ram in 512m 1g 4g; do
  if [ "$ram" = 4g ]; then cores=2; else cores=1; fi
  for mode in embedded server; do
    if [ "$mode" = server ]; then set -- server /work/hc_server; else set -- embedded; fi
    tar cf - hc_server hc_pressure |
      docker run --rm -i --pull=never --network=none --read-only \
        --user=65534:65534 --cap-drop ALL --security-opt no-new-privileges \
        --cpus="$cores" --memory="$ram" --memory-swap="$ram" \
        --tmpfs /work:rw,exec,nosuid,nodev,size=32m,uid=65534,gid=65534,mode=0700 \
        --tmpfs /pressure:rw,noexec,nosuid,nodev,size=1m,uid=65534,gid=65534,mode=0700 \
        --workdir /work --entrypoint /bin/sh "$image" -eu -c '
          tar xf - --no-same-owner
          cat /sys/fs/cgroup/cpu.max /sys/fs/cgroup/memory.swap.max >&2
          exec ./hc_pressure "$@"
        ' pressure "$@"
  done
done | tee pressure.jsonl
```

Expect six JSON lines. The diagnostics on stderr give the CPU quota and period in microseconds, then the swap limit in bytes. The recorded quotas were 100000/100000 or 200000/100000 with a swap limit of zero. Keep the output and tool digests with each run. The recorded pressure executable had SHA-256 `0f58d01206a9164cfa5ac2ea1a16048b01d6f27a15477cdf86eeabec390dcb58`. The [offline receipt test](../tools/pressure/receipts_tests.blood) rejects missing budgets, missing fields and wrong recovery or visibility outcomes in the checked-in results. Any unexpected error or missing receipt leaves that run open.

## Proposed endurance run

**Pending.** Run two independent 24-hour trials, one per mode, at 1 CPU and 1,073,741,824 bytes each. Add one 60-minute pressure trial per mode at each of 1 CPU with 536,870,912 bytes and 2 CPUs with 4,294,967,296 bytes. Disable swap. Pin the app, helpers and database together. Reserve a separate core for a Blood load generator and its independent acknowledgement log. Use one fresh, quota-limited 8 GiB local filesystem for each trial and a separate volume for the log. Record CPU model, affinity, kernel, filesystem and mount options, artifact hashes, trace digest and seed. Use only fictional records.

- **Workload.** Warm up for five minutes. Then offer ten actions per second independently of completions. Repeat a deterministically shuffled block of 100 actions with 60 discovery reads, 30 decisions and 10 conversations. Use seed 1 and unique action IDs. Schedule retries with the same ID and opposing likes from different visitors. Reset disposable rooms at defined generation boundaries only after comparing their recorded receipts. Keep durable history across restarts.
- **Reader and churn.** Every ten minutes hold a snapshot for 30 seconds while writes continue. Confirm it stays stable and the next reader sees the commit. In server mode also stall one result consumer beyond the five-second send deadline. Cycle 64 new connections each minute. In embedded mode cycle read transactions. Bound pending work to 64 at the driver and record excess arrivals as refused.
- **Overload and restart.** Once per hour occupy all 32 slots for ten seconds, inject eight further requests and require bounded rejection followed by a successful fresh request. Every six hours kill the database owner after an acknowledgement, restart it and independently verify the action log. For the one-hour trials, do this at minutes 20 and 40. During the final hour repeat the full-disk sequence on a separate disposable quota fixture with the same resource limits. Keep any unexplained journal or marker intact.
- **Sampling.** Every ten seconds record cgroup memory current, peak, file cache and OOM events, process RSS, CPU usage, database and log sizes, free blocks, active transactions, pending and refused actions, retries, scheduled and completed counts, and last acknowledged sequence. Record elapsed restart time, recovered sequence and available capacity after each incident. The logical SQL journal has no checkpoint command. Mark checkpoints unavailable there. If testing the separate page store, record generation, checkpoint start and end times, bytes reclaimed and pinned readers separately.
- **Acceptance and cleanup.** Reconcile every uncertain action against both receipts and base records before permitting replay. Require zero missing acknowledgements, partial pairs, duplicate matches, unauthorized notes, unexplained errors and leaked sessions. Require admission to resume within five seconds of releasing load and a successful checked write within 30 seconds of restart or storage relief. Stop on OOM, an unbounded queue, an invalid fixture or a failed comparison. Capture logs and preserve failing evidence. Close clients, stop only the owned processes, verify zero remaining listeners and release only trial-owned resources. Publish every failure and recovery interval before considering rollout.
