# Durable writes over loopback

This Blood driver measures one active connection and eight active connections to one journal owner. It starts a supplied Hemocortex server on an ephemeral loopback port. Use a disposable directory on the filesystem under test. The driver refuses an existing journal or marker path and leaves both behind for inspection.

## Run on Linux

From the workspace root with Blood 0.0.30 and the pinned local Ubuntu image, select two available logical CPUs. Keep the release driver identical across server builds. The example uses a fresh bind mount so data is on the host test volume. Keep other writes to that volume to a minimum.

```sh
set -eu
umask 077
d=$(mktemp -d "$PWD/server-trial-XXXXXXXX")
mkdir "$d/data"
blood build hc_group_server.main --release --frozen -o "$d/driver"
blood build hc_server_cli.main --release --frozen -o "$d/server"
docker run --rm --pull=never --network=none --memory=4g --memory-swap=4g \
  --cpus=2 --cpuset-cpus=0-1 --pids-limit=512 --read-only --cap-drop=ALL \
  --security-opt=no-new-privileges --user "$(id -u):$(id -g)" --workdir /host \
  -v "$d/driver:/driver:ro" -v "$d/server:/server:ro" -v "$d/data:/data:rw" \
  ubuntu@sha256:59ece4bf6b7ecc5850550e13c2703fd252715fa4b0108bddb402651f68274c4c \
  /driver /server /data/trial.hcx > "$d/run.csv"
wc -l "$d/run.csv"
```

## Workload and interpretation

The seed contains 1,024 primary keys with zero scores. Eight persistent sockets complete independent protocol v1 handshakes against the advertised server PID and version. In 128 rounds the same client process alternates the order of two workloads. Even rounds send a singleton through socket zero first. Odd rounds start with a burst across all eight sockets. The seven other sockets stay idle during the singleton.

Every request is an independent autocommit UPDATE with bound values. The eight-way workload visits every row exactly once. The control adds a distinguishable larger increment on 128 distinct rows. Each burst sends every frame before polling for any replies. There is no deliberate delay. The OS and server can process a partial burst while the client is sending. Eight requests in flight do not establish that eight commits shared one flush. Each response must match the connection-local request number and report exactly one row changed. The driver aborts on an unexpected reply, send failure or timeout. It never retries.

After the last reply the driver closes its connections and sends SIGKILL to the owner. It waits for the kill, starts the same executable on the same journal, checks every ID and score in order through a read-only client, then requires clean shutdown. Only a successful run emits CSV. Process death exercises restart while the host kernel stays running. Physical power loss needs a separate test.

## CSV

A successful run has one header and 1,152 observations. All intervals are wall-clock nanoseconds. Lower is better.

* `round`, `width` and `slot` identify each response. Each round has one row for width 1 and eight for width 8. Output is in send order. `request_id` is local to that socket and `row_id` identifies the update.
* `send_offset_ns` measures from just before the first send to just before this send. `all_sent_ns` measures from the same origin to the return from sending all frames.
* `response_ns` measures from just before this send to a complete, decoded and checked reply observed through the shared poller. It includes client scheduling and socket overhead. Use every row at the chosen width for response percentiles.
* `burst_ns` measures through the last decoded reply from the same burst origin. It includes sending, polling and response checks. Count each burst once by filtering to `slot=0`. Each width has 128 bursts. For throughput, divide the number of updates by the sum of burst durations in seconds for that width. This excludes seed, frame preparation, formatting, restart and verification.
