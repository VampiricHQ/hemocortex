# Hemocortex 0.0.11 · Experimental preview

[Download](https://github.com/VampiricHQ/hemocortex/releases/tag/v0.0.11) · [Try with `psql`](QUICKSTART.md) · [Manifest](manifest.json) · [SHA-256](SHA256SUMS) · [pgwire guide](https://github.com/VampiricHQ/hemocortex/blob/v0.0.11/docs/pgwire.md) · [Support limits](https://github.com/VampiricHQ/hemocortex/blob/v0.0.11/spec/support.md)

This experimental pre-release adds **N14** (SQL-level `PREPARE` / `EXECUTE` with a prepared-statement namespace shared with wire `Parse`) on top of `0.0.10`. Archive `hemocortex-0.0.11-linux-x86_64.tar.gz` contains `bin/{hc_pgwire,hc_server,hc_example}`, `manifest.json`, `README.md` and `QUICKSTART.md`.

## What passed

All evidence below came from a **clean detached checkout** at source commit `c96079ba2d78d1e8bc39f2d4bb6b67874931a271` (merge commit of PR #24 / N14 on `main`, `modified_files=0`, recorded in [host.txt](evidence/host.txt)), built with Blood 0.0.30, with uncached (`BLOOD_NO_VERDICT_CACHE=1`) suites run using bounded **`BLOOD_JOBS=4`** parallel workers (see parallel-worker note below).

| Test | Result | Evidence |
| --- | --- | --- |
| `blood check --frozen` / `blood lint --frozen` | Passed / **0 lint findings** | [Check](evidence/check.txt) · [Lint](evidence/lint.txt) |
| Full workspace, uncached, default engine (BIR VM), `BLOOD_JOBS=4` | **399 passed, 1 skipped, 0 failed** (400 picked, exit 0) | [Default](evidence/default.txt) |
| Full workspace, uncached, `--engine native`, `BLOOD_JOBS=4` | **399 passed, 1 skipped, 0 failed** (400 picked, exit 0) | [Native](evidence/native.txt) |
| Focused `pgwire` suites, uncached, default and native, `BLOOD_JOBS=4` | **51/51 passed, 0 skipped** on each engine | [Default](evidence/pgwire-default.txt) · [Native](evidence/pgwire-native.txt) |
| Repeated PG 18 differential sweeps on clean checkout | 2 consecutive uncached native sweeps × 8 differential suites (N07–N14) = **16 green runs** | [Run log](evidence/pg18-diff-runs.txt) |
| N07 wire differential detail (staged binary) | **`PG18_DIFF_OK strict_cases=73 expected_divergences=4`** | [Log](evidence/pg18-diff-detail.log) |
| N08 GUC & timeout differential detail (staged binary) | **`N08_DIFF_OK strict_cases=87 live_cases=1`** | [Log](evidence/n08-diff-detail.log) |
| N09 pool/lifecycle differential detail (staged binary) | **`POOL_DIFF_OK strict_cases=423`** | [Log](evidence/pool-diff-detail.log) |
| N10 transactional GUC differential detail (staged binary) | **`GUCTX_DIFF_OK strict_cases=66`** | [Log](evidence/guc-tx-diff-detail.log) |
| N11 `COPY` differential on journal and page stores (staged binary) | **`COPY_DIFF_OK strict_cases=74 expected_divergences=5`** on each store | [Journal](evidence/copy-diff-journal-detail.log) · [Pages](evidence/copy-diff-pages-detail.log) |
| N12 `pg_catalog` projection differential on journal and page stores (staged binary) | **`CAT_DIFF_OK strict_cases=10 expected_divergences=1`** on each store | [Journal](evidence/cat-diff-detail.log) · [Pages](evidence/cat-diff-pages-detail.log) |
| N13 `statement_timeout` and `options` C differential on journal and page stores (staged binary) | **`STMT_TIMEOUT_DIFF_OK strict_cases=61 expected_divergences=2`** on each store | [Journal](evidence/stmt-timeout-journal-detail.log) · [Pages](evidence/stmt-timeout-pages-detail.log) |
| N13 `node-postgres` startup `statement_timeout` differential on PG 18 vs staged binary | Identical `NODE_PG_TIMEOUT_DRIVER_OK startup_10ms=true timeout_57014_msg_exact=true tx_abort_and_recovery=true` on PG 18 and staged `hc_pgwire` (both stores) | [Journal](evidence/stmt-timeout-journal-detail.log) · [Pages](evidence/stmt-timeout-pages-detail.log) |
| N14 SQL `PREPARE`/`EXECUTE` C differential on journal and page stores (staged binary) | **`PREPARE_DIFF_OK strict_cases=131 expected_divergences=3`** on each store | [Journal](evidence/prepare-diff-journal-detail.log) · [Pages](evidence/prepare-diff-pages-detail.log) |
| N14 Ruby `pg` live driver on staged binary (journal and page stores) | **`N14_RUBY_PG_OK`** on both stores | [Journal](evidence/prepare-ruby-journal.log) · [Pages](evidence/prepare-ruby-pages.log) |
| N12 default `postgres.js` and Ruby type-map drivers on staged binary | `POSTGRESJS_DEFAULT_DRIVER_OK`, `RUBY_TYPEMAP_DRIVER_OK` | [N12 driver log](evidence/n12-drivers.log) |
| Cached non-libpq/binary drivers on staged binary | `NODE_PG_DRIVER_OK`, `POSTGRESJS_DRIVER_OK`, `PSYCOPG_DRIVER_OK` | [Driver log](evidence/cached-drivers.log) |
| Live `COPY` drivers on staged binary | `PSQL_COPY_OK`, `RUBY_PG_COPY_OK`, `PSYCOPG_COPY_OK` | [COPY driver log](evidence/copy-drivers.log) |
| Container cleanup verification | Zero leftover release differential containers (`leftover-containers.txt` empty) | [Leftover check](evidence/leftover-containers.txt) |
| Release binaries from clean checkout | `hc_pgwire`, `hc_server`, `hc_example` built with `--release --frozen`; SHA-256 and sizes match `manifest.json` | [Build log](evidence/release-build.txt) · [Binary hashes](evidence/binary-sha256.txt) |
| Cross-binary and driver smoke on staged release binaries | Embedded → `hc_pgwire` → embedded reopen → `hc_server` → page `SIGKILL` recovery / identity checks → Ruby `pg` | [Smoke log](evidence/release-smoke.txt) |
| QUICKSTART script blocks (pre-publish local replay) | All three shell blocks in one fresh session: exit 0, expected rows, clean stderr | [QUICKSTART local](evidence/quickstart-local.txt) |

The single skipped test in full workspace runs is the opt-in `HC_STUDIO_BROWSER` Chromium case. All 51 `pgwire` tests ran with **0 skips**.

**Parallel-worker and host-load note:** this host has 24 cores and persistent external load average around **60–80** from other concurrent sessions. In `v0.0.10` qualification, unbounded default (memory-sized) `blood test` workers oversubscribed the CPU and tripped pre-existing timing-sensitive tests (`CancelRequest` slow read and TCP idle timeout) while unedited failure logs were preserved under `v0.0.10`'s `releases/0.0.10/evidence/initial-unbounded-jobs/`. For `v0.0.11` all uncached suites on this checkout were run from the start with bounded **`BLOOD_JOBS=4`** workers and passed on both engines with **no test or assertion changes**.

## What N14 adds

- **SQL `PREPARE` / `EXECUTE`:** `PREPARE name [(types)] AS <SELECT|INSERT|UPDATE|DELETE>` (including `RETURNING`) and `EXECUTE name` / `EXECUTE name (literal, ...)` work on simple `Q` (including multi-statement implicit transaction scripts) and extended `Parse`/`Bind`/`Describe`/`Execute`/`Sync` on journal and page stores. Supported declared types map to PostgreSQL parameter OIDs (`INTEGER`/`INT`/`INT4`→23, `BIGINT`/`INT8`→20, `SMALLINT`/`INT2`→21, `TEXT`→25, `VARCHAR`→1043, `BOOLEAN`→16, `REAL`→700, `FLOAT8`/`DOUBLE PRECISION`→701, `BYTEA`→17, optional `pg_catalog.` prefix).
- **Shared namespace with wire `Parse`:** SQL `PREPARE` and wire `Parse` of the same name fail `42P05` in either order without clobbering; `DEALLOCATE`, `DEALLOCATE ALL`, `DISCARD ALL` and wire `Close('S')` drop them; wire `Bind`/`PQexecPrepared` executes SQL-`PREPARE`d statements directly and SQL `EXECUTE` executes wire-prepared SQL data statements.
- **Non-transactional `PREPARE`, transactional `EXECUTE` writes:** `PREPARE` survives `ROLLBACK` and `COMMIT` like PostgreSQL 18 while data writes via `EXECUTE` roll back or commit with the surrounding transaction (including simple multi-statement implicit blocks and extended pipelines before `Sync`). `PREPARE` validates with strictly side-effect-free probes (reads discarded; DML rolled back in temp transaction/savepoint) so missing columns fail `42703` at `PREPARE` time and probes commit zero rows.
- **Safe literal binding:** `EXECUTE` arguments (`'str'` with `''` unescaping, signed numbers, `true`/`false`, `NULL`) are decoded via `pg_decode_param` with effective parameter OIDs and bound as `sql.Val` values — never interpolated into SQL text. PG 18 SQLSTATEs match (`42P05`, `26000`, `42601` arity/grammar, `22P02`, `22003`, `42804`, `25P02`, `25006`, `08P01` outer bind count, `42P02` unresolved `$n` argument) and tags match (`SELECT n`, `INSERT 0 n` including `INSERT ... RETURNING` with rows, `UPDATE n`, `DELETE n`). Differential testing caught and fixed a phase-ordering bug where `$n` in `EXECUTE` failed at `Parse` instead of `Bind` (`08P01` with outer params) or `Execute` (`42P02` with 0 outer params).

## Explicit boundaries and non-claims

- **Literal-only `EXECUTE` arguments:** non-literal expressions (`now()`, `1+2`, column identifiers) are outside the subset (`0A000` / `42601`); `$n` references inside `EXECUTE` arguments have no outer parameter binding (`42P02` at execution). Fractional numeric literals like `1.5` into integer parameters fail `22P02` on HC (strict decimal codec) rather than rounding like PG — asserted as an expected divergence.
- **Declared type list limits:** type names in the supported list only, without typmods (`VARCHAR(10)` fails `42601`); unsupported types fail `0A000`. `PREPARE` inner statements are restricted to `SELECT`/`INSERT`/`UPDATE`/`DELETE` (`42601` for DDL, `BEGIN`, `SET`, `SHOW`, `COPY`, nested `PREPARE` or `EXECUTE`).
- **Missing-table SQLSTATE:** HC maps engine `NotFound` to `42703` for missing tables as well as missing columns, whereas PG 18 reports `42P01` for missing tables (both reject at `PREPARE` and subsequent `EXECUTE` fails `26000` on both — asserted divergence ED3). HC `INTEGER` result OIDs remain `20` (`INT8`) vs PG `23` (`int4`) (explicit `INTEGER` parameter OIDs are `23` on both).
- **Pre-existing page-store bulk-transaction note:** on current engine page-backed stores, bulk multi-row writes causing internal page-tree splits inside a single transaction can fail `COMMIT` atomically with `40001` (0 partial rows committed; pre-existing engine limit, `engine/` untouched). Autocommit and smaller transactions work normally.
- **Differential scope:** scenario comparisons on supported SQL subsets (N07 73, N08 87, N09 423, N10 66, N11 74, N12 10, N13 61, N14 131 strict cases per store where applicable) with all expected divergences explicitly asserted — **not** general PostgreSQL equivalence.
- **Loopback trust only:** IPv4 `127.0.0.1`, no TLS, no password auth on `hc_pgwire`. Never forward or expose its port. Close it (`SIGTERM`) before opening the same store embedded, in `hc_server` or in Studio. Cached-driver tests skip explicitly only on hosts lacking local Bun/uv caches and never access the network.
- **Version labels:** `ParameterStatus server_version` is `"16.0"` (protocol label); engine identity is `hemocortex_engine`/`hemocortex_version` (`0.0.1`) and `--version`; manifest/tag version is `0.0.11`. **No 18-journey browser matrix replay, second distro replay or physical power-cut test for `0.0.11`.** SQLite default and R01/R04 unchanged.

## Build and verify from source

Requires Blood 0.0.30, `psql`, `cc` + `libpq-fe.h` (plus cached `postgres:18` Docker image / daemon for differential suites and local Bun/uv caches for cached-driver suites to run without explicit skip). On loaded multi-tenant hosts, `BLOOD_JOBS=4` bounds test parallelism:

```sh
set -eu
base="$PWD"
git clone --branch v0.0.11 https://github.com/VampiricHQ/hemocortex.git src
cd src
export TMPDIR="$base/tmp" BLOOD_TOOLCHAIN=0.0.30 BLOOD_JOBS=4
mkdir -p "$TMPDIR" "$base/bin"
blood check --frozen
blood lint --frozen
export BLOOD_NO_VERDICT_CACHE=1
blood test --frozen
blood test --engine native --frozen
unset BLOOD_NO_VERDICT_CACHE
blood test -k pgwire --frozen
blood test -k pgwire --engine native --frozen
blood build hc_pgwire_cli.main --frozen --release -o "$base/bin/hc_pgwire"
blood build hc_server_cli.main --frozen --release -o "$base/bin/hc_server"
blood build hc_example.main --frozen --release -o "$base/bin/hc_example"
```
