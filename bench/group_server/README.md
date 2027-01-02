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

## Measure replica lag

Run this separate [recovery exercise](replica_trial.blood) on a trusted local machine with Blood 0.0.24. It needs two ephemeral loopback listeners at a time. The driver creates its own key and fictional database under a **new** private directory. Keep the directory private after the run. It contains the key, plaintext journals, restores and client trace.

```sh
set -eu
umask 077
d=$(mktemp -d)
blood build --frozen --dev --opt 0 hc_group_server.main -o "$d/driver"
blood build --frozen --dev --opt 0 hc_server.main -o "$d/server"
blood build --frozen --dev --opt 0 hc_maintain_cli.main -o "$d/operator"
"$d/driver" --replica "$d/server" "$d/operator" "$d/fast" > "$d/fast.json"
"$d/driver" --replica-timer "$d/server" "$d/operator" "$d/timed" > "$d/timed.json"
cat "$d/timed.json"
```

The fast run approves the same policy a second time so the next slot is due immediately. The timed run waits for the regular 60-second slot, then continues writing for about 12 seconds during the outage. Both runs follow this sequence.

1. A single client creates a table and inserts two rows. The driver verifies the first [replica generation](../../docs/operations.md#replicate-encrypted-backups). The [observer](replica_trace.blood) saves IDs, scores and times in `observer/acks.json` after each successful insert reply. Each save completes before the next write.
2. Write five more rows. Replace the mirror directory with an empty one. Require the scheduled tick to refuse the changed destination, retain the old generation and leave the slot pending. Write twelve more rows across two rotations.
3. Return the original directory. Before retrying, select the old generation, recover its latest point and read all rows on a new loopback server. The two recovered rows must match the first two acknowledgments exactly.
4. Retry the pending tick. Terminate only the driver's live server, rename the entire primary directory to `offline`, then restore with the new generation, mirror and key. Compare all nineteen IDs and scores. A gap, duplicate, changed row, extra row, unexpected reply or invalid observation stops the run without a success report.

Read `outage` and `caught_up` together. `acknowledged` includes only successful insert replies. The initial table creation accounts for the extra journal sequence. `lag_ns` is the age of the oldest missing acknowledgment when the sample began. A complete restore has zero lag. Check the row count as well because a missing write at the exact sampling instant can also have zero age. Timestamps for elapsed time use one monotonic clock. The UTC fields are for matching logs.

`restore_ns` includes timeline selection, recovery, startup and the read comparison. `retry_ns` covers the retry and status check. Both exclude cutover. The exercise uses separate directories on one host and a sequential writer. It cannot demonstrate sustained protection, remote storage survival or the recovery of writes with unknown outcomes.

### Measure lag with concurrent clients

Use the same three development binaries and a fresh directory for each [eight-client exercise](replica_load.blood). The operator must support [managed replica retention](../../docs/operations.md#manage-replica-retention). Allow just over two minutes for the second run.

```sh
"$d/driver" --replica-burst "$d/server" "$d/operator" "$d/bursts" > "$d/bursts.json"
"$d/driver" --replica-burst-timer "$d/server" "$d/operator" "$d/two-slots" > "$d/two-slots.json"
cat "$d/two-slots.json"
```

The driver submits 16 bursts of eight independent inserts. Each burst opens eight loopback sockets and verifies the server PID. The [client](replica_burst.blood) sends every request before polling for replies. It saves each send and reply time in ID order after observing all eight successful replies. A missing reply or failed trace write aborts the run. A request in flight need not share a commit group with any other request.

| Sample | What happened | Required result |
| --- | --- | --- |
| `outage` | The initial replica has eight rows. Six more bursts precede a refused transfer to a changed directory. Two more finish while the original mirror is unavailable. | The initial generation recovers exactly 8 of 72. |
| `resumed` | The driver returns the original mirror, starts a retry in a separate process and sends another burst. One more burst finishes after retry. | The recovered generation contains 72–80 of 88. The last eight are outside this capture. |
| `caught_up` | Five more bursts finish before the final tick. The driver stops its live server and moves the primary offline. | The replacement recovers all 128 rows and sequence 129. |

The timed exercise leaves the schedule untouched through both 60-second slots. The fast one reapplies the policy at the current window to make each tick due immediately. Both wait for the start of a fresh wall second before retry because the operator rejects publications dated after the tick's starting second. `retry_in_flight_after_burst` reports whether the operator process was still running after the competing burst had been recorded. This observation cannot establish the precise instant of capture.

The [comparison](burst_lag.blood) accepts any subset of the last recovered burst. A later burst can appear only if all earlier bursts are complete. Recovered IDs, values and sequence must agree. Lag uses the earliest monotonic reply among missing rows. `write_p95_ns` uses the nearest rank across all 128 requests. It and `write_max_ns` measure send through observed reply, excluding connection setup and subsequent trace persistence. `replica_bytes` counts unique encrypted file lengths across the final inventory, excluding receipts, working space and filesystem overhead. These runs exercise a bounded local outage. Host failure, long-term coverage and sustained throughput require separate trials.

### Keep writes paced during a scheduled export

Use a new private directory with the same three binaries. Allow two minutes plus setup and recovery. The [paced driver](replica_paced.blood) uses the original 60-second timer, 300-second retention, mandatory replica and normal durability. Its 4,096-point recorder window holds the entire trial so rotation does not affect the measurement.

```sh
"$d/driver" --replica-load-timer "$d/server" "$d/operator" "$d/load" > "$d/load.json"
jq '{rate:(.acks_per_second_milli / 1000), write_p95_ns, write_max_ns, largest_pause_ns, timing}' "$d/load.json"
jq '{first, final, missing_at_first_exit, lag_at_first_exit_ns, missing_at_stop, lag_at_stop_ns}' "$d/load.json"
```

One seed burst of eight inserts establishes the initial replica. The driver sends another eight inserts every 500 ms for two 60-second intervals. It starts the first scheduled export just before the next burst and polls it between sends. At least one whole burst must be acknowledged and saved to the separate trace while that process is still running. The next scheduled export starts after writes stop. The driver then moves the primary offline and queries both restored generations.

After the final tick, `observer/timing.json` records the driver's clock samples alongside `observer/acks.json`. The [deadline diagnostics](paced_deadlines.blood) use that completed trace in all three paced modes. Check the same directory under `load`, `rolling` or `tight` if the driver withholds its report.

```sh
jq '{kind, bursts, missed, largest_pause_ns, slowest, longest_requests, failures}' "$d/load/observer/deadlines.json"
```

`deadlines.json` is diagnostic only. Even zero missed bursts cannot certify the run. A driver stopped before the final tick may leave no diagnostics. Only a successful run produces the validated report on stdout.

- `burst` counts paced bursts from 1 to 240, excluding the seed. `failures` lists a missed burst once even when both limits fail. `start_delay_ns` measures the first send against the monotonic schedule anchored at activation. The allowed interval is −100 ms through +250 ms inclusive. `reply_delay_ns` uses the UTC reading after all eight replies relative to `target_utc_ns`. It must be at least zero and strictly below 250 ms.
- `slowest` has the largest reply delay. `longest_requests` has the longest interval from first send to last observed reply. `request_span_ns` measures that interval once across all eight sockets, including `send_span_ns` from the first send to the last. `estimated_send_delay_ns` subtracts the request span from the UTC reply delay to estimate how late sending began. A large value can reflect connection setup, previous trace persistence or scheduling. Clock changes and UTC sampling delay affect the estimate. These client observations cannot isolate server execution time.
- `pause_ns` runs from the previous burst's last observed reply to this burst's first send. `largest_pause_ns` includes the gap after the seed.

To investigate a late send, inspect [stage timings](paced_stages.blood). The driver keeps monotonic marks in memory and writes `observer/stages.json` after the final tick. `seed` and each burst's `clocks` contain the raw timestamps. The burst numbers match `deadlines.json`.

```sh
jq '.bursts[] | select(.start_missed or .reply_missed)' "$d/tight/observer/stages.json"
```

For each burst, `pause_ns` is the sum of the previous trace publication and readback (`previous_publish_ns`), the remaining wait and work between bursts (`gap_ns`), request preparation (`prepare_ns`), prior trace verification (`verify_ns`), connection and poll setup (`connect_ns`), the greeting exchange (`hello_ns`) and dispatch up to the first insert send (`dispatch_ns`). Compare `begin_delay_ns` with `start_delay_ns` to separate a late start of work from time spent preparing to send. `request_span_ns` and `publish_ns` cover the current exchange and subsequent durable trace update through readback. Scheduling delays can occur inside any stage.

The validated report measures the following.

- **Rate and pauses.** The rate is successful insert replies per second, expressed in thousandths. The denominator spans the first seed send through the final reply. The longest pause includes connection setup, recording the previous burst, planned waits and scheduler delays. The [checks](paced_check.blood) reject skipped intervals and require each paced burst to finish within 250 ms of its planned start. This is a fixed-rate workload with eight concurrent clients per burst.
- **Capture and lag.** `timing.overlap_acks` counts replies from bursts recorded while the export process was observed running. `timing.observed_acks` counts all replies saved by the first observation of its exit. This includes polling delay. The exact internal capture instant is unknown. The first restore must include the 968 inserts acknowledged before launch. It can also include a full or partial concurrent burst. `missing_at_first_exit` and `missing_at_stop` compare that generation with the observer at each instant. Both age fields use the earliest missing reply and are zero if nothing was missing. The `first.lag_ns` sample is later, when recovery starts.
- **Final recovery.** All 1,928 acknowledged inserts must match, with sequence 1,929 including table creation. Any missing row, changed score, timer refusal or inconsistent timing withholds the report. This local exercise measures overlap at the chosen pace. It does not establish a sustained maximum or a remote recovery guarantee.

### Check paced writes across rotations

Run the same [paced workload](#keep-writes-paced-during-a-scheduled-export) with a 161-point rotation threshold and the existing eight-window limit. Each scheduled export must reach a later window than the previous one. The original timing checks still apply. Use an operator with `protection_lag=1`.

```sh
"$d/driver" --replica-rolling-load-timer "$d/server" "$d/operator" "$d/rolling" > "$d/rolling.json"
jq '{first_window, final_window, replica_files, replica_bytes, lag_caught_up, first, final}' "$d/rolling.json"
```

For more frequent rotations, use a fresh directory and the **113-point** window below. It keeps the same eight-window limit, volume, timer, durability and validation as the 161-point run.

```sh
"$d/driver" --replica-tight-load-timer "$d/server" "$d/operator" "$d/tight" > "$d/tight.json"
jq '{missed, slowest, longest_requests, failures}' "$d/tight/observer/deadlines.json"
```

The driver compares the final lag sample with the recorder's published times and the independent client trace. It then takes the primary offline, checks both generations against the recorded replies and requires the final restored sequence and UTC point to match the lag sample. `replica_bytes` sums unique encrypted file lengths across registered generations. It excludes receipts, live files and filesystem allocation overhead. A failed timing check withholds the report even when both restores finish.

### Check an earlier export against the last one

Use the successful 113-point exercise above. For the [recorded run](../../roadmap/PROGRESS.md#recover-seven-publications-across-five-windows) we built all three programs with `--release --frozen` and kept the same timer, workload and durability. The two-minute run fits inside the 300-second minimum retention period. No earlier point should have expired.

Provide the trusted generation manifests, encrypted files and original key from the disposable exercise. On a separate recovery path, set `receipts` to the private copy of `safe`, `HC_BACKUP_DEST_MIRROR` to the copy of `mirror`, and `HC_BACKUP_KEY_BACKUP_KEY` to the original key file. Preserve directory and file modes. Save the first registered generation ID independently in `known` before moving the source offline. The recovery commands need no connection to the writer.

```sh
prior=$(jq -er .first.generation "$d/tight.json")
"$d/operator" protection replica-head "$receipts" mirror "$known" > "$d/head.json"
latest=$(jq -er .generation "$d/head.json")
"$d/operator" protection timeline "$receipts/$prior" latest > "$d/prior.json"
at=$(jq -er .through_ns "$d/prior.json")
"$d/operator" protection timeline "$receipts/$latest" "$at" > "$d/selected.json"
id=$(jq -er .id "$d/selected.json")
"$d/operator" history recover "$receipts/$latest" "$id" "$at" "$d/replayed"
cmp "$d/replayed/database.hcx" "$d/tight/first/database.hcx"
```

Use a JSON reader that preserves the original 19-digit integer. A rounded time can select an earlier publication. The last line compares the result with the driver's first restore after bringing that reference file back for comparison. For a full rehearsal, repeat with each trusted generation as `prior`, distinct output paths and a reference restored directly from that generation. Confirm the final journal also matches `tight/final/database.hcx`.

An unavailable file in the newest recovery chain must stop discovery even when an older generation remains readable. Keep the independent trace. The replica reports `recorded_lag` as `unmeasured` because it cannot observe replies sent by the original writer.

### Measure lag through three outages

Run the same [eight-client driver](replica_repeat.blood) with a **new** directory. Use the three binaries from [Measure replica lag](#measure-replica-lag). The first invocation makes the next export due immediately by reapplying the existing policy to the current window. The second waits for the original 60-second schedule. Allow at least four minutes plus the final restore. Both keep the original durability settings.

```sh
"$d/driver" --replica-repeat "$d/server" "$d/operator" "$d/repeat" > "$d/repeat.json"
"$d/driver" --replica-repeat-timer "$d/server" "$d/operator" "$d/four-slots" > "$d/four-slots.json"
jq '.outages[] | {due,next_run,outage,resumed,retry_ns}' "$d/four-slots.json"
jq '{caught_up,elapsed_ns,largest_pause_ns,write_p95_ns,write_max_ns,replica_bytes}' "$d/four-slots.json"
```

The driver keeps one source, schedule, trace and managed replica through the full exercise. It writes an initial burst and verifies its replica. Each cycle writes 16 bursts, substitutes a new empty directory for the mirror and requires the due transfer to refuse it. It records two more bursts, restores the original mirror, recovers the last verified generation and reads every row. From the second outage onward, that journal must also match the previous retry byte for byte.

During each retry another burst races capture. A final burst follows the retry, so at least eight acknowledged rows remain outside that generation. The [validator](repeat_check.blood) checks the schedule, generation identities, sequence and recoverable row bounds. The [reader](burst_lag.blood) checks IDs and values against the independent trace. The driver makes one more successful export after 16 further bursts, stops the source and moves the primary directory offline before the final recovery.

| Recovery sample | Rows required during outage | Rows required after retry |
| --- | --- | --- |
| First | 8 of 152 | 152–160 of 168 |
| Second | Exact first retry of 312 | 312–320 of 328 |
| Third | Exact second retry of 472 | 472–480 of 488 |
| Primary unavailable | All 616 at sequence 617 | No further writes |

In the timed run, each retry must advance the pending slot by exactly 60 seconds and each new outage must hit the next scheduled slot. The client targets a three-second spacing for the 16 bursts preceding each tick. The other writes surround the failure and retry. `elapsed_ns` runs from first insert send to last reply. `largest_pause_ns` measures the longest gap between one burst’s final reply and the next burst’s first send, including trace storage, connections, waits and restore checks. These numbers expose pauses that request latency omits. See the [local results](../../roadmap/PROGRESS.md#repeat-replica-outages-on-one-schedule) for the scope and remaining limits.

### Verify a full five-minute retention interval

Use the same binaries with a fresh directory. Allow six minutes plus recovery time. Keep the [300-second policy](replica_trial.blood), 60-second schedule and normal journal durability unchanged. This exercise checks the oldest **promised** point even when the earliest available backup predates it.

```sh
"$d/driver" --replica-retention-timer "$d/server" "$d/operator" "$d/six-slots" > "$d/six.json"
jq '{slots:(.run.outages | length),current:.run.caught_up,window,acknowledged_by_cutoff,cutoff}' "$d/six.json"
```

The driver repeats the interruption and retry sequence five times, then runs a sixth scheduled export. The eight clients send 117 bursts for a total of 936 acknowledged inserts. Each outage must leave the last verified replica usable, each retry must advance its slot once and each subsequent failure must occur at the next scheduled time. The final restore must reproduce all 936 rows at sequence 937 with the primary offline.

The [retention check](replica_retention.blood) requires the last replica’s verified timeline to reach at least 300 seconds back from its newest publication. It restores from that same replica again at exactly `through_ns - 300000000000`. The server opens the result and checks row IDs and values against the independent trace. Every burst whose replies were observed by the cutoff must be present. At most one subsequent burst can contain commits observed later. The check accepts any valid subset of that burst and rejects a later row after a gap.

Use `run.outages` for observed backlog. The historical sample in `cutoff` deliberately omits later rows. Its `lag_ns` is the age of the earliest omitted reply when the historical copy was inspected. The experiment uses short interruptions across one retention interval, separate directories on the same host and pauses for verification. For a longer interruption, use the [single-outage drill](#keep-a-replica-offline-for-a-full-retention-period). Host failure needs independent storage.

### Sustain writes through the retention window

Use fresh paths and the release builds of the same three binaries for a timing run. Allow six minutes of writes plus setup, final export and seven restores. The [sustained driver](replica_sustained.blood) uses the 60-second schedule, required replica, 300-second retention and normal syncs. A window holds 257 positions including its base. This mode permits up to 32 windows, enough even if the server commits every insert separately.

```sh
"$d/driver" --replica-sustained-load-timer "$d/server" "$d/operator" "$d/sustained" > "$d/sustained.json"
jq '{clients,bursts,elapsed_ns,write_p95_ns,write_max_ns,windows,final_tick_ns,
     samples:[.captures[] | {window,overlap:.timing.overlap_acks,observed:.timing.observed_acks,
       recovered:.restored.recovered,missing_at_exit,lag_at_exit_ns}],
     acknowledged_by_cutoff,cutoff,final}' "$d/sustained.json"
```

Eight inserts establish the starting generation. Another 720 bursts of eight follow at 500 ms intervals. The first five scheduled exports must each overlap writes. The final export runs after the last burst. The driver checks the 250 ms reply deadline against each scheduled burst, the largest pause and the elapsed time. Inspect `observer/deadlines.json`, `observer/stages.json` and the five measurements in `observer/timing.json` for late replies, publication delays and exporter overlap. Preserve the entire private directory. Only a successful driver run qualifies for staging.

After stopping the server and taking the primary offline, the driver reopens the five intermediate generations, the final one and the last complete publication at or before the exact five-minute cutoff. It compares every ID and value against the client trace. Reply order within a burst may vary. A commit can precede its reply, so the cutoff can include part or all of one additional burst. `missing_at_exit` counts writes observed by the time the driver saw that export finish but absent from that generation. The latest restore must contain all 5,768 acknowledged writes. [Verify the same seven restores separately](../storage_host/README.md#verify-sustained-writes).

### Keep a replica offline for a full retention period

Use a fresh directory and the same three binaries. The operator must support `protection lag`. Allow seven minutes plus time to open and compare restored journals.

```sh
"$d/driver" --replica-outage-timer "$d/server" "$d/operator" "$d/outage" > "$d/outage.json"
jq '{interruption:.run.outages[0],latest:.run.caught_up,window,acknowledged_by_cutoff,cutoff}' "$d/outage.json"
jq '.run | [.outages[0].lag_offline, .outages[0].lag_resumed, .lag_caught_up] |
  map({status,alert,replica_pending,observation})' "$d/outage.json"
```

The driver keeps the original mirror unavailable continuously while the primary records writes. A different directory occupies the mirror path. The first scheduled attempt and five retries must refuse that directory, leave it empty and preserve the due time and last verified generation. Eight clients send 62 bursts five seconds apart during this interval. A monotonic measurement must exceed the 300-second retention window before the mirror returns.

On reconnect, check the **previous** replica against the observer’s 632 acknowledged inserts. It should contain only the first eight. Race the retry with eight more writes and require five missed intervals in status. One more complete burst follows the retry. The next scheduled capture must contain all 776 inserts after 16 additional bursts. Take the primary offline, verify every value from the latest replica and repeat at the [exact retention cutoff](#verify-a-full-five-minute-retention-interval).

The driver runs `hc_maintain protection lag STATE 300` at three points. The separate trusted receipt directory stays available during the outage. Each [lag check](replica_lag.blood) compares the protected tip with a real restore, the first pending publication with the recorder’s history and the latest sequence with every acknowledged insert plus table creation.

| Report | Expected observation |
| --- | --- |
| `lag_offline` | The mirror is still unavailable. Sequence 9 is protected, sequence 633 is live and 624 writes are pending. The oldest pending publication is over 300 seconds old. Both `alert` and `replica_pending` are true. |
| `lag_resumed` | The retry succeeded. The live sequence is 649, with 8–16 writes outside the new copy. They are within the goal, and the alert has cleared. |
| `lag_caught_up` | Sequence 777 is protected. No writes are pending and recorded lag is zero. |

The command measures UTC time since the first unprotected publication. The observer measures elapsed time since the earliest missing reply. A commit can precede its reply, and the two checks sample at different times. The driver checks publication order against burst timestamps and reports both measurements.

This measures catch-up **when the primary survives the outage**. The interrupted destination is a local directory. Independent off-host storage needs a separate drill.

### Lose the primary while the mirror is offline

Use the three binaries from [Measure replica lag](#measure-replica-lag) with a new private trial directory. The operator must support `protection lag` and `protection replica-head`. Allow about seven minutes. The [loss drill](replica_loss.blood) stops after the same six refused transfers as the prolonged outage exercise.

```sh
"$d/driver" --replica-loss-timer "$d/server" "$d/operator" "$d/loss" > "$d/loss.json"
jq '{lag_before_loss, failed_attempts, unavailable_ns, replica_age_ns, missing_acks, first_missing_id, last_missing_id, oldest_missing_age_ns, first, again, refused_utc_ns}' "$d/loss.json"
```

1. Verify a replica after eight inserts. A further 128 inserts finish before the mirror goes offline and 496 finish during the interruption. The observer saves every successful reply independently in `observer/acks.json`.
2. After more than 300 seconds without the mirror, record `lag_before_loss` and require a missed goal with 624 pending writes. Kill the private server and move the whole primary directory to `offline`. Keep that directory for diagnosis. Only then return the original mirror. There is no catch-up tick.
3. Ask `replica-head` to verify the known generation using the trusted receipts, mirror and key. Restore its latest point in `first`. Require a request one nanosecond beyond the verified tip to fail without creating `too-late`. Restore again in `again` at the exact UTC tip. Compare the journals byte for byte and query each one against the separate trace.

Both restores must contain IDs 0–7 at sequence 9. **624 of 632 acknowledged inserts are unavailable from this replica**, IDs 8–631. The configured retention interval cannot recover writes that never reached the mirror. `replica_age_ns` measures the UTC age of its last publication when the operator checked it. `oldest_missing_age_ns` measures elapsed time from the earliest missing reply to the instant before the driver killed the writer. Each sample's `lag_ns` includes additional time until that restore began. The trace measures loss and never supplies data to recovery.

For a quick local check with the same binaries, use the opt-in native tests. One compares two restores against 152 replies. The other verifies that a pending transfer raises an alert even before the lag goal is missed, then checks that the alert clears on retry and the final export covers all 160 replies. Separate validator tests cover the full timer’s limits without waiting.

```sh
HC_REPLICA_TEST_SERVER="$d/server" HC_REPLICA_TEST_MAINTAIN="$d/operator" \
  BLOOD_NO_VERDICT_CACHE=1 blood test --engine native --dev --frozen \
  bench/group_server/replica_loss_tests.blood bench/group_server/replica_lag_tests.blood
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
