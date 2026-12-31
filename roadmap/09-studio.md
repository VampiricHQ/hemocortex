# Vampiric Studio for Hemocortex and managed projects

[Roadmap](../ROADMAP.md) · [Local development reference](https://supabase.com/docs/guides/local-development) · [Platform reference](https://supabase.com/docs/guides/platform)

Aim for Supabase workflow parity across local and hosted projects. Start with editable records. Hemocortex owns database behavior and the client contracts. Vamp CLI owns the proposed commands and local orchestration. Studio provides a shared browser interface. Vampiric Cloud operates hosted services. Track each workflow separately for local and hosted releases, including missing engine features and reproducible checks. These tasks leave R01 and R04 unchanged.

## Local development preview

Vampiric Web prebuilds the local interface. The [MCP tools](../studio/MCP.md) can edit the same records as the browser. Studio stores PNG, JPEG, WebP and still AVIF images in the development database and uses foreign keys for attachments. The static blog starter exports published records and referenced covers and galleries together. Local tools trust the machine owner. Hosted identity, object storage and tenant isolation remain separate work.

The [Studio guide](../studio/README.md) describes the first working slice of H01 and H02. Vamp CLI 0.0.3 runs `vamp db studio` in the foreground. Ctrl+C closes its own project, and attaching to a running server leaves that server under its existing owner. The editor uses the live schema, compares original values inside each write transaction and commits one table's queued changes together. The browser also supports a local table creator, read-only SQL and a session-scoped HTTP data API.

Separate background start and stop commands, confirmed reset, row version identifiers, migration promotion, per-user authorization and managed deployment remain open. The local table creator previews SQL and executes it directly. It does not write a migration. These checks leave the hosted milestones open.

## H01 Run a local project and open Studio

**Requires** N04 V05

**Files** In Hemocortex, `spec/support.md`, server and client tests. In Vamp CLI, `db.blood`, `db_tests.blood` and the local setup guide.

1. Have `vamp db start` launch the standalone server on loopback with a persistent file per project. Report the `hc://` address, health, ports and logs. Support concurrent projects and offline use without a Cloud login.
2. Open `vamp db studio` against the app’s running server. Keep the file under one owner. Restrict browser access to the local session and show the project, environment and role on every screen.
3. Stop only that project’s processes with `vamp db stop`. Preserve data. Offer a separate confirmed reset that replays migrations and seeds.

**Verify** Start two disposable projects, seed Nightwire, browse its stories in Studio and restart it. Check that the same rows return and the other project stays online and unchanged.

**Stop** Keep the preview listener on trusted loopback. Never expose it as a hosted endpoint.

## H02 Edit records and review batches in Studio

**Requires** H01 Q06

**Files** In Hemocortex, transaction and catalog specifications and client tests. In Studio, table editor and browser tests.

1. Browse, search, filter, sort and paginate rows. Insert, duplicate, edit inline or in a form, and delete records. Support typed fields, related-record pickers, nulls and defaults. Preview CSV imports and export filtered results.
2. [Queue edits](https://supabase.com/changelog/42460-queue-table-inserts-edits-and-deletes-on-the-table-editor) and show before and after values. Allow discard or atomic save. Confirm destructive changes. Require stable keys for updates and deletes. Check the original row version within the write transaction.
3. Enforce permissions and constraints on the server. Roll back the whole batch on failure. Preserve drafts and identify conflicts so users can reconcile changes.

**Verify** Create a story in the app, edit it in Studio and check the app after restart. Race a second editor, then try an invalid foreign key in a mixed batch. Verify no partial writes. Repeat with a denied write on a disposable hosted project in H06.

**Stop** Keep rows without reliable identity read-only. Never silently overwrite a concurrent edit.

## H03 Design schemas and promote migrations

**Requires** H02

**Files** In Hemocortex, `spec/sql.md`, catalog and query plan tests. In Studio and Vamp CLI, schema editor, SQL editor and migration tests.

1. Diagram relationships. Manage tables, columns, keys, constraints, indexes, views, functions and triggers as engine support lands. Preview SQL and save versioned migrations.
2. Offer SQL completion, history, saved queries, results export, plans and performance and security recommendations. Gate writes by role and support testing row policies as a selected user.
3. Link a project, pull its schema, detect drift, generate diffs and preview pending migrations. Track applied versions. Rehearse promotion against a second local server before connecting Cloud.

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

**Files** In Hemocortex, search and extension specifications. In Vamp CLI and Cloud, service configuration and shared integration tests.

1. Start configured services together locally. Manage buckets, files, policies, signed URLs, resumable uploads and image transformations.
2. Develop, test and deploy server-side functions. Manage secrets, webhooks, schedules, queues, retries and execution logs.
3. Track full-text, vector and geospatial queries, embedding workflows and an extension catalog. Publish the capabilities of each engine version.

**Verify** Upload a fictional story image, enqueue a transformation, retry a failed job and search the resulting record. Check expired links and cross-project access. Run the same fixtures locally and on an isolated hosted project.

**Stop** Keep production secrets and customer data out of local fixtures and previews.

## H06 Operate managed projects and preview branches

**Requires** H04 R02

**Files** In Hemocortex, `docs/operations.md` and recovery tests. In Cloud and Vamp CLI, provisioning, deployment and restore suites.

1. Provision regional projects through the dashboard, CLI and management API. Configure compute, pooling, replicas, scaling, network rules, TLS and custom domains. Support upgrades, maintenance, pause and resume.
2. Create isolated [pull request previews](https://supabase.com/docs/guides/deployment/branching) with separate credentials and seeds. Run migrations and tests in CI, promote reviewed changes through staging to production and remove temporary environments.
3. Schedule backups and support point-in-time recovery into an isolated project. Manage organizations, team permissions, audit logs, usage, quotas, budgets and billing. Expose logs, metrics, slow queries, alerts and log drains.

**Verify** Repeat H02 and H03 on a disposable hosted branch. Restore to a selected commit before a deletion and compare rows and indexes. Remove the branch and verify its credentials no longer work and its parent is unchanged.

**Stop** Require restore evidence for each supported format and publish recovery limits before offering managed recovery.
