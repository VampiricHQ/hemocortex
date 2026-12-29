# SQL in the development engine

Hemocortex parses SQL in Blood. It has its own storage format, transaction protocol, data types and execution rules. The `.Postgres` setting on `sql.Db` selects the placeholder convention used by Blood. Use the Hemocortex client to reach a server.

| Area | Available now |
| --- | --- |
| Schema | `CREATE TABLE`, `CREATE [UNIQUE] INDEX`, `IF NOT EXISTS`, `ALTER TABLE … ADD COLUMN` |
| Constraints | Single and composite primary keys, unique keys, defaults, identity, `NOT NULL`, row checks, references with restricted or cascading deletion |
| Writes | Single and multi-row `VALUES`, updates, deletes, `RETURNING`, targeted `ON CONFLICT … DO NOTHING` or `DO UPDATE` |
| Reads | Expressions, named columns, aliases, qualified stars, inner, cross and left joins, `WHERE`, `DISTINCT`, grouping, ordering, limit and offset |
| Aggregates | `COUNT`, `MIN`, `MAX`, `SUM`, distinct inputs and literal defaults via `COALESCE` |
| Predicates | Comparisons, `IS [NOT] NULL`, three-valued logic, list `IN`, inclusive `BETWEEN`, case-sensitive `LIKE` with % and _ wildcards |
| Transactions | Blood transaction methods, read-only snapshots, immediate write reservation, deferred optimistic validation and numbered savepoints |

Subqueries, general functions, window expressions, schema drops, stored procedures and wire compatibility with other databases are outside this subset. Transactions use the session API. SQL transaction-control statements are unsupported.

## Bound statements

Use either one-based numbered parameters such as `$1` or positional `?` markers. Keep values separate from SQL. A single statement permits one trailing semicolon. Unquoted names fold ASCII capitals to lowercase. Double quotes delimit names, single quotes delimit strings and doubling the delimiter escapes it. The lexer handles line and nested block comments. Syntax positions are byte offsets into UTF-8 text. The separate multi-statement script path rejects comments and rolls back the whole script on failure.

The [lexer](../engine/sql_lexer.blood) limits a statement to 1 MiB, 65,536 tokens and 65,535 parameters. The [expression parser](../engine/sql_expressions.blood) bounds recursion to 64. The executor limits a table to 512 columns, a projection to 1,024 items and a join to 32 sources. Work limits apply to comparisons, probes and materialized intermediates. These limits do not cap total database size or process memory. The [server](../server/README.md) also applies framing and response limits.

## Values

Integers are signed 64-bit values. Integer arithmetic is checked, including division by zero. Nonfinite real inputs and unsupported extensions fail. Integer and real comparison preserves large integer distinctions. Text compares in UTF-8 byte order and `length` counts Unicode scalar values. Binary values compare lexicographically and their length counts bytes. Boolean fields also support the constrained integer domain used by the example migrations. Null comparisons produce unknown. A filter accepts only true. A check rejects only false. A nullable unique key can occur more than once.

## Ordered indexes

Primary keys, unique constraints and declared indexes each maintain a vector of row ordinals sorted by the indexed columns. The engine can seek an equality prefix with two binary searches. It rechecks the predicate on the candidate rows in their original order. Compatible join keys and foreign key checks can use the same lookup. Other expressions use a scan. Updates, deletes and large batches rebuild affected orders. A small append inserts into the existing order. Snapshot rollback restores rows and orders together. Recovery reconstructs the indexes from the logical journal.

Run `blood test engine/index_tests.blood` to compare indexed and scanned results, including after rollback and reopen. Run the following from the repository root for a local experiment.

```sh
mkdir -p tmp
blood build hc_probe.main --release -o tmp/hc_probe
tmp/hc_probe
```

The [probe](../probe/main.blood) creates two copies of 4,096 records and adds one secondary index to one copy. Six rounds alternate the order of two 128-query batches. Each query executes the same parameterized SQL and checks its result. The CSV includes elapsed nanoseconds for the whole batch, with parsing and result checks. Setup, index construction, durability, network and application costs are excluded. This measures the engine’s read path only. The [application benchmark protocol](../roadmap/07-benchmarks.md) has separate requirements.
