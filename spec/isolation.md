# Concurrent page transactions

`TreeStore.attach` takes ownership of an unpinned [page tree](ordered-tree.md). Workers can share the resulting store. A transaction ID belongs to the current open store and the Blood job that began it. No worker can use another worker’s ID. Close after the workers have finished. Closing discards any remaining staged operations.

This API is experimental. The original logical SQL provider still uses its separate snapshot and writer rules.

## History and ordering

1. `begin` pins a committed sequence. All point reads and ordered ranges use that version plus the caller’s own pending edits. The current cache serves a pin only while the committed sequence is unchanged.
2. Transactions can overlap. A mutex protects access to shared pages, the pin table and each short operation on staged state. It also covers validation through durable publication. Application code runs outside the mutex. Tree traversal, checkpointing and synchronous publication can delay other calls.
3. An ordinary read-only transaction observes a snapshot as of begin. It can finish even after history wraps. A writer or a transaction with pending notices must have all intervening commits in the history ring. Each changed key is compared with the caller’s reads, entire requested ranges and pending writes. Absent keys, failed lookups, replacements and changes later undone all participate. For uniqueness and foreign keys the caller must actually read the constraint key and the referenced key or range.
4. An overlap or incomplete history returns `sql.Error.Busy` before publication. Otherwise the store reapplies the **edits** to the latest root and publishes a single journal batch. This preserves concurrently committed changes to unrelated records even if they share a leaf. No callback runs twice.

For data observed through this interface, accepted writers have a serial order at publication and snapshot readers can be placed at their starting sequence. This reasoning depends on complete read tracking. It makes no guarantee about predicates checked in external state or data outside this store. A limited scan conservatively tracks even the unread tail of its half-open interval.

## Completion and savepoints

The owning job’s `commit` or `rollback` consumes the handle, including on a validation conflict. A stale ID returns `Transaction`. On a conflict the caller can begin again, re-read and decide whether to retry. An I/O failure around publication may have committed. Close the store and reconcile by durable operation key before considering another write.

`savepoint(id, .Save, name)` records the write and event lengths. Repeated names shadow older ones. `.Rollback` restores both lengths, removes newer marks and keeps the named mark. Reads stay tracked. `.Release` removes the named mark and all nested marks. Only the outer commit publishes. `notify` queues a local notice returned by a successful commit. An application requiring durable delivery must write an outbox record in the same batch.

## Bounds

| Per open store or transaction | Default | Hard maximum |
| --- | ---: | ---: |
| Active snapshots | 32 | 32 |
| Commit history | 64 | 128 |
| Writes per transaction | 1,024 | 1,024 |
| Read observations per transaction | 4,096 | 4,096 |
| Rows returned by one range | 4,096 | 4,096 |

Each notice may contain 128 bytes and counts against a separate allowance equal to the write limit. Each transaction can nest 32 savepoints with names of up to 96 bytes. A range can temporarily hold extra candidates for pending deletions and inserts. The tree’s [atomic page limit](ordered-tree.md#edits-and-reads) applies independently. Exceeding admission limits returns `Busy`. Invalid lengths or configuration return `Usage`.

## Reproduce

Run `BLOOD_NO_VERDICT_CACHE=1 blood test --engine native -k S06 --show-output`. [Two workers](../engine/schedules_tests.blood) start together and both prepare their decisions before the barrier opens. Disjoint inserts both commit. Counter updates, phantom inserts, a unique vote and reciprocal likes accept one writer and reject the other. The explicit retry of the losing like creates one match. Replaying both directions produces no further notice. Reopening after a checkpoint verifies the stored records.

[Snapshot and savepoint tests](../engine/transaction_tests.blood) cover rollback, reference checks, missing keys, bounded history, a stale writer, a stable reader and a split. The [simulated crash sweep](../engine/transaction_crash_tests.blood) starts with two pending writers. It checks 624 cases over 19 I/O boundaries. On two successive reopens 344 showed neither batch, 224 showed only the first, and 56 showed both. In 80 of these cases a batch was visible despite a lost reply. No partial batch or lost acknowledged key was observed. See the separate [process tests](failure-matrix.md) for native termination coverage.
