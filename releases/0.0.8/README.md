# Hemocortex 0.0.8 · Experimental preview

[Download](https://github.com/VampiricHQ/hemocortex/releases/tag/v0.0.8) · [Try with `psql`](QUICKSTART.md) · [Manifest](manifest.json) · [SHA-256](SHA256SUMS) · [pgwire guide](https://github.com/VampiricHQ/hemocortex/blob/v0.0.8/docs/pgwire.md) · [Support limits](https://github.com/VampiricHQ/hemocortex/blob/v0.0.8/spec/support.md)

This experimental pre-release adds **N11** (`COPY FROM STDIN` and `COPY TO STDOUT` in text and CSV formats over simple and extended PostgreSQL v3 protocol, on both journal and page stores) on top of `0.0.7`. Archive `hemocortex-0.0.8-linux-x86_64.tar.gz` contains `bin/{hc_pgwire,hc_server,hc_example}`, `manifest.json`, `README.md` and `QUICKSTART.md`.

## What passed

All evidence below came from a **clean detached checkout** at source commit `7d893c73f8fddd23a40a41ef14df2dca9763f6e1` (merge commit of PR #17 on `main`, `modified_files=0`), built with Blood 0.0.30 (`#b47e811c`).

| Test | Result | Evidence |
| --- | --- | --- |
| `blood check --frozen` / `blood lint --frozen` | Passed / **0 lint findings** | [Check](evidence/check.txt) · [Lint](evidence/lint.txt) |
| Full workspace, uncached (`BLOOD_NO_VERDICT_CACHE=1`), default engine (BIR VM) | **389 passed, 1 skipped, 0 failed** (390 picked, exit 0) | [Default](evidence/default.txt) |
| Full workspace, uncached (`BLOOD_NO_VERDICT_CACHE=1`), `--engine native` | **389 passed, 1 skipped, 0 failed** (390 picked, exit 0) | [Native](evidence/native.txt) |
| Focused `pgwire` suites, uncached, default and native | **41/41 passed, 0 skipped** on each engine — all PG 18 differential and driver suites executed | [Default](evidence/pgwire-default.txt) · [Native](evidence/pgwire-native.txt) |
| Repeated PG 18 differential sweeps on clean checkout | 3 consecutive uncached native sweeps × 5 differential suites (N07–N11) = **15 green runs** | [Run log](evidence/pg18-diff-runs.txt) |
| N07 wire differential detail (staged binary) | **`PG18_DIFF_OK strict_cases=73 expected_divergences=4`** (`failures=0`) | [Log](evidence/pg18-diff-detail.log) |
| N08 GUC & timeout differential detail (staged binary) | **`N08_DIFF_OK strict_cases=87 live_cases=1`** (`failures=0`) | [Log](evidence/n08-diff-detail.log) |
| N09 pool/reuse/lifecycle differential detail (staged binary) | **`POOL_DIFF_OK strict_cases=423`** (`failures=0`) | [Log](evidence/pool-diff-detail.log) |
| N10 transactional GUC differential detail (staged binary) | **`GUCTX_DIFF_OK strict_cases=66`** (`failures=0`) vs PostgreSQL 18 (`server_version_num` 180006) over libpq 18.7 | [Log](evidence/guc-tx-diff-detail.log) |
| N11 `COPY` differential on journal store (staged binary) | **`COPY_DIFF_OK strict_cases=74 expected_divergences=5`** (`failures=0`) vs PostgreSQL 18.6 over libpq 18.7 | [Log](evidence/copy-diff-journal-detail.log) |
| N11 `COPY` differential on page store (staged binary) | **`COPY_DIFF_OK strict_cases=74 expected_divergences=5`** (`failures=0`) vs PostgreSQL 18.6 over libpq 18.7 (run independently on page-backed `hc_pgwire`) | [Log](evidence/copy-diff-pages-detail.log) |
| Non-libpq / higher-level driver outputs on staged binary | `NODE_PG_DRIVER_OK`, `POSTGRESJS_DRIVER_OK`, `PSYCOPG_DRIVER_OK` | [Driver log](evidence/cached-drivers.log) |
| Live `COPY` driver outputs on staged binary | `PSQL_COPY_OK` (`\copy TO STDOUT` exact rows), `RUBY_PG_COPY_OK pg_version=1.7.1 libpq=190000` (incl. `CopyFail` rollback), `PSYCOPG_COPY_OK psycopg_version=3.3.11` | [COPY driver log](evidence/copy-drivers.log) |
| Container cleanup verification | Zero leftover release differential containers (`leftover-containers.txt` empty) | [Leftover check](evidence/leftover-containers.txt) |
| Release binaries from clean checkout | `hc_pgwire`, `hc_server`, `hc_example` built with `--release --frozen`; SHA-256 and sizes match `manifest.json` | [Build log](evidence/release-build.txt) · [Binary hashes](evidence/binary-sha256.txt) |
| Cross-binary and driver smoke on staged release binaries | Embedded `hc_example` → `hc_pgwire` (`psql`) → `SIGTERM` exit 0 → embedded reopen → `hc_server` → page store `SIGKILL` recovery / identity refusal / reopen → Ruby `pg` identity checks | [Smoke log](evidence/release-smoke.txt) |
| QUICKSTART script blocks (pre-publish local replay) | All three shell blocks in one fresh session: exit 0, expected rows, clean stderr | [QUICKSTART local](evidence/quickstart-local.txt) |

The single skipped test in full workspace runs is the opt-in `HC_STUDIO_BROWSER` Chromium case. All 41 `pgwire` tests ran with **0 skips**.

## What N11 adds: PostgreSQL `COPY` over the wire

Try it after starting `hc_pgwire` (or via `psql` against a running server):

```sh
psql "host=127.0.0.1 port=$port user=alice dbname=appdb" -c \
  "CREATE TABLE people (id INTEGER PRIMARY KEY, name TEXT, score REAL, active BOOLEAN)"
printf '1\tAda\t9.5\tt\n2\tGrace\t\\N\tf\n' | psql "host=127.0.0.1 port=$port user=alice dbname=appdb" \
  -c "COPY people (id, name, score, active) FROM STDIN"
psql "host=127.0.0.1 port=$port user=alice dbname=appdb" -c "\copy people TO STDOUT WITH (FORMAT csv, HEADER true)"
```

(The snippet above is illustrative for an already running server and is not part of the download-verification blocks below.)

- **Forms:** `COPY table [(col, ...)] FROM STDIN`, `COPY table [(col, ...)] TO STDOUT`, `COPY (SELECT ...) TO STDOUT` (read-only `SELECT`/CTE inner queries). Table column lists get column defaults for omitted columns.
- **Formats:** `text` (default: `\N` NULL, `\t`/`\n`/`\\`/hex/octal escapes, `\.` end-of-data line marker) and `csv` (unquoted `NULL` marker = NULL, quoted fields never NULL so `""` stays empty string, doubled quotes, custom `DELIMITER`/`NULL`/`QUOTE`/`ESCAPE`, `HEADER true` and `HEADER MATCH`). Options accepted via `WITH (...)`, `( ... )`, `WITH ...` and legacy bare `CSV HEADER DELIMITER ...` forms.
- **Protocols and stores:** simple `Query` (`Q`) including multi-statement scripts and extended `Parse`/`Bind`/`Describe`/`Execute`/`Sync`, on both journal and `--pages` stores.
- **Atomicity and error semantics:** buffered rows (bounded at **32 MiB input**, 500,000 rows and 1,024 columns per COPY) are inserted in parameterized batches inside one engine transaction on `CopyDone` — any parse/type/constraint error commits **zero rows** from that COPY. Multi-statement simple scripts commit/roll back their shared implicit transaction together; extended COPY joins the pipeline's implicit transaction rolled back at `Sync` on failure. `CopyFail` aborts immediately with `57014` (`"COPY from stdin failed"` static redacted message).
- **PostgreSQL 18 parity verified differentially:** preflight SQLSTATEs `42P01` (missing table), `42703` (missing column), `42701` (duplicate column) before `G`/`H`, `25006` for `COPY FROM` in read-only transactions (`COPY TO` allowed), `25P02` in failed transactions, `22P04` format/width/header errors, `23502` NOT NULL, `23505` unique, `23503` foreign key; `Describe` `NoData`; `max_rows` ignored on `COPY TO`; stray copy messages ignored outside COPY IN; non-copy messages during COPY IN close with `FATAL` `08P01`.

## Differential and redaction rigor

`libpq_copy_diff.c` runs **74 strict cases plus 5 explicitly asserted expected divergences** against a fresh disposable `postgres:18` container (`server_version_num` 180006, durability `on`) through identical libpq 18.7 calls on both servers, executed separately against journal-backed and page-backed `hc_pgwire`. Every strict case compares result statuses, SQLSTATEs, command tags, COPY metadata, concatenated payloads, transaction status and **all cell values of both tables after the case**, plus redaction invariants on every `hc_pgwire` error (no `DETAIL` field, static message, no canary values — and explicit assertions where PostgreSQL echoes a canary input in its message while `hc_pgwire` does not).

Differential testing caught and fixed two real adapter bugs before merge: backslash-escaped custom delimiter splitting and per-field decode order (`22P02` before missing-field `22P04`).

**Five explicit `COPY` expected divergences (`expected_divergences=5`):** (1) `FORMAT binary` on `COPY TO` (PG binary stream, HC `0A000`); (2) `ENCODING` option (PG accepts, HC `0A000`); (3) `COPY (VALUES ...) TO STDOUT` (PG accepts, HC `0A000`); (4) 64-bit `INTEGER` accepting `3000000000` in `COPY FROM` where PG `int4` raises `22003` (rolled back on both); (5) invalid hex digit in `bytea` input (`PG` `22023` vs `HC` `22P02`, both reject all rows). `CopyFail` client fail text is also redacted on HC (`MM_PREFIX` checked).

## Explicit boundaries and non-claims

- **Differential scope:** scenario comparisons on the supported SQL subset (N07 73, N08 87, N09 423, N10 66, N11 74 strict cases per store) with all expected divergences explicitly asserted — **not** general PostgreSQL equivalence.
- **`COPY` limits:** text and CSV `STDIN`/`STDOUT` only; input buffered up to **32 MiB** per COPY and applied on `CopyDone` (not streamed row-by-row per `CopyData` frame). No binary `COPY` format, server file paths, `PROGRAM`, `FORCE_NOT_NULL`/`FORCE_QUOTE`/`ENCODING`/`FREEZE` options, schema-qualified table names, `COPY (VALUES ...)` sources or `$n` parameters in COPY SQL (`psycopg` merges params client-side so its parameterized `copy` calls work). `bytea` input expects `\x` hex (`22P02` on bad hex). Other `COPY` divergences above (ED1–ED5) are intentional and tested.
- **Driver boundaries:** `postgres.js` requires `fetch_types: false`. `PG::BasicTypeMap*` and Rails ActiveRecord remain unsupported (`pg_catalog` not implemented). `psycopg` forbids COPY in its own pipeline mode client-side; COPY inside an extended pipeline is tested via wire session tests and `pg`/`libpq` protocol calls. Cached-driver tests skip explicitly on hosts lacking local Bun/uv caches and never access the network.
- **Loopback trust only:** IPv4 `127.0.0.1`, no TLS, no password auth on `hc_pgwire`. Never forward or expose its port. Close it (`SIGTERM`) before opening the same store embedded, in `hc_server` or in Studio.
- **Version labels:** `ParameterStatus server_version` is `"16.0"` (protocol label); engine identity is `hemocortex_engine`/`hemocortex_version` (`0.0.1`) and `--version`, while manifest/tag release version is `0.0.8`.
- **No 18-journey browser matrix replay, no second Linux distro replay, and no physical power-cut test for `0.0.8`.** Durability settings, SQLite default and R01/R04 adoption gates unchanged.

## Build and verify from source

Requires Blood 0.0.30, `psql`, `cc` + `libpq-fe.h` (plus cached `postgres:18` Docker image / daemon for differential suites and local Bun/uv caches for cached-driver suites to run without explicit skip):

```sh
set -eu
base="$PWD"
git clone --branch v0.0.8 https://github.com/VampiricHQ/hemocortex.git src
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
