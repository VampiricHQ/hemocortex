# Page catalog v1

[PageCatalog](../engine/catalog_transaction.blood) stores the schema, generated ID counters, typed records and named index order together in one [PageTree](../engine/btree.blood). A single `PageTree.apply` publishes every changed chunk and the tree's allocator metadata. There is no schema side file. This is the Q02 storage interface. The existing `hemocortex.Open` SQL service still uses its logical journal.

## Open, inspect and commit

Pass an existing tree to `PageCatalog.begin(mut tree)`. It walks the tree and reads the complete catalog range. An empty range is a new empty schema at version zero. A partially present or invalid catalog fails with `Decode`. Readiness can use a successful open, `version()`, `table_count()`, `index_count()`, `table(name)` and `index(name)` to verify a migration's expected objects. Inspection names must match the resolved SQL spelling. The [inspection types](../engine/catalog_schema.blood) expose column order, IDs, types, nullability, identity counters, defaults, primary and unique keys, references and delete behavior.

Use `tx.run(kind, statement, params)` with [Q01 SQL](sql.md) and bound values. The stage owns a private copy. A failed statement leaves its previous state intact. `PageCatalog.rollback(move tx)` discards the whole stage. `PageCatalog.commit(move tx, mut tree)` checks the original store identity and sequence before publication. A stale sequence returns `Busy` before writing. A no-op such as repeating an existing migration ledger definition does not advance the sequence. A lost commit confirmation requires [reconciliation](outcomes.md).

A transaction coordinator can instead obtain the ordered range `[CATALOG_START, CATALOG_END)` with a limit of 4,096, pass the entries and snapshot's sequence and identity to `PageCatalog.from_entries`, and stage every edit returned by `changes()` inside that transaction. It must protect the full range through commit, including absent keys. Roll back the transaction if staging any edit fails. This version materializes the full bounded snapshot and computes a sorted diff. Separate rows do not yet have independent conflict tracking on this path.

## Definitions and binding

The schema version counts effective DDL statements. Creation order gives tables and named indexes one-based stable IDs in separate namespaces. Column IDs use the table ID in the high 32 bits and the one-based column position in the low 32 bits. Each logical table root is twice its ID. Each named index root is twice its ID plus one. These are persistent key prefixes in the shared physical tree. A root split or checkpoint can move the underlying pages without changing any catalog IDs.

The stored definitions contain the original validated UTF-8 DDL, replayed with the v1 parser before loading rows. No DML is replayed. `CREATE TABLE` and `CREATE [UNIQUE] INDEX` support `IF NOT EXISTS`. A duplicate optional creation preserves the existing object and version. The only supported alteration adds one nullable column without a default or additional constraint. Other changes fail before publication. Drops, renames, reordering and changing column types require a future format.

[Binding](../engine/catalog_bind.blood) resolves projection names, aliases, stars, joins, predicates, grouping and sorting against a single snapshot. `tx.bind(statement, params)` returns a bound SELECT with ordered column labels and types. Parameters are fixed typed leaves in that binding. Bind again to change them. Type checking runs even on empty input. Unknown names return `NotFound`, ambiguous fields and duplicate source aliases return `Usage`, and incompatible operands return `Constraint`. `tx.query(binding)` rejects a different identity, schema version or definition sequence with `Transaction`. Comparing definitions catches divergent rolled-back and replacement DDL at the same numeric version. Changing only rows keeps a binding usable.

## Encoding and validation

[Catalog keys](../engine/catalog_storage.blood) have a four-byte ASCII prefix `HCC1`, one-byte tag, big-endian 64-bit object or root number, big-endian 64-bit row number and big-endian 16-bit chunk number. Unused numbers are zero. A blob starts at chunk zero with its unsigned little-endian 32-bit byte length. Its first chunk carries up to 380 data bytes, then successive chunks carry up to 384 each. Only the final chunk may be short. All payload integers use little-endian encoding.

| Tag | Key numbers | Payload |
| --- | --- | --- |
| 0 | 0, 0 | `HCXCAT01` and three 64-bit quantities for version, table count and index count |
| 1 | DDL version, 0 | One validated schema definition |
| 2 | Table ID, 0 | ID, root, row count, 16-bit current and initial column counts, then each column's 64-bit ID, type byte, flags byte and signed 64-bit next identity |
| 3 | Table root, one-based row ordinal | Typed record |
| 4 | Named index root, 0 | Index ID, root, table ID, uniqueness byte, 16-bit key count, column IDs, row count and sorted one-based row ordinals |

Type codes 1 through 6 denote integer, text, boolean, bytes, finite real and the integer boolean domain. Flags are nullable 0, required 1 and required identity 2. A zero next identity means the signed integer domain is exhausted. Explicit IDs advance the next counter where needed. Row ordinals can change on deletion and are internal to one snapshot.

A [record](../engine/record_format.blood) begins with `HCR1`, a 16-bit stored column count and one null bit per stored column, least significant bit first. Padding bits must be zero. Null consumes no value bytes. Remaining values follow schema order. Integers use signed 64-bit encoding, reals use finite IEEE-754 binary64 and booleans use a single 0 or 1 byte. UTF-8 text and arbitrary bytes use unsigned 32-bit lengths. Short records must cover every original column. Missing trailing additions read as null, preserving old record bytes across a compatible alteration.

The decoder rejects malformed UTF-8, out-of-range lengths, extra bytes, invalid nulls and nonfinite numbers. Opening also checks typed descriptors, record constraints, identity high-water marks and references, then rebuilds search orders and compares the named index contents. Extra roots and missing or misplaced chunks fail closed. A blob is limited to 65,536 bytes. The catalog can occupy at most 4,095 chunks. One publication can change at most 1,024 entries and remains subject to the tree's 63-page edit limit. Oversized inputs return `Usage` and exhaustion of the dirty page budget returns `Busy`.

## Reproduce

From the workspace root with Blood 0.0.24, run the [catalog](../engine/catalog_tests.blood) and [record](../engine/record_tests.blood) tests.

```sh
blood check --frozen
blood lint
blood test --engine native -k Q02
```

The tests reopen real stores after checkpoint, verify old rows without rewriting them, and inject invalid descriptors, inconsistent indexes, missing chunks and extra roots into otherwise valid physical trees.
