# Building and operating connected apps

[Roadmap](../ROADMAP.md) · [Studio milestones](09-studio.md) · [Development clients](../docs/app-clients.md) · [Ownership](ARCHITECTURE.md)

**Proposed.** A team should be able to build a private app on a laptop, go offline, reconnect safely and rehearse a deployment without production data. Use the real local engine and shared backend with disposable mail, storage and worker adapters. Compare results with a separately authorized Cloud fixture before claiming hosted parity.

The starting point includes owner-approved fictional sessions, live queries, change cursors, conditional writes and local client packages. H04 still owns the production identity, REST, GraphQL, broadcast and presence goals. H05 and H06 cover service deployment and managed operations. The following cards define smaller tests and additional capabilities.

## L01 Ship a typed operation with its permission tests

**Requires** P04

**Files** In Hemocortex, `schema/`, Studio API explorer, backend authorization and operation tests. In Vamp CLI, code generation and CI checks. In Cloud, identity and project authorization.

1. Alongside table APIs, define named queries and mutations with typed inputs, selected output fields, roles, pagination and cost limits. Start with a friends-only feed and an atomic accept-friendship mutation. Version each operation and detect breaking changes while old clients are installed.
2. Generate Blood, TypeScript and Rails client contracts from the same reviewed definitions. Test the workflow against [Firebase SQL Connect's model of predefined operations](https://firebase.google.com/docs/sql-connect). Keep administrative credentials out of generated code. Apply operation, row and field rules on the server.
3. Provide a local test kit inspired by the [Firebase Emulator Suite](https://firebase.google.com/docs/emulator-suite). Seed users, sessions and rules, capture mail and events, freeze time and compare allowed fields, denials and side effects in Studio and headless CI. Disable fallback to real services.

**Verify** Run anonymous, owner, friend, stranger, expired and revoked cases on both hosts. Remove an output field, add a costly nested query and change a grant. CI must distinguish client breakage, budget rejection and a permission change. Reproduce with no account or network beyond loopback.

**Stop** A generated type cannot grant access. Reject client-supplied roles, unrestricted query text and differences between the previewed policy and the executed one.

## L02 Keep a filtered app usable offline

**Requires** L01

**Files** In Hemocortex, backend change feed and reconciliation fixtures. In the clients, opt-in local cache, pending writes and conflict UI. In Web, reconnect and browser tests.

1. Extend [live queries](../docs/app-clients.md#keep-a-filtered-page-up-to-date) with a consistent initial snapshot and resume cursor. Distinguish durable changes from [broadcast and presence](https://supabase.com/docs/guides/realtime). Bound retention and slow consumers. Signal a fresh snapshot on expired cursors, permission changes or restored lineage.
2. Offer [offline reads and writes](https://firebase.google.com/docs/firestore/manage-data/enable-offline) for explicitly selected operations. Scope cache and mutation queue by project, principal, schema and policy generation. Default to memory. Require opt-in for persistent devices and an expiry for offline access. Show cached, pending, confirmed and conflicted state.
3. Bind mutations and receipts to database lineage. Send stable mutation IDs, dependencies and expected row versions. Reauthorize on reconnect. Reconcile unknown commits before replay. Quarantine queued writes from an older lineage for review. Present conflicts with original, local and current values. Keep tombstones through the supported replay window. Clear private caches and pending work on sign-out or account switch.

**Verify** On two devices edit the same record offline, lose a reply and reconnect in reverse order. Repeat with a removed friendship and an expired cursor. Restore to before an acknowledged insert and its receipt. Check that an old queue cannot resurrect the insert. Compare the refilled page against a fresh authorized query. Ensure one accepted mutation and no cross-account replay.

**Stop** Never silently overwrite concurrent edits. A disconnected device cannot learn an immediate revocation. Disallow persistent offline use for data that requires immediate revocation and document the stale-read window.

## L03 Deliver background work from committed changes

**Requires** V02 N04

**Files** In Hemocortex, transaction outbox, change cursor, worker contract and Studio activity. In Web, reusable job handlers. In Cloud, hosted functions, secrets and worker supervision.

- [x] Persist a [scoped event](../jobs/outbox.blood) in the application's transaction, read ordered changes across reopen and roll back duplicates with the edit.
- [x] Exercise a [local worker](../jobs/worker_tests.blood) with leases, a deduplicating receiver, retry limits, dead letters, audited replay and delivery disabled after restore.
- [x] [Schedule fixed UTC intervals](../jobs/README.md#optional-recurring-work), handle missed ticks and overlap, cancel future occurrences and [verify a restored schedule](../tools/maintenance/schedule_drill_tests.blood) without dispatch.
- [x] [Deploy or roll back a local handler](../jobs/README.md#optional-versioned-local-handlers). Require explicit generation approval, per-row authorization, limits on leases and retries, and a fresh approval on restore.
- [x] [Inspect one queue from a verified backup](../docs/operations.md#inspect-jobs-without-starting-a-worker) in the operator, Vamp CLI and Studio. Show counts, ages, attempts, possible retries, dead letters, leases and the next scheduled tick without delivering anything.
- [x] Use the example app's [selective repair transaction](../examples/recovery_event.blood) to enqueue a fresh change. [Keep dispatch disabled until separate approval](../examples/recovery_event_tests.blood), then check current access and revision and deduplicate a lost acknowledgment in a separate local journal.
- [x] Run [one approved local Linux handler](../jobs/handler/README.md) in a child process. Pin the executable, pass only event metadata, discard output and enforce the deadline. Verify retries, dead letters and fresh approval after restore.
- [ ] Add an OS sandbox, CPU and memory limits and hosted supervision. The snapshot cannot report current worker liveness.

1. Write a durable event with the application change in the same transaction. Expose a scoped, ordered change feed with resumable checkpoints, replay limits and schema versions. Start with a local Blood worker and a fictional webhook receiver. Keep network calls outside the transaction.
2. Add leases, backoff, concurrency limits, retry budgets, dead-letter inspection and audited replay. Use stable event IDs and idempotent consumers. For scheduled jobs define timezone, missed ticks and overlap behavior. Show attempts, age and next run.
3. Extend H05's built-in metadata workflow to versioned handlers with explicit permissions, execution budgets and rollback. Restrict destinations and redact payloads and secret references. Keep handlers disabled in preview and recovery copies until explicitly enabled.

**Verify** Roll back an insert, crash a worker before and after delivery, expire its lease, then retry a scheduled event. Confirm zero jobs for aborted work and one observable effect at a deduplicating receiver. Reopen a restored copy and check it sends nothing.

**Stop** Promise at-least-once delivery only within documented retention and retry bounds. External services must tolerate duplicate attempts. No arbitrary function runs in the database process.

## L04 Rehearse a move from Supabase or Firebase

**Requires** P05 C02 C04 L01

**Files** In Hemocortex, import planners, mapping manifests and app fixtures. In Vamp CLI, dry run and resume. In Cloud, project access and approved identity migration.

1. Accept developer-supplied exports. For Supabase combine the PostgreSQL report with separate bucket inventory, original files, policies and auth subject mapping. For Firestore map document paths, subcollections, typed timestamps, references, missing fields and nested values to tables or structured columns. Inventory Storage separately.
2. Show unmapped rules, indexes, triggers, functions and account-provider differences before import. Require explicit mapping and review of access cases. Default unknown resources to private. Offer an invitation or sign-in migration when identities cannot transfer.
3. Import a read-only snapshot into isolation. Reconcile stable IDs, digests, orphans, relationships, allow and deny cases and the app's main queries. Produce a portable schema, data, object and mapping bundle for exit. Document the final write pause, rollback and client switch.

**Verify** Import two fictional apps, one per source. Interrupt, resume and repeat without duplicating data. Read a story with its images as two roles, revoke access and export again. Report unsupported features and reconcile every source object or record an explicit exclusion.

**Stop** Never copy active login sessions or assume two rule languages mean the same thing. Block promotion on unexplained data loss, missing files or broader access.

## L05 Rehearse deployments in isolated branches

**Requires** H03 K01 P03 L01

**Files** In Hemocortex, Studio diff, schema, policy and operation fixtures. In Vamp CLI, preview workflow and JSON. In Cloud, branch lifecycle, billing limits and audit.

- [x] For local rehearsal, [protect a shared original](../docs/operations.md#hold-originals-for-a-branch) during read-only use and [release one hold without affecting other branches](PROGRESS.md#hold-originals-for-a-branch). The host still confirms teardown before release.
- [x] [Expire local preview access](../docs/operations.md#expire-a-managed-branch-hold) and remove private scratch after the last reader exits. Recheck authorization and block an expired callback result, a reused branch ID or a substituted store.
- [ ] Provision isolated namespaces and credentials, automate hosted teardown, drain branch workers and verify safe expiry and promotion.

1. Build on H03 staging with genuinely separate storage and credentials. Default to schema plus fictional seeds. Assign an expiry, quota, test inbox and isolated object namespace. Disable outbound side effects. Make branch creation repeatable from a reviewed revision.
2. Run migrations, policy cases, operation compatibility, query plans and a restore drill. Report destructive changes, new public data, missing indexes, estimated rewrite space and changed resource use. Bind approval to source revision and target state.
3. Promote reviewed definitions through staging. Leave preview rows and credentials behind. Have Cloud finish or roll back the operation after the CLI exits. Show the same durable result in the dashboard, API and next CLI session.

**Verify** Race two promotions, change a policy after review and expire a branch during a job. Only a current approval may apply. Reap credentials and object leases without deleting a shared original. Verify the parent remains usable.

**Stop** Staging in a shared journal cannot prove [preview branch isolation](https://supabase.com/docs/guides/deployment/branching). Never clone live customer data by default.

## L06 Bound load and rehearse loss of a primary

**Requires** H06 K02 X01

**Files** In Hemocortex, server admission, replication format, recovery and pressure tests. In Cloud, pooling, placement, fencing and failover controller.

1. First bound queue depth, connection budgets, query time, retained snapshots and journal growth per project. Add pool reset, cancellation and backpressure. Exercise the outstanding [endurance runs](../docs/pressure.md#proposed-endurance-run) and charge all helper processes to the workload.
2. Build a read-only follower from a verified base and ordered publications. Monitor replay lag. Offer reads at or beyond a caller's commit position or route to the primary. Keep authorization changes current. Reseed on a gap or divergent lineage.
3. Declare acknowledgement and data-loss semantics per mode. Require fencing of the previous writer and proof of the required durable position before promotion. For external assets require K03 and confirm the new owner can read every referenced version at that position. Reconcile unknown writes and rejoin the old primary as a fresh follower. Keep independent backups.

**Verify** Overload one tenant, stall a reader, partition the follower, kill the primary during grouped writes and restart both. Compare receipts and recovered state, prove at most one writer and measure recovery time and lag. Refuse promotion with a stale follower or an unavailable required original.

**Stop** No automatic failover with uncertain ownership. Never advertise zero data loss from asynchronous replication or relax the durability of acknowledged commits to pass a trial.
