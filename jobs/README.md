# Local transactional jobs

The Blood 0.0.24 package `hc_jobs` adds a bounded outbox to an existing Hemocortex journal. A host stages an event with a business edit. A local worker leases committed events and calls one trusted `Receiver` outside the SQL transaction. There is no network dependency, stored handler code or URL in the event.

For Linux workers that need a separate handler process, [`hc_job_handler`](handler/README.md) launches a reviewed executable with a fixed environment, no retained output and the remaining deployment and lease budget. Only the optional launcher requires the process capability.

## Write and reconcile

Include `engine` and `jobs` in the workspace. Add `Dep { name: "hc_jobs", caps: [.Clock, .Fs] }` alongside the host's existing Hemocortex and Blood SQL dependencies. Run `sql.exec_script(hc_jobs.SCHEMA)?` once as an explicit migration. Keep direct writes to `hc_outbox` and `hc_replays` restricted to the owning service.

This example assumes a host-owned `stories(id, revision)` table. Derive the project, permitted handler version and authorized row from trusted host state. Allocate an opaque, stable event ID before starting the transaction. Use the same ID when reconciling an unknown outcome.

```blood
namespace example

pub fn publish(job: hc_jobs.Event) -> hc_jobs.Cursor needs { sql.Db } fails { sql.Error } {
    let scope = hc_jobs.Scope { project: 8, handler: "story_published", version: 1 }
    sql.tx_with(.Immediate, |mut tx: sql.Tx| -> hc_jobs.Cursor {
        provide { sql.InTx(tx.id()) } {
            let _ = sql"INSERT INTO stories VALUES (${job.row_id},${job.revision})".exec()?
        }
        hc_jobs.enqueue(tx, scope, job)?
    })?
}
```

Pass the transaction and its enclosing `sql.Db` together. Propagate any failure through the transaction, including duplicate IDs and capacity errors. After an uncertain commit, reopen the database and call `lookup(scope, event_id)`. Compare the entire recorded change with the intended event before deciding whether the business operation needs another attempt.

- `Scope` includes a positive project, a handler name and a schema version from 1 to 65,535. The handler and event ID each use 1–64 lowercase ASCII letters, digits, underscores or hyphens. Keep personal data and secrets out of identifiers.
- `Event` carries `event_id`, positive `row_id` and `revision`, and nonnegative Unix UTC seconds `created_at` and `scheduled_at`. Schedule at or after creation. An overdue one-shot runs on a later eligible poll. Hosts decide whether distinct events may overlap.
- `feed(scope, .None, 32)` returns committed changes by sequence. Persist `next` after consuming the page. Pass it back to resume. A checkpoint names its scope, sequence and event ID. Authorize each read, reject a mismatched checkpoint and start a fresh feed after recovery. A cursor alone cannot prove the database lineage.
- A page holds 1–64 changes. Each scope retains up to 4,096 events, including completed and dead events. This first version never prunes IDs. At capacity the edit fails. Plan a reviewed migration before reaching the limit.

## Enable a local worker

`Worker.open` owns an existing local logical journal and starts paused on every open. When the owner is open, use `provide { hc_jobs.Local(worker) }` inside a function taking `worker: hc_jobs.Worker` to borrow its SQL provider for application writes and inspection. A journal has one owner. This worker serves one scope at a time.

After explicit authorization of a trusted local path and scope, obtain `hc_jobs.approve(path, scope)?` and eventually call `hc_jobs.Approval.close(move permit)`. Keep this decision separate from startup, backup and recovery. The process-local permit pins a read-only descriptor and binds the exact path, file identity, project, handler and version. Use a private directory under operator control. Final symlinks and hard-linked files are refused.

```blood
namespace example

pub fn poll_approved(path: str, scope: hc_jobs.Scope, permit: hc_jobs.Approval)
    -> hc_jobs.Step needs { std.sys.Fs, std.sys.Clock, hc_jobs.Receiver } fails { sql.Error } {
    let worker = hc_jobs.Worker.open(path, scope)?
    defer hc_jobs.Worker.close(move worker)
    worker.enable(permit)?
    worker.run_one()?
}
```

A host normally holds the worker open between polls. `pause()` stops subsequent claims and replay. Closing a permit releases its file pin. Pause or close the worker separately to stop an already enabled owner. Never mint an approval automatically for a restore or preview. Review pending effects, receiver deduplication records and checkpoints before any promotion. A restored file at the identical path cannot use the previous approval.

## Delivery and replay

