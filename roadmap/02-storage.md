# Durable storage and concurrent transactions

[Roadmap](../ROADMAP.md) · [Recovery contract](../PLAN.md#transaction-durability-and-crash-recovery)

All paths are in `hemocortex`. The proposed first design keeps changes private until commit, logs complete replacement pages, and periodically builds a new checkpoint. This costs more bytes per write than a log of individual changes. It makes recovery testable before optimizing the write path. Measure that cost in S07.

## S01 Open a versioned store with one file owner

**Verified work.** [Page files](../spec/format.md#experimental-page-store).

**Requires** F01

**Files** `engine/{file,format,page,errors}.blood`, `test/{file,format}_tests.blood`, `spec/format.md`.

1. Define a database directory, a stable lock file and a versioned header. Document byte order, page size, database identity, page number, generation, lengths, checksum coverage and maximum file size. Use fixed-width fields. Start with 4 KiB pages as a testable proposal.
2. Separate create from open. Take a nonblocking exclusive lock on a stable file before mutating state. Initialize new files and sync both contents and directory entries. Reject unsupported versions, invalid offsets and truncated headers without changing the store.
3. Wrap positional reads and writes through Blood’s `std.sys.Fs`. Handle short I/O and failed flushes explicitly. Create independent binary fixtures for the first valid page, the largest valid record and invalid lengths.

**Verify** Open a store twice from separate processes. The second reports ownership conflict until the first exits. Reopen after an abrupt owner exit. Test round trips, wrong identity, a damaged checksum, overflow and unknown versions. Compare file bytes before and after every rejected open.

**Stop** Never recreate an unreadable database or replace a lock file while another process may hold it.

## S02 Make one multi-page transaction durable

**Verified work.** [Multi-page publication](../spec/wal.md).

**Requires** S01 F03

**Files** `engine/{wal,transaction,commit,replay}.blood`, `test/wal_tests.blood`, `spec/wal.md`.

1. Stage a bounded set of private page changes. Assign an increasing log position. Frame each transaction with its identity, page images, root changes, lengths and a final commit record covering the complete batch. Bind the log to the database and generation.
2. Serialize commit publication. Write the batch in order, flush the log with stable sync, then expose its root and acknowledge. Sync new log directory entries before use. An aborted transaction publishes nothing. On an ambiguous sync failure stop further writes until recovery resolves the outcome.
3. Replay complete committed batches exactly once. Validate order and integrity before publishing a root. Ignore only a provably incomplete final append. Preserve evidence and refuse to open if committed history may be corrupt.

**Verify** Represent Sol’s reciprocal like and the new match on different pages. A reader sees neither change before commit and both after. Cut the append at every byte of a small fixture. Reopen twice. Remove, reorder or damage a committed interior frame and require a diagnostic. Failed writes and failed syncs never report success.

**Stop** Do not write uncommitted pages over a durable base or retry a transaction after an unknown outcome.

## S03 Checkpoint without losing the last recoverable state

**Verified work.** [Checkpoint generations](../spec/format.md#checkpoint-generations).

**Requires** S02

**Files** `engine/{checkpoint,manifest,replay}.blood`, `test/checkpoint_tests.blood`, `spec/format.md`.

1. Select a committed log position. Stream its reachable pages into a new generation using bounded memory. Keep later writes in the log. Record the exact replay position and validate the new root.
2. Sync the checkpoint, publish its manifest atomically and sync the containing directory. Keep the old generation and required log records until the new manifest is durable and all readers using old pages have finished.
3. On open, validate the manifest and replay the remaining committed suffix. Make interrupted cleanup repeatable. Prevent log deletion if recovery, a reader or a backup still depends on it.

**Verify** Force a checkpoint between two commits and while a reader holds an older snapshot. Interrupt each flush, rename and cleanup step. Open twice and verify all acknowledged commits, correct snapshot visibility and no double application. Fill the disk during checkpoint creation. The old recovery path must still work.

**Stop** Never promote a newer-looking temporary file on its name alone. Never fall back to a snapshot that would discard acknowledged work.

## S04 Sweep crash points and repeat recovery

**Verified work.** [Crash matrix](../spec/failure-matrix.md).

**Requires** S03

**Files** `test/{sim_disk,cut_sweep,crash_child,crash_parent,recovery_tests}.blood`, `spec/failure-matrix.md`.

1. Use `std.sim.CutSweepTarget`, `std.sys.SimFs` and `std.sim.sim_fs_cut_sweep` with a seeded store. Run the S02 two-page change. Check the logical result independently after each simulated interruption. Add targeted short writes, failed syncs, lost unsynced data, partial final pages and exhausted disk space.
2. In native tests have a parent collect acknowledgements and a child pause at named phases. Terminate only the owned child before append, during append, after sync, after reply and during checkpoint or recovery. Reopen from a fresh process. Repeat with a second interruption during replay.
3. Record the seed, cut, filesystem, expected outcomes, observed root and evidence of the last acknowledgement. Keep a minimized failing trace. Separate process-crash coverage from the storage fault model.

**Verify** Before commit only the old state is valid. During an uncertain commit either complete state is valid. After success only the new state is valid. Run a deliberately broken early-acknowledgement test double and require the verifier to catch a lost acknowledged write.

**Stop** Any partial transaction, silent corruption or lost acknowledgement blocks release. Document which storage failures remain unsimulated.

## S05 Store ordered keys in a bounded page cache

**Verified work.** [Ordered pages](../spec/ordered-tree.md).

**Requires** S04

**Files** `engine/{pager,btree,cursor,freelist,check_store}.blood`, `test/{btree,cache}_tests.blood`.

1. Define leaf and branch layouts, key ordering, tombstones or deletion rules and an explicit maximum entry size. Implement lookup, insert, replacement, deletion, split and ordered range scans. Commit root and allocator changes through S02.
2. Cap cached pages and pinned data. Recover a miss from the committed checkpoint and log. Delay page reuse until no active snapshot or recovery path needs it. Bound any page directory kept in memory.
3. Build a read-only consistency walk for page ownership, child ranges, key order and free space. Compare randomized operations with a separately implemented ordered reference collection.

**Verify** Force a multi-level tree with tiny test pages. Insert sorted, reverse and shuffled keys, delete across a split and reinsert. Scan with a cache smaller than the tree. Reopen after each root change and run the consistency walk. Repeat S04 around a split and page reuse.

**Stop** A full cache must evict safely, wait within a bound or return a clear capacity error. Never evict a page a reader still owns.

## S06 Resolve concurrent writers and savepoints

**Verified work.** [Concurrent transactions](../spec/isolation.md).

**Requires** S04 S05

**Files** `engine/{snapshot,conflict,transaction,savepoint}.blood`, `test/{schedules,transaction_tests}.blood`, `spec/isolation.md`.

1. Start from a committed snapshot. Track point reads, absent keys, ranges and writes, including uniqueness and foreign-key checks. Validate against intervening commits inside the commit order. Initially allow conservative conflicts. Rebase validated changes on the latest root or reject a stale page write.
2. Let unrelated writers prepare changes concurrently. Serialize only the required validation and publication steps. Set limits for active snapshots and retained history. Reject a conflicting transaction with a clear retryable result before publication.
3. Give each transaction an owner and named savepoint stack. Restore staged writes and pending events on rollback. Releasing an inner savepoint does not publish. Keep read tracking conservative after partial rollback.

**Verify** Use deterministic barriers. Race disjoint records, two writes to the same record, a range insert during a scan, competing unique keys and reciprocal likes. Check for a valid serial outcome and no lost update. Verify an old reader remains stable, a new reader sees the commit, and outer rollback discards an inner release. Run S04 with two pending writers.

**Stop** Document the isolation guarantee that the histories support. Do not label snapshot reads alone as serializable. Never rerun arbitrary user callbacks automatically.

## S07 Bound growth and measure the first storage baseline

**Verified work.** [Storage pressure and baseline](../bench/storage/README.md).

**Requires** S06

**Files** `engine/{limits,stats,checkpoint}.blood`, `bench/storage/{main,workloads}.blood`, `test/pressure_tests.blood`.

1. Account for cache, staged writes, result buffers, retained versions and log growth. Expose high-water marks, admission failures, page reads, bytes logged, flush counts and checkpoint duration. Record the configured budget and effective values.
2. Run fixed-key point reads, range reads, small commits and competing writers. Hold one old snapshot across repeated checkpoints. Apply backpressure before resource limits are exceeded, then release the snapshot and recover unused space.
3. Measure single-commit flush cost and bytes written per logical byte. Propose batching only if measurements justify it. Retain the same durability checks for every optimized path.

**Verify** With a deliberately small budget, exceed the cache and pending-write limits separately. Confirm predictable errors, valid prior rows, bounded file growth under the stated policy and successful writes after pressure clears. Record an initial 512 MB run with a dataset larger than the cache.

**Stop** Record failures as evidence. A storage microbenchmark cannot stand in for a Vampiric application result.
