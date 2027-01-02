# Hemocortex 0.0.2 · Experimental preview

[Download](https://github.com/VampiricHQ/hemocortex/releases/tag/v0.0.2) · [Try with `psql`](QUICKSTART.md) · [Manifest](manifest.json) · [SHA-256](SHA256SUMS) · [pgwire guide](../../docs/pgwire.md) · [Support limits](../../spec/support.md)

This pre-release adds the opt-in [PostgreSQL v3 loopback adapter](../../roadmap/04-delivery.md#n05-serve-a-bounded-postgresql-v3-loopback-subset) (`hc_pgwire`) alongside the existing Hemocortex server (`hc_server`, protocol v1) and embedded example (`hc_example`). The main archive contains `bin/{hc_pgwire,hc_server,hc_example}`, `manifest.json`, `README.md` and `QUICKSTART.md`. The embedded library itself ships as Blood source in `engine/`.

## What passed

All source tests and release binaries below came from a clean detached checkout at source commit `2b19c7778ee68c59258c14c030d3a84bb337c8e8` (the merge commit of PR #5 on `main`), built with Blood 0.0.30 (`#b47e811c`).

| Test | Result | Evidence |
| --- | --- | --- |
| `blood check --frozen` / `blood lint --frozen` | Passed / **0 lint findings** | [Check](evidence/check.txt) · [Lint](evidence/lint.txt) |
| Full workspace, uncached (`BLOOD_NO_VERDICT_CACHE=1`), default engine (BIR VM) | **369 passed, 1 skipped, 0 failed** (370 picked, exit 0) | [Default](evidence/default.txt) |
| Full workspace, uncached (`BLOOD_NO_VERDICT_CACHE=1`), `--engine native` | **369 passed, 1 skipped, 0 failed** (370 picked, exit 0) | [Native](evidence/native.txt) |
| Focused `pgwire` suites, uncached, default and native | **21/21 passed** on each engine (exit 0) | [Default](evidence/pgwire-default.txt) · [Native](evidence/pgwire-native.txt) |
| Release binaries built from clean checkout | `hc_pgwire`, `hc_server`, `hc_example` built with `--release --frozen`; SHA-256s match `manifest.json` | [Build log](evidence/release-build.txt) · [Binary hashes](evidence/binary-sha256.txt) |
| Cross-binary release-binary smoke on staged binaries | Embedded `hc_example` → `hc_pgwire` (`psql` 18.7 default SSL `'N'`, `\bind` extended query, insert, rollback, `23505` redaction) → `SIGTERM` exit 0 → embedded reopen `likes=3 matches=1` → `hc_server` open/`SIGTERM` exit 0 → `hc_example` reopen; page store create → `SIGKILL` with open `psql` transaction → wrong identity exit 1 → `--pages` reopen with committed rows only | [Smoke log](evidence/release-smoke.txt) |
| Shutdown liveness and crash journeys | 20/20 consecutive native release process runs and 20/20 default/native managed shutdown runs with idle transactions, partial frames and pipelined bursts | [PR #5](https://github.com/VampiricHQ/hemocortex/pull/5) · [pgwire native log](evidence/pgwire-native.txt) |
| QUICKSTART script blocks (pre-publish local replay) | All three shell blocks run in one fresh session: exit 0, expected `likes`/`notes` rows, clean stderr | [QUICKSTART local](evidence/quicstart-local.txt) |

The single skipped test in both full runs is the opt-in Chromium suite (`Set HC_STUDIO_BROWSER=1 with chromium and chromedriver on PATH`), skipped by design when `HC_STUDIO_BROWSER` is unset.

### Failures found and fixed during qualification

Qualification did not pass cleanly on the first run. While running the release `psql` process journeys repeatedly before tagging:

1. An initial release-process assertion failed on a `psql` savepoint stdin script (the test script omitted semicolons; `psql` then sent `SAVEPOINT` as part of an unterminated query). Fixed in test input with explicit `;` separators.
2. Repeated runs exposed an **intermittent `SIGTERM` shutdown timeout** (`journal SIGTERM: expected clean exit code(0), got Option.None` after 5 s). Root cause: `pg_recv_reply` and `pg_send_all` ignored the server stop flag until their long deadlines (15 s startup reply, 600 s statement reply, 30 s write). When `SIGTERM` stopped the database-owner loop before dequeuing a worker's in-flight request, that worker stalled awaiting a reply.
3. Fixed on branch `fix/pgwire-shutdown-drain` (PR #5) by polling `stop` on every 2 ms reply slice and inside `pg_send_all`, adding a managed shutdown regression test with idle transactions, partial frames and pipelined write bursts, and making release process tests hold open `BEGIN` transactions during `SIGTERM` on both store backends. After the fix: 20/20 consecutive native release process runs passed, and both uncached full suites above passed.

The test failure history of the first feature run also included test-only compile and grammar iterations (Blood `try`/`?` propagation, `\n` vs `;\n` in `psql` stdin); no engine assertion was weakened and durability settings were never changed.

## Which sources and host ran

See [host.txt](evidence/host.txt):

- Source: `2b19c7778ee68c59258c14c030d3a84bb337c8e8` on `main` (clean detached worktree, `modified_files=0`).
- Toolchain: `blood 0.0.30 (#b47e811c, store vintage #0a10e4f8)` (pinned in `workspace.blood`).
- Host: Linux x86_64 (`7.3.8-4-omarchy`), glibc 2.44, Btrfs root filesystem (`/var/tmp`), `psql (PostgreSQL) 18.7` from `/usr/bin/psql` (libpq). ELF notes for `hc_pgwire`: `x86-64-baseline` ISA needed, Linux ABI 4.4.0; required glibc symbol versions span up to `GLIBC_2.34`. No PostgreSQL server was installed or run.
- One shared development machine ran other agent workloads concurrently during some earlier feature test runs. All release binaries in this archive were built in a separate clean worktree at the exact source commit above.

## What this release does NOT establish

- **Engine version string is still `0.0.1`.** `engine/lib.blood` `hemocortex.version()` remains `"0.0.1"`, so `hc_pgwire --version` prints `hemocortex 0.0.1`, `hc_pgwire --version --json` reports `"engine":"0.0.1"`, and PostgreSQL `ParameterStatus server_version` is `"0.0.1"`. The release tag and `manifest.json.version` identify release `0.0.2`. Clients must not read `server_version` as a PostgreSQL major version.
- **No app browser matrix replay for `0.0.2`.** The 18 Playwright/Chromium journeys across Nightwire, Coven and Fangmates (and Docker-backed SQLite/PostgreSQL/MySQL/MongoDB matrices) were **not** rerun for `0.0.2`. Their published evidence remains in [0.0.1](../0.0.1/) and the linked development runs in `ROADMAP.md`. The single browser test skipped in the workspace suites above is unrelated to passing those 18 journeys here.
- **No PostgreSQL server differential run (P05).** `psql` 18.7 is the only PostgreSQL binary present on the host. `hc_pgwire` is qualified against `psql` on loopback, not proven equivalent to a PostgreSQL server.
- **Loopback trust only.** No TLS, no SCRAM/password authentication, no `pg_hba.conf`, no non-loopback binding. Never port-forward or proxy `hc_pgwire` to untrusted networks. No `COPY`, no replication connections, no `pg_catalog` / general ORM introspection.
- **No second Linux environment or physical power-loss test.** Unlike `0.0.1`, this pre-release did not run a separate Ubuntu container replay or power-cut test. It ran on Linux x86-64, glibc 2.44, Btrfs with simulated/process `SIGKILL` crashes and the workspace's simulated storage cuts.
- **Still opt-in.** SQLite remains Vampiric's default. R01 support boundaries and R04 adoption gates are unchanged. Durability settings (journal v2 three-sync rename protocol for new journals; existing v1 three-sync protocol) are unchanged.
- **Exclusive store ownership.** Close `hc_pgwire` (`SIGTERM` / Ctrl+C, exit 0) before opening the same journal or page directory with embedded `hemocortex.Open`/`Paged`, `hc_server`, or Studio. Keep a journal file and its `.hcx.head` directory together.

## Build and verify from source

Use Blood 0.0.30 on Linux x86-64. From an empty working directory with Git and `psql` installed:

```sh
set -eu
base="$PWD"
git clone --branch v0.0.2 https://github.com/VampiricHQ/hemocortex.git src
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

Source builds of the embedded engine are deterministic in logical behavior; binary hashes can differ across build paths or toolchain store states (as in `0.0.1`). Use `manifest.json` and `SHA256SUMS` to validate the downloaded binaries and `QUICKSTART.md` for behavioral replay.
