# Inspect a read on a local snapshot

Use a verified journal backup on a trusted machine. The operator has access to its entire contents. Keep the query file and reports private. This workflow requires neither a running database nor an enabled network service.

Start with the [invoice example](postgresql-preflight.md#preserve-scalar-values-in-an-application). Request the plan first. Ask for analysis separately to run the read with fixed limits.

```sh
umask 077
printf '%s\n' 'SELECT public_id FROM invoices WHERE amount_minor = 9007199254740993' > "$work/read.sql"
"$maint" explain plan "$work/invoice-snapshot" "$work/read.sql"
"$maint" explain analyze "$work/invoice-snapshot" "$work/read.sql"
```

**Plan** binds the read without evaluating expressions. The simple form accepts one source with no ORDER BY, joins or compound reads. A [ranked or grouped read](../spec/sql.md#explaining-a-ranked-feed) can use up to four CTEs. Start with one stored table in the first definition. Later definitions and the final query may join stored tables and earlier results. The estimate uses the ordinary candidate selector for **the first stored access only**. A complete unique equality search can return at most one candidate. Other paths use the table row count as the upper bound. Subsequent joins can expand the result. Both commands verify and replay the snapshot before examining the request.

**Analyze** executes the read through the [instrumented reader](../engine/plan.blood). For a ranked feed it charges every stored access, temporary scan and join against one four-million-visit limit. It reports the actual path per source in declaration and join order, tested candidates, returned row count, index steps and logical peak stage bytes. It omits row values and source names. The duration covers parsing, binding and read execution. Archive recovery, connection setup, statement caching, network time and queue waits are outside this measurement. A probe represents one outer row, including all its IN lookups. Stage bytes exclude catalog allocation, expression scratch and allocator overhead.

Replace the predicate with `due_day = 21243` to reach the same row by scanning. On the fictional two-invoice fixture the index prefix visited one row, while the scan visited two. Test representative data and load before recommending any index.

With matching development builds, point `VAMP_HC_MAINTAIN` at the operator executable. The Vamp CLI checks the operator version before forwarding the request. The same backup and query file work with both tools.

```sh
export VAMP_HC_MAINTAIN="$maint"
vamp db explain plan "$work/invoice-snapshot" "$work/read.sql"
vamp db explain analyze "$work/invoice-snapshot" "$work/read.sql"
```

## Measure a ranked read after recovery

Use the backup from [recovering a story without an integer ID](operations.md#recover-rows-without-integer-ids). Save the following query in `"$work/picks.sql"`. It picks the highest revision number in each language and ranks the picks together.

```sql
WITH editions AS (
    SELECT language,slug,revision FROM stories WHERE owner=12 AND project=8
), ranked AS (
    SELECT language,slug,revision,
           ROW_NUMBER() OVER (PARTITION BY language ORDER BY revision DESC,slug) AS pos
    FROM editions
), picks AS (
    SELECT language,slug,revision FROM ranked WHERE pos=1
), feed AS (
    SELECT language,slug,revision,DENSE_RANK() OVER (ORDER BY revision DESC) AS tier
    FROM picks
)
SELECT language,slug,revision,tier FROM feed ORDER BY tier,language LIMIT 10
```

```sh
"$maint" explain plan "$work/key-backup" "$work/picks.sql"
vamp db explain analyze "$work/key-backup" "$work/picks.sql"
```

The plan for the example uses two equality columns of the primary key. The analysis visits two base rows and two rows for each of four temporary scans. Check for ten visits and two returned rows. The report omits the titles and addresses. Index trials exclude `WITH` queries.

## Inspect a ranked join

Use the same backup to find the highest-revision comment at each story address and look up its story title. Save the query in `"$work/comments.sql"`.

```sql
WITH ranked AS (
    SELECT project, owner, id, language, address,
           ROW_NUMBER() OVER (PARTITION BY language, address ORDER BY revision DESC, id) AS pos
    FROM comments WHERE project = 8 AND owner = 12
)
SELECT c.id, s.title FROM ranked c JOIN stories s
ON s.owner = c.owner AND s.project = c.project AND s.language = c.language AND s.slug = c.address
WHERE c.pos = 1 ORDER BY c.id
```

```sh
"$maint" explain plan "$work/key-backup" "$work/comments.sql"
"$maint" explain analyze "$work/key-backup" "$work/comments.sql"
```

The [test fixture](../engine/sql_cte_mixed_explain_tests.blood) contains one restored comment and two stories. The plan estimates a `prefix` lookup on two columns of the comments key. Analysis reports `["prefix","scan","primary_point"]`. It visits one comment, one ranked row and one story by its full key. The report shows one returned row and omits its ID and title.

Count every source occurrence across the statement, including repeated CTE references. Both modes reject a ninth source, even with `LIMIT 1`. The [CTE diagnostic subset](../spec/sql.md#explaining-a-ranked-feed) accepts ranked definitions and grouped reads. Existence filters and first-definition joins remain outside this subset.

## Inspect grouped results

Save this query as `"$work/story-totals.sql"` and use the same backup as above. The CTE reads story addresses and the outer query counts restored stories per language.

```sql
WITH editions AS (
    SELECT language, slug FROM stories WHERE owner = 12 AND project = 8
)
SELECT language, COUNT(*) AS stories FROM editions
GROUP BY language HAVING COUNT(*) >= 1
ORDER BY language
```

```sh
"$maint" explain plan "$work/key-backup" "$work/story-totals.sql"
"$maint" explain analyze "$work/key-backup" "$work/story-totals.sql"
```

The estimate reports `grouped: false` because the first definition reads individual rows. The analysis reports the actual paths and number of groups returned. If the first definition itself aggregates rows, the estimate reports `grouped: true` and still bounds the source read before aggregation.

## Try an index without changing the database

Use the same [invoice backup](postgresql-preflight.md#preserve-scalar-values-in-an-application). This trial asks how many rows the reader examines when it can look up invoices by due date.

```sh
umask 077
printf '%s\n' 'SELECT public_id FROM invoices WHERE due_day = 21243' > "$work/due.sql"
printf '%s\n' 'CREATE INDEX invoices_by_due ON invoices(due_day)' > "$work/index.sql"
"$maint" explain trial "$work/invoice-snapshot" "$work/due.sql" "$work/index.sql" > "$work/trial.json"
cat "$work/trial.json"
```

The equivalent command with the matching development CLI is `vamp db explain trial JOURNAL_BACKUP SELECT_FILE INDEX_FILE`. The [engine](../engine/index_trial.blood) verifies and replays the archive once. It executes the same bounded read twice, building a secondary index in the disposable catalog between reads. It checks the new index order and compares the complete returned rows in order. A difference fails the trial. Both the backup and live database keep their original indexes.

| Invoice sample | Before | After |
| --- | --- | --- |
| Access | Scan | Index prefix |
| Rows visited | 2 | 1 |
| Rows returned | 1 | 1 |
| Index steps | 0 | 3 |

The two-entry order needs 16 bytes for its row positions. `order_bytes` counts eight bytes per position and excludes allocation overhead, the catalog, build workspace and persistent storage. `build_ns` measures creating the index and refreshing table orders in memory. Neither metric measures future write cost. A scan may still be cheaper. Test repeated reads and representative writes before a separate schema change.

Each input file can contain one UTF-8 statement of up to 16 KiB. Use a single source table of at most 4,096 rows and an unconditional, nonunique `CREATE INDEX` on 1–64 columns in that table. The trial rejects a duplicate order, a different table, a unique or conditional definition, scripts and other changes. The optimizer can keep the original path. The trial does not install an index.

## Compare reports in Studio

In standalone Studio, choose **PostgreSQL review → Inspect query reports**. For a single plan or analysis, paste its plain JSON into the first field. For the trial above, use these two reports in order.

```sh
jq -c .before "$work/trial.json"
jq -c .after "$work/trial.json"
```

Review the access path, rows visited, rows returned, index steps and stage size before comparing timings. Studio accepts two analyses of the same normalized shape. Literals can differ within a shape. Independently pasted reports cannot establish that the data, values or results match. Only the operator trial checks the actual rows together. Keep the report files private and leave the SQL on the operator host.

## Limits and access

The operator accepts one UTF-8 file up to 16 KiB with no placeholders. Analysis supports up to eight sources, 4,096 rows, 128 KiB per row, 4 MiB per workspace stage and 1 MiB of results. Writes, scripts, schema changes and invalid backups fail. These limits control read work. They do not restrict how much space the underlying archive or replayed catalog requires.

Applications that already own an authorized catalog can use [ReadMeter](../engine/diagnostics.blood). The caller creates and serializes a meter for one trusted positive project ID and role ID. It provides the same scope when measuring a read, obtaining a snapshot or resetting counters. Scope checks isolate statistics. The host remains responsible for authorizing access to the catalog and query.

The meter groups the normalized token sequence within one scope, replacing literals and bind slots with the same marker and omitting comments and whitespace. It retains a fingerprint, counts, durations and the last successful redacted trace. Request numbers are local to the meter. Never use a fingerprint as a credential or publish reports containing private activity patterns. The default limit is 64 groups and the maximum is 256. New shapes beyond capacity increment `dropped`. Lexer failures increment `unclassified`. The returned rows belong to the caller and are excluded from the snapshot. The meter is opt-in and memory-only.
