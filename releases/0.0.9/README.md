# Hemocortex 0.0.9 · Experimental preview

[Download](https://github.com/VampiricHQ/hemocortex/releases/tag/v0.0.9) · [Try with `psql`](QUICKSTART.md) · [Manifest](manifest.json) · [SHA-256](SHA256SUMS) · [pgwire guide](https://github.com/VampiricHQ/hemocortex/blob/v0.0.9/docs/pgwire.md) · [Support limits](https://github.com/VampiricHQ/hemocortex/blob/v0.0.9/spec/support.md)

This experimental pre-release adds **N12** (bounded read-only `pg_catalog.pg_type` introspection projection for default driver type loading) on top of `0.0.8`. Archive `hemocortex-0.0.9-linux-x86_64.tar.gz` contains `bin/{hc_pgwire,hc_server,hc_example}`, `manifest.json`, `README.md` and `QUICKSTART.md`.

## What passed

All evidence below came from a **clean detached checkout** at source commit `761755e15a3ecc5318ef71230571363a5818a106` (merge commit of PR #19 / N12 on `main`, `modified_files=0` — exact build source recorded in `host.txt`), built with Blood 0.0.30 (`#b47e811c`).

| Test | Result | Evidence |
| --- | --- | --- |
| `blood check --frozen` / `blood lint --frozen` | Passed / **0 lint findings** | [Check](evidence/check.txt) · [Lint](evidence/lint.txt) |
| Full workspace, uncached (`BLOOD_NO_VERDICT_CACHE=1`), default engine (BIR VM) | **392 passed, 1 skipped, 0 failed** (393 picked, exit 0) | [Default](evidence/default.txt) |
| Full workspace, uncached (`BLOOD_NO_VERDICT_CACHE=1`), `--engine native` | **392 passed, 1 skipped, 0 failed** (393 picked, exit 0) | [Native](evidence/native.txt) |
| Focused `pgwire` suites, uncached, default and native | **44/44 passed, 0 skipped** on each engine — all PG 18 differential and driver suites executed | [Default](evidence/pgwire-default.txt) · [Native](evidence/pgwire-native.txt) |
| Repeated PG 18 differential sweeps on clean checkout | 2 consecutive uncached native sweeps × 6 differential suites (N07–N12) = **12 green runs** | [Run log](evidence/pg18-diff-runs.txt) |
| N07 wire differential detail (staged binary) | **`PG18_DIFF_OK strict_cases=73 expected_divergences=4`** (`failures=0`) | [Log](evidence/pg18-diff-detail.log) |
| N08 GUC & timeout differential detail (staged binary) | **`N08_DIFF_OK strict_cases=87 live_cases=1`** (`failures=0`) | [Log](evidence/n08-diff-detail.log) |
| N09 pool/reuse/lifecycle differential detail (staged binary) | **`POOL_DIFF_OK strict_cases=423`** (`failures=0`) | [Log](evidence/pool-diff-detail.log) |
| N10 transactional GUC differential detail (staged binary) | **`GUCTX_DIFF_OK strict_cases=66`** (`failures=0`) vs PostgreSQL 18 (`server_version_num` 180006) over libpq 18.7 | [Log](evidence/guc-tx-diff-detail.log) |
| N11 `COPY` differential on journal store (staged binary) | **`COPY_DIFF_OK strict_cases=74 expected_divergences=5`** (`failures=0`) vs PostgreSQL 18.6 over libpq 18.7 | [Log](evidence/copy-diff-journal-detail.log) |
| N11 `COPY` differential on page store (staged binary) | **`COPY_DIFF_OK strict_cases=74 expected_divergences=5`** (`failures=0`) | [Log](evidence/copy-diff-pages-detail.log) |
| N12 `pg_catalog` projection differential (staged binary) | **`CAT_DIFF_OK strict_cases=10 expected_divergences=1`** (`failures=0`) — also executed on page store in suites above | [Log](evidence/cat-diff-detail.log) |
| Non-libpq / higher-level cached driver outputs on staged binary | `NODE_PG_DRIVER_OK`, `POSTGRESJS_DRIVER_OK`, `PSYCOPG_DRIVER_OK` | [Driver log](evidence/cached-drivers.log) |
| N12 default `postgres.js` and Ruby type-map driver outputs on staged binary | `POSTGRESJS_DEFAULT_DRIVER_OK postgres_version=4.4.0 fetch_types_default=true prepare_both=true`, `RUBY_TYPEMAP_DRIVER_OK pg_version=1.7.1` | [N12 driver log](evidence/n12-drivers.log) |
| Live `COPY` driver outputs on staged binary | `PSQL_COPY_OK`, `RUBY_PG_COPY_OK pg_version=1.7.1 libpq=190000`, `PSYCOPG_COPY_OK psycopg_version=3.3.11` | [COPY driver log](evidence/copy-drivers.log) |
| Container cleanup verification | Zero leftover release differential containers (`leftover-containers.txt` empty) | [Leftover check](evidence/leftover-containers.txt) |
| Release binaries from clean checkout | `hc_pgwire`, `hc_server`, `hc_example` built with `--release --frozen`; SHA-256 and sizes match `manifest.json` | [Build log](evidence/release-build.txt) · [Binary hashes](evidence/binary-sha256.txt) |
| Cross-binary and driver smoke on staged release binaries | Embedded `hc_example` → `hc_pgwire` (`psql`) → `SIGTERM` exit 0 → embedded reopen → `hc_server` → page store `SIGKILL` recovery / identity refusal / reopen → Ruby `pg` identity checks | [Smoke log](evidence/release-smoke.txt) |
| QUICKSTART script blocks (pre-publish local replay) | All three shell blocks in one fresh session: exit 0, expected rows, clean stderr | [QUICKSTART local](evidence/quickstart-local.txt) |

The single skipped test in full workspace runs is the opt-in `HC_STUDIO_BROWSER` Chromium case. All 44 `pgwire` tests ran with **0 skips**.

## What N12 adds (and what it deliberately does not do)

`postgres.js` previously required `fetch_types: false` so its startup type query would not touch `pg_catalog.pg_type`; Ruby `pg`'s `PG::BasicTypeMapForResults.new(conn)` failed because its constructor runs a `pg_type JOIN pg_proc` query. N12 answers **exactly two allowlisted, normalized SQL `SELECT` strings** from a static read-only table of constants measured on PostgreSQL 18.6:

1. **`postgres.js` `fetched` query** → the exact 5 `information_schema` domain rows PG 18.6 returns for that predicate (`RowDescription` labels `oid, element, delimiter, base, kind`, OIDs `[23, 23, 25, 23, 25]` in text format, tag `SELECT 5`).
2. **Ruby `CoderMapsBundle` query** → 15 built-in type rows whose every column value matches PG 18's live `pg_type JOIN pg_proc` rows for those 15 OIDs (`RowDescription` labels `oid, typname, typelem, typdelim, typinput`, OIDs `[20, 25, 20, 25, 25]` supporting text and binary formats, tag `SELECT 15`).

Matching lowercases ASCII, strips exact `pg_catalog.` prefixes, collapses whitespace and strips one trailing `;` — nothing else. Both simple `Q` (standalone statement) and extended `Parse`/`Bind`/`Describe`/`Execute`/`Sync` work, with `Describe` metadata, `max_rows` portal suspension, explicit and read-only transactions, `25P02` in failed transactions and `DISCARD ALL` invalidation. Kind 1's `int4` (`23`) columns refuse binary result format `1` with `0A000`.

**Driver capabilities now verified on loopback (journal and page stores, durable reopen checked):**
- `postgres.js` **with default `fetch_types: true`** (option omitted): `prepare: true` and `prepare: false`, `Pool` multiplexing, template parameters, `sql.begin` transactions, nested savepoints, `23505` redaction. (`fetch_types: false` also still works.)
- Ruby `pg` **all three basic type-map constructors** succeed, and `type_map_for_results` + `type_map_for_queries` give native Ruby typed decoding and parameter encoding (`Integer`, `String`, `TrueClass`/`FalseClass`, `Float`), `bytea` typed result decoding to binary strings, `prepare`/`exec_prepared`, transaction rollback and savepoint `23505` recovery.

## Explicit boundaries and non-claims

- **Not general `pg_catalog`:** only those two exact normalized SQL patterns are answered. Arbitrary `pg_catalog` queries — `pg_class`, `pg_attribute`, `SELECT * FROM pg_catalog.pg_type` or even `SELECT oid, typname FROM pg_catalog.pg_type WHERE oid = 16` — **do not match** and fail cleanly (`42601` measured on the last example, asserted as an expected divergence vs PG's 1-row success). Session health afterwards is asserted.
- **ORM / driver option limits:** Rails ActiveRecord and ORM catalog reflection remain unsupported. `postgres.js` custom named `types` registration (requires `pg_namespace` and `pg_type_is_visible`) remains unsupported — use default parsers. Ruby encoders for non-engine SQL types (`timestamptz`, `date`, `numeric`, `json`, `inet`) exist inside Ruby's map from those 15 rows, but HC SQL does not implement those types (sending such values fails normal validation).
- **Differential scope:** scenario comparisons on supported SQL subsets (N07 73, N08 87, N09 423, N10 66, N11 74 per store, N12 10 per store strict cases) with all expected divergences explicitly asserted — **not** general PostgreSQL equivalence.
- **Loopback trust only:** IPv4 `127.0.0.1`, no TLS, no password auth on `hc_pgwire`. Never forward or expose its port. Close it (`SIGTERM`) before opening the same store embedded, in `hc_server` or in Studio.
- **Version labels:** `ParameterStatus server_version` is `"16.0"` (protocol label); real engine identity is `hemocortex_engine`/`hemocortex_version` (`0.0.1`) and `--version`; manifest/tag version is `0.0.9`.
- **No 18-journey browser matrix replay, no second Linux distro replay, and no physical power-cut test for `0.0.9`.** Durability settings, SQLite default and R01/R04 adoption gates unchanged. Cached-driver tests skip explicitly only on hosts lacking local Bun/uv caches and never use the network.

## Build and verify from source

Requires Blood 0.0.30, `psql`, `cc` + `libpq-fe.h` (plus cached `postgres:18` Docker image / daemon for differential suites and local Bun/uv caches for cached-driver suites to run without explicit skip):

```sh
set -eu
base="$PWD"
git clone --branch v0.0.9 https://github.com/VampiricHQ/hemocortex.git src
cd src
export TMPDIR="$base/tmp" BLOOD_TOOLCHAIN=0.0.30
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
