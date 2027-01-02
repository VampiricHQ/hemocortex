# Extension priorities and search

[Roadmap](../ROADMAP.md) · [Compatibility report](11-postgresql.md) · [Plans today](../bench/queries/README.md)

**X01 has an opt-in local implementation.** Use PostgreSQL names to identify migration needs. Implement selected behavior in Blood. Keep optional indexes and services out of the cost of an embedded application that does not enable them. Loading PostgreSQL shared libraries or running arbitrary installation scripts is outside this plan.

| Order | Reference | First useful behavior | Owner |
| --- | --- | --- | --- |
| First | [pg_stat_statements](https://www.postgresql.org/docs/18/pgstatstatements.html) | Find the query responsible for a slow page and explain its plan. | X01 |
| First | [Full-text search](https://www.postgresql.org/docs/18/textsearch-controls.html), [pg_trgm](https://www.postgresql.org/docs/18/pgtrgm.html), [unaccent](https://www.postgresql.org/docs/18/unaccent.html) | Rank stories and tolerate spelling and accent differences. | X02 |
| Alongside schema work | [citext](https://www.postgresql.org/docs/18/citext.html), [uuid-ossp](https://www.postgresql.org/docs/18/uuid-ossp.html), [pg_jsonschema](https://supabase.com/docs/guides/database/extensions/pg_jsonschema) | Map only tested case rules, UUID generators and validation keywords. Report unsupported locales, generators and schemas. | X02, P02, C04 |
| Alongside jobs | [pg_cron](https://supabase.com/docs/guides/cron), [pgmq](https://supabase.com/docs/guides/queues), [pg_net webhooks](https://supabase.com/docs/guides/database/webhooks) | Run scheduled, queued and outbound work after commit through a companion worker. | [L03](14-apps.md#l03-deliver-background-work-from-committed-changes) |
| Next | [pgvector](https://github.com/pgvector/pgvector) | Find related content with permission filters and measurable recall. | X03 |
| Workload dependent | [PostGIS](https://postgis.net/docs/ST_DWithin.html) | Find venues within a radius, initially limited to points. | X04 |

Use [PostgreSQL extension packaging](https://www.postgresql.org/docs/18/extend-extensions.html) as a lifecycle reference. Require a P01 manifest per capability with a name, version, owners, dependencies, test fixtures, supported SQL, required permissions, resource limits, storage version and upgrade path. Track **native**, **translated**, **companion service** and **unsupported** separately. Never accept `CREATE EXTENSION` as a no-op. Show the exact translation for review.

For each new capability, exercise enablement on a fresh database, dependency conflicts, upgrade on a copy, rollback, reopen, backup and restore. Refuse removal while dependent columns, expressions or indexes remain. Refuse restore with a required implementation missing. Pin reference versions and publish failures and skipped cases. Keep features experimental until both builds pass.

## X01 Explain a slow request without recording private data

**Requires** P01

**Files** In Hemocortex, `engine/`, `server/`, Studio query inspector, `bench/queries/` and diagnostics tests.

- [x] Group explicitly measured reads in a bounded [project and role meter](../engine/diagnostics.blood). Inspect access paths, counts, timing and logical memory without saving SQL or rows.
- [x] [Explain a journal snapshot](../docs/query-diagnostics.md) and compare measured results before and after adding an index. Refuse writes and corrupted archives.
- [x] Exercise plan and analysis through Vamp CLI against the same operator and backup.
- [x] [Measure a ranked read after recovery](../docs/query-diagnostics.md#measure-a-ranked-read-after-recovery). Compare the plan, shape and five access paths of a four-definition query through Vamp and the operator. Account for every temporary scan.
- [x] [Trace a ranked join](../docs/query-diagnostics.md#inspect-a-ranked-join) across stored and temporary sources. [Verify](../engine/sql_cte_mixed_explain_tests.blood) all eight trace slots, shared budgets, grant changes and redacted reports on a verified journal. Keep the estimate scoped to the first stored access.
- [x] [Trace grouped reads](../docs/query-diagnostics.md#inspect-grouped-results) in a CTE or its final query. Verify measured paths and result counts, with an estimate of the first stored read and a redacted backup report.
- [x] [Test a proposed secondary index](../docs/query-diagnostics.md#try-an-index-without-changing-the-database) in memory on one verified journal snapshot. Compare ordered results and report candidate visits, build time and ordinal bytes through the operator and Vamp CLI.
- [x] [Inspect a redacted plan or compare two analyses](../docs/query-diagnostics.md#compare-reports-in-studio) in standalone Studio. Reject unmatched shapes, unrecognized paths, private fields and inconsistent measurements.
- [ ] Cover server and transaction timing, automatic recommendations with write and space costs, live Studio activity, sampling and the 512 MB overhead trial.

1. Group statements by normalized structure within one project and role. Bound memory and cardinality. Measure calls, errors, execution and wait time, rows examined and returned, index probes and temporary bytes. Separate request, queue, execution and commit time.
2. Connect an opaque request ID to the actual chosen plan. Add `EXPLAIN` without execution and an explicitly requested, budgeted `EXPLAIN ANALYZE` for read-only queries. Show estimated and measured rows and suggest candidate indexes with write and space costs.
3. Surface slow operations, lock waits, long-lived readers, archive lag and storage growth in Studio. Export bounded metrics with sampling and reset rules. Make all index changes reviewable.

**Verify** Trace a slow Nightwire page to its scan, add an index on a disposable branch and compare plans and results. Include the instrumentation overhead on the 512 MB profile. Check logs, plans and diagnostics from a second project for private values.

**Stop** Never retain bindings, raw request bodies or unbounded query text by default. Reject an analysis request that might write or send external events.

## X02 Find a story by title, typo or passage

**Requires** P03 P04

**Files** In Hemocortex, text operators, indexes, planner, reference corpus and Studio search. In C04, a projection from structured blocks.

- [x] [Search authorized stories](../search/README.md) using weighted titles and bodies, ordered phrases, trigram matching, opt-in accent folding and UTF-8 highlight ranges. Recheck each page after access changes and recovery.
- [ ] Add SQL operators, transactional indexing, dictionary upgrades, Studio inspection and workload comparisons with the permitted scan.

1. Test a subset of `tsvector`, `tsquery`, `@@` and `ts_rank` for weighted titles and bodies, phrase search and stable pagination. Add highlights, trigram similarity and opt-in accent folding. Test case-insensitive unique keys separately from fuzzy search. Version dictionaries, locale and case rules.
2. Maintain a transactional inverted index. Update it with the row and any extracted text. Recheck access before ranking, totals, suggestions or snippets. Rebuild on a copy after dictionary changes.
3. Compare supported operators against pinned fixtures. Measure index size, write cost, update delay and query latency. Offer a bounded scan fallback when an index cannot be used.

**Verify** Find a story by a misspelling and by a phrase in a paragraph. Update, roll back, withdraw access, delete and restore. Compare every indexed result with the authorized scan, including Unicode, ties and the last page.

**Stop** A hidden draft must never affect visible counts, hints or highlights. Publish ranking differences and unmatched locale behavior.

## X03 Combine exact vector and text results before approximating

**Requires** X02 L03

**Files** In Hemocortex, vector codecs and operators, retrieval fixtures, optional indexes and Studio inspection. In companion workers, embedding jobs.

- [x] [Rank exact vector and hybrid results](../search/vector.md) within one authorized snapshot. Test model and dimension mismatches, changed source text, zero vectors, ties, rollback and restored access.
- [x] [Refresh changed title and body passages](../search/blocks.md) with an explicitly selected local encoder. Reuse unchanged blocks, reject withdrawn or stale work, rank authorized passages and resume incomplete jobs after journal recovery.
- [x] [Retire an owner's passages](../search/blocks.md#retire-passages-after-deletion-or-withdrawal) for one provider, model and width after withdrawal or deletion. [Test earlier recovery points](../search/block_retire_tests.blood), revocation, ID reuse and repeated removal.
- [ ] Measure recall, time, memory and recovery for an optional approximate index against the exact baseline.

1. Define finite fixed-dimension vectors, L2 and cosine distance, zero-vector behavior and deterministic ties. Establish exact top-k among permitted rows. Combine lexical and vector ranks with a documented formula and return source row and block IDs.
2. Key embeddings by project, content revision, model and dimensions. Recompute changed blocks only. Require an explicit provider choice before sending content off-host. Discard stale work after edits, deletion or withdrawal.
3. Evaluate opt-in HNSW against the exact authorized set at several filter selectivities. Record recall at k, p95 latency, build time, write cost, peak memory and recovery time. Provide exact fallback when filtering underfills results.

**Verify** Compare a small known corpus with pgvector and an exhaustive scan. Change the model, revoke access during indexing, interrupt a rebuild and reopen. Require the same authorized source revisions and report recall separately for each budget.

**Stop** No approximate default without a declared recall target and reproducible evidence. Do not mix embedding spaces or use private text in another project's results.

## X04 Find nearby places with explicit distance semantics

**Requires** P02 P04

**Files** In Hemocortex, geometry codecs, distance functions, planner and geospatial reference fixtures.

- [x] [Query nearby published points](../search/geography.md) on an authorized snapshot. Compare the bounding box with a full scan, recheck access between pages and recover moved or deleted venues.
- [x] Compare spherical distances and radius decisions with PostGIS and record the polar, date line and rounding differences. Check both scan and GiST reference pages.
- [ ] Integrate the point type and operators with SQL. Validate a persistent spatial index against the permitted scan and measure its cost.

1. Start with WGS84 longitude and latitude points, range checks and a documented geography distance in metres. State the supported reference system, precision and boundary rule.
2. Support a point subset of `ST_DWithin` and nearest-first ordering. Use bounding boxes to select candidates, then check actual distance and policy. Defer polygons, projections and spatial joins to separate measured requests.

**Verify** Compare scans and indexed results with pinned PostGIS for coincident points, exact-radius ties, high latitudes and crossings of the antimeridian. Test a private venue and invalid coordinates.

**Stop** Reject mixed coordinate systems and unsupported geometries. Publish the tolerance and failing cases before describing compatibility.
