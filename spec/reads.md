# Filtered reads, joins and grouped results

[PageCatalog.read](../engine/read_limits.blood) executes a bound SELECT against one [catalog snapshot](catalog.md). It returns `sql.Rows` with ordered column names and typed cells. A caller supplies the statement, parameters, an optional access path and optional limits.

```blood
let query = "SELECT s.id, COUNT(v.voter) AS score
    FROM stories s LEFT JOIN votes v ON v.story = s.id
    GROUP BY s.id ORDER BY score DESC, s.id LIMIT 1 OFFSET $$1"
let indexed = tx.read(query, [.Int(0)])?
let scanned = tx.read(query, [.Int(0)], .Reference)?
```

`Automatic` can seek an equality prefix and an optional range on the next column for a single source or a join. The candidate list preserves input order and every candidate still runs the original predicate. An unsupported predicate, an uncertain resource check or an oversized ordinal list falls back to a scan. `Reference` forces scans and a full sort with the same bindings, leaving indexes and constraints intact. The two paths share expression, grouping and ordering semantics. See the [plan inspection examples](../bench/queries/README.md) for access paths, bounded top-N sorting, candidate visits, page reads and logical memory charges.

`MultiSeek` expands one positive `IN` predicate on an integer index column into disjoint intervals. For example, an index on `(world, author, id)` supports `WHERE world=? AND author IN (?,?,?) AND id<?`. A list can have up to 16 bound integers or literal integers, including repeated entries and nulls. Only distinct non-null values need an index lookup. The executor merges the hits in original row order before checking the entire predicate. This preserves ties, offsets and the effect of nulls. A second compatible list stays in the predicate, so the number of probes cannot multiply. A complete single-row key still takes precedence.

The inspection report counts one outer row as one probe. `equality_columns` includes the expanded column and `index_steps` counts comparisons across all intervals. The [parity tests](../engine/in_seek_tests.blood) cover cursor bounds, hidden authors, duplicate keys, large integers and fallback for expressions, negation and mixed types.

## Observable semantics

* Source names and aliases bind before scanning. Projection labels and `alias.*` preserve column order. An ORDER BY projection label or one-based ordinal uses the projected value. Ambiguous aliases fail with `Usage`.
* Comparisons with null ordinarily return unknown. `IS NULL` and `IS NOT NULL` return a boolean. False dominates AND, true dominates OR and NOT preserves unknown. Only true qualifies a row in ON or WHERE.
* Every matching pair contributes a row, including duplicates. An inner join drops unmatched left rows. A left join adds one null-extended row if no right row passes ON. WHERE runs after null extension.
* Grouping treats null keys as one group. `COUNT(*)` counts each contributing row. `COUNT(column)` ignores nulls, so an unmatched left row contributes one to the former and zero to the latter. `DISTINCT` inside an aggregate removes duplicate non-null inputs. SELECT DISTINCT compares complete projected rows.
* Over an empty relation, aggregates without GROUP BY return one row. Counts are zero and SUM, MIN and MAX are null unless an explicit COALESCE supplies a fallback. GROUP BY over the same input returns zero rows. Integer sum overflow fails with `Constraint`.
* Sorting compares keys in the requested order. Ascending order places nulls last by default and descending order places them first. NULLS FIRST and NULLS LAST override that choice. Supply an explicit unique tie break for paging. Rows tied on every specified key have no promised order. OFFSET skips rows after ordering and LIMIT restricts the final page.

See [SQL syntax and values](sql.md) for expression and grammar details.

## Limits

The [executor](../engine/sql_reads.blood) returns `sql.Error.Usage` on resource exhaustion. It never turns exhaustion into a short successful page. LIMIT does not reduce the work required to qualify, aggregate, deduplicate and order the input. `ReadLimits` can lower the first four ceilings for a particular `PageCatalog.read`. Each override must be positive and within its default.

| Limit | Default maximum | Scope |
| --- | ---: | --- |
| `rows` | 100,000 | Each retained join or scan stage and the projected result before pagination |
| `row_bytes` | 1,048,576 | One materialized input, joined or projected row |
| `workspace_bytes` | 33,554,432 | Each intermediate join, retained grouping state, distinct aggregate set, expression operand budget, and projected rows with sort keys |
| `result_bytes` | 33,554,432 | Returned names and selected rows after pagination |
| Terms | 1,024 | Each projection, GROUP BY list and ORDER BY list |
| Probes | 4,000,000 | Logical scan candidates across sources before index pruning |
| Comparisons | 8,000,000 | Group lookup comparisons, with a separate shared allowance for DISTINCT rows and aggregate values |

