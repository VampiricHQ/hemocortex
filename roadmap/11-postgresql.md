# PostgreSQL compatibility for existing applications

[Roadmap](../ROADMAP.md) · [Current SQL](../spec/sql.md) · [Native protocol](../spec/protocol.md) · [Extension priorities](12-extensions.md)

**P01 verified locally for a bounded subset.** Try the [static schema review](../docs/postgresql-preflight.md) before planning a move. Today `.Postgres` selects Blood's placeholder convention. The engine already supports bound writes, constraints, joins, upserts, `RETURNING`, `BYTEA` and session savepoints. Its native listener is private to trusted loopback.

Use the [Q06 PostgreSQL 18 reference](../test/corpus/README.md) and record the exact minor and extension versions. Publish separate results for SQL semantics, schema and data interchange, driver compatibility and each optional capability. A supported query must survive rollback, reopen and restore on both Hemocortex builds. Report known differences, rejected inputs and missing runs.

## P01 Explain what will migrate before making changes

**Verified locally.** [Static PostgreSQL preflight](../docs/postgresql-preflight.md).

**Requires** Q06 N04

**Files** In Hemocortex, `spec/sql.md`, `spec/support.md`, capability reports, `test/reference/` and `tools/maintenance/`. In Vamp CLI and Studio, migration review.

