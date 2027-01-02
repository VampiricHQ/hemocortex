# Review PostgreSQL input before a migration

Use the development builds of [hc_maintain and hc_server](operations.md#try-one-backup). This is a static review of SQL text. It has no database connection, sends no queries and creates no schema. It cannot qualify a driver, convert a dump or prove runtime equivalence.

Start with a UTF-8 file of declarations in dependency order and representative parameterized reads. The [stories example](../test/reference/preflight/stories.sql) includes a primary key, a ranking index and a query with two integer parameters. From the Hemocortex checkout, using the variables from the build exercise, run

```sh
"$maint" pg capabilities > "$work/library.json"
"$server" --capabilities --json > "$work/server.json"
cmp "$work/library.json" "$work/server.json"
"$maint" pg preflight test/reference/preflight/stories.sql > "$work/review.json"
"$maint" pg verify test/reference/preflight/stories.sql "$work/review.json"
```

The development build of standalone Studio also has **PostgreSQL review** at `/local/preflight`. As the owner, paste up to 16 KiB of SQL and choose an HTML review or a JSON download. This form leaves the target database untouched. Verification hashes the actual input, including whitespace, so use the file command for a baseline that must match byte for byte.

With the development Vamp CLI, set `VAMP_HC_MAINTAIN` to the absolute path of `hc_maintain`. Use `vamp db pg capabilities`, `vamp db pg preflight FILE` and `vamp db pg verify FILE REPORT`. Redirect the ordinary preflight output for the baseline. The CLI's optional `--json` envelope puts the report under `data.pg`.

Review the original report before keeping it as a CI baseline. Preserve its exact JSON encoding. A verification reruns the analysis and checks the input digest, capability digest, counts, locations and findings. Even an edit that only changes whitespace in the SQL requires a fresh review.

| Exit | Meaning |
| --- | --- |
| 0 | All findings are in the checked subset, or the capability query succeeded. |
| 1 | At least one finding blocks migration. Read the JSON on standard output. |
| 2 | Bad command, inaccessible or invalid input, or a stale review. Read standard error. |
| 3 | The report requires a translation and has no blockers. |

Try `"$maint" pg preflight test/reference/preflight/blocked.sql`. The [blocked fixture](../test/reference/preflight/blocked.sql) defines a function, a default calling it, a dependent view and an extension. The report names the dependency chain. It never executes the function. Findings include object identifiers and hashes, so keep reports private even though literal values and function bodies are omitted.

Each finding has a one-based statement number, one-based line and byte column, and a zero-based byte offset. Totals count findings. A statement may have several. Review every `translation` or `blocked` reason. For example, a sequence-backed key requires an explicit identity decision. An extension request remains blocked until a compatible implementation and version have been verified.

## Preserve scalar values in an application

The [explicit Blood codecs](../schema/postgresql-values.md) map UUIDs to canonical text, dates to Unix days, instants to UTC microseconds and fixed-scale amounts to signed integers. Native PostgreSQL type declarations remain blocked. A rejected table can include an individual mapping suggestion for each recognized column. Choose a mapping for each field, check every input and keep the unit and scale in the application schema. Native SQL arithmetic, automatic UUID generation and server-side timezone conversion are outside this mapping.

Try the [invoice example](../examples/invoice.blood) with the current development binaries and a new path. It accepts a duplicate receipt for the same transaction only when the offset, UUID case and trailing zeros normalize to the same values. An amount requiring rounding is rejected.

```sh
"$example" "$work/invoices.hcx" invoice-init
"$maint" backup "$work/invoices.hcx" "$work/invoice-snapshot"
"$maint" restore "$work/invoice-snapshot" "$work/restored-invoices"
"$example" "$work/restored-invoices/database.hcx" invoice-read
```

The amount should print as `90071992547409.93`. Its value in cents exceeds the exact integer range of common JavaScript number conversions. Keep it as a decimal string at those boundaries. You can also run `invoice-init` and `invoice-read` with `"$example" --server "$port"` on a new local database.

## Scope

The current [reader](../engine/pg_preflight.blood) accepts up to 1 MiB. It reviews a subset of `CREATE TABLE`, `CREATE INDEX` and `SELECT` with integer placeholders. It binds names against declarations in the same file. Unknown constructs, data-changing statements and unsupported dump commands stop a clean review. The capability descriptor gives the exact parser bounds and references the [PostgreSQL comparison fixture](../test/corpus/README.md). No extension is currently claimed.

The embedded APIs are `hemocortex.pg_capabilities()`, `hemocortex.pg_preflight(source)` and `hemocortex.pg_review_matches(report, source)`. See the [engine cases](../engine/pg_preflight_tests.blood) and [operator checks](../tools/maintenance/pg_tests.blood) for invalid references, stale versions, bounded input and report redaction. Follow the [compatibility roadmap](../roadmap/11-postgresql.md) for outstanding work.
