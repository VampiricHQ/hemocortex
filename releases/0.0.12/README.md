# Hemocortex 0.0.12 · Experimental preview

[Download](https://github.com/VampiricHQ/hemocortex/releases/tag/v0.0.12) · [Try with `psql`](QUICKSTART.md) · [Manifest](manifest.json) · [SHA-256](SHA256SUMS) · [pgwire guide](https://github.com/VampiricHQ/hemocortex/blob/v0.0.12/docs/pgwire.md) · [Support limits](https://github.com/VampiricHQ/hemocortex/blob/v0.0.12/spec/support.md)

This experimental pre-release adds **N15** (transactional `timezone` and `intervalstyle` GUCs with `GUC_REPORT` `ParameterStatus` synchronization, plus fixed read-only `SHOW` GUCs) on top of `0.0.11`. Archive `hemocortex-0.0.12-linux-x86_64.tar.gz` contains `bin/{hc_pgwire,hc_server,hc_example}`, `manifest.json`, `README.md` and `QUICKSTART.md`.

## What passed

All evidence below came from a **clean detached checkout** at source commit `a2a008cabed3b9be9890646be24414f7cd363899` (merge commit of PR #26 / N15 on `main`, `modified_files=0`, recorded in [host.txt](evidence/host.txt)), built with Blood 0.0.30, with uncached (`BLOOD_NO_VERDICT_CACHE=1`) suites run using bounded **`BLOOD_JOBS=4`** parallel workers (see parallel-worker note below).

| Test | Result | Evidence |
| --- | --- | --- |
| `blood check --frozen` / `blood lint --frozen` | Passed / **0 lint findings** | [Check](evidence/check.txt) · [Lint](evidence/lint.txt) |
| Full workspace, uncached, default engine (BIR VM), `BLOOD_JOBS=4` | **403 passed, 1 skipped, 0 failed** (404 picked, exit 0) | [Default](evidence/default.txt) |
| Full workspace, uncached, `--engine native`, `BLOOD_JOBS=4` | **403 passed, 1 skipped, 0 failed** (404 picked, exit 0) | [Native](evidence/native.txt) |
| Focused `pgwire` suites, uncached, default and native, `BLOOD_JOBS=4` | **55/55 passed, 0 skipped** on each engine | [Default](evidence/pgwire-default.txt) · [Native](evidence/pgwire-native.txt) |
| Repeated PG 18 differential sweeps on clean checkout | 2 consecutive uncached native sweeps × 9 differential suites (N07–N15) = **18 green runs** | [Run log](evidence/pg18-diff-runs.txt) |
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
| N15 TimeZone/IntervalStyle/read-only GUC C differential on journal and page stores (staged binary) | **`GUC_EXT_DIFF_OK strict_cases=154 expected_divergences=2`** on each store | [Journal](evidence/guc-ext-journal-detail.log) · [Pages](evidence/guc-ext-pages-detail.log) |
| N15 Ruby `pg` `parameter_status` live GUC driver on staged binary | **`N15_RUBY_GUC_OK`** alongside N15 C differential on both stores | [Journal](evidence/guc-ext-journal-detail.log) · [Pages](evidence/guc-ext-pages-detail.log) |
| N12 default `postgres.js` and Ruby type-map drivers on staged binary | `POSTGRESJS_DEFAULT_DRIVER_OK`, `RUBY_TYPEMAP_DRIVER_OK` | [N12 driver log](evidence/n12-drivers.log) |
| Cached non-libpq/binary drivers on staged binary | `NODE_PG_DRIVER_OK`, `POSTGRESJS_DRIVER_OK`, `PSYCOPG_DRIVER_OK` | [Driver log](evidence/cached-drivers.log) |
| Live `COPY` drivers on staged binary | `PSQL_COPY_OK`, `RUBY_PG_COPY_OK`, `PSYCOPG_COPY_OK` | [COPY driver log](evidence/copy-drivers.log) |
| Container cleanup verification | Zero leftover release differential containers (`leftover-containers.txt` empty) | [Leftover check](evidence/leftover-containers.txt) |
| Release binaries from clean checkout | `hc_pgwire`, `hc_server`, `hc_example` built with `--release --frozen`; SHA-256 and sizes match `manifest.json` | [Build log](evidence/release-build.txt) · [Binary hashes](evidence/binary-sha256.txt) |
| Cross-binary and driver smoke on staged release binaries | Embedded → `hc_pgwire` → embedded reopen → `hc_server` → page `SIGKILL` recovery / identity checks → Ruby `pg` | [Smoke log](evidence/release-smoke.txt) |
| QUICKSTART script blocks (pre-publish local replay) | All three shell blocks in one fresh session: exit 0, expected rows, clean stderr | [QUICKSTART local](evidence/quickstart-local.txt) |

The single skipped test in full workspace runs is the opt-in `HC_STUDIO_BROWSER` Chromium case. All 55 `pgwire` tests ran with **0 skips**.

**Parallel-worker and host-load note:** this host has 24 cores and recurring external load spikes from other concurrent sessions. Unbounded default (memory-sized) `blood test` workers can oversubscribe CPU and trip pre-existing timing-sensitive tests (recorded in `v0.0.10`'s `releases/0.0.10/evidence/initial-unbounded-jobs/`). All uncached suites here were run with bounded **`BLOOD_JOBS=4`** workers from the start with **no test or assertion changes**.

## What N15 adds

- **Transactional `timezone` and `intervalstyle` GUCs:** canonical GUC name `timezone` (`SET timezone`, `SET TIME ZONE`, `SET TIME ZONE DEFAULT`, `SHOW timezone`/`TimeZone`/`SHOW TIME ZONE` with exact PG label `TimeZone` and OID `25`; `time_zone` with underscore fails `42704` on `SET`/`RESET`/`SHOW` matching PG 18) and `intervalstyle` (`postgres`, `postgres_verbose`, `sql_standard`, `iso_8601` normalized lowercase, invalid `22023` without mutation, `SHOW` label `IntervalStyle`). Both participate in N10's transactional/savepoint/local-mask stack (`PG_LOCAL_TZ`/`PG_LOCAL_IS`) and are `GUC_REPORT`: `ParameterStatus` `TimeZone`/`IntervalStyle` updates and reversion keep libpq `PQparameterStatus` and Ruby `pg` `parameter_status` synchronized across `SET`/`SET LOCAL`/`COMMIT`/`ROLLBACK`/`SAVEPOINT`/`RESET ALL`/`DISCARD ALL` and extended pipeline rollback at `Sync`.
- **`DEFAULT` keyword and PG SQLSTATEs:** unquoted `DEFAULT` (`SET name = DEFAULT`, `SET name TO DEFAULT`, `SET TIME ZONE DEFAULT`) resets to parameter default while quoted `'default'` stays a string (`intervalstyle` `'default'` → `22023`).
- **Fixed read-only `SHOW` GUCs:** `server_encoding` (`UTF8`), `integer_datetimes` (`on`) and `is_superuser` (`off`) answer `SHOW` with exact labels/OID `25`/tag `SHOW` and fail `SET`/`RESET` with `55P02` (matching PG 18 even for same-value `SET`, aborting explicit transactions to `25P02` until rollback) while `RESET ALL` succeeds.

## Explicit boundaries and non-claims

- **UTC-only timezone subset:** supported timezone values are `UTC` and `+00:00`. Non-UTC named zones (`America/New_York`, `Europe/London`) fail `0A000` on HC while PG accepts them — asserted as 2 expected divergences. Engine SQL has no interval/timezone-typed rendering, so `timezone` and `intervalstyle` govern GUC reporting/session state only.
- **`is_superuser` and unadded physical GUCs:** `is_superuser` reports `off` (loopback non-superuser policy; differential compares PG connected via a non-superuser role). `block_size`, `segment_size`, `wal_block_size`, `max_identifier_length`, `max_function_args` and `transaction_isolation` are not added to `SHOW` (HC page size, identifier limit and serializable-only isolation differ from PG defaults).
- **Pre-existing page-store bulk-transaction note:** on current engine page-backed stores, bulk multi-row writes causing internal page-tree splits inside a single transaction can fail `COMMIT` atomically with `40001` (0 partial rows committed; pre-existing engine limit, `engine/` untouched). Autocommit and smaller transactions work normally.
- **Differential scope:** scenario comparisons on supported SQL subsets (N07 73, N08 87, N09 423, N10 66, N11 74, N12 10, N13 61, N14 131, N15 154 strict cases per store where applicable) with all expected divergences explicitly asserted — **not** general PostgreSQL equivalence.
- **Loopback trust only:** IPv4 `127.0.0.1`, no TLS, no password auth on `hc_pgwire`. Never forward or expose its port. Close it (`SIGTERM`) before opening the same store embedded, in `hc_server` or in Studio. Cached-driver tests skip explicitly only on hosts lacking local Bun/uv caches and never access the network.
- **Version labels:** `ParameterStatus server_version` is `"16.0"` (protocol label); engine identity is `hemocortex_engine`/`hemocortex_version` (`0.0.1`) and `--version`; manifest/tag version is `0.0.12`. **No 18-journey browser matrix replay, second distro replay or physical power-cut test for `0.0.12`.** SQLite default and R01/R04 unchanged.

## Build and verify from source

Requires Blood 0.0.30, `psql`, `cc` + `libpq-fe.h` (plus cached `postgres:18` Docker image / daemon for differential suites and local Bun/uv caches for cached-driver suites to run without explicit skip). On loaded multi-tenant hosts, `BLOOD_JOBS=4` bounds test parallelism:

```sh
set -eu
base="$PWD"
git clone --branch v0.0.12 https://github.com/VampiricHQ/hemocortex.git src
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
