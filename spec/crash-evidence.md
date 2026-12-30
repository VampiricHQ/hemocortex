# Fangmates transaction recovery

[Recovery tests](../engine/recovery_tests.blood) · [Journal formats](format.md) · [Fixture](workloads.md) · [Permitted outcomes](outcomes.md)

The embedded SQL engine passed **672 simulated recoveries** of the reciprocal-like
transaction across the two journal formats. Every acknowledged match survived.
After a missing reply the database contained either Mira’s original like or the
complete match. No recovered state exposed a partial pair.

## Reproduce

Run from the Hemocortex workspace with Blood 0.0.24. Bypass cached verdicts to
print the observed counts from a fresh native run.

```sh
blood check --frozen
blood lint --frozen
BLOOD_NO_VERDICT_CACHE=1 blood test --engine native --frozen --show-output \
  engine/recovery_tests.blood engine/format_tests.blood engine/crash_tests.blood
```

The sweeps use `std.sim.SimDisk` via `std.sys.SimFs`. Damage checks and
publication traces use `std.sys.SystemFs` in disposable directories.

## Publication on real files

The [native observer](../engine/format_tests.blood) recorded file syncs,
renames and directory syncs for one SQL script committing a like and match.
It excluded database creation, opening and replay. The same script ran
against a reopened version 1 database and a fresh version 2 database.

| Journal | Observed successful operations in order | Sync calls |
| --- | --- | ---: |
| 1 | Stable journal sync, stable replacement file sync, rename, parent directory sync | 3 |
| 2 | Stable journal sync, rename existing marker, marker directory sync | 2 |

The observer rejects weaker file sync modes. It also injects an error at
each of the three version 2 operations. Every error prevents success and
further writes through that owner. A fresh owner sees the original state
after a failed journal sync or failed rename. With the process still running,
a completed rename is already visible after a directory sync error. A power
loss at that point can retain either boundary. These traces count operations.
Throughput and latency require separate measurements.

## What survived each interruption

The fixture uses version 1, seed 1, and logical time 1735689605 for both likes.
The first commit creates five tables, inserts the three fictional adults and
records Mira’s like for Sol with its `MiraLike` receipt. The next transaction
runs through `Open` and `sql.tx_write`. It adds Sol’s like, checks reciprocity,
inserts match (11,22), saves the `SolLike` receipt and records one `Matched`
event. The acknowledgement flag changes only after the provider returns success.

Blood cut immediately before and after each filesystem mutation or sync,
including reopening the baseline. Each cut ran with crash seeds 0 through 15.
Each format also received 16 crashes after a successful return.

| Observation | Version 1 | Version 2 |
| --- | ---: | ---: |
| Mutation and sync points per sweep | 11 | 9 |
| Only Mira’s like and receipt, no success reply | 320 | 248 |
| Both likes and receipts, one match and one event, no success reply | 32 | 40 |
| Complete match with success reply | 16 | 16 |
| Total recovery checks | 368 | 304 |

The verifier reads the exact records and table counts before any retry. It
submits `SolLike` twice through fresh providers. Only the first submission
after a proven rollback may write. A final reopen must find three members,
both directed likes, one match, both receipts and a single event for
`SolLike`. Negative controls exercise a false acknowledgement over the
baseline and an isolated reciprocal like. The verifier rejects both before
trying a repair.

## Refusing damage

Each damaged input must fail two consecutive opens with `sql.Error.Decode`.
After each refusal, the test compares the complete journal and the companion
file bytes or directory listing with the state before opening. Restoring the
original pair makes the same match readable.

| Object | Damage exercised |
| --- | --- |
| Both journals | A byte in either committed body, the final commit marker or a missing last byte |
| Both boundaries | A byte in the magic, offset, sequence, payload checksum or boundary checksum |
| Both boundaries | Valid checksum with the first commit’s offset and the second commit’s sequence and payload checksum |
| Version 1 file | Missing last byte |
| Version 2 marker | Wrong magic with a valid checksum, short name, uppercase or non-hex name, nonempty file, absent or duplicate marker |
| Companion paths | Swapped version 1 file and version 2 directory, symbolic links replacing either or the marker itself |

The valid-checksum mismatch checks that replay validates the claimed position
before truncating anything beyond it. The [frame tests](../engine/format_tests.blood)
and [lower-level crash tests](../engine/crash_tests.blood) separately exercise
byte cuts, failed syncs, short writes, space exhaustion and a second interruption
during tail cleanup.

## Limits

These observations apply to the embedded SQL provider. A stored event
represents one logical notification. Network delivery, a public Fangmates
service and process termination during SQL commit require separate evidence.
The simulated losses do not establish how particular hardware handles power
failure. The experimental [page store](wal.md) has its own
[process crash matrix](failure-matrix.md).

## Killing the real journal owner during a score update

The [process test](../engine/journal_process_tests.blood) stops a release build
of a [test child](../crash/journal.blood) that calls the normal SQL provider
on a new version 2 database. On Linux with Btrfs, each of seven SIGKILL
schedules produced the following results on two consecutive fresh opens.
The untouched second story kept its original score in every case.

| Point where the child stopped | Recovered score | Successful reply observed |
| --- | ---: | --- |
| Before journal write | 3 | No |
| After one byte | 3 | No |
| Complete append before sync | 3 | No |
| Synced journal before rename | 3 | No |
| Renamed marker before directory sync | 50000 | No |
| Synced directory | 50000 | No |
| After reply | 50000 | Yes |

Run `BLOOD_NO_VERDICT_CACHE=1 blood test --engine native --release -k 'single-row autocommit survives' --show-output`.
Use a temporary directory on the target filesystem. The operating system
keeps running after SIGKILL, so a completed rename is immediately visible.
A power cut before the directory sync may instead leave the previous name.
Physical power-loss testing remains open.