Bind the trusted `Receiver.deliver(item: Delivery) -> Reply` service in the host. Restrict the destination, recheck current access to the referenced row and revision, and apply a deadline shorter than the lease. The package never reads an application row for a handler. The host supplies polling cadence, handler isolation and timeout enforcement. Only a typed outcome is stored. No exception text or response body is recorded.

| Behavior | Local contract |
| --- | --- |
| Poll | `run_one()` returns `Disabled` while paused, `Idle` when nothing is eligible or capacity is occupied, or a delivery outcome. |
| Order | Eligible events sort by next deadline and then sequence. Delays and retries can change delivery order relative to the feed. |
| Lease | A claim commits before the call. At most two unexpired leases per scope last 30 seconds each. A slow call can outlive its lease. An expired acknowledgement cannot settle a newer attempt. |
| Retry | `Accepted` completes the event. `Retry` delays the next attempt by 5, 10, then 20 seconds. An abandoned lease adds the delay after expiry. `Reject` ends the generation immediately. |
| Exhaustion | The fourth failed attempt becomes dead. A fourth abandoned lease becomes dead on the next active poll after expiry. An abandoned claim consumes an attempt even if delivery never started. |
| Inspection | `activity(scope, id)` includes phase, attempts, replays, expiry and next deadline. Use `age(now)` for elapsed seconds. `dead_letters(scope, after_seq, limit)` pages by sequence. |
| Operator action | Reauthorize the operator and call `worker.replay(id, observed_replays, actor, reason)` on a dead event. Up to three new generations are allowed. The same transaction records actor ID, reason, timestamp and prior attempt count. Inspect with `audit(scope, id)`. |

Expect duplicate delivery attempts. The receiver should commit its effect and deduplication key together. Use the entire scope and event ID, stable across retries and operator replays. Keep the receiver ledger through the full restore and replay window. Repeated crashes can exhaust the budget without any successful delivery.

## Inspect a queue without running it

The trusted owner can call [`hc_jobs.activity_report(scope, sampled_at)`](inspection.blood) on an existing SQL provider or a private restored copy. Authorize the exact project, handler and event version first. Use a non-sensitive handler alias. Supply `sampled_at` in Unix UTC seconds. When reading a backup, use the time at which you want to assess lease expiry and age. The report describes the rows in that backup. It cannot establish the current state of a running worker.

```blood
namespace example

pub fn inspect_queue(scope: hc_jobs.Scope, sampled_at: i64) -> str needs { sql.Db } fails { sql.Error } {
    std.json.encode(hc_jobs.activity_report(scope, sampled_at)?)
}
```

Inspection uses one read-only transaction. It needs no worker, receiver, key, application approval or scheduler handle. It never claims an event, settles an expired lease, increments a counter or advances a schedule. For a closed source journal, inspect a separately restored copy. Opening a journal directly can run normal recovery.

| Finding | Meaning at the supplied time |
| --- | --- |
| `pending`, `scheduled` | Pending jobs whose recorded deadline is due, or still in the future, including retry delays. |
| `leased`, `expired` | Jobs with a recorded lease that is still valid, or has reached expiry. The latter stay leased in SQL until an active poll acts. |
| `dead`, `done` | Failed jobs awaiting an operator decision, or jobs with an accepted reply. The outbox stores no failure message. |
| `attempts`, `replays` | Attempt counts sum the current generation of each job. Replay counts sum the prior generations. |
| `age_seconds`, `oldest_age` | Seconds since creation, floored at zero. The oldest age excludes completed jobs and includes dead letters. |
| `next_run`, `expires_at` | Earliest recorded eligible deadline, and each lease's expiry. A leased job's next run is conditional on losing the reply. A null deadline means no eligible attempt under the recorded limits. Actual delivery requires a poll, capacity and approval. |
| `schedules`, `next_tick` | Uncancelled plans and the earliest boundary among plans without an unfinished prior occurrence. A past boundary may be coalesced or skipped on the next explicit tick. |
| `generation` and limits | Latest deployment generation, attempt and replay budgets, active lease cap and timeout in milliseconds. Generation and timeout zero indicate the generic worker. Approval state never travels in a report. |

The six job counts are disjoint and sum to `total`. They cover up to 4,096 events. The report includes at most the newest 16 by enqueue sequence, descending. The journal does not record a separate timestamp for each delivery attempt. Event IDs, row references, destination aliases, schedule names, actors, credentials and payloads stay out of the export.

Validate imported JSON with [`hc_jobs.parse_job_report(raw)`](activity_report.blood). The version 1 codec limits input to 4,096 bytes and checks the known fields, policy ranges, sequence order, lease states and visible totals. For larger queues it can check consistency with the omitted entries only within possible bounds. A valid report is informational. It cannot prove provenance or authorize replay.

