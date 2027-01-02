# Back up and recover a Hemocortex database

Use these exercises with disposable local data on Linux. **Stop every writer before offline capture. Restore into a new directory. Keep the original until the restored application has passed its own checks.** The maintenance commands are available from this source tree after the 0.0.1 preview. The published 0.0.1 binary archive predates them.

[Access after restore](#prepare-a-copy-with-current-access) · [Find deleted rows](#find-deleted-studio-rows) · [Recover one row](#recover-a-deleted-studio-row) · [Related SQL rows](#recover-a-related-sql-row) · [SQL recovery groups](#recover-a-graph-of-related-rows) · [Daily policies](#schedule-encrypted-offline-backups) · [Daily expiry](#choose-when-daily-copies-expire) · [Story policy with a replica](#protect-a-story-and-require-a-replica) · [Live journal history](#recover-a-live-journal-at-a-recorded-time) · [Rolling retention](#retain-a-period-across-journal-rotations) · [Backup replicas](#replicate-encrypted-backups) · [Storage allocation](#measure-file-allocation-before-removal) · [Shared originals](#collect-an-original-across-schedules) · [Schedule retirement](#retire-a-cancelled-schedule) · [Branch holds](#hold-originals-for-a-branch) · [Timed previews](#expire-a-managed-branch-hold) · [Story repair](#recover-one-story-in-the-example-app) · [Retired downloads](#repair-a-story-after-the-download-was-retired) · [Worker activity](#inspect-jobs-without-starting-a-worker) · [App restore results](../bench/journeys/RESTORE.md) · [Disk exhaustion and capacity](pressure.md) · [Evidence](operations-evidence/) · [Format](../spec/format.md)

| What to protect | Start with | What to verify |
| --- | --- | --- |
| A closed database | [One backup](#try-one-backup) or a [Daily schedule](#schedule-encrypted-offline-backups) | Reopen in a separate directory. External files need their own coverage. |
| Writes between exports | [Live history](#recover-a-live-journal-at-a-recorded-time) and [scheduled encryption](#schedule-encrypted-history-exports) | Read the verified interval and select a publication before the loss. |
| Loss of the primary | [Find a managed replica](#find-the-newest-replica-after-losing-the-primary) or [restore a known generation](#restore-from-a-replica) | Compare the last verified write with independent acknowledgments. A retention period cannot protect writes that never reached the replica. |
| An article and its files | [Story policy with a replica](#protect-a-story-and-require-a-replica) | Read both versions with the source unavailable and compare the actual bytes. |
| One deleted item | [Row recovery](#recover-a-deleted-studio-row) or [story repair](#recover-one-story-in-the-example-app) | Preserve later edits and check current permissions before cutover. |

## Try one backup

Use Blood 0.0.30 with native compilation. Run from the checkout root on a trusted filesystem with working file and directory sync. Keep the shell variables for the following exercises. No external services are required.

```sh
set -eu
mkdir -p tmp
work=$(mktemp -d "$PWD/tmp/recovery-XXXXXXXX")
maint="$work/hc_maintain"
example="$work/hc_example"
server="$work/hc_server"
blood build hc_maintain_cli.main --frozen --release -o "$maint"
blood build hc_example.main --frozen --release -o "$example"
blood build hc_server_cli.main --frozen --release -o "$server"
"$example" "$work/live.hcx" init
"$example" "$work/live.hcx" reply
"$maint" backup "$work/live.hcx" "$work/snapshot" > "$work/capture.json"
"$maint" verify "$work/snapshot" > "$work/verified.json"
cmp "$work/capture.json" "$work/verified.json"
"$maint" restore "$work/snapshot" "$work/recovered" > "$work/restore.json"
cmp "$work/capture.json" "$work/restore.json"
"$example" "$work/recovered/database.hcx" read
"$example" "$work/recovered/database.hcx" reply
"$example" "$work/live.hcx" read
```

All three final invocations must show `likes=2 matches=1`. Each releases ownership when it exits. To try server ownership, run `"$server" "$work/recovered/database.hcx" 0`. A successful open prints `READY` and a loopback port. Stop the process before reopening locally. For full HTTP checks, use the [three application fixtures](../bench/journeys/RESTORE.md#replay).

The tool prints a canonical JSON receipt for each successful journal command. Record the receipt and application request IDs separately. An exit code of 2 indicates usage or a rejected path. Other failures return 1. Never promote a partial attempt, even if some files exist. Preserve it for inspection and use a fresh destination for another attempt.

## Prepare a copy with current access

An exact restore returns the permissions and session records saved at capture. Use `recovery plan` and `recovery apply` to build a separate copy for application checks. The operator supports [standalone Studio](#reset-standalone-studio-access) and [embedded journal apps](#restore-current-memberships-and-shares). Both modes cover **all projects** in a logical journal backup. The page store and custom authentication tables need their own application procedures.

Start with the binaries from [Try one backup](#try-one-backup). Check that `"$maint" recovery --version` reports `recovery_access=1`. Use a trusted backup and compare the review's `archive` with a separately saved capture receipt. If you started with encrypted history, [recover the selected time](#schedule-encrypted-history-exports) into isolation first, then run `"$maint" backup` on its closed `database.hcx`. Retain its matching `objects/` directory separately when applicable.

With the development Vamp CLI, set `VAMP_HC_MAINTAIN` to the absolute path of the trusted operator. Use `vamp db recovery plan` and `vamp db recovery apply` with the same arguments as below. Add `--json` to read the result under `.data.recovery`. Keep any output containing the approval private.

- Use stable private directories on a trusted local filesystem. Keep the target absent. Allow space in its parent for a plaintext copy of the journal, its updates and any published files. Stop other writers and do not change the inputs during either command.
- A plan rehearses the changes on a disposable copy, reopens it and checks the result. Inspect the reported counts, epoch or Studio settings, original files and checks. Keep the plan private. A matching approval detects drift. The operator must still be authorized to make the change.
- Apply repeats the rehearsal and requires the same archive, access decision, optional originals directory and target. It publishes the originals and journal before the commit marker. Only a successful `prepared` result qualifies for application checks. On interruption, isolate any partial result, preserve the source and plan again under a new name. A stopped process may leave private `work-*` scratch in the parent.
- No command starts the application, runs saved jobs, contacts an identity service or switches traffic. Keep the prepared database private. Historical journal entries, including expired credentials and private content, can remain on disk. This procedure revokes access at the application layer. It does not erase historical bytes.

### Preview access changes in Studio

After either plan below, save its plain JSON output in a new owner-only file. The operator reads at most 8 KiB and checks the plan against its approval. A completed receipt cannot be used. For a plan from `vamp db recovery plan --json`, extract just `.data.recovery`, preserving field order and exact integers. Plain command output is already in the right format.

```sh
umask 077
"$maint" recovery --preview-version
"$maint" recovery preview "$work/access-plan.json" > "$work/access-preview.json"
```

Expect `recovery_access_preview=1`. For the Studio exercise use `studio-plan.json` in place of `access-plan.json`. The development CLI accepts `vamp db recovery preview PLAN_FILE`. Paste **only the preview** into [Preview access changes](../studio/backend/README.md#preview-access-changes). It omits paths, credentials, approval, individual grants, and the digests of the backup and access decisions.

Compare the displayed review ID, sequences and counts with a fresh preview of the trusted plan. If they differ, stop and review again. Preview reads the saved rehearsal without consulting the archive or current authority. Review the actual identities on the host. The ID cannot approve publication. Apply still repeats the rehearsal with the original inputs.

### Reset standalone Studio access

Use a backup of the [standalone backend](../studio/backend/README.md), with its current local catalog through migration 030. The tool checks the migration ledger, column and foreign key definitions, project ownership and inline files. A different schema requires a matching operator build.

```sh
umask 077
"$maint" recovery plan "$work/studio-backup" "$work/studio-check" studio > "$work/studio-plan.json"
jq '{archive,studio,checks}' "$work/studio-plan.json"
```

Review every project, including staging. The plan counts existing accounts, rows, receipts and files to retain. It also counts the client registrations, login requests, sessions and file links to remove. Cleanup schedules, file functions and diagnostic recording windows will stop. The command preserves historical results.

```sh
approval=$(jq -er .approval "$work/studio-plan.json")
"$maint" recovery apply "$work/studio-backup" "$work/studio-check" studio "$approval"
```

The output database is `$work/studio-check/database.hcx`. Use an isolated origin and a fresh Studio owner session. Recheck table policies and account ownership against current decisions before registering any clients. Register only approved origins and require new sign-ins. Client numbers allocated after the capture are unknown to the restored counter. Verify an old download link fails and a newly authorized user can read the expected private file. Decide separately which automations may resume.

### Find deleted Studio rows

Compare two [logical backups](#try-one-backup) of a standalone Studio database when you know the table but have lost the row ID. Verify both receipts on the trusted host. The earlier journal must be a strict prefix of the current journal. Keep the backups in separate private directories. The operator restores each in turn to temporary storage under the current backup’s parent. That parent must be private, writable and have room for the larger journal.

Use the project ID and the earlier table name or numeric table ID. The [example below](#recover-a-deleted-studio-row) uses project 2 and the table `soundings`.

```sh
umask 077
"$maint" recovery --list-version
"$maint" recovery row-list "$work/earlier" "$work/current" 2 soundings > "$work/comparison.json"
jq '{earlier_sequence,sequence,table,earlier_rows,current_rows,added,changed,deleted,entries}' "$work/comparison.json"
```

Expect `recovery_row_list=1`. You can also use `vamp db recovery row-list` with the same arguments. Review the plain JSON in [Find deleted rows](../studio/backend/README.md#find-deleted-rows). Each entry shows an earlier ID and revision, whether an app user owned it, counts of stored and enabled optional fields, and the first reason it cannot be recovered. The report omits titles, bodies, values, user identities and paths. Keep the IDs and counts private.

| Status | How to proceed |
| --- | --- |
| `candidate` | Check the ID, revision, current permissions and visibility before planning. |
| `schema_changed` | Review changes to the table definition, feed or policy. Recovery requires matching definitions. |
| `already_recovered` | Check the earlier recovery receipt before taking any further action. |
| `owner_changed` | The original app account is missing or its identity changed. Stop and review ownership. |
| `table_full` | The destination already has 100 rows. Review capacity before taking a new backup. |

To narrow the list, supply a private regular file outside both backups. Use an exact, case-sensitive UTF-8 title of 1–160 bytes without a trailing newline. The operator refuses blank titles, NUL bytes, links and files with group or other permissions. For real data use a private editor to keep titles out of shell history. This example uses a fictional title.

```sh
printf '%s' 'Tower' > "$work/title.txt"
"$maint" recovery row-list "$work/earlier" "$work/current" 2 1 "$work/title.txt" > "$work/matches.json"
jq '{deleted,filtered,entries}' "$work/matches.json"
```

Filtering leaves the totals for the entire table intact. An empty list with a positive deletion count means the title did not match. Equal titles produce separate entries. Check the revision and ID against a trusted [private export](../studio/backend/README.md#export-private-data) or inspect a [separate copy with reset access](#reset-standalone-studio-access) if you need to distinguish them.

The comparison ID binds both journal digests, the project and the numeric table. It stays the same across filters. It cannot authorize a write or identify a particular row. Include it as the last argument to `row-plan` to reject a changed backup, even after an unrelated edit. If it fails, verify the receipts and compare again.

### Recover a deleted Studio row

Use this when a user deleted one row and later edits to other rows must survive. Start with two verified [logical backups](#try-one-backup) of the same standalone Studio journal. The earlier one contains the row. The current one contains the deletion and the edits to keep. This operation creates a **new offline copy of the current database**, [resets access across every project](#reset-standalone-studio-access) and inserts one row with its typed optional values.

1. Stop writers. Check both backups against your trusted receipts. The [ancestry check](../engine/backup_ancestor.blood) compares every committed byte in the earlier journal with the start of the current journal. It rejects divergent copies, equal or reversed points and journal format changes. Identical bytes alone cannot prove where a backup came from.
2. [Find the deleted row](#find-deleted-studio-rows) and confirm the entry is a candidate. Use positive decimal IDs. The example selects project 2, table 1 and row 2. Keep the original backups for planning and applying the recovery.
3. Confirm that recovery is still authorized, especially for personal data. Verify the intended owner and public visibility outside the backup. Use the same private directory precautions as for access preparation. Allow space for two restored journals, the new writes and verification backups.

To try this with a fresh standalone database, make your first table `soundings` with an integer body. Add two rows. Close Studio and capture `"$maint" backup "$work/local.hcx" "$work/earlier"`, using your actual database path. Reopen the same database, delete the second row and edit the first. Close Studio and capture `"$maint" backup "$work/local.hcx" "$work/current"`. The following commands leave the edited first row in place and insert the second row as ID 3 at version 1.

```sh
umask 077
"$maint" recovery --row-version
"$maint" recovery row-list "$work/earlier" "$work/current" 2 soundings > "$work/comparison.json"
jq -e '.entries[] | select(.row == 2 and .status == "candidate")' "$work/comparison.json"
comparison=$(jq -er .comparison_id "$work/comparison.json")
"$maint" recovery row-plan "$work/earlier" "$work/current" "$work/prepared" 2 1 2 "$comparison" > "$work/row-plan.json"
"$maint" recovery row-preview "$work/row-plan.json" > "$work/row-preview.json"
jq '{earlier_sequence,sequence,prepared_sequence,change,studio,checks}' "$work/row-preview.json"
```

Expect `recovery_row=1`. The development CLI accepts the same arguments after `vamp db recovery`. Paste only `row-preview.json` into [Preview access changes](../studio/backend/README.md#preview-access-changes). Compare the earlier and current sequences, selected IDs, source version, new ID, policy, column counts, feed action and review ID against a fresh preview on the trusted host. The counts under `studio` describe the current database before the insert. A public table can expose the restored title, body and enabled fields to registered clients without a sign-in.

Both snapshots must have an active project and matching table ID, name, type, policy, feed epoch, optional columns and exposure settings. An app owner must still have the same user ID and email in that project. The old row must be absent from the current database. A full table, a changed policy, a missing user, a previous recovery of that original ID or invalid stored values blocks the operation.

After reviewing the private plan, apply with its approval. The preview ID cannot authorize a write.

```sh
approval=$(jq -er .approval "$work/row-plan.json")
"$maint" recovery row-apply "$work/earlier" "$work/current" "$work/prepared" 2 1 2 "$approval" > "$work/row-result.json"
jq '{status,change,output}' "$work/row-result.json"
"$maint" backup "$work/prepared/database.hcx" "$work/verified-row" > "$work/verified-row.json"
jq -c .output "$work/row-plan.json" | cmp - "$work/verified-row.json"
```

The row receives a fresh ID at version 1. The transaction writes the cells, an audit entry and at most one upsert in the applicable change feed. A closed table or a Studio-owned row in an owner-only table produces no API event. Hidden cells remain hidden, and missing values remain distinct from empty text. Check the new row, the neighboring edits, and allowed and denied reads in isolation. Follow the [fresh sign-in procedure](#reset-standalone-studio-access) before re-enabling clients.

If the apply reply is lost, repeat the same command with the private approval **before opening or changing the target**. A complete match returns `replayed` without inserting another row. The operator refuses a partial or changed directory. Preserve it and review again with a new destination. A later retry after editing the copy needs separate investigation.

This workflow covers one deleted row in a standalone Studio table. It keeps the current database's files and receipts. It does not reconstruct linked rows, restore retired external files, update references to the old ID or switch traffic. See the [story repair example](#recover-one-story-in-the-example-app) for an application that resolves linked assets explicitly.

### Restore current memberships and shares

Use a complete [embedded access decision](app-access.md#replace-the-complete-access-catalog) from a trusted authority outside the backup. Every omitted member and share is removed. Select an epoch higher than **any previously issued epoch**, including those issued after capture. The engine can compare only against the restored rows. Preserve the new high-water mark externally even when the lists are empty.

The following commands use the fictional afternoon copy at `$work/selected` from the [gallery exercise](#recover-an-ordered-gallery). Reader 23 still has a share at that time. The current decision leaves the reader in project 8 and withdraws the share. Replace these example decisions in any other application. Keep the file private, with no links and at most 256 KiB. Each list allows up to 1,024 entries.

```sh
umask 077
"$example" --check-story-reader "$work/selected"
printf '%s\n' '{"version":1,"epoch":17,"members":[{"project":8,"principal":12,"role":1},{"project":8,"principal":23,"role":2}],"shares":[]}' > "$work/access.json"
"$maint" backup "$work/selected/database.hcx" "$work/earlier-backup" > "$work/original.json"
"$maint" recovery plan "$work/earlier-backup" "$work/isolated" "$work/access.json" "$work/selected/objects" > "$work/access-plan.json"
jq '{archive,access,originals,cancelled_uploads,checks}' "$work/access-plan.json"
```

Expect two members, one previous share, zero new shares, epoch 17 and two published downloads. For an embedded database without an external object catalog, omit the final directory on both commands. With a catalog, the directory is required even when empty. The operator checks every published version against the restored SQL. It cancels unfinished uploads on the private copy and leaves the source alone. An outstanding [private repair reservation](#repair-a-story-after-the-download-was-retired) blocks preparation until the host resolves it.

```sh
approval=$(jq -er .approval "$work/access-plan.json")
"$maint" recovery apply "$work/earlier-backup" "$work/isolated" "$work/access.json" "$approval" "$work/selected/objects"
"$example" --read-object-story "$work/isolated"
"$example" --check-story-reader "$work/isolated" 17
"$example" --check-story-reader "$work/selected"
```

The prepared copy still has the complete story. A new session for reader 23 at epoch 17 reports `visible=false`. The unchanged earlier copy reports `visible=true`. The fictional reader command accepts an explicit epoch for this test. A real host must authenticate the user and resolve the current epoch and grants itself. Check external service sessions, download URLs, policies and worker permissions separately before considering [cutover](#upgrade-and-rollback).

### Recover a related SQL row

Use this for a deleted child such as a comment whose story still exists. The operator copies the child into an isolated version of the **current** embedded database, keeps the story at its current revision, replaces access for every project and saves a recovery receipt. The original backups stay untouched. This workflow requires the [embedded access catalog](app-access.md). For standalone Studio, use [Recover a deleted Studio row](#recover-a-deleted-studio-row).

**Check the relationship first.** Start with two [verified logical backups](#try-one-backup) of the same journal. The earlier journal must be a strict prefix of the current journal. Check both receipts against independent records. Verify that project, account and row IDs identify the same entities throughout this history. The host must never recycle those IDs. Reserve a fresh child ID with the application’s allocator before planning and keep the reservation through review and publication.

- Both tables require integer `project`, `owner`, `id` and `revision` columns. Declare a primary or unique key on `(project,owner,id)` or `(owner,project,id)`. A [different primary key](#recover-a-story-by-language-and-slug) can coexist with this unique ID. Table and column names use lowercase ASCII identifiers of up to 63 characters. The `hc_` table prefix is reserved.
- The child has exactly one required, non-cascading foreign key. For the example this is `FOREIGN KEY(project,owner,parent_id) REFERENCES stories(project,owner,id)`. No foreign key may point to the child. The parent has no outgoing foreign keys. Unique keys must include project and owner. Both tables must keep their column definitions, key order and references. Checks, defaults, identity fields and bit columns are outside this workflow.
- The original child must be gone and the reserved ID must be absent in both snapshots for that project and owner. The retained parent must exist in the same scope. Its revision can advance. A lower revision or changed values at the same revision block the repair.
- Use this only for self-contained SQL values. The operator refuses an external object catalog. Review any application-managed links, credentials, file references and delivery rules independently. See the [story example](#repair-the-article-with-a-download) for a repair that stages external bytes.

**Prepare two private inputs.** Follow the [restore precautions](#prepare-a-copy-with-current-access). Place separate owner-only files outside both backups and the destination. Use the [complete current authority](#restore-current-memberships-and-shares) as `access.json`, with a new epoch and the owner’s current project and role. An earlier read share cannot grant permission to create a row.

Create `selection.json` from trusted host configuration, up to 16 KiB. Both grants must allow reading `id` and `revision`. The child must allow creation and editing of every payload field, including the foreign key and any fields with null values. Editable fields must also be visible. Never accept a grant list from an end user. This example assumes the only payload fields in `comments` are `parent_id` and `note`.

```json
{
  "version": 1, "project": 8, "owner": 12, "role": 1, "row": 41, "replacement": 73,
  "child": {
    "role": 1, "table": "comments", "create": true,
    "visible": ["id", "revision", "parent_id", "note"],
    "editable": ["parent_id", "note"]
  },
  "parent": {"role": 1, "table": "stories", "visible": ["id", "revision"]}
}
```

**Rehearse and review.** Expect `recovery_related=1` from the operator. The development CLI also accepts the same arguments after `vamp db recovery`.

```sh
umask 077
"$maint" recovery --related-version
"$maint" recovery related-plan "$work/earlier" "$work/current" "$work/recovered" \
  "$work/access.json" "$work/selection.json" > "$work/private-related.json"
jq '{change,access,checks}' "$work/private-related.json"
"$maint" recovery related-preview "$work/private-related.json" > "$work/related-preview.json"
```

Review table names and grants privately on the trusted host. In Studio, paste **only** `related-preview.json` into [Preview access changes](../studio/backend/README.md#preview-access-changes). Check the summary and review ID against fresh operator output. In the [tested example](../roadmap/PROGRESS.md#recover-a-related-sql-row), comment 41 revision 6 becomes 73 revision 1. Story 7 advanced from revision 3 to 4 and stays at 4. The preview excludes table names, owner identity, values, grants and approval.

**Apply after authorization.** Stop if the source data, current permissions, reserved ID or dependencies have changed. Capture a fresh current backup and review again. The command can detect changed inputs but cannot observe writes outside the supplied backups.

```sh
approval=$(jq -er .approval "$work/private-related.json")
"$maint" recovery related-apply "$work/earlier" "$work/current" "$work/recovered" \
  "$work/access.json" "$work/selection.json" "$approval" > "$work/related-result.json"
jq '{status,change,output}' "$work/related-result.json"
"$maint" backup "$work/recovered/database.hcx" "$work/verified-related" > "$work/verified-related.json"
jq -c .output "$work/private-related.json" | cmp - "$work/verified-related.json"
```

Expect two additional commits. The first replaces access on the scratch copy. The second saves the child and its receipt in `hc_recovered_rows` together, creating that table on the first repair. The operator reopens and verifies the result before publishing the new directory. Check the new ID, typed values, parent and allowed and denied reads in isolation. No application traffic switches and no workers start.

After an uncertain reply, wait for all attempts to finish. Repeat the identical apply before changing the target. An exact match returns `replayed`. Keep a partial or changed copy isolated. A subsequent backup retains the receipt and blocks another recovery of the same source ID in that lineage, even with a different reserved ID. Independent copies do not share receipts. Keep the host’s approval history and protect the repaired copy before any cutover.

## Recover a graph of related rows

Use this when a deleted row depends on several other rows, or a parent and its children disappeared together. The [example](../examples/recovery_graph.blood) recovers comment 41 as 73 and story 7 as 18. Both need section 5. Keep its newer title and revision 6. The former reader must still see zero comments.

Use the [development binaries and private work directory](#try-one-backup) with absolute paths. This exercise uses two plain journal backups and a new target. Give the operator sole access while it runs.

```sh
umask 077
source_dir="$work/discussion"
target="$work/restored-discussion"
"$maint" recovery --graph-version
"$example" recover-graph "$source_dir"
"$maint" recovery --incoming-version
"$maint" recovery graph-incoming "$source_dir/earlier" "$source_dir/current" \
  "$source_dir/access.json" "$source_dir/incoming.json" > "$work/incoming-report.json"
jq '{row,revision,current_revision,matches}' "$work/incoming-report.json"
"$maint" recovery --outgoing-version
"$maint" recovery graph-outgoing "$source_dir/earlier" "$source_dir/current" \
  "$source_dir/access.json" "$source_dir/outgoing.json" > "$work/outgoing-report.json"
jq '{row,revision,current_revision,links}' "$work/outgoing-report.json"
```

The [incoming search](#find-incoming-links-before-selecting-rows) finds comment 41 at revision 4 pointing to story 7 at revision 3. Both IDs are absent in the current copy. Starting with comment 41, the [parent search](#find-the-parents-a-row-needs) also identifies section 5, which advanced from revision 2 to 6. Inspect the proposed `graph.json` before planning the recovery.

```sh
set -- "$source_dir/earlier" "$source_dir/current" "$target" \
  "$source_dir/access.json" "$source_dir/graph.json"
"$maint" recovery graph-plan "$@" > "$work/private-graph.json"
jq '{status,change,checks}' "$work/private-graph.json"
"$maint" recovery graph-preview "$work/private-graph.json" > "$work/graph-preview.json"
jq '.graph.rows' "$work/graph-preview.json"
```

Expect `recovery_graph=1` and a private plan with status `review`. Only the preview belongs in [Studio's access review](../studio/backend/README.md#preview-access-changes). It labels tables by first appearance. Parent numbers count **rows** from one in selection order. The comment's `[2,3]` points to the story and section, the story's `[3]` to the section. A repeated number means two fields reference the same parent. The preview still contains project and row IDs. Compare the result to your trusted plan before approving it.

```sh
approval=$(jq -er '.approval' "$work/private-graph.json")
"$maint" recovery graph-apply "$@" "$approval" > "$work/graph-result.json"
jq -r '.status' "$work/graph-result.json"
"$example" check-graph "$target"
"$maint" backup "$target/database.hcx" "$work/repaired-discussion" > "$work/discussion-backup.json"
jq -c '.output' "$work/private-graph.json" | cmp - "$work/discussion-backup.json"
```

The development Vamp CLI supports the same arguments after `vamp db recovery`. Use the plain plan output for `graph-preview`. With `--json`, extract `.data.recovery` first. Keep approvals private. A preview ID cannot authorize recovery.

### Find incoming links before selecting rows

The optional read-only command `graph-incoming` identifies direct child rows in the earlier backup. Use a development operator reporting `recovery_incoming=1` or `vamp db recovery graph-incoming EARLIER CURRENT ACCESS_FILE SEARCH_FILE`. The operator checks ancestry, restores both backups in private scratch alongside `CURRENT` and checks the current host's authority before returning matches. Keep that parent directory private and allow space for both restores.

Inspect the example's `incoming.json`. Supply one private file of up to 65,536 bytes with the following fields.

| Field | What to supply |
| --- | --- |
| `version`, `project`, `owner`, `role` | Version 1 and one current membership. Supply the complete access file separately. |
| `parent`, `row` | The parent table grant and its earlier row ID. |
| `children` | One to 15 distinct child grants, each with a required link to the parent. Exclude the parent table itself. |

Read grants suffice for this step. Expose IDs, revisions and foreign key fields. The result contains only IDs, revisions, counts and numeric slots. Keep it private. Each match's `child` counts entries in `children` from one. Its `links` list counts foreign keys from one in declaration order. If two fields pointed to the parent, the row appears once with both slots. A `current_revision` of zero means the ID is missing in the same scope. A positive revision means the ID exists today. The row may have changed or moved to a different parent.

An empty list covers only the supplied tables and owner. The operator refuses more than 64 matches without returning a partial list. To follow another level, search that parent separately. Discovery never selects rows, allocates IDs or issues an approval. Choose the rows you want to recover and supply their current grants in a separate selection.

### Find the parents a row needs

Start with a deleted comment when you don't know which rows it referenced. Use an operator reporting `recovery_outgoing=1`, or run `vamp db recovery graph-outgoing EARLIER CURRENT ACCESS_FILE SEARCH_FILE`. The command uses the same private scratch and current access checks as [incoming discovery](#find-incoming-links-before-selecting-rows).

Use the example's `outgoing.json` as a template. The host supplies a private file of up to 65,536 bytes with `version` 1, `project`, `owner`, `role`, a `child` table grant, its earlier `row` ID and a `parents` array. Include one grant per distinct direct parent table, up to 15 tables. Each grant must expose IDs, revisions and foreign key fields. A missing, repeated, unrelated or self-referencing table grant stops the search. Keep the host's current membership file separate.

Read `links` in foreign key declaration order. Each entry's `parent` counts **grants** from one in the search file. A row with two references to the same parent produces two entries. In this example the comment references these earlier IDs.

| Parent grant | Row | Earlier revision | Current revision | What to review |
| --- | ---: | ---: | ---: | --- |
| 1, stories | 7 | 3 | 0 | The story is missing. Check its own parents and reserve a fresh story ID before planning. |
| 2, sections | 5 | 2 | 6 | Section 5 is present. Check that the plan keeps its newer revision. |

The command follows only earlier links and reports current ID presence in the same owner scope. It does not expose field values, infer that a newer row kept its links, or authorize a repair. To inspect another level, repeat the search with that parent as the child. The [selection](#select-rows-and-links) still needs every required dependency and current grant.

### Discover links without integer IDs

Use version 2 of [incoming](#find-incoming-links-before-selecting-rows) or [outgoing](#find-the-parents-a-row-needs) search when any selected table uses a text or composite primary key without an integer ID. The same bounds, current access checks and ancestry rules apply. Keep version 1 for integer IDs alone. Check that `hc_maintain recovery --key-search-version` reports `recovery_key_search=1`.

Start with the private working directory from the [group rehearsal](#recover-a-graph-of-related-rows). The [story example](../examples/recovery_natural.blood) creates both search directions and a separate proposed repair. Use a fresh directory and leave the source closed.

```sh
umask 077
input="$work/key-search"
"$example" recover-key "$input"
set -- "$input/earlier" "$input/current" "$input/access.json"
"$maint" recovery graph-incoming "$@" "$input/incoming.json"
"$maint" recovery graph-outgoing "$@" "$input/outgoing.json"
```

Use a positive `row` for a selected integer ID. Otherwise provide a `key` array in primary key order, omitting `project` and `owner`. Expose each key field, revision and required link in the grants. The search does not need permission to edit or create a row. For example, the parent selection in `incoming.json` uses these fields.

```json
{
  "version": 2, "project": 8, "owner": 12, "role": 1,
  "parent": {"table":"stories","role":1,"visible":["revision","language","slug"]},
  "key": [{"field":"language","text":"en"},{"field":"slug","text":"tide"}],
  "children": [{"table":"comments","role":1,"visible":["revision","id","language","address"]}]
}
```

The incoming report lists comments 41 and 42, both missing. The outgoing search starts from comment 41 and finds its earlier story. A positive current revision indicates only that the exact earlier key exists today. Verify the identity privately before keeping a dependency.

| Report field | How to read it |
| --- | --- |
| `key_widths` | First the selected table, then each grant in request order. Zero means an integer ID. The incoming example returns `[2,0]` and the outgoing example returns `[0,2]`. |
| `row` | An integer ID, or zero when the report uses an entry number. |
| `entry` | A one-based position in this search's private key list. Repeated references to one parent share a number. Each search starts numbering again. |

Ordinary searches leave no files. If you need the exact values for a follow-up request, use the explicit export command with a **new directory**. Its parent must be private and have room for two temporary restores. The equivalent Vamp commands are `vamp db recovery graph-incoming-keys` and `vamp db recovery graph-outgoing-keys`.

```sh
"$maint" recovery graph-outgoing-keys "$@" "$input/outgoing.json" "$work/parent-keys" > "$work/parents.json"
jq -e --slurpfile report "$work/parents.json" \
  '.outgoing == $report[0] and .outgoing.links[0].entry == 1' "$work/parent-keys/keys.json"
jq -e --slurpfile plan "$input/graph.json" \
  '.keys[0].source == $plan[0].rows[1].key.source' "$work/parent-keys/keys.json"
```

The private `keys.json` pairs the exact `incoming` or `outgoing` report with `keys`. Each key contains its table and a typed `source` array. Keep this file on the operator host and discard it after review. Never paste it into Studio. A failed export can leave a partial private directory. Retry with a fresh path. The report and export grant no recovery authority. In the [repair](#recover-rows-without-integer-ids) select only comment 41, supply a new address and obtain separate approval.

### Select rows and links

Inspect the generated `graph.json` for a complete request. The host supplies a private, single-link file of at most 65,536 bytes, with `version` 1, `project`, `owner`, `role` and an ordered `rows` array. Each entry supplies the current trusted table `grant`, an earlier `row` ID and a `replacement`. Use the [current access file](#prepare-a-copy-with-current-access) for all projects. Never grant access from the earlier backup.

- Start with a missing row. For each missing row, reserve a fresh positive ID in that table and owner scope. The old ID must be absent from the current copy. The new ID must be absent from both copies. Restored revisions start at 1. The grant must allow creation and expose and permit editing every data field.
- Set `replacement` to zero to keep a current dependency. Its revision cannot go backwards. Equal revisions require identical data. Later revisions may change content while keeping their links. All grants must expose IDs, revisions and foreign key fields. Reuse the same grant throughout a table.
- Select every referenced parent, including parents of parents. Add incoming children explicitly. No other rows are copied. Select one connected group of 2–16 rows with no directed cycles, up to 16 references per row and 64 in total. A kept row cannot point to a missing one.
- Use the [supported SQL layout](#recover-a-related-sql-row) with zero or more required foreign keys. A link can target the parent's scoped ID or a [scoped natural key](#recover-a-story-by-language-and-slug). The operator refuses cascading links, changed layouts, hidden links or unmatched dependencies. Use the separate story workflow for external originals.

The operator verifies ancestry, reconciles access on a private copy of the newer backup, inserts parents first and rewrites links to replacement IDs. All inserts and receipts commit together. A conflict rolls back the group. The operator reopens the copy and verifies its values, receipts, permissions and backup before publication. Workers stay stopped. The [shared receipt checks](../engine/recovery_identity_tests.blood) also prevent a later repair from assigning a retired ID to another row in that scope.

### Recover a story by language and slug

Two translations can share a slug. The [edition example](../examples/recovery_keys.blood) links one comment to the English story by both ID and address. The parent declares `PRIMARY KEY(owner,project,locale,slug)` and `UNIQUE(owner,project,id)`. Repair assigns the story a new integer ID and preserves its address. The French translation keeps its later title and revision.

These [key rules](../engine/recovery_keys.blood) apply to rows identified by integer IDs in single-child repairs, groups and both directions of link discovery. For tables without an integer ID, [select the primary key directly](#recover-rows-without-integer-ids).

- Every unique key must include `project` and `owner`. Keep a unique ID in one of the two supported orders even when another key is primary. The host reserves fresh IDs and verifies continuity of identity across the two backups.
- A foreign key must map `project` to `project` and `owner` to `owner` in their declared positions. The remaining fields reference either the parent's `id` alone or one to four required integer, text, Boolean or binary columns. Exclude `revision`. Each link needs its own child payload fields. Both grants must expose every payload component of the link. Inserted rows also require edit permission for all payload fields.
- Discovery resolves an earlier address to a row ID. Reports omit the key values. A current ID alone cannot prove that the address still belongs to that row. Before committing and again after reopening, the operator verifies every link against the exact selected parent. A reassigned address blocks the repair.

Use a new private directory and the development binaries from the [group rehearsal](#recover-a-graph-of-related-rows). The example writes fictional data and a current access file. Review both grants and the two row selections before proceeding.

```sh
umask 077
input="$work/edition"
output="$work/restored-edition"
"$example" recover-edition "$input"
set -- "$input/earlier" "$input/current" "$output" "$input/access.json" "$input/graph.json"
"$maint" recovery graph-incoming "$1" "$2" "$4" "$input/incoming.json"
"$maint" recovery graph-outgoing "$1" "$2" "$4" "$input/outgoing.json"
"$maint" recovery graph-plan "$@" > "$work/edition-plan.json"
"$maint" recovery graph-preview "$work/edition-plan.json" > "$work/edition-preview.json"
jq '.graph.rows' "$work/edition-preview.json"
```

The preview should show comment 41 with parents `[2,2]`. Both foreign keys resolve to the second selection, story 7. Review the proposed replacements 73 and 18, then use the private plan for approval. The development Vamp CLI accepts the same arguments after `vamp db recovery`.

```sh
approval=$(jq -er .approval "$work/edition-plan.json")
"$maint" recovery graph-apply "$@" "$approval" > "$work/edition-result.json"
"$example" check-edition "$output"
"$maint" backup "$output/database.hcx" "$work/edition-backup" > "$work/edition-receipt.json"
jq -c .output "$work/edition-plan.json" | cmp - "$work/edition-receipt.json"
"$maint" restore "$work/edition-backup" "$work/edition-reopened"
"$example" check-edition "$work/edition-reopened"
```

Both checks should report comment 73, story 18, revision 6 of the other edition and zero comments visible to the former reader. Keep the prepared copy isolated until the application has checked its own policies and references.

After a lost reply, wait for the first operation to finish, then repeat the identical apply with the original files and target. An exact match returns `replayed`. Leave a partial or edited directory isolated. Choose a fresh target and review again. No command here changes a production connection.

### Recover rows without integer IDs

Use this workflow when a story's identity is its language and slug, or when a table uses a text ID. The [example](../examples/recovery_natural.blood) recovers a missing English story under a fresh address, changes the selected comment's link and leaves the French edition at revision 6. It works on an isolated copy. The operator must report `recovery_graph_key=1` for `recovery --graph-key-version`.

Use the binaries and private working directory from the [group rehearsal](#recover-a-graph-of-related-rows). Start with fresh paths.

```sh
umask 077
input="$work/keys"
output="$work/restored-keys"
"$example" recover-key "$input"
set -- "$input/earlier" "$input/current" "$output" "$input/access.json" "$input/graph.json"
"$maint" recovery graph-plan "$@" > "$work/key-plan.json"
"$maint" recovery graph-preview "$work/key-plan.json" > "$work/key-preview.json"
jq '.graph.rows' "$work/key-preview.json"
```

Review the private selection and current access file on the trusted host. A version 2 selection follows the [group rules](#select-rows-and-links) with 1–16 entries and at least one `key` entry. Use version 1 for groups consisting entirely of integer IDs. [Discover the earlier keys](#discover-links-without-integer-ids) or supply them directly.

```json
{
  "grant": {
    "role": 1, "table": "stories", "create": true,
    "visible": ["revision","language","slug","title"],
    "editable": ["language","slug","title"]
  },
  "key": {
    "source": [{"field":"language","text":"en"},{"field":"slug","text":"tide"}],
    "replacement": [{"field":"language","text":"en"},{"field":"slug","text":"morning-tide"}]
  }
}
```

- List components in primary key order, omitting `project` and `owner`. Both scope columns must be part of the key. Use one to four required text, integer, [Boolean or binary](#binary-and-boolean-keys) components, excluding `revision`. Use exactly one typed value per field, for example `{"field":"part","integer":2}`. Text must occupy 1–256 UTF-8 bytes without NUL. Leave numeric `row` and `replacement` absent or zero. Tables with an integer `id` must use the integer selection.
- Reserve a new key for each missing row. Expose the revision, keys and links on every grant. Restoring also requires create permission and permission to see and edit every payload field, including the key. When a child uses a parent's key in its own primary key, its proposed components must agree with the new parent.
- To keep a parent, supply `"replacement":[]` inside `key`. Without a separate stable ID the current row must match the entire earlier row, including its revision. Stop for manual review if it differs.

Only the version 5 **preview** belongs in [Studio](../studio/backend/README.md#preview-access-changes). It shows a two-field key and a restore decision. Confirm the actual addresses in the private selection. Check that comment 41 will become 73 and refer to entry 2. Approve only after review.

```sh
approval=$(jq -er .approval "$work/key-plan.json")
"$maint" recovery graph-apply "$@" "$approval"
"$example" check-key "$output"
"$maint" backup "$output/database.hcx" "$work/key-backup" > "$work/key-receipt.json"
jq -c .output "$work/key-plan.json" | cmp - "$work/key-receipt.json"
"$maint" restore "$work/key-backup" "$work/key-reopened"
"$example" check-key "$work/key-reopened"
```

Both checks use a [read-only session](app-access.md#read-owner-scoped-primary-keys). The new address must resolve to the English edition. The former reader must see neither story nor comment. The operator commits the rows and both types of receipt together. Keep `hc_recovered_keys` and `hc_recovered_rows` with the database so future repairs can reject retired identities. A failed plan or check does not authorize cutover.

### Binary and Boolean keys

For these components check `hc_maintain recovery --key-types-version` for `recovery_key_types=1`. The same v2 tuples work in discovery, private key exports and approved graph repairs. For a table with `PRIMARY KEY(project,owner,id,active)`, where `id` is `BYTEA` and `active` is `BOOLEAN`, put the following inside a private row selection alongside its grant.

```json
{
  "key": {
    "source": [{"field":"id","bytes_hex":"00ff81"},{"field":"active","boolean":false}],
    "replacement": [{"field":"id","bytes_hex":"0021ef"},{"field":"active","boolean":true}]
  }
}
```

Write each byte as two lowercase hex digits. Keep leading zeros. Supply 1–256 bytes per component. A Boolean takes a JSON `true` or `false`. The operator refuses integer substitutes, explicit nulls, mixed value tags, real numbers and Boolean domains represented by an integer check constraint. Integer IDs keep their original receipt ledger.

If a child shares these columns in its own primary key, specify both new values in the child's declared order. A mismatch stops the entire repair. The [restore test](../tools/maintenance/recovery_typed_key_tests.blood) exercises that refusal, private export, replay and a second backup. Share only the redacted preview with Studio.

## Schedule encrypted offline backups

The development build of `hc_maintain` reports `policy=1` with `--version`. It can schedule **one offline copy per UTC interval**. A scheduler you control must call `tick`. Closing the app, Studio and any database server remains the operator's responsibility. The tool never stops an owner. Continuous archiving, managed scheduling and protection of external object stores remain [roadmap work](../roadmap/10-recovery.md).

### Choose when Daily copies expire

**Hemocortex enforces expiry.** Studio writes the policy file and Vamp CLI sends it to `hc_maintain`. A system timer or managed scheduler can invoke the operator without an open CLI. Keep one authority for deletion. An independent bucket lifecycle rule can remove a protected copy before its replacement passes verification.

| Setting | Effect |
| --- | --- |
| `retainDaily` (required, 1–366) | Always keep at least this many successful copies when available. Missed days do not consume a slot. |
| `retainDays` (optional, 1–365) | Also keep every copy younger than this many full 24-hour periods, measured from capture time in UTC. Omit it for count-only expiry. |

The [one-week policy file](../examples/backup/daily-week.json) keeps at least two successful copies and every copy from the past week.

```json
{"version":1,"destination":"offsite","keyRef":"backup-key","dailyUTC":"02:00","retainDaily":2,"drill":"weekly","retainDays":7"}
```

At exactly seven days a copy can expire only if two newer successful copies will remain. The operator first retrieves, restores and checks the replacement. A missed or failed capture, cancellation or simply waiting seven days never authorizes deletion. A later success can retire several copies together.

**Keep the old keys after rotation.** Before the first removal, Hemocortex authenticates each retained archive's header with its own key and compares the full file length and digest with the trusted receipt. Budget for reading every retained file. A missing or changed key can leave a verified new copy with cleanup pending. Restore the original key at the recorded alias, check `status` and [finish interrupted expiry](#finish-interrupted-expiry). The operator checks the retained keys again even after cancellation.

Review `expires` in `plan` or `status` for the estimate at `next_run`. An early manual run or a late tick evaluates age at actual capture time. Changing either setting needs a fresh plan and approval. Keep the timer clock accurate. Repeated schedule changes can fill the 366-receipt limit. If status reports `HC_BACKUP_RETENTION_FULL`, existing backups stay protected. Check the schedule, review the limits and retry when a copy qualifies. This setting bounds the minimum age of snapshots. For recovery between captures, see [live history](#recover-a-live-journal-at-a-recorded-time).

### See when each Daily copy could expire

Read the `retention` list in `policy plan`, `apply` or `status`. One entry per retained receipt explains what keeps the copy. The forecast is read-only. A new plan uses the proposed settings, so you can compare two policies before applying either.

```sh
"$maint" policy status "$work/state" |
  jq '.retention[] | {id, newer_copies, additional_copies,
      age_floor: (.age_floor_at | if . == null then null else todateiso8601 end),
      forecast: (.projected_expiry | if . == null then null else todateiso8601 end)}'
```

For [Studio review](../studio/backend/README.md#review-daily-expiry), run the development CLI on the operator host.

```sh
vamp db backup expiry "$work/state"
```

Open **Backup policy → Review Daily expiry** and paste one line at a time. Each line contains up to 128 copies from one status read, oldest first. The view shows UTC dates and how many newer copies are still needed. Before the first successful capture there is nothing to review.

For automation, `vamp db backup expiry "$work/state" --json` returns the entire array in `.data.backup`. The full `status --json` report includes the same array in `.data.backup.retention`. Keep that report and the private approval on the operator host.

| Field | Meaning |
| --- | --- |
| `newer_copies` | Successful copies already retained after this one. |
| `additional_copies` | Further successful captures needed to meet the minimum count. Even zero does not authorize removal. |
| `age_floor_at` | Capture time plus the minimum age in UTC seconds. Null for count-only policies. |
| `projected_expiry` | First scheduled UTC second when both limits would permit expiry if every capture and verification succeeds exactly on time. |

For example, a copy made on Monday at 15:00 UTC reaches a seven-day age floor the following Monday at 15:00. With a daily run at 02:00 and a two-copy minimum, its first projected expiry is **Tuesday at 02:00 UTC**. A failed capture can postpone that date. A manual capture after the age floor can change it.

The projection is null after cancellation, while cleanup is pending, when the next slot has passed, if the clock precedes the last attempt or if the receipt limit blocks the simulated schedule. Inspect `last_result`, `pending_cleanup` and `retiring` before retrying. Cancelling clears future expiry candidates and preserves any previously authorized cleanup.

### Review the policy

Choose one policy file. This walkthrough uses the [one-week policy](../examples/backup/daily-week.json) with a two-copy minimum. For a [fourteen-copy minimum without an age floor](../examples/backup/daily.json), use `daily.json` instead. To use your own file, open **Daily backup policy** at `/local/backup` in development Studio as the owner, preview and download it, then set `policy` to its absolute path. Studio never receives your key or storage path. Close Studio before planning against its journal.

```sh
policy="$PWD/examples/backup/daily-week.json"
```

Continue the disposable exercise above with the same `work`, `maint` and `example` variables. These commands require Linux and `jq`. Keep the three locations separate. For a real rehearsal on another machine, keep an independently trusted copy of the state ledger and protect the original keys separately. Without them you cannot recover from the encrypted destination alone.

```sh
umask 077
mkdir -m 700 "$work/state" "$work/vault"
export HC_BACKUP_DEST_OFFSITE="$work/vault"
export HC_BACKUP_KEY_BACKUP_KEY="$work/backup.key"
head --bytes=32 /dev/urandom > "$HC_BACKUP_KEY_BACKUP_KEY"
"$maint" policy plan "$policy" "$work/live.hcx" "$work/state" > "$work/review.json"
jq . "$work/review.json"
```

Check the reviewed `.policy` before approval. For the one-week example, expect `retainDaily` equal to 2 and `retainDays` equal to 7. Keep the same file for apply. If you chose different aliases, set the matching environment variables above.

Use lower-case ASCII aliases up to 48 characters, starting with a letter and continuing with letters, digits or hyphens. Environment names use capitals and replace hyphens with underscores. Both values are absolute paths. The key file holds exactly 32 raw bytes and has owner-only permissions. Keep it outside the state and destination directories, away from the database and out of source control. The destination is an existing private directory on a trusted filesystem with durable sync. An operator can mount separate storage there. This example uses the same test disk for convenience.

Start with an empty private state directory. Review the source and destination fingerprints, project IDs, sequence, estimated space, next UTC run in Unix seconds and `expires` IDs. Those IDs would expire after a successful new copy. The space estimates depend on the data and cannot guarantee capacity. Both plan and apply need exclusive access to inspect the source. Planning creates no files. A physical backup covers the entire database, including all Studio projects and inline files. A project API credential cannot authorize this operation.

Project discovery covers [recognized catalogs](../engine/backup_scope.blood), including the search package's `stories`, `story_vectors` and `venues` shapes. It includes drafts, unshared venues and embeddings without active members. Journal replay includes project IDs removed from those catalogs. SQL pages show current logical rows. Custom tables may contain data for additional projects. An empty project list never means the database is empty.

### Apply and run

The development build of Vamp CLI supports all nine operator actions and the read-only `expiry` view. Set `VAMP_HC_MAINTAIN` to the absolute path of this build of `hc_maintain`. Substitute `vamp db backup` for `"$maint" policy`. Append `--json` for automation. In a CLI plan with `--json` the approval is at `.data.backup.approval`. Without this flag, `vamp db backup` prints a human-readable summary. The standalone examples below use the direct JSON format.

Only continue after reviewing the plan. For a SQL page store, substitute the store directory for the journal and append its positive numeric identity to both plan and apply. A changed policy, key, destination, project scope, source position, state or scheduled slot invalidates the approval.

```sh
approval=$(jq -er .approval "$work/review.json")
"$maint" policy apply "$policy" "$work/live.hcx" "$work/state" "$approval"
"$maint" policy run "$work/state" > "$work/run.json"
id=$(jq -er .id "$work/run.json")
"$maint" policy status "$work/state"
"$maint" policy drill "$work/state" "$id"
"$maint" policy restore "$work/state" "$id" "$work/from-policy"
```

Verify the isolated database with the appropriate application. For a story journal, [compare the story and pinned image](../examples/reader/README.md#compare-a-daily-restore). For the likes example from [Try one backup](#try-one-backup), run the following read.

```sh
"$example" "$work/from-policy/database.hcx" read
```

Expect two likes and one match. Rerunning `policy run` within the same interval should return `replayed` with the same ID. To check recovery after closing down the source, use the [Daily rehearsal results](../roadmap/PROGRESS.md#restore-a-daily-copy-after-cancellation).

A drill retrieves and authenticates the sealed file, restores privately and reopens SQL. The status includes a fresh instance ID and a list of checks. The example verifies reciprocal matches. For a recognized local Studio journal, the drill checks the catalog, removes login requests, sessions and download links in the throwaway copy, and checks inline files.

For [versioned attachments](../assets/README.md), `asset_versions` verifies every stored original, including superseded versions. With the rich catalog installed, `rich_fields` checks the canonical documents, text projections, ordered references, placement revisions and pinned images. The operator never executes host code. Use an [application read](#recover-a-story-after-replacing-its-cover) to verify that linked rows still exist and the current user can read them.

No app, dispatcher or network service starts. **Restore preserves the captured database**, including credentials stored there. Keep it isolated and [prepare a copy with current access](#prepare-a-copy-with-current-access) before connecting an app. Follow the [cutover precautions](#upgrade-and-rollback).

### Run from a scheduler

Configure an external timer to call `hc_maintain policy tick STATE` every few minutes as the filesystem operator, supplying the same alias environment. Use absolute paths. Close the owner during the chosen maintenance window. The first due tick has one hour from the daily UTC time to begin. Earlier ticks report `not_due`. A missed window or busy source is recorded and the next tick waits for the next slot. Check the exit status and alert on failures, a growing `missed` count, `overdue` or an interrupted attempt. If the timer stops completely, a separate monitor must check status.

- `run STATE` requests a capture immediately. A successful capture in the same interval is returned as `replayed`. A failed attempt can be retried manually with the database closed.
- `cancel STATE` disables future captures and preserves recovery. It cannot interrupt a running owner. Reapply a reviewed plan to resume.
- `status STATE` lists retained receipts, expiry candidates for the scheduled time, schedule and last drill. If `pending_cleanup` is positive, `retiring` lists older receipts whose files may already be gone. You can still restore by ID if their bytes remain intact. A directory lock serializes operations. An overlapping caller receives a busy error.
- `cleanup STATE LATEST_ID` can [finish interrupted expiry](#finish-interrupted-expiry) after cancellation, without scheduling another backup.
- Choose [how long to keep Daily copies](#choose-when-daily-copies-expire). Every capture must pass authenticated retrieval and restore. The first copy, a key change and the configured daily or weekly interval trigger application checks. A replacement also runs those checks whenever it would expire an older copy, even if the next weekly drill is days away. Rotate by configuring a new key alias and reviewing a fresh plan. Keep old aliases and keys while their receipts exist.
- The tool writes only sealed archives to the destination. It uses private working directories under state for plaintext. After an interruption, preserve failed attempts for investigation and protect any leftover working files. Only entries with a published trusted receipt are recoverable through this API. An interrupted expiration is retried after checking the replacement again.

Commands emit one JSON result on success. Exit 2 indicates invalid inputs or stale approval. Exit 1 indicates a busy owner, missed window, verification failure or I/O problem. Diagnostics go to standard error. The [workflow tests](../tools/maintenance/policy_flow_tests.blood) exercise a test clock, rotation, cancellation and recovery after source loss.

### Use a Linux user timer

The example [service and timer](../tools/maintenance/systemd/) run independently of Vamp CLI. For a schedule named `stories`, install the development binary at `~/.local/bin/hc_maintain`. **Plan and apply using the actual private state directory** `~/.local/state/hemocortex/stories`. Keep the source, destination and keys at persistent locations. Put the alias assignments in a private `~/.config/hemocortex/stories.env` file, one per line, without `export`. Use absolute paths without shell variables. Include paths for retained keys. Never put key bytes in this file.

After a successful manual run, these commands opt in to the timer for the current account.

```sh
install -Dm644 -t "$HOME/.config/systemd/user" tools/maintenance/systemd/hemocortex-backup@.*
systemctl --user daemon-reload
systemctl --user enable --now hemocortex-backup@stories.timer
systemctl --user list-timers hemocortex-backup@stories.timer
journalctl --user -u hemocortex-backup@stories.service
```

The user service manager must remain running for unattended checks. A delayed tick can report a missed window. The timer does not close the database. Use `systemctl --user disable --now hemocortex-backup@stories.timer` to stop future checks, and `policy cancel` to disable captures in the ledger.

## Recover a live journal at a recorded time

**Experimental and local.** In this mode the journal owner records a full base and a segment for each later publication. It can restore earlier records while the owner continues to serve requests. History contains **plaintext**. Keep the archive and trusted status in separate, private locations with stable paths. This mode is for testing with fictional data. It has no automatic retention, encryption, remote storage or page-store support. The Daily policy cannot turn it on.

Use the three development binaries from [Try one backup](#try-one-backup). Start a separate loopback server in one terminal. The last two arguments set a 16 MiB archive budget and request a temporary port. The archive and receipt directories must be new. Keep this server running for the exercise.

```sh
umask 077
"$server" --history "$work/demo.hcx" "$work/history" "$work/receipts" 16777216 0
```

In another terminal, set `work` to the same exercise directory and `port` to the number printed after `127.0.0.1` on the READY line. Make a copy of the first receipt before sending the reply. Use the exact nanosecond value from the JSON. A tool that rounds it to a floating-point number can select a different publication.

```sh
set -eu
umask 077
example="$work/hc_example"
maint="$work/hc_maintain"
status="$work/receipts/status.json"
"$example" --server "$port" init
cp "$status" "$work/before-reply.json"
"$example" --server "$port" reply
cp "$status" "$work/after-reply.json"
cat "$work/after-reply.json"
"$maint" history list "$work/history" "$work/after-reply.json"
"$maint" history plan "$work/history" "$work/before-reply.json" latest
"$maint" history restore "$work/history" "$work/before-reply.json" latest "$work/before"
"$maint" history restore "$work/history" "$work/after-reply.json" latest "$work/after"
"$example" "$work/before/database.hcx" read
"$example" "$work/after/database.hcx" read
```

Expect one like and no match before the reply, then two likes and one match. To select an earlier time using the newer receipt, replace `latest` with the integer `receipt.utc_ns` from the earlier file. Review the selected sequence, time and lineage before restoring. Use the same saved status file for both commands. A moving status file can advance between commands.

The development Vamp CLI can run these three commands against local plaintext history. Select a compatible maintenance binary explicitly. Normal output preserves the operator's JSON, including integer nanoseconds.

```sh
export VAMP_HC_MAINTAIN="$maint"
vamp db history list "$work/history" "$work/after-reply.json"
vamp db history plan "$work/history" "$work/after-reply.json" latest
vamp db history restore "$work/history" "$work/after-reply.json" latest "$work/vamp-recovered"
```

Inspect `gap` on every status update and alert on server diagnostics. **Latest means the newest recorded position in that trusted file.** A gap means later writes may already be committed outside recovery coverage. Never retry a write solely because an archive failed. Reconcile with the live owner and use new archive and receipt directories on restart. Keep earlier receipts independently. Do not reconstruct one from an untrusted listing.

The [history format](../spec/format.md#optional-local-publication-history) allows up to 4,096 recorded positions per chain including the base. Budget for the logical files, filesystem overhead, a second WAL and a temporary restore checkpoint. A failed attempt can leave partial files. Keep these private and retry in a new directory. Every archived write incurs extra local syncs. No production latency or replication guarantee has been established.

## Recover a story after replacing its cover

The [story example](../examples/story.blood) creates a fictional project. One PNG serves as both a cover and an inline image in a paragraph with a link to another row. The replacement changes just the cover. Deletion detaches both uses and removes both versions from the live catalog.

Start another [history server](#recover-a-live-journal-at-a-recorded-time) with fresh paths in a private exercise directory. Use the development binaries built above.

```sh
umask 077
"$server" --history "$work/story.hcx" "$work/editions" "$work/status" 16777216 0
```

In the second terminal, set `work` to that directory and `port` to the new loopback port. Use only this disposable fixture. The delete command changes the live example.

```sh
set -eu
umask 077
example="$work/hc_example"
maint="$work/hc_maintain"
status="$work/status/status.json"
"$example" --server "$port" story-init
cp "$status" "$work/morning.json"
"$example" --server "$port" story-replace
cp "$status" "$work/afternoon.json"
"$example" --server "$port" story-delete
cp "$status" "$work/final.json"
"$maint" history list "$work/editions" "$work/final.json"
for part in morning afternoon; do
  "$maint" history plan "$work/editions" "$work/$part.json" latest
  "$maint" history restore "$work/editions" "$work/$part.json" latest "$work/$part"
  "$example" "$work/$part/database.hcx" story-read
done
```

The morning read should print `revision=3 cover_version=1 inline_version=1 row_link=4`. The afternoon read should print `revision=4 cover_version=2 inline_version=1 row_link=4`. Each read compares the actual PNG bytes, alt text, body text and link target on one snapshot. You can also use the final receipt with the exact earlier UTC nanoseconds. The live story stays deleted. Each restore produces a separate database containing the entire project.

For an encrypted offline drill, use the closed afternoon copy as the source in [the Daily exercise](#schedule-encrypted-offline-backups), with fresh state and destination directories. Look for both `asset_versions` and `rich_fields` in the first run. Execute `story-read` on the restored journal. This exercise covers inline originals only.

## Encrypt a recovery window

Use this manual export to keep all verified publications through one trusted status file. Later commits require a new export. The live server continues to write **plaintext** history. Maintain the local archive budget and monitor gaps separately. The [scheduled exporter](#schedule-encrypted-history-exports) leaves manual copies alone.

Start with the story exercise and the aliases from [the Daily example](#schedule-encrypted-offline-backups). The last two arguments to `seal` name the destination and key aliases. Use a separate private state directory. It will hold the trusted receipts and temporary plaintext during verification. Keep it outside both the archive and the encrypted destination. Allow room for the bundle, a reconstructed archive and a restored database with a verification checkpoint.

```sh
umask 077
state="$work/window-receipts"
mkdir -m 700 "$state"
"$maint" history seal "$work/editions" "$work/final.json" "$state" offsite backup-key > "$work/window.json"
id=$(jq -er .id "$work/window.json")
"$maint" history inspect "$state" "$id"
```

Each export has its own ID. The tool reads the encrypted file back, checks the chain, restores the last recorded position and runs SQL drill checks before issuing the receipt. A nonempty `gap` means that commits after the last recorded position may be missing. Inspect the listed times before selecting one. Preserve the exact integer nanoseconds.

To recover after losing the machine, obtain three items through their respective trusted channels.

| Item | Where it belongs |
| --- | --- |
| `hc-history-ID.json` from the original state directory | A new private state directory. Keep this receipt independent of the encrypted file. |
| `hc-history-ID.hcb` from the destination | A private directory selected by the same destination alias. The path may change. |
| Original 32-byte key | A protected file selected by the recorded key alias. Keep the key outside both directories. |

Point `state` and the alias environment variables to those new locations. Use the ID from the trusted receipt filename. Neither the live journal nor the original plaintext chain is required. After `inspect`, replace `latest` below with a recorded UTC time to select an earlier publication.

```sh
"$maint" history inspect "$state" "$id"
"$maint" history recover "$state" "$id" latest "$work/from-window"
```

In the deletion exercise, `latest` includes the deletion. Choose the preceding publication in a separate fresh directory to read the story. An incomplete file, wrong key or mismatched receipt prevents recovery. A failed operation can leave private work files or an unreferenced export. Keep failed attempts isolated for investigation. Do not infer an ID or receipt from a vault listing.

## Schedule encrypted history exports

Start the [loopback history server](#recover-a-live-journal-at-a-recorded-time) and configure the destination and key aliases from the Daily example. Use a **new**, empty, private state directory. Keep it independent of the archive, status file and vault. Only an operator with access to the entire physical database should run this command. The following policy checks every five minutes and retains seven complete encrypted copies of a single chain.

You can also [prepare the file in Studio](../studio/backend/README.md#prepare-a-backup-policy). Save the download as `history-policy.json` in the private working directory and skip the `printf` step. If you set the optional originals alias, first configure the [corresponding local store](#recover-a-story-with-external-originals). Applying the policy registers this schedule with that store. Read the [shared-store limits](#collect-an-original-across-schedules) before adding another schedule.

```sh
umask 077
state="$work/protection"
mkdir -m 700 "$state"
status="$work/receipts/status.json"
printf '%s\n' '{"version":1,"destination":"offsite","keyRef":"backup-key","intervalSeconds":300,"retainCopies":7}' > "$work/history-policy.json"
"$maint" protection plan "$work/history-policy.json" "$work/history" "$status" "$state" > "$work/review.json"
cat "$work/review.json"
```

Review the database, project IDs, lineage, time bounds, byte count, destination identity and IDs due to expire. The `expires_bytes` estimate counts the encrypted files proposed for retirement at this tip. It excludes receipts, plaintext originals and scratch. Approval binds the exact policy, state, key, archive and tip. A write between plan and apply requires another review. Applying the policy makes the first tick due immediately. If another project appears later in the recognized catalogs, the exporter stops until a new review includes it. The journal includes ordinary application tables even if no project IDs are recognized.

```sh
approval=$(jq -er .approval "$work/review.json")
"$maint" protection apply "$work/history-policy.json" "$work/history" "$status" "$state" "$approval"
"$maint" protection tick "$state"
"$maint" protection status "$state"
```

Use the returned ID with `history inspect` or `history recover` as above. To stop new runs, use `"$maint" protection cancel "$state"`. Existing copies remain recoverable. To change the cadence, retained count or key, review and apply a new file to the same state directory. Rotate keys with a new alias and keep the earlier keys until all dependent copies expire. Intervals range from 60 through 86,400 seconds and retention from 1 through 64 copies.

Call `protection tick` every minute from an operator-owned scheduler. The optional [user service](../tools/maintenance/systemd/hemocortex-protection@.service) and [timer](../tools/maintenance/systemd/hemocortex-protection@.timer) follow the [Daily layout](#use-a-linux-user-timer) with a separate instance and state directory. They are examples and are never installed by the operator. Duplicate ticks return `not_due`. An unchanged tip is fetched, restored and checked again without allocating another copy. Allow enough space for every retained full copy, one replacement and private plaintext scratch.

Monitor `last_result`, `next_run`, `missed`, `overdue`, `retiring` and the live server separately. Schedule times are UTC seconds. The receipts preserve exact UTC nanoseconds. A successful run records its start in `last_verified` and elapsed work in `duration_ms`. These observations cannot establish the time of an unobserved commit. A stopped owner can leave a valid old status file. A reported gap, clock reversal or missing segment stops advancement. Keep the old state and approve a new archive and state directory after a restart.

Every export must include the last trusted publication. The exporter restores the retrieved bytes privately and runs SQL checks before publishing a receipt. Cleanup verifies file sizes and digests and only deletes IDs in the durable retirement list. A failed run is retryable. Investigate `pending` and `last_unclaimed` for interrupted writes. Unclaimed files and private scratch may need manual cleanup. The number of copies cannot guarantee a time window, protection against loss of this machine or a maximum recovery time.

If an unchanged tip repeatedly fails verification, preserve the damaged file, state and receipts. The same key and tip cause a recheck on each tick. With a healthy live archive, use a fresh private state directory and a new reviewed export, retaining the same originals coverage. Verify the new copy independently before relying on it. A new schedule cannot repair a gap in the recorder.

### Retain a period across journal rotations

Set `retainSeconds` to request 60 through 31,536,000 seconds ending at the **newest verified publication**. The interval does not move during idle time. `retainCopies` remains a minimum. In each earlier rotation, the final export includes its full base and suffix. Keep that export until the next base covers the beginning of the period. At an exact boundary the newer base wins. The operator refuses a 65th required copy. Neither setting removes plaintext working archives or trims a live journal.

For automatic handoff, start the [numbered loopback recorder](../server/README.md#roll-a-local-journal-history) in a separate terminal with two new directories. This example has a 16 MiB limit per window, three publication points per window including the base, and five windows. Use small fictional data. A rotation can pause writers while it creates and checks the new base.

```sh
umask 077
"$server" --rolling-history "$work/rolling.hcx" "$work/windows" "$work/trusted" 16777216 3 5 0
```

In the operator terminal use the binaries and aliases from the previous exercise. Set `port` to the port on the READY line. The three story changes span three windows. Review the plan before running the second block.

```sh
umask 077
state="$work/rolling-state"
mkdir -m 700 "$state"
"$example" --server "$port" story-init
"$example" --server "$port" story-replace
"$example" --server "$port" story-delete
policy="$work/rolling.json"
printf '%s\n' '{"version":1,"destination":"offsite","keyRef":"backup-key","intervalSeconds":60,"retainCopies":1,"retainSeconds":604800,"followWindows":5}' > "$policy"
"$maint" protection plan "$policy" "$work/windows/1" "$work/trusted/1.json" "$state" > "$work/rolling-review.json"
cat "$work/rolling-review.json"
```

`followWindows` requires time retention and accepts 2 through 64. Match the recorder limit. Approval pins both private parent directories and starts at window 1. Check the project list and `current_window`. With `expiry_scope` set to `current_window_only`, the expiry IDs and bytes refer only to the reviewed publication. Catching up to subsequent windows can expire more copies **in the same tick**. Omit `followWindows` to review each rotation yourself.

```sh
approval=$(jq -er .approval "$work/rolling-review.json")
"$maint" protection apply "$policy" "$work/windows/1" "$work/trusted/1.json" "$state" "$approval"
"$maint" protection tick "$state"
"$maint" protection status "$state"
"$maint" protection timeline "$state" latest
"$maint" history list "$work/windows/2" "$work/trusted/2.json"
```

Each due tick verifies the previous terminal export and the shared publication before advancing. A writer can close a window while a prefix is being copied. When the operator sees a successor, it rechecks the previous terminal receipt and [exports any remaining tail](../tools/maintenance/protection_boundary_tests.blood) once before switching. It checks each receipt against a fresh clock reading while preserving the original slot for missed-run accounting. The due slot stays open across interruptions.

When the recorder replaces a numbered status file during lookup, the [operator](../tools/maintenance/protection_follow.blood) checks the opened file before using its contents. It can retry a retired file up to three times, 1 ms apart. It refuses persistent churn, nonprivate permissions and extra hard links. If an export fails, inspect the last verified replica and its coverage before retrying the same slot. [One rehearsal](../roadmap/PROGRESS.md#retry-an-export-during-status-replacement) recovered 944 additional acknowledged writes after a retry.

Fix missing files or keys before retrying. An unexpected project or a recorder beyond the approved limit stops the handoff. Review a new plan with the corresponding numbered archive and receipt before approving a scope change. Never authorize a jump over a gap. The server can continue accepting writes after protection freezes. Monitor both the status files and server diagnostics.

For a manual [embedded rotation](#rotate-a-healthy-journal-archive), export the old terminal receipt first. Reuse the same state directory and time policy with the new archive and receipt. Check `previous_lineage`, scope and expiry in the new plan before applying. Keep key aliases for **every** retained export and preserve the original object coverage. A recorder restart needs a fresh schedule.

### Select a verified recovery point

Copy the exact integer `utc_ns` for sequence 3 from the preceding list into `at`. You can also supply `latest`. After capture, the commands below require only the trusted state, keys and destination files. With `VAMP_HC_MAINTAIN` set to the matching development binary, the same arguments work with `vamp db protection timeline` and `vamp db history recover`.

```sh
"$maint" protection timeline "$state" "$at" > "$work/selection.json"
cat "$work/selection.json"
id=$(jq -er .id "$work/selection.json")
"$maint" history recover "$state" "$id" "$at" "$work/selected"
"$example" "$work/selected/database.hcx" story-read
```

Sequence 3 restores revision 4 with cover version 2, inline version 1 and row link 4. `oldest_ns` and `through_ns` bound the verified interval. `retained_seconds` is the requested duration. `target_met` is false with count-only retention or insufficient history, including this short example. `bytes` sums encrypted files and any paired originals. `copies` can exceed the number of distinct `windows`.

The lookup restores every retained copy and checks the links in order. Budget private scratch for two adjacent restores including originals. A timed schedule repeats the verification before each handoff. Catching up across many large windows can take longer than one interval. The timeline proves coverage in the available files. Check live lag separately and test retrieval on independent storage before relying on it for machine loss.

## Replicate encrypted backups

Use a second destination for the retained encrypted journal windows and their paired original files. The operator checks the copied files by restoring them and verifying the publication boundaries and application data. It then publishes one portable manifest in a separate directory. Recovery needs that manifest, the replica files and the corresponding keys. It needs no live recorder, primary vault or schedule. The replica is for recovery only. It cannot serve live reads or take over as a primary.

Use the [rolling exercise](#retain-a-period-across-journal-rotations) or any scheduled encrypted history with at least one verified export. These local directories demonstrate the procedure. To survive host loss, provide independently operated storage for the encrypted files, trusted receipts and keys. Use separate, stable absolute paths with 0700 directory modes. The storage must support exclusive creation, hard links, locks and durable file and directory sync. The operator cannot determine whether two directories share a machine.

```sh
umask 077
export HC_BACKUP_DEST_MIRROR="$work/mirror"
export HC_BACKUP_RECEIPTS_SAFE="$work/replica-receipts"
mkdir -m 700 "$HC_BACKUP_DEST_MIRROR" "$HC_BACKUP_RECEIPTS_SAFE"
"$maint" protection replicate "$state" mirror "$HC_BACKUP_RECEIPTS_SAFE" > "$work/replica.json"
cat "$work/replica.json"
generation=$(jq -er .generation "$work/replica.json")
```

The same operation is available as `vamp db protection replicate STATE DESTINATION RECEIPTS`. The second argument is an alias for the new vault. The third is the actual trusted directory path. The command locks the source schedule for a consistent view. It copies only retained exports and any originals already included in them. It cannot recover originals excluded from an earlier backup. It works with a stopped or cancelled schedule.

Check the returned `timeline` for the actual recovery interval, original coverage and latest sequence. Record the 64-character `generation` separately in a trusted location. Keep all aliases for keys that were rotated during the interval. `uploaded` and `reused` count encrypted files. `uploaded_bytes` counts newly published ciphertext. Repeating the command verifies existing files and returns the same generation for the same inputs. It refuses to replace conflicting content.

### Require replication before primary expiry

In [Studio](../studio/backend/README.md#schedule-a-replica), set both replica aliases, or add these two fields to a history policy. This example keeps at least two copies at the primary destination, with a five-minute check interval.

```json
{
  "version": 1,
  "destination": "offsite",
  "keyRef": "backup-key",
  "intervalSeconds": 300,
  "retainCopies": 2,
  "replicaDestination": "mirror",
  "replicaReceipts": "safe"
}
```

Keep any existing `originals`, `retainSeconds` and `followWindows` settings when adding replication. Set the two environment variables above for the scheduler as well as the interactive operator. Use [plan and apply](#schedule-encrypted-history-exports) with the current archive and receipt. Review the pinned `replica_vault_id` and `replica_receipts_id`. Changing either directory requires a new plan.

Each due tick verifies the retained replica before expiring prior primary copies. A rolling tick can publish several generations. Allow time for the transfer, retrieval and restore of each retained window. **Primary retention does not delete replica files.** To manage shared files, [register a dedicated pair](#manage-replica-retention) before the first transfer. Otherwise budget for accumulation and preserve every file required by any generation you still need.

| Observation | Operator action |
| --- | --- |
| `last_replica` | Save the generation identifier and rehearse a timeline lookup. It may refer to an earlier export while the next transfer is pending. |
| `replica_pending` is true | Preserve the claimed primary and the retiring files. Fix the destination, keys or permissions and retry `tick`. The original due slot remains open. A drill cannot claim zero lag while replication is pending. |
| Replica storage was replaced | With the current recorder available, review and apply a new plan. While an export is pending, keep the policy unchanged except for replica aliases. Verification at the replacement must succeed before expiry. |
| The recorder went offline during a transfer | A retry can finish the sealed batch. The tick still reports a failure if it cannot check the latest live publication. Inspect status and test the saved generation. For a cancelled policy, use [explicit cleanup](#finish-interrupted-expiry) with the latest retained ID. |
| Interruption left a staging name | A retry leaves private orphan files untouched. If two hard links remain after a crash during publication, verification stops. Preserve both names for inspection. Use fresh private replica locations if their identity is uncertain. |

### Manage replica retention

Use this optional workflow when several recovery points share encrypted files. A **generation** is a portable receipt listing the windows available after one transfer. Retiring one generation can make earlier recovery times unavailable, even when no encrypted files are removed.

Use a development build reporting `protection_replica_retention=1` from `hc_maintain protection --replica-retention-version`. The corresponding Vamp commands start with `vamp db protection`. Use the same operator version for every writer, reader and restore that accesses a managed vault. Keep both directories private and dedicated to one schedule. All access must respect the directory locks. External copies of a receipt cannot pin files in this vault. Give them independent encrypted files and keys if they must survive retirement.

**Start with empty directories.** Apply the primary history policy first. If you require scheduled replication, configure the dedicated aliases before approval and run initialization before the first tick. This example uses a manual transfer from an existing schedule with a verified primary export.

```sh
umask 077
export HC_BACKUP_DEST_MANAGED="$work/managed"
receipts="$work/managed-receipts"
mkdir -m 700 "$HC_BACKUP_DEST_MANAGED" "$receipts"
"$maint" protection replica-init "$state" managed "$receipts"
"$maint" protection replicate "$state" managed "$receipts"
"$maint" protection replica-list "$state" managed "$receipts"
```

Already populated destinations remain available for [recovery](#restore-from-a-replica). They cannot be enrolled retroactively. To move to a managed pair, transfer the exports still retained by the primary. Preserve any older generations and their original storage separately.

For scheduled transfers use `replicaDestination` set to `managed` and a `replicaReceipts` alias resolving to the same receipts directory. Subsequent transfers register verified generations. An unchanged tip and identical settings reuse the current generation. Changing the time policy and later reverting it creates a fresh receipt, even if the files are unchanged.

**Read the inventory.** `replica-list` reads trusted manifests in registration order. `unique_files` and `unique_bytes` count each listed ciphertext once. Each entry's `bytes` includes `original_bytes`. These are encrypted file lengths. Filesystem allocation, scratch, unregistered files and receipt directories are outside these totals. Listing alone does not verify recoverability. During a pending retirement the registered lengths may include files already removed. The withdrawn receipt is unavailable for restore. Keep the inventory private because it can include a pending approval. Keep the key for every referenced alias, even after primary expiry. Reusing an alias with different key bytes is refused while a registered generation still requires it.

**Review an older generation.** Provide its 64-character ID as `generation`. The newest generation and the schedule's last verified replica are protected. Both review commands below restore and check all generations in private scratch. Budget time for all retained windows and keys. The [Studio preview](../studio/backend/README.md#review-replica-retention) omits the removal approval.

```sh
"$maint" protection replica-preview "$state" managed "$receipts" "$generation" > "$work/preview.json"
"$maint" protection replica-plan "$state" managed "$receipts" "$generation" > "$work/retirement.json"
cat "$work/retirement.json"
```

Compare `oldest_ns` through `through_ns` with the newest generation's `replacement_oldest_ns` through `replacement_through_ns`. Verify exact recovery times you still need with [timeline](#select-a-verified-recovery-point). The operator refuses a shorter interval when the replacement still falls short of its positive time target. Count-only retention has no such time guarantee. The `files` and `bytes` fields count only encrypted files exclusive to this generation. They include `original_bytes`. Files counted in `shared_files` and `shared_bytes` remain pinned by other registered generations. To compare file lengths with allocated bytes, [measure the generation](#measure-file-allocation-before-removal) before expiry.

**Apply only the reviewed decision.** This permanently removes the listed generation's exclusive ciphertexts. Keep the primary state and both original destinations available. The approval identifies the exact review. Use filesystem permissions to control who can act on it. Check that the operator selected the intended replacement and that any required independent backups have been tested. Run the following separately after approval.

```sh
approval=$(jq -er .approval "$work/retirement.json")
"$maint" protection replica-expire "$state" managed "$receipts" "$generation" "$approval"
"$maint" protection replica-list "$state" managed "$receipts"
replacement=$(jq -er .replacement "$work/retirement.json")
"$maint" protection timeline "$receipts/$replacement" latest
```

The operator rechecks the approval, active readers and registered files. It records durable intent, moves the receipt into `.retired-GENERATION` for audit, then removes verified exclusive files and syncs the directory. Retired receipts cannot be used for recovery. The original schedule and its primary files are unchanged.

| If interrupted | How to proceed |
| --- | --- |
| A new transfer changed the inventory | Obtain a fresh review. Never substitute the new approval into an older decision. |
| A transfer stopped during registration | Retry the transfer or the pending scheduled tick. An unfinished registration blocks retirement. A partially written owner marker requires inspection. Use fresh empty directories if enrollment never completed. |
| `replica-list` shows `pending` | Review its generation and approval. Repeat the same `replica-expire` command to finish. The replacement is verified again. Publication waits until retirement completes. A lost completion reply can be retried until the next retirement. |
| A lock, changed file, unexpected scratch directory or invalid receipt blocks cleanup | Let active operations finish. Preserve files for inspection. Interrupted restore scratch may contain plaintext. Never discard a staging name to force an approval. |
| The inventory reaches 256 active generations | Retire an older generation before another new transfer. If a scheduled tick is already waiting for space, retire an older unprotected generation and retry the tick. The schedule preserves the claimed primary copy. |

### Find the newest replica after losing the primary

Save the generation ID independently whenever a transfer succeeds. For a [managed replica](#manage-replica-retention), keep the entire trusted receipts directory, including `hc-replicas.json`, separate from the encrypted mirror. Keep `hc-replica-owner` with the mirror. Preserve the keys separately. Before retiring a saved generation, update your independent record to the verified replacement.

Use an operator reporting `protection_replica_head=1` from `hc_maintain protection --replica-head-version`. Set the destination and key aliases on the recovery host. The following example uses the `managed` alias above. Supply the trusted receipts **root** and an independently recorded generation ID that is still registered. The original database, vault, schedule and live files can all be offline.

```sh
"$maint" protection replica-head "$receipts" managed "$known_generation" > "$work/head.json"
jq '{generation,known_publication,publication,age_ns,recorded_lag,timeline}' "$work/head.json"
generation=$(jq -er .generation "$work/head.json")
id=$(jq -er .timeline.id "$work/head.json")
recovery="$receipts/$generation"
"$maint" history recover "$recovery" "$id" latest "$work/from-head"
```

The equivalent command is `vamp db protection replica-head "$receipts" managed "$known_generation" --json`. Its report is under `.data.protection`. The operator checks the registered manifests in publication order, then reopens every encrypted window and any paired originals in the newest generation. It uses private scratch in that generation. It cannot retire files or finish a pending transfer. If a manifest, key or required file is missing, verification stops. It never substitutes an earlier backup.

- `known_publication` is the position of the saved ID. `publication` is the newest registration in this trusted registry. A saved ID rules out a registry older than that ID. Restoring a stale registry that contains the ID can still hide later transfers.
- `timeline.through_ns` is the last verified publication time. `age_ns` includes time when the database was idle. `recorded_lag` stays `unmeasured` because the replica cannot report acknowledgments it never received. Compare an independent client trace when available.
- A pending registration or retirement blocks discovery. If the schedule is unavailable, use a separately known intact generation for [explicit recovery](#restore-from-a-replica). The same procedure works for an unmanaged replica or a single portable manifest.

### Restore from a replica

Keep the entire `GENERATION/hc-recovery.json` directory name unchanged. The [manifest format](../spec/format.md#replica-generations) binds the receipt contents to that name. On the recovery host, obtain the expected generation independently. Provide a private working copy of its directory with space for scratch, the replica destination alias and every required key alias. Use a new restore directory. In the example below, `at` is the exact timestamp of the earlier revision from the rolling exercise.

```sh
recovery="$HC_BACKUP_RECEIPTS_SAFE/$generation"
"$maint" protection timeline "$recovery" "$at" > "$work/replica-selection.json"
cat "$work/replica-selection.json"
id=$(jq -er .id "$work/replica-selection.json")
"$maint" history inspect "$recovery" "$id"
"$maint" history recover "$recovery" "$id" "$at" "$work/from-replica"
"$example" "$work/from-replica/database.hcx" story-read
"$maint" protection drill "$recovery" 300 1800
```

The timeline checks every file and transition. If the generation protects external originals, move both the journal and the matching originals ciphertext for every retained copy. A [relocated story rehearsal](../roadmap/PROGRESS.md#protect-a-story-and-require-a-replica) verified that a missing originals file prevents publication. A missing earlier key can block that check. If you know a specific retained ID, inspect it individually before recovering that copy. A drill checks the newest export and reports live lag as `unmeasured`. Keep delivery disabled and test application access and attachments in isolation before considering a cutover.

### Rehearse recovery after losing the recorder

For an existing schedule without a replica generation, keep three sets of material available independently. Protect the trusted receipts against replacement and preserve the keys outside the backup destination.

| Material | What to preserve |
| --- | --- |
| Trusted state | A consistent copy of `hc-protection.json` and each retained `hc-history-ID.json` from the same state directory |
| Destination | Each retained `hc-history-ID.hcb` and, when present, its paired `hc-originals-ID.hcb` |
| Keys | The original 32 bytes for every retained key alias, including keys used before rotation |

For a planned rehearsal, suspend the timer and wait for any active export and cleanup to finish before collecting a consistent set. Resume the original schedule after collection. On the recovery system, put state and destination in separate private directories, make the keys owner-only and set the aliases to their new absolute paths. Keep the restored state away from any scheduler. Use `protection timeline`, `history recover` and `protection drill` on the relocated set. Write the recovered database to a fresh directory. Do not reuse the relocated ledger for capture or expiry.

Test both the earliest required point and the newest point. A missing older copy can invalidate the timeline even when the newest copy is readable. Preserve the remaining files. Use `history inspect STATE ID` to investigate an individual receipt. Record the exact sequence, verify the app's own permissions and file bytes, and leave workers disabled pending review. A rehearsal on another filesystem of the same host cannot demonstrate survival of a host failure.

### Finish interrupted expiry

An interrupted expiry can leave the replacement in the retained list while older IDs remain in `retiring`. An active schedule normally retries. If the schedule was cancelled, the scope changed or the recorder is offline, use the matching command below. The destination and replacement key must still be available. Use the original trusted state and destination directories.

| Schedule | Review first | Approve the latest retained ID |
| --- | --- | --- |
| Daily | `hc_maintain policy status STATE` | `hc_maintain policy cleanup STATE LATEST_ID` with the last `receipts` entry's ID |
| History | `hc_maintain protection status STATE` | `hc_maintain protection cleanup STATE LATEST_ID` with the last `copies` entry's ID |

For Daily, the age cutoff is tied to the replacement capture, even when retrying much later. A missing or damaged retained archive blocks removal. Keep the older files and restore the exact missing archive from an independent copy before retrying.

Review every retiring ID before proceeding. Cleanup privately restores and checks the replacement, then finishes only the previously approved retirement list. A stale ID, damaged replacement or changed file stops the operation. Recover any still-needed older copy first. The tool never guesses which other files belong to a schedule. Preserve mismatched files for investigation.

For history with [required replication](#require-replication-before-primary-expiry), supply both replica aliases and the keys for all retained windows. Cleanup can complete a pending transfer with the recorder offline. It verifies the replica again before retiring any primary files, including after cancellation. A missing or replaced replica directory blocks cleanup.

Success returns `cleanup_complete`. Retrying with the same latest ID and an empty retirement list has no effect. Cancellation, the next scheduled time and the last capture result are preserved. Check status for an empty `retiring` list. To resume a cancelled policy, review and apply a fresh plan. The development CLI exposes the same operations as `vamp db backup cleanup` and `vamp db protection cleanup`.

## Monitor protection lag

Use this read-only check when a history export is delayed or the mirror is offline. The operator compares the live journal with the last verified primary copy. If the policy requires a replica, it uses the last **completed replica transfer** even when a newer primary copy exists. It needs the trusted schedule, recorder files and, for a replica, the original `HC_BACKUP_RECEIPTS_*` directory. It can run without either vault or any backup key.

Choose a goal from 1 through 31,536,000 whole seconds. This example returns success to a monitoring system only when a five-minute goal has a clear result and no alert. Treat a failed command, a missing sample or an invalid report as a failed check. A tick holds the schedule lock during capture, so retry a busy check after it finishes.

```sh
"$maint" protection --lag-version
"$maint" protection lag "$state" 300 > "$work/lag.json" &&
  jq -e '.version == 1 and .status == "within_goal" and .alert == false' "$work/lag.json"
```

The version probe must include `protection_lag=1`. With the development CLI, use `vamp db protection lag "$state" 300`. Paste the plain report into [Studio's lag review](../studio/backend/README.md#review-protection-lag) or use `--json` to read it under `data.protection`. A successfully generated report can include an alert.

| Result | Interpretation |
| --- | --- |
| `within_goal` | The age of the earliest uncovered publication is at most the goal. An idle journal can have zero lag even if its last backup is old. |
| `missed` | The oldest uncovered publication is over the goal. Protect the live journal and resolve the transfer or schedule failure before retiring anything. |
| `unmeasured` | See `reason`. No verified baseline (`no_copy`), unavailable trusted receipts (`receipt_unavailable`), missing or inconsistent live evidence (`source_unavailable`), or a reversed clock (`clock_regression`) leaves the lag unknown. |
| `alert` | True for a missed or unmeasured goal, a pending replica transfer or an inactive schedule. A failed transfer can require attention before the time goal is missed. |

`observation.pending_sequences` is the difference between the latest recorded sequence and the protected sequence. One publication can cover several sequences. Check this count even when `lag_ns` is zero because distinct publications can share a timestamp. The probe samples the clock between matching recorder statuses, then verifies the published history. It follows approved numbered windows across exact rotation boundaries, counting the protected window once. A partial handoff, an unapproved successor or a recorder change during sampling can make the observation unavailable. After an unnumbered handoff, complete the first new export and any required replica transfer before relying on lag.

Keep checking `protection status` for missed runs and errors. A stopped recorder can leave an unchanged file. A receipt describes an earlier verification and cannot establish the current health of the mirror. Check client acknowledgments independently and [rehearse recovery](#measure-a-restore-and-the-recorded-backlog) from the actual destination. The probe never schedules a transfer, changes expiry or restores a copy.

## Measure a restore and the recorded backlog

Use the latest retained copy from a history export policy. The command reads the trusted ledger and receipt, fetches the encrypted copy and any paired originals, restores them in private scratch and runs the available checks. It does not change the schedule, expire files or deliver jobs. Run it under the operator account with the destination and key aliases available. Keep the resulting report private.

```sh
"$maint" protection drill "$state" 300 1800 > "$work/drill.json"
```

The last two arguments set independent goals in seconds, each from 1 through 31,536,000. In this example a recorded backlog over five minutes or a restore over thirty minutes misses its goal. The comparison uses exact nanoseconds. A completed rehearsal can report a missed goal with a successful exit status. Automation should inspect both findings. Failure to authenticate or restore the retained copy stops the command.

With `VAMP_HC_MAINTAIN` set to the same development binary, `vamp db protection drill "$state" 300 1800` validates the same report. Use plain output for Studio. The CLI's `--json` mode wraps it under `data.protection`.

| Finding | What it measures |
| --- | --- |
| `recorded_lag` | Age at sampling of the first recorded publication after the retained copy, or zero if the trusted recorder file has no newer publication. A pending replica, gap, unverified successor, unavailable source or changed scope yields `unmeasured`. A stopped recorder can leave an old file. Check acknowledged writes independently. |
| `restore_time` | Monotonic elapsed time from opening the retained receipt through retrieval, private restore and the listed SQL and application checks. Excludes backlog inspection, scratch cleanup, operator response, cutover, reconnect and checks specific to your own app. |
| `bytes` and `original_bytes` | Actual encrypted sizes of the journal window and optional external files. Zero original bytes means database-only coverage. |

For a readable summary, [review the drill in standalone Studio](../studio/backend/README.md#review-a-restore-drill). A sample with both goals met applies only to the measured copy and recorded status. It cannot establish an ongoing service guarantee.

### Compare a replica with acknowledged writes

Run the [loopback outage exercise](../bench/group_server/README.md#measure-replica-lag) to check recovery against a separate client log. The driver records each successful insert, interrupts replication for one tick and continues writing across two rotations. It reopens two fresh restores and checks the rows against the log. This measures a specific fictional workload. A live application needs its own independent record of confirmed writes.

To measure backlog over several scheduled ticks, use the [three-outage trial](../bench/group_server/README.md#measure-lag-through-three-outages). It checks all seven restores against a trace of 616 writes, with a final recovery after removing the primary. The [six-slot exercise](../bench/group_server/README.md#verify-a-full-five-minute-retention-interval) checks the latest point and the exact five-minute cutoff from one replica.

**Test both outcomes of a disconnection.** In the [catch-up exercise](../roadmap/PROGRESS.md#reconnect-after-a-prolonged-replica-outage) the primary survived and could send its pending data. In the [loss exercise](../roadmap/PROGRESS.md#lose-the-primary-during-disconnection) it disappeared before reconnection. The surviving replica then had eight of 632 acknowledged inserts. A five-minute retention target describes how much history to keep once copied. It cannot bound the delay before new writes reach the mirror.

For comparison during normal operation, [keep eight clients writing through a scheduled export](../bench/group_server/README.md#keep-writes-paced-during-a-scheduled-export). Compare the first replica with the acknowledgments received by the time that export finished. Check the second replica against every acknowledgment after writes stop.

## Recover a story with external originals

Build the current development binaries. Start with a fresh private `work` directory, the two alias variables from the [Daily policy](#schedule-encrypted-offline-backups), and an empty destination. Keep keys separate. The [Blood example](../examples/object_story.blood) writes a complete fictional story and a 1,114,112-byte attachment, replaces its cover and attachment and finally deletes the story. The file uses seventeen 64 KiB chunks per version. SQL stores a foreign key to the exact published version. The inline PNG and rich text remain in SQL.

```sh
umask 077
"$example" --object-story "$work/demo"
export HC_BACKUP_ORIGINALS_MEDIA="$work/demo/objects"
state="$work/media-state"
mkdir -m 700 "$state"
printf '%s\n' '{"version":1,"destination":"offsite","keyRef":"backup-key","intervalSeconds":300,"retainCopies":7,"originals":"media"}' > "$work/media-policy.json"
"$maint" protection plan "$work/media-policy.json" "$work/demo/history" "$work/demo/status.json" "$state" > "$work/review.json"
cat "$work/review.json"
```

Review the plan. The additional alias binds this schedule to the private directory managed by [hc_objects](../objects/README.md). Use a fresh schedule to change that directory. Keep the printed `morning_ns` and `afternoon_ns` integers exactly as printed.

```sh
approval=$(jq -er .approval "$work/review.json")
"$maint" protection apply "$work/media-policy.json" "$work/demo/history" "$work/demo/status.json" "$state" "$approval"
"$maint" protection tick "$state" > "$work/result.json"
id=$(jq -er .id "$work/result.json")
"$maint" protection status "$state"
```

Look for `external_originals`, `asset_versions` and `rich_fields` in the checks. Preserve the trusted receipt, original key and **both** encrypted files, `hc-history-ID.hcb` and `hc-originals-ID.hcb`. The second file is bound to the first file's digest and ID. A missing or corrupt file blocks verification. A database-only export with a recognized external catalog reports `database_only_external_objects_excluded`. Daily and manual history exports cannot protect external bytes.

For this disposable example only, move the entire working directory aside. Set `morning_ns` and `afternoon_ns` from the output above. Inspect and restore using only the destination and key aliases.

```sh
mv "$work/demo" "$work/unavailable"
unset HC_BACKUP_ORIGINALS_MEDIA
"$maint" history inspect "$state" "$id"
"$maint" history recover "$state" "$id" "$morning_ns" "$work/morning"
"$maint" history recover "$state" "$id" "$afternoon_ns" "$work/afternoon"
"$example" --read-object-story "$work/morning"
"$example" --read-object-story "$work/afternoon"
```

The reader checks the version, digest and every byte. The morning store contains one original. The afternoon store has both versions and the new cover. The inline image stays at version 1. Each target has its own `database.hcx`, head and `objects/` directory. Treat failed targets as incomplete. Use fresh destinations on retry.

The local adapter retains all committed versions by default. Each transfer is limited to 4,096 versions and 1 GiB of payload before encryption. It copies every version from the tip catalog plus each version retired since that archive's base. A point restore exposes only the versions still published at the requested time. Do not modify the catalog directly. Unfinished uploads are excluded. The restored SQL journal is exact, including reservations. Before serving a writable copy, call `hc_objects.cancel_incomplete()` in that isolated copy, authorize access again and provide a new worker approval only when ready. No conversion of pre-existing object stores, remote bucket, automatic deletion of live originals or hosted recovery is included.

### Protect a story and require a replica

Use [`examples/content/protection.json`](../examples/content/protection.json) to combine the features in one policy. It requests an export check every five minutes, keeps at least seven verified primary copies once available, requests seven days of history across rotations and requires a verified replica before primary expiry. `originals` includes local attachments. Inline images and rich text travel in the journal. The schedule needs a timer. The requested history starts accumulating with the first verified copy.

To try this instead of the single-destination example, start with the [development binaries](#try-one-backup), a new private `work` directory and the protected [key alias](#review-the-policy) `HC_BACKUP_KEY_BACKUP_KEY` outside that directory. Run from the checkout root. For this exercise all locations are on one host.

```sh
umask 077
policy="$PWD/examples/content/protection.json"
state="$work/state"
mkdir -m 700 "$state" "$work/offsite" "$work/mirror" "$work/safe"
export HC_BACKUP_DEST_OFFSITE="$work/offsite"
export HC_BACKUP_DEST_MIRROR="$work/mirror"
export HC_BACKUP_RECEIPTS_SAFE="$work/safe"
export HC_BACKUP_ORIGINALS_MEDIA="$work/story/objects"
"$example" --object-story "$work/story"
"$maint" protection plan "$policy" "$work/story/history" "$work/story/status.json" "$state" > "$work/plan.json"
jq '{policy,projects,sequence,expires_after_export}' "$work/plan.json"
```

Save `morning_ns` and `afternoon_ns` exactly as printed. Review project 8, the five aliases and the proposed expiry list. On approval, register the dedicated empty mirror and receipt directory before the first export.

```sh
approval=$(jq -er .approval "$work/plan.json")
"$maint" protection apply "$policy" "$work/story/history" "$work/story/status.json" "$state" "$approval"
"$maint" protection replica-init "$state" mirror "$work/safe"
"$maint" protection tick "$state"
"$maint" protection status "$state" > "$work/status.json"
generation=$(jq -er .last_replica "$work/status.json")
replica="$work/safe/$generation"
"$maint" protection timeline "$replica" latest
```

Expect `originals: true` and `target_met: false` on this short initial window. For this disposable example only, put the source and primary copies aside. Set the two shell variables to the recorded nanosecond integers. Confirm that the replica can restore both points with only its receipts, ciphertexts and the original key.

```sh
mkdir -m 700 "$work/paused"
mv "$work/story" "$state" "$work/offsite" "$work/paused/"
unset HC_BACKUP_DEST_OFFSITE HC_BACKUP_RECEIPTS_SAFE HC_BACKUP_ORIGINALS_MEDIA
id=$("$maint" protection timeline "$replica" "$morning_ns" | jq -er .id)
"$maint" history recover "$replica" "$id" "$morning_ns" "$work/morning"
"$example" --read-object-story "$work/morning"
id=$("$maint" protection timeline "$replica" "$afternoon_ns" | jq -er .id)
"$maint" history recover "$replica" "$id" "$afternoon_ns" "$work/afternoon"
"$example" --read-object-story "$work/afternoon"
```

The [measured result](../roadmap/PROGRESS.md#protect-a-story-and-require-a-replica) includes the two attachment versions and the shared inline image. Keep the recovered directories private. [Review access](#prepare-a-copy-with-current-access) separately. For a continuing deployment, [schedule the operator](#schedule-encrypted-history-exports), [follow rotations](#retain-a-period-across-journal-rotations) and [manage replica retention](#manage-replica-retention) separately.

## Collect one retired original

Collection removes one private local file after [owner retirement](../objects/README.md#retire-an-unlinked-version) and verified backup. It is optional and offline. For a single registered schedule, follow the steps below. For a shared store, [check all schedules together](#collect-an-original-across-schedules). Before a local branch starts using a snapshot, [reserve its original files](#hold-originals-for-a-branch). Keep the file if untracked readers depend on it. A retained backup continues to hold the bytes until that backup expires.

**Before retiring a version**, enable `originals` and `retainSeconds`. Keep the export covering retirement through the grace period and review. Allow extra retention for rotation and retries. A schedule that has already expired the last covering export cannot prove safe collection. Finish a verified export of the old window's terminal receipt and [rotate the archive](#rotate-a-healthy-journal-archive). Verify a successor with the same schedule. Stop the writer, leave protection active and suspend timer invocations during review. The latest exported journal must exactly match the closed source.

### Rehearse with a fictional download

Use a fresh absolute `work` directory and the key and destination aliases from the [Daily setup](#schedule-encrypted-offline-backups). The [example](../examples/retire_download.blood) records two versions, repoints a story, retires the first version with zero grace, rotates, updates the title and closes the writer. Keep the three printed nanosecond integers exactly as written. The fixture saves both receipts so you can export each window in order.

```sh
umask 077
root="$work/story"
state="$work/state"
policy="$work/retention.json"
mkdir -m 700 "$state"
"$example" retire-download "$root"
export HC_BACKUP_ORIGINALS_MEDIA="$root/media"
printf '%s\n' '{"version":1,"destination":"offsite","keyRef":"backup-key","intervalSeconds":60,"retainCopies":2,"originals":"media","retainSeconds":300}' > "$policy"
"$maint" protection plan "$policy" "$root/archive" "$root/status.json" "$state" > "$work/first.json"
cat "$work/first.json"
```

Check the destination, project and original coverage. After accepting that plan, review the successor.

```sh
approval=$(jq -er .approval "$work/first.json")
"$maint" protection apply "$policy" "$root/archive" "$root/status.json" "$state" "$approval"
"$maint" protection tick "$state"
"$maint" protection plan "$policy" "$root/next" "$root/now.json" "$state" > "$work/second.json"
cat "$work/second.json"
```

Verify the previous lineage and retained window before applying. Project 7, upload 1 should now qualify for review.

```sh
approval=$(jq -er .approval "$work/second.json")
"$maint" protection apply "$policy" "$root/next" "$root/now.json" "$state" "$approval"
"$maint" protection tick "$state"
"$maint" protection original-plan "$state" "$root/db" 7 1 > "$work/review.json"
cat "$work/review.json"
```

Confirm object 1, revision 1, 14 payload bytes, the grace deadline in Unix seconds and the two distinct recovery IDs. With positive grace, `retired_at` is the start of the full delay. The operator rounds the verified publication up to a whole second and never starts before the owner's SQL timestamp. `eligible_at` is the first second collection is allowed. `protected_copy` holds the old bytes. The latest `replacement` no longer needs them. The operator verifies the retained timeline and any required replica. An open writer, active backup reader, changed file, stale journal or unsuccessful export can block the operation.

Optionally [review the recovery copies in Studio](#review-recovery-copies-in-studio). **Only after review**, collect the file. Expect a `collected` receipt before releasing quota. Set `morning_ns` from the first command's output to verify recovery.

```sh
approval=$(jq -er .approval "$work/review.json")
"$maint" protection original-collect "$state" "$root/db" 7 1 "$approval"
```

If interrupted, retry the same command with the same approval. Preserve the private `hc-original-7-1.json` record in the state directory. A changed schedule or file before removal requires a fresh review. A missing file without a matching intent is an error. Never delete the file manually.

```sh
"$example" release-download "$root"
id=$(jq -er .protected_copy "$work/review.json")
"$maint" history recover "$state" "$id" "$morning_ns" "$work/morning"
```

The morning restore contains `objects/p7-u1.blob`. The working directory keeps only the newer file. The example release checks this fixture and calls `hc_objects.release_retired(1)` as its owner. Repeating it returns false. A restored point can still have a pending charge. Preserve the untouched recovery point and reconcile charges with approved collection receipts before using a writable copy.

For several eligible uploads, review and collect each one separately while the journal is still closed. Finish any interrupted removal before restarting. Releasing even one charge changes the journal and invalidates the previous match. A new schedule cannot prove that a file retired under the previous schedule is safe to remove.

In a real application, record subsequent writes, including quota release, under a fresh recorder and approved schedule after restart. Keep the prior schedule and keys for historical recovery. A drill against that schedule compares its last recorded status with its export. It cannot measure writes made after that recorder closed. The development Vamp CLI also accepts `vamp db protection original-plan` and `original-collect` with the same arguments. Collection never runs from a timer.

### Review recovery copies in Studio

On the operator host check that `"$maint" protection --original-preview-version` reports `protection_original_preview=1`. With the writer closed and the schedule current, generate a fresh report **before** collection.

```sh
umask 077
"$maint" protection original-preview "$state" "$root/db" 7 1 > "$work/preview.json"
```

You can also use `vamp db protection original-preview`. Paste only the plain JSON into [Review a retired original](../studio/backend/README.md#review-a-retired-original). Compare the project, upload, revision, bytes, grace deadline, recovery copy IDs and replica coverage against the operator’s report. Keep plans and approvals private. The preview ID cannot approve removal. Stop on a mismatch or if a new attempt cannot verify the copies. After an interruption use the original private receipt and approval for reconciliation.

### Collect an original across schedules

Use this when two or more encrypted history policies protect the **same physical journal and local original directory**. All commands in this exercise are available under `vamp db protection` with `VAMP_HC_MAINTAIN` pointing to the trusted operator. Use a development build reporting `protection_original_group=1` from `"$maint" protection --original-group-version`.

**Register every schedule.** Applying a policy with `originals` registers its private state directory. During an upgrade, update all operators together. Run `protection tick STATE` once for every existing active schedule, including those between exports. A legacy schedule joins on this first tick. Status checks are read-only. Inventory all legacy schedules yourself before allowing collection. The operator cannot discover directories that have never registered.

The [registry](../tools/maintenance/original_registry.blood) records fingerprints in `hc-original-schedules.json` and a matching `hc-original-schedules.head` in the original directory. Keep both private and preserve every registered state directory. An interrupted registration can leave a pending claim. Retry with the same state directory and reviewed policy. Never rebuild these files from a subset or erase them to force collection. They belong to the live store. Restores of selected original versions do not copy them.

Up to 16 schedules can protect the store at once. Cancelling stops exports and leaves the claim in place. A stopped, cancelled or failed member blocks collection. Resume and verify it or [retire a cancelled schedule](#retire-a-cancelled-schedule) after checking its successor. If neither is possible, keep the original. A [branch hold](#hold-originals-for-a-branch) on any schedule blocks collection of the selected uploads. Keep the file if unregistered readers rely on it.

**Verify coverage.** For a rehearsal, start a fresh [fictional download](#rehearse-with-a-fictional-download). Stop before the single-state collection step. Repeat both exports with a second private state directory, vault and key, using the same `$root/archive`, `$root/next`, status files and originals alias. Keep all primary and replica aliases available. Each schedule needs a verified terminal export covering retirement, a rotated successor excluding the retired version, a current journal matching the closed source and any required replica. The single-state commands refuse a shared store.

**Define the group.** Use an owner-only regular file of up to 64 KiB outside the object directory. List every state directory once with its canonical absolute path. The first holds the receipt. This example uses two existing state directories.

```sh
umask 077
jq -n --arg a "$state" --arg b "$work/second" '{version:1,states:[$a,$b]}' > "$work/group.json"
"$maint" protection original-group-plan "$work/group.json" "$root/db" 7 1 > "$work/group-plan.json"
"$maint" protection original-group-preview "$work/group.json" "$root/db" 7 1 > "$work/group-preview.json"
jq '{project,upload,object,revision,bytes,retired_at,eligible_at,schedules}' "$work/group-plan.json"
```

Confirm each destination, protected copy, replacement and required replica in file order. You can [review the preview in Studio](#review-recovery-copies-in-studio). The operator reopens each replacement and compares its published length, position and journal digest with the same locked source. It also checks that each retirement refers to the exact same original. The report counts the retired payload once, regardless of how many backups include it. This is a logical size. You can also [measure file allocation](#measure-file-allocation-before-removal) before collection.

**Collect after approval.** Keep timers suspended, the writer closed, the policies active and all inputs unchanged. A changed list, file identity, state, key binding or membership can invalidate a plan. If any required copy fails verification, preserve the original, fix the failed export or replica and review again.

```sh
approval=$(jq -er .approval "$work/group-plan.json")
"$maint" protection original-group-collect "$work/group.json" "$root/db" 7 1 "$approval" > "$work/group-result.json"
jq '{status,project,upload,bytes,schedules}' "$work/group-result.json"
```

Preserve `hc-original-group-7-1.json` in the first state directory. On interruption wait for the operator to exit, then retry the same command with the same file, order and approval. Only a confirmed `collected` receipt permits [owner quota release](../objects/README.md#retire-an-unlinked-version). The [recovery exercise](../roadmap/PROGRESS.md#collect-an-original-across-schedules) verified the earlier and later payloads from both schedules and from the second schedule’s replica with both primaries offline.

### Measure file allocation before removal

Use a native Linux build reporting `protection_space=1` from `"$maint" protection --space-version`. Choose the command for the operation under review. Each has the same arguments and verification steps as its corresponding preview. Use the same command under `vamp db protection` with the trusted operator configured.

| Before you remove | Command |
| --- | --- |
| One retired upload with a single schedule | `"$maint" protection original-space "$state" "$root/db" 7 1` |
| One upload protected by several schedules | `"$maint" protection original-group-space "$work/group.json" "$root/db" 7 1` |
| An older managed replica generation | `"$maint" protection replica-space "$state" managed "$receipts" "$generation"` |

These commands are read-only and return no approval. Paste the complete plain JSON into Studio’s [original review](../studio/backend/README.md#review-a-retired-original) or [replica review](../studio/backend/README.md#review-replica-retention) to compare allocation and length. Run them before any deletion, with timers paused. Original collection requires a closed writer. For a replica, [initialize managed retention](#manage-replica-retention) before the first transfer. An inventory or a portable receipt on its own cannot establish which files other generations still use.

| Report field | Interpretation |
| --- | --- |
| `original.bytes` | Length of one retired payload, counted once across all protecting schedules |
| `replica.bytes` | Encrypted file lengths exclusive to this generation, including any paired original archives |
| `replica.shared_bytes` | Lengths of encrypted files also used by retained generations |
| `allocated_bytes` | Allocation reported for the one live payload or the exclusive encrypted files |
| `shared_allocated_bytes` | Allocation for shared encrypted files in this generation, zero for an original |

The [operator](../tools/maintenance/file_space.blood) reads 512-byte block counts from the verified open files. Sparse files can have zero blocks. A 14-byte upload in the [local exercise](../roadmap/PROGRESS.md#measure-file-allocation-before-removal) occupied 4,096 bytes. An older replica shared every file with the next generation, so expiring it removed no ciphertext.

Allocation excludes directories, scratch, receipts and keys. Neither allocation nor file length guarantees a change in volume free space. Snapshots, shared extents and open readers can keep blocks in use. Check the storage provider’s own counters after an approved operation. Base owner quota release on the completed collection receipt and the original payload length. Keep the private plan and its approval separate from the public preview.

In a [Btrfs rehearsal](../roadmap/PROGRESS.md#expire-a-replica-with-a-reflink), an older generation was the only registered user of one encrypted file. A separate file clone still shared its disk blocks. After expiry the clone retained all 139,264 allocated bytes. When estimating savings, distinguish sharing among registered generations from sharing on the filesystem.

### Retire a cancelled schedule

Use retirement when a replacement schedule has taken over protection of the same journal and original directory. **Retirement is permanent.** To pause exports temporarily use `cancel` alone. Keep all original files and backup keys available. Upgrade every operator to a build reporting `protection_schedule=1` from `"$maint" protection --schedule-version`. The first retirement upgrades the membership registry to format 2.

1. Stop the timers and close the writer. Finish outstanding transfers, interrupted collections and expiry operations. Verify each surviving schedule against the closed journal. Keep the retiring state and its vault online. End any dependent branches or copy their files to independent storage before [releasing their holds](#hold-originals-for-a-branch).
2. Use the [group file](#collect-an-original-across-schedules) with all current members, including the departing state. **The first other entry is the successor.** Check its ongoing retention policy. The operator proves coverage of the history held today. A shorter future retention setting can shorten that history later.
3. Cancel the departing schedule and review the proposed handoff. The example retires `$state` in favor of `$work/second`. The same commands work under `vamp db protection`.

```sh
umask 077
"$maint" protection cancel "$state"
"$maint" protection schedule-plan "$work/group.json" "$root/db" "$state" > "$work/handoff.json"
jq 'del(.approval)' "$work/handoff.json"
```

Compare the two directory fingerprints, destination aliases, remaining schedule count, copy and receipt counts, successor interval, sequence and replica requirement. Separate schedules can use the same destination. The operator reopens the encrypted journals and originals, checks every retained lineage against the successor’s exact publication history and verifies required replicas. A mirrored member must hand off to a mirrored successor. An enrolled schedule that has never exported has no history to transfer.

Only after accepting the review, run the following command with the original group, order, directories and journal unchanged.

```sh
approval=$(jq -er .approval "$work/handoff.json")
"$maint" protection schedule-retire "$work/group.json" "$root/db" "$state" "$approval" > "$work/retired.json"
jq -e '.status == "retired"' "$work/retired.json"
```

**On interruption**, wait for the operator to exit and retry that exact command. Keep the original group file and directories until confirmation. A committed change can finish its acknowledgement even if the old vault is unavailable. An uncommitted change must still pass verification. A changed review requires a fresh plan. Never edit the registry to force a retry.

**After confirmation**, archive the departing state, encrypted copies, keys and original receipts together. Retirement leaves them intact. Its state directory cannot enroll again. Restart only the surviving timers. Write a new group file excluding the retired entry, or use the single-state commands if one schedule remains. Review collection again before deleting anything.

Preserve the registry, its head and every private `hc-schedule-retired-*.json` receipt in the original directory. They retain the IDs of completed collections even after the old state goes offline. Missing or changed receipts block collection. The [format](../spec/format.md#schedule-membership) supports 256 retirements per registry and 4,096 completed collection keys per archived schedule. Never roll back the registry and its head together. They cannot detect a coordinated rollback of trusted state. Inventory all schedules and reconcile their holds before resuming cleanup after a store restore.

### Hold originals for a branch

Use this when a **local, read-only branch** depends on the original files of an earlier publication. A hold reserves each upload visible in that database snapshot against physical collection. It supplies no credentials, grants no access, and creates no branch database. Keep the working journal and directories private. A branch must use its own isolated journal, credentials and writable storage. Never point a second writer at the parent’s media directory.

**Choose the snapshot.** Use a registered schedule with encrypted history and external originals. Check that `"$maint" protection --branch-version` prints `protection_branch=1`. The same five commands are available under `vamp db protection`. For a rehearsal, finish both exports in the [fictional download exercise](#rehearse-with-a-fictional-download). Stop before collection. Set `morning_ns` to the exact printed decimal value. Use a non-secret name beginning with a lowercase ASCII letter, with up to 48 lowercase letters, digits or hyphens in total.

```sh
umask 077
"$maint" protection branch-plan "$state" press-1 "$morning_ns" > "$work/hold.json"
jq '{branch,at_ns,sequence,copy_id,objects,bytes}' "$work/hold.json"
```

Check the requested UTC nanoseconds, selected journal sequence, copy ID, file count and payload bytes. The morning example has one 14-byte file at sequence 5. The operator verifies the encrypted timeline, restores that publication in private scratch space and checks the [selected versions](../objects/branch.blood) against the working store. An empty catalog, a missing or changed payload, an uncovered time or `latest` cannot authorize a hold. The count covers the whole snapshot across projects, including older revisions still in its catalog. A draft with additional references needs its own protection.

**Reserve the versions before use.** After approval, use the same arguments and review token. Confirm `held` before giving a reader access. List active holds on each schedule when investigating a blocked collection.

```sh
approval=$(jq -er .approval "$work/hold.json")
"$maint" protection branch-hold "$state" press-1 "$morning_ns" "$approval"
"$maint" protection branch-list "$state"
```

A schedule supports 16 active names, 4,096 total upload entries across holds and 1 GiB per point. A second hold on the same file counts as another entry. Names belong to one schedule. Every registered schedule can prevent [collection](#collect-an-original-across-schedules). The private schedule ledger keeps holds across export, journal rotation, process restart and cancellation. Listing needs only that ledger. Release checks the destination and original directory bindings and needs no decryption key. A cancelled schedule still blocks collection even when its last hold ends. A hold does **not** extend retention of the encrypted export, protect an encryption key or replace an independent copy. Keep an adequate recovery window and its keys separately.

**Release after the last reader stops.** Stop the branch or verify its independent copy and switch every reader away from the shared store. The host must confirm this outside Hemocortex. Review the branch, time and copy again. A release removes one hold. It never removes a file or releases owner quota.

```sh
"$maint" protection branch-release-plan "$state" press-1 > "$work/release-hold.json"
jq '{branch,at_ns,sequence,copy_id,objects,bytes}' "$work/release-hold.json"
```

After approval, apply the release and confirm `released`.

```sh
approval=$(jq -er .approval "$work/release-hold.json")
"$maint" protection branch-release "$state" press-1 "$approval"
"$maint" protection branch-list "$state"
```

On a lost reply, retry the identical command before changing other holds. A hold can replay while it remains active. The schedule keeps the most recent release receipt until the next branch change. A reused name requires a fresh approval. If the result is uncertain, keep readers stopped and inspect the list before proceeding. After any change, start a **new collection review**. The original removal token stays invalid even after all holds end. The [16-branch rehearsal](../roadmap/PROGRESS.md#hold-originals-for-a-branch) shows how two versions of the same download behave.

### Expire a managed branch hold

Use a timed hold for a **trusted local read-only job** that uses the Hemocortex reader for every file access. Use a [manual hold](#hold-originals-for-a-branch) for a host that can continue reading shared files outside this API. [Daily expiry](#choose-when-daily-copies-expire) controls encrypted Daily copies. A branch deadline only ends the job’s access to selected working originals and allows its hold to be released.

Start with the two exports in the [fictional download exercise](#rehearse-with-a-fictional-download) before collection. Set `morning_ns` from the printed receipt and keep the destination, key and originals aliases. Check that `"$maint" protection --branch-lease-version` reports `protection_branch_lease=1`. Update the operator and Vamp CLI together before storing a timed hold.

**Review the deadline.** Supply the snapshot in UTC Unix **nanoseconds** and the deadline in UTC Unix **seconds**. Choose a future deadline within 365 days, no later than 9223372036. The example allows ten minutes for review and use.

```sh
expiry=$(($(date -u +%s) + 600))
"$maint" protection branch-lease-plan "$state" news "$morning_ns" "$expiry" > "$work/lease.json"
jq '{branch,at_ns,sequence,copy_id,objects,bytes,lease}' "$work/lease.json"
```

Check the publication, one 14-byte file at sequence 5 and `lease.expires_at`. After approval, use the same deadline. Confirm the held ID before opening the example job.

```sh
approval=$(jq -er .approval "$work/lease.json")
"$maint" protection branch-lease "$state" news "$morning_ns" "$expiry" "$approval" > "$work/held.json"
id=$(jq -er 'select(.status == "held") | .lease.id' "$work/held.json")
test "$id" = "$(jq -er .lease.id "$work/lease.json")" &&
  "$example" preview-download "$root" "$state" news "$id"
"$maint" protection branch-list "$state"
```

The [example reader](../examples/retire_download.blood) checks two seven-byte ranges under the fixture owner’s permissions. In an app, use [`hc_maintain.inspect_branch`](../tools/maintenance/branch_preview.blood) and provide a currently authorized object host. It restores the exact encrypted publication into private scratch, verifies the journal and original inventory and exposes a range reader to the callback. Only one such preview can use a lease at once. A host with its own isolated journal can use [`open_branch_reader`](../tools/maintenance/branch_reader.blood) and must close it when finished. A lease ID cannot authorize a user. The host owns cancellation, external side effects and any data it has already received. Avoid caching results outside the lease.

The reader checks wall and elapsed time around each read. At the deadline new reads stop. A running callback can still hold the shared media lock until it finishes or its process exits. The next `protection tick` attempts cleanup even between captures or on a cancelled schedule. Run it explicitly if the timer has stopped. To request only cleanup, use the following commands with the destination and originals aliases. They need no key.

```sh
"$maint" protection branch-reap "$state" | jq '{checked_at,expired}'
"$maint" protection branch-list "$state"
```

An empty `expired` list means no holds were released by this call. Check the active list. A reader on the shared store can block all due releases. A tick defers busy cleanup and a direct reap reports busy. Stop the reader and retry. For early release, use the [separate release review](#hold-originals-for-a-branch). Neither operation deletes working originals or changes owner quota. Get a fresh collection approval after any hold change.

**After a crash**, keep the schedule private. The operator checks the [reservation and its ownership record](../tools/maintenance/branch_scratch.blood) before removing abandoned plaintext on release. A missing or mismatched record, a replaced directory or an unexpected sibling blocks cleanup. Check the schedule status separately because a due capture can succeed even when cleanup reports an error. Keep the hold until an operator reconciles the files. Never point cleanup at a replacement directory. If history retention retires the export, a new preview of that point will fail even while its working originals are held. Keep the recovery window and keys for the full rehearsal.

## Rotate a healthy journal archive

**Embedded journals only.** Before hitting the 4,096-point or byte limit, quiesce writers and call `HistoryDb.rotate(new_directory, max_bytes, pin_ns)` or `HistoryOwner.rotate`. Use a fresh directory outside existing archives. The call holds the owner while it checks the old chain and builds a new full base. Allow the time and space for both. The pin budget applies to copying the live prefix. It cannot bound a blocked filesystem call or the subsequent validation.

Save the returned `previous` and `current` status documents independently. Keep the final old receipt and route subsequent status updates to the new chain. Resume writers only after securing the two receipts. A rotation error leaves the old recorder authoritative and can leave a partial new directory. A failure saving a receipt after a successful rotation requires reconciliation with the active owner before resuming. Never bridge a recorded gap or independent restart.

For a single schedule, follow [time retention across rotations](#retain-a-period-across-journal-rotations). To compare two independent schedules as shown below, use separate policy state directories and review each export. The first needs the terminal receipt from the rotation, the second can use any verified successor tip. Run and verify each policy. Preserve both keys. Use matching coverage for original files. An encrypted pair can be checked after the working journal and both archives are lost.

| Input for the [attachment exercise](#recover-a-story-with-external-originals) | First export | Second export |
| --- | --- | --- |
| Recorder example, run once in a fresh work directory | `"$example" --rotated-story "$work/demo"` | Same run |
| Archive | `$work/demo/history` | `$work/demo/next-history` |
| Status | `$work/demo/afternoon.json` | `$work/demo/status.json` |
| Private policy state | `$work/first` | `$work/second` |
| Originals alias | `media` | `media` |

Use the `id` values from the two verified ticks in the following commands. The lookup restores both encrypted windows into private scratch and checks their [shared publication](../spec/format.md#explicit-rotation). Budget for two simultaneous restore drills. For a general lookup, use the returned `source` to choose the state directory and the returned `id` with the same requested time. Use exact integer timestamps.

```sh
"$maint" history locate "$work/first" "$first_id" "$work/second" "$second_id" "$morning_ns"
"$maint" history recover "$work/first" "$first_id" "$morning_ns" "$work/morning"
"$maint" history locate "$work/first" "$first_id" "$work/second" "$second_id" "$afternoon_ns"
"$maint" history recover "$work/second" "$second_id" "$afternoon_ns" "$work/afternoon"
"$example" --read-object-story "$work/morning"
"$example" --read-object-story "$work/afternoon"
```

The matching development CLI accepts `vamp db history locate` with the same arguments and `VAMP_HC_MAINTAIN` set. For this fixture the morning selection uses the first window at sequence 23. The exact afternoon boundary selects the second at sequence 43. The later deletion at 45 remains separate. Keep both exports for as long as their times are required. Each policy manages only its own files. The loopback server still starts a new independent chain on restart. No automatic cross-chain expiry or off-host guarantee is implied.

### Review retention across a rotation

Choose the earliest time you need through the end of the second copy. Use exact UTC nanoseconds or `latest`. Both encrypted copies and their independent receipts and keys must be available. The command checks continuity, restores both copies privately and reports the effect of keeping just the second one. The development CLI accepts `vamp db history retention` with the same arguments.

```sh
"$maint" history retention "$work/first" "$first_id" "$work/second" "$second_id" "$morning_ns"
"$maint" history retention "$work/first" "$first_id" "$work/second" "$second_id" "$afternoon_ns"
```

- If `requires_first` is true, losing the first copy would leave part of the requested interval uncovered. At the boundary and later, the second full base covers the interval.
- `first_bytes` and `second_bytes` include encrypted history and any encrypted originals. `bytes_outside_window` is the size of the first encrypted files when they fall entirely outside the request. These lengths exclude receipts, storage overhead, other consumers and any storage-level sharing.
- With `originals` true, `shared_versions` and `shared_original_bytes` count the earlier committed versions present in both full exports. A version retired before or at the boundary is private to the earlier window. `additional_original_bytes` counts versions introduced in the later window, including any retired before its end. These are plaintext lengths. Identical content stored as two versions counts twice. A database-only pair reports zero for those counts.

This read-only report cannot authorize deletion. Review other retention commitments, dependencies and drills separately. A report for two windows says nothing about availability before the first base, after the second tip or on another host.

## Inspect jobs without starting a worker

Use a verified offline journal backup under a private writable parent. The operator restores a disposable sibling, reads a single project, handler and event version in a read-only transaction, then removes the scratch copy. This fictional example creates one ready and one delayed job in the same transaction as two articles.

```sh
umask 077
"$example" --job-activity "$work/publishing"
"$maint" worker activity "$work/publishing/backup" 8 publish 1 > "$work/jobs.json"
cat "$work/jobs.json"
```

The equivalent development command is `vamp db worker activity JOURNAL_BACKUP PROJECT HANDLER VERSION`. Paste the plain JSON into [Studio's worker activity review](../studio/backend/README.md#review-worker-activity). Readiness and lease expiry use the sampling time against the saved rows. Check the sample time before interpreting delays. The report covers the whole queue with details for up to 16 recent entries. It omits row IDs, event IDs and payloads. An empty scope can also mean an incorrect selector. No job is claimed or replayed. Inspect delivery receipts before deciding whether to retry an external effect.

## Recover one story in the example app

Use the [fixture host](../examples/story_repair.blood) only with the fictional databases created by `story-init`, `--object-story`, `--rotated-story`, `--retired-story`, `--gallery-story` or `--shared-gallery-story`. Select the earlier and working copies from one trusted history. The fixture does not establish that two unrelated input files have a common source. Its application code knows the owner, row permissions, revision rules, file formats and outgoing link. It handles a single deleted story, ID 3. It cannot repair arbitrary tables or grant access in another application.

In the [story exercise](#recover-a-story-after-replacing-its-cover), keep the morning and afternoon copies. After deletion, use a new command on the still-running fixture server to edit story 4. Save a trusted receipt and restore that later database into **a separate working directory**. Keep the original server and both earlier copies unchanged.

```sh
"$example" --server "$port" story-rename
cp "$status" "$work/current.json"
"$maint" history restore "$work/editions" "$work/current.json" latest "$work/working"
db="$work/working/database.hcx"
selected="$work/afternoon/database.hcx"
"$example" "$db" story-plan "$selected" > "$work/repair.json"
jq . "$work/repair.json"
```

Review the selected story, owner and revision. Expect linked story 4 at revision 2. The retired asset ID 1 stays retired. The app proposes ID 2 with cover version 2 and inline version 1. For the morning cover, choose the morning copy and generate a fresh review. Both inputs must be closed journals. Continue only with the intended selection.

```sh
approval=$(jq -er .approval "$work/repair.json")
"$example" "$db" story-apply "$selected" "$approval"
"$example" "$db" story-read
"$example" "$db" story-apply "$selected" "$approval"
```

Expect `recovered`, then story 3 at revision 9, then `replayed`. The [regression test](../examples/story_repair_tests.blood) checks the newer title on story 4. The first apply rechecks the current recovery permission, linked row, selection digest and destination. It atomically restores the row, original versions, remapped references and a receipt. An intervening write invalidates an unused approval. A committed retry returns the receipt without writing again. No jobs run. Real deployments still need their own current authorization, conflict handling and delivery controls.

Run `"$example" "$db" story-export` for the authorized [Portable Text subset](../schema/portable-text.md). The inline image now points to asset 2, version 1. The export contains structured references without the original bytes. Revoking access to the linked row also prevents export.

### Repair the article with a download

After [restoring the external originals](#recover-a-story-with-external-originals), use the latest encrypted publication as a working copy. Keep the earlier copy with the desired download. Here both stores contain the selected attachment as a published version. For a version retired from the working copy, use [the separate copy workflow](#repair-a-story-after-the-download-was-retired). A mismatched catalog or file blocks the repair.

```sh
"$maint" history recover "$state" "$id" latest "$work/working"
db="$work/working/database.hcx"
selected="$work/afternoon/database.hcx"
"$example" "$db" story-rename
"$example" "$db" story-preview "$selected" > "$work/preview.json"
"$example" "$db" story-plan "$selected" > "$work/repair.json"
jq . "$work/repair.json"
```

Open the [story preview in Studio](../studio/backend/README.md#preview-a-story-repair) with `preview.json`. Compare the displayed review ID with `review_id` in the private plan. Stop if they differ. Review the attachment ID, version, size and digest as well as the story revision and linked row. Apply the approval from this review only.

```sh
approval=$(jq -er .approval "$work/repair.json")
"$example" "$db" story-apply "$selected" "$approval"
"$example" --read-object-story "$work/working"
"$example" --check-story-reader "$work/afternoon"
"$example" --check-story-reader "$work/working"
"$example" "$db" story-apply "$selected" "$approval"
```

In the current fixture the first reader check prints `visible=true`. The second prints `visible=false`. Principal 23 could read shared titles in the afternoon. That share was withdrawn before deletion. The restored story respects current membership and read shares. These commands require an attachment exercise created with the current access tables. Older fixtures missing membership evidence cannot authorize an attachment repair.

The [attachment check](../examples/download_repair.blood) verifies the selected file in both stores in bounded blocks under the fictional owner's permissions. The application reuses that exact version in the same transaction as the row, cover, rich text and receipt. It leaves other versions, later titles and the working outbox alone. The retry returns `replayed`. No historical jobs are copied. The [test](../examples/download_repair_tests.blood) also removes each file separately and checks the rejected operation leaves the target unchanged.

### Repair a story after the download was retired

Use this [fictional example](../examples/object_story.blood) to retrieve a deleted story when the working copy has **no external files left**. It records a morning and afternoon download, withdraws reader 23's share, deletes story 3, retires both files and edits linked story 4. The backup includes the retired bytes because both versions were published within its window.

Start with a fresh private absolute `work` directory and the two development binaries from [Try one backup](#try-one-backup). To include ordered images, follow the [gallery variation](#recover-an-ordered-gallery) from the start. Run the following only with disposable data. The key, receipts and encrypted files reside on one machine for this exercise.

```sh
umask 077
state="$work/state"
demo="$work/demo"
policy="$work/policy.json"
mkdir -m 700 "$state" "$work/vault"
export HC_BACKUP_DEST_OFFSITE="$work/vault"
export HC_BACKUP_KEY_BACKUP_KEY="$work/backup.key"
export HC_BACKUP_ORIGINALS_MEDIA="$demo/objects"
head -c 32 /dev/urandom > "$HC_BACKUP_KEY_BACKUP_KEY"
"$example" --retired-story "$demo" > "$work/times"
printf '%s\n' '{"version":1,"destination":"offsite","keyRef":"backup-key","intervalSeconds":300,"retainCopies":7,"originals":"media"}' > "$policy"
"$maint" protection plan "$policy" "$demo/history" "$demo/status.json" "$state" > "$work/schedule.json"
jq . "$work/schedule.json"
```

Confirm project 8 and the private originals directory. Approve the schedule and verify the export before taking the fixture offline.

```sh
approval=$(jq -er .approval "$work/schedule.json")
"$maint" protection apply "$policy" "$demo/history" "$demo/status.json" "$state" "$approval"
"$maint" protection tick "$state" > "$work/copy.json"
jq -e '.status == "verified" and (.checks | index("external_originals") != null)' "$work/copy.json"
id=$(jq -er .id "$work/copy.json")
mv "$demo" "$work/offline"
unset HC_BACKUP_ORIGINALS_MEDIA
```

Restore the afternoon edition and the latest state separately. Extract the timestamp as text to preserve all nanoseconds. To select the morning edition in a separate rehearsal, use `morning_ns` instead.

```sh
at=$(bgrep -o 'afternoon_ns=[0-9]*' "$work/times" | cut -d= -f2)
"$maint" history recover "$state" "$id" "$at" "$work/selected"
"$maint" history recover "$state" "$id" latest "$work/working"
db="$work/working/database.hcx"
selected="$work/selected/database.hcx"
"$example" "$db" story-preview "$selected" > "$work/preview.json"
"$example" "$db" story-plan "$selected" > "$work/repair.json"
jq . "$work/repair.json"
```

Submit only `preview.json` to [Studio](../studio/backend/README.md#preview-a-story-repair). Compare its review ID with `review_id` in the private plan. Confirm these changes before applying.

| Selection | Working copy after repair |
| --- | --- |
| Story 3, revision 4 | Revision 9. Linked story 4 keeps the later title and revision 2. |
| Cover and inline image | Image ID 2, cover version 2 and inline version 1. |
| File 1, revision 2 | File 3, revision 1. The 1,114,112-byte copy requires additional quota. Both retired versions remain unavailable. |
| Earlier reader and jobs | Reader 23 stays denied. The repair queues one new `story_recovered` event. Dispatch stays disabled. |

```sh
approval=$(jq -er .approval "$work/repair.json")
"$example" "$db" story-apply "$selected" "$approval"
"$example" --read-object-story "$work/working"
"$example" --check-story-reader "$work/working"
"$example" "$db" story-apply "$selected" "$approval"
"$maint" backup "$db" "$work/inspection"
"$maint" worker activity "$work/inspection" 8 story_recovered 1
```

Expect `recovered`, attachment ID 3, `visible=false`, then `replayed`. The last command should report one pending event and zero attempts. The inspection backup contains only SQL. Keep the verified encrypted pair and keys for full recovery.

**If interrupted**, keep the target offline and retry the exact apply command with the same approval and source. The [application](../examples/story_intent.blood) first commits a private reservation. The next transaction publishes the verified file, application rows, links, new event and receipt together. A private partial or sealed file may remain after a failure. A preview cannot resume it. An apply retry can reopen an unpublished journal tail through normal owner recovery. [Process tests](../examples/story_restart_tests.blood) cover all three sync boundaries.

Stop if a permission, directory, input or unrelated row changed. Preserve the failed copy for inspection, restore into another new directory and review again. Never substitute a file by name, reuse a retired ID, expose an incomplete target or enable delivery during the drill. This exercise does not switch a production writer.

### Recover an ordered gallery

In a **new** private work directory, follow [the retired download exercise](#repair-a-story-after-the-download-was-retired). When creating the fictional archive, replace the `--retired-story` command with this one.

```sh
"$example" --gallery-story "$demo" > "$work/times"
```

The morning story uses the same moon image twice, with different framing. The afternoon editor moves the harbor image to the front, changes the close-up crop and replaces the cover and one gallery use. The close-up and the image inside the body still point to the earlier moon. Changing the download link and the affected images now commits as one edit. A point in an older archive that combines the new cover with the old download fails review. Choose a complete edition.

Before applying, inspect `preview.json` in [Studio](../studio/backend/README.md#preview-a-story-repair) and compare its review ID with the private plan. For the afternoon edition check these three entries in order.

| Key | Source image and version | New image and version | Detail to check |
| --- | --- | --- | --- |
| `harbor` | 2 v1 | 4 v1 | Caption “Before the tide” |
| `close` | 1 v1 | 3 v1 | Crop starts at 2000, 3000. Focus is 3500, 4000. |
| `first` | 1 v2 | 3 v2 | Caption “At dusk” and the same version as the cover |

Each use keeps its own key, alt text, caption, crop and focal point. Coordinates use ten-thousandths of the original size. Image IDs and external file IDs belong to separate catalogs. The download also gets ID 3, at version 1.

The afternoon selection is revision 6, the deletion record is revision 9 and the restored story is revision 13. The app reader prints `gallery=3`. The queue, reader denial and retry checks are the same as in the download exercise. Continue with the key rotation below to select morning revision 4. Its keys are `first`, `harbor`, `close`, all at version 1. Check that the two moon placements share new image 3 and keep different framing.

The [selection helper](../assets/README.md#recover-selected-inline-originals) handles small SQL originals. By default it requires retired IDs in the working copy. Selected revisions for each image must start at 1 without gaps. The example uses a fixed owner, one cover, one inline image and one gallery. Version 3 accepts at most 32 gallery entries within 16 KiB of preview JSON. Keep both databases private throughout.

### Preserve a newer cover on another story

Use the same [gallery exercise](#recover-an-ordered-gallery) in a new directory. Start it with this archive command.

```sh
"$example" --shared-gallery-story "$demo" > "$work/times"
```

Both stories used the same harbor image at version 1. After story 3 was deleted, the editor of story 4 replaced the harbor cover and renamed the story *Harbor at dusk*. Check these differences in the preview.

- The linked story is now at revision 3. The `harbor` entry says **Reuse image 2, version 1** and **Keep latest version 2**. The repair links the old version of image 2 in the gallery and leaves story 4's newer cover and title alone.
- The moon image still moves from ID 1 to 3. There is no fourth image. The external download uses file 3 as in the first exercise.

The [example host](../examples/story_gallery.blood) checks the current owner's access to the linked cover. It supplies that exact version as the approved current version. The catalog checks the earlier version's metadata and bytes in the working copy during review and publication. If another edit replaces the linked cover, review again. A detached cover, changed historical original or inaccessible row blocks reuse. Keep the working copy private and leave dispatch disabled.

### Repeat the repair after key rotation

Use the same disposable exercise. Temporarily bring its original archive and files back to export a second encrypted copy. Keep the first key intact for its existing receipts. A new key cannot decrypt an older export.

```sh
mv "$work/offline" "$demo"
export HC_BACKUP_ORIGINALS_MEDIA="$demo/objects"
export HC_BACKUP_KEY_ROTATED="$work/rotated.key"
head -c 32 /dev/urandom > "$HC_BACKUP_KEY_ROTATED"
jq '.keyRef = "rotated"' "$policy" > "$work/rotated.json"
"$maint" protection plan "$work/rotated.json" "$demo/history" "$demo/status.json" "$state" > "$work/key-plan.json"
jq . "$work/key-plan.json"
```

Check that project 8 and the originals directory are unchanged, the key alias is `rotated` and the earlier copy will remain available. After approval, use a subshell to check recovery with access to the new key alone.

```sh
approval=$(jq -er .approval "$work/key-plan.json")
"$maint" protection apply "$work/rotated.json" "$demo/history" "$demo/status.json" "$state" "$approval"
"$maint" protection tick "$state" > "$work/rotated-copy.json"
new_id=$(jq -er 'select(.status == "verified") | .id' "$work/rotated-copy.json")
test "$id" != "$new_id"
mv "$demo" "$work/offline"
unset HC_BACKUP_ORIGINALS_MEDIA
(
  unset HC_BACKUP_KEY_BACKUP_KEY
  at=$(bgrep -o 'morning_ns=[0-9]*' "$work/times" | cut -d= -f2)
  "$maint" history recover "$state" "$new_id" "$at" "$work/morning"
  "$maint" history recover "$state" "$new_id" latest "$work/second"
  "$maint" protection drill "$state" 3600 300
)
db="$work/second/database.hcx"
selected="$work/morning/database.hcx"
"$example" "$db" story-preview "$selected" > "$work/morning-preview.json"
"$example" "$db" story-plan "$selected" > "$work/morning-plan.json"
jq . "$work/morning-plan.json"
```

Review this selection separately. This time the cover and the download are both version 1. Expect the same linked story revision and a different review ID. A drill with the recorder offline reports unmeasured lag.

```sh
approval=$(jq -er .approval "$work/morning-plan.json")
"$example" "$db" story-apply "$selected" "$approval"
"$example" --read-object-story "$work/second"
"$example" --check-story-reader "$work/second"
"$example" "$db" story-apply "$selected" "$approval"
```

Keep both keys available for the schedule. Reviewing the whole retained timeline requires the keys for all of its exports.

### Protect the repaired copy

For a second rehearsal, keep the working copy isolated from other applications. Start a [new recorder](#recover-a-live-journal-at-a-recorded-time) on `$work/second/database.hcx` with fresh archive and status directories. [Plan and apply another schedule](#schedule-encrypted-history-exports) with a new state directory, an empty destination, the rotated key and `HC_BACKUP_ORIGINALS_MEDIA="$work/second/objects"`. Retain the previous schedule separately. Never point an existing schedule at a replacement database.

Run a tick and confirm the repaired sequence with one external original. The current retired download and both gallery examples reach sequence 51. Stop this test recorder. Recover the new export into another empty directory. Use `--read-object-story` and `--check-story-reader` on the result. Expect file 3 at version 1, reader 23 denied and [one pending event](#inspect-jobs-without-starting-a-worker) with zero attempts. An unchanged recovery receipt can resolve a retry without creating a second event. This rehearsal does not transfer live traffic.

## What is in a logical backup

The [backup implementation](../engine/backup.blood) locks a regular journal for exclusive use, checks the header against its marker and syncs the observed directory decision. It leaves the source bytes intact, including any tail beyond the committed offset. The archive uses three fixed names.

| File | Contents and checks |
| --- | --- |
| `checkpoint.bin` | Checked commit position and a [deterministic checkpoint](../engine/backup_checkpoint.blood) of the DDL, identity counters, typed records and ordered index entries. Large rows can span several transactions. |
| `committed.wal` | Original journal header and every complete frame up to the marker. The SQL engine requires this history for replay. Unpublished trailing bytes stay behind. |
| `manifest.json` | Last file written. Archive version, original journal format, committed sequence, byte counts, table, record and physical index counts and SHA-256 digests of both binary files. Keep its exact bytes, including the newline. |

Every record must satisfy its schema, checks and references. Each declared key and index must have an order covering all rows once, sorted by key and ordinal with uniqueness where required. Verification replays the committed history, recreates the checkpoint and compares it byte for byte. Restore verifies the archive **before** reserving the target, then repeats the comparison on the synced copy before publishing its head. A version 1 archive restores a version 1 file and marker. Version 2 restores a journal and its entire sibling `.head` directory.

The digests detect accidental changes. An archive and a matching manifest from an untrusted source cannot establish authenticity. Keep a separately trusted capture receipt. The source, parents and archive must remain private and stable during maintenance. The tool refuses links along the paths, existing destinations and new directories directly inside reserved marker, database or backup metadata. It creates a private destination rather than merging with an empty directory. Keep unrelated files out of all database and backup directories.

Budget for the committed journal, materialized checkpoint, manifest and filesystem overhead on the backup volume, plus the restored journal and marker at the destination. During verification the SQL catalog is in memory. Verification time scales with the entire history. This backup does not truncate the live journal. The checkpoint witnesses its logical contents and cannot replace the WAL. Keep both.

## Upgrade and rollback

The [fixture](../test/fixtures/) came from an older build with two likes and a single match. Restore the old format first. Change only that copy.

```sh
cp test/fixtures/likes-v1.bin "$work/old.hcx"
cp test/fixtures/likes-v1-head.bin "$work/old.hcx.head"
"$maint" backup "$work/old.hcx" "$work/original" > "$work/old.json"
"$maint" restore "$work/original" "$work/rollback" > "$work/old-copy.json"
cmp "$work/old.json" "$work/old-copy.json"
"$maint" upgrade-v1 "$work/rollback/database.hcx" "$work/upgraded"
"$example" "$work/upgraded/database.hcx" read
cmp test/fixtures/likes-v1.bin "$work/old.hcx"
cmp test/fixtures/likes-v1-head.bin "$work/old.hcx.head"
cmp "$work/old.hcx" "$work/rollback/database.hcx"
cmp "$work/old.hcx.head" "$work/rollback/database.hcx.head"
```

Expect transaction 4, three tables, four records, three orders, two likes and one match. The [conversion](../engine/copy_v1.blood) preserves committed frames and produces a new version 2 header and marker. Unknown newer headers fail closed. There is no automatic downgrade.

Before allowing writes on a replacement, compare the captured transaction, known request IDs, application records and access rules. If validation fails while writes are paused, keep the old database and reopen it with the compatible build. If writes have resumed, pause them again, retain a verified copy of the **new** state and reconcile every later acknowledged or uncertain request against receipts and base records. A sequence alone cannot recover those requests. Reapply only confirmed missing operations through a compatible application with stable IDs, then verify counts and permissions. If an operation cannot be accounted for, stop the cutover. Do not discard a newer database, guess which marker belongs to it or replay unknown commits blindly.

## Checkpoint the experimental page store

Use a separate directory and its known nonzero identity. Stop each server with Ctrl+C after its readiness line before proceeding to the next command.

```sh
"$server" --create-pages "$work/pages" 74 0
"$maint" backup-pages "$work/pages" 74 "$work/pages-snapshot"
"$maint" restore-pages "$work/pages-snapshot" 74 "$work/pages-recovered"
"$server" --pages "$work/pages-recovered" 74 0
```

The [page backup](../engine/page_backup.blood) is for a SQL-only page tree. A normal recovery and checkpoint under exclusive ownership can advance the source generation. The committed sequence and SQL state must stay the same. The checkpoint absorbs the entire committed suffix, so the archive contains `image.hcp`, the exact `commit.hch` boundary and a 72-byte `manifest.hcb` seal. The seal binds the identity, generation, commit sequence, image length, canonical boundary and image bytes. Restore checks the image, builds a new empty log, walks the tree and validates the catalog before atomically publishing a boundary. Both commands report the same identity and sequence. Use a disposable restore and open it to verify this archive. Logical `verify` only accepts journal backups.

## Recovery evidence and limits

The [three app replays](../bench/journeys/RESTORE.md) read the recovered copy in both modes and checked the captured position again afterwards. The [bounded pressure runs](pressure.md) exercised full storage, a pinned reader, admission limits and session churn in six isolated Linux environments. All recovered through sequence 2, retried once and reopened at sequence 3 with 1,028,096 bytes available on a 1 MiB test volume. Those numbers are specific to that fixture and filesystem.

A [short mixed workload](../test/soak_tests.blood) covers 96 committed operations, 24 rollbacks, six checkpoints and cold restores. The [24-hour workload and longer pressure trials](pressure.md#proposed-endurance-run) remain proposals. There is no production rollout, online snapshot support or evidence of hardware power-loss survival.
