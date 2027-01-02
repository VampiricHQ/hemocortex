# Hemocortex 0.0.4 · Experimental preview

[Download](https://github.com/VampiricHQ/hemocortex/releases/tag/v0.0.4) · [Try with `psql`](QUICKSTART.md) · [Manifest](manifest.json) · [SHA-256](SHA256SUMS) · [pgwire guide](https://github.com/VampiricHQ/hemocortex/blob/v0.0.4/docs/pgwire.md) · [Support limits](https://github.com/VampiricHQ/hemocortex/blob/v0.0.4/spec/support.md)

This experimental pre-release adds **N07** (differential wire-protocol conformance against real PostgreSQL 18 and the crash, recovery and notice fixes it uncovered) on top of `0.0.3`. Archive `hemocortex-0.0.4-linux-x86_64.tar.gz` contains `bin/{hc_pgwire,hc_server,hc_example}`, `manifest.json`, `README.md` and `QUICKSTART.md`.

## What passed

All evidence below was produced from a **clean detached checkout** at source commit `cf8280ce959686874ce98db1575d35cc8303baf3` (merge commit of PR #9 on `main`, `modified_files=0`), with Blood 0.0.30 (`#b47e811c`).

| Test | Result | Evidence |
| --- | --- | --- |
| `blood check --frozen` / `blood lint --frozen` | Passed / **0 lint findings** | [Check](evidence/check.txt) · [Lint](evidence/lint.txt) |
| Full workspace, uncached (`BLOOD_NO_VERDICT_CACHE=1`), default engine (BIR VM) | **375 passed, 1 skipped, 0 failed** (376 picked, exit 0) | [Default](evidence/default.txt) |
| Full workspace, uncached (`BLOOD_NO_VERDICT_CACHE=1`), `--engine native` | **375 passed, 1 skipped, 0 failed** (376 picked, exit 0) | [Native](evidence/native.txt) |
| Focused `pgwire` suites, uncached, default and native | **27/27 passed, 0 skipped** on each engine — includes PostgreSQL 18 differential, C libpq, Ruby `pg` and Bun.SQL driver tests all executing | [Default](evidence/pgwire-default.txt) · [Native](evidence/pgwire-native.txt) |
| PostgreSQL 18 differential runs on clean checkout | 3 consecutive uncached native Blood runs all passed (`passed=1 failed=0 skipped=0`), plus a staged release binary run | [Run log](evidence/pg18-diff-runs.txt) |
| Differential detail (`postgres:18` server vs staged release `hc_pgwire` over libpq 18.7) | **`PG18_DIFF_OK strict_cases=73 expected_divergences=4 failures=0`** — 73 strict wire cases match PostgreSQL 18 (`server_version_num` `180006`, PostgreSQL 18.6) field-for-field; 4 expected divergences explicitly asserted | [Per-case log](evidence/pg18-diff-detail.log) |
| Container cleanup verification | Zero leftover containers with labels `hc.owner=pg18-diff-n07` or `hc.owner=pg18-diff-n07-release` after all runs (empty output captured) | [Leftover check](evidence/leftover-containers.txt) |
| Release binaries from clean checkout | `hc_pgwire`, `hc_server`, `hc_example` built with `--release --frozen`; SHA-256 and sizes match `manifest.json` | [Build log](evidence/release-build.txt) · [Binary hashes](evidence/binary-sha256.txt) |
| Cross-binary and driver smoke on staged release binaries | Embedded `hc_example` → `hc_pgwire` (`psql` 18.7, `\bind`, insert, rollback, `23505` redaction) → `SIGTERM` exit 0 → embedded reopen `likes=3 matches=1` → `hc_server` → page store create, `SIGKILL` recovery, wrong identity exit 1, `--pages` reopen → Ruby `pg` verifying `server_version=160000` and `hemocortex_version=0.0.1` | [Smoke log](evidence/release-smoke.txt) |
| QUICKSTART script blocks (pre-publish local replay) | All three shell blocks in one fresh session: exit 0, expected rows, clean stderr | [QUICKSTART local](evidence/quicstart-local.txt) |

The one skipped test in full runs is `hc_studio.Studio browser creates a table, inserts and edits a row and reads it after restart` (`Set HC_STUDIO_BROWSER=1` opt-in browser case). All `pgwire` suites — including the PostgreSQL 18 differential test — ran and passed with **0 skips**.

## Real bugs found and fixed in `0.0.4` (N07)

Differential testing against real PostgreSQL 18 and adversarial extended-protocol cases found real bugs in `0.0.3`:

1. **Server-wide crash (exit code `101`) on extended-protocol `Execute` of control statements.** Executing `COMMIT`, `ROLLBACK`, `DISCARD ALL` or `DEALLOCATE` through extended `Parse`/`Bind`/`Execute` could truncate or remove entries from `s.portals` inside `pg_run_control` while `pg_on_execute` then wrote `s.portals[pi].tag` / `s.portals[pi].done` — causing `blood trap: bounds_check ... index 0 out of bounds for len 0` and killing the entire `hc_pgwire` server (dropping all connected clients). Reproduced directly on `0.0.3` release binary. Fixed in `pgwire/session.blood` (portal marked before dispatch; `s.portals` never indexed after `pg_run_control`) and regression-tested.
2. **Extended-protocol recovery from failed transactions was rejected with `25P02`.** `Parse`/`Bind` rejected `ROLLBACK`, `COMMIT` and `ROLLBACK TO SAVEPOINT` in failed explicit transactions (and `Execute` called `pg_ensure_writable` first). Verified real PostgreSQL 18 allows these through `PQexecParams` (`ROLLBACK` → `IDLE`, `COMMIT` → `ROLLBACK` tag `IDLE`, `ROLLBACK TO SAVEPOINT` → `INTRANS`, with ordinary `SELECT` still `25P02`) and implemented matching shared rules in `pg_run_control` and `Parse`/`Bind`.
3. **Idle `ROLLBACK` omitted PostgreSQL's `25P01` `NoticeResponse` warning.** Fixed in `pg_run_control`; verified via libpq `PQsetNoticeReceiver` that notice counts, SQLSTATEs and messages now match PostgreSQL (`25P01` on idle `COMMIT`/`ROLLBACK`, `25001` on nested `BEGIN`).
4. Test-harness mistakes during probe development (all fixed before commit; none were engine changes): Python `run()` helper initially omitted `env=`, C differential `Trace` structs were too large for stack (~12.5 MB each), C probe printed raw binary result bytes into text stdout, and an early probe leaked one disposable container when shadowing its helper function — that owned container was removed immediately and container cleanup is now explicitly verified after every run.

## Explicitly asserted differences vs PostgreSQL 18 (4 divergence checks in differential test)

- `IS NOT DISTINCT FROM`: succeeds on PostgreSQL 18; returns `42601` syntax error on `hc_pgwire` (outside Hemocortex SQL subset).
- `SELECT COUNT(*) FROM pg_catalog.pg_class`: succeeds on PostgreSQL; fails on `hc_pgwire` (`pg_catalog` not implemented — `PG::BasicTypeMap*` and Rails introspection remain unsupported).
- `INTEGER` column `RowDescription` OID: PostgreSQL reports `23` (`int4`); `hc_pgwire` reports `20` (`int8`) because Hemocortex `INTEGER` is 64-bit (`BIGINT` on PG matches `20`).
- Unique-violation `DETAIL`: PostgreSQL includes `Key (id)=(...) already exists.` with values; `hc_pgwire` deliberately omits value `DETAIL` and never echoes SQL literals or parameter values (`23505` SQLSTATE still matches).

## What this release does NOT establish (unchanged boundaries)

- **`hc_pgwire` is loopback trust only**: IPv4 `127.0.0.1`, no TLS (SSLRequest/GSSENCRequest get `'N'`), no password auth. Never forward or expose its port. Close `hc_pgwire` (`SIGTERM`) before opening the same store embedded, in `hc_server` or in Studio; keep a journal file and its `.hcx.head` directory together.
- **Version labels:** `ParameterStatus server_version` is `"16.0"` (protocol label, `PQserverVersion` 160000); actual engine identity is `hemocortex_engine` (`hemocortex`), `hemocortex_version` (`0.0.1`), `hc_pgwire --version` and `READY` (`hemocortex.version()` = `0.0.1` while release manifest/tag version is `0.0.4`).
- **Scope of differential match:** 73 wire scenarios on the supported SQL subset via libpq 18.7 — **not** general PostgreSQL grammar, catalog or driver equivalence. Node `pg` npm untested (`Bun.SQL` tested); no `COPY`, no replication protocol, no TLS/passwords.
- **No 18-journey browser matrix replay, no second Linux distro container replay, and no physical power-cut test for `0.0.4`.** Those results remain in `0.0.1` and `ROADMAP.md` links. The single Chromium browser test in workspace suites was skipped because `HC_STUDIO_BROWSER` is unset.
- **Still opt-in:** SQLite remains Vampiric's default. Durability settings, journal formats and R01/R04 adoption gates are unchanged.

## Build and verify from source (includes differential test when Docker + `postgres:18` present)

Use Blood 0.0.30 on Linux x86-64 with `psql`, `cc` and `libpq-fe.h`; `postgres:18` Docker image is required locally for N07 differential test to run without skipping (it uses `--pull=never` and skips explicitly if the image or daemon is absent).

```sh
set -eu
base="$PWD"
git clone --branch v0.0.4 https://github.com/VampiricHQ/hemocortex.git src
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
