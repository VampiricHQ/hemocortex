# Page journal crash evidence

The [S04](../roadmap/02-storage.md#s04-sweep-crash-points-and-repeat-recovery) checks run against the physical page journal. The [SQL recovery experiment](crash-evidence.md) covers the separate logical journal. Neither result certifies a storage device against power loss.

## Reproduce

Run from the repository root with Blood 0.0.24 on Linux x86-64. Use an existing filesystem with space for disposable files. The native run recorded below used Btrfs. Setting `TMPDIR` chooses the filesystem used by the child’s store.

```sh
mkdir -p tmp/s04-disk
TMPDIR="$PWD/tmp/s04-disk" BLOOD_NO_VERDICT_CACHE=1 blood test --engine native -k S04 --show-output
BLOOD_NO_VERDICT_CACHE=1 blood test --engine native -k S02 --show-output
BLOOD_NO_VERDICT_CACHE=1 blood test --engine native -k S03 --show-output
```

## Process termination

The [parent](../engine/checkpoint_process_tests.blood) builds an optimized [child](../crash/main.blood) in a fresh directory. A first child durably commits Mira’s like. The parent records `ACK 1` before spawning a new owner for Sol’s reply. That owner adds Sol on page 2 and one match on page 3 in a single batch. It writes `ACK 2` only after commit succeeds. Markers travel through a pipe. The parent kills and reaps only the child it spawned.

The second termination column describes an additional kill during the next open. Two fresh processes then open and read all three page numbers independently. Both produced the expected result in all seven cases.

| First termination | Second termination | Last acknowledgement | Expected and observed root | Likes | Matches |
| --- | --- | ---: | ---: | ---: | ---: |
| Before append | Replay | 1 | 1 | 1 | 0 |
| After 4,152 of 8,264 bytes | Unpublished tail truncated, before sync | 1 | 1 | 1 | 0 |
| Log synced, before boundary publication | Unpublished tail truncated, before sync | 1 | 1 | 1 | 0 |
| Boundary durably replaced, before reply | Replay | 1 | 3 | 2 | 1 |
| Reply received | Replay | 2 | 3 | 2 | 1 |
| Checkpoint image and new log synced | Replay | 2 | 3 | 2 | 1 |
| Checkpoint manifest published, before cleanup | Empty suffix | 2 | 3 | 2 | 1 |

The first three interruptions precede the commit decision. A client missing its response cannot infer when the owner died. It must reconcile before attempting another write. Instrumentation uses the actual append, sync, rename, checkpoint and replay paths. The child requests a 4,152-byte chunk limit to make the partial write reproducible. The normal caller uses one whole-frame write.

## Simulated power loss

The [seeded sweep](../engine/cut_sweep_tests.blood) uses `std.sim.SimDisk` and `std.sys.SimFs`. This fixture packs both likes into page 1 and the match into page 2. Its old root is 1 and its new root is 2. The verifier compares the bytes of each record and the sequence and root on two successive opens. The root string lists the sixteen outcomes from seed 0 on the left to seed 15 on the right. Each grouped row applies independently to every named edge.

| Schedule | Last acknowledgement | Permitted root | Observed roots |
| --- | ---: | --- | --- |
| Completed run, then power loss | 2 | 2 | `2222222222222222` |
| Before and after edges 1 through 10 | 1 | 1 | `1111111111111111` |
| Before edge 11 | 1 | 1 | `1111111111111111` |
| After edge 11 or before edge 12 | 1 | 1 or 2 | `1222222212212212` |
| After edge 12 | 1 | 2 | `2222222222222222` |

All 400 cases passed. The [standard cut sweep](../engine/wal_crash_tests.blood) separately drives the same fixture through `std.sim.CutSweepTarget`. A deliberately broken owner reports success before attempting the second commit. The verifier rejects it at the first cut, before edge 1. A reported second acknowledgement with only the first like is the minimal failure.

## Additional faults and limits

- [Publication faults](../engine/wal_failure_tests.blood) cover short writes, space exhaustion, failed syncs and discarded dirty bytes. The ambiguous owner rejects subsequent work.
- [Byte cuts](../engine/wal_crash_tests.blood) cover every short published frame and every possible unpublished append length, including partial pages.
- [Checkpoint faults](../engine/checkpoint_crash_tests.blood) cover 784 recovery schedules, disk exhaustion, conflicting files and corruption.

Process kills do not shut down the kernel. Simulated cuts model dirty writes and namespace durability under Blood’s filesystem semantics. Disk firmware, physical sector behavior, device caches that lie about flushes, remote filesystems and restoring an older complete copy remain untested.
