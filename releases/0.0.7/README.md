# Hemocortex 0.0.7 · Experimental preview

[Download](https://github.com/VampiricHQ/hemocortex/releases/tag/v0.0.7) · [Try with `psql`](QUICKSTART.md) · [Manifest](manifest.json) · [SHA-256](SHA256SUMS) · [pgwire guide](https://github.com/VampiricHQ/hemocortex/blob/v0.0.7/docs/pgwire.md) · [Support limits](https://github.com/VampiricHQ/hemocortex/blob/v0.0.7/spec/support.md)

This experimental pre-release adds **N10** (PostgreSQL 18 transactional GUC semantics, failed-transaction `SHOW` parity and broader non-libpq driver qualification) on top of `0.0.6`. Archive `hemocortex-0.0.7-linux-x86_64.tar.gz` contains `bin/{hc_pgwire,hc_server,hc_example}`, `manifest.json`, `README.md` and `QUICKSTART.md`.

## What passed

All evidence below came from a **clean detached checkout** at source commit `dee53f4b4ede72fe32c7b1e4147f6c92b034d79d` (merge commit of PR #15 on `main`, `modified_files=0`), built with Blood 0.0.30 (`#b47e811c`).

| Test | Result | Evidence |
| --- | --- | --- |
| `blood check --frozen` / `blood lint --frozen` | Passed / **0 lint findings** | [Check](evidence/check.txt) · [Lint](evidence/lint.txt) |
| Full workspace, uncached (`BLOOD_NO_VERDICT_CACHE=1`), default engine (BIR VM) | **385 passed, 1 skipped, 0 failed** (386 picked, exit 0) | [Default](evidence/default.txt) |
| Full workspace, uncached (`BLOOD_NO_VERDICT_CACHE=1`), `--engine native` | **385 passed, 1 skipped, 0 failed** (386 picked, exit 0) | [Native](evidence/native.txt) |
| Focused `pgwire` suites, uncached, default and native | **37/37 passed, 0 skipped** on each engine — all PG 18 differential and 7 client-stack driver suites executed | [Default](evidence/pgwire-default.txt) · [Native](evidence/pgwire-native.txt) |
| Repeated PG 18 differential sweeps on clean checkout | 3 consecutive uncached native sweeps × 4 differential suites (N07–N10) = **12 green runs** | [Run log](evidence/pg18-diff-runs.txt) |
| N07 wire differential detail | **`PG18_DIFF_OK strict_cases=73 expected_divergences=4`** (`failures=0`) | [Log](evidence/pg18-diff-detail.log) |
| N08 GUC & timeout differential detail | **`N08_DIFF_OK strict_cases=87 live_cases=1`** (`failures=0`) | [Log](evidence/n08-diff-detail.log) |
| N09 pool/reuse/lifecycle differential detail | **`POOL_DIFF_OK strict_cases=423`** (`failures=0`) | [Log](evidence/pool-diff-detail.log) |
| N10 transactional GUC differential detail | **`GUCTX_DIFF_OK strict_cases=66`** (`failures=0`) vs PostgreSQL 18 (`server_version_num` 180006) over libpq 18.7 | [Log](evidence/guc-tx-diff-detail.log) |
| New offline-cached driver outputs on staged release binary | `NODE_PG_DRIVER_OK pg_version=8.23.1 pool_max=4`; `POSTGRESJS_DRIVER_OK postgres_version=4.4.0 prepare_both=true`; `PSYCOPG_DRIVER_OK psycopg_version=3.3.11 pq_impl=binary row_types=int,str,float,bool` | [Driver log](evidence/cached-drivers.log) |
| Container cleanup verification | Zero leftover release differential containers (`leftover-containers.txt` empty) | [Leftover check](evidence/leftover-containers.txt) |
| Release binaries from clean checkout | `hc_pgwire`, `hc_server`, `hc_example` built with `--release --frozen`; SHA-256 and sizes match `manifest.json` | [Build log](evidence/release-build.txt) · [Binary hashes](evidence/binary-sha256.txt) |
| Cross-binary and driver smoke on staged release binaries | Embedded `hc_example` → `hc_pgwire` (`psql`) → `SIGTERM` exit 0 → embedded reopen → `hc_server` → page store `SIGKILL` recovery / identity refusal / reopen → Ruby `pg` identity checks | [Smoke log](evidence/release-smoke.txt) |
| QUICKSTART script blocks (pre-publish local replay) | All three shell blocks in one fresh session: exit 0, expected rows, clean stderr | [QUICKSTART local](evidence/quicstart-local.txt) |

The single skipped test in full workspace runs is the opt-in `HC_STUDIO_BROWSER` Chromium case. All 37 `pgwire` tests ran with **0 skips**.

## Seven PostgreSQL client stacks qualified on loopback

1. `psql` 18.7 (libpq 18.7) — simple, `\bind` extended, scripts, savepoints.
2. Compiled C `libpq` 18.7 (`libpq-fe.h`) — binary formats, Describe, SQLSTATE, pipeline mode, `PQcancel`.
3. Ruby `pg` 1.7.1 (bundled **libpq 19.0**) — transactions, savepoints, live and idle cancels.
4. Bun 1.5 `Bun.SQL` (non-libpq) — templates, `sql.begin` transactions.
5. **`node-postgres` `pg` 8.23.1 `Pool` on Node 26** (non-libpq pure JS, staged offline from local Bun cache): `Pool` `max: 4` multiplexing 20 concurrent queries, extended `$1` params, named prepared statement reuse via `pg`'s statement cache, `SAVEPOINT`/`23505` recovery, `SET LOCAL` reversion on commit, `DISCARD ALL` GUC reset, and `pg_type` failing `42703` without breaking pool health.
6. **`postgres.js` 4.4.0 on Node 26** (non-libpq pure JS, `fetch_types: false`) on **both `prepare: true` and `prepare: false`** clients — template params, `sql.begin` and nested savepoints, `23505` redacted errors.
7. **`psycopg` 3.3.11 (binary backend) on Python 3.12.16** — native Python types (`int, str, float, bool`), `prepare=True` reuse, nested `conn.transaction()` savepoint rollback, `conn.pipeline()`, transactional `SET` rollback and `InFailedSqlTransaction` (`25P02`) recovery.

## What N10 adds (measured on PostgreSQL 18)

- **Transactional `SET`/`RESET`:** session GUCs (`application_name`, `default_transaction_read_only`, `idle_in_transaction_session_timeout`) set inside a transaction revert on `ROLLBACK`, failed-`COMMIT` rollback, multi-statement implicit rollback and failed pipeline rollback at `Sync`, and persist on `COMMIT` (unless `SET LOCAL`). `ParameterStatus` is emitted on `application_name` restoration so libpq's `PQparameterStatus` stays accurate.
- **`SET LOCAL`:** supported inside explicit transactions; on `COMMIT` reverts to the most recent plain `SET` value in the transaction (verified order permutations `SET LOCAL`→`SET` and `SET`→`SET LOCAL` against PG 18), and on `ROLLBACK` to pre-transaction value; outside explicit transaction blocks it is a `SET` tag no-op with `25P01` warning notice.
- **Savepoints:** snapshot active GUCs, commit-target GUCs and local flags; `ROLLBACK TO SAVEPOINT` restores all three; `RELEASE` merges inner local flags into outer transaction state.
- **Failed-transaction alignment:** entering failed state reverts GUCs immediately to pre-transaction values, and `SHOW` GUC now returns `25P02` in failed transactions like PG 18 (fixing N08's temporary exemption).

## Explicit boundaries and non-claims

- **Differential scope:** strict wire/GUC/pool scenario comparisons on the supported SQL subset (N07 73, N08 87, N09 423, N10 66 strict cases) with all expected divergences asserted explicitly — **not** general PostgreSQL equivalence.
- **Driver option boundaries:** `postgres.js` requires `fetch_types: false` (default `true` queries `pg_type`). `node-postgres` catalog introspection queries (`pg_type`) fail `42703` by design (pool recovers). `PG::BasicTypeMap*` and Rails ActiveRecord remain unsupported (`pg_catalog`). Offline-cache driver tests skip explicitly on hosts lacking local Bun/uv caches; they never download packages or touch caches during tests.
- **Loopback trust only:** IPv4 `127.0.0.1`, no TLS, no password auth on `hc_pgwire`. Never forward or expose its port. Close it (`SIGTERM`) before opening the same store embedded, in `hc_server` or in Studio.
- **Version labels:** `ParameterStatus server_version` is `"16.0"` (protocol label); real engine identity is `hemocortex_engine`/`hemocortex_version` (`0.0.1`) and `--version` (`hemocortex.version()` = `0.0.1`, release manifest/tag version = `0.0.7`).
- **No 18-journey browser matrix replay, no second Linux distro replay, and no physical power-cut test for `0.0.7`.** Durability settings, SQLite default and R01/R04 adoption gates unchanged.

## Build and verify from source

Requires Blood 0.0.30, `psql`, `cc` + `libpq-fe.h` (plus cached `postgres:18` Docker image / daemon for differential suites and local Bun/uv caches for cached-driver suites to run without explicit skip):

```sh
set -eu
base="$PWD"
git clone --branch v0.0.7 https://github.com/VampiricHQ/hemocortex.git src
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
