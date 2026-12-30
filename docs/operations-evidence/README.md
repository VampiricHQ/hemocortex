# Offline recovery evidence

December 29, 2026. Linux x86-64, kernel 7.3.8-4-omarchy, Btrfs, Blood 0.0.24, store e480e909. The [operations guide](../operations.md) covers the maintenance commands. The following counts overlap.

| Run | Outcome | Output |
| --- | --- | --- |
| Uncached workspace | 178/178 with each test engine | [Default](default.txt) · [Native](native.txt) |
| Native release recovery tests | 18/18 | [Process and storage schedules](release.txt) |
| App runner | 13/13 with each test engine and all three apps restored with two server builds | [Application checks](../../bench/journeys/RESTORE.md) |
| Pressure runner | 7/7 with each test engine and six isolated Linux runs | [Environment, commands and limits](../pressure.md) · [Observations](../../tools/pressure/evidence/ubuntu.jsonl) |

## Repeat the engine runs

Run in the checkout root. Keep the test directory on the filesystem being investigated.

```sh
set -eu
mkdir -p tmp
export TMPDIR=$(mktemp -d "$PWD/tmp/recovery-tests-XXXXXXXX")
export BLOOD_NO_VERDICT_CACHE=1
blood check --frozen
blood lint --frozen
blood test --frozen --show-output
blood test --frozen --engine native --show-output
blood test --frozen --engine native --release --show-output \
  engine/backup_process_tests.blood engine/page_backup_tests.blood \
  test/restore_tests.blood test/upgrade_tests.blood test/soak_tests.blood server/restore_tests.blood
```

The [process test](../../engine/backup_process_tests.blood) stops a real child after a partial write, after the first file write, after its sync, after the first directory sync following writes, and after a successful return. The logs call that first directory sync `published` because the child shares the transaction test's observer. For maintenance it precedes completion. Across three commands and five stops the source stayed valid. The four earlier stops in each command left no usable copy. At the last stop both reopens or archive verification succeeded.

Simulated failure checks covered 1,008 cases per logical format across 31 filesystem operations and 1,808 cases for the page store across 56 operations. Each operation has before and after cuts plus one uninterrupted run, using 16 storage schedules per case. These exercise the fault model. Physical power loss remains untested.

## Problems found during development

- An interrupted direct write of the page boundary could leave a partial `commit.hch`. Restore now uses the normal atomic boundary publication after checking the copied tree. The full page sweep passed on the revised path.
- A new directory inside another database's marker directory could invalidate that database. A similar error could prevent later use of an existing page archive. All five commands that create output directories now reject these parents. [The regression](../../test/restore_tests.blood) then reopens the untouched owners and restores the original archive.
- Encoding an entire row as one mutation imposed a 16 MiB bound even on rows grown through multiple updates. The checkpoint now emits typed cells. The first oversized-row test requested a result exceeding the independent 1 MiB read limit. The final test compares both complete values in update predicates and checks a second full checkpoint digest before modifying the recovered copy.

Additional cases include altered, truncated, appended and linked backup files, future headers, exclusive ownership, a [real older-engine fixture](../../test/fixtures/), six historical restore points, identity counters and cross-mode writes followed by forced restart.
