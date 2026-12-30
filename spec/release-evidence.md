# N04 native crash and concurrency evidence

## Scope and reproduction

The [native test](../pair_probe/process_faults_tests.blood) runs a [Fangmates SQL console](../fang/main.blood), the regular [loopback server](../server/main.blood) and a separate [instrumented owner](../pair_probe/relational.blood). The console is a small transaction example. It exercises the page-backed Blood provider directly and through the client. It does not exercise the web application or make a production readiness claim.

The recorded run used the N04 changes over revision `36de8ee33e7f0af83f65c41436eec59bcf43e743`, Blood 0.0.24 and Linux x86-64. The release harness used a private Btrfs temporary directory. Another native run used tmpfs. Both release executables reported `hemocortex 0.0.1`. The instrumentation utility reported `hemocortex 0.0.1 instrumented`.

Run from the workspace root. Set `TMPDIR` to choose the test filesystem. The test creates its own temporary store for every schedule and compiles the following three executables in a temporary directory.

```sh
blood check --frozen
blood lint
BLOOD_NO_VERDICT_CACHE=1 blood test --engine native --release -k N04 --show-output
```

| Build | Invocation |
| --- | --- |
| `blood build hc_fang.main --frozen --release -o hc_fang` | `hc_fang --create DIR 42`, `hc_fang --embedded DIR 42`, `hc_fang --client PORT` |
| `blood build hc_server.main --frozen --release -o hc_server` | `hc_server --pages DIR 42 0` |
| `blood build hc_pair_probe.main --frozen -o hc_pair_probe` | `hc_pair_probe --observe-sql DIR PHASE` |

Each program also accepts `--version`. The parent checks the server greeting against its own child handle and the engine version. The server picks an ephemeral IPv4 loopback port. The parent signals only a process it spawned and waits for termination before handing the directory to another owner. The two release programs reject both N02 fixture commands and the N04 observer flag. The release server rejects the fixture commands as SQL syntax errors. The console rejects those commands on stdin. Their builds contain neither N02 operation marker.

## Publication and recovery

Each store starts with the schema and one confirmed `11>22` like. The reciprocal operation previews `22>11` and inserts the canonical match in the same transaction. The parent records only observed `saved` replies in a separate acknowledgement file, including any complete reply buffered when a process was terminated. It reads that record before issuing any retry.

* **Original** means sequence 3, one like `11>22` and no match.
* **Matched** means sequence 4, exactly `11>22,22>11` and one match `11/22`.

The instrumented server dispatches ordinary SQL through `hemocortex.Paged`. A filesystem wrapper pauses before log append, after writing the first 4,152 bytes, or immediately after stable log sync. A SQL wrapper pauses after successful durable publication and before the server can encode the acknowledgement. Maintenance uses the S04 journal observers on the same physical store. The test parent sends SIGKILL at each marker. During a second reopen it kills the journal owner again at the indicated marker.

| Phase | Last acknowledgement | Reopen interruption | Recovered | Generation |
| --- | --- | --- | --- | ---: |
| Before append | 11>22 | Replay | Original | 1 |
| Partial append | 11>22 | Tail trimmed | Original | 1 |
| Log synced | 11>22 | Tail trimmed | Original | 1 |
| Published before reply | 11>22 | Replay | Matched | 1 |
| Checkpoint image synced | 22>11 | Replay | Matched | 1 |
| Checkpoint manifest switched | 22>11 | Empty suffix | Matched | 2 |

The four commit interruptions caused the waiting client to report an unknown outcome. The checkpoint cases start after the release console has confirmed the pair. Checkpoint publication changes the active generation without changing sequence 4.

## Release-only observation points

The release builds expose no crash controls. The parent kills the selected process after a provisional preview, immediately after sending confirmation, or after reading the successful reply. The following table records the Btrfs run.

| Killed process | After preview, ack 11>22 | Confirmation pending, ack 11>22 | After reply, ack 22>11 |
| --- | --- | --- | --- |
| Standalone client | Original | Original | Matched |
| Server alone | Original | Original | Matched |
| Embedded host | Original | Original | Matched |

Confirmation in flight can leave either complete state until a reply arrives. The tmpfs run recovered a matched pair after killing the client with confirmation pending and only the first acknowledgement recorded. If the parent observes a successful second acknowledgement, only the matched state is legal. It also checks the still-running server from a new connection after a client dies.

A sixteenth schedule leaves a partial append using the instrumented server. The parent watches the log size while the ordinary release server reopens the database. As soon as the 4,152-byte tail disappears, it kills that owner without waiting for readiness. Neither recorded run had a queued greeting at that point. A fresh process recovered the original sequence. This external observation cannot identify the exact instruction executing when the signal arrives.

[Reconciliation](../pair_probe/mode_parity_tests.blood) reads every recovered state from two independent embedded processes and a new server with a separate client process. Two client retries and a further embedded retry must converge to exactly the matched state. The checks reject a missing acknowledged reply effect, orphaned second like or duplicate match.

## Concurrent sessions

The [pressure test](../pair_probe/parallel_clients_tests.blood) holds a read snapshot while two release clients stage disjoint likes, then repeats with reciprocal likes. The parent waits for both previews before choosing the first writer. In both cases the second commit returns `Busy` because the current SQL path validates the full catalog range. A fresh preview succeeds. The reciprocal retry observes the first direction and publishes one match. This establishes serial outcomes while documenting the current cost of coarse conflict detection.

The slow reader retained its original single like across both rounds. Fresh clients and a subsequent embedded owner saw `likes=11>22,33>44,55>66,77>88,88>77 matches=77/88`. The two writer rounds stayed within 15 seconds. All 32 handshaken sockets were admitted, the overflow connection received `Busy` within two seconds, and a fresh connection succeeded within three seconds of pressure clearing. The parent bounds individual response waits and child termination separately.

These are process-termination checks on Linux. They do not simulate a power cut, a faulty disk controller, network partitions or an operating system crash. The [storage failure matrix](failure-matrix.md) describes separate checks. Other operating systems and CPU architectures remain untested here.
