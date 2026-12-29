# Fangmates transaction recovery

[Recovery tests](../engine/recovery_tests.blood) · [Journal format](format.md) · [Fixture](workloads.md) · [Permitted outcomes](outcomes.md)

The embedded engine passed **368 simulated recoveries** of the reciprocal-like
transaction. Every acknowledged match survived. After a missing reply the
database contained either Mira’s original like or the complete match. No
recovered state exposed a partial pair.

## Reproduce

Run from the Hemocortex workspace with Blood 0.0.24. Bypass cached verdicts to
print the observed counts from a fresh native run.

```sh
blood check --frozen
blood lint
BLOOD_NO_VERDICT_CACHE=1 blood test --engine native -k 'Fangmates recovery' --show-output
```

The four tests use disposable data. The sweep runs on `std.sim.SimDisk` via
`std.sys.SimFs`. The two damage tests use `std.sys.SystemFs` in fresh temporary
directories. The negative control uses a separate simulated disk.

## What survived each interruption

The fixture uses version 1, seed 1, and logical time 1735689605 for both likes.
The first commit creates five tables, inserts the three fictional adults and
records Mira’s like for Sol with its `MiraLike` receipt. The next transaction
runs through `Open` and `sql.tx_write`. It adds Sol’s like, checks reciprocity,
inserts match (11,22), saves the `SolLike` receipt and records one `Matched`
event. The acknowledgement flag changes only after the provider returns success.

Blood swept the 11 filesystem mutation and synchronization points in this
operation, including reopening the baseline. It cut immediately before and
after each point using crash seeds 0 through 15, for 352 interrupted runs.
It also simulated loss after successful return for all 16 seeds.

| First observation after reopening | Runs | Action under the original request key |
| --- | ---: | --- |
| Only Mira’s like and receipt, no success reply | 320 | Apply the reciprocal transaction once |
| Both likes and receipts, one match and one event, no success reply | 32 | Reuse the recorded success |
| Complete match with success reply | 16 | Reuse the recorded success |

The verifier reads the exact records and table counts before any retry. It
submits `SolLike` twice through fresh providers. Only the first submission
after a proven rollback may write. A final reopen must find three members,
both directed likes, one match, both receipts and a single event for
`SolLike`. Negative controls exercise a false acknowledgement over the
baseline and an isolated reciprocal like. The verifier rejects both before
trying a repair.

## Refusing damage

Each of 11 damaged inputs must fail two consecutive opens with
`sql.Error.Decode`. After **each** refusal, the test compares both complete
files with their bytes immediately before opening. After restoring the
undamaged fixture the same match must be readable.

| File | Cases | Damage |
| --- | ---: | --- |
| Journal | 4 | A byte in either committed body, the final commit marker, or a missing last byte |
| `.head` | 6 | A byte in the magic, offset, sequence, payload checksum or boundary checksum, or a missing last byte |
| `.head` | 1 | Valid boundary checksum with the first commit’s offset and the second commit’s sequence and checksum |

The last case checks that replay validates the claimed position **before**
truncating anything beyond it. The [frame tests](../engine/format_tests.blood)
and [lower-level crash tests](../engine/crash_tests.blood) separately exercise
byte cuts, failed syncs, short writes, space exhaustion and tail cleanup.

## Limits

These observations apply to format 1 and the embedded SQL provider. A stored
event represents one logical notification. Network delivery, the public
Fangmates service and process termination during commit require separate
evidence. The simulated losses do not establish how particular hardware
handles power failure. Checkpoints, page replacement, and crashes during
those operations remain open work in the [storage roadmap](../roadmap/02-storage.md).
