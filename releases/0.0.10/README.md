# Hemocortex 0.0.10 · Experimental preview

[Download](https://github.com/VampiricHQ/hemocortex/releases/tag/v0.0.10) · [Try with `psql`](QUICKSTART.md) · [Manifest](manifest.json) · [SHA-256](SHA256SUMS) · [pgwire guide](https://github.com/VampiricHQ/hemocortex/blob/v0.0.10/docs/pgwire.md) · [Support limits](https://github.com/VampiricHQ/hemocortex/blob/v0.0.10/spec/support.md)

This experimental pre-release adds **N13** (transactional `statement_timeout` GUC with read-query deadline enforcement and startup GUC/`options` overrides) on top of `0.0.9`. Archive `hemocortex-0.0.10-linux-x86_64.tar.gz` contains `bin/{hc_pgwire,hc_server,hc_example}`, `manifest.json`, `README.md` and `QUICKSTART.md`.

## What passed

All evidence below came from a **clean detached checkout** at source commit `9ca9ad3f751ddaac06af2f8a3661c128b2346149` (merge commit of PR #22 / N13 timeout-margin stabilization on `main` following feature PR #21, `modified_files=0`, recorded in [host.txt](evidence/host.txt)), built with Blood 0.0.30 (`#b47e811c`).

| Test | Result | Evidence |
| --- | --- | --- |
| `blood check --frozen` / `blood lint --frozen` | Passed / **0 lint findings** | [Check](evidence/check.txt) · [Lint](evidence/lint.txt) |
| Full workspace, uncached (`BLOOD_NO_VERDICT_CACHE=1`), default engine (BIR VM) | **394 passed, 1 skipped, 0 failed** (395 picked, exit 0) | [Default](evidence/default.txt) |
| Full workspace, uncached (`BLOOD_NO_VERDICT_CACHE=1`), `--engine native` | **394 passed, 1 skipped, 0 failed** (395 picked, exit 0) | [Native](evidence/native.txt) |
| Focused `pgwire` suites, uncached, default and native | **46/46 passed, 0 skipped** on each engine | [Default](evidence/pgwire-default.txt) · [Native](evidence/pgwire-native.txt) |
| Repeated PG 18 differential sweeps on clean checkout | 2 consecutive uncached native sweeps × 7 differential suites (N07–N13) = **14 green runs** | [Run log](evidence/pg18-diff-runs.txt) |
| N07 wire differential detail (staged binary) | **`PG18_DIFF_OK strict_cases=73 expected_divergences=4`** | [Log](evidence/pg18-diff-detail.log) |
| N08 GUC & timeout differential detail (staged binary) | **`N08_DIFF_OK strict_cases=87 live_cases=1`** | [Log](evidence/n08-diff-detail.log) |
| N09 pool/lifecycle differential detail (staged binary) | **`POOL_DIFF_OK strict_cases=423`** | [Log](evidence/pool-diff-detail.log) |
| N10 transactional GUC differential detail (staged binary) | **`GUCTX_DIFF_OK strict_cases=66`** | [Log](evidence/guc-tx-diff-detail.log) |
| N11 `COPY` differential on journal and page stores (staged binary) | **`COPY_DIFF_OK strict_cases=74 expected_divergences=5`** on each store | [Journal](evidence/copy-diff-journal-detail.log) · [Pages](evidence/copy-diff-pages-detail.log) |
| N12 `pg_catalog` projection differential on journal and page stores (staged binary) | **`CAT_DIFF_OK strict_cases=10 expected_divergences=1`** on each store | [Journal](evidence/cat-diff-detail.log) · [Pages](evidence/cat-diff-pages-detail.log) |
| N13 `statement_timeout` and `options` C differential on journal and page stores (staged binary) | **`STMT_TIMEOUT_DIFF_OK strict_cases=61 expected_divergences=2`** on each store | [Journal](evidence/stmt-timeout-journal-detail.log) · [Pages](evidence/stmt-timeout-pages-detail.log) |
| N13 `node-postgres` startup `statement_timeout` differential on PG 18 vs staged binary | Same script and identical `NODE_PG_TIMEOUT_DRIVER_OK startup_10ms=true timeout_57014_msg_exact=true tx_abort_and_recovery=true` on PG 18 and on staged `hc_pgwire` (both stores) | [Journal](evidence/stmt-timeout-journal-detail.log) · [Pages](evidence/stmt-timeout-pages-detail.log) |
| N12 default `postgres.js` and Ruby type-map drivers on staged binary | `POSTGRESJS_DEFAULT_DRIVER_OK`, `RUBY_TYPEMAP_DRIVER_OK` | [N12 driver log](evidence/n12-drivers.log) |
| Cached non-libpq/binary drivers on staged binary | `NODE_PG_DRIVER_OK`, `POSTGRESJS_DRIVER_OK`, `PSYCOPG_DRIVER_OK` | [Driver log](evidence/cached-drivers.log) |
| Live `COPY` drivers on staged binary | `PSQL_COPY_OK`, `RUBY_PG_COPY_OK`, `PSYCOPG_COPY_OK` | [COPY driver log](evidence/copy-drivers.log) |
| Container cleanup verification | Zero leftover release differential containers (`leftover-containers.txt` empty) | [Leftover check](evidence/leftover-containers.txt) |
| Release binaries from clean checkout | `hc_pgwire`, `hc_server`, `hc_example` built with `--release --frozen`; SHA-256 and sizes match `manifest.json` | [Build log](evidence/release-build.txt) · [Binary hashes](evidence/binary-sha256.txt) |
| Cross-binary and driver smoke on staged release binaries | Embedded → `hc_pgwire` → embedded reopen → `hc_server` → page `SIGKILL` recovery / identity checks → Ruby `pg` | [Smoke log](evidence/release-smoke.txt) |
| QUICKSTART script blocks (pre-publish local replay) | All three shell blocks in one fresh session: exit 0, expected rows, clean stderr | [QUICKSTART local](evidence/quickstart-local.txt) |

The single skipped test in full workspace runs is the opt-in `HC_STUDIO_BROWSER` Chromium case. All 46 `pgwire` tests ran with **0 skips**.

**Parallel-worker and host-load note (failures recorded openly):** the first uncached full suites on this checkout ran with default (memory-sized) `blood test` parallel workers while host load average was **~60–80 on 24 cores** (from other concurrent sessions on the machine); those full suites passed **394/395 on both engines** and all 14 differential sweeps passed, but the two focused `-k pgwire` runs each failed one pre-existing timing-sensitive test (`CancelRequest` slow-read `57014` assertion and TCP admission/idle-timeout `send_frame` assertion). The initial unedited logs are retained in [initial-unbounded-jobs/](evidence/initial-unbounded-jobs/). All uncached suites above were then re-run sequentially with bounded **`BLOOD_JOBS=4`** workers (without changing any test or assertion) and passed **394/395** and **46/46 (0 skips)** on both engines.

## What N13 adds

- **Transactional `statement_timeout` session GUC** (`0`–`2147483647` ms, default `0` disabled): supports `SET`, `SET LOCAL`, `RESET`, `RESET ALL`, `DISCARD ALL` and `SHOW` with PostgreSQL 18 unit parsing/formatting (`1500ms`, `90s`, `1min`, `'0.5s'` → `500ms`) and `22023` validation. Participates in `ROLLBACK`/`COMMIT`, `SET LOCAL` commit reversion to last plain `SET`, savepoint snapshots, error-time reversion and pipeline rollback at `Sync`. Emits no `ParameterStatus` on `SET` (matching PG 18 `GUC_REPORT` off).
- **Real read-query deadline enforcement:** a deadline in `pg_cancel_watcher` cancels the read's `CancelToken` (engine cooperative read-loop checkpoints on native engine) and returns `57014` with PostgreSQL's exact message `"canceling statement due to statement timeout"`. Outside explicit transactions `ReadyForQuery` is `'I'` and session is immediately reusable; inside explicit transactions `'E'` with `25P02` until `ROLLBACK` restores pre-transaction GUCs.
- **Startup GUC keys and `options`:** accepts startup `statement_timeout`, `idle_in_transaction_session_timeout`, `default_transaction_read_only` and `options` (`-c name=value` and `--name=value` tokens with PG-measured `FATAL` `42601`/`22023`/`42704`/`0A000` SQLSTATEs). This lets `node-postgres` `Client({ statement_timeout: 60, idle_in_transaction_session_timeout: 8000 })` connect directly without error.

## Explicit boundaries and non-claims

- **Writes and commits never time out:** `statement_timeout` only applies to read queries so atomic commits and durability settings are never weakened. Native engine cancels mid-scan cooperatively; on BIR VM (`scope_cancelled()` always false) the read scan finishes before `57014` is returned. `statement_timeout` is `GUC_REPORT` off and does not emit `ParameterStatus` (PG 18 verified).
- **Unsupported GUCs remain unsupported:** `lock_timeout`, `search_path`, `extra_float_digits` fail `SET` with `42704` and startup `options` with `FATAL` `0A000` (asserted startup divergences in differential). Non-`options` unknown startup keys keep the adapter's `0A000` policy. `-c name value` (space without `=`) is rejected with `FATAL` `42601` like PG 18 measured.
- **Pre-existing page-store bulk-transaction note:** on clean `origin/main` engine page-backed stores, bulk multi-row writes causing internal page-tree splits inside a single transaction can fail `COMMIT` atomically with `40001` (0 partial rows committed; reproduced on clean `main` independent of this PR; `engine/` untouched). Autocommit and smaller transactions work normally.
- **Differential scope:** scenario comparisons on supported SQL subsets (N07 73, N08 87, N09 423, N10 66, N11 74, N12 10, N13 61 strict cases per store where applicable) with all expected divergences explicitly asserted — **not** general PostgreSQL equivalence.
- **Loopback trust only:** IPv4 `127.0.0.1`, no TLS, no password auth on `hc_pgwire`. Never forward or expose its port. Close it (`SIGTERM`) before opening the same store embedded, in `hc_server` or in Studio. Cached-driver tests skip explicitly only on hosts lacking local Bun/uv caches and never access the network.
- **Version labels:** `ParameterStatus server_version` is `"16.0"` (protocol label); engine identity is `hemocortex_engine`/`hemocortex_version` (`0.0.1`) and `--version`; manifest/tag version is `0.0.10`. **No 18-journey browser matrix replay, second distro replay or physical power-cut test for `0.0.10`.** SQLite default and R01/R04 unchanged.

## Build and verify from source

Requires Blood 0.0.30, `psql`, `cc` + `libpq-fe.h` (plus cached `postgres:18` Docker image / daemon for differential suites and local Bun/uv caches for cached-driver suites to run without explicit skip):

```sh
set -eu
base="$PWD"
git clone --branch v0.0.10 https://github.com/VampiricHQ/hemocortex.git src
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
