# SQL in the development engine

Hemocortex parses SQL in Blood. The `.Postgres` setting on `sql.Db` selects Blood's placeholder convention. Hemocortex implements the subset below with its own storage and transaction protocol. It does not implement the complete PostgreSQL grammar, PostgreSQL wire protocol or either PostgreSQL or SQLite database files. Use the Hemocortex client to reach a server.

| Area | Available now |
| --- | --- |
| Schema | `CREATE TABLE` and `CREATE [UNIQUE] INDEX` with optional `IF NOT EXISTS`. Index keys are ordered column lists. `ALTER TABLE … ADD [COLUMN]` accepts one column without a new primary key or identity. |
| Constraints | Single or composite primary and unique keys, literal defaults, identity, `NOT NULL`, `CHECK`, column or table references. `ON DELETE` accepts `RESTRICT`, `NO ACTION` or `CASCADE`. The default restricts deletion. |
| Inserts | `INSERT INTO` with optional column list and `DEFAULT VALUES` or one or more parenthesized expression lists. Individual cells can use `DEFAULT`. `ON CONFLICT` supports a key list and `DO NOTHING` or `DO UPDATE SET … [WHERE …]` with `excluded.column`. Only `DO NOTHING` can omit the key. |
| Changes | `UPDATE … SET` with simultaneous assignments, `DELETE FROM`, optional aliases and `WHERE`. All three writes support projected `RETURNING` without aggregates. |
| Projection | `SELECT [DISTINCT]` with scalar expressions, `*`, `alias.*` and optional `AS` aliases. Without `FROM`, expressions see one empty input row. |
| Sources | Named tables and aliases, comma or `CROSS JOIN`, `[INNER] JOIN … ON`, `LEFT [OUTER] JOIN … ON`, then optional `WHERE`. |
| Aggregates | `COUNT(*)`, `COUNT`, `MIN`, `MAX` and integer `SUM` with an optional `DISTINCT` input. A top-level aggregate can use `COALESCE(aggregate, literal)`. Nonconstant, nonaggregate projections must match a `GROUP BY` expression when grouped. |
| Paging | `ORDER BY` expressions, projection aliases or one-based positions with optional `ASC` or `DESC` and `NULLS FIRST` or `LAST`. Ascending defaults to nulls last, descending to nulls first. Optional `LIMIT` then optional `OFFSET` each take a nonnegative integer literal or binding. |
| Predicates | Comparisons, `IS [NOT] NULL`, three-valued logic, list `[NOT] IN`, inclusive `[NOT] BETWEEN`, case-sensitive `[NOT] LIKE`. The wildcards `%` and `_` match any number of Unicode scalar values and exactly one respectively. |
| Transactions | Blood transaction methods, read-only snapshots, immediate write reservation, deferred optimistic validation and numbered savepoints |

Subqueries, common table expressions, set operations, right or full joins, `HAVING`, window expressions, schema drops and stored procedures are outside this subset. Begin, commit, rollback and savepoints use the session API.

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

The first update to an untouched table can also keep just one private row. A unique lookup must find exactly one candidate and the update must affect a secondary index. Changes to unique keys, foreign keys, identity columns or variable-width fields require a full copy. The writer still copies the index orders. For example, a transaction can insert a vote and update the story's score without copying the payload of every story. The writer exchanges the changed row at its original position under the mutex and restores the committed row before releasing the lock. A second write to that table first builds the full private table. The [point update tests](../engine/writer_point_tests.blood) exercise ties, rollback, recovery and readers of older versions.

Under the mutex the writer temporarily joins each set of new rows to its committed records. This allows a foreign key to reference an earlier insert in the same transaction. On every exit it separates the new rows again and restores the original indexes and counters before unlocking. This saves the cost of cloning existing payloads, but long transactions can move the same pending rows many times. Index storage still scales with table size.

An error on the first write to a table discards that private edit. For later appends, the engine restores the row count, identity counters, largest row size and index orders. A subsequent update backs up its target table. Conflicts that rewrite an existing row may require a full statement copy. The [append tests](../engine/writer_suffix_tests.blood) cover these transitions, disk-full failures and recovery.

Before a savepoint, delete or schema change, the writer constructs a complete snapshot. A partial writer exchanges the edited tables only after durable publication. If readers hold the old version, the engine keeps the inverse edits to reconstruct that version. A pinned reader temporarily reverses the changes under the mutex and restores the latest version on every exit, including query errors. Only one version can use this representation. Before another change, the engine materializes that predecessor if it is still pinned. More than 32 appended rows across all tables use a complete snapshot up front when a reader needs the previous version. This bounds the number of rows moved for each old read. See the [index and reader tests](../engine/sparse_tests.blood) and [isolation and reopen tests](../engine/writer_tests.blood).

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