These are logical allocation charges. Each row costs 64 bytes plus 64 per value and the full text or binary payload. Each returned label costs 64 bytes plus its UTF-8 length. A group costs 64 bytes plus its retained key values and eight bytes per member ordinal. Sort keys add their value charges to the projected row workspace. The evaluator budgets repeated literal and column operands before copying them. Bound ORDER BY aliases retain an output position instead of expanding the expression repeatedly. Working sets can coexist, and allocator overhead and resident source data are outside these charges. The [wire protocol](protocol.md) imposes its own smaller encoded reply limits.

## Verification

Run the [native tests](../engine/read_tests.blood) from the workspace root with Blood 0.0.24.

```sh
blood test --engine native -k Q04
```

The [versioned fixtures](workloads.md) compare the forced scan, automatic access and separately opened SQL journal against explicit expected rows. With no votes the first two one-story pages are 7 and 42. One vote for 42 reverses them and leaves the score for 7 at zero. The author without a story remains in the grouped result. Withdrawing Sol's friendship removes Mira's post from the feed, count and direct lookup, including after reopening. Mira and Ren retain access.

Additional cases cover duplicate and null aggregate inputs, empty groups, null ordering and three-valued logic. Small deterministic budgets exercise exact boundaries and one-byte overruns for joined input, grouping, sorting and results. These tests measure correctness. They provide no comparative throughput or resident-memory measurements.

## Ordered pages

For a bounded page of at most 128 rows including the offset, the [ordered scan](../engine/ordered_page.blood) can stop at the last requested match. It walks a unique integer index in the requested direction. The first required comparison must bound that key or fix the first column of a two-column unique index. Every visited row still passes through the ordinary predicate evaluator. The normal projection and result checks run on the selected rows.

The planner requires a single table with more than 256 records, direct nonrepeated output columns, one required integer sort key and total comparisons between required integers and integer constants. It rejects any disjunction that could bypass the index bound. It also preserves existing index seeks on multi-term filters. Before skipping work it proves the entire input, groups, projection and sort keys would fit the caller's limits. If that proof fails, the ordinary plan still decides admission. This includes cases where a large row or an arithmetic error occurs beyond the returned page.

The [page tests](../engine/ordered_page_tests.blood) compare both directions with the reference scan and check bounds, exclusions, aliases, offsets, errors and selective lookups.

### Counting and paging across an IN list

One exact equality followed by an integer `IN` list can describe disjoint intervals of a composite index. The [list reader](../engine/list_page.blood) admits up to 16 integer constants on required integer columns. Each distinct value supplies two index bounds. With no other predicate, `COUNT(*)` can sum the lengths, including zero for absent keys. The plan counts the index comparisons separately from the rows materialized.

For a small ordered page, the reader can take at most `LIMIT + OFFSET` entries per interval and let the ordinary sorter combine them. This requires an index ordered by the equality column, the list column and the sort key. A separate unique order on the equality column and sort key rules out ties. The reader checks the row and workspace limits against the entire match count before returning anything. Additional visibility filters, nullable keys, computed expressions and uncertain bounds use the ordinary evaluator.

The [list tests](../engine/list_page_tests.blood) cover a 38,449-post feed, duplicate values, missing keys, both sort directions, offsets, tied keys, residual filters and reduced limits.

## Repeated integer key reads

The default journal provider can reuse up to eight [direct plans](../engine/prepared.blood) per store. The first execution uses the normal parser, schema binder and executor. A subsequent autocommit query with identical SQL bytes can bind new signed integer values and search a required, unique single-column integer order directly. A point read needs one lower bound and an equality check. A half-open range needs two lower bounds and ascending order on that same key. Projecting owned column values from the ordinals avoids building intermediate join rows, groups and sort keys.

The cache contains no result rows or bound values. Any published mutation drops all entries, including after DDL. Explicit transactions retain the ordinary evaluator, and exclusive ownership still blocks readers. Entries require at most 1,024 bytes of statement text, one table, at most 32 direct output fields, and a conservative 4 KiB input row ceiling. Ranges with more than 64 matches before limiting use the general executor to preserve work and size bounds. Noninteger inputs, expressions, grouping and dynamic limits use that executor too. The paged catalog and plan inspector are unchanged.

Expanded output labels have a combined 4 KiB cache limit per plan. [Parity tests](../engine/prepared_tests.blood) compare changed bindings, projection order, aliases, missing keys, empty and reversed intervals, limits and offsets with a forced scan. File tests also cover rollback, exclusive admission, a changed star projection and deletion.