- [x] Review bounded declarations and integer-parameter reads without running SQL. Check source locations, dependencies and redaction.
- [x] Publish the same capability JSON from the library and server. Reject a changed source or report in the operator command.
- [x] Exercise HTML and JSON review in standalone Studio and verification against the same operator output in Vamp CLI. See the [local results](../ROADMAP.md#compatibility-and-asset-checkpoints).

Expand the supported subset with reviewed translations and reference fixtures as applications encounter additional blockers.

1. Start with a read-only report for a PostgreSQL schema export and representative parameterized queries. Inventory types, constraints, expressions, functions, triggers, policies, indexes and extension dependencies. Classify each as tested directly, requiring a named translation, or blocked. Include source locations and affected objects.
2. Publish the same versioned capability list from the library and server. Include engine, catalog, wire, storage format, limits and [extension versions](12-extensions.md). Bind reviews to those inputs. Require a fresh comparison after drift.
3. Expand the corpus one real application failure at a time. Keep the source SQL, reduced fixture, expected values, error class and any translation together. Offer a machine-readable report without literals or customer records.

**Verify** Analyze a supported Nightwire schema, then add an unsupported function used by a default and a dependent view. Explain both blockers in Studio and CI without mutating a database. Change a version pin and invalidate the review.

**Stop** Never execute an uploaded dump as a script or silently ignore unknown statements. A parse success alone cannot establish support.

## P02 Preserve application values and query structured data

**Requires** P01

**Files** In Hemocortex, parser, value codecs, catalog, journal and page formats, `client/`, `schema/` and typed reference fixtures.

- [x] Compare [explicit scalar conversions](../schema/postgresql-values.md) for UUIDs, dates, UTC microseconds and scaled decimal amounts with PostgreSQL 18.6. Reject silent rounding and overflow.
- [x] Bind and recover the [invoice example](../examples/invoice.blood) using existing text and integer columns. Test retries, conflicts and exact amounts on both storage variants and through local clients.
- [x] Compare [bounded JSON and JSONB host projections](../schema/postgresql-json.md) with PostgreSQL 18.6. Preserve the distinction between missing data, SQL NULL and JSON null. Verify duplicate keys, array order and containment.
- [x] Compare [one-dimensional arrays](../schema/postgresql-arrays.md), null elements, positions, membership and containment with PostgreSQL 18.6 using explicit application mappings.
- [ ] Add negotiated native SQL types, defaults, versioned encodings, structured operators, indexes and generated client support.

1. Qualify one type family at a time. Start with UUID, date, `timestamptz` and exact `numeric(p,s)`. Define bounds, conversion, ordering, defaults and client round trips. Capture generated IDs and timestamps once so replay preserves the exact committed values.
2. Add [JSON and JSONB](https://www.postgresql.org/docs/18/datatype-json.html) with explicit duplicate-key semantics and ordered arrays. Start with `->`, `->>`, `#>` and JSONB containment via `@>`. Distinguish absent fields, JSON null and SQL null. Compare indexed predicates with scans. Follow with typed arrays, membership and containment.
3. Version the encoding across storage, backups, parameters, results and generated clients. Require negotiated support on both ends. Keep old journals readable and require an explicit upgrade on a copy for incompatible changes.

**Verify** Compare money rounding, overflow, offset-equivalent timestamps, repeated keys, a reordered article and nullable arrays with PostgreSQL. Check scans against indexes after updates and recovery. Retry a generated ID after a lost reply.

**Stop** Reject lossy decimal conversion, invalid encodings and old readers that cannot preserve a value. Do not expose credentials or arbitrary code through defaults.

## P03 Support common application queries and schema changes

**Requires** P01

**Files** In Hemocortex, SQL grammar, binder, planner and catalog in `engine/`, migration tests and `test/corpus/`. In Studio, H03 migration review.

- [x] [Combine reads with UNION ALL](../spec/sql.md#combining-reads-with-union-all) in both stores. Compare pagination, ties, nulls and binding with PostgreSQL 18.6. Keep unsupported branch shapes out of the accepted grammar.
- [x] [Filter grouped reads with HAVING](../spec/sql.md#filtering-groups-with-having). Check joins, null tests, aggregate expressions, limits, hidden fields and revocation.
- [x] [Check for related rows with EXISTS and NOT EXISTS](../spec/sql.md#filtering-rows-with-exists). Compare a paged friends-only feed with duplicate and null keys against PostgreSQL 18.6. [Test](../engine/sql_exists_tests.blood) both stores through rollback and restore, plus restricted journal reads.
- [x] [Inspect foreign keys](../spec/sql.md#inspecting-foreign-keys) with a bounded owner query on both storage engines. Report ordered column pairs, implicit primary keys and delete rules. [Exercise snapshots and limits](../engine/show_foreign_keys_tests.blood). This Hemocortex command is separate from PostgreSQL catalog compatibility.
- [x] [Rank a paged feed](../spec/sql.md#ranking-a-paged-feed) with `ROW_NUMBER`, `RANK` and `DENSE_RANK`. Compare ties, nulls and paging with PostgreSQL 18.6. [Test](../engine/sql_window_tests.blood) the 16,384-row bound, recovery on both stores and revoked shares in journal app sessions.
- [x] [Filter ranked results with one read-only CTE](../spec/sql.md#filtering-a-ranked-feed-with-a-cte). Compare the top story per author and a friends-only feed with PostgreSQL 18.6. [Check](../engine/sql_cte_tests.blood) the 16,384-row definition limit, both stores through recovery, and revoked journal access.
- [x] [Explain a ranked feed](../spec/sql.md#explaining-a-ranked-feed) with one base table. Estimate base access without evaluating expressions. [Test](../engine/sql_cte_explain_tests.blood) separate analysis of both scans, workspace limits, revoked access and redacted backup reports.
- [x] [Chain up to four read-only CTEs](../spec/sql.md#chaining-read-only-ctes) to rank each author's picks together. Compare prepared pages and grouped totals with PostgreSQL 18.6. [Test](../engine/sql_cte_chain_tests.blood) shared work limits, ordered scans, revoked access, rollback and restore on both stores.
- [x] [Join independent CTEs and reuse named results](../spec/sql.md#joining-named-cte-results). Compare profiles, per-author rankings and totals, self-joins and `EXISTS` with PostgreSQL 18.6. [Check](../engine/sql_cte_join_tests.blood) shared budgets, revoked grants and two-table rollback and recovery on both stores.
- [x] [Join CTEs with stored tables](../spec/sql.md#joining-ctes-with-stored-tables) in later definitions and the final query. Compare a ranked feed, grouped counts and savepoint rollback with PostgreSQL 18.6. [Check](../engine/sql_cte_mixed_tests.blood) name resolution, grants, indexed and reference costs, pending writes, pinned readers and recovery on both stores.
- [x] [Inspect a ranked join](../docs/query-diagnostics.md#inspect-a-ranked-join) with up to eight source references. Bind every join, estimate the first stored access and measure all paths. [Check](../engine/sql_cte_mixed_explain_tests.blood) report redaction, current grants and refusal of unsupported plans.
- [x] [Combine up to four existence tests](../spec/sql.md#filtering-rows-with-exists) with `AND`. Compare a friends-only feed that excludes muted authors with PostgreSQL 18.6. [Test](../engine/sql_exists_tests.blood) isolated inner aliases, hidden fields, revoked shares, shared scan accounting, and recovery on both stores.
- [x] [Diagnose grouped reads across CTEs](../docs/query-diagnostics.md#inspect-grouped-results). Check the first definition's estimate, compare the grouped results with a reference scan and verify redacted operator reports from backup.
- [ ] Extend subqueries beyond existence conjunctions and add views. Qualify catalog changes, transactional migrations and backfills separately.

1. Start with `EXISTS`, correlated subqueries, nonrecursive CTEs, `UNION ALL` and `HAVING`. Add views and window ranking for paged feeds. Specify null behavior, ties, evaluation order and resource limits before optimizing.
2. Expose a documented subset of `information_schema` and `pg_catalog`. Add transactional rename and dependency-checked drop, generated columns and partial and expression indexes. Preview locks, rewrites and incompatible clients. Exercise additive migration, resumable backfill, validation and a separately reviewed removal.
3. Use measured plans to prioritize range scans and covering indexes. Preserve a scan oracle and show the chosen plan, rows visited, sort cost and memory limits through [X01](12-extensions.md#x01-explain-a-slow-request-without-recording-private-data).

**Verify** Compare a ranked story per author and a friends-only feed against PostgreSQL with nulls, ties and empty results. Interrupt a backfill and an index build. Reopen, resume and compare the catalog and every result with a fresh migration.

**Stop** Block destructive drift, dangling dependencies and plan changes that alter results. Publish unsupported grammar and isolation differences.

## P04 Enforce row and column access in the engine

**Requires** P01

**Files** In Hemocortex, `engine/session.blood`, authorization, binder and executor, `server/`, Studio policy review and isolation fixtures. Cloud supplies verified hosted identity.

- [x] Bind [trusted embedded sessions](../docs/app-access.md) to a journal, project, principal, role and membership epoch. Check read shares and visible columns before joins, grouping and compound reads.
- [x] Check ownership and expected revisions for typed changes. Return only granted fields. Reject attempts to transfer ownership and [test access after recovery](../engine/history_access_tests.blood).
- [x] [Replace the complete access catalog](../docs/app-access.md#replace-the-complete-access-catalog) in an isolated journal transaction. Verify roles and shares after reopening and [reject stale sessions](../tools/maintenance/recovery_access_tests.blood).
- [x] [Reauthorize an embedded SQL repair](../docs/operations.md#recover-a-related-sql-row) against fresh grants and the replacement membership. Require the same owner on a composite foreign key. [Check shared and withdrawn readers](../tools/maintenance/recovery_related_tests.blood) and keep app-session foreign key writes disabled.
- [x] [Read scoped primary keys](../docs/app-access.md#read-owner-scoped-primary-keys) in an explicitly read-only journal session. [Verify column grants, joins, share withdrawal and epoch changes](../engine/key_reader_tests.blood). Reject write grants and mutations through this handle.
- [x] [Read a binary and Boolean key after selective recovery](../tools/maintenance/recovery_typed_key_tests.blood) and deny a revoked reader. [Recover Boolean IDs and typed alternate keys](../engine/graph_alternate_types_tests.blood) without coercing integer values or following reassigned parents.
- [ ] Qualify other storage and query paths, app HTTP, Studio policy previews, subscriptions, pooling and authenticated remote sessions.

1. Define roles, grants, column visibility and [row security](https://www.postgresql.org/docs/18/ddl-rowsecurity.html). Separate owner privileges from app roles. Bind principal and project through a trusted session. Default to denial when row security is enabled without an applicable policy.
2. Check visible rows with `USING` and proposed values with `WITH CHECK`. Cover reads, joins, aggregates, upserts, `RETURNING` and every new query path as it lands. Require invoker access for app views. Keep raw developer credentials out of app sessions.
3. Provide a policy test runner with fictional principals and expected allow or deny outcomes. Show owners which rule changed an outcome before deployment. Retest subscriptions, caches and pooled connections on grant changes.

**Verify** Let two Coven users share a post, withdraw friendship and try to transfer ownership. Compare engine, HTTP and Studio-as-user results. Repeat across projects with identical row IDs, after pooling and after restore. Verify denial on both old and proposed rows.

**Stop** A service account with broad table access cannot stand in for this test. Keep remote access gated on authenticated, encrypted transport and demonstrated tenant isolation in H04.

## P05 Move a dataset in and out with a reconciliation report

**Requires** P02 P03 P04 K01

**Files** In Hemocortex, maintenance import and export, catalog, `test/reference/` and restore fixtures. In Vamp CLI, plan and resume commands.

1. Read a consistent source snapshot. Translate reviewed definitions and stream bounded [COPY](https://www.postgresql.org/docs/18/sql-copy.html) text or CSV through standard input and output. Support quoted newlines, null markers and binary escapes. Use policy-checked inserts for protected targets.
2. Load into a fresh private destination. Track source snapshot, chunk receipts and stable IDs. Rebuild indexes and reconcile identities, constraints, privileges and required capabilities. Provide a reverse export and a list of mappings that cannot round-trip.
3. Start with a stated write pause. Report outstanding changes and require a verified rollback copy and a second review before cutover. Later support catch-up from an ordered source feed with gap detection.

**Verify** Move a fictional PostgreSQL app to each build and back to an empty PostgreSQL instance. Interrupt a chunk, retry, compare counts, canonical values and denied reads, and insert the next generated ID. Reject an unsupported policy before exposing any data.

**Stop** Never import server-side file paths, shell commands or grants by default. Totals alone cannot prove a successful migration.

## P06 Connect existing PostgreSQL tools through an optional endpoint

**Requires** P02 P03 P04

**Files** In Hemocortex, a separate server protocol adapter, session tests, driver fixtures and compatibility report.

1. Keep HC clients and embedded use independent. Add an opt-in loopback endpoint for a pinned [PostgreSQL v3 protocol subset](https://www.postgresql.org/docs/18/protocol-flow.html). Support startup, simple query, transaction commands, result metadata, SQLSTATE and cancellation.
2. Add extended Parse, Bind, Describe, Execute and Sync, including type OIDs, prepared plans, invalidation after DDL, failed transaction state and bounded results. Negotiate formats explicitly. Reset role, settings and prepared state between tenants.
3. Publish per-version journeys for `psql` and libpq, then the drivers used by one Rails and one Node app. Track introspection, migrations, parameter binding, pooling and reconnect separately. Show the actual engine identity.

**Verify** Run an unchanged parameterized app query, fail a statement, recover at Sync and roll back. Cancel a slow read and disconnect during commit. Confirm a reused connection sees only its own principal and that uncertain writes require reconciliation.

**Stop** No claim of drop-in PostgreSQL, binary file compatibility or support for untested tools. Require H04 before any remote use.
