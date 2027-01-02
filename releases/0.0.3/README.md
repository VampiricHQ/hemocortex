# Hemocortex 0.0.3 · Experimental preview

[Download](https://github.com/VampiricHQ/hemocortex/releases/tag/v0.0.3) · [Try with `psql`](QUICKSTART.md) · [Manifest](manifest.json) · [SHA-256](SHA256SUMS) · [pgwire guide](../../docs/pgwire.md) · [Support limits](../../spec/support.md)

This experimental pre-release adds **N06** (cancellation hardening, consistent parameter/result OIDs and multi-driver qualification) to `hc_pgwire` on top of the `0.0.2` PostgreSQL v3 loopback adapter ([N05](https://github.com/VampiricHQ/hemocortex/blob/v0.0.3/roadmap/04-delivery.md#n05-serve-a-bounded-postgresql-v3-loopback-subset)). The archive `hemocortex-0.0.3-linux-x86_64.tar.gz` contains `bin/{hc_pgwire,hc_server,hc_example}`, `manifest.json`, `README.md` and `QUICKSTART.md`. It has no `app-checks` archive (same scope as `0.0.2`).

## What passed

All evidence below was produced from a **clean detached checkout** at source commit `2988bff84292475ff7c89832c7883f6903273e52` (merge commit of PR #7 on `main`, `modified_files=0`), with Blood 0.0.30 (`#b47e811c`) and `TMPDIR` on Btrfs.

| Test | Result | Evidence |
| --- | --- | --- |
| `blood check --frozen` / `blood lint --frozen` | Passed / **0 lint findings** | [Check](evidence/check.txt) · [Lint](evidence/lint.txt) |
| Full workspace, uncached (`BLOOD_NO_VERDICT_CACHE=1`), default engine (BIR VM) | **373 passed, 1 skipped, 0 failed** (374 picked, exit 0) | [Default](evidence/default.txt) |
| Full workspace, uncached (`BLOOD_NO_VERDICT_CACHE=1`), `--engine native` | **373 passed, 1 skipped, 0 failed** (374 picked, exit 0) | [Native](evidence/native.txt) |
| Focused `pgwire` suites, uncached, default and native | **25/25 passed, 0 skipped** on each engine — all three real-driver process suites executed | [Default](evidence/pgwire-default.txt) · [Native](evidence/pgwire-native.txt) |
| Driver + cancel suites, uncached native, 5 consecutive runs on clean checkout | **5/5 runs** passed all 5 suites (`passed=5 failed=0 skipped=0` each) | [Stress log](evidence/driver-stress.txt) |
| Release binaries from clean checkout | `hc_pgwire`, `hc_server`, `hc_example` built with `--release --frozen`; SHA-256 and sizes match `manifest.json` | [Build log](evidence/release-build.txt) · [Binary hashes](evidence/binary-sha256.txt) |
| Cross-binary and driver smoke on staged release binaries | Embedded `hc_example` → `hc_pgwire` (`psql` 18.7 default SSL `'N'`, `\bind`, insert, rollback, `23505` redaction) → `SIGTERM` exit 0 → embedded reopen `likes=3 matches=1` → `hc_server` open/close → page store create, `SIGKILL` with open `psql` transaction, wrong identity exit 1, `--pages` reopen → Ruby `pg` checks `server_version=160000` and `hemocortex_version=0.0.1` | [Smoke log](evidence/release-smoke.txt) |
| QUICKSTART script blocks (pre-publish local replay) | All three shell blocks in one fresh session: exit 0, expected rows, clean stderr | [QUICKSTART local](evidence/quicstart-local.txt) |

The one skipped test in full runs is `hc_studio.Studio browser creates a table, inserts and edits a row and reads it after restart` (`Set HC_STUDIO_BROWSER=1 with chromium and chromedriver on PATH`), skipped because `HC_STUDIO_BROWSER` is unset. By contrast, all three `pgwire` external-driver suites (compiled C libpq, Ruby `pg` and Bun.SQL) **ran and passed** (0 skips in the `pgwire` suites).

### Real drivers that ran against `hc_pgwire`

- **`psql` 18.7** (system libpq 18.7, `PQlibVersion` 180007).
- **Compiled C libpq client** (`pgwire/fixtures/libpq_driver.c` with `libpq-fe.h`, `cc` GCC 16.2.1, `-lpq`, system libpq 18.7): `PQexecParams` binary results byte-checked, `PQdescribePrepared` parameter/row OIDs, SQLSTATE `23505`/`25P02`, `PQtransactionStatus`, savepoints, live `PQgetCancel`/`PQcancel` (`57014`) and idle `PQcancel` safety.
- **Ruby `pg` 1.7.1** (precompiled gem bundling **libpq 19.0**, `PG.library_version == 190000`): `exec`/`exec_params`/`prepare`/`exec_prepared`, bytea OIDs, `transaction` block, `PG::UniqueViolation` savepoint recovery, `COMMIT` on failed transaction returning `ROLLBACK`, live `c.cancel` during `async_exec` and `async_exec_params` (`PG::QueryCanceled` / `57014`), and idle `c.cancel` safety.
- **Bun 1.5.0 `Bun.SQL`** (non-libpq PostgreSQL wire client): template parameters, `sql.begin` commit and rollback-on-throw, `error.errno == "23505"` and typed results.

### Failures found during N06 qualification (and fixed before tagging)

Testing real drivers found genuine protocol bugs that `psql`-only tests had missed:

1. **Idle `CancelRequest` cancelled the next innocent query.** Both libpq `PQcancel` and Ruby `pg` `c.cancel` reproduced it deterministically: an idle cancel (when the session had no running query) caused the next simple `SELECT COUNT(*)` to fail with `57014` (`PG::QueryCanceled`). Root cause: N05 only absorbed idle cancels on non-`Q` tags, and a session test had codified the wrong assumption that an idle cancel should cancel the next statement. Fixed with a `QUEUED`+`EXEC` two-bit CAS state word and atomic `cancel_applied` consumption; regression tests cover both simple and extended queries. (During qualification a TCP test also confirmed PostgreSQL's documented `PQcancel` race allowance when a cancel overtakes socket handoff before server dequeue.)
2. **`ParameterDescription` disagreed with `Bind` decoding.** `Describe('S')` reported `TEXT` (`25`) for `Parse` OID `0` while `Bind` decoded context-inferred integers as `INT8` (`20`) or bytea as `BYTEA` (`17`). Now both share one `pg_effective_param_oids` resolver. One existing test expectation was updated from the old mismatched `[TEXT, TEXT]` to the correct `[INT8, TEXT]`; tests were strengthened with binary binds built strictly from `ParameterDescription`.
3. **Empty results and NULL-only columns reported `TEXT` OIDs.** Now non-null consistent types win and zero-row/all-NULL columns use uniform catalog column types from fresh `SHOW COLUMNS`, so `BYTEA` empty/NULL-only columns report `17` (`BYTEA`).
4. **Smoke script harness mistake (not server code):** an ad-hoc cross-driver smoke script omitted `env=` when calling `subprocess.run` for Ruby, so `ENV['PGPORT']` was unset and libpq defaulted to port `5432`, where an already-running local PostgreSQL service rejected `role "u1"` (`ConnectionBad`). No data was read or written on that service. Fixed by passing the disposable server's port explicitly; smoke then passed cleanly.
5. Minor doc/table wording cleanup (verified bool text/binary acceptance text in `docs/pgwire.md` corrected to `t/true/1` and `f/false/0` and binary byte `0`/`1` only).

## Which sources and host ran

See [host.txt](evidence/host.txt):

- Source: `2988bff84292475ff7c89832c7883f6903273e52` (clean detached worktree, `modified_files=0`). Release packaging and documentation links are added on top in `releases/0.0.3/`.
- Toolchain: `blood 0.0.30 (#b47e811c, store vintage #0a10e4f8)`; GCC 16.2.1 for C driver fixture; Ruby `pg` 1.7.1; Bun 1.5.0; `psql` 18.7.
- Host: Linux x86_64 (`7.3.8-4-omarchy`), glibc 2.44, Btrfs filesystem. `hc_pgwire` ELF properties: `x86-64-baseline` ISA needed (no x86-64-v3 CPU requirement), Linux ABI 4.4.0; maximum required `GLIBC_` symbol version is `GLIBC_2.34`.

## What this release does NOT establish

- **`server_version` changed meaning vs `0.0.2`:** in `0.0.2`, `server_version` ParameterStatus was `"0.0.1"`. In `0.0.3` it is `"16.0"` so libpq feature gates (`PQserverVersion`) behave sensibly. Real engine identity is reported in `hemocortex_engine` (`hemocortex`), `hemocortex_version` (`0.0.1`), `hc_pgwire --version` and `READY`. The engine's internal `hemocortex.version()` string is still `"0.0.1"` while release manifest/tag version is `"0.0.3"`.
- **No PostgreSQL server differential run:** tests talk only to disposable `hc_pgwire` instances on ephemeral loopback ports and do not compare results side-by-side with a PostgreSQL server instance. Other PostgreSQL services existed on this machine (loopback ports 5432 and 54321–54327) and were left untouched.
- **No `pg_catalog` or ORM introspection:** Ruby `PG::BasicTypeMapForResults`/`PG::BasicTypeMapForQueries` and Rails ActiveRecord PostgreSQL adapter query `pg_catalog.pg_type` / catalog tables and fail cleanly (`42703` `PG::UndefinedColumn`). Raw `PG.connect`/`exec`/`exec_params`/`prepare` work; `node-postgres` (`pg` npm) was not installed on this host and is not claimed as tested. Node/Bun test used Bun's built-in `Bun.SQL` only.
- **No `COPY`**, no replication protocol, no TLS/password auth (`127.0.0.1` trust only — never forward or expose the port).
- **No 18-journey browser matrix replay, no second Linux container replay and no physical power-cut test for `0.0.3`.** Those published results remain in `0.0.1` and `ROADMAP.md` links.
- **Still opt-in.** SQLite remains Vampiric's default; durability settings, journal format rules and R01/R04 adoption gates are unchanged. Close `hc_pgwire` cleanly (`SIGTERM`) before opening the same store embedded, in `hc_server` or in Studio; keep a journal file and its `.hcx.head` directory together.

## Build and verify from source

```sh
set -eu
base="$PWD"
git clone --branch v0.0.3 https://github.com/VampiricHQ/hemocortex.git src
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

The `pgwire` driver suites require `cc` + `libpq-fe.h`, Ruby `pg` and Bun respectively to run; on hosts missing one they report an explicit test skip (never a silent pass).