## Optional versioned local handlers

An application can bind a separately running, trusted local worker to a reviewed implementation. Run `sql.exec_script(hc_jobs.DEPLOYMENT_SCHEMA)?` once after `SCHEMA`. Keep `hc_deployments` writable only through the owning service. The first deployment in each scope disables generic `Worker.run_one` and `Worker.replay` for that scope. Other scopes continue to work as before. Deployments contain numbers and the original scope. The host owns the compiled handler, destination allowlist and all credentials.

Authorize a release operator, open `hc_jobs.Deployer.open(path, scope, actor)?` and close it with `hc_jobs.Deployer.close(move operator)`. Pause the worker, drain outstanding calls and inspect `deployments(scope)?` in a trusted SQL provider. An empty history has generation zero. Pass the reviewed generation to each change. An active lease or a competing deployment rejects the change.

```blood
namespace example

pub fn first_release(operator: hc_jobs.Deployer, worker: hc_jobs.Worker)
    -> hc_jobs.Deployment needs { std.sys.Fs, std.sys.Clock } fails { sql.Error } {
    operator.deploy(worker, 0, hc_jobs.Build {
        number: 1, destination: 17, max_attempts: 2, max_replays: 1,
        max_in_flight: 1, timeout_ms: 500
    })?
}
```

The build number identifies a particular trusted implementation. The scope version still identifies the event schema. New builds must increase beyond every previous number in the scope. After generation two, `operator.rollback(worker, 2, 1)?` appends generation three with the exact first build and limits. Review its destination and permissions again. The operation leaves enqueued jobs, delivery counts and prior effects intact. History holds 64 generations per scope including rollbacks. Reconcile an uncertain commit against the complete recorded deployment before retrying.

### Activate and deliver

1. Compare the latest deployment with the implementation and destination alias configured outside the database. Authorize it explicitly. Never accept a journal value as authority to load code, select a URL or obtain credentials.
2. Open `hc_jobs.AppApproval.open(path, reviewed, .Deliver)?` and keep the returned handle private. Separately enable the worker with its usual local approval. The application approval pins the same physical journal and the entire reviewed generation, including release operator and limits. A rollback to the same build still needs fresh approval.
3. Bind `hc_jobs.Application` in the host. On each `app.run_one(worker)?`, the worker checks the release and claims one eligible event in the same transaction. Then `authorize(call)` checks the exact handler, destination, project and current row permission. A denied call consumes the attempt and becomes dead without running `deliver(call)`. Both callbacks run outside the claim transaction. The host must also recheck permissions where it commits the effect.
4. For an authorized operator replay, require `.DeliverAndReplay` on the application approval and call `app.replay(worker, id, observed_replays, actor, reason)?`. The ordinary audit and deduplication rules apply. Close the approval with `hc_jobs.AppApproval.close(move app)` and pause the worker to stop polling.

| Resource | Enforced behavior |
| --- | --- |
| Attempts | 1–4 per generation of a job. A lower limit applies to existing counts. An exhausted pending job or expired final lease becomes dead at the next approved poll. |
| Replay | 0–3 operator replays per event. A stricter build leaves previously replayed jobs above the limit unclaimed until a compatible deployment is approved. |
| Active leases | 1–2 per scope. Existing leases block new claims up to the limit. |
| Time | 1–29,000 ms shared by authorization and delivery. Both use the absolute monotonic `call.deadline_ns` and the 30-second lease. A late permission check cannot initiate delivery. A late reply returns `Expired` and leaves the lease for recovery. |

The host must stop work at the earlier deadline, bound memory and CPU, and isolate the application process. A synchronous Blood callback cannot be forcibly interrupted here. To enforce a child process deadline, use [the optional Linux launcher](handler/README.md) with a host permission check. An effect may already have happened when its reply expires. Keep the deduplication key stable across builds and rollbacks.

After restoring a journal, run `verify_deployments()?` to validate generation ordering, limits and rollback links without any application binding. The check cannot establish that a local build is trustworthy. Review the new journal and release against the host allowlist before issuing any new approvals. Replacing the original file invalidates the prior handles even at the same path.

## Optional recurring work

Install `sql.exec_script(hc_jobs.SCHEDULE_SCHEMA)?` once after `SCHEMA`. Restrict the new `hc_schedules` table to the same owning service. In a trusted operator action, authorize the path, scope, actor, handler and pinned row revision. Open a separate `hc_jobs.Scheduler.open(path, scope, actor)?` handle and eventually call `hc_jobs.Scheduler.close(move operator)`. The positive actor ID is an audit value. The host authenticates the actor.

