# Backups that restore a working application

[Roadmap](../ROADMAP.md) · [Offline procedures available in source](../docs/operations.md) · [Journal publication](../spec/format.md#group-commit)

**K01 verified locally. K02–K04 in development.** See the [verified backup checkpoints](../ROADMAP.md#backup-and-recovery-checkpoints). An operator should be able to answer three questions before deleting a table. How far back can I go? Will the images open? When did we last prove it? K03 covers inline originals and an opt-in local object archive. [Try a policy for articles and their files](../docs/operations.md#protect-a-story-and-require-a-replica) or [protect an earlier branch](../docs/operations.md#hold-originals-for-a-branch). K04 covers one application example, [typed rows in standalone Studio](../docs/operations.md#recover-a-deleted-studio-row), [one SQL child](../docs/operations.md#recover-a-related-sql-row) and [a group of linked SQL rows](../docs/operations.md#recover-a-graph-of-related-rows).

The [shared parser](../schema/backup.blood) accepts this **Daily** policy. The maintenance tool requires an offline database, a private receipt directory and an encrypted destination. The operator supplies the schedule.

```json
{
  "version": 1,
  "destination": "offsite",
  "keyRef": "backup-key",
  "dailyUTC": "02:00",
  "retainDaily": 14,
  "drill": "weekly"
}
```

The [Daily example](../examples/backup/daily.json) means **Back up at 02:00 UTC, keep 14 daily copies and test a restore every week**. The [operator walkthrough](../docs/operations.md#schedule-encrypted-offline-backups) shows how to inspect the downtime, next run and copies due to expire before approving the plan.

To add an [age limit](../docs/operations.md#choose-when-daily-copies-expire), put `"retainDays": 30` in that file. Hemocortex then keeps **every copy younger than 30 days and at least the latest 14 verified copies**. The minimum count protects recovery during outages. [Litestream’s snapshot retention](https://litestream.io/reference/config/) is a useful reference for the time window. Studio and Vamp expose the Hemocortex policy. The maintenance operator owns expiry, including verification and interrupted cleanup.

The [history export policy](../docs/operations.md#schedule-encrypted-history-exports) protects a bounded journal at a fixed interval. For example, keep at least seven copies and request seven days across up to 32 numbered server windows. Use the [verified timeline](../docs/operations.md#select-a-verified-recovery-point) to see whether the available copies cover that period.

```json
{"version":1,"destination":"offsite","keyRef":"backup-key","intervalSeconds":300,"retainCopies":7,"retainSeconds":604800,"followWindows":32}
```

Use the [story policy](../examples/content/protection.json) for an embedded journal with external files and a required replica. Choose separate protected destinations and key storage. [Check the first restore](../docs/operations.md#protect-a-story-and-require-a-replica) before relying on the requested retention interval.

**Continuous** remains a proposal. Neither validator accepts this next example. It requires independent storage, measured write lag and K03 coverage of external originals.

```json
{
  "version": 1,
  "destination": "offsite",
  "keyRef": "backup-key",
  "dailyUTC": "02:00",
  "retainDaily": 30,
  "pointInTime": "7d",
  "assets": "originals",
  "drill": "weekly",
  "maxDataLoss": "5m",
  "maxRestoreTime": "30m"
}
```

The last two values are operator goals for recovery point and recovery time (RPO and RTO). Measure how far durable recovery trails acknowledged writes and how long a fresh restore takes through the first successful application checks. Show **unmeasured**, **within goal** or **missed** with the sample time and size. A daily snapshot alone cannot meet a five-minute loss target.

[Firestore scheduled backups](https://firebase.google.com/docs/firestore/backups) offer a useful model for restoring into a new database. [Supabase documents the exclusion of Storage objects](https://supabase.com/docs/guides/platform/backups). In Hemocortex, mark a database-only copy explicitly when external originals are missing. The current [private JSON export](../studio/backend/README.md#export-private-data) and schema transfer serve different purposes and cannot qualify as recovery points.

## K01 Define a policy and rehearse an offline restore

**Verified locally.** [Daily offline policy and restore drill](../docs/operations.md#schedule-encrypted-offline-backups).

**Requires** R02

**Files** In Hemocortex, `tools/maintenance/`, `engine/backup.blood`, `engine/page_backup.blood`, `docs/operations.md`, Studio and `test/`. In Vamp CLI, policy commands. In Cloud, managed scheduling.

**Completion in development builds**

- [x] Parse the Daily policy and review a closed source, physical scope, expiry candidates, aliases and approval.
- [x] [Forecast each retained copy's first eligible slot](../docs/operations.md#see-when-each-daily-copy-could-expire) in the operator and Vamp. Check [age, count, missed slots, cleanup, cancellation and full capacity](../tools/maintenance/policy_age_tests.blood). Keep projections outside the ledger.
- [x] [Review Daily expiry in Studio](../studio/backend/README.md#review-daily-expiry) without sharing an approval or the full status. [Validate consecutive slices](../schema/daily_retention_tests.blood) and [check owner access](../studio/backend/local/daily_expiry_tests.blood). [Check both browser widths](../studio/recovery_browser_tests.blood) with UTC dates and copy requirements.
- [x] [Copy the forecast from Vamp](PROGRESS.md#copy-an-expiry-forecast-to-studio) without a JSON filter. Read one snapshot with no backup aliases, check all receipt IDs in order and split 366 entries into three lines that Studio can read.
- [x] Apply, run, inspect, drill, restore and cancel through the standalone maintenance tool.
- [x] Authenticate the destination copy against a separate receipt, then restore privately and run the available application checks.
- [x] Verify the full scheduled workflow for journal v1, journal v2 and SQL pages, including failure during expiry.
- [x] Preview and download validated policy JSON in standalone Studio. Supply a local systemd timer template.
- [x] Verify Vamp CLI against the same file format and maintenance binary. [Rehearse a cancelled schedule](PROGRESS.md#restore-a-daily-copy-after-cancellation) with the original journal offline, and check that a missing key or existing target prevents restore.
- [x] [Combine a copy count with a minimum age](../docs/operations.md#choose-when-daily-copies-expire) in the Daily policy. Enforce both in Hemocortex. [Verify the exact boundary](../tools/maintenance/policy_age_tests.blood), an unavailable key, a long outage and a full receipt ledger. Preserve existing count-only schedules.
- [x] [Check retained archives before removal](../tools/maintenance/policy_archive.blood). Validate all remaining lengths and digests. Refuse an interrupted retirement list that fails the original count or age threshold. [Preview and edit both limits in Studio](../studio/backend/README.md#prepare-a-backup-policy).
- [x] Authenticate every retained Daily archive with its own key before expiry. [Remove and replace an older key](../tools/maintenance/policy_retained_keys_tests.blood) after rotation. Confirm that both journal and SQL page backups survive failed cleanup and restore the earlier content after the key returns.
- [x] [Finish interrupted expiry](../docs/operations.md#finish-interrupted-expiry) after cancellation. Bind cleanup to the latest retained ID, verify the replacement again and leave the schedule stopped.

**Hosted follow-up** Exercise a Cloud worker and an independent recovery destination before claiming managed coverage.

1. Implement one policy validator and planner in Blood. Resolve destination and key aliases outside version control. Preview next UTC runs, required downtime, estimated space, retention deletions, unsupported options and the target identity. Show every project covered by a physical database archive to its authorized operator. Reject project-only credentials for a shared journal. Reject unknown fields and impossible goals before writing.
2. Offer plan, apply, run, status and restore through the maintenance API, with proposed `vamp db backup plan` and `vamp db backup apply` wrappers. Bind approval to the plan and destination. Support non-interactive JSON, stable exit codes, cancellation, duplicate ticks and a missed-run alert. A local scheduler or Cloud worker must finish without a connected CLI.
3. Begin with exclusive offline capture during an approved maintenance window. If busy, report a missed backup. Verify journal archives by replay and SQL page archives by disposable restore and reopen. Encrypt off-host copies, authenticate the manifest against a separately trusted receipt and test retrieval with a rotated key before pruning.
4. Run the first application drill in isolation. Verify the exact restored copy before starting an app. Give the drill a new identity, invalidate old sessions and download tickets, and disable workers and outbound traffic. Record which application checks actually ran.

**Verify** Advance a test clock through two overlapping runs and a missed window. Restore both journal versions and the SQL page fixture to fresh locations. Compare receipts, indexes and app outcomes. Simulate a full destination, an unavailable key and an interrupted upload. Keep the previous verified copy.

**Stop** Never copy an open database or stop an owner implicitly. Decline continuous coverage and external asset coverage until K02 and K03 respectively pass. Never silently fall back to a weaker policy.

## K02 Archive live commits and restore to a point in time

**Requires** K01

**Files** In Hemocortex, `spec/format.md`, `engine/`, `server/`, `tools/maintenance/` and native crash and restore tests.

**Completion in development builds**

- [x] Copy a complete, bounded logical prefix with writers active on both journal versions.
- [x] Record immutable local publication segments, select a complete group by UTC time and replay to a fresh database.
- [x] Reject gaps, foreign lineages and invalid targets. Freeze coverage on clock regression, archive failure or capacity exhaustion.
- [x] Verify the [opt-in loopback server and operator commands](../docs/operations.md#recover-a-live-journal-at-a-recorded-time) end to end.
- [x] List verified recovery times and exercise saved receipts and explicit UTC selection against the same live history.
- [x] List, plan and restore local history with the development Vamp CLI. Compare exact timestamps and results with the maintenance operator.
- [x] Measure [local write latency, receipt lag and space](../bench/commits/README.md#local-archive-and-recovery-exercise) on a disposable fixture.
- [x] [Seal a complete window](../docs/operations.md#encrypt-a-recovery-window) for manual transport. Rebuild and verify it from the destination before publishing a receipt. Recover earlier points from relocated files without the source.
- [x] Seal, inspect and recover encrypted windows through Vamp CLI. Verify relocation, exact earlier points and refusal of altered receipts and keys.
- [x] [Schedule encrypted exports](../docs/operations.md#schedule-encrypted-history-exports), recheck unchanged copies, bind key rotation and prune only after replacement verification. Retry interrupted cleanup and refuse gaps or a different chain.
- [x] [Prepare, preview and download the policy in Studio](../studio/backend/README.md#prepare-a-backup-policy) with an explicit choice about external originals. Keep activation with the operator.
- [x] [Rotate a healthy embedded chain](../docs/operations.md#rotate-a-healthy-journal-archive) and select between two encrypted windows through the operator and Vamp CLI. Verify the old prefix, grouped commits, tied times and original files. Reject independent restarts and gaps.
- [x] [Time a private restore](../docs/operations.md#measure-a-restore-and-the-recorded-backlog), compare observed lag with a goal, and review the sample in Studio. Report unavailable source evidence as unmeasured.
- [x] [Include recognized search projects](../engine/history_scope_tests.blood) in backup review, including deleted, unpublished and unshared rows in a journal.
- [x] Retry only the recorded expiry after cancellation or loss of the recorder. Reject a changed replacement, changed retiring bytes and stale approval.
- [x] [Review the interval across two rotated copies](../docs/operations.md#review-retention-across-a-rotation) without changing either schedule. Verify each copy after source loss and resolve a tie on the newer side.
- [x] [Retain time as well as copies](../docs/operations.md#retain-a-period-across-journal-rotations). Support a reviewed manual handoff and bounded [numbered recording](../server/rolling_history_tests.blood). Stop at changed scope, gaps, parent replacement and approved limits.
- [x] [Retry an interrupted tick](../tools/maintenance/protection_restart_tests.blood) without losing the due slot. Guard the 64-copy limit. Report unmeasured lag while a newer window is unverified.
- [x] Configure both optional fields in Studio. [Select a verified UTC point](../docs/operations.md#select-a-verified-recovery-point) across the retained exports with the operator and Vamp CLI after losing the live directories.
- [x] [Replicate retained encrypted windows](../docs/operations.md#replicate-encrypted-backups) on demand or before primary expiry. Verify the destination, reuse matching files, preserve the due slot after a failure and finish a pending transfer after cancellation with explicit approval.
- [x] [Recover from a replica](../docs/operations.md#restore-from-a-replica) using a trusted generation, the second vault and the original keys. Verify the timeline, restore a pre-deletion revision and run an isolated drill without the primary schedule.
- [x] [Find the newest managed generation](../docs/operations.md#find-the-newest-replica-after-losing-the-primary) from an independently saved active ID with Vamp or the operator, without the primary. [Refuse a missing or withdrawn ID](../tools/maintenance/replica_head_tests.blood), a pending registry change, a clock before the verified tip or a missing latest file. Report publication age and mark acknowledgment lag unmeasured.
- [x] [Measure lag against a separate client trace](../bench/group_server/README.md#measure-replica-lag) before and after a missed replica transfer. Reopen both restores over loopback and verify IDs and values through two rotations.
- [x] [Enroll a dedicated replica](../docs/operations.md#manage-replica-retention) through the operator or Vamp CLI. Inventory up to 256 generations, [protect key aliases](../tools/maintenance/replica_key_pins_tests.blood) and preserve the scheduled slot if the registry fills.
- [x] [Retry interrupted publication and retirement](../tools/maintenance/replica_restart_tests.blood). Record intent before withdrawing the receipt, keep the manifest for audit and reject a different mount, stale approval or damaged replacement. Block retirement during recovery.
- [x] [Measure lag with eight clients](../bench/group_server/README.md#measure-lag-with-concurrent-clients) through an outage, a retry while another burst writes and a second scheduled tick. [Compare out-of-order replies](../bench/group_server/burst_lag_tests.blood), restore after primary loss and report write latency and replica file lengths.
- [x] [Repeat three outages](../bench/group_server/README.md#measure-lag-through-three-outages) on one unchanged schedule. Check each missed slot, compare older replica journals byte for byte, race each retry with eight clients and [recover 616 acknowledged rows](PROGRESS.md#repeat-replica-outages-on-one-schedule) after losing the primary. Measure the longest pause between bursts as well as write latency.
- [x] [Retire seven superseded replica generations](PROGRESS.md#repeat-replica-outages-on-one-schedule) from the timed run after checking all eight recovery points. Verify that the last generation, its three encrypted files and the original key restore every sampled journal.
- [x] [Run through five outages over six scheduled intervals](../bench/group_server/README.md#verify-a-full-five-minute-retention-interval) with the 300-second policy unchanged. [Restore the exact cutoff and latest point twice](PROGRESS.md#restore-at-the-five-minute-cutoff) after primary loss. Compare both SQL results with a separate trace of 936 inserts. Confirm the same two journals after retiring the first two replica generations.
- [x] [Keep the replica offline](../bench/group_server/README.md#keep-a-replica-offline-for-a-full-retention-period) through six failed attempts over more than 300 seconds with eight clients writing. Account for five missed intervals. [Recover the cutoff and all 776 acknowledged writes](PROGRESS.md#reconnect-after-a-prolonged-replica-outage) after catch-up and primary loss. Record exposure during the outage.
- [x] [Lose the primary before the mirror returns](../bench/group_server/README.md#lose-the-primary-while-the-mirror-is-offline). [Measure 624 missing acknowledgments](PROGRESS.md#lose-the-primary-during-disconnection) from an independent trace, recover only the eight protected inserts twice, and refuse the next nanosecond without creating a target.
- [x] [Pace eight clients across two intervals](../bench/group_server/README.md#keep-writes-paced-during-a-scheduled-export). [Measure the backlog during a concurrent export](PROGRESS.md#measure-lag-during-paced-writes), verify the next export after primary loss and recover the same journal from a second local filesystem.
- [x] [Alert on recorded lag](../docs/operations.md#monitor-protection-lag) in the operator and Vamp CLI. Use the last verified replica while a mandatory transfer is pending. [Review the sample in Studio](../studio/backend/README.md#review-protection-lag) without exposing keys. [Check missing receipts, rotation gaps, racing publications and the exact goal boundary](../tools/maintenance/protection_lag_tests.blood).
- [x] [Compare the alert with an independent trace](PROGRESS.md#check-the-alert-while-the-mirror-is-offline) before reconnect, after retry and after the final export. Keep the initial schedule when an export crosses a wall-clock second.
- [x] [Finish a rotation that races a scheduled export](../tools/maintenance/protection_boundary_tests.blood). Verify a final publication that arrived after the initial capture. Retry the same slot when the mirror disconnects during that handoff and restore the exact boundary.
- [x] [Group ready frames without delaying archive writes](../server/ready_tests.blood). Restore before and after an eight-write publication. Respect reads, the byte limit, fragment deadlines and shutdown. [Compare publication counts and reply times](PROGRESS.md#compare-ready-write-groups) across two scheduled exports with a rotation in each interval.
- [x] [Record missed burst deadlines](../bench/group_server/paced_deadline_tests.blood) and preserve monotonic [client stage timings](../bench/group_server/paced_stages.blood) outside the validated report. Exercise the tighter 113-point setting with the original per-burst deadlines.
- [x] [Recover seven publications across five windows](PROGRESS.md#recover-seven-publications-across-five-windows) with the source offline. Meet the 250 ms deadline for all 240 bursts in two 113-point runs. [Compare each restored journal](../bench/group_server/README.md#check-an-earlier-export-against-the-last-one) and refuse a missing middle or final file.
- [x] [Stage an encrypted transfer](../bench/storage_host/README.md) for recovery without the source trial. Separate sealed files, trusted receipts and key custody. [Verify both generations](PROGRESS.md#transfer-a-recovery-rehearsal), the five-minute boundary and refusal of missing, altered and out-of-range inputs on local storage.
- [x] [Sustain writes for six minutes](../bench/group_server/README.md#sustain-writes-through-the-retention-window) with five concurrent exports and a final export. [Recover all six captures and the five-minute cutoff](PROGRESS.md#recover-a-full-window-during-sustained-writes) after primary loss. Verify each journal, row and value from a second filesystem on the same host.
- [x] [Handle a recorder replacing its status during lookup](../tools/maintenance/protection_successor_tests.blood). Validate the open descriptor, reject hard links, and leave the slot due if repeated publication prevents a stable read. [Verify the replica before and after retry](PROGRESS.md#retry-an-export-during-status-replacement).
- [ ] Repeat the post-fix sustained timing trial without concurrent builds. [The first post-fix run](PROGRESS.md#retry-an-export-during-status-replacement) recovered every acknowledged write and reached the 300-second retention target. Two bursts exceeded the 250 ms budget.
- [ ] Verify independent off-host storage and repeat the [sustained trial](../bench/storage_host/README.md#verify-sustained-writes) across storage hosts under prolonged load before offering a Continuous policy. The local owner still keeps a private plaintext working archive.

1. Start with the logical journal. Have its owner pin a consistent base and stream committed bytes with bounded memory, pin duration and disk use. Preserve the full history needed for replay. The current checkpoint alone cannot seed a journal. Qualify the page format separately.
2. Record database identity, lineage, format, required capabilities, ordered publication boundaries and their UTC times durably. Resolve a time to the last complete publication at or before it. Show the chosen sequence and handle clock regressions explicitly. Existing frames alone cannot establish historical wall time or every group boundary.
3. Follow the [continuous archiving principle](https://www.postgresql.org/docs/18/continuous-archiving.html). Keep a verified base preceding the oldest target and every required log segment, key and manifest. Check continuity before advancing coverage. Bound backlog, alert on lag and start a new chain after a gap. Keep an independent immutable copy.

**Verify** Write during capture in both modes. Lose a reply from a group of fixed-width updates, then delete a row in a separate commit. Restore before and after each publication, interrupt replay and retry. Compare against an independent commit trace. Try a missing segment, foreign lineage, clock reversal and archive outage. Report actual lag, write latency and space overhead.

**Stop** Never split a published group, infer commit time from file dates or extend the advertised window across a gap. Leave the live sync protocol intact.

## K03 Include every referenced original in recovery

**Requires** K02 C02

**Files** In Hemocortex, backup manifests, the [asset catalog](13-content.md), storage adapters, retention worker and recovery fixtures.

- [x] In the [inline story exercise](../docs/operations.md#recover-a-story-after-replacing-its-cover), replace just the cover, delete the story and both originals, recover both earlier versions, and verify the PNG bytes and references. Repeat the afternoon recovery through a sealed Daily copy.
- [x] Check superseded versions, canonical documents, text, row-link projections, image placements and bytes in a private SQL drill. Host applications check access to the referenced rows.
- [x] [Recover a deleted article with a large attachment](../docs/operations.md#recover-a-story-with-external-originals) using the encrypted journal and original files, after losing the working store. Verify both cover versions, the shared inline PNG and each authorized file. Keep later attachments out of the earlier restore.
- [x] Rehearse retrieval and expiry of paired ciphertexts. Retain the earlier receipt after a missing source file and refuse altered encrypted originals.
- [x] [Measure shared versions](../tools/maintenance/history_retention_tests.blood) and additional original payload across two rotated copies. Report the encrypted file sizes separately and count duplicate content with different version IDs.
- [x] [Expire paired copies across three rotations](../tools/maintenance/timeline_originals_tests.blood). Refuse damaged retained originals, resolve the exact cutoff and recover distinct versions after removal of the working database and files.
- [x] [Recover paired originals from two replica generations](../tools/maintenance/replica_originals_tests.blood). Verify all four authorized versions after primary expiry and source loss. Refuse missing keys and damaged or missing files.
- [x] [Find paired originals through an older registered ID](../tools/maintenance/replica_head_originals_tests.blood) after removing the primary. Recover two versions at 90 seconds and four at 130 seconds without keys used only by older generations. Refuse a missing key or damaged original in the newest generation even when the older one still opens.
- [x] [Compare exact times in Studio](../studio/backend/README.md#review-replica-retention) before authorizing retirement separately. [Remove only exclusive journal and original files](../tools/maintenance/replica_retention_originals_tests.blood) after verifying the retained generations. Restore the shared and newest versions without the primary or the oldest key.
- [x] [Replay exact retirements](../engine/history_retired_tests.blood) and seal versions removed between snapshots. Select the correct files immediately before retirement and at its publication, even with [no remaining live versions](../objects/history_set_tests.blood).
- [x] [Collect an original offline](../docs/operations.md#collect-one-retired-original) only after verifying the retirement export, a rotated replacement and any required replica. Count the full owner grace period from the recorded retirement. Refuse an open writer, a failed export or a [concurrent backup reader](../tools/maintenance/original_pin_tests.blood). [Retry interrupted removal](../tools/maintenance/original_collect_fault_tests.blood) and recover both sides of retirement after losing the source.
- [x] [Try the story policy](../examples/content/protection.json) with a managed replica. Take the source, primary vault and schedule offline. [Read both attachments and the embedded images](PROGRESS.md#protect-a-story-and-require-a-replica). Report unmet retention on a new installation.
- [x] [Register multiple schedules](../tools/maintenance/original_registry_tests.blood) on the same local journal and original directory before collection. Block a partial enrollment, stale single-state approval, missing member, cancelled schedule, failed capture or damaged required mirror. Verify each replacement against [the same locked journal](../engine/recovery_pin.blood).
- [x] [Collect across 2–16 schedules](../docs/operations.md#collect-an-original-across-schedules) with one reviewed receipt. [Recover both versions from both schedules after source loss](../tools/maintenance/original_group_tests.blood), [interrupt removal and retry](../tools/maintenance/original_group_fault_tests.blood) and prevent a changed receipt location from allowing a second deletion.
- [x] [Review every protecting schedule in Studio](../studio/backend/README.md#review-a-retired-original) without sending an approval or group file. [Check the desktop and mobile views](../studio/original_browser_tests.blood). Verify the original bytes at the 16-schedule limit and [record the results](PROGRESS.md#collect-an-original-across-schedules).
- [x] [Hold shared originals for a local branch](../docs/operations.md#hold-originals-for-a-branch). Restore an explicit publication from verified encrypted history. [Inventory its SQL catalog](../objects/branch_tests.blood), check the selected live files and retain the exact project and upload IDs through schedule handoff, restart and cancellation.
- [x] [Release one named hold after review](../tools/maintenance/branch_tests.blood). Refuse a stale release on a reused name, a changed ledger, a broken export or a [concurrent collection](../tools/maintenance/branch_race_tests.blood). [Retry interrupted writes](../tools/maintenance/branch_fault_tests.blood). Recover both editions after a [16-branch rehearsal](PROGRESS.md#hold-originals-for-a-branch).
- [x] [Retire a cancelled schedule](../docs/operations.md#retire-a-cancelled-schedule) after checking every survivor and the successor’s [exact publication history](../tools/maintenance/schedule_coverage.blood). Preserve backups, enforce replica requirements, reject unresolved holds and retain prior collection IDs with the store.
- [x] [Interrupt and retry retirement](../tools/maintenance/schedule_fault_tests.blood). Reuse a registration slot at the 16-member limit and [recover both attachments from the surviving replica](PROGRESS.md#retire-a-cancelled-schedule) with all primary schedules offline.
- [x] [Measure allocation](../docs/operations.md#measure-file-allocation-before-removal) for a live retired file and exclusive and shared replica files. Check open descriptor identity and [compare with local free-space readings](PROGRESS.md#measure-file-allocation-before-removal) after approved collection.
- [x] Compare allocated bytes and file lengths in [Studio](../studio/backend/README.md#review-replica-retention) on desktop and phone. Keep exact integer counts and [reject mixed previews and private plans](../studio/backend/local/space_preview_tests.blood).
- [x] [Rehearse replica expiry with a Btrfs reflink](PROGRESS.md#expire-a-replica-with-a-reflink). Check the surviving clone's extent allocation and digest. Restore two exact publications after retirement with the primary offline.
- [x] [Expire a managed local hold](../docs/operations.md#expire-a-managed-branch-hold). Verify the exact historical journal, original versions and current owner on reads. [Drain readers](../tools/maintenance/branch_lease_tests.blood) before releasing the hold, [resume interrupted cleanup](../tools/maintenance/branch_scratch_tests.blood) and [recover both original files](PROGRESS.md#expire-a-managed-branch-hold) after source loss.
- [ ] Verify independent storage, teardown of hosted branches and actual volume space reclaimed with snapshots. Local collection requires a closed writer. Requires C02 and independent K02 storage.

1. At each covered publication, track the exact original versions reachable from retained rows, drafts, revisions and branches. Include objects created and removed between daily snapshots. Pin versions against cleanup before the live reference can disappear.
2. Copy missing originals to independent storage and verify their lengths and digests. Seal references and database positions together. Inline blobs travel with the database. Record recipes for reproducible derivatives and include irreplaceable variants as originals.
3. Preview the effect of expiring each backup. Keep every dependency of retained points and active drills, including keys and incremental bases. Release pins only after a verified replacement or approved expiry. Show bytes shared and bytes actually reclaimable.

**Verify** Use one cover twice, replace it at noon and delete both uses by evening. Remove the live object store from the exercise. Restore morning and afternoon into empty stores and compare original bytes, placements and access decisions. Race garbage collection with capture and with a failed copy.

**Stop** A missing, corrupt or inaccessible original blocks a complete restore. Report the affected interval. A thumbnail, URL or matching filename cannot substitute for the original.

## K04 Recover a single story without rolling back the project

**Requires** K03 C04 L03 P04

**Files** In Hemocortex, maintenance restore planner, Studio recovery view and `test/`. In Cloud, isolated recovery targets, approvals and audit records.

- [x] Demonstrate [one application-owned repair](../docs/operations.md#recover-one-story-in-the-example-app) on a working copy. Review one deleted story, remap its retired asset ID, preserve a newer linked row, refuse changed inputs and replay a committed approval.
- [x] [Repair a story with an external download](../docs/operations.md#repair-the-article-with-a-download) when both stores retain the file. Verify the exact version, refuse missing bytes, relink in the repair transaction and leave historical jobs behind.
- [x] [Review the example selection in Studio](../studio/backend/README.md#preview-a-story-repair). Compare the preview with the working copy's plan, recheck the owner role and keep a former reader denied after recovery.
- [x] [Recover a retired download](../docs/operations.md#repair-a-story-after-the-download-was-retired) from its earlier encrypted publication into an empty working store. Preview a fresh file ID, version and quota cost. Recheck current permissions, copy the selected bytes, remap the image references and preserve the linked row's newer edit.
- [x] [Resume after process exit](../examples/story_restart_tests.blood) at file sync, journal sync and marker sync. [Reject a changed selection, destination, role or linked revision](../examples/story_conflict_tests.blood). [Roll back the story and file publication](../examples/story_intent_tests.blood) if the event cannot be queued.
- [x] [Queue one new event](../examples/recovery_event_tests.blood) with the recovered edit. Keep workers disabled. After explicit approval in a local test, retry a lost acknowledgment against a deduplicating receiver and observe one effect. Refuse delivery after permission or revision changes. [Repeat the private drill after a backup key rotation](../docs/operations.md#repeat-the-repair-after-key-rotation).
- [x] [Back up the repaired copy](../docs/operations.md#protect-the-repaired-copy) under a new recorder. Restore its exact journal and only the new original with the previous schedule offline. Recheck the reader, Portable Text links, paused queue and committed receipt.
- [x] [Recover both ordered galleries](../docs/operations.md#recover-an-ordered-gallery) with an inline image, a cover and a retired download. [Compare each restored use and its bytes](../examples/gallery_story_tests.blood), review the new IDs in Studio and preserve per-use keys, captions, alt text, crops and focus. Repeat after rotation, process exit and a second backup.
- [x] [Publish changed fields and the file link together](../examples/gallery_conflict_tests.blood). Reject an older snapshot with mismatched editions and refuse an approval after a change to a use, extra original or working copy. Roll back the entire gallery on event failure and deliver one effect on retry.
- [x] [Reuse the old version of a shared original](../docs/operations.md#preserve-a-newer-cover-on-another-story). Verify the old bytes and the current cover, preserve the newer title and image on the linked row and [reject a stale or unauthorized review](../examples/shared_conflict_tests.blood).
- [x] [Prepare a private journal copy with current access](../docs/operations.md#prepare-a-copy-with-current-access) through the operator or Vamp CLI. Bind approval to the backup, decision and new destination. Check external originals, cancel incomplete uploads and [refuse reuse after interrupted publication](../tools/maintenance/recovery_originals_tests.blood).
- [x] [Reset standalone Studio access](../studio/backend/local/recovery_access_tests.blood) across the restored catalog. Remove client registrations, pending sign-ins, tickets, sessions and file links. Pause cleanup, file functions and request recording. Confirm a new sign-in can retrieve the original private file.
- [x] [Reconcile embedded roles and shares](../engine/recover_access_tests.blood) from an external authority. Refuse a stale epoch, verify the entire replacement after reopening and keep a former reader denied through another backup and restore.
- [x] [Preview access changes in Studio](../studio/backend/README.md#preview-access-changes). Export only the rehearsal counts, sequence numbers, checks and a distinct review ID. Reject private plans, keep approval on the operator host and [exercise both layouts](../studio/access_browser_tests.blood).
- [x] [Verify that two logical backups share history](../engine/backup_ancestor.blood). Require a strict byte prefix through a committed publication, even if two divergent histories end with identical rows. [Reject](../engine/backup_ancestor_tests.blood) changed, damaged or busy archives.
- [x] [Select a deleted row in a user-defined Studio table](../docs/operations.md#recover-a-deleted-studio-row). Rehearse against a current backup, show the new ID and API visibility, retain typed cells and a neighboring edit, then record the audit and feed change in one transaction. [Reopen and test two readers](../studio/backend/local/recovery_row_tests.blood).
- [x] [Reconcile an interrupted row publication](../tools/maintenance/recovery_row_tests.blood). Bind approval to both archives, the exact output and a fresh destination. Return the saved result only for a matching copy and leave partial or changed targets alone.
- [x] [Compare two Studio backups by table](../docs/operations.md#find-deleted-studio-rows). Find missing IDs and revisions, match duplicate titles privately, count changes to hidden fields and [explain blocked rows](../tools/maintenance/recovery_compare_tests.blood) without displaying values.
- [x] [Select a candidate in Studio](../studio/backend/README.md#find-deleted-rows) and use its comparison ID in Vamp or the operator. [Refuse a changed journal](../studio/backend/local/recovery_row_tests.blood) before planning. Confirm the recovered selection on a new backup while the other match stays eligible.
- [x] [Recover one deleted SQL child](../docs/operations.md#recover-a-related-sql-row) with a required parent in the same project and owner scope. Verify the current membership and field grants, preserve the parent’s newer revision and [roll back the child on receipt conflict](../engine/related_row_tests.blood).
- [x] [Preview the dependency and access changes](../studio/backend/README.md#preview-access-changes) in Studio without revealing grants or data. [Bind the plan](../tools/maintenance/recovery_related_tests.blood) to both archives, destination, authority and selection. Verify exact retries and a second recovery from a repaired backup.
- [x] [Recover multiple SQL dependencies](../docs/operations.md#recover-a-graph-of-related-rows), including explicitly selected missing parents and incoming children. [Verify the graph](../engine/recovery_graph_tests.blood), remap links in one transaction and preserve newer retained rows. [Block retired ID reuse](../engine/recovery_identity_tests.blood) across single-child and group repairs.
- [x] [Rehearse and retry the selected group](../tools/maintenance/recovery_graph_tests.blood) from two backups after source loss. Recheck grants and receipt totals, keep workers stopped, reject a preview as approval and distinguish a partial publication from a lost reply.
- [x] [Review linked rows in Studio](../studio/backend/README.md#preview-access-changes). Verify repeated references, preserve exact row IDs and [reject inconsistent table layouts](../schema/graph_preview_tests.blood) without exposing the private plan.
- [x] [Discover incoming links](../docs/operations.md#find-incoming-links-before-selecting-rows) in up to 15 explicitly granted child tables. [Return at most 64 complete matches](../engine/recovery_incoming_tests.blood) in owner scope, with earlier and current revisions. [Verify that discovery never selects children](../tools/maintenance/recovery_incoming_tests.blood) or authorizes repair.
- [x] [Find every direct parent](../docs/operations.md#find-the-parents-a-row-needs) of an earlier row with the operator and Vamp. [Verify up to 16 links](../engine/recovery_outgoing_tests.blood) in declaration order across 15 explicitly granted tables. [Reject partial grants, reversed backups and withdrawn access](../tools/maintenance/recovery_outgoing_tests.blood). Check current ID presence without auto-selecting a row.
- [x] [Recover a story by language and slug](../docs/operations.md#recover-a-story-by-language-and-slug). Keep a unique integer ID in either scope order. Follow required owner-scoped keys of up to four text or integer fields. [Check grants before lookups](../engine/recovery_keys_tests.blood), reject reassigned keys and [recheck the prepared copy](../tools/maintenance/recovery_keys_tests.blood).
- [x] [Select a primary key directly](../docs/operations.md#recover-rows-without-integer-ids) without a scoped integer ID. Recover one row or a connected group, rewrite references and [check overlapping keys](../engine/graph_key_overlap_tests.blood). Preserve unchanged dependencies. Commit new key and ID receipts together and reject retired addresses.
- [x] [Review key widths and decisions](../schema/graph_key_preview_tests.blood) without sharing the private values. [Bind approval to the selection](../tools/maintenance/recovery_primary_tests.blood), restore the prepared copy and check current and withdrawn access.
- [x] [Discover both ends of a link without integer IDs](../docs/operations.md#discover-links-without-integer-ids). Check every current grant before lookup. [Follow mixed and interleaved keys](../engine/discovery_key_tests.blood), group repeated links and enforce the 64-match bound after owner filtering.
- [x] [Export the exact earlier keys privately](../tools/maintenance/recovery_search_key_tests.blood). Compare numbered results through Vamp and the operator, verify permissions and refuse reuse of a directory after a failed sync. [Restore one selected comment](PROGRESS.md#find-a-deleted-story-through-its-comment) without copying its sibling.
- [x] [Recover binary and Boolean primary keys](../docs/operations.md#binary-and-boolean-keys). Preserve leading zero bytes and false values. [Check private discovery and overlapping foreign keys](../tools/maintenance/recovery_typed_key_tests.blood) through a second backup and test revoked access. Preserve [existing receipt encodings](../engine/graph_key_types_tests.blood).
- [ ] Expand supported access policies and key layouts. Reconcile hosted credentials and external signed URLs. Verify hosted recovery, cutover and rollback separately.

1. Run scheduled drills in a fresh isolated target with new credentials, stale sessions and download tickets invalidated, jobs paused and outbound delivery disabled. Verify the catalog, constraints, policies, original bytes and app reads before allowing review.
2. Offer **Recover selection** from a row or timeline. Show the selected revision, related records, missing dependencies, new and conflicting IDs and changes since capture. Reauthorize against current permissions. Apply an approved repair with version checks and an idempotency key in one transaction after staging the bytes.
3. Keep full cutover separate. Fence writers, preserve both copies, reconcile newer and uncertain requests against receipts, then switch explicitly. Start a new lineage, invalidate old cursors and record the rollback procedure and measured recovery time.

**Verify** Delete story 7, edit story 8, then restore only 7 with its prior cover, gallery, file and inline references. Confirm 8 stays edited, revoked readers stay denied and historical jobs stay paused. Retry the repair and observe one effect at a deduplicating receiver. Race a new edit with approval. Repeat a drill after a key rotation and on an isolated hosted target before advertising managed recovery.

**Stop** No in-place restore over live files. Abort on stale review, unresolved later writes, policy drift or missing dependencies. Record failures and missed goals alongside successful drills.
