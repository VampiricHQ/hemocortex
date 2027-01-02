# Run a reviewed job in a child process

The optional Blood 0.0.24 package `hc_job_handler` launches a trusted local executable for one committed [versioned job](../README.md#optional-versioned-local-handlers). The host retains the journal and authorizes each invocation. The application handler runs in a separate Linux process. It receives fixed event metadata, has a deadline and replies with an exit status. The base `hc_jobs` package and inspection tools need no process capability.

## Choose and approve a handler

1. Install the [outbox and deployment tables](../README.md#optional-versioned-local-handlers). Deploy and review an exact build, event version, project, destination alias and attempt budget.
2. Add `jobs/handler` to the workspace. The worker host declares `Dep { name: "hc_job_handler", caps: [.Clock, .Fs, .Process] }` alongside `hc_jobs` and `sql`. Supply live clock, filesystem and process services.
3. Map that reviewed build to a trusted native executable in host configuration. Verify the artifact and its dependencies before activation. Keep the installation and its parent directories under operator control. Never select a path or command from job data.
4. Bind `hc_job_handler.ProcessPermission.authorize(call: hc_jobs.Invocation) -> bool` in the host. Check the deployment, destination, project, row, current revision and permission to deliver. Return false to reject the job without launching. Recheck authorization where the effect commits.
5. Enable the [local worker](../README.md#enable-a-local-worker) separately. The process approval grants delivery only. Use the existing reviewed operator path for replay.

```blood
namespace example

pub fn poll(worker: hc_jobs.Worker, journal: str, reviewed: hc_jobs.Deployment, trusted_path: str)
    -> hc_jobs.Step needs { std.sys.Fs, std.sys.Clock, std.sys.Process, hc_job_handler.ProcessPermission }
    fails { sql.Error } {
    let handler = hc_job_handler.ProcessHandler.open(journal, reviewed, trusted_path)?
    defer hc_job_handler.ProcessHandler.close(move handler)
    handler.run_one(worker)?
}
```

Open once per explicit approval and keep the handle across polls. Pause and close it before replacing the executable or rolling out a new release. Each approval pins both the journal and the selected executable. Restored or preview journals start paused and require a new decision on pending work, current policy, approvals and receiver deduplication.

The [launcher](process.blood) requires Linux with procfs, an absolute path of at most 4,096 bytes and an owner-executable ELF file. It rejects a final symlink, additional hard links, setuid, setgid and group or world write access. It compares file identity and metadata before claiming and again after authorization, then launches the pinned descriptor through `/proc/self/fd`. A replacement before a poll fails without consuming an attempt. A detected change after a claim consumes that attempt and retries within the deployment budget. Keep the executable immutable while approved. The checks do not authenticate its publisher or protect against a privileged writer.

## Protocol 1

There are no arguments after the program name. The working directory is `/`. Standard input reads EOF. Standard output and error go directly to the null device. The worker buffers and logs zero bytes of child output. The entire environment is replaced with the following twelve values.

| Variables | Meaning |
| --- | --- |
| `HC_JOB_PROTOCOL` | `1` |
| `HC_JOB_PROJECT`, `HC_JOB_HANDLER`, `HC_JOB_VERSION` | Approved scope and event schema version |
| `HC_JOB_DEPLOYMENT`, `HC_JOB_BUILD`, `HC_JOB_DESTINATION` | Deployment generation, reviewed build and numeric destination alias |
| `HC_JOB_EVENT`, `HC_JOB_ROW`, `HC_JOB_REVISION` | Stable event ID and referenced row version |
| `HC_JOB_ATTEMPT`, `HC_JOB_REPLAY` | One-based attempt number and zero-based replay generation |

Identifiers are private metadata. Use opaque, non-sensitive names. The launcher passes no secrets, row bodies, journal paths or inherited environment. Keep your own unrelated file descriptors close-on-exec. Deduplicate effects with the full scope and stable event ID across attempts, upgrades and replays.

| Child outcome within the deadline | Worker action |
| --- | --- |
| Exit 0 | Accept delivery. Return 0 only after the receiver durably commits or recognizes the same effect. |
| Exit 64 | Reject immediately and mark dead. |
| Other exit, signal, launch or wait failure | Retry after backoff or mark dead at the configured attempt limit. |

The committed lease precedes authorization. The child gets the smaller of the remaining 1–29,000 ms deployment budget and the remaining 30-second lease. A zero remaining budget suppresses launch. Blood starts the child in its own process group and kills and reaps the child on timeout. Exit status alone cannot acknowledge a late attempt. An expired lease remains fenced until the [next eligible poll](../README.md#delivery-and-replay). An effect may already have happened when a process dies or a reply arrives late.

## Limits and evidence

This runs trusted native code with the host user's OS permissions. A child can access files and networks available to that user. Discarding streams bounds retained output, while a handler can continue writing until it exits or times out. The deadline does not forcibly interrupt the host's permission check, OS calls or process cleanup. Use a dedicated account and external supervision for filesystem and network restrictions, CPU, memory, process counts, host crashes and escaped or detached descendants. Keep handlers synchronous and do not leave background processes running.

From the workspace root run `blood test --engine native --frozen jobs/handler/process_tests.blood`. The [native test](process_tests.blood) builds a [Blood fixture](fixture.blood.in) in a private temporary directory. It checks environment, streams, journal descriptor isolation, success after retry, denial, rejection, process death, timeout and reaping, exhausted leases, stale deployment approval, restore and executable replacement. A controlled clock checks the remaining fractional lease and authorization budget.
