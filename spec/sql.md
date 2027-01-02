# SQL in the development engine

Hemocortex parses SQL in Blood. The `.Postgres` setting on `sql.Db` selects Blood's placeholder convention. Hemocortex implements the subset below with its own storage and transaction protocol. It does not implement the complete PostgreSQL grammar or either PostgreSQL or SQLite database files. Native `hc_server` clients use the Hemocortex client over [wire v1](protocol.md). Separately, the opt-in `hc_pgwire` binary offers a [bounded PostgreSQL v3 wire subset](../docs/pgwire.md) on IPv4 loopback for `psql` and libpq tools; over that endpoint `BEGIN`, `COMMIT`, `ROLLBACK` and savepoint statements map onto the same session API. Neither client speaks the other's protocol.
Use the [read-only PostgreSQL preflight](../docs/postgresql-preflight.md) to review declarations and representative queries against a bounded subset of this grammar.

Hemocortex parses SQL in Blood. The `.Postgres` setting on `sql.Db` selects Blood's placeholder convention. Hemocortex implements the subset below with its own storage and transaction protocol. It does not implement the complete PostgreSQL grammar, PostgreSQL wire protocol or either PostgreSQL or SQLite database files. Use the Hemocortex client to reach a server.

| Area | Available now |
| --- | --- |
| Schema | `CREATE TABLE` and `CREATE [UNIQUE] INDEX` with optional `IF NOT EXISTS`. Index keys are ordered column lists. `ALTER TABLE … ADD [COLUMN]` accepts one column without a new primary key or identity. |
| Catalog | [`SHOW COLUMNS`](#inspecting-the-live-schema) lists columns. [`SHOW FOREIGN KEYS`](#inspecting-foreign-keys) lists every local and referenced column pair in the same transaction's schema. |
| Constraints | Single or composite primary and unique keys, literal defaults, identity, `NOT NULL`, `CHECK`, column or table references. `ON DELETE` accepts `RESTRICT`, `NO ACTION` or `CASCADE`. The default restricts deletion. |
| Inserts | `INSERT INTO` with optional column list and `DEFAULT VALUES` or one or more parenthesized expression lists. Individual cells can use `DEFAULT`. `ON CONFLICT` supports a key list and `DO NOTHING` or `DO UPDATE SET … [WHERE …]` with `excluded.column`. Only `DO NOTHING` can omit the key. |
| Changes | `UPDATE … SET` with simultaneous assignments, `DELETE FROM`, optional aliases and `WHERE`. All three writes support projected `RETURNING` without aggregates. |
| Projection | `SELECT [DISTINCT]` with scalar expressions, `*`, `alias.*` and optional `AS` aliases. Without `FROM`, expressions see one empty input row. |
| Combined reads | [`UNION ALL`](#combining-reads-with-union-all) combines two to eight simple reads and keeps duplicate rows. One final ordering and page apply to the entire result. |
| Sources | Named tables and aliases, comma or `CROSS JOIN`, `[INNER] JOIN … ON`, `LEFT [OUTER] JOIN … ON`, then optional `WHERE`. |
| Existence filters | [`WHERE [NOT] EXISTS`](#filtering-rows-with-exists) supports up to four tests joined by `AND`. Each uses one inner table and can refer to the outer row. |
| Aggregates | `COUNT(*)`, `COUNT`, `MIN`, `MAX` and integer `SUM` with an optional `DISTINCT` input. A top-level aggregate can use `COALESCE(aggregate, literal)`. Nonconstant, nonaggregate projections must match a `GROUP BY` expression when grouped. |
| Group filters | [`GROUP BY … HAVING`](#filtering-groups-with-having) accepts up to eight comparisons or null tests joined by `AND`. |
| Window ranking | [`ROW_NUMBER()`, `RANK()` and `DENSE_RANK()`](#ranking-a-paged-feed) rank filtered rows before final sorting and pagination. |
| Common table expressions | [Filter a ranked feed](#filtering-a-ranked-feed-with-a-cte), [chain reads](#chaining-read-only-ctes) or join up to four read-only `WITH` definitions [to one another](#joining-named-cte-results) or [to stored tables](#joining-ctes-with-stored-tables). |
| Paging | `ORDER BY` expressions, projection aliases or one-based positions with optional `ASC` or `DESC` and `NULLS FIRST` or `LAST`. Ascending defaults to nulls last, descending to nulls first. Optional `LIMIT` then optional `OFFSET` each take a nonnegative integer literal or binding. |
| Predicates | Comparisons, `IS [NOT] NULL`, three-valued logic, list `[NOT] IN`, inclusive `[NOT] BETWEEN`, case-sensitive `[NOT] LIKE`. The wildcards `%` and `_` match any number of Unicode scalar values and exactly one respectively. |
| Transactions | Blood transaction methods, read-only snapshots, immediate write reservation, deferred optimistic validation and numbered savepoints |

Other subqueries and window expressions, recursive or writable common table expressions, `UNION` without `ALL`, `INTERSECT`, `EXCEPT`, right or full joins, schema drops and stored procedures are outside this subset. Begin, commit, rollback and savepoints use the session API.

## Ranking a paged feed

Show each author's highest-scoring visible story before showing anyone's second story. Give tied scores the same place. Use the story ID to choose a stable display position within a tie.

```sql
SELECT s.id AS story, s.author,
       ROW_NUMBER() OVER (PARTITION BY s.author ORDER BY s.score DESC NULLS LAST, s.id) AS pos,
       RANK() OVER (PARTITION BY author ORDER BY score DESC NULLS LAST) AS place,
       DENSE_RANK() OVER (PARTITION BY author ORDER BY score DESC NULLS LAST) AS tier
FROM stories s
WHERE s.visible = $1
ORDER BY pos, s.author NULLS LAST, story
LIMIT $2 OFFSET $3
```

For scores of 7, 7 and 4 in one partition, the [ranking functions](https://www.postgresql.org/docs/18/functions-window.html) produce these values.

| Score | Position | Place | Tier |
| --- | --- | --- | --- |
| 7 | 1 | 1 | 1 |
| 7 | 2 | 1 | 1 |
| 4 | 3 | 3 | 2 |

The [window executor](../engine/sql_window.blood) ranks the rows left after access checks, joins and `WHERE`. Omit `PARTITION BY` for a single partition. Null partition keys group together. Each window needs its own `ORDER BY` and accepts the usual direction and null ordering per column. Rows tied on every order key share their `RANK` and `DENSE_RANK`. `ROW_NUMBER` resolves any remaining tie by input order. Include a unique final key for repeatable positions across databases. A separate outer `ORDER BY` sets the page order and can refer to a ranking alias or output position.

Use up to four ranking functions as complete projection items. Each accepts up to eight direct input columns across its partition and order keys combined. Window keys cannot use output aliases, ordinals or expressions. Grouped reads, aggregates, frames, named windows, compound reads, write projections and ranking directly in `WHERE` or the outer `ORDER BY` are unsupported. [Read diagnostics](#explaining-a-ranked-feed) accept ranking only inside a bounded CTE. Static PostgreSQL preflight still rejects window syntax.

The filtered input is limited to 16,384 rows before any output paging. The normal read limits also apply. Catalog inspection includes ranking in `group_bytes`. In addition to singleton groups, the workspace reserves 64 bytes plus 16 bytes per input row for sorting, then 64 bytes plus 8 bytes per row for each rank vector. A small `LIMIT` cannot evade these bounds.

The [ranking tests](../engine/sql_window_tests.blood) cover both stores through rollback, commit, reopen and restore. A disposable PostgreSQL 18.6 run matched the feed page, column labels on an empty result, tied ranks, null partitions, left join, existence filter and changes to the top two stories after publication and rollback.

## Filtering a ranked feed with a CTE

To show just the highest-scoring visible story per author, bind `$1` to true and `$2` to 1. Increase `$2` to keep more stories per author. The last two parameters page the combined feed.

```sql
WITH ranked AS (
    SELECT s.id AS story, s.author, s.score,
           ROW_NUMBER() OVER (PARTITION BY s.author ORDER BY s.score DESC NULLS LAST, s.id) AS pos,
           RANK() OVER (PARTITION BY s.author ORDER BY s.score DESC NULLS LAST) AS place
    FROM stories s WHERE s.visible = $1
)
SELECT r.story, r.author, r.score, r.pos, r.place FROM ranked r
WHERE r.pos <= $2
ORDER BY r.score DESC NULLS LAST, r.story
LIMIT $3 OFFSET $4
```

The story ID breaks score ties for `pos`. Filter on `place` instead to include every story tied at the cutoff. Null authors share a partition. A null cutoff returns no rows and preserves the output labels.

The [binder](../engine/sql_cte.blood) resolves each independent [common table expression](https://www.postgresql.org/docs/18/queries-with.html) against the caller's snapshot and grants. Reads may use joins, an existence filter, grouping or window ranking under the usual rules. A reference to an earlier definition sees only its projected columns, even if it has the same name as a stored table. An optional list such as `WITH ranked(story, author) AS (…)` renames the first columns in order. An [untyped null output](https://www.postgresql.org/docs/18/typeconv-select.html) becomes nullable text.

## Chaining read-only CTEs

To rank each author's best stories against the other picks, assign the global tier **after** filtering by author position. Bind `$1` to true, `$2` to the number of picks per author, and `$3` and `$4` to the page size and offset. Equal scores share a tier. The story ID breaks ties for paging.

```sql
WITH visible_posts(story) AS (
    SELECT id, author, score FROM stories WHERE visible = $1
), ranked AS (
    SELECT story, author, score,
           ROW_NUMBER() OVER (PARTITION BY author ORDER BY score DESC NULLS LAST, story) AS pos
    FROM visible_posts
), picks AS (
    SELECT story, author, score FROM ranked WHERE pos <= $2
), feed AS (
    SELECT story, author, score, DENSE_RANK() OVER (ORDER BY score DESC NULLS LAST) AS tier
    FROM picks
)
SELECT story, author, score, tier FROM feed
ORDER BY tier, story LIMIT $3 OFFSET $4
```

## Joining named CTE results

Show each author's top visible stories alongside their total visible story count and an optional profile label. Both `ranked` and `totals` reuse `visible_posts`. The separate `profiles` read filters authors before the left join, so an inactive profile leaves a null label and the story stays in the feed.

```sql
WITH visible_posts(story, creator, points) AS (
    SELECT s.id, s.author, s.score FROM stories s WHERE s.visible = $1
), profiles AS (
    SELECT id, label FROM authors WHERE active = $2
), ranked AS (
    SELECT p.story, p.creator, p.points,
           ROW_NUMBER() OVER (PARTITION BY p.creator ORDER BY p.points DESC NULLS LAST, p.story) AS pos
    FROM visible_posts p
), totals AS (
    SELECT creator, COUNT(*) AS n FROM visible_posts GROUP BY creator
)
SELECT r.story, u.label, r.points, t.n FROM ranked r
LEFT JOIN profiles u ON u.id = r.creator
LEFT JOIN totals t ON t.creator = r.creator
WHERE r.pos <= $3
ORDER BY r.points DESC NULLS LAST, r.story LIMIT $4 OFFSET $5
```

Bind `$1` and `$2` to true, `$3` to 1, `$4` to 10 and `$5` to 0. The [fixture](../engine/sql_cte_join_tests.blood) returns stories 4, 1 and 7. Story 7 has no author. The window groups null authors together, but the equality join on a null author finds no matching total, so `n` is null.

## Joining CTEs with stored tables

Pick the top visible stories for active authors. Join the stored `authors` table inside `picked`, then look up each author's optional badge in the final read.

```sql
WITH ranked AS (
    SELECT id AS story, author AS creator, score AS points,
           ROW_NUMBER() OVER (PARTITION BY author ORDER BY score DESC NULLS LAST, id) AS pos
    FROM stories WHERE visible = $1
), picked AS (
    SELECT r.story, r.creator, a.label, r.points FROM ranked r
    JOIN authors a ON a.id = r.creator
    WHERE a.active = $2 AND r.pos <= $3
)
SELECT p.story, p.label, p.points, b.badge FROM picked p
LEFT JOIN badges b ON b.author = p.creator
ORDER BY p.points DESC NULLS LAST, p.story LIMIT $4 OFFSET $5
```

With `(true, true, 1, 10, 0)`, the [fixture](../engine/sql_cte_mixed_tests.blood) returns story 1, Aster, 7 points and the Builder badge. With `(true, false, 2, 10, 0)`, it returns Briar's stories 4 and 5, both with a null badge. The indexed plan for the first page visits 22 rows across five sources. The reference scan visits 39. Both charge the same logical probes.

Each source in a definition or the final read can be a stored table or an earlier CTE. In `WITH authors AS (SELECT id FROM authors)`, the definition reads the stored table. Later references to `authors` can see only the projected `id`. Use distinct aliases for a self-join and qualify ambiguous columns. Stored reads use the caller's transaction snapshot, pending changes and current grants. A temporary result can appear on either side of a join or an existence filter.

## CTE scope and limits

Use one to four distinct names. Every definition must contribute to the final read.

All reads share one parameter sequence and bind before evaluation. Hemocortex materializes each definition once in declaration order, including its ordering and page. Repeated references scan that result again. No temporary survives the statement.

- Each definition admits at most 16,384 rows per read stage, including filtered input before paging. **All temporary results together** must fit 16,384 rows and 32 MiB including labels. Lower caller limits apply. Only the final response spends the result byte budget.
- With multiple definitions or multiple final sources, the reads and final query share 4,000,000 logical probes, 8,000,000 group comparisons and 8,000,000 comparisons for `DISTINCT` projections and aggregates. A small final page cannot bypass earlier work or errors.
- Catalog inspection lists all stored and temporary scans in order. It sums visits, charges each definition once in `materialized_bytes`, reports the other stages' high-water marks and uses the final page for `top_n`.

Forward CTE references, nested definitions, recursion, materialization hints, writes and `UNION ALL` in a CTE statement are unsupported. Static PostgreSQL preflight rejects `WITH`.

The [single](../engine/sql_cte_tests.blood), [chained](../engine/sql_cte_chain_tests.blood) and [joined](../engine/sql_cte_join_tests.blood) fixtures cover binding, shared limits, revoked journal access and rollback, reopen and restore on both stores. Disposable PostgreSQL 18.6 runs matched prepared pages, ties, nulls, empty result labels, grouped totals, quoted aliases, self-joins, existence filters and a rollback after changes to both stories and authors.

The [mixed fixture](../engine/sql_cte_mixed_tests.blood) also matched PostgreSQL 18.6 on the ranked feed, per-author totals including zero, `EXISTS`, `NOT EXISTS`, name resolution and rollback to a savepoint after writes to three tables. Both stores check pending inserts, pinned readers across commit, reopen and restore. Journal app sessions check grants on each side and reject hidden fields and revoked access.

## Explaining a ranked feed

Use [`Catalog.explain`](../engine/explain.blood) for the [single definition](#filtering-a-ranked-feed-with-a-cte), [linear chain](#chaining-read-only-ctes) or [ranked join](#joining-ctes-with-stored-tables). It binds every scope and join before estimating the first stored source's access path, row count and candidate upper bound. It evaluates no expressions. A unique lookup can reduce that bound to one. The bound applies only to the first access. Later joins can return many matches per row.

Request [`ReadMeter.measure`](../engine/diagnostics.blood) separately to execute the read. The trace reports each access path in definition and join order. On the [eight-story fixture](../engine/sql_cte_explain_tests.blood), the single definition visits eight source rows and seven visible ranked rows, then returns three stories with `pos <= 1`. The four-definition chain visits 28 rows across five scans (8 + 7 + 7 + 3 + 3). The [ranked join](../engine/sql_cte_mixed_explain_tests.blood) visits 22 rows (8 + 7 + 5 + 1 + 1) using primary-key lookups for authors and badges. The peak stage size includes all temporary rows and labels. All sources share a limit of 4,000,000 visits.

For a [verified journal backup](../docs/query-diagnostics.md#inspect-a-ranked-join), save the query with literal values in place of its parameters. Run `hc_maintain explain plan JOURNAL_BACKUP SELECT_FILE` or `hc_maintain explain analyze JOURNAL_BACKUP SELECT_FILE`. The operator can read the entire archive. In an application, supply a freshly authorized catalog for each read. The project and role isolate counters and fingerprints. They do not grant access to rows.

This diagnostic subset requires a single stored source in the first definition and at least one source in each later read. At least one definition must rank rows, or a definition or the final query must group or aggregate rows. Later definitions and the final query may join stored tables and earlier named results. Both modes admit up to eight source occurrences across the statement, counting repeated names. Ordering inside `OVER`, `HAVING` on groups, and outer filtering, ordering and paging are supported. The estimate's `grouped` flag describes the first definition. Measured paths and counts cover the complete query. A separate inner `ORDER BY`, existence filters, query-level `DISTINCT` and outer ranking are outside this subset. Index trials still reject `WITH`. These are host and operator commands. The SQL parser accepts the query itself without an `EXPLAIN` prefix.

## Filtering rows with EXISTS

Page stories from a viewer's friends. A story appears once even if several friendship records match. The final sort key resolves ties.

```sql
SELECT s.id AS story, s.score FROM stories s
WHERE EXISTS (
    SELECT 1 FROM friends f WHERE f.author = s.author AND f.viewer = $1
)
ORDER BY score DESC NULLS LAST, story
LIMIT $2 OFFSET $3
```

To hide muted authors, add `AND NOT EXISTS (SELECT 1 FROM muted m WHERE m.author = s.author AND m.viewer = $1)` before `ORDER BY`.

The [executor](../engine/sql_reads.blood) takes the first inner row for which the predicate is true. False and unknown both continue the search. `NOT EXISTS` keeps an outer row if the search finds no match. In this example, a null story author cannot match by equality, even if a friendship also has a null author. The outer projection and grouping see only the surviving story rows.

This [PostgreSQL EXISTS](https://www.postgresql.org/docs/18/functions-subquery.html#FUNCTIONS-SUBQUERY-EXISTS) subset requires one table in each scope and a literal `SELECT 1`. Qualify references to the outer row inside the optional inner `WHERE`. Unqualified names there resolve only against the inner table. Separate tests can reuse an inner alias. Each inner alias must differ from the outer one, and references to a sibling test's inner table are out of scope. The outer `WHERE` accepts up to four existence tests connected by `AND`. Scalar outer conditions, `OR`, nested subqueries, inner grouping or pagination, and `UNION ALL` branches with subqueries are unsupported.

All sources use the same snapshot and app grants. Automatic and reference paths evaluate the tests in written order for each successive set of surviving rows. Each scan stops at its first match. All scans share a ceiling of 4,000,000 visited rows. The outer input must fit the 100,000-row and 32 MiB workspace limits before filtering. Each temporary pair must fit the 1 MiB row and workspace bounds. Lower `ReadLimits` apply. Catalog inspection counts each source occurrence. Static PostgreSQL preflight and standalone query diagnostics still reject this syntax.

The [tests](../engine/sql_exists_tests.blood) exercise both stores through rollback, commit, reopen and restore. They also check hidden fields, withdrawn shares and read limits. A disposable PostgreSQL 18.6 run matched the page, empty result labels, duplicate and null handling, grouped counts and `NOT EXISTS` results before and after a friendship change.

## Filtering groups with HAVING

Use `WHERE` to select input rows and `HAVING` to filter the resulting groups. This query ranks authors who meet both a story count and a total score threshold.

```sql
SELECT a.id AS author, COUNT(DISTINCT p.id) AS stories, SUM(p.score) AS total
FROM authors a LEFT JOIN posts p ON a.id = p.author
WHERE a.id >= $1
GROUP BY a.id
HAVING COUNT(DISTINCT p.id) >= $2 AND SUM(p.score) >= $3
ORDER BY total DESC, author
LIMIT $4 OFFSET $5
```

Each test starts with a grouped input column or a supported aggregate, including `COALESCE(SUM(p.score), 0)`. Compare it to a literal or parameter with `=`, `<>`, `!=`, `<`, `<=`, `>` or `>=`, or use `IS NULL` or `IS NOT NULL`. Combine up to eight tests with `AND`. Only groups for which the whole filter is true proceed to projection, `DISTINCT`, sorting and paging. For instance, `SUM(p.score) IS NULL` keeps groups with no non-null scores. Comparing that sum to `NULL` with `=` yields unknown and drops the group.

The [filter](../engine/sql_having.blood) binds against the same authorized input as the query. Aggregates can be absent from the projection. Output aliases, `OR`, nested aggregates, comparisons between aggregates, `HAVING` without an explicit `GROUP BY`, and grouped branches in `UNION ALL` are unsupported. The filter shares the existing aggregate comparison budget and charges its operands against the read workspace. The PostgreSQL preflight and standalone query diagnostics still reject `HAVING`.

The [native tests](../engine/sql_having_tests.blood) cover both providers after reopen, column grants, revoked shares and workspace boundaries. A disposable PostgreSQL 18.6 comparison matched the ranked page, empty result labels, null-extended rows and filters using unprojected aggregates.

## Combining reads with UNION ALL

Use a single read to page posts and replies together. The first branch supplies the output labels. Include enough sort keys to decide ties when comparing results across databases.

```sql
SELECT id AS item, score AS points, 'post' AS kind FROM posts WHERE id >= $1
UNION ALL
SELECT id, votes, 'reply' FROM replies WHERE id >= $1
ORDER BY points DESC NULLS LAST, 1, kind
LIMIT $2 OFFSET $3
```

Each branch accepts scalar projections, stars, aliases, an optional single table and an optional `WHERE`. Omit parentheses around branches. Joins, grouping, aggregates, `DISTINCT` and branch-specific ordering or paging are unavailable in a compound read. Parameter numbering spans the whole statement. The [binder](../engine/sql_union.blood) checks every branch before scanning any of them, including empty branches and queries with `LIMIT 0`.

The expanded column counts must match. Each output position accepts one concrete catalog type plus nulls. For example, mixing integers with reals or text fails with `.Constraint`. If every branch supplies an untyped null, the page catalog reports `.Null`. The first branch determines the column names even when it produces no rows.

Without ordering, Hemocortex appends branches from left to right in their ordinary scan order. A final `ORDER BY` accepts unambiguous output names and one-based integer positions, with the usual direction and null ordering. Ties retain append order. Ordering by a parameter, qualified field, arbitrary expression or later branch's unique label fails. The engine applies `OFFSET` and `LIMIT` after ordering.

All branches share one snapshot and one statement budget. The sum of source row counts is limited to 4,000,000 reference probes even with index lookups. The combined projection is limited to 100,000 rows and 32 MiB including sort keys before paging. Each projected row is limited to 1 MiB. The result budget covers the first branch's labels and the returned rows. Lower `ReadLimits` apply across the whole read. Catalog inspection reports accesses in branch order. The PostgreSQL preflight continues to flag compound queries for review.

The [native tests](../engine/sql_union_tests.blood) exercise both storage engines, rollback and reopen, indexed and reference reads, and exact budget boundaries. A disposable PostgreSQL 18.6 comparison matched the example's labels, ordered page and empty result, along with repeated numbered parameters and null rows.

## Inspecting the live schema

Run `SHOW COLUMNS` as a single `.Query` with no parameters on either provider. The [catalog query](../engine/show_columns.blood) lists tables in creation order and columns in definition order. An empty database returns the same nine labels with no rows. A read-only transaction sees the schema at its start. A writer also sees its own pending definitions.

| Field | Meaning |
| --- | --- |
| `table_name`, `column_name` | Stored identifiers, preserving quoted names. Quote identifiers when generating SQL and double any embedded double quotes. |
| `data_type` | `integer`, `text`, `boolean`, `real` or `bytes`. The integer boolean domain reports `boolean`. |
| `nullable`, `primary_key`, `identity`, `has_default` | Boolean flags. Every member of a composite primary key reports true for `primary_key`. An explicit `DEFAULT NULL` sets `has_default`. An automatically generated identity sets `identity`. |
| `reference_table`, `reference_column` | The target of an unambiguous single-column foreign key, resolving an omitted target column to its primary key. Both fields are empty strings for no reference, composite references or multiple references on the same column. |

The [transaction tests](../engine/show_columns_tests.blood) cover rollback and reopen. The [client trace](../server/process_tests.blood) checks typed results through the server. Normal read and wire limits apply to the complete result.

### Inspecting foreign keys

Run `SHOW FOREIGN KEYS` as a single owner `.Query` with no parameters. It reads the current schema on the journal and page providers, including the writer's uncommitted definitions. An application session using `query_as` cannot inspect this metadata.

The [catalog query](../engine/show_foreign_keys.blood) returns one row per paired column in table creation order, then foreign key declaration order, then column order. Group by `(table_name, key_number)` and keep each group in `position` order. A column can participate in several separate keys. An empty result still has all seven labels.

| Field | Type | Meaning |
| --- | --- | --- |
| `table_name` | Text | Referencing table, preserving quoted spelling |
| `key_number` | Integer | One-based foreign key number within that table |
| `position` | Integer | One-based pair number within the foreign key |
| `column_name` | Text | Local column |
| `reference_table` | Text | Referenced table |
| `reference_column` | Text | Paired target column, resolved in primary key order when omitted |
| `delete_cascade` | Boolean | True for `ON DELETE CASCADE`. False for `RESTRICT`, `NO ACTION` and the default. |

The [native tests](../engine/show_foreign_keys_tests.blood) cover composite and overlapping keys, rollback, reopen and exact read limits. A row, workspace or result limit violation fails the entire query with `.Usage`.

## Statement shapes under test

| Source | Operations |
| --- | --- |
| [Vampiric database contract](https://github.com/VampiricHQ/web/blob/main/framework/web/database_tests.blood) | Generated record identity, boolean, nullable note, 64-bit amount, unique title, restricted replies, bound insert with `RETURNING`, update by ID and ordered reads |
| [Migration ledger](../engine/sql_engine_tests.blood) | Create `schema_migrations` if absent, select versions and checksums in ascending version order, insert version, name and checksum in the migration transaction |
| [Nightwire](workloads.md#nightwire) | Count distinct voters and replies across left joins, group by story fields, order by score descending then ID ascending, page with limit and offset, enforce a unique member and story pair |
| [Coven](workloads.md#coven) | Update and delete a canonical friendship, join on either member orientation and filter by author or accepted friendship for feed, count and direct reads |
| [Fangmates](workloads.md#fangmates) | Insert a directed decision, count the reciprocal like, insert a canonical match and check membership before writing a message |

The [parser tests](../engine/sql_parser_tests.blood) compare the parsed and bound forms of a feed query, exercise all statement variants and run Blood's `sql.migrate` twice across a real reopen. The [F03 reference model](../engine/outcomes_tests.blood) defines expected outcomes independently of SQL. Parsing an application query alone does not establish concurrent behavior.

## Bound statements

The [parser](../engine/sql_parser.blood) builds a typed statement tree before requesting the automatic write transaction. The expression nodes contain postfix instructions. Parsing a parameter copies a typed value from its slot into a literal leaf. The value never becomes SQL text. Binding resolves source names, aliases and fields to table and column slots against the execution snapshot. This lets later statements in a script use tables created earlier in the same script. The journal records the original statement and typed parameters separately for replay.

Use one-based numbered parameters such as `$1` in any order, including repeats, or positional `?` markers in occurrence order. The highest numbered slot or the positional marker count must equal the supplied argument count. Mixing styles, zero, missing arguments and excess arguments fail with `.Usage`. DDL and scripts take no bindings. Use `.Query` for a select, `.Returning` for a write with `RETURNING`, and `.Exec` otherwise.

Unquoted names start with an ASCII letter, underscore or non-ASCII character, then allow those characters, ASCII digits and dollar signs. Only ASCII capitals fold to lowercase. Double quotes preserve a nonempty name and single quotes delimit a string. Double the matching delimiter to embed it. Backslashes are ordinary characters. `--` starts a comment through the next line feed. Block comments delimited by `/*` and `*/` can nest.

One statement accepts one optional trailing semicolon. `exec_script` accepts semicolon-separated `.Exec` statements, skips empty entries and uses the same lexer. Delimiters in quotes or comments cannot split statements. The entire script parses before the writer is reserved. If binding, constraint checks or execution then fail, the private snapshot and staged journal are discarded together. A storage failure during commit can still have an unknown outcome.

Syntax errors carry a zero-based UTF-8 byte offset in the original statement or complete script. An unterminated quote or block comment points to its opener. A missing final token points to the end of the input. Resource limits and invalid API arguments usually return `.Usage`. Unknown names resolve to `.NotFound` and ambiguous fields to `.Usage`.

## Statement rollback inside a transaction

On the logical journal path, an immediate transaction reserves the single writer. The [writer](../engine/writer.blood) uses the committed catalog as a stable base. For a plain insert or `ON CONFLICT DO NOTHING`, it keeps the new rows, column counters and index changes privately between statements. Existing row payloads stay in the committed table. A standalone insert uses the same path.

The first single-row append to a populated indexed table records one insertion position per changed index. The writer temporarily borrows the committed index vectors under the database mutex. It reverses every completed insertion before unlocking, even if a later unique constraint or foreign key check fails. A skipped row can still advance an identity. A second mutation of the same table first applies the saved positions to private copies of the indexes. A multi-row insert uses its own orders from the start. A shift near the front of a large index still moves many ordinals.

The first update to an untouched table can keep just one private row if a complete unique lookup finds exactly one candidate. The change must affect only fixed-width fields outside unique keys, local foreign keys and identity columns. If a secondary key changes, the immediate writer keeps private index orders. Otherwise it borrows the unchanged orders. A second write to that table first builds the full private table. An automatic update with other active readers follows the same rules. With no other transaction, a [ranked autocommit](../engine/point_order.blood) can instead calculate every affected index position before the journal commit and install the row and ordinal changes after it succeeds. See the [point update](../engine/writer_point_tests.blood) and [autocommit](../engine/autocommit_update_tests.blood) tests.

Under the mutex the writer temporarily joins each set of new rows to its committed records. This allows a foreign key to reference an earlier insert in the same transaction. On every exit it separates the new rows again and restores the original indexes and counters before unlocking. This saves the cost of cloning existing payloads, but long transactions can move the same pending rows many times. Index storage still scales with table size.

An error on the first write to a table discards that private edit. For later appends, the engine restores the row count, identity counters, largest row size and index orders. A subsequent update backs up its target table. Conflicts that rewrite an existing row may require a full statement copy. The [append tests](../engine/writer_suffix_tests.blood) cover these transitions, disk-full failures and recovery.

Before a savepoint, delete or schema change, the writer constructs a complete snapshot. A partial writer installs its edited tables only after durable publication. At most one older generation can rely on inverse edits. A pinned read temporarily reverses those edits under the mutex and restores the latest version on every exit, including query errors. If another reader needs the intervening generation, the engine first materializes the older one.

For consecutive single-row appends on one table, the second append can save the original indexes once. The old reader uses the original row prefix and saved indexes for scans, joins, counts and ordered pages. This leaves the suffix in place, regardless of how many further single-row appends arrive. The first pinned bulk transaction still uses a full snapshot above 32 appended rows. Upgrading an old deferred reader copies only the rows visible at its own sequence.

For repeated unindexed scalar updates of the same row, a single before-image suffices. For different rows the engine can undo up to 32 point edits, newest first, if each affected table has a maximum estimated row width of at most 64 KiB. Only the old rows are retained for those edits. Other combinations can still require a catalog copy. See the [long-reader tests](../engine/tail_tests.blood), [index tests](../engine/sparse_tests.blood) and [isolation and reopen tests](../engine/writer_tests.blood).

Only a successful statement adds bytes to the transaction journal. Savepoints and the durable commit protocol are unchanged. The [rollback tests](../engine/statement_undo_tests.blood) check both internal state and what a new connection sees after reopening.

## Read-only transactions

On the logical journal path, `BEGIN` in read-only mode pins the committed sequence. Readers of that sequence share one immutable catalog. When a writer successfully publishes a later version, the previous catalog stays available only while a reader still needs it. Reads bind against the pinned schema even if no query ran before the writer committed.

The engine releases the retained version after its final reader commits, rolls back or disconnects. Different long-running snapshots can still keep multiple catalogs resident. The [snapshot tests](../engine/pinned_read_tests.blood) cover overlapping versions, out-of-order exits, failure and cleanup.

### Deferred transactions

Blood's `sql.tx` starts a deferred transaction. It pins the same snapshot as a read-only transaction until it attempts a write or creates a savepoint. That first operation copies the pinned version into private storage, or takes ownership of a retained catalog if this transaction was its last reader. A failed write leaves the transaction on its private snapshot. This avoids copying every record and index for a page that only reads.

The original sequence still determines whether a writer may commit. An intervening durable transaction makes a deferred write stale even if a skipped insert left the rows unchanged. In that case the pin can follow the identical catalog, but commit must return `Busy`. The [deferred tests](../engine/deferred_tests.blood) cover overlapping readers, historical writes, rollback, savepoints and conflict detection.

## Operators and limits

From lowest to highest precedence, expressions use `OR`, `AND`, prefix `NOT`, comparisons and predicates, `+` and `-`, then `*` and `/`. Comparison operators are `=`, `!=`, `<>`, `<`, `<=`, `>` and `>=`. Binary operators at one precedence associate left to right. Parentheses override precedence. A minus sign can prefix a numeric literal. Scalar functions are `length` and `coalesce`. Expression evaluation is eager, including boolean operands and scalar coalesce arguments.

The [lexer](../engine/sql_lexer.blood) accepts at most 1 MiB of UTF-8 and 65,536 tokens per call, including a complete script. Trivia and the end marker consume no token slots. Single statements accept at most 65,535 arguments. The [expression parser](../engine/sql_expressions.blood) starts at depth zero and rejects recursion beyond 64 with a syntax error. A table has at most 512 columns, a projection at most 1,024 items before and after star expansion and a join at most 32 sources. Each bind occurrence costs 64 bytes plus the text or binary payload against a 32 MiB budget. The transaction journal body is limited to 16 MiB. Separate comparison, probe and intermediate limits apply during execution. These limits do not cap total database size or process memory. The [server](../server/README.md) also applies framing and response limits.

## Values

| Values | Representation and rules |
| --- | --- |
| `INT`, `INTEGER`, `BIGINT`, `SERIAL`, `BIGSERIAL` | Signed 64-bit. Out-of-range integer literals are syntax errors. Arithmetic accepts integers only. Overflow and division by zero fail with `.Constraint`. Division truncates toward zero. |
| `REAL`, `FLOAT`, `FLOAT8` | Finite binary64. Decimal literals require a leading digit and a point. Exponent notation is unsupported. Assigning an integer to a real column can round. Mixed numeric comparisons preserve differences above 2⁵³. |
| `BOOL`, `BOOLEAN` | False sorts before true. Only the inline integer domain `CHECK (column IN (0,1))` additionally accepts 0 and 1 and stores booleans. |
| `TEXT`, `VARCHAR` | UTF-8 in byte order with no case folding. `length` counts Unicode scalar values. No length declaration. |
| `BYTEA`, `BLOB` | Bound byte vectors compare lexicographically. `length` counts bytes. |
| `NULL` | Ordinary comparisons and arithmetic with null yield unknown. `WHERE` and `ON` accept only true. A check rejects only false. Nullable unique keys may repeat. Aggregates except `COUNT(*)` ignore null inputs. |

Other implicit conversions and comparisons of unrelated types fail with `.Constraint`. Extension values fail with `.Usage`. Serial columns, `GENERATED BY DEFAULT AS IDENTITY`, `AUTOINCREMENT` and single integer primary keys without a default use an increasing identity counter. An explicit value can advance the counter.

## Ordered indexes

Primary keys, unique constraints and declared indexes each maintain a vector of row ordinals sorted by the indexed columns. The engine can seek an equality prefix with two binary searches. It rechecks the predicate on the candidate rows in their original order. Compatible join keys and foreign key checks can use the same lookup. Other expressions use a scan.

For a single row identified by a unique key, an update to a fixed-width ranking field can [move its ordinal](../engine/point_order.blood) in affected secondary indexes. The engine compares the previous and replacement keys before moving any entries. Equal keys stay in row order. Assignments affecting uniqueness, foreign keys, identity or variable widths use the general path. The [index tests](../engine/point_order_tests.blood) compare these moves against a full rebuild. Snapshot rollback restores rows and orders together. Recovery reconstructs the indexes from the logical journal.

### Filtering the first table in a join

For a two-table inner join on equal columns of the same type, the planner can use a bound from `WHERE` to seek the first table. For example, a lookup by visitor handle can read a single visitor and probe the room by ID. The executor still evaluates the original join and the complete filter, including room expiry. The [20,000-visitor fixture](../engine/join_seek_tests.blood) compares this path to the reference scan for both a hit and a miss.

This requires maintained row size bounds for both tables, a conjunction of supported comparisons, and enough room for the full unfiltered product under the reference limits. An outer join, a potentially failing expression, or a product that cannot be proved to fit keeps the original first-table scan. The second table can still use its own index.

### Mixed sort directions

For a query like the following, an index on `(board, points, id)` can find a single result deep in the ranking without sorting all matching stories.

```sql
SELECT id FROM stories WHERE board = 7
ORDER BY points DESC, id ASC LIMIT 1 OFFSET 49000
```

The engine finds the range for board 7, counts backward from the end to locate the right score, then counts forward within the group tied at that score. It preserves insertion order for exact ties. Ascending scores with descending IDs work too.

The [shortcut](../engine/mixed_order.blood) requires one equality filter, a matching three-column index, direct non-null integer columns and a result of at most 128 rows. It falls back to the regular executor if it cannot establish the original pre-limit memory bounds. The [parity tests](../engine/mixed_order_tests.blood) compare pages with the reference sort. The diagnostic inspection path continues to show the general plan.

### Local checks

Run `blood test engine/index_tests.blood` to compare indexed and scanned results, including after rollback and reopen. Run the following from the repository root for a local experiment.

```sh
mkdir -p tmp
blood build hc_probe.main --release -o tmp/hc_probe
tmp/hc_probe
```

The [probe](../probe/main.blood) creates two copies of 4,096 records and adds one secondary index to one copy. Six rounds alternate the order of two 128-query batches. Each query executes the same parameterized SQL and checks its result. The CSV includes elapsed nanoseconds for the whole batch, with parsing and result checks. Setup, index construction, durability, network and application costs are excluded. This measures the engine’s read path only. The [application benchmark protocol](../roadmap/07-benchmarks.md) has separate requirements.

## Independent relational checks

The [Q06 corpus](../test/corpus/README.md) compares deterministic histories with an independent ordered-vector model. The offline suite reopens Hemocortex after each operation and checks the failure reducer. An explicit provider job runs the same cases on real SQLite and a fresh loopback PostgreSQL 18 cluster. The [standalone runner](../test/reference/main.blood) owns every database it uses and requires both references to finish. The corpus documents the SQL translations, error classes, supported types and transaction differences.

```sh
blood test --engine native -k Q06
blood run hc_reference.main -- --providers 606 32
```

[Catalog recovery](../engine/ddl_recovery_tests.blood) exercises a page-backed schema change and related writes through checkpoint under simulated cuts. It verifies the stored records and named index ordinals independently before checking the query results.
