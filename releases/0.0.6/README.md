# Hemocortex 0.0.6 · Experimental preview

[Download](https://github.com/VampiricHQ/hemocortex/releases/tag/v0.0.6) · [Try with `psql`](QUICKSTART.md) · [Manifest](manifest.json) · [SHA-256](SHA256SUMS) · [pgwire guide](https://github.com/VampiricHQ/hemocortex/blob/v0.0.6/docs/pgwire.md) · [Support limits](https://github.com/VampiricHQ/hemocortex/blob/v0.0.6/spec/support.md)

This experimental pre-release adds **N09** (connection-pooling reuse, `DISCARD ALL`/`DEALLOCATE`/wire-`Close` fidelity and slot-reclamation/churn stress) on top of `0.0.5`. Archive `hemocortex-0.0.6-linux-x86_64.tar.gz` contains `bin/{hc_pgwire,hc_server,hc_example}`, `manifest.json`, `README.md` and `QUICKSTART.md`.

## What passed

All evidence below came from a **clean detached checkout** at source commit `3365b1ad59d7dc184e688e0b924598598894eb9c` (merge commit of PR #13 on `main`, `modified_files=0`), built with Blood 0.0.30 (`#b47e811c`).

| Test | Result | Evidence |
| --- | --- | --- |
| `blood check --frozen` / `blood lint --frozen` | Passed / **0 lint findings** | [Check](evidence/check.txt) · [Lint](evidence/lint.txt) |
| Full workspace, uncached (`BLOOD_NO_VERDICT_CACHE=1`), default engine (BIR VM) | **380 passed, 1 skipped, 0 failed** (381 picked, exit 0) | [Default](evidence/default.txt) |
| Full workspace, uncached (`BLOOD_NO_VERDICT_CACHE=1`), `--engine native` | **380 passed, 1 skipped, 0 failed** (381 picked, exit 0) | [Native](evidence/native.txt) |
| Focused `pgwire` suites, uncached, default and native | **32/32 passed, 0 skipped** on each engine — all PG 18 differential and real-driver suites executed | [Default](evidence/pgwire-default.txt) · [Native](evidence/pgwire-native.txt) |
| Repeated PG 18 differential sweeps on clean checkout | 3 consecutive uncached native sweeps × (N07 + N08 + N09) = 9 differential runs, all passed | [Run log](evidence/pg18-diff-runs.txt) |
| N07 wire differential detail (staged release `hc_pgwire` vs `postgres:18`, libpq 18.7) | **`PG18_DIFF_OK strict_cases=73 expected_divergences=4`** (`failures=0`) | [Log](evidence/pg18-diff-detail.log) |
| N08 GUC & timeout differential detail | **`N08_DIFF_OK strict_cases=87 live_cases=1`** (`failures=0`) | [Log](evidence/n08-diff-detail.log) |
| N09 pool/reuse/lifecycle differential detail | **`POOL_DIFF_OK strict_cases=423`** (`failures=0`); concurrent 8×30 transactions committed **240 identical keys** on both (`fails=0` both; HC conflict-only retries on `40001`/`55P03`); 20 abrupt mid-tx disconnect cycles rolled back on both | [Log](evidence/pool-diff-detail.log) |
| Container cleanup verification | Zero leftover release differential containers (`leftover-containers.txt` empty) | [Leftover check](evidence/leftover-containers.txt) |
| Release binaries from clean checkout | `hc_pgwire`, `hc_server`, `hc_example` built with `--release --frozen`; SHA-256 and sizes match `manifest.json` | [Build log](evidence/release-build.txt) · [Binary hashes](evidence/binary-sha256.txt) |
| Cross-binary and driver smoke on staged release binaries | Embedded `hc_example` → `hc_pgwire` (`psql`) → `SIGTERM` exit 0 → embedded reopen → `hc_server` → page store `SIGKILL` recovery / identity refusal / reopen → Ruby `pg` identity checks | [Smoke log](evidence/release-smoke.txt) |
| QUICKSTART script blocks (pre-publish local replay) | All three shell blocks in one fresh session: exit 0, expected rows, clean stderr | [QUICKSTART local](evidence/quicstart-local.txt) |

The single skipped test in full workspace runs is the opt-in `HC_STUDIO_BROWSER` Chromium case. All 32 `pgwire` tests ran and passed with **0 skips**.

## What N09 changes (measured on PostgreSQL 18 via libpq)

- **Wire `Close` is idempotent.** `PQclosePrepared`/`PQclosePortal` on missing handles returns `CloseComplete` (`PGRES_COMMAND_OK`) on PostgreSQL, not `26000`/`34000`. Fixed `pg_on_close`; closing a statement still closes its bound portals. Old test expectation asserting `26000` on missing wire `Close` updated to PostgreSQL's verified behavior.
- **`DISCARD ALL` resets GUCs outside tx and uses `25001` inside tx.** PostgreSQL runs `RESET ALL` during `DISCARD ALL` (resetting `application_name` with `ParameterStatus`, `default_transaction_read_only`, `idle_in_transaction_session_timeout`); `0.0.5` only dropped statements/portals and failed `2D000` in tx. Fixed both; `DISCARD ALL` in a failed transaction remains `25P02`. Verified `RESET ALL` keeps prepared statements while `DISCARD ALL` drops them.
- **`DEALLOCATE ALL` tag is `"DEALLOCATE ALL"`** (named `DEALLOCATE` keeps `"DEALLOCATE"`). `DEALLOCATE` affects wire-protocol named statements on both servers.
- **Portal vs statement lifetime across transactions:** named portals are closed at explicit `COMMIT`/`ROLLBACK` (subsequent portal `Execute` → `34000`), while prepared statements survive `COMMIT`/`ROLLBACK` until `DEALLOCATE`, wire `Close` or `DISCARD ALL` (verified against PG 18).

## Operator / pool guidance (unchanged safety rules)

- **Never retry unknown commit outcomes (`40003`) without reconciling by reading first.** Only definite pre-commit conflict codes (`40001` serialization conflict, `55P03` writer busy) may be retried, after `ROLLBACK` or fresh connection, as our stress client does.
- Slot reclamation after abrupt TCP disconnect is asynchronous on the database-owner loop, so a pool immediately reconnecting into a full pool may see transient `53300`. Retry `53300` briefly with bounded backoff.
- Use `DISCARD ALL` between pooled tenants (or `RESET ALL` if prepared statements should stay); `DISCARD ALL` now leaves no GUC or `application_name` residue.

## Explicit boundaries and non-claims

- Differential coverage is **N07 73 strict wire scenarios + N08 87 GUC/timeout strict scenarios + N09 423 pool/lifecycle strict scenarios** on the supported SQL subset, with all expected divergences asserted explicitly (grammar `IS NOT DISTINCT FROM`, missing `pg_catalog`, `INTEGER` OID `20` vs `23`, redacted error `DETAIL`, non-serializable isolation levels). **Not general PostgreSQL equivalence.**
- No PgBouncer transaction-pool server-affinity simulation, no server-side prepared-plan cache, no SQL `PREPARE`/`EXECUTE` commands, no `pg_catalog` or ORM introspection, no `COPY`, no TLS or password auth on `hc_pgwire`.
- **`hc_pgwire` is IPv4 `127.0.0.1` trust only.** Never forward or expose its port. Close it (`SIGTERM`) before opening the same store embedded, in `hc_server` or in Studio; keep `.hcx` and `.hcx.head` together.
- **Version labels:** `ParameterStatus server_version` is `"16.0"` (protocol label); real identity is `hemocortex_engine` / `hemocortex_version` (`0.0.1`) and `--version` (`hemocortex.version()` = `0.0.1`, release manifest/tag version = `0.0.6`).
- **No 18-journey browser matrix replay, no second Linux distro replay, and no physical power-cut test for `0.0.6`.** Durability settings, SQLite default and R01/R04 adoption gates are unchanged.

## Build and verify from source

Requires Blood 0.0.30, `psql`, `cc` + `libpq-fe.h` (cached `postgres:18` Docker image and running Docker daemon for PG 18 differential suites to run without explicit skip; tests use `--pull=never` and skip explicitly if absent):

```sh
set -eu
base="$PWD"
git clone --branch v0.0.6 https://github.com/VampiricHQ/hemocortex.git src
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
