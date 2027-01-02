# Hemocortex Studio

[Roadmap](../ROADMAP.md) · [Local development reference](https://supabase.com/docs/guides/local-development) · [Platform reference](https://supabase.com/docs/guides/platform)

[Hemocortex Studio](../studio/README.md) is the [MIT-licensed](../LICENSE) database GUI. It runs locally with Blood and Vampiric Web. Hemocortex owns storage and client contracts. Vamp CLI launches the standalone executable and selects the project database. The goal is to make database workflows familiar to developers who use Supabase, while keeping local installations independent of any hosted service.

Local development preview
-------------------------

Vampiric Web prebuilds the local interface. The [MCP tools](../studio/MCP.md) can edit the same records as the browser. Studio stores PNG, JPEG, WebP and still AVIF images in the development database and uses foreign keys for attachments. The static blog starter exports published records and referenced covers and galleries together. Local tools trust the machine owner. Hosted identity, object storage and tenant isolation remain separate work.

| Current command | Available locally | Limits |
| --- | --- | --- |
| [`vamp db studio --sandbox --app-origin http://localhost:3000`](../docs/app-clients.md#try-a-disposable-backend) | Run a disposable API with sample tables or matching schema and access downloads. The app client is registered automatically. | Development builds only. Use fictional accounts. A normal shutdown removes the temporary journal. |
| `vamp db studio` | Edit SQL tables, review queued changes, inspect relationships, import and export CSV, run read-only SQL, store small images and connect an app over HTTP. | The raw API uses a broad developer key. Creating a table applies SQL directly. Versioned migrations remain an app concern. |
| [`vamp db studio --backend`](../studio/backend/README.md) | Create typed tables and optional columns, check permissions, register clients, manage app users, inspect private files, try public API reads, record requests and export private data. | A dedicated journal starts at project 2. The local owner approves fictional app logins. App policies apply through the project API. |
| [`vamp db studio --mcp`](../studio/MCP.md) | Connect a trusted local client to the raw database tools over standard input and output. | A client can change data directly. MCP runs separately from backend mode. |

The [local checks](../studio/README.md#checks) exercise both browser modes and restart behavior. Backend staging copies the schema without records within the same journal. Owners can [choose individual additions](../studio/backend/README.md#choose-individual-additions), review required parent tables and retry after reopening the journal. The new definitions start private. Owners can review policies and field visibility for [one table](../studio/backend/README.md#review-one-tables-api-access) or [2 to 32 tables together](../studio/backend/README.md#review-access-across-tables). A single transaction applies the selected changes to the original backend. Bounded change responses, versioned file metadata and expired-session cleanup are also available locally.

Backend owners can [download private files and review a batch deletion](../studio/backend/README.md#manage-private-files-in-studio). Each operation checks the displayed version. App users can protect their own deletes with `If-Match`. The [owner workflow](../studio/backend/local/file_review_tests.blood) and [API tests](../studio/backend/local/conditional_delete_tests.blood) use disposable local journals. Remote buckets and resumable uploads remain planned.

Keep Studio and the native database on trusted loopback. Startup refuses to migrate an unrelated or older mixed backend journal. [Keep the original intact and use a separate database](../studio/backend/README.md#keep-an-older-journal-safe).

Application integration milestones
----------------------------------

| Slice | Acceptance check | Status |
| --- | --- | --- |
| H01, H03, H04, H06 · [Switch an existing app](../docs/app-clients.md#connect-and-deploy-using-the-entered-environment) | Use the same project and client IDs in two environments. Verify exported settings, actual app registration and generated types. | Passed on loopback HTTPS. A missing production client stopped setup. After registration, staging exports failed with `VAMP_ENV_DRIFT`. Production setup preserved staging’s files. Check the running app’s configuration separately. Vamp checks the supplied shell environment. |
| H01, H03, H04, H06 · [Manage staging and production](../docs/app-clients.md#manage-staging-and-production) | Create a backend from an app, provision separate listeners, deploy reviewed files, exercise both installed clients and suspend one writer. | Passed on private loopback HTTPS. Restart preserved both addresses and a private staging row. A held writer lock prevented resume until a reviewed retry. Managed disks, public routing, hosted identity and recovery across hosts remain open. |
| H01, H03, H04, H06 · [Copy deployment commands from Studio](../docs/app-clients.md#copy-deployment-commands-from-studio) | As project owner, save the current schema and access, review each file, then verify the destination. Copy the client and query commands from the same listener. | The development builds include the exact project and the local HTTPS CA flag where needed. The owner supplies the keys privately. Hosted verification remains open. |
| H01, H03, H04, H06 · [Manage a backend over HTTPS](../docs/app-clients.md#manage-a-backend-over-https) | Issue a one-time code, create a shared project and attach a Next.js app. Register a dedicated client, restart, rotate the issuer and revoke access. | Passed with the development CLI and private Cloud runtime on numeric loopback. Studio supplies the login command. Management stores the public CA per session. Apps and schema deploys configure trust independently. Hosted service identity is still open. |
| H03, H04, H06 · [Serve a dedicated project over HTTPS](../docs/app-clients.md#test-a-dedicated-backend-over-https) | Issue a temporary identity, verify the installed clients, deploy the schema and policy through separate approvals, then restart on the same origin. | Passed on loopback. Unrelated CAs and mismatched keys fail. The original user can read the saved note after restart. Managed certificates, remote routing and failover remain open. |
| H01, H03, H04 · [Connect by preview directory](../docs/app-clients.md#connect-by-preview-directory) | Copy a setup command from Studio. Verify a running preview without entering its port. Recheck types after a port and access change. | Passed for Next.js, JavaScript and Rails on loopback. The new command rejects stopped or mismatched registrations before writing. An existing app keeps its configured URL until reviewed and updated. |
| H01, H06 · [Background previews](../docs/app-clients.md#run-a-preview-in-the-background) | Start a preview from Settings commands, inspect it in another shell and stop it before backup. Let a second listener expire. | Passed locally with the development CLI and private runtime. Expiry releases the writer. The journal and registration remain available after restart. Hosted retention and failover are open. |
| H01, H03, H04, H06 · [Isolated schema previews](../docs/app-clients.md#create-an-isolated-preview) | Start a new backend from a running project's Studio downloads. Keep hidden fields private, verify the existing app stays online and exercise both clients after restart. | Passed locally with the development CLI and private Cloud runtime. The new journal assigns its own identity, first client and owner key, with no source data. Hosted branch creation, automatic expiry and reviewed promotion still need a managed service. |
| H01, H04, H06 · [Recover a dedicated backend](../docs/app-clients.md#recover-a-dedicated-backend) | Copy project commands from Settings, stop the server and restore a checkpoint into an empty location. Check a private file and require fresh access. | Passed locally. A 390 px browser verified the project number, command widths and absence of owner credentials. The restored project preserved the original file and excluded the later upload. Previous sessions and registrations failed. Checkpoints are unencrypted. |
| H03, H04, H06 · [Run one backend per directory](../docs/app-clients.md#run-a-dedicated-backend) | Start two projects, deploy definitions and permissions to one, write a private note and restart only its API. Verify the other project stays online and empty. | Passed against the private development Cloud runtime and Vamp. The installed JavaScript and Rails clients shared a public post and kept private notes separate. Local storage only. |
| H03, H04, H06 · [Create and connect a project](../docs/app-clients.md#create-a-backend-with-vamp) | From an existing app, create a backend and first registration together. Deploy definitions and access with separate keys. Verify two users and revoke one client while the second stays connected. | Development Vamp and a local Cloud editor. Installed npm 0.14.0 and Rails 0.15.0 verified a public post, guest denial, separate private writes and removal of their client. The project shares the editor journal. |
| H01, H03 · [Launch commands for Cloud exports](../docs/app-clients.md#test-your-own-schema) | Keep the source project ID in private download names and the new local project ID in app settings. | The 390 px [standalone journey](../studio/backend_browser_tests.blood) checks both command widths. Cloud's project 3 journey verified the project 2 registration. All 46 shared files matched and all 1,110 native Cloud Studio cases passed with the opt-in executables. |
| H01, H03, H04 · [Disposable app testing](../studio/backend/README.md#run-a-disposable-sandbox) | Run the installed JavaScript and Rails clients without a dashboard visit. Replay a Cloud schema with its policies and confirm two accounts have separate rows. | Verified against the standalone listener, including a production Next.js build, Rails runner, manual recovery, headless readiness and cleanup. A forced kill can leave files on disk. |
| H03, H04 · [Compare deployed access](../docs/app-clients.md#check-for-access-drift) | Detect a public-to-owner policy change even when the visible type files match. Keep names out of CI output. | Development `vamp db schema diff --access --check` compares two private exports by name. Verified drift and restoration against actual Cloud editor exports. This checks snapshots. |
| H03, H04 · [Transfer API access](../studio/backend/README.md#transfer-api-access) | Apply table policies and field visibility after a separate schema deployment. Check the destination audience, stale approvals and rollback. | Standalone and Cloud Studio support owner review and [separate Vamp reader and publisher grants](../docs/app-clients.md#deploy-api-access-with-vamp). Checked stale approvals, interrupted writes, replay, drift and revocation on loopback. Managed projects remain open. |
| H02, H04 · [Use an explorer request in your app](../docs/app-clients.md#copy-a-request-into-your-app) | Follow the filtered cursor into a second page, return from an empty page and run guest code copied from the browser. | Both local hosts passed at 390 px with the installed npm and Rails previews. A typed Next.js production route and Rails 8.1.4.1 used the same registrations. Requests using integers outside JavaScript’s safe range show Ruby and CLI examples only. |
| H02, H04 · [Repeat an explorer request in Vamp](../docs/app-clients.md#query-public-rows-with-vamp) | Compare a filtered page, count and row across Studio and a terminal. Reject private reads even with credentials in the environment. | Development `vamp db query` passed against both local hosts. Machine output provides the decoded result once at `data.query`. The public explorer cannot act as a signed-in app user. |
| H02, H04 · [Numeric ranges and unset fields](../docs/app-clients.md#filter-by-a-range-or-a-missing-value) | Page through a bounded integer range, distinguish a cleared field from empty text, false or zero, and refresh a filtered page and count after an edit. Recheck current field and row permissions. | Development Studio, npm 0.14.0 and Rails 0.15.0. One exposed field per query, optionally combined with an exact title. |
| H03 · [Set up an existing app](../docs/app-clients.md#set-up-the-integration-files) | Copy a registered client command from Studio, preview the changes, generate app-visible types and server helpers, and preserve existing files on a retry. | Development CLI and shared Studio panel. Install the clients separately. Rails apps explicitly include the route file. |
| H04 · [Active sessions and sign-out scope](../docs/app-clients.md#manage-active-sessions) | Distinguish two browsers sharing one client ID. End other sessions without extending the caller. Verify cancellation of approved tickets, live feeds and linked downloads. | Studio, npm 0.13.0 and Rails 0.14.0 on both loopback hosts. |
| H03 · [Private schema export](../docs/app-clients.md#transfer-a-reviewed-schema) | Save the complete v1 definitions without logging hidden names. Review, apply and compare after a destination restart. | Development `vamp db schema pull --output PATH` and loopback Cloud with separate reader and deployment keys. |
| H03 · [Create app files](../docs/app-clients.md#generate-types-from-the-live-app-schema) | Run Studio’s commands in an app. Load the settings and generated schema in both clients. Preserve existing files even when two writers race. | Development `vamp db connect --output PATH` on standalone and loopback Cloud Studio. |
| H04 · [Current user](../docs/app-clients.md#check-the-current-user) | Restore the account on reload without exposing a bearer token or renewing a session. Reject a stale browser after recovery. | Shared Studio API, npm 0.12.0 and Rails 0.13.0 previews. |
| H03 · [Deployment readiness](../docs/app-clients.md#check-deployment-readiness-in-ci) | Resolve a single project from trusted app settings. Distinguish pending additions, incompatible types and exact drift. Omit private review details in CI. | Development Vamp CLI, local deployment screen and Cloud grant pages. |
| H04 · [Live filtered counts](../docs/app-clients.md#keep-a-count-up-to-date) | Follow exact totals through batch inserts, filter changes, deletes and sign-out without fetching row bodies. | npm 0.11.0, Next.js route and Rails 0.12.0 development previews. |
| H03 · [Verify an existing app in CI](../docs/app-clients.md#verify-the-loaded-environment-in-ci) | Reuse exported app settings for registration and type checks. Reject mixed sources and stale generated files. | Development Vamp CLI and both Studio panels. |
| H04 · [Count matching rows](../docs/app-clients.md#count-matching-rows) | Count all visible matches without paging. Check public access, owner isolation, hidden fields, revocation and empty results. | Shared API, public explorer, OpenAPI and local npm 0.10.0 and Rails 0.11.0 previews. |
| H04 · [Filtered page iteration](../docs/app-clients.md#read-all-matching-pages) | Generate types, match a boolean column and iterate in either direction. Reject a stalled cursor and stop on cancellation or early exit. | Installed npm 0.9.0 and Rails 0.10.0 previews tested on both hosts. |
| H03 · [App schema](../docs/app-clients.md#generate-types-from-the-live-app-schema) | Filter definitions by current table access and column exposure, then generate client types without a schema key. | Shared Studio download and development CLI. |
| H03 · [Generate a Rails schema](../docs/app-clients.md#generate-a-rails-model-from-a-schema) | Generate Ruby and TypeScript from the same schema, reject a bad mixed write locally, and let the server enforce hidden columns. | Development CLI and hemocortex-rails 0.9.0 preview verified on both hosts. |
| H02, H04 · [App environment helpers](../docs/app-clients.md#load-the-server-settings) | Pass the settings printed by Vamp to the installed packages, verify a registration and complete the browser session flow from Next.js and Rails on both hosts. | Verified locally with 0.8.0 previews and fictional accounts. |
| H04 · HTTPS browser clients | Register a domain on Cloud TLS, verify a matching origin and deny a different origin or a plain listener after restart. | Development Cloud host only. Standalone stays on loopback origins. |
| H02 · [Verify a registered app](../docs/app-clients.md#verify-an-app-registration) | Run the command shown in API clients, confirm the project and browser origin, then retry after revocation. | Shared Studio endpoint and development CLI. |
| H02–H04 · [Client preview](../docs/app-clients.md) | Install both local packages, read private notes in Next.js and Rails, then check retries, row conflicts, change cursors and conditional storage. | Local preview. Owner-approved fictional sign-in only. |
| H02 · Schema workflow | Validate the downloaded schema with Vamp CLI, generate types, review in a second journal, retry and check the destination policy. | Development CLI and reviewed file transfer. |
| H03 · [Schema pull and drift](../studio/backend/README.md#deploy-a-schema-from-vamp-cli) | Use `vamp db schema pull` to export definitions and `--check PATH` to detect drift without exposing names in CI. | Development builds. Compares ordered names and types. Excludes access policies, exposure and rows. |
| H03 · [Explain schema differences](../studio/backend/README.md#transfer-a-schema-file) | Compare two local downloads with `vamp db schema diff`. Review extra destination names and ordering in Studio before applying and after replay. | Development builds only. Schema v1 supports additive imports. Keys, indexes and destructive migrations remain open. |
| H03 · [Local CLI deployment](../studio/backend/README.md#deploy-a-schema-from-vamp-cli) | Reveal a separate launch key, review additions to project 2, apply once and reject stale or wrong-project approvals. | Verified with the development CLI and standalone Studio. Restart invalidates the local key. |
| H04 · [Change subscriptions](../studio/backend/README.md#follow-table-changes) | Consume complete changes in both clients, resume from a cursor and stop after sign-out. | Verified with batch reads and continuous events in standalone Studio and Cloud on loopback. |
| H04 · [Live queries](../docs/app-clients.md#keep-a-filtered-page-up-to-date) | Maintain a filtered page after edits, refill it after deletes and clear it on revocation. | Both 0.2.0 client previews and a Next.js App Router streaming example. One query per notification. |
| H04 · [App sessions](../docs/app-clients.md#use-the-030-browser-session-helpers) | Start a request, approve it in Studio, exchange and refresh, recover from a separate browser and sign out. | The 0.3.0 Next.js and Rails previews passed on both loopback hosts. Owner-approved fictional addresses only. |
| H04 · [Atomic app inserts](../docs/app-clients.md#save-related-rows-together) | Insert across tables, retry after a busy response and confirm a failure leaves no rows, receipts or change events. | 0.6.0 SDK previews on both loopback hosts. Up to 16 inserts per request. |
| H04 · [Mixed app transactions](../docs/app-clients.md#mix-inserts-updates-and-deletes) | Roll back a stale update together with a delete and insert. Race two transactions against one version and replay an acknowledged deletion after restart. | 0.7.0 SDK previews on both loopback hosts. Up to 16 operations per request. Each row can appear once. |
| H05 · [File metadata](../studio/backend/README.md#process-existing-files) | Enable a built-in version, process existing files in Studio and fetch a result for the current user from either SDK. | 0.4.0 client previews. Local journals hold up to 32 files of 32 KiB each. Custom function deployment remains open. |
| H05 · [Temporary download links](../studio/backend/README.md#temporary-download-links) | Share one current file through either client, rotate its link and revoke access from Studio. Check session expiry, logout and replacement. | 0.5.0 development clients. One revocable bearer link per file, up to 900 seconds. Provider-signed object URLs and resumable uploads remain open. |
| H04 · Hosted identity | Sign in on a verified origin, rotate and revoke sessions, reject cross-project requests and stop subscriptions after access changes. | Production identity and hosted verification remain open. |
| H05–H06 · Schema deployment | Use a project-scoped key, review the diff, apply once and reject stale or revoked approvals. | Verified on a local Cloud process with `vamp db schema push`. |
| H06 · Managed deployment | Provision a hosted branch, promote a reviewed schema over HTTPS, then restore and verify the prior state. | Proposed. Requires tenant isolation and recovery evidence. |

Remaining work
--------------

H01–H06 describe target workflows. A working local subset does not establish hosted support. Confirmed reset, generated SQL migrations, broadcast, presence, remote authorization, tenant isolation and managed recovery remain open. These tasks leave R01 and R04 unchanged.

Use the [product priorities](../ROADMAP.md#product-priorities) to pick smaller pieces of these workflows. Test each piece independently. For example, a local image picker can ship while remote storage is still under review.

## H01 Run a local project and open Studio

**Available in development.** [Disposable backends](../docs/app-clients.md#try-a-disposable-backend) support repeatable app tests without a persistent project. The [launcher](../studio/backend_sandbox_tests.blood) rejects explicit database paths, attachments and partial options. [Journal tests](../studio/backend/local/sandbox_tests.blood) verify that reopening a database cannot restore automatic approval. Resetting a persistent project with migrations and seeds remains separate work.
**Verified local loopback subset (January 2, 2027; development builds):** Vamp CLI `main` implements `vamp db start`, `vamp db health`, `vamp db logs` and `vamp db stop` with per-project persistent journals, detached owner-lock supervisor and bare `vamp db studio` auto-attach to the running service (`cli` `db_service.blood` and `studio.blood`). Confirmed development reset is provided by the separate `vamp db reset-development [--confirm ABSOLUTE_PATH]` command merged in [cli PR #10](https://github.com/VampiricHQ/cli/pull/10) (keeps SQLite-only `vamp db reset` untouched): pure non-mutating preview, refuses a running service or locked journal, holds the engine `.hcx` exclusive lock while replaying the built app's `db prepare` and `db seed` into a fresh staged journal, retains the displaced `.hcx` + `.hcx.head` backup pair and restores originals on placement failure. `hc_studio` raw mode binds persistent header badges for **project**, **environment** (`--environment`, default `development`) and **role** on every screen from owner-only session JSON with loopback `Host`/`Origin` and bearer-key enforcement. Tests in `studio/h01_tests.blood` pass on both default and native engines (two standalone servers with Nightwire `members`/`spaces`/`stories` seeds, single-owner rejection, attach/browse via Studio HTTP, stop/restart only one project while the other stays online unchanged, and real Chromium WebDriver checks across all four screens with `HC_STUDIO_BROWSER=1` — unskipped on this host), and CLI tests (`db_service_reset_tests.blood`, 5/5 with live journey enabled, plus existing `db_service`/`db_reset`/`studio` 18/18) pass on both engines. Cross-repo contract wiring: [web PR #327](https://github.com/VampiricHQ/web/pull/327) fixed Blood 0.0.30 `needs`/`provide` wiring in `test/fixtures/hemocortex/{contract,jobs}.blood.in`, enabling `test/hemocortex_tests.blood` and `test/provider_smoke_tests.blood` to pass **4/4 native tests unskipped (0 refusals)** (including inner 4/4 contract cases) and framework database/query/transaction suites with Hemocortex enabled to pass **10/10** with 0 skips; `vamp_hemocortex` V01/V02 tests pass **12/12** on its pinned engine and **12/12 on both engines against Hemocortex `131df49`** (both post-merge PRs linked below when opened).

**Requires** N04 V05

**Files** In Hemocortex, `spec/support.md`, server and client tests. In Vamp CLI, `db.blood`, `db_tests.blood` and the local setup guide.

Formal `Requires N04 V05` gate: `V05` depends on `V04`, whose full `Verify` asks for explicitly enabled PostgreSQL parity cases (`VAMP_TEST_PG=1` native cluster tests were not run on this host because extracted server binaries lack host `libicuuc`/`libxml2` — Docker-based PG differential suites are separate). V05 also implemented proposed `--database hemocortex` spelling as `--hemocortex` / `vamp add hemocortex` (proposed spelling note in V05) and verified `vamp add hemocortex` install/preview/repeat test unskipped. Therefore H01 records verified local status above without a `ROADMAP.md` `[x]` completion claim. Remaining limits: loopback trust only, non-superuser role label in raw editor (`Owner` refers to Studio session key, not SQL superuser), no hosted reset/roles/tenant isolation, R01 and R04 unchanged.

1. Have the proposed `vamp db start` launch the standalone server on loopback with a persistent file per project. Report the `hc://` address, health, ports and logs. Support concurrent projects and offline use without an account.
2. Open `vamp db studio` against the app’s running server. Keep the file under one owner. Restrict browser access to the local session and show the project, environment and role on every screen.
3. Stop only that project’s processes with the proposed `vamp db stop`. Preserve data. Offer a separate confirmed reset that replays migrations and seeds.

**Verify** Start two disposable projects, seed Nightwire, browse its stories in Studio and restart it. Check that the same rows return and the other project stays online and unchanged.

**Stop** Keep the preview listener on trusted loopback. Never expose it as a hosted endpoint.

## H02 Edit records and review batches in Studio

**Available in backend mode.** [Batch edit](../studio/backend/README.md#edit-selected-rows-together) reviews one shared action or a different action on each of up to ten rows. Owners can combine typed updates, optional field clears and confirmed deletions in one transaction. Version conflicts reopen the review. [Native tests](../studio/backend/local/row_batch_model_tests.blood) exercise rollback and restart. The [browser check](../studio/backend_browser_tests.blood) covers competing edits, revision and mixed deletion counts.

The [worksheet](../studio/backend/README.md#combine-edits-and-inserts) saves multi-field edits, copies and inserts together across up to five rows. Owners can keep individual current fields after a competing write and review the combined draft again. [Model checks](../studio/backend/local/row_sheet_model_tests.blood) cover rollback, ownership, line endings and retry after restart. [Form checks](../studio/backend/local/row_sheet_http_tests.blood) exercise invalid cells, stale revisions and schema changes. Related-record pickers, foreign-key failure in a mixed worksheet and hosted verification remain open.

**Requires** H01 Q06

**Files** In Hemocortex, transaction and catalog specifications and client tests. In Studio, table editor and browser tests.

1. Browse, search, filter, sort and paginate rows. Insert, duplicate, edit inline or in a form, and delete records. Support typed fields, related-record pickers, nulls and defaults. Preview CSV imports and export filtered results.
2. [Queue edits](https://supabase.com/changelog/42460-queue-table-inserts-edits-and-deletes-on-the-table-editor) and show before and after values. Allow discard or atomic save. Confirm destructive changes. Require stable keys for updates and deletes. Check the original row version within the write transaction.
3. Enforce permissions and constraints on the server. Roll back the whole batch on failure. Preserve drafts and identify conflicts so users can reconcile changes.

**Verify** Create a story in the app, edit it in Studio and check the app after restart. Race a second editor, then try an invalid foreign key in a mixed batch. Verify no partial writes. Repeat with a denied write on a disposable hosted project in H06.

**Stop** Keep rows without reliable identity read-only. Never silently overwrite a concurrent edit.

## H03 Design schemas and promote migrations

**Implemented locally.** The [separate access file](../schema/README.md#studio-api-access-v1) lets an owner restore table and field permissions after deploying schema definitions to another journal. A partial access file can select whole tables. The offline CLI requires complete matching files to generate app types. Schema v1 and the scope of deployment keys are unchanged.

The development commands `vamp db access pull` and `push` use separate grants and the same review as Studio. A push checks just the listed tables. A pull check compares the whole destination by name. [Transaction tests](../studio/backend/local/access_deploy_tests.blood) cover the exact file, reviewed audience, interrupted changes and retries across reopen. [Launcher tests](../studio/backend_access_deploy_tests.blood) exercise the local grant boundary. The Cloud rehearsal runs against the editor on loopback.

Use [P01–P05](11-postgresql.md) for catalog and migration coverage and [C01](13-content.md#c01-attach-versioned-files-and-images-to-rows) for typed references. Keep richer files behind a new schema version.

**Implemented locally.** The single-table and batch access reviews accept [optional host dependencies](../studio/backend/README.md#host-dependencies-during-review). A changed dependency invalidates a pending approval. The standalone editor uses the database alone. [Tests](../studio/backend/local/access_impact_tests.blood) cover selection order, missing fingerprints, repeated tables and references to unrelated tables.

**Implemented locally.** Owners can [transfer a schema file](../studio/backend/README.md#transfer-a-schema-file) between independent backend journals. The review matches names and types, rejects incompatible definitions and only adds private definitions. The [transfer test](../studio/backend/local/schema_transfer_tests.blood) covers an interrupted transaction and an exact retry after restart. The [browser journey](../studio/backend_browser_tests.blood) uploads a file, checks the review at phone width, applies it and verifies that a second review is empty. A live 40 KiB file created all 32 tables and 384 fields. Re-export matched the original definitions. Linked projects, versioned migrations and relationship editing remain open.

**Requires** H02

**Files** In Hemocortex, `spec/sql.md`, catalog and query plan tests. In Studio and Vamp CLI, schema editor, SQL editor and migration tests.

1. Diagram relationships. Manage tables, columns, keys, constraints, indexes, views, functions and triggers as engine support lands. Preview SQL and save versioned migrations.
2. Offer SQL completion, history, saved queries, results export, plans and performance and security recommendations. Gate writes by role and support testing row policies as a selected user.
3. Link a project, pull its schema, detect drift, generate diffs and preview pending migrations. Track applied versions. Rehearse promotion against a second local server before connecting a remote project.

**Verify** Add a relationship in Studio, replay the migration on an empty database and compare catalogs. Check that a divergent target is flagged and local test rows never enter the migration.

**Stop** Mark unsupported operations explicitly. Keep schema changes on the migration path.

## H04 Enforce access across APIs and live updates

**Local checkpoint on 1 January 2027** · [Two field comparisons](../docs/app-clients.md#combine-two-field-comparisons) work in list and count queries, Studio’s public API explorer and both app clients. The native tests cover owner isolation, removed field exposure, an empty first match, ranges, missing values and a full page boundary. The shared import and Cloud route tests passed. The installed JavaScript and Rails packages passed live reads on standalone Studio and a dedicated Cloud HTTPS listener. Both listeners used disposable journals on loopback.

**Handoff** · The focused tests and the default Cloud suite passed. The full Hemocortex workspace test run was interrupted at the requested stop. Rerun it before release. Repeat the installed-client and Vamp deployment exercises on a hosted Cloud pilot, then publish compatible builds and packages. H04 still includes hosted identity, GraphQL and realtime broadcast and presence. See H05 and H06 for the remaining companion services and managed operations.

Exercise the [engine policy tests](11-postgresql.md#p04-enforce-row-and-column-access-in-the-engine) through [named operations and offline sync](14-apps.md). Keep the trusted raw editor separate from application roles.

**Requires** H03 P04

**Files** In Hemocortex, authorization and change feed contracts and isolation tests. In companion services, Auth, API and realtime integration suites.

1. Manage users, invitations, sessions, email templates, passwords, magic links, social sign-in, SSO and MFA. Capture local mail in a test inbox. Manage keys, roles, grants and row-level policies.
2. Generate REST and GraphQL APIs, interactive documentation and typed clients from the schema. Apply the same access rules to Studio, SQL and API requests.
3. Publish committed changes to authorized subscribers. Support broadcast and presence with project and channel permissions.

**Verify** Use two fictional Coven users. Compare visible rows across clients, revoke access during a subscription and roll back an edit. Check that private rows and aborted changes never reach unauthorized viewers.

**Stop** Require authenticated, encrypted connections and tested project isolation before enabling remote access.

## H05 Run companion services locally and online

See the [extension priorities](12-extensions.md), [asset lifecycle](13-content.md) and [durable jobs](14-apps.md#l03-deliver-background-work-from-committed-changes). Report each capability separately in Studio.

**Requires** H04 C02 C03

**Files** In Hemocortex, search and extension specifications. In the CLI and companion services, configuration and integration tests.

1. Start configured services together locally. Manage buckets, files, policies, signed URLs, resumable uploads and image transformations.
2. Develop, test and deploy server-side functions. Manage secrets, webhooks, schedules, queues, retries and execution logs.
3. Track full-text, vector and geospatial queries, embedding workflows and an extension catalog. Publish the capabilities of each engine version.

**Verify** Upload a fictional story image, enqueue a transformation, retry a failed job and search the resulting record. Check expired links and cross-project access. Run the same fixtures locally and on an isolated hosted project.

**Stop** Keep production secrets and customer data out of local fixtures and previews.

## H06 Operate managed projects and preview branches

The [local management workflow](../docs/app-clients.md#manage-registered-apps) covers project creation, endpoint discovery, usage counts and client registration. The [dedicated runtime](../docs/app-clients.md#run-a-dedicated-backend) runs a separate writer per project on one machine. [Background previews](../docs/app-clients.md#run-a-preview-in-the-background) can expire after a chosen lifetime and resume from the same journal. [Offline recovery](../docs/app-clients.md#recover-a-dedicated-backend) verifies the checkpoint and rotates credentials in a new directory. The next infrastructure checkpoint needs separate managed volumes, protection against a previous writer resuming after failover and a failed-writer recovery drill.

The private editor now [manages staging and production](../docs/app-clients.md#manage-staging-and-production) on one host. An accepted command survives CLI exit. Restarting the manager rechecks each environment before reporting its URL. The following checks distinguish this local result from a hosted rollout.

| Checkpoint | Evidence to collect | State |
| --- | --- | --- |
| Separate environments | Write a private note in staging. Deny the same read in production. Suspend staging while production stays available. | Passed on loopback HTTPS. |
| Restart and retry | Stop the manager, deploy to staging, then restart the manager. Hold the writer lock through a failed resume and retry after release. | Passed with one host and persistent local data. |
| [Owner onboarding](../docs/app-clients.md#manage-staging-and-production) | Sign in as the project owner and open both environments in one browser. Reject expired confirmations, copied links in a fresh browser and reused requests. | Passed on local HTTPS. Studio labels each destination and warns before production. Signing out of staging preserved production and management. The operator retains the recovery key. Hosted identity and rotation remain open. |
| CLI environment selection | Use `vamp cloud backend enter` to register an app, revoke that environment’s CLI sessions from Studio, and try listing clients. | Passed. A revoked session denied both `list` and `show`. Only an explicit `leave` restored the original management context. Deployment still requires separate grants. |
| [Deploy from the selected environment](../docs/app-clients.md#connect-and-deploy-using-the-entered-environment) | Check the live project and slot before setup, type verification, query, schema migration and separate schema and access transfers. | Passed against a private loopback editor. The CLI reused the stored CA and real client origin. The app received identical files with managed and explicit setup, and no deployment credentials. A revoked CLI session blocked setup, query and transfers. |
| Manager upgrade | Start a worker from the prior preview. Restart management, drain that worker and reconnect through Vamp. | The manager refused to adopt the previous worker. A reviewed suspension and restart preserved the volume and URL. Vamp entered and left the environment. This covers one previous build on one host. |
| [Managed checkpoints](../docs/app-clients.md#checkpoint-a-managed-environment) | Capture a suspended slot, recover after an interruption and restore into a new directory. | Passed on loopback. A partial archive remained unchanged. A fresh approval created a separate verified copy. Restoring preserved a private note, dropped the old registration and required a fresh sign-in. The source resumed independently. Scheduling, expiry and off-host storage are open. |
| Provider isolation | Attach a volume to its assigned service identity. Deny another tenant's mount and prevent the original writer from resuming after relocation. | Open. Local file locks only coordinate writers on one machine. |
| Promotion and recovery | Review each target independently. Restore into an isolated destination, verify the recovery point, revoke old access, then retire the preview and reclaim its quota. | Separate schema and access reviews and local offline recovery work. Branch retirement and hosted recovery remain open. |

Apply the [recovery policy and drills](10-recovery.md) to every advertised storage mode. Rehearse [preview environments and failover](14-apps.md#l05-rehearse-deployments-in-isolated-branches) independently of schema staging within a single journal.

**Requires** H04 R02 K02 L05

**Files** In Hemocortex, `docs/operations.md` and recovery tests. In the management service and CLI, provisioning, deployment and restore suites.

1. Provision regional projects through the dashboard, CLI and management API. Configure compute, pooling, replicas, scaling, network rules, TLS and custom domains. Support upgrades, maintenance, pause and resume.
2. Create isolated [pull request previews](https://supabase.com/docs/guides/deployment/branching) with separate credentials and seeds. Run migrations and tests in CI, promote reviewed changes through staging to production and remove temporary environments.
3. Schedule backups and support point-in-time recovery into an isolated project. Manage organizations, team permissions, audit logs, usage, quotas, budgets and billing. Expose logs, metrics, slow queries, alerts and log drains.

**Verify** Repeat H02 and H03 on a disposable hosted branch. Restore to a selected commit before a deletion and compare rows and indexes. Remove the branch and verify its credentials no longer work and its parent is unchanged.

**Stop** Require restore evidence for each supported format and publish recovery limits before offering managed recovery.
