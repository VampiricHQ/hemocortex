# Hemocortex 0.0.5 · Experimental preview

[Download](https://github.com/VampiricHQ/hemocortex/releases/tag/v0.0.5) · [Try with `psql`](QUICKSTART.md) · [Manifest](manifest.json) · [SHA-256](SHA256SUMS) · [pgwire guide](https://github.com/VampiricHQ/hemocortex/blob/v0.0.5/docs/pgwire.md) · [Support limits](https://github.com/VampiricHQ/hemocortex/blob/v0.0.5/spec/support.md)

This experimental pre-release adds **N08** (session GUCs `default_transaction_read_only` and `idle_in_transaction_session_timeout`, `SET TRANSACTION` and `SET SESSION CHARACTERISTICS AS TRANSACTION`, bounded `SHOW` of session GUCs, savepoints in read-only transactions, and live idle-in-transaction timeout termination) on top of `0.0.4`. Archive `hemocortex-0.0.5-linux-x86_64.tar.gz` contains `bin/{hc_pgwire,hc_server,hc_example}`, `manifest.json`, `README.md` and `QUICKSTART.md`.

## What passed

All evidence below came from a **clean detached checkout** at source commit `0c1a5476616bddfd7d01a43a81529c9de08263d8` (merge commit of PR #11 on `main`, `modified_files=0`), built with Blood 0.0.30 (`#b47e811c`).

| Test | Result | Evidence |
| --- | --- | --- |
| `blood check --frozen` / `blood lint --frozen` | Passed / **0 lint findings** | [Check](evidence/check.txt) · [Lint](evidence/lint.txt) |
| Full workspace, uncached (`BLOOD_NO_VERDICT_CACHE=1`), default engine (BIR VM) | **377 passed, 1 skipped, 0 failed** (378 picked, exit 0) | [Default](evidence/default.txt) |
| Full workspace, uncached (`BLOOD_NO_VERDICT_CACHE=1`), `--engine native` | **377 passed, 1 skipped, 0 failed** (378 picked, exit 0) | [Native](evidence/native.txt) |
| Focused `pgwire` suites, uncached, default and native | **29/29 passed, 0 skipped** on each engine — all differential and real-driver suites executed | [Default](evidence/pgwire-default.txt) · [Native](evidence/pgwire-native.txt) |
| Repeated differential runs on clean checkout | 3 consecutive uncached native runs each for N07 and N08 differential suites — all passed (`passed=1 failed=0 skipped=0`) | [Run log](evidence/pg18-diff-runs.txt) |
| N07 wire differential detail (staged release `hc_pgwire` vs `postgres:18` container, libpq 18.7) | **`PG18_DIFF_OK strict_cases=73 expected_divergences=4`** (`failures=0`) | [Per-case log](evidence/pg18-diff-detail.log) |
| N08 GUC & timeout differential detail (staged release `hc_pgwire` vs `postgres:18` container, libpq 18.7) | **`N08_DIFF_OK strict_cases=87 live_cases=1`** (`failures=0`) — includes live `300 ms` idle-in-transaction timeout firing `FATAL` `25P03` with identical message and rollback on both servers | [Per-case log](evidence/n08-diff-detail.log) |
| Container cleanup verification | Zero leftover containers with release differential labels (`leftover-containers.txt` empty) | [Leftover check](evidence/leftover-containers.txt) |
| Release binaries from clean checkout | `hc_pgwire`, `hc_server`, `hc_example` built with `--release --frozen`; SHA-256 and sizes match `manifest.json` | [Build log](evidence/release-build.txt) · [Binary hashes](evidence/binary-sha256.txt) |
| Cross-binary and driver smoke on staged release binaries | Embedded `hc_example` → `hc_pgwire` (`psql` 18.7) → `SIGTERM` exit 0 → embedded reopen `likes=3 matches=1` → `hc_server` → page store `SIGKILL` recovery / identity refusal / reopen → Ruby `pg` identity checks | [Smoke log](evidence/release-smoke.txt) |
| QUICKSTART script blocks (pre-publish local replay) | All three shell blocks in one fresh session: exit 0, expected rows, clean stderr | [QUICKSTART local](evidence/quicstart-local.txt) |

The single skipped test in full workspace runs is the opt-in `HC_STUDIO_BROWSER` Chromium case. Every `pgwire` test (29/29) ran with **0 skips**.

## What N08 adds (and how PG 18 shaped it)

All GUC and transaction-characteristic rules were measured first on real PostgreSQL 18 (`postgres:18` image, `server_version_num` 180006):

- **`default_transaction_read_only`**: `SET`/`RESET`/`RESET ALL`, GUC booleans, `22023` on invalid values (`'maybe'`). Bare `BEGIN` inherits it; `BEGIN READ WRITE` overrides it.
- **`idle_in_transaction_session_timeout`**: range `0`–`2147483647` ms (default `0` disabled), `ms`/`s` suffix accepted, `22023` on negative (`-5`), non-numeric (`'abc'`) and overflow (`2147483648`) values. `SHOW` formats like PostgreSQL (`0`, `250ms`, `1s`, `1min`). Fires `FATAL` `25P03` `"terminating connection due to idle-in-transaction timeout"` and closes socket after rolling back open explicit transaction — byte-identical to the PostgreSQL wire frame captured from real PG 18. Connection-level `ServerConfig.idle_timeout_ms` (default 60,000 ms) also still applies to idle sockets independently.
- **`SET TRANSACTION` / `SET SESSION CHARACTERISTICS AS TRANSACTION`**: only `SERIALIZABLE` isolation (others `0A000`); outside-tx `SET TRANSACTION` is a no-op with `SET` tag and `25P01` warning notice (does not change next transaction); inside tx switches `READ ONLY`/`READ WRITE` dynamically (enforced via adapter `25006` over `.Deferred` engine snapshot handle).
- **Savepoints in read-only transactions**: our initial assumption that PostgreSQL forbade `SAVEPOINT` in read-only transactions was **wrong** — differential testing proved PostgreSQL 18 allows `SAVEPOINT` inside `BEGIN READ ONLY`. Implementation now allows savepoints in read-only transactions (writes inside them still fail `25006` and `ROLLBACK TO SAVEPOINT` recovers while keeping read-only mode on).
- **Extended recovery and control-portal crash fixes from N07 (`0.0.4`)** remain covered by regression tests and N07 differential runs in this release's evidence.

## Explicit boundaries and non-claims

- **Differential scope:** N07 has 73 strict matches and 4 asserted divergences (`IS NOT DISTINCT FROM` `42601`, missing `pg_catalog`, `INTEGER` OID `20` vs `23`, redacted error `DETAIL`). N08 has 87 strict matches and 1 explicitly asserted isolation-level divergence (`SET TRANSACTION ISOLATION LEVEL READ COMMITTED` returns `0A000` on `hc_pgwire`, succeeds on PostgreSQL). This is **not** general PostgreSQL equivalence.
- **Bounded GUC/`SHOW` subset:** `SET LOCAL`, `SET ROLE`, non-serializable isolation levels, and most PostgreSQL GUCs / `SHOW` names (`SHOW server_version`, `SHOW TimeZone`, etc.) are unsupported (`0A000`/`42704`/`42601`). `pg_catalog` is not implemented (`PG::BasicTypeMap*` and Rails introspection unsupported).
- **Loopback trust only:** IPv4 `127.0.0.1`, no TLS, no password auth on `hc_pgwire`. Never forward or expose its port. Close it (`SIGTERM`, exit 0) before opening the same store embedded, in `hc_server` or in Studio. Keep `.hcx` and `.hcx.head` together.
- **Version labels:** `ParameterStatus server_version` is `"16.0"` (protocol label); real engine identity is `hemocortex_engine` (`hemocortex`), `hemocortex_version` (`0.0.1`), `hc_pgwire --version` and `READY` (`hemocortex.version()` = `0.0.1`, release tag/manifest `version` = `0.0.5`).
- **No 18-journey browser matrix replay, no second Linux distro replay, and no physical power-cut test for `0.0.5`.** Reference PostgreSQL durability settings were verified `on` and Hemocortex durability settings were unchanged. SQLite remains Vampiric's default; R01/R04 adoption gates unchanged.

## Build and verify from source

Use Blood 0.0.30 on Linux x86-64 with `psql`, `cc` and `libpq-fe.h` (cached `postgres:18` Docker image + running Docker daemon for differential suites to run without explicit skip; tests use `--pull=never` and skip explicitly if absent):

```sh
set -eu
base="$PWD"
git clone --branch v0.0.5 https://github.com/VampiricHQ/hemocortex.git src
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