For example, use an existing worker for this journal and scope to configure an hourly digest. The first eligible boundary is the supplied UTC second.

```blood
namespace example

pub fn configure(operator: hc_jobs.Scheduler, worker: hc_jobs.Worker, first_at: i64)
    needs { std.sys.Fs, std.sys.Clock } fails { sql.Error } {
    operator.create(worker, hc_jobs.Schedule {
        id: "digest", row_id: 7, revision: 3, first_at, every_seconds: 3600,
        missed: .Skip { grace_seconds: 120 }
    })?
}
```

The operator can configure or cancel while delivery is paused. To advance a plan, explicitly enable the worker and call `operator.tick(worker, "digest")?` from trusted host code. Each call observes the supplied Blood wall clock once. It can commit one ordinary event. It never delivers it. Worker polls, opening a journal and restoring a backup never advance a plan. The library creates no timers.

- Each scope holds up to 64 immutable plans including cancelled ones. IDs are 1–32 lowercase ASCII letters or digits. Reserve the event ID prefix `tick-<id>-` in the scope before creating a plan. Creation fails if another event already uses that prefix. Use a fresh plan ID to change its configuration.
- Use fixed UTC intervals of 1–31,536,000 seconds. The anchor is a Unix second from 0 through 9,223,372,036, the final whole second of the signed nanosecond clock. There are no local calendar or daylight-saving rules. An anchor in the past opts into the same missed-run policy as downtime.
- `Coalesce` selects the latest elapsed boundary and skips older ones. `Skip { grace_seconds }` also skips the latest boundary if its age exceeds the grace period, which must be nonnegative and shorter than one interval. For the example, a tick at five minutes past the hour skips that hour if the anchor was on the hour. A tick exactly two minutes late queues it.
- `Queued` returns the due time, number skipped and committed cursor. The event ID is `tick-<id>-<due>`. Its creation and scheduled timestamps both record the logical due second, so age includes lateness. `Skipped` returns the count advanced without enqueueing. A disabled worker returns `Disabled`. Early or repeated ticks and clock rollback return `Waiting` until the next boundary.
- A pending, leased or dead occurrence returns `Held` with its event ID when another run is due. The cursor stays put until delivery succeeds, including any required operator replay. Missed boundaries are then handled by the normal policy. The receiver still needs deduplication for attempts on the same occurrence.
- `operator.cancel(worker, "digest")?` permanently stops new occurrences. Future active ticks return `Cancelled`. Work already queued keeps its delivery and replay rules. Inspect `schedule(scope, "digest")` for the plan, next boundary, last queued boundary, counts, creation and cancellation. Use `activity` for delivery progress.

The cursor and event commit in one immediate transaction. Repeating the same tick after losing its reply cannot add a second event for that boundary. A duplicate event ID or full outbox rolls the advance back. Reconcile with `schedule` and `lookup` before taking further action.

On recovery, `verify_schedules()?` checks plan counters and their ordered occurrence records on a read-only SQL snapshot. It needs no operator or callback. Check application references and the receiver's deduplication history separately. Review overdue plans and cancel unwanted ones before resuming. A replacement journal needs fresh worker approval and a fresh scheduler handle even at the old path.

## Verification

From the workspace root run `blood check jobs/`, `blood lint jobs/` and `blood test --engine native jobs/`. The [outbox tests](outbox_tests.blood) exercise rollback, lost commit reconciliation by ID, duplicate refusal, scoped pagination and reopen. The [worker tests](worker_tests.blood) abandon committed leases before and after delivery, write a fictional receiver effect in a separate journal, verify two attempts produce one effect, check retry timing and audited replay, and restore a database to the original pathname with the old permit still held. They simulate interruption at durable boundaries with owner close and reopen. They do not send webhooks or kill an operating system process.

The [schedule tests](schedule_tests.blood) supply a controlled clock to cover restart, duplicate ticks, clock rollback, missed boundaries, overlap, dead-letter replay, cancellation, conflicting event rollback, passive verification and replacement of the journal at the same path. They also fill the plan catalog, verify multiple pages of occurrences and exercise the last whole second on the clock.

The [deployment tests](deploy_tests.blood) exercise stale approvals after rollback, project isolation, denied calls, reduced limits, replay permissions, passive recovery and a modified rollback record. A simulated clock crosses the deadline during each callback independently.

The [inspection tests](inspection_tests.blood) require a read-only SQL snapshot, compare all six states before and after recovery, check redaction and exercise 66 events with a damaged row outside the displayed page.
