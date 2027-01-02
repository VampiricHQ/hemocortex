# Hemocortex Studio backend mode

[Hemocortex Studio](../README.md) is an open-source [MIT-licensed](../../LICENSE) database GUI. Backend mode adds a project API, app users, file storage and access policies to a dedicated Hemocortex database. The [raw table editor](../README.md#choose-a-database) works directly with your application's existing tables and SQL. Both run locally in the same `hc_studio` executable.

## Run a disposable sandbox

The [app walkthrough](../../docs/app-clients.md#try-a-disposable-backend) starts project 2 with client 1, an exact loopback app origin, owner-only `notes` and public-read `posts`. Both use text bodies. Notes also have an exposed optional boolean `done` field. Every run starts with zero rows and users.

For automation, use a development build of Vamp and Studio. Omit the port for an ephemeral listener.

```sh
vamp db studio --sandbox --app-origin http://localhost:3000 --approve-test-users --json
```

Wait for one JSON line on standard error. For example, a sandbox listening on port 45217 reports

```json
{"event":"ready","mode":"sandbox","url":"http://127.0.0.1:45217/api/v1/2","client":1,"origin":"http://localhost:3000","approve_test_users":true}
```

Pass `url`, `client` and `origin` to the test process as `HEMOCORTEX_URL`, `HEMOCORTEX_CLIENT_ID` and `HEMOCORTEX_APP_ORIGIN`. A successful registration check at `GET /api/v1/2/connect` for this client returns `X-Hemocortex-Sandbox: approve-test-users` or `manual`. The packaged demos require the former before creating data. The header is a response marker and grants no access.

The JSON launcher skips the browser and omits the owner key. Standard output carries the final CLI result on exit. For interactive use, omit `--json` and keep the terminal notice private.

- **Sign-in.** Approval is manual by default. With `--approve-test-users`, anyone who can reach the sandbox can sign in as any fictional `.test` user on the original registration. The API still issues a single-use ticket and requires an exchange. Recovery, other clients and staging projects still require owner approval. This flag is unavailable on persistent backends and Cloud.
- **Your schema.** Pass `--schema PATH --access PATH` together to replace the samples. Use complete, matching private v1 exports. Both files can contain hidden names. Only their definitions and permissions are loaded. A partial access file, different field type, unsupported policy or unreadable file stops launch before readiness. Relative paths start at the calling directory.
- **Lifetime.** Studio creates a private temporary directory. It rejects `--database` and `--mcp` in this mode. Send SIGINT or SIGTERM to Vamp and wait for exit before reusing a port. The journal and its head directory are removed after the listener stops, including on ordinary startup errors. A forced kill or machine crash can leave temporary files. A new run never reuses them.

## Prepare a backup policy

In standalone Studio, choose **Backup policy**. The Daily form prepares an [offline schedule](../../docs/operations.md#schedule-encrypted-offline-backups). The database must be closed during each capture.

Set **Daily copies to keep** to the minimum number of newest verified copies. Leave **Minimum age in days** blank for a count-only policy. To keep recent copies as well, enter 1 to 365 whole days. For example, with 7 copies and 30 days, the operator keeps every copy younger than 30 days and at least the newest 7 verified copies, even after missed runs. Each day is 24 hours. A copy outside both limits can expire only after the operator verifies a fresh replacement.

Choose **Preview policy** to review both limits, then edit or download the file. Clearing the age field omits `retainDays` from the version 1 policy. The download does not activate a schedule.

If a journal history recorder is already running, choose **Set up encrypted history copies**. Enter the destination and key aliases, the interval in seconds (60 to 86,400) and how many complete copies to keep (1 to 64). To include completed files from a local object store, add its originals alias. A blank field excludes external bytes. Review the summary, edit if needed, then download the JSON.

Leave **Retention in seconds** blank to keep copies by count alone. For a seven-day window, enter `604800`. The optional `retainSeconds` field accepts whole seconds from 60 through 31,536,000. Clear the field to omit it from the version 1 policy. An explicit JSON `null` is invalid.

With a duration, `retainCopies` sets the minimum number of newest verified copies to keep. The operator also keeps the final verified copy of each earlier rotation needed to cover the period ending at the latest verified publication. When the period starts exactly at a rotation boundary, the newer base covers it. The limit is 64 retained copies in total.

To [follow numbered server windows](../../docs/operations.md#retain-a-period-across-journal-rotations), enter the server's window limit (2 through 64) with a duration. Start the operator plan at archive `1` and receipt `1.json`. Each tick can advance more than one window and retire additional copies. Leave the field empty for manual handoff.

Before manually switching to a [new archive](../../docs/operations.md#rotate-a-healthy-journal-archive), confirm the final export matches the old archive’s exact terminal receipt. Review and apply the new archive plan on the operator host. Check `hc_maintain protection timeline STATE latest` for actual coverage, which can be shorter than the requested duration. Monitor missed runs, gaps and recorder capacity. A retention period guarantees neither off-host storage nor a limit on data loss.

### Schedule a replica

Leave both fields in **Optional replica** blank to keep the existing single-destination policy format. To replicate encrypted history and any included originals, enter both **Replica destination alias** (`replicaDestination`) and **Replica receipts alias** (`replicaReceipts`). The replica destination must differ from the primary destination.

The two replica aliases can share a name because the operator resolves them separately. For example, entering `mirror` in both fields uses `HC_BACKUP_DEST_MIRROR` for encrypted files and `HC_BACKUP_RECEIPTS_MIRROR` for trusted receipts. Configure separate, private directories on the operator host. Keep the receipts and all necessary keys accessible independently of the primary. Separate directories alone cannot establish that the storage is off-host.

A pending replica blocks primary expiry until verification succeeds. Clearing the form cannot cancel an outstanding replication obligation. The primary schedule leaves older replica generations in place. Manage their retention separately, accounting for files shared by multiple generations.

The downloaded file contains storage aliases. Keep keys and paths on the operator host. Studio cannot activate a schedule. Follow the [history export guide](../../docs/operations.md#schedule-encrypted-history-exports) to review the physical database, apply the exact plan and check the first verified receipt. Both forms cover all projects on the selected database.

### Review replica retention

Open **Encrypted history copies → Review replica retention** as the local owner. Follow the [managed retention guide](../../docs/operations.md#manage-replica-retention) to choose a generation. On the operator host run `hc_maintain protection replica-preview STATE DESTINATION RECEIPTS GENERATION` or the corresponding `vamp db protection replica-preview` command. Use plain JSON output. Keep the separate approval, keys, manifests and paths on the operator host.

Paste the preview (up to 4 KiB) and optionally enter the exact UTC nanosecond timestamp of an edit. Choose **Review coverage**. Compare the older and replacement intervals, the files exclusive to the older generation and the bytes shared with other generations. The time check includes both endpoints. A point outside the replacement may still be available in another generation.

To see disk allocation, run `hc_maintain protection replica-space STATE DESTINATION RECEIPTS GENERATION` or `vamp db protection replica-space` with the same arguments. Paste the complete plain JSON report (up to 20 KiB) into the same field. It includes the preview. **Disk allocation** shows allocated bytes for files selected for removal separately from files that retained generations still reference. The shared files stay in place.

Studio checks the supplied report in memory. It cannot inspect live storage, approve retirement or remove files. Recheck the chosen point with the operator before applying a decision.

### Review a retired original

Open **Backup policy → Set up encrypted history copies → Review a retired original**. On the trusted operator host, [prepare a preview](../../docs/operations.md#review-recovery-copies-in-studio) with `vamp db protection original-preview` for one schedule or `vamp db protection original-group-preview` for [a shared store](../../docs/operations.md#collect-an-original-across-schedules). Paste only the plain preview JSON, up to 16 KiB, and select **Review recovery copies**.

For the local file’s disk allocation, use `vamp db protection original-space STATE JOURNAL PROJECT UPLOAD` or `vamp db protection original-group-space GROUP_FILE JOURNAL PROJECT UPLOAD`. The same commands work with `hc_maintain` in place of `vamp db`. Paste the complete plain JSON report (up to 20 KiB) into **Original preview JSON**. It already includes all the recovery copies. The allocation belongs to the one retired file, even when several schedules protect it.

Both reviews display exact byte counts. The operator measures disk allocation in 512-byte units. A sparse file can occupy fewer bytes than its length, while a small file may use an entire block. Snapshots and filesystem sharing can keep blocks in use after removal. Check the filesystem separately to measure how much free space changed.

Confirm the project, upload, object revision, payload size and end of the grace period. Each protected copy includes the retired version. Its replacement excludes it. Check each pair and its replica status against the operator’s fresh preview, in group file order. A review ID identifies the decision. Studio cannot approve collection or release quota. Keep paths, group files, private plans, approvals and keys on the operator host.

## Review Daily expiry

In standalone Studio, open **Backup policy → Review Daily expiry**. On the operator host, export the [per-copy forecast](../../docs/operations.md#see-when-each-daily-copy-could-expire) with the development CLI.

```sh
vamp db backup expiry "$state"
```

Paste one line at a time and choose **Review expiry**. Each line holds 1–128 consecutive entries in capture order, up to 24 KiB. All lines come from one status read. Keep the full status, private plan, approvals and keys on the operator host.

With the standalone operator, use `hc_maintain policy status "$state" | jq -c '.retention | range(0; length; 128) as $i | .[$i:$i+128]'`. Before the first successful capture there is nothing to review.

Each entry shows the full copy ID, how many newer copies exist, how many more are needed to satisfy the count and the UTC date the age protection ends. **Projected expiry** assumes each scheduled replacement succeeds on time. Zero additional copies means the count is satisfied. The operator still verifies a fresh replacement before deleting anything. **No forecast** means a date is unavailable. Check for cancellation, a late run, a full receipt list or pending cleanup.

Studio [checks the supplied figures](local/daily_expiry_tests.blood) in memory. It cannot verify that a report is current, schedule a backup or approve expiry. Review the latest status on the operator host before taking action.

## Inspect redacted query reports

In standalone Studio, sign in as the local owner and choose **PostgreSQL review → Inspect query reports**. Use the [snapshot diagnostics guide](../../docs/query-diagnostics.md) to prepare reports privately on the operator host.

```sh
hc_maintain explain plan JOURNAL_BACKUP SELECT_FILE
hc_maintain explain analyze JOURNAL_BACKUP SELECT_FILE
```

Paste one JSON result into **Query report JSON** and choose **Review reports**. Each report can contain up to 4 KiB. A plan estimates the access path and candidate upper bound. An analysis measures a bounded read on the saved snapshot. It reports visits, rows returned, probes, index steps, peak stage bytes and read time.

To compare two analyses, paste the first in **Query report JSON** and the second in **After analysis JSON**. For an index trial, extract the individual reports with `jq -c .before` and `jq -c .after`. The inspector accepts the two reports separately. A plan cannot substitute for either measurement.

Comparisons require matching query shapes. Literal values can change without changing the shape. Check the source, inputs and returned values independently, even if row counts match. The [inspector](local/query_inspection.blood) cannot verify the backup’s origin. It runs no database operations and saves no report. Keep SQL files, paths, credentials and raw results on the operator host.

## Review worker activity

Sign in as the standalone owner and choose **Backup policy → Review worker activity**. On the operator host, run the following command against a private offline journal backup, supplying the project ID, handler name and event version.

```sh
hc_maintain worker activity JOURNAL_BACKUP PROJECT HANDLER VERSION
```

Paste only the JSON report into **Worker activity JSON** and choose **Review report**. The [inspector](local/worker_activity.blood) accepts up to 4 KiB. It checks the report for consistency without opening a database, running a worker, claiming jobs, advancing a schedule or replaying deliveries.

- **Queue summary** shows counts for the entire selected queue. The oldest unfinished age includes dead letters. **Recent jobs** shows up to the newest 16 entries in descending sequence order.
- **Schedules and delivery limits** shows the earliest reported job and schedule deadlines in UTC. A leased job may complete before its possible retry. If active schedules show no next tick, check for an unfinished earlier occurrence.
- **What to inspect** flags dead letters, expired leases and pending jobs. Compare the reported sequences with worker logs, permission decisions and receiver acknowledgements. An effect may have happened even when a lease expired.

All times and ages refer to the imported sample. The report cannot establish the backup’s origin or the current state of a running worker. Keep backup paths, keys and payloads out of the form. See the [local worker guide](../../jobs/README.md) for delivery and retry behavior.

## Review protection lag

Choose **Backup policy → Set up encrypted history copies → Review protection lag** as the standalone owner. Run `hc_maintain protection lag STATE 300` on the operator host with the trusted schedule directory. The last argument sets the goal in seconds. Paste only the JSON report into **Protection lag JSON** and select **Review lag**. The [read-only form](local/protection_lag.blood) accepts up to 4 KiB. Keep keys, paths and private receipts on the operator host.

The report compares the latest recorded journal sequence with the receipt for the primary or, when required, the last completed replica transfer. Lag measures the age of the oldest publication still awaiting protection. A new history window can start at the same sequence. Check the pending count even if the lag is zero because publications can share a timestamp.

**Needs attention** appears when the schedule is inactive, a replica transfer is pending, or the goal was missed or could not be measured. **Unmeasured** means there is no reliable lag value for this sample. Follow the reported reason and take a fresh sample.

Studio checks the figures without saving the report or opening a database. The sample relies on trusted receipts. Check writer health and client acknowledgements separately, and use a [restore drill](#review-a-restore-drill) to check the backup itself. The lag command does not reopen the replica files.

## Review a restore drill

Select **Backup policy → Set up encrypted history copies → Review a restore drill**. On the operator host, [run the timed drill](../../docs/operations.md#measure-a-restore-and-the-recorded-backlog). Paste its JSON output into the owner form. The sample shows the protected time, journal sequence, encrypted sizes, reported checks and both recovery goals.

**Unmeasured** means the operation could not establish the recorded backlog. Check that the recorder is running and its status and archive still match. Studio validates the figures and never initiates recovery from an imported report. Use the operator to verify the actual backup.

## Find deleted rows

As the owner, open **Backup policy → Set up encrypted history copies → Find deleted rows**. On the trusted operator host, [compare two backups](../../docs/operations.md#find-deleted-studio-rows) using `vamp db recovery row-list` or `hc_maintain recovery row-list`. Paste only the plain comparison JSON (up to 16 KiB) and select **Review deleted rows**. Keep title files, private plans and approvals on the host.

Check the project, table, sequences, totals and comparison ID against fresh operator output. Titles can match more than one row. Confirm the original ID and revision before opening **Plan recovery of row** for a candidate. A public table exposes the recovered title, body and enabled fields to registered clients. A schema change or another listed conflict blocks planning.

Substitute the original backup directories and a new destination in the displayed command. Run it on the trusted host and save the plan privately. Continue to [Preview access changes](#preview-access-changes) with the output of `vamp db recovery row-preview PLAN_FILE`. Studio only displays the report. The operator rechecks eligibility and requires a separate approval to create the copy.

## Preview access changes

In **Backup policy → Set up encrypted history copies → Preview access changes**, review the effects of a [private restore plan](../../docs/operations.md#prepare-a-copy-with-current-access). Save the operator’s plan on the trusted host, then run `hc_maintain recovery preview PLAN_FILE` or `vamp db recovery preview PLAN_FILE`. Paste **only the preview** into the owner form. Keep the plan, approval, private paths and access file on the host.

- For a standalone Studio backup, check how many client registrations, sessions, sign-in requests and download links would be revoked. Review which activities would pause and how many users, rows, files and receipts would remain. The counts include staging.
- To [recover a deleted row](../../docs/operations.md#recover-a-deleted-studio-row), use `hc_maintain recovery row-preview PLAN_FILE` or `vamp db recovery row-preview PLAN_FILE` and paste the result into the same form. Check **Row to recover** for the original and replacement IDs, read policy, visible field count and change feed. The workflow creates a new copy with current data and one additional row. The operator must confirm ownership and approve the plan separately.
- For a [related SQL row](../../docs/operations.md#recover-a-related-sql-row), run `hc_maintain recovery related-preview PLAN_FILE` or `vamp db recovery related-preview PLAN_FILE`. Under **Recover a linked row**, check the child ID and revision, replacement ID, field count, current parent revision and recovery receipt. Check the table names and grants privately with the operator.
- For a group of linked SQL rows, run `hc_maintain recovery graph-preview PRIVATE_PLAN_FILE` on the trusted host. Under **Recover linked rows**, compare the source revision, proposed ID and field count for each restored row. For kept rows, check that the current revision preserves newer edits. Entry numbers follow the request order. Table numbers follow first appearance. Parent numbers point to entries, and a repeated number means several links reference the same parent. Confirm the table names, values, receipt table and grants privately.
- For [rows without integer IDs](../../docs/operations.md#recover-rows-without-integer-ids), the version 5 graph preview shows the number of key fields and whether the operator will **Restore with a new key** or **Keep unchanged key**. Check the actual values in the private selection on the host. A group can include both ID and key receipts. Never paste the selection or approval here.
- For an embedded journal, compare the archived and proposed membership, share and epoch values. An empty membership list denies access to everyone. Check the individual decisions on the host even if the totals match. If originals are present, review the number of versions to copy and uploads to cancel.

Regenerate the preview from the trusted plan. Compare the review ID, sequences and counts. Stop on any mismatch. Studio accepts up to 8 KiB for a group of 2–16 linked rows or 1–16 rows when a text or composite primary key is selected. Other previews have a 4 KiB limit. It checks that the group is connected and has no circular references. It cannot verify the origin, publish the new copy or approve the plan. After [preparing a standalone copy](../../docs/operations.md#reset-standalone-studio-access), review the restored policies in isolation before registering clients again.

## Preview a story repair

In the [fictional attachment exercise](../../docs/operations.md#repair-the-article-with-a-download), generate the selection with `hc_example WORKING_DB story-preview EARLIER_DB`. Open **Backup policy → Set up encrypted history copies → Preview a story repair**. Submit only the preview JSON. Keep the private plan and approval on the operator host.

Check the selected title, text, cover description, image remapping and linked story revision. If the story includes a download, compare the **Selection** and **Effect on the working copy** columns.

- A version 1 preview proposes relinking the selected file and version already in the working store.
- A version 2 preview for [the retired download exercise](../../docs/operations.md#repair-a-story-after-the-download-was-retired) proposes copying the selected bytes to a new file ID at version 1. Check the new ID and the extra quota in bytes. The retired ID stays retired.
- A version 3 preview for `--gallery-story` adds **Gallery order** to the version 2 review. Compare each key, source and destination image ID, version, alt text, caption, crop and focal point. The afternoon selection uses image 1 twice. Both uses move to image 3 while keeping their own versions and framing. The harbor image moves from 2 to 4.
- In the version 3 `--shared-gallery-story` exercise, story 4 still uses the harbor image. Look for **Reuse image 2, version 1** and **Keep latest version 2**. The repaired gallery points to the earlier version under the existing ID. Story 4 keeps its newer version. The cover and inline image still move from 1 to 3.

Use up to 8 KiB of preview JSON for versions 1 and 2. Version 3 accepts up to 32 gallery placements within 16 KiB total, including story text and captions. Applying a version 2 or 3 repair queues one new `story_recovered` event. Workers stay paused until you approve them separately.

Compare the displayed review ID with a fresh `story-plan` on the same two copies. A mismatch requires a new review. Studio displays the submitted values. It has no authority to apply the repair or read the restored files. The example application checks the working copy again before applying.

## Restore a signed-in account

Use the [current user lookup](../../docs/app-clients.md#check-the-current-user) to restore an app's account display after a reload. The OpenAPI operation `getUser` checks the live project and client session. It returns only the account ID, email and existing session expiry. Use a separate refresh request to renew a session.

## Review active app sessions

Open **App users** and expand the active session count for a user. Each entry identifies the registered client and shows its UTC expiry. The same client can appear more than once. **Sign out → End all sessions** also cancels pending sign-in and recovery requests for that account. The user's records and files remain in place.

For user-facing controls, see [Manage active sessions](../../docs/app-clients.md#manage-active-sessions). The app can keep its current session while ending the others. Studio's owner action always ends every session for the selected user in this project.

## Deploy a schema from Vamp CLI

Use matching development builds of Studio and Vamp CLI. Start `vamp db studio --backend --port 45217` in the app. Sign in using the terminal key. In the primary local project, choose **Deploy schema → Reveal schema key**. Supply that separate key to the CLI as `VAMP_SCHEMA_KEY` through a secret manager or private environment. Keep it out of app configuration and Git.

Under **Schema → Deploy a schema with Vamp CLI**, copy the pull, review and verification commands for the current project. The pull command saves a separate `schema-before-2.json`. Keep your proposed definitions in `hemocortex.json`. Use the review code to approve additions, then run `--check` before [reviewing API access](#transfer-api-access).

To save a starting point, choose a **new** relative filename in an existing private directory. The development CLI creates an owner-only file after validating the project and definitions. It refuses existing files. Keep the schema out of public directories and client bundles.

```sh
vamp db schema pull --origin http://127.0.0.1:45217 --project 2 --output hemocortex.json
vamp db schema pull --origin http://127.0.0.1:45217 --project 2 --check hemocortex.json --json
```

The check fails with `VAMP_SCHEMA_DRIFT` when a table, field, type or definition order changes. The file includes hidden names and excludes policies, exposure and rows. On Cloud use a separate **Create schema reader** key for pull. Switch back to the destination deployment key before push.

For a new app you can also start from this minimal file.

```json
{"format":"hemocortex-schema","version":1,"tables":[{"name":"notes","kind":"text","columns":[]}]}
```

```sh
vamp db schema check
vamp db schema push --origin http://127.0.0.1:45217 --project 2 --json
```

Check the destination and every addition. Repeat the push with `--apply CODE` using the returned approval. A retry with the same bytes and approval returns `replayed` while the destination schema remains unchanged. Review again after a file, schema or process change.

The key applies only to local project 2 for this run. Restarting Studio invalidates it. The key cannot deploy to staging or Cloud. Each Cloud backend issues its own key in Settings. New tables start closed and optional columns hidden. Review access separately before connecting an app. Existing tables and rows stay in place.

With `HEMOCORTEX_URL` set to the trusted Studio endpoint, run `vamp db schema push --from-env --check --json` to test whether the app needs additions. The check omits the plan and leaves the database schema unchanged. Use `vamp db schema pull --from-env --check hemocortex.json` for exact ordered equality. See [CI checks and credential selection](../../docs/app-clients.md#check-deployment-readiness-in-ci).

## Start a local database

[Install Vamp CLI 0.0.19 with Studio](../README.md#hemocortex-studio). In a disposable project, run

```sh
vamp db studio --backend
```

The command creates or reopens `tmp/backend.hcx`. A fresh database opens **Schema** for project **2** with no app tables, users, files or clients. To choose another target, pass `--database tmp/trial.hcx` or attach to a dedicated compatible server with `--database hc://127.0.0.1:4949`, using the server's actual port. Add `--no-open` to open the printed `/auth` link yourself.

Paste the **Studio key** from the terminal into the local sign-in page. Keep the startup output private. The browser receives an owner session. App users sign in separately. Ctrl+C stops the HTTP listener, the cleanup timer and any database server Studio started. An attached server stays online. Restarting rotates the owner key and clears browser sessions. App sessions have their own expiry and revocation rules.

Use fictional data on a trusted machine. The native database port accepts local clients without authentication. Never forward either listener. Table policies protect requests through the project API. Anyone with native SQL access can bypass them.

## Create a table and check access

1. Choose **New table**, enter `weather`, select **Integer** as the body type and leave access at **Studio only**. Insert a row titled `Hill` with body `21`.
2. In **Optional columns**, add a Boolean named `clear`. Edit the row and set it to true. New columns are permanent and initially visible only in Studio.
3. Open **Preview API access** as a public client. Access should be denied. Change the table policy to **Public reads** and preview again. The row is now visible. Choose **Allow in API** for `clear` if you also want that value returned.
4. In **API clients**, register `http://localhost:4682` for a fictional app. Choose **Explore**, select `weather` and send the request. Check that the response contains the integer `21` and only the exposed optional fields. Open **OpenAPI** for the project's current HTTP contract.

Tables are logical collections in this project. Each has a text title, a typed body, a row ID, a version and an owner. Studio can search, filter, sort and page through records. If an edit conflicts with a newer version, refresh the row and review the changes before retrying.

| Table policy | Registered client without a session | Signed-in app user |
| --- | --- | --- |
| Studio only | No access | No access |
| Private by owner | No access | Create and manage their own rows |
| Public reads | Read all rows | Read all rows and manage their own rows |

Rows added by the Studio owner belong to Studio. App users cannot modify them. A permission preview applies the current policy and field visibility without creating a user session.

### Resolve a conflicting edit

Open the same row in two tabs. For example, `/backends/2/tables/1?row=1` opens row 1 in table 1 of project 2. Change its title in the first tab and save. Change its body in the other tab and save.

Studio returns a `409` review page. **Current** shows the latest stored version. **Your edit** shows what you submitted, including values inherited from your older version. Studio labels optional fields with their type and API visibility. **Unset** means no stored value. **Empty text** is an existing empty string. A blank optional input proposes clearing that value.

- Choose **Keep current row** to discard your submission and reopen the latest editor.
- Check **Use mine** for the body only, then **Apply selected changes**. The row keeps the other tab’s title. Unchecked fields stay exactly as stored. The row version advances once.
- If another write wins first, Studio shows the latest version and asks you to select fields again. An already matching edit needs no write.

The browser carries the submitted values in a private form while you review. Closing the page loses the draft. Studio checks project ownership, row identity and ownership, version, schema and access settings again before writing. After an access or schema change, reopen the table. Deleted rows are never recreated. The activity record identifies the conflict and version without storing submitted values. App clients continue to receive the ordinary JSON conflict response and must fetch the latest row themselves.

## Combine edits and inserts

Open a table and choose **Worksheet**. Use it to change several fields on a row, duplicate a Studio row or add new records in the same save. [Batch edit](#edit-selected-rows-together) handles deletions and single changes across more rows.

1. Search or sort first. Choose **Edit** or **Copy** once per source row on the current page. Pick the number of blank rows, then **Open worksheet**. You can start with just blank rows. The limit is five lines and 16 KiB of values across all lines.
2. Edit the title, body and optional columns together. Titles use one line. Integers use whole decimal numbers and Booleans use `true` or `false`. Clear a populated optional field by leaving it blank. An existing empty text value survives an unrelated edit. To remove that value explicitly, choose **Clear** in Batch edit.
3. Choose **Review changes**. Check the owner and audience of each field. Edits keep the existing owner. Studio owns new rows and copies. Only Studio-owned rows have a **Copy** option. On public tables, clients can read new titles, bodies and API-enabled columns immediately after saving.
4. Select **Edit worksheet** to revise, discard the worksheet or save the reviewed rows together. A validation error identifies the line and column. Drafts live in the form until you leave it.

If another editor saves first, the review shows the current row beside your draft. Check **Use latest** beside each value you want from that row, choose **Edit worksheet**, then review the combined draft again. Another competing write requires a new comparison. A change to the table, permissions or ownership requires a fresh selection.

An unchanged row keeps its version. Each changed row emits one notification. If a write fails, the entire worksheet rolls back. Retrying the same confirmation after a lost response or restart uses the original receipt. A new worksheet can deliberately insert the same values again.

## Edit selected rows together

In `vamp db studio --backend`, open a table and choose **Batch edit**. Owners can change up to ten rows from the current results page in one transaction. Use fictional rows in a disposable database.

1. Search and sort before ticking any rows. The picker starts with the current filter, sort order and page. Changing these clears the selection.
2. To give every selected record the same value, choose a shared **Action**. To choose a different action for each record, select **Edit rows individually**. For example, set the title on the first row, clear an optional field on the second and leave the third on **Skip row**.
3. Enter a value only for **Set**. Use a whole decimal integer or lowercase `true` or `false` for those types. Leave the value blank to skip, clear or delete.
4. Choose **Review changes**. Check the ID, version, owner, visibility and old and new values for each included row. Correcting a typed value keeps the other drafts and original versions. **Edit changes** returns to the individual actions in the review. Skipped rows have already left the selection.
5. Apply the changes together or discard the review. Rows already at the requested value retain their versions. Studio stores no draft queue between browser visits.

Deleting a row permanently removes its optional values, including hidden columns. Type the exact count of deletions shown. For example, two title updates and one deletion require `DELETE 1`. An incorrect count leaves all three records untouched.

### If a second writer saves first

Open the second row in another tab and change its title while the batch review is open. Applying the batch returns a new review with status `409`. No rows were changed by the batch. Review the new version and approve again to update the body while retaining the new title. Changes to table access, ownership or column definitions require a new selection. Missing rows cannot be restored by a batch.

Studio commits changes, field values, change notifications and the activity receipt together. Retrying an identical confirmation under the same owner and table settings cannot apply it twice, including after a server restart. The receipt stores a digest and the count of changes. Other clients see only the rows and fields their policies allow.

## Import typed CSV

Open the table and choose **Import CSV**. Only a backend owner can preview or import rows. For the integer `weather` table with the optional Boolean column `clear`, try this fictional batch.

```csv
title,body,clear
"Hill, north",21,true
Harbor,-2,
```

1. Paste the CSV and choose **Preview rows**. Studio checks the whole batch without writing. Each header shows the destination type and who can read the value under the current policy. Empty optional cells show **Unset**.
2. Check all values, especially public fields. An app or site can display public values without a reader signing in. Type the displayed confirmation, here `IMPORT 2`, then choose **Import 2 rows**.
3. Check the new Studio-owned rows on the table page. Each starts at version 1. Existing records keep their values. Rows, optional fields, change notifications and the activity receipt commit together. A failure saves none of them.

Use UTF-8 and the exact header `title,body` followed by any optional column names, in any order. Every data row must have as many cells as the header. The importer rejects unknown or repeated columns, including attempts to set IDs, owners or versions. Quote values containing commas or newlines and double embedded quotes. Line breaks in text normalize to LF.

- Each batch may contain up to 25 rows and 16 KiB including the header. The table limit remains 100 rows.
- Supply a nonblank single-line title of at most 160 bytes and a body of at most 4,096 bytes. Optional text accepts up to 512 bytes.
- Integers use decimal notation without a leading plus sign or extra zeros. Booleans use lowercase `true` and `false`.

Confirmation checks the exact submitted bytes, project, owner, table definition and access settings again. If a review is stale, preview the batch again. If a response is lost, resubmit the same confirmation. The activity receipt prevents the same bytes from being imported twice into this table during the same ownership period, even after a restart or a later deletion. Reformatting the CSV creates a different batch. Studio stores the row count and a receipt in activity, without copying the CSV into the log.

## Edit a local rich-text draft

In standalone backend mode, sign in as the local owner and choose **Rich text** on the main project's toolbar. The [editor](local/rich_editor.blood) sends each change to the local listener for validation and semantic preview. The database holds no draft or editing history. Download a copy before navigating away.

1. Enter a paragraph, heading, quote or bullet under **Add a block or span** and choose **Add text**. To style a few words separately, choose **Append span to** an existing block. Spaces between spans are part of the text.
2. Edit text, toggle **Bold**, **Italic** or **Code**, or expand **HTTPS link**. Changing one span's link leaves any other span that shared it pointing to the original destination. Use **Up** and **Down** to reorder blocks. A bullet list starts at level 1 and can deepen one level at a time.
3. Choose **Update preview** to check your changes. Keyboard users can tab to each control and activate buttons with Enter or Space. **Undo last change** restores the previous accepted draft once. A rejected edit leaves the last accepted preview in place.
4. Download [native JSON](../../schema/README.md#structured-text-values-v1) or the supported [Portable Text subset](../../schema/portable-text.md). To continue later, paste the file into **Import a draft** and choose its format. Import replaces the current preview.

The form accepts up to 8 KiB of native JSON or 12 KiB of Portable Text. A draft must fit 8 KiB in native form, 24 blocks, 48 spans and 10,000 bytes of text plus per-span links. Use one line per span. Only HTTPS destinations matching the structured text policy are accepted.

The standalone draft editor has no application-specific host for row or image access. It rejects those references, including in imported documents and undo snapshots. To save to a real field, mount the editor in the application that owns the data.

## Edit a cover or gallery in an app

Mount the [image picker](local/gallery_editor.blood) in the application that owns the row. A single image field can hold one cover. A gallery can hold up to 32 ordered placements. Both use private PNG versions in the [asset catalog](../../assets/README.md#opt-in). An app can also allow new uploads. The standalone Studio owner has no route into these fields.

### Arrange images

To narrow the **Private images** list, search by filename, image ID such as `#1`, or exact ID and version such as `1:2`. The filter accepts up to 96 bytes and ignores ASCII case in names. **Find images** and **Clear search** apply typed changes to the draft, including a selected new image. They search only versions the application currently permits. Each existing placement keeps its selected version even when the filter hides it from the library. Reloading clears the search.

When the app enables **Used by**, choose it on an image version to see saved placements in the fields the app shares. Each result shows the source table, row and field. **Position** gives the placement number and key. **Inline image** gives the image number within a rich document and its block key. Paragraphs do not count toward that number. The picker carries your edits forward in the draft and excludes them from the lookup. An empty list does not mean an image is safe to delete.

1. Choose a version under **Add an image**, enter alt text and choose **Add image**. If the field permits decorative images, choose **Decorative** and leave alt text blank. You can use the same version more than once.
2. Drag a card by its **Drag** handle onto another card to take that position. The highlighted edge shows where it will land. Press Escape or release outside the cards to cancel. **Up** and **Down** move a card one position at a time and work without scripts. Change **Image version** on one card to switch that use alone. Its key, caption and framing stay with it. **Detach** removes a placement from the draft and leaves the original intact.
3. Expand **Full image** or **Custom crop** to set framing. Use whole numbers out of 10,000. For example, left 2,500, top 0, width 5,000 and height 10,000 keep the middle half. Enter both focal coordinates inside the crop or leave both blank. The library shows the original before cropping when the application permits previews.
4. **Update draft** applies all typed changes, including a selected existing image. **Save changes** writes the ordered list and advances the row revision. Reload after a 409 response. Another editor may have saved, the allowed versions or field rules may have changed, or a restore may have put different content at the same revision. Reloading discards unsaved work.

Dragging moves the controls locally, including any unsaved descriptions, version selections and crop settings. A drag alone sends nothing to the server. The next form action includes the new order. Review it before choosing **Save changes** or **Upload and save**.

### Upload a PNG and save

When the app allows uploads, leave **Image version** empty under **Add an image**. Drop one PNG into the dashed **New PNG** box on a supported desktop browser, or focus the file control and choose a file. Check the filename and enter alt text and an optional caption. The file stays on your device until you choose **Upload and save**. This appends the image and saves all edits to the field at once.

To replace a full cover, **Detach** the existing placement in the draft first. Other actions refuse a selected file. After an error, review your last accepted draft and select the file again. Dropping a file uses the browser's native input and the same permission, quota and image checks as choosing a file.

The [inline PNG format](../../assets/README.md#limits-and-recovery) accepts up to 32 KiB, 4,096 pixels per side and 262,144 pixels total. Export 8-bit grayscale or RGB with optional alpha, no interlacing and no ancillary metadata. The browser sends the file bytes. The server never opens a user-supplied path.

### Mount the image picker

Use the same authenticated application route for GET and POST, for example `/stories/3/gallery`. Set a 65,536-byte request body limit. For uploads, allow `studio.GALLERY_UPLOAD_BODY` (128 KiB) on the listener and this route to accommodate multipart headers and the signed draft. Regular form submissions still have a 64 KiB cap. Resolve the target and a private per-session random secret of at least 32 bytes on the server. Supply the exact public host and transport scheme. Preserve the handler's same-origin referrer policy so form POSTs carry their origin.

```blood
pub fn edit_gallery(req: http.Request, session_secret: str) -> http.Response
    needs { sql.Db, hc_assets.Host, studio.GalleryHost } {
    let target = hc_assets.Target { table: "stories", row: 3, field: "gallery" }
    studio.gallery_editor(req, studio.GalleryEditor {
        host: "editor.example.test", secure: true, secret: session_secret.clone(), target
    })
}
```

- Bind `hc_assets.Host` from the signed-in request. Its `access` method supplies the image field rules and must check write permission and the expected row revision on every edit.
- Implement `studio.GalleryHost.gallery(tx, who, target)`. Use `sql.InTx(tx)` to check permission to edit this field on **every** request. Return `sql.Error.NotFound` on denial. Return `studio.GalleryChoices` with up to 32 permitted exact `images` references, including the versions already attached. If a required permission disappears, Studio refuses the request and rolls back any pending write.
- Leave `GalleryChoices.upload_quota_bytes` at zero to disable creation. After checking permission to create a PNG for this row, return a positive project quota, for example `1_048_576` for 1 MiB. The picker needs a free placement and a free slot in the 32-version menu. Refresh the menu in the supplied transaction so the newly placed version is authorized on the final read. The [upload tests](local/gallery_upload_tests.blood) show how a stale revision, a failed grant or an invalid placement rolls back the new asset and row together. The quota counts all stored inline versions in the project across owners. Other upload paths must enforce their own checks.
- To enable **Used by**, set `GalleryChoices.usage_fields` to ordinary asset fields, for example `[target.clone(), hc_assets.Target { table: "stories", row: 3, field: "cover" }]`. Choose candidates on the server from the app's normal parent list, independent of image usage. In the same read transaction as the current grant, `hc_assets.used_by_in` checks each field through `Host.access` and skips a field if any placement is unreadable.
- For inline uses, call `studio.gallery_editor_with_rich(req, config)` on both GET and POST. Bind `hc_assets.RichHost` to the same authenticated session and database and set `GalleryChoices.rich_usage_fields`, for example `[hc_assets.Target { table: "stories", row: 5, field: "body" }]`. The [app fixture](local/gallery_rich_tests.blood) exercises both handlers. The ordinary handler refuses a nonempty rich list. Keep the lists disjoint, with at most 32 entries combined. Leave both empty to disable the action.

The rich mount checks each candidate with `hc_assets.used_by_rich_in` in the same snapshot. The entire document is omitted if the reader cannot access its source, any linked row, or any exact inline version in the current picker. The lookup returns ordinary fields first and up to 32 visible placements per field. It leaves out document text, captions, link destinations and counts of hidden uses. A database failure stops the lookup.

With at least two placements, the page allows one [fixed pointer handler](local/gallery_order.blood) by its SHA-256 content security policy hash. Keep the response policy intact. If the host blocks scripts, the buttons remain available. The [server checks](local/gallery_order_tests.blood) accept only an exact rearrangement of the signed draft and recheck edit permission, image access and the saved revision before writing.
- Leave `originals` at its default of `false` for metadata only. Enable it only for a reader who may download **every complete original** in the list, including pixels outside the crop. Each browser preview uses a separate GET with a `preview` query parameter. Pass the query to the same handler. The handler checks the current session, field, revision and choices again and verifies the bytes. Keep the page and images out of shared caches.

The picker handles up to 8 KiB of canonical placement JSON. Larger fields stay intact. Use [the asset API](../../assets/README.md#work-with-a-field) to create a new version of an existing asset. The [HTTP fixture](local/gallery_tests.blood) mounts both cover and gallery routes. It restores an older backup after a detach and checks order, per-use framing, original bytes and revoked access. Run the [phone and desktop test](local/gallery_browser_tests.blood) with Chromium and ChromeDriver on your path using `HC_STUDIO_BROWSER=1 blood test --engine native --frozen studio/backend/local/gallery_browser_tests.blood`.

## Edit a saved rich-text field in an app

An authenticated Blood application can mount [Studio’s field editor](local/rich_field.blood) on a GET and POST route such as `/stories/3/edit`. The page uses the same block controls as the local draft. **Link to a row** attaches a private destination to a span. **Insert a private image** pins an existing PNG version with its own alt text and caption. The preview shows the text alternative and keeps original image bytes out of the response.

**Update preview** and **Undo last change** work in the form. **Save changes** commits the document, searchable text, links, placements and new source revision together. If another editor saved first, the server returns 409. Reload the field to see their changes. Saving clears undo history.

To paste plain text, first preview other edits. In **Add a block or span**, select **Paragraph**, paste into **Text** and choose **Paste paragraphs**. Each nonblank line becomes a separate paragraph at the end. Review the preview, then choose **Undo last change** to remove the whole batch or **Save changes** to publish it. The button appears only when the field allows paragraphs. Mixing a paste with a pending edit or a selected image rejects the request.

Studio and the [terminal editor](../../examples/reader/README.md#paste-plain-text) share [one normalizer](../../schema/rich_paste.blood). It accepts up to 4 KiB of UTF-8 with CRLF counted as one byte. CR, LF, CRLF and Unicode line and paragraph separators start new lines. Runs of spaces, tabs and nonbreaking spaces become single spaces, with outer spaces removed. The pasted paragraphs have no marks. HTML and URLs remain literal text. A blank paste, forbidden control character, directional override, embedded object placeholder or size violation rejects the entire batch. The normal field and form limits still apply. [Recovery tests](local/rich_paste_tests.blood) compare both clients’ keys, text, row links and pinned images, including denial after a permission change.

Set `portable_export: true` on `studio.RichEditor` only when the current session may download the **private identifiers** in the saved field. The option defaults to false. **Download saved Portable Text** submits a separate signed form for the displayed revision. It ignores unsaved edits and rechecks the source, row choices, pinned image versions and original image bytes before returning `portable-text.json`. The file includes project, table, row and versioned asset references and excludes the image bytes. Keep it private.

The [terminal editor](../../examples/reader/README.md#edit-a-saved-field) can edit the same saved field by stable key. The [cross-client test](local/rich_native_editor_tests.blood) compares canonical documents, Portable Text and native image bytes after both clients save the same changes independently. It also checks stale revisions and withdrawn access.

### Mount the editor

1. Install the [asset and rich-text catalogs](../../assets/README.md#structured-story-bodies) in your application's database. Bind `sql.Db`, `hc_assets.Host` and `hc_assets.RichHost` to the signed-in request. Keep edit checks in `RichHost.authorize` for writes from all clients.
2. Implement `studio.RichEditorHost.choices(tx, who, target)`. Recheck permission to **edit** this field, including on GET. Use `sql.InTx(tx)` for policy and list queries. Return `sql.Error.NotFound` for denied access. For an authorized text-only field return `studio.RichChoices {}`. For a field with references, include allowed `studio.RichRowChoice` values (target and display label) and exact `hc_schema.AssetRef` image versions, including the versions already in use. The editor separately verifies linked row access and image ownership. A missing or forbidden reference refuses the whole request.
3. Bind the same handler for GET and POST with a 65,536-byte body limit. Pass a trusted host and transport scheme, a server-selected target and a private per-session random secret with at least 32 bytes. Keep the secret on the server. The form proof binds the session, subject, source field, row revision and both snapshots. POST requires the matching origin and form proof.

```blood
pub fn edit_story(req: http.Request, session_secret: str) -> http.Response
    needs { sql.Db, hc_assets.Host, hc_assets.RichHost, studio.RichEditorHost } {
    let body = hc_assets.Target { table: "stories", row: 3, field: "body" }
    studio.rich_editor(req, studio.RichEditor {
        host: "editor.example.test", secure: true, secret: session_secret.clone(), target: body
    })
}
```

See the [HTTP application and recovery tests](local/rich_field_tests.blood). The fixture uses a fictional session and loopback HTTP. It backs up an edited story, changes the live text, then restores the backup into a separate directory. It reopens the saved version in Studio, checks the Portable Text round trip and verifies the pinned PNG and row action in a [native view](../../assets/README.md#display-a-story-in-a-native-app). Revoking the destination denies the next read.

Production applications must authenticate before binding the host services. The standalone owner cookie grants no application access. This integration adds no route to the standalone listener and requires no change to its catalog.

Keep the editor’s same-origin referrer policy when serving the page through a proxy. A browser that submits a missing or null origin will receive a 403. The [Chromium test](local/rich_browser_tests.blood) saves from one tab and checks that the older tab cannot overwrite it. Run it from the workspace root with `HC_STUDIO_BROWSER=1 blood test --engine native --frozen studio/backend/local/rich_browser_tests.blood` and Chromium and ChromeDriver on your path.

The editor accepts up to 16 row choices and 16 image versions, 24 blocks, 48 spans, 8 KiB of canonical JSON and 10,000 bytes of text, link destinations and image descriptions. The application's field rules may be narrower. Larger documents stay intact. Use [the application APIs](../../assets/README.md#structured-story-bodies) for larger edits, uploads and crop changes. Existing crop and focal point settings survive edits.

### Import Portable Text with the editor's permissions

An authenticated app can call [`studio.import_rich_portable_text`](local/rich_import.blood)
on the server. Bind the same four services as the mounted editor. Choose
the field in trusted application code and supply the revision the author
opened. This call replaces the whole body and returns its new revision.
It adds no HTTP endpoint.

```blood
let body = hc_assets.Target { table: "stories", row: 3, field: "body" }
let revision = studio.import_rich_portable_text(body, expected, raw)?
```

Pass a complete [Portable Text array](../../schema/portable-text.md) of up
to 65,536 bytes. The saved and proposed bodies must each fit the editor
limits above. An empty array, unsupported content or inaccessible reference
aborts the import. A readable field without a saved body can accept its
first import.

The helper applies `RichEditorHost.choices` to **both bodies before and
after the write** in one immediate transaction. Every linked row and exact
image version must remain in the app's permitted choices. A stale revision
or a lost permission rolls back the document, source revision, plain text
and reference lists together. Export permission stays separate.

The [integration tests](local/rich_import_tests.blood) import a story,
move its image and change a marked link independently in Studio and the
[terminal editor](../../examples/reader/README.md#edit-a-saved-field).
They compare the exported bytes, visible text, stable keys, row target and
pinned PNG after backup and restore.

## Review a version 2 content schema

In standalone mode, sign in as the local owner. Download any draft you want to keep before leaving **Rich text**, then choose **Review content schema**. You can also open `/local/content` directly.

1. Start with the example or paste up to 16 KiB of [version 2 schema JSON](../../schema/content.blood). The example declares a rich-text story, a cover image with required alt text and up to three plain-text attachments.
2. Choose **Review schema** to see each table's body type, allowed blocks and marks, columns, asset limits and media types. Check **Required host capabilities** against the application that will consume the schema. The preview lists requirements without testing support in that application.
3. Choose **Download canonical JSON** to validate the current text and download `hemocortex-content.json` in declaration order. **Reset example** discards the current input and reloads the sample.

This page only reviews declarations. It runs no SQL, uploads no assets and saves no draft. Downloading the file leaves your database and permissions unchanged. The version 1 schema importer rejects these version 2 files.

## Count visible rows

For a public table, open the registered app’s explorer, choose filters and click **Count matches across all pages**. Studio leaves the page controls out of the request. The same endpoint accepts the usual client and session headers for owner-only reads.

`GET /api/v1/2/counts/notes?field=done&equals=false` returns a JSON object such as `{"count":5}`. You can combine an exact title with up to two distinct exposed field comparisons. Open **Match a second field** in the explorer or append `field2=score&gte2=10` to the request. Both comparisons must match. Lists and counts accept `equals2`, `is_null2` and integer bounds `gt2`, `gte2`, `lt2` and `lte2`. All parameters share a 2,304-byte encoded query limit.

Counts reject `after`, `limit` and `order` with status 422. A missing value differs from stored empty text. Each request reads the current visible matches and returns only the count.

## Connect a local app

Copy the project endpoint from **API clients**. The standalone Studio listener uses loopback HTTP. A host embedding Studio on a local HTTPS listener can set the trusted connection scheme for editor checks, API examples and explorer URLs. Studio ignores `Forwarded` and `X-Forwarded-Proto` when deciding which scheme to use.

Register the browser app's origin exactly, including the scheme and any nondefault port. Use `localhost` or `127.0.0.1` with HTTP or HTTPS, for example `https://localhost:4682`. Omit the path, trailing slash and default port (80 for HTTP or 443 for HTTPS). Changing the scheme, hostname or port requires a separate registration. Registering an HTTPS app does not enable TLS on the standalone listener. The explorer runs a request inside Studio and does not test a browser's network or certificate settings.

For project 2, the OpenAPI document is at `/api/v1/2/openapi.json`. A table request needs the registered public client ID. For example, if Studio is listening on port 54321 and the client ID is 1, run

```sh
curl -sS 'http://127.0.0.1:54321/api/v1/2/tables/weather?limit=20&order=asc' \
  -H 'X-Client-Id: 1' -H 'Origin: http://localhost:4682'
```

For private access, send `{"email":"mira@garden.test"}` as JSON to `POST /api/v1/2/auth/start`. Use a fictional `.test` address. Match the request ID in **App users** before approving it. Exchange the one-time ticket at `POST /api/v1/2/auth/exchange` in a JSON object with a `ticket` field. Send the returned token as a bearer credential with the same client ID. Tickets expire after ten minutes. Local approval does not send email. A successful recovery replaces the user's existing sessions.

- Include an `Idempotency-Key` on row creation, file upload and file replacement. Retry the identical request with the same key after an uncertain response.
- Include the current row `version` in updates and deletes. Refresh after a conflict and compare the stored row with your proposed changes.
- Read `GET /api/v1/2/changes/weather` for a bounded batch of change events. Reconnect with the last event ID in `Last-Event-ID`. A `resync` event means the client should fetch a fresh snapshot.
- Use **Files** to [inspect, download and remove private uploads](#manage-private-files-in-studio). **Functions** can record file metadata on upload or replacement and clean up expired app sessions and requests. Scheduled cleanup runs only while Studio is open.
- **Request log** records up to 64 operations over five minutes. It shows the client ID, operation, status and duration. Request bodies, credentials and query strings stay out of the log.

### Atomic app inserts

Send `POST /api/v1/2/batch` with a registered client ID, bearer session, JSON content type and a fresh `Idempotency-Key`. The key covers the batch across all tables for this app user and project. See [JavaScript and Rails clients](../../docs/app-clients.md#save-related-rows-together).

```json
{"rows":[{"table":"notes","title":"Summit","body":"Blue sky"},{"table":"scores","title":"Summit","body":18}]}
```

Include 1–16 rows in up to 65,536 bytes of JSON. Each row uses the destination table's create rules, including typed bodies and optional exposed `fields`. A batch uses one write receipt per row. Each table still holds up to 100 rows. A validation error, access denial or quota failure rolls back all rows, cells, change events and receipts. The request log shows one **Insert rows** operation.

HTTP 201 returns the new rows in order. An exact retry with unchanged rows returns 200 and rechecks current permissions. Reusing a key with different bytes or after updating a row returns 409. A deleted row or inaccessible table returns 404. Hidden fields cannot be supplied. This endpoint supports inserts only.

### Mixed app transactions

Send `POST /api/v1/2/transactions` with the same headers and limits as an atomic insert. The transaction key is scoped to the project and app user across registered clients. It has its own namespace separate from insert batches. Use 1–16 operations in a single `rows` array. Operations run in order. Each row can appear only once.

| Operation | Required properties besides `op` and `table` | Result |
| --- | --- | --- |
| `insert` | `title`, `body` | Created row at version 1 |
| `update` | `id`, `version`, `title`, `body` | Updated row at the next version |
| `delete` | `id`, `version` | `null` |

Inserts and updates accept optional exposed `fields`. A signed-in user can change only their own rows, including on publicly readable tables. A failed operation rolls back the entire request and its change events. HTTP 200 returns the results in input order. **Request log** records a single **Write transaction** operation.

An exact replay checks the current table permissions and returns the current projection of the original row versions. A delete receipt returns `null` without repeating the deletion. A changed request or superseded version returns 409. A missing inserted or updated row returns 404. A repeated target, unknown operation or malformed input returns 422. [Try the SDK examples](../../docs/app-clients.md#mix-inserts-updates-and-deletes).

### Follow table changes

The standalone development build serves continuous server-sent events when started with `vamp db studio --backend`. Register a client and open **API clients → Follow table changes**. Expand a table to copy its stream URL and see JavaScript and Ruby examples. Closed tables are omitted. Check the project OpenAPI document for the table’s `/stream/` path before opting in on older builds.

For the example above, use `GET /api/v1/2/stream/weather` with the usual `X-Client-Id` and optional app session. Private tables require a session. Use a streaming fetch client that can set headers. Keep credentials out of URLs. The [development SDKs](../../docs/app-clients.md#follow-changes) accept `stream: true` on both `live` and `watch`.

The server checks the app registration, origin, session and current table policy on each read. An initial `resync` requests a fresh snapshot. A subsequent `upsert` or `delete` carries a row ID and version. Save each event ID after processing, and reconnect with `Last-Event-ID`. Clear the view and stop on `revoked`. A transport error is distinct from revocation.

Standalone Studio checks for changes about once a second, sends idle comments and ends each connection after five minutes. The SDKs reconnect. Four streams per registered client and eight across the listener leave room for other requests. At capacity, Studio returns HTTP 503 with `Retry-After`. The SDKs switch to batch reads. This is a loopback development service.

### Filter table rows by a column

Allow `clear` in the API for the public `weather` table above. Open **API clients → Explore**, select `weather`, choose `clear (boolean)` under **Field** and enter `true` under **Equals**. Choose **Preview** to check the request or **Send GET** to see matching rows. With the example listener and client, the equivalent command is

```sh
curl -sS 'http://127.0.0.1:54321/api/v1/2/tables/weather?field=clear&equals=true&limit=20&order=asc' \
  -H 'X-Client-Id: 1' -H 'Origin: http://localhost:4682'
```

Choose one exposed optional column from the table’s OpenAPI entry. If you also send `title=Hill`, both conditions must match. The server checks current access first. A signed-in user can filter their own records on a private table. The explorer runs public reads only.

In **Match**, choose **Equals**, **Is unset**, **Has a value** or **Integer range**. Clear unused inputs when switching modes. **Count matches across all pages** uses the same conditions and omits the page controls.

Copy **Run with the development Vamp CLI** to test a public request over the network. The command includes the selected row ID or the encoded filters from the preview. For example, after exporting the three app settings, run

```sh
vamp db query --from-env --table weather --query 'limit=2&order=asc&field=height&gte=-2&lt=10'
vamp db query --from-env --table weather --count --query 'field=height&is_null=true' --json
```

The command ignores Studio and user credentials. A private table requires a signed-in app client. For scripts, check the exit code before reading `data.query`.

Use **Next page** below a full response to repeat the request after its last row. **First page** clears the cursor. Both links preserve filters and order. The explorer issues one read at a time, so the next page can be empty.

Expand **Use in JavaScript or Rails** for the [matching guest calls](../../docs/app-clients.md#copy-a-request-into-your-app). The examples read settings from the server environment. Numeric and boolean comparisons keep their types. For integers outside JavaScript’s safe range use the Ruby example. Clear unused inputs when switching match modes.

| Match | Example query | Result |
| --- | --- | --- |
| Equals | `field=clear&equals=false` | Only stored false values |
| Is unset | `field=clear&is_null=true` | The field was omitted or cleared |
| Has a value | `field=label&is_null=false` | Any stored text, including an empty string |
| Integer range | `field=height&gte=-2&lt=10` | Integers from −2 through 9 |

A numeric range takes one lower bound (`gt` or `gte`), one upper bound (`lt` or `lte`) or both. The range must contain at least one signed 64-bit integer. A missing field never matches a range. Use the following value formats with `equals`.

| Column | Accepted comparison |
| --- | --- |
| Text | Exact text up to 512 UTF-8 bytes, including case and spaces. For example, `equals=Hill%20%26%20Lake` matches `Hill & Lake`. Use `equals=` for stored empty text. An unset value never matches. |
| Integer | A signed 64-bit decimal integer such as `-2` or `0`. Omit leading zeros and plus signs. |
| Boolean | Lowercase `true` or `false`. |

Filtering happens before paging. Keep the same filters and order and set `after` to the last returned row ID. Ascending pages contain higher IDs and descending pages contain lower IDs. The default limit is 20 and the maximum is 50. An empty array means the end of the results.

Unknown or hidden columns, repeated parameters, mixed comparison modes and invalid values return `422`. The encoded query may contain up to 2,304 bytes. Omit the field and all comparisons to clear the filter. Use fictional values for testing since URLs can appear in browser history.

## Replace a private file

Files belong to an app user in one backend. Send the same client ID and bearer credential used for private reads. For example, if the file ID is 7 in project 2, read `GET /api/v1/2/files/7`. Save the `ETag` response header, including both quotes. A successful upload or replacement also returns this header. The file list still returns only IDs, names and byte counts.

Send `PATCH /api/v1/2/files/7` with `Content-Type: application/json`, a fresh `Idempotency-Key` and `If-Match` set to the quoted tag. Supply both fields, even when only the name changes.

```json
{"name":"sky.txt","content":"c2t5"}
```

The response is `200` with `{"id":7,"name":"sky.txt","size":3}` and a new `ETag`. Replacement preserves the ID and owner, including when the project already has 32 files. Use a plain file name of up to 120 bytes and canonical standard Base64 encoding for 1 to 32,768 decoded bytes. The project limit is 1 MiB across all users, counting the new size in place of the old one.

- If the reply is lost, resend the same body bytes, key and original `If-Match`. While that write remains current, the retry returns its metadata and tag without another receipt or function run. Use unique keys across uploads and replacements by the same app user, even across clients.
- A stale tag, changed request using a previous key, or retry of a superseded write returns `409`. Read the current file and decide whether to replace it before sending a new request. Returning to an earlier name and contents still issues a different tag.
- Missing, weak, wildcard or repeated preconditions return `422`. A deleted or inaccessible file returns `404`. Capacity failures return `429`. Each successful new file write consumes one of the project's 4,096 shared receipts. Deleting a file keeps its receipts.

The transaction clears previous metadata for all function revisions, even while disabled. If enabled, the current revision processes the new bytes with source `replace`. A failed handler leaves the original file, tag and metadata intact. Studio retains no file version history.

To delete only the version you read, send `DELETE /api/v1/2/files/7` with the same authorization and one quoted `If-Match` tag. Leave the body empty. A match returns `204`, a stale tag returns `409`, and a malformed, weak, wildcard or repeated tag returns `422`. Omitting the header deletes the current version unconditionally. A missing file or a file belonging to another app user returns `404`, including after a successful deletion.

## Process existing files

Open **Functions** and choose **v1** for byte counts or **v2** for byte counts, format hints and SHA-256 checksums. Choose **Apply version**. New uploads and replacements run the active version immediately. The format is a display hint only.

Under **Missing results**, expand **Review** to inspect the file IDs, names, individual sizes and total bytes. **Process missing files** measures those files together, up to 32 files and 1 MiB. The transaction saves all results and one activity entry. The source is `manual`. If a pending file changes, a client measures it first or the active version changes, refresh and review again. A repeated successful submission leaves newer arrivals alone.

From a signed-in app using a 0.4.0 development client, call `await db.functions.fileMetadata(id)` in JavaScript or `db.file_metadata(id)` in Ruby. This measures a single file owned by the caller or returns the current version's saved result. Disabling the function hides it from the API. Switching back to a previous version reuses saved results for unchanged files.

## Manage private files in Studio

In `vamp db studio --backend`, open **Files** in the backend sidebar. Sign in through the project API as a fictional app user to create test uploads. The local Studio owner can manage uploads from every user in this backend. The list shows the name, file ID, app user ID and decoded size. Each backend holds up to 32 files of up to 32 KiB each.

1. Choose **Download** next to a file. Studio sends the displayed version as a private attachment with a generated `.bin` filename. Check the original name in the list and treat the contents as untrusted.
2. Check one or more files and choose **Review deletion**. Verify the backend, owners, IDs and byte total. **Cancel** leaves everything in place.
3. Check the confirmation box and choose **Delete selected files**. This permanently removes the selected files and their function results together. Repeating the identical confirmation after a lost reply is safe.

Try replacing a selected file from a second client between review and confirmation. Even a replacement with identical bytes invalidates the previous form. Studio rejects the stale download or deletion with `409`. A missing file gives `404`. Reopen **Files** and review the selection again. No partial deletion occurs.

### Temporary download links

An app user can [issue a link](../../docs/app-clients.md#share-one-private-file) to a file they own. The **Files** page shows **Revoke link** beside shared files. Revoking leaves the private file intact. If another link was issued after opening the page, reload before revoking. The old form returns 409.

Send `POST /api/v1/{project}/files/{id}/link` with the normal client and bearer headers, the quoted ETag in `If-Match` and a JSON body such as `{"seconds":60}`. The response contains a random ticket and expiry in Unix seconds. The ticket grants attachment access at `GET /api/v1/{project}/downloads/{ticket}` without a session. Store and transmit the URL as a secret. Only the digest is persisted. A new request immediately replaces the previous grant. Send `DELETE` to the link endpoint with the same headers to revoke sharing for the current file version.

Links last at most 15 minutes. Session expiry, refresh, logout, client revocation, file replacement or deletion also end access. A stale file ETag returns 409. Invalid and expired tickets return 404. Links use the running backend and its session database. They do not grant direct access to a cloud storage bucket.

## Rehearse a schema change

In **Schema**, choose **Create staging backend**. Studio creates another project in the same journal. It copies table and column definitions with access set to Studio only. Rows, users, files, clients and access grants stay in the original project.

Add a column in staging and choose **Review staging changes**. Check the source and destination names. **Apply additions** installs the complete list when all changes fit and the types agree. Schema additions are permanent. Existing policies and records stay in place. Staging shares the database process and storage with the original, so use a separate journal for independent backups or failure testing.

### Choose individual additions

1. In staging, create a table named `gardens` with `zone` and `region` columns. Choose **Schema → Review staging changes**.
2. Under **Choose individual additions**, select only `zone`. Choose **Review selection**. Check that the review includes the required `gardens` table and omits `region`. Choosing **Create table** alone adds an empty table with its body and no optional columns.
3. To revise the list, choose **Edit selection**, adjust the checkboxes and review again. A type conflict blocks additions to that table. Other tables remain available. The selection must fit within 32 tables and 12 optional columns per table.
4. Choose **Apply selected additions**. New tables start in Studio only and each new field starts hidden from the API. The comparison still offers the remaining columns. Review API access separately once the schemas match.

Studio checks ownership of both projects and compares both schemas again before committing the selected additions together. A changed selection or schema needs a fresh review. If a response is lost, resubmitting the approved form against the same resulting schemas leaves the additions and activity history unchanged.

### Set up an existing app

Under **API clients → Connect an app**, copy the preview for Next.js, JavaScript or Rails. Run it from the app root using a development CLI. Review the paths and rerun without `--dry-run` to create the missing files. Setup requests the same filtered schema as type generation. [See the generated files and remaining integration steps](../../docs/app-clients.md#set-up-the-integration-files).

### Generate client types from visible definitions

In **API clients → Connect an app**, run the displayed command with `--types typescript` or `--types ruby`. The CLI reads `GET /api/v1/{id}/schema` using the public client ID and exact registered Origin. The response contains the confirmed connection and a schema v1 document. Studio checks the registration and reads exposed columns of owner and public tables in one read transaction. Closing a table, hiding a column or revoking the registration takes effect on the next request.

The owner can download the same document without the connection envelope under **Schema → Download app schema** at `GET /backends/{id}/export/app-schema`. The full transfer below includes private definitions. Both documents omit records and grants.

### Transfer a schema file

Use two separate backend journals, including two projects that happen to share the same numeric ID. Sign in as the owner on each server. Keep the files local. Schema names can describe private parts of a project.

1. In the source project, go to **Schema → Download schema**. This captures the names and types of every logical table and optional field, including hidden ones. Later edits require another download.
2. On the destination server, verify the project name and ID. In **Schema → Transfer a schema file**, choose the JSON file and select **Review file**. This step makes no changes.
3. Read the proposed additions. Matching definitions are skipped. A name with a different type or a capacity conflict blocks the entire operation. Expand **Differences that will remain** when present to see extra destination tables and fields or a different order. A file with no additions has no apply button.
4. Confirm and choose **Apply additions**. New tables are empty and Studio only. New fields start hidden from the API. Existing rows, clients, policies and field exposure are unchanged. Review permissions separately. Additions are permanent.

To compare two private exports offline, run `vamp db schema diff --source source.json --target target.json` with the development CLI. Existing names keep their positions and imports append new names. If the source lists `weather` before `notes` and the destination already has only `notes`, the imported order will be `notes, weather`. The ordered check will still report drift.

The owner endpoints are `GET /backends/{id}/export/schema` and `POST /backends/{id}/schema/import`. The browser submits a multipart form with the session proof and a single `schema` file. Confirmation carries the reviewed bytes, destination fingerprint and approval. Studio rechecks ownership and the destination schema in the write transaction. If a review is stale, download the intended version and review it again. Repeating a successful confirmation after a lost response is safe while the recorded destination still matches.

The version 1 document is at most 40 KiB. It carries a format marker, version and table definitions only. A table has a name, body kind and columns array. A column has a name and kind. Supported kinds are `text`, `number` and `boolean`. Use up to 32 tables and 12 columns per table. Unknown or duplicate keys, invalid names, duplicate definitions and private database exports are rejected.

```json
{"format":"hemocortex-schema","version":1,"tables":[{"name":"depots","kind":"text","columns":[{"name":"capacity","kind":"number"}]}]}
```

The format omits IDs, permissions, rows, assets, identities and credentials. It supports additions only. For a subset within one journal, use [Choose individual additions](#choose-individual-additions).

### Transfer API access

Use this separate owner review after deploying definitions. A schema deployment creates empty, closed tables with hidden fields. The schema key cannot change who can read existing rows.

For the [development Vamp workflow](../../docs/app-clients.md#deploy-api-access-with-vamp), expand **Review API access with Vamp CLI**. The commands include the current Studio address and project number. **Deploy schema** opens the primary standalone backend's reader and publish key controls. On Cloud, the link opens **Settings → API access deployment**. Supply one key at a time as `VAMP_ACCESS_KEY`. The local keys expire at shutdown. Standalone staging projects use the file review below.

Use `vamp db access pull` with the reader key to save the current project in a new private file. Switch to the publish key for `vamp db access push`. The first push returns a review. Check row counts, registered clients, policy and field changes before repeating the command with both the approval code and the exact confirmation phrase. The CLI flags affected dependencies. Studio lets you inspect them in detail.

1. On the source, open **Schema → Transfer API access → Download access**. Keep `hemocortex-access.json` private. It names hidden fields and records their exposure. Rows, credentials, accounts and client registrations stay in their original project.
2. In the destination Studio, confirm the backend name and ID. Under **Transfer API access**, choose the file and select **Review access file**. To transfer a subset, omit entire tables from the JSON. Keep every field of each listed table. A missing, additional or differently typed field in a listed table blocks the whole review.
3. Review the current and proposed audience, the number of existing rows and clients, and any connected Cloud pages. Public reads can expose existing rows immediately. Unlisted tables retain their current settings.
4. Enter the exact displayed phrase, such as `WIDEN 2 TABLES`, and choose **Apply access**. Studio applies the reviewed changes together. The form is absent if access already matches.
5. Register the destination app separately. [Check its generated types](../../docs/app-clients.md#check-the-access-file-and-connect-the-destination), then test guest access and two app accounts.

If the file, destination schema, selected rows, client audience or affected Cloud dependencies change, review again. Retrying a completed submission succeeds only while the receipt matches the committed state. To reverse the change, download the destination’s prior access file before applying and review that file again. Restoring a policy cannot recall content already read by a client.

### Review one table’s API access

The owner of both linked projects can apply a staging table’s access settings to the original. This changes what existing clients can see immediately. Use fictional data for the exercise.

1. In staging, choose **Public reads** for `weather` and allow `clear` in the API. Keep any private columns hidden.
2. In **Schema → Review staging changes**, find **Compare API access**. The table name, body type and all optional column names and types must match. Apply any needed additions first. Original-only columns block access promotion for that table.
3. Choose **Review access** next to `weather`. Check both project IDs, the original row and client counts, the table policy and each optional field. Public reads allow all registered clients to read existing and future rows without signing in. Connected apps and websites can publish these fields to anyone, including readers without an account. Fields enabled on a closed table remain inaccessible until the table opens.
4. To widen access, type the displayed phrase, for example `WIDEN weather`. For a restriction, use `APPLY weather`. Select **Apply access to weather**. Only that table’s policy and optional field settings change. Staging records, users, client registrations and other tables stay in place.
5. Refresh the API explorer and check the returned fields. A reader that can still access the table must reload after a change cursor resets. A reader that lost access receives HTTP 404. To reverse a change, review and apply the previous settings or change the original table directly. Restricting access cannot recall data a client has already read.

The owner and staging link are checked again on submission. Changes to either schema, the original table’s row versions or the original client registrations require a fresh review. A lost response can be retried after restart with the same approval and a current owner session. An exact retry leaves both the activity log and change cursors untouched. The [HTTP test](../backend_access_tests.blood) and [transaction test](local/access_tests.blood) exercise this workflow, including rollback.

### Host dependencies during review

Standalone Studio displays the database changes only. A host embedding Studio can also report dependencies for pending single-table and batch reviews. Implement `host_access_impacts` to authorize reads and return at most one nonempty fingerprint per affected target table. Use `host_access_notice` to show the corresponding information. See the [standalone implementation](local/access.blood) and [binding tests](local/access_impact_tests.blood).

Studio rechecks the selection and host dependencies in the write transaction. A changed fingerprint requires a new review. Once the access settings have been applied, an exact retry uses the committed database state and the original receipt. Later host edits cannot replay the mutation.

### Review access across tables

When two or more tables have compatible structures and different access settings, **Compare API access** also offers a selection. Only the owner of both linked projects can change the original. Select 2 to 32 tables and choose **Review selected tables**. The comparison lists the original and proposed policies, which columns readers can see and how many existing rows belong to app users. The registered client count covers the original project once. No record values appear in the review.

For example, open `routes` to public reads in staging and restrict `forecasts` to Studio. If the original has the opposite policies, the confirmation is `WIDEN 2 TABLES`. Any wider access requires `WIDEN`. If every change reduces access, use `APPLY`. The number always counts the entire selection.

The server saves all selected changes together. Rows, other tables and staging stay in place. A changed row, client registration, schema or selection invalidates the approval. Use **Compare staging changes again** to review current data. An exact retry after a lost response uses the existing activity receipt, including after restart. To reverse the change, stage and review the previous settings. Previously read data remains with the client.

The [transaction tests](local/access_group_model_tests.blood) cover rollback and replay. The [view checks](local/access_group_view_tests.blood) cover impact summaries and unavailable selections. The [browser journey](../backend_browser_tests.blood) exercises the picker and confirms from a phone-sized window.

## Export private data

**Usage & export** shows project limits and current counts. Each local project supports 32 tables, 100 rows per table, 12 optional columns per table, 16 registered clients, 64 app users and 32 private files of up to 32 KiB each. The 4,096 write receipts are shared across the project.

Open **Usage & export → Export backend data → Download private JSON**. The owner-only route is `GET /backends/2/export/database` for project 2. The version 1 `hemocortex-database` document contains project metadata, table policies, column visibility, row IDs, owners, versions, all values, app-user IDs and private files encoded as Base64. The export omits login email addresses, sessions, client registrations, credentials and write receipts. Rows and uploaded files may themselves contain sensitive data.

The download is limited to 4 MiB. Larger exports return HTTP 413 without a partial document. Use **Export all rows** on individual tables for smaller downloads. The JSON has no built-in importer. For a restorable copy of the whole journal, follow the [offline maintenance guide](../../docs/operations.md).

## Keep an older journal safe

On startup, Studio checks the catalog and migration history before applying changes. An unrelated database, an older mixed Studio journal or a changed migration can cause startup to refuse the target. Do not delete tables, edit the migration ledger or remove the journal marker to make it open.

1. Stop the process that owns the original file. Preserve the closed `.hcx` file and its complete sibling `.hcx.head` directory or legacy marker file together.
2. Choose an unused path and run `vamp db studio --backend --database tmp/fresh-backend.hcx`. This starts a new, empty database. The original remains separate.
3. To recover earlier records, use the matching earlier build against a separate verified copy. Export the records you need there and review them before recreating them in the new database. Studio does not convert mixed journals automatically.

## Implementation and checks

From the Hemocortex workspace root, run the [file review](local/file_review_tests.blood) and [conditional delete](local/conditional_delete_tests.blood) checks against disposable databases.

```sh
blood test --engine native studio/backend/local/file_review_tests.blood studio/backend/local/conditional_delete_tests.blood
```

The [Blood application](core) uses Vampiric Web for server-rendered views and HTTP routes. [Local adapters](local) own the database initialization, project lookup and cleanup timer. The [listener](../backend_http.blood) checks the database process identity and browser session. The [stylesheet](styles.blood) ships in the executable.

The [database checks](local/database_tests.blood) cover rollback, restart, cleanup scope and refusal of incompatible journals. The [CSV checks](local/import_tests.blood) cover quoting, field validation, stale reviews, rollback during a batch and retries after restart. The [HTTP journey](../backend_product_tests.blood) covers typed values, access checks, session revocation, file retries, logs, export and staging. The [browser journey](../backend_browser_tests.blood) edits a row, checks staging isolation, reviews access, imports quoted CSV and sends a public read from the explorer. See [how to run these checks](../README.md#checks).
