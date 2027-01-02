# Hemocortex Studio

[Roadmap](../ROADMAP.md) · [Local development reference](https://supabase.com/docs/guides/local-development) · [Platform reference](https://supabase.com/docs/guides/platform)

[Hemocortex Studio](../studio/README.md) is the [MIT-licensed](../LICENSE) database GUI. It runs locally with Blood and Vampiric Web. Hemocortex owns storage and client contracts. Vamp CLI launches the standalone executable and selects the project database. The goal is to make database workflows familiar to developers who use Supabase, while keeping local installations independent of any hosted service.

## Local development preview

Vampiric Web prebuilds the local interface. The [MCP tools](../studio/MCP.md) can edit the same records as the browser. Studio stores PNG, JPEG, WebP and still AVIF images in the development database and uses foreign keys for attachments. The static blog starter exports published records and referenced covers and galleries together. Local tools trust the machine owner. Hosted identity, object storage and tenant isolation remain separate work.

| Current command | Available locally | Limits |
| --- | --- | --- |
| `vamp db studio` | Edit SQL tables, review queued changes, inspect relationships, import and export CSV, run read-only SQL, store small images and connect an app over HTTP. | The raw API uses a broad developer key. Creating a table applies SQL directly. Versioned migrations remain an app concern. |
| [`vamp db studio --backend`](../studio/backend/README.md) | Create typed tables and optional columns, check permissions, register clients, manage app users, inspect private files, try public API reads, record requests and export private data. | A dedicated journal starts at project 2. The local owner approves fictional app logins. App policies apply through the project API. |
| [`vamp db studio --mcp`](../studio/MCP.md) | Connect a trusted local client to the raw database tools over standard input and output. | A client can change data directly. MCP runs separately from backend mode. |

The [local checks](../studio/README.md#checks) exercise both browser modes and restart behavior. Backend staging copies the schema without records within the same journal. Owners can [choose individual additions](../studio/backend/README.md#choose-individual-additions), review required parent tables and retry after reopening the journal. The new definitions start private. Owners can review policies and field visibility for [one table](../studio/backend/README.md#review-one-tables-api-access) or [2 to 32 tables together](../studio/backend/README.md#review-access-across-tables). A single transaction applies the selected changes to the original backend. Bounded change responses, versioned file metadata and expired-session cleanup are also available locally.

Backend owners can [download private files and review a batch deletion](../studio/backend/README.md#manage-private-files-in-studio). Each operation checks the displayed version. App users can protect their own deletes with `If-Match`. The [owner workflow](../studio/backend/local/file_review_tests.blood) and [API tests](../studio/backend/local/conditional_delete_tests.blood) use disposable local journals. Remote buckets and resumable uploads remain planned.

Keep Studio and the native database on trusted loopback. Startup refuses to migrate an unrelated or older mixed backend journal. [Keep the original intact and use a separate database](../studio/backend/README.md#keep-an-older-journal-safe).

## Application integration milestones

| Slice | Acceptance check | Status |
| --- | --- | --- |
| H02–H04 · [Client preview](../docs/app-clients.md) | Install both local packages, read private notes in Next.js and Rails, then check retries, row conflicts, change cursors and conditional storage. | Local preview. Owner-approved fictional sign-in only. |
| H02 · Schema workflow | Validate the downloaded schema with Vamp CLI, generate types, review in a second journal, retry and check the destination policy. | Development CLI and reviewed file transfer. |
| H03 · [Schema pull and drift](../studio/backend/README.md#deploy-a-schema-from-vamp-cli) | Use `vamp db schema pull` to export definitions and `--check PATH` to detect drift without exposing names in CI. | Development builds. Compares ordered names and types. Excludes access policies, exposure and rows. |
| H03 · [Local CLI deployment](../studio/backend/README.md#deploy-a-schema-from-vamp-cli) | Reveal a separate launch key, review additions to project 2, apply once and reject stale or wrong-project approvals. | Verified with the development CLI and standalone Studio. Restart invalidates the local key. |
| H04 · [Change subscriptions](../studio/backend/README.md#follow-table-changes) | Consume complete changes in both clients, resume from a cursor and stop after sign-out. | Verified with batch reads and continuous events in standalone Studio and Cloud on loopback. |
| H04 · [Live queries](../docs/app-clients.md#keep-a-filtered-page-up-to-date) | Maintain a filtered page after edits, refill it after deletes and clear it on revocation. | Both 0.2.0 client previews and a Next.js App Router streaming example. One query per notification. |
| H04 · [App sessions](../docs/app-clients.md#use-the-030-browser-session-helpers) | Start a request, approve it in Studio, exchange and refresh, recover from a separate browser and sign out. | The 0.3.0 Next.js and Rails previews passed on both loopback hosts. Owner-approved fictional addresses only. |
| H04 · Hosted identity | Sign in on a verified origin, rotate and revoke sessions, reject cross-project requests and stop subscriptions after access changes. | Production identity and hosted verification remain open. |
| H05–H06 · Schema deployment | Use a project-scoped key, review the diff, apply once and reject stale or revoked approvals. | Verified on a local Cloud process with `vamp db schema push`. |
| H06 · Managed deployment | Provision a hosted branch, promote a reviewed schema over HTTPS, then restore and verify the prior state. | Proposed. Requires tenant isolation and recovery evidence. |

## Remaining work

H01–H06 describe target workflows. A working local subset does not establish hosted support. Confirmed reset, generated SQL migrations, broadcast, presence, remote authorization, tenant isolation and managed recovery remain open. These tasks leave R01 and R04 unchanged.

## H01 Run a local project and open Studio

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

**Requires** H03

**Files** In Hemocortex, authorization and change feed contracts and isolation tests. In companion services, Auth, API and realtime integration suites.

1. Manage users, invitations, sessions, email templates, passwords, magic links, social sign-in, SSO and MFA. Capture local mail in a test inbox. Manage keys, roles, grants and row-level policies.
2. Generate REST and GraphQL APIs, interactive documentation and typed clients from the schema. Apply the same access rules to Studio, SQL and API requests.
3. Publish committed changes to authorized subscribers. Support broadcast and presence with project and channel permissions.

**Verify** Use two fictional Coven users. Compare visible rows across clients, revoke access during a subscription and roll back an edit. Check that private rows and aborted changes never reach unauthorized viewers.

**Stop** Require authenticated, encrypted connections and tested project isolation before enabling remote access.

## H05 Run companion services locally and online

**Requires** H04

**Files** In Hemocortex, search and extension specifications. In the CLI and companion services, configuration and integration tests.

1. Start configured services together locally. Manage buckets, files, policies, signed URLs, resumable uploads and image transformations.
2. Develop, test and deploy server-side functions. Manage secrets, webhooks, schedules, queues, retries and execution logs.
3. Track full-text, vector and geospatial queries, embedding workflows and an extension catalog. Publish the capabilities of each engine version.

**Verify** Upload a fictional story image, enqueue a transformation, retry a failed job and search the resulting record. Check expired links and cross-project access. Run the same fixtures locally and on an isolated hosted project.

**Stop** Keep production secrets and customer data out of local fixtures and previews.

## H06 Operate managed projects and preview branches

**Requires** H04 R02

**Files** In Hemocortex, `docs/operations.md` and recovery tests. In the management service and CLI, provisioning, deployment and restore suites.

1. Provision regional projects through the dashboard, CLI and management API. Configure compute, pooling, replicas, scaling, network rules, TLS and custom domains. Support upgrades, maintenance, pause and resume.
2. Create isolated [pull request previews](https://supabase.com/docs/guides/deployment/branching) with separate credentials and seeds. Run migrations and tests in CI, promote reviewed changes through staging to production and remove temporary environments.
3. Schedule backups and support point-in-time recovery into an isolated project. Manage organizations, team permissions, audit logs, usage, quotas, budgets and billing. Expose logs, metrics, slow queries, alerts and log drains.

**Verify** Repeat H02 and H03 on a disposable hosted branch. Restore to a selected commit before a deletion and compare rows and indexes. Remove the branch and verify its credentials no longer work and its parent is unchanged.

**Stop** Require restore evidence for each supported format and publish recovery limits before offering managed recovery.
