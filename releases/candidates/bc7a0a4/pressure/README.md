# Full-disk recovery on the shared-reader candidate

All six bounded runs recovered both acknowledged commits after a partial append. A single retry then created one match and 40 intact messages. Replaying its receipt made no further change. The two participants could read the notes and the third member could read none.

The [candidate](https://github.com/VampiricHQ/hemocortex/tree/bc7a0a4cf82acad02de6f2f0d74998df6f2be4f8) supplied the embedded engine, client and standalone server. The [pressure tool](https://github.com/VampiricHQ/hemocortex/tree/bc7a0a4cf82acad02de6f2f0d74998df6f2be4f8/tools/pressure) used that same revision for both Git dependencies. The protocol version still reads `0.0.1`. See [build hashes](builds.sha256) for the exact local binaries and dependency records.

On 30 December 2026 from 12:30:25 to 12:30:28 UTC, six disposable containers ran on Linux 7.3.8-4-omarchy x86-64, Docker 29.10.1 and cgroup v2. Every container used the same local Ubuntu image, a read-only root, UID 65534 and a dedicated 1 MiB database tmpfs. There was no external network or host mount. [Cgroup readings](limits.csv) are in the same order as the [receipts](ubuntu.jsonl). The five fields are mode, CPU quota and period in microseconds, memory maximum in bytes and swap maximum in bytes.

| Mode | CPU quota | Memory limit | Peak KiB at failure | Peak KiB after reopen | Open and verify |
| --- | ---: | ---: | ---: | ---: | ---: |
| Embedded | 1 | 512 MiB | 3,272 | 3,292 | 81 µs |
| Server | 1 | 512 MiB | 3,108 | 3,196 | 1,039 µs |
| Embedded | 1 | 1 GiB | 3,268 | 3,288 | 86 µs |
| Server | 1 | 1 GiB | 3,180 | 3,060 | 1,184 µs |
| Embedded | 2 | 4 GiB | 3,200 | 3,220 | 85 µs |
| Server | 2 | 4 GiB | 3,228 | 3,184 | 1,369 µs |

Each run occupied 32 transaction or connection slots, observed eight `Busy` replies, checked an old snapshot through a commit and cycled 64 more readers. A capped allocation reached Linux `ENOSPC`. The failed commit grew the journal from 575 to 4,096 bytes while the marker remained at sequence 2 and offset 575. The tool closed the embedded owner or killed the server with `SIGKILL`, removed its filler and verified recovery before retrying. A second reopen found 17,696 bytes at sequence 3 and 1,028,096 bytes of space available.

Peak values are the database owner's Linux `VmHWM`. The embedded process includes the tool and stays alive. The server samples come from different processes and exclude the client. Each duration is one observation on a shared host with CPU quotas, including server startup and handshake when applicable. These runs cover storage exhaustion, admission and recovery. They establish no throughput ranking and leave power loss, RAM exhaustion and extended soak tests open.

## Verify saved results

Use Blood 0.0.24 and Git in a full Hemocortex checkout. Set `evidence` to the absolute directory containing this document. The command below checks the received data offline in a disposable copy. It does not start a server or fill a filesystem.

```sh
set -euo pipefail
umask 077
candidate=bc7a0a4cf82acad02de6f2f0d74998df6f2be4f8
(cd "$evidence" && sha256sum -c SHA256SUMS)
work=$(mktemp -d)
mkdir "$work"/{engine,tool,bin,tmp,evidence}
git archive "$candidate" | tar xf - -C "$work/engine"
git archive "$candidate:tools/pressure" | tar xf - -C "$work/tool"
sed -i "s/387212a8cbf6cbb9de03fe8e026c143fd2f4fe69/$candidate/g" "$work/tool/package.blood"
export TMPDIR="$work/tmp" BLOOD_JOBS=2 BLOOD_NO_VERDICT_CACHE=1
cd "$work/tool"
blood pkg lock
blood check --frozen
blood lint --frozen
cp "$evidence/ubuntu.jsonl" evidence/ubuntu.jsonl
blood test --frozen
blood test --frozen --engine native
```

Have the pinned packages available locally for offline use. The recorded builds used Blood 0.0.24 store vintage `e480e909`, with compiler affinity set to CPUs 9–11 and 21–23. We ran the seven tests on both engines with the original receipts before building and repeated both suites with the new receipts after the live run. All four test runs passed with no skips.

## Repeat the bounded checks

Use the same Bash session and the disposable copy above. Docker must already have the pinned image. Keep the exact mount, isolation and quota options. The tool checks the dedicated tmpfs before touching it and separately bounds its filler writes. Never run the filler on a live filesystem.

```sh
cd "$work/tool"
blood build hc_pressure.main --release --frozen -o "$work/bin/hc_pressure"
cd "$work/engine"
blood build hc_server.main --release --frozen -o "$work/bin/hc_server"
cd "$work"
chmod 755 bin/hc_pressure bin/hc_server
sha256sum bin/hc_pressure bin/hc_server tool/package.blood tool/package.lock engine/package.lock > evidence/builds.sha256
cd "$work/bin"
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
          read quota period < /sys/fs/cgroup/cpu.max
          read bytes < /sys/fs/cgroup/memory.max
          read swap < /sys/fs/cgroup/memory.swap.max
          echo "$1,$quota,$period,$bytes,$swap" >&2
          exec ./hc_pressure "$@"
        ' pressure "$@"
  done
done > ../evidence/ubuntu.jsonl 2> ../evidence/limits.csv
cd "$work"
cmp "$evidence/limits.csv" evidence/limits.csv
cp evidence/ubuntu.jsonl tool/evidence/ubuntu.jsonl
(cd tool && blood test --frozen && blood test --frozen --engine native)
```

Check the new receipts and build digests under `$work/evidence`. The recorded hashes apply to this build. Timings and memory readings can vary on repetition.
