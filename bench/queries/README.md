# Q05 query work counters

Run the two [fixture](../../engine/index_parity_tests.blood) and [plan](../../engine/plans_tests.blood) suites from the workspace root with Blood 0.0.24.

```sh
BLOOD_NO_VERDICT_CACHE=1 blood test --engine native --release -k Q05 --show-output
```

## What the test measures

The first fixture uses the in-memory SQL catalog. Forty parameterized inserts of 250 rows load 10,000 primary keys in the order `(i * 137) % 10000`. Board 1 receives 9,000 posts. Scores repeat modulo 37 and every nineteenth ID has a null score. Each automatic query is checked against a forced reference scan of the very same snapshot, including after an update and a delete.

The release run produced these execution counters.

| Query | Automatic | Reference |
| --- | ---: | ---: |
| Unique code lookup | 1 candidate and 28 binary-search steps | 10,000 candidates |
| Board 1 prefix | 9,000 candidates | 10,000 candidates |
| Board 1 and score in [7, 10) | 694 candidates | 10,000 candidates |
| Five picks left joined to posts by ID | 3 inner candidates | 50,000 inner candidates |
| Board 1 sorted by score, LIMIT 7 OFFSET 3 | 2,560 retained projection bytes | 2,304,000 retained projection bytes |

The plan counts rows offered to the executor separately from comparisons used to find the span. A search step inspects an indexed row's key. The projection charges include the sort keys and omit the materialized input, grouping state, expression scratch and allocator overhead. These are logical costs. Application latency, throughput and process memory need separate experiments.

The second fixture uses a real `TreeStore` on deterministic simulated storage, with a one-page cache and a tiny tree. The three-row catalog miss, the four-row catalog hit and the four-row reference scan each recorded four node reads. The test compares every measured delta with `TreeStore.resources().node_reads`. A writer inserts the missing key between observation and commit. The observer then attempts a disjoint write, and its commit fails with `Busy` because the read recorded the catalog range.

The page-backed executor still materializes the bounded catalog and validates its stored indexes before running a query. A unique seek reduces SQL candidate visits after that load. The 10,000-row fixture makes no claim about the page catalog's capacity or page savings.

## Inspecting a read in Blood

```blood
let query = "SELECT id FROM posts WHERE code = ?"
let fast = db.inspect(query, [.Int(10001)])?
let scan = db.inspect(query, [.Int(10001)], .Reference)?
assert fast.rows == scan.rows
assert fast.plan.sources[0].index == .Some("lookup")
assert fast.plan.rows_visited == 1
```

[Catalog.inspect](../../engine/plan.blood) takes SQL and parameters. For a previously loaded page snapshot use `tx.inspect(tx.bind(query, args)?)`. For page accounting use `store.inspect(id, query, args)` inside an existing tree transaction. Each accepts a path and [read limits](../../spec/reads.md) as optional final arguments. Inspection executes the query once and returns both the rows and the work performed.

* Each source reports its table, access method, indexed columns, optional declared index name, equality width, probe count, candidates visited and binary-search steps. Implicit primary and unique keys need no SQL index name.
* `pages_read` records cache misses plus pinned page loads during catalog acquisition under the store mutex. In-memory and already loaded snapshots leave this field absent.
* `candidate_bytes`, `joined_bytes`, `group_bytes` and `projection_bytes` record separate logical high-water marks. They should not be added as a process peak. `top_n` reports the retained window including the offset.

[Planning](../../engine/planner.blood) prefers complete unique keys, then the longest equality prefix and then a range on the next column. Ties use the first available order. A conjunction of compatible comparisons or BETWEEN can use literal, parameter or outer-row values. Every candidate runs the complete predicate in input order. Unsupported expressions and uncertain resource checks use the reference scan. The optimizer uses no cardinality estimates.

For a simple ordered column projection with a positive limit, no DISTINCT, a requested window of at most 128 positions and more than twice that many input groups, the executor retains a sorted window. It still evaluates every projection and checks the same full logical workspace allowance. Computed sorts, large windows and the reference path use the full sort.

The engine chooses access paths anew on each execution. Effective DDL invalidates prior page bindings, including staged schema changes. Rebinding sees the latest indexes. The grammar currently lacks DROP INDEX. The test simulates an unavailable physical order in an isolated in-memory catalog and verifies that the executor returns the same row by scanning.
