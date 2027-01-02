# Changelog

## Unreleased

## 0.0.7 · January 2, 2027 · Experimental

[Download the preview](https://github.com/VampiricHQ/hemocortex/releases/tag/v0.0.7) · [Reproduce it](releases/0.0.7/) · [Tested support and limits](spec/support.md)

- Implement PostgreSQL 18 transactional GUC semantics in `hc_pgwire` (card N10): `SET`/`RESET` inside transactions roll back on `ROLLBACK`, failed-`COMMIT` rollback, multi-statement and pipeline implicit rollback at `Sync`, and persist on `COMMIT` unless overridden by `SET LOCAL`; `SET LOCAL` reverts on `COMMIT` to the most recent plain `SET` value in the transaction; savepoints snapshot and restore GUC state and local flags; `application_name` reversion emits `ParameterStatus`. Match PostgreSQL 18 in rejecting `SHOW` GUC with `25P02` in failed transactions and reverting GUCs immediately when a transaction enters failed state.
- Support `SET LOCAL` for session GUCs inside explicit transactions (`25P01` warning no-op outside explicit transaction blocks) and run extended `SET`/`RESET` inside implicit pipeline transactions so pipeline rollback also reverts them.
- Qualify three additional client stacks on `hc_pgwire` offline from local caches (no network or installs): `node-postgres` `pg` 8.23.1 (`Pool`, named statement cache) on Node 26, `postgres.js` 4.4.0 (`fetch_types: false`, `prepare` true and false) on Node 26, and `psycopg` 3.3.11 (`binary` backend) on Python 3.12. `pgwire` now tests 7 client stacks and passes 37/37 with 0 skips on the qualification host; uncached full suites pass 385/386 on both engines.

## 0.0.6 · January 2, 2027 · Experimental

[Download the preview](https://github.com/VampiricHQ/hemocortex/releases/tag/v0.0.6) · [Reproduce it](releases/0.0.6/) · [Tested support and limits](spec/support.md)

- Align `hc_pgwire` connection-pooling and protocol handle lifecycle behavior with PostgreSQL 18 (card N09, verified via libpq differential tests): wire `Close` of a missing statement or portal is now an idempotent `CloseComplete` (closing a statement still closes its portals); `DISCARD ALL` outside a transaction now resets session GUCs (`application_name` `ParameterStatus`, `default_transaction_read_only`, `idle_in_transaction_session_timeout`) as well as dropping statements and portals; `DISCARD ALL` inside a non-failed transaction block now returns SQLSTATE `25001` instead of `2D000` (`25P02` in failed transactions unchanged); `DEALLOCATE ALL` now completes with tag `DEALLOCATE ALL` (named `DEALLOCATE` keeps tag `DEALLOCATE`) and `DEALLOCATE ""` never touches the unnamed statement.
- Add N09 pooling stress and differential tests: 40 pooled tenant-reuse cycles with `DISCARD ALL`/`RESET ALL` (`RESET ALL` keeps prepared statements while `DISCARD ALL` drops them, as on PostgreSQL), named portal invalidation across commit/rollback with statement survival, TCP slot saturation/churn (`max_clients=4`, `53300` rejection, abrupt open-tx disconnect reclamation and rollback), 8×30 concurrent committed pool transactions per server (240 matching committed keys on both), and 20 abrupt mid-transaction `PQfinish` disconnect rollback cycles. `pgwire` 32/32 on both engines; uncached workspace suites 380/381 on both engines.

## 0.0.5 · January 2, 2027 · Experimental

[Download the preview](https://github.com/VampiricHQ/hemocortex/releases/tag/v0.0.5) · [Reproduce it](releases/0.0.5/) · [Tested support and limits](spec/support.md)

- Add session transaction GUC and `SET`/`SHOW` support to `hc_pgwire` (card N08): `default_transaction_read_only` and `idle_in_transaction_session_timeout` `SET`/`RESET`/`RESET ALL` (with PostgreSQL `22023` errors on invalid values and unit formatting in `SHOW`), `SET TRANSACTION` / `SET SESSION CHARACTERISTICS AS TRANSACTION` matching PostgreSQL 18 semantics, and bounded `SHOW` for six session GUCs in simple and extended protocol. Savepoints are now allowed in read-only transactions as PostgreSQL 18 does (writes still fail `25006`, and `ROLLBACK TO SAVEPOINT` recovers).
- Implement `idle_in_transaction_session_timeout` enforcement on the database-owner task: idle open explicit transactions exceeding the configured timeout are rolled back on the database-owner task and closed by their socket worker with PostgreSQL's exact `FATAL` `25P03` `"terminating connection due to idle-in-transaction timeout"` message (`0` disables).
- Add differential verification against disposable PostgreSQL 18 (`libpq_n08_diff.c`): **87 strict cases and live timeout firing with 0 failures**, plus 1 asserted isolation-level divergence (`0A000` for `READ COMMITTED`). `pgwire` 29/29 on both engines with 0 skips; workspace suites 377/378 on both engines.

## 0.0.4 · January 2, 2027 · Experimental

[Download the preview](https://github.com/VampiricHQ/hemocortex/releases/tag/v0.0.4) · [Reproduce it](releases/0.0.4/) · [Tested support and limits](spec/support.md)

- Fix `hc_pgwire` process-wide crash on extended-protocol `Execute` of `COMMIT`, `ROLLBACK`, `DISCARD ALL` or `DEALLOCATE` when `pg_run_control` truncated or removed entries in `s.portals` while `pg_on_execute` indexed the executing portal afterward (`bounds_check` trap exited the whole server with code 101). Portals are now marked before dispatch and never indexed after `pg_run_control`; tests cover all these control portal paths.
- Fix extended-protocol transaction recovery in failed transactions: `ROLLBACK`, `ROLLBACK TO SAVEPOINT` and `COMMIT` (which rolls back with `ROLLBACK` tag) are now allowed through `Parse`/`Bind`/`Execute` as PostgreSQL 18 does, while other statements remain `25P02`. Emit `NoticeResponse` `25P01` on idle `ROLLBACK` to match idle `COMMIT` and PostgreSQL.
- Add [N07 differential wire-protocol conformance test](docs/pgwire.md#what-is-verified-and-what-is-not) comparing release `hc_pgwire` against a fresh disposable `postgres:18` container (`--pull=never`, loopback ephemeral port, tmpfs, random password, durability settings verified on, owned ID cleanup verified) over libpq 18.7: **73 strict scenarios match and 4 documented divergences are explicitly asserted**. Includes `pg_isready` checks on both endpoints. Workspace suites pass 375/376 on both default and native engines with `pgwire` 27/27 and 0 skips on the qualification host.

## 0.0.3 · January 2, 2027 · Experimental

[Download the preview](https://github.com/VampiricHQ/hemocortex/releases/tag/v0.0.3) · [Reproduce it](releases/0.0.3/) · [Tested support and limits](spec/support.md)

- Fix `hc_pgwire` cancellation safety to match PostgreSQL: idle `CancelRequest`s are now ignored and can never cancel a later simple or extended statement (found with real libpq `PQcancel` and Ruby `pg` `c.cancel`, where an idle cancel previously failed the next innocent query with `57014`), and cancels arriving while a frame is queued but not yet executing still cancel that statement. Writes, commits and syncs remain uninterruptible.
- Make `hc_pgwire` `ParameterDescription` (`Describe('S')`) report the exact effective non-zero OIDs `Bind` uses to decode parameters, resolve `RowDescription` OIDs for empty and all-NULL columns (including `BYTEA` `17`) from fresh `SHOW COLUMNS` catalog types before `TEXT` fallback, and pick up cross-session `CREATE`/`ALTER TABLE` immediately. Report `server_version` ParameterStatus `"16.0"` for libpq feature negotiation (`PQserverVersion` 160000); actual engine identity stays in `hemocortex_engine`/`hemocortex_version` ParameterStatus and `--version`.
- Qualify `hc_pgwire` in automated tests against real C libpq (`libpq-fe.h`, system libpq 18.7, including binary `PQexecParams` and `PQgetCancel`/`PQcancel`), Ruby `pg` 1.7.1 (bundled libpq 19.0, savepoints, `PG::UniqueViolation`, live `c.cancel` and idle cancel) and Bun 1.5 `Bun.SQL` (non-libpq driver). Document driver limits: `PG::BasicTypeMap*`, Rails ActiveRecord and `pg_catalog` introspection are not supported.

## 0.0.2 · January 2, 2027 · Experimental

[Download the preview](https://github.com/VampiricHQ/hemocortex/releases/tag/v0.0.2) · [Reproduce it](releases/0.0.2/) · [Tested support and limits](spec/support.md)

- Add an opt-in [PostgreSQL v3 loopback endpoint](docs/pgwire.md) (`hc_pgwire` library and `hc_pgwire_cli.main` CLI) implementing [roadmap card N05](roadmap/04-delivery.md#n05-serve-a-bounded-postgresql-v3-loopback-subset). It serves journal or page stores on IPv4 `127.0.0.1` with trust authentication and no TLS, supports simple and extended queries, transactions, savepoints, bounded admission, idle cleanup and cooperative read cancellation, and maps errors to redacted SQLSTATEs including `40003` on unknown commit without replay. Verified with real `psql` 18.7 clients, SIGKILL recovery and embedded handoff on both store backends. It has no TLS, passwords, `COPY` or `pg_catalog` support and is not a PostgreSQL server equivalent. Close it before opening the same store in embedded, `hc_server` or Studio modes.
- Add cooperative cancellation checkpoints in read-only scan, group and result loops (`engine/read_limits.blood`, `engine/sql_reads.blood`) that observe native task scope cancellation and never run in commit or sync paths.
- Make `hc_pgwire` shutdown promptly on `SIGINT`/`SIGTERM` when clients have in-flight requests, open transactions, partial frames or unread socket writes. `pg_recv_reply` and `pg_send_all` now poll the server stop flag on 1–2 ms slices instead of waiting on 15–600 s deadlines ([PR #5](https://github.com/VampiricHQ/hemocortex/pull/5)).
- Pin the development workspace to Blood 0.0.30. Build the loopback server from `hc_server_cli.main`; `hc_server` remains the library that Studio and probes import. Nested journey and preview workspaces provide `tls.Tls`, `crypto.Crypto` and SQLite `Random` as Blood 0.0.27 requires.
- [Back up a closed database](docs/operations.md) and restore it into a new directory. Verify the exact commit, schema, identity counters, indexes, typed records and archive checksums. Keep the source intact when upgrading a logical journal.
- Exercise restored databases in all three [Vampiric apps](bench/journeys/RESTORE.md). Both modes recovered the last acknowledged transaction in six [full-disk trials](docs/pressure.md).

## 0.0.1 · December 29, 2026 · Experimental

[Download the preview](https://github.com/VampiricHQ/hemocortex/releases/tag/v0.0.1) · [Reproduce it](releases/0.0.1/) · [Tested support and limits](spec/support.md)

- Run the Blood engine in a process or through a loopback server. The [Vampiric extension](https://github.com/VampiricHQ/vamp_hemocortex/tree/v0.0.1) exposes the same SQL interface for both.
- Bind values, join typed rows, enforce references, roll back a transaction and recover acknowledged writes. The [release probe](releases/0.0.1/probe/) demonstrates this across a forced server exit.
- New journals use format 2 and reuse a synced commit marker. Eligible single-row updates avoid copying the catalog. [Measured median waits](bench/preview/) fell from 1.615 to 0.999 ms embedded and from 1.929 to 1.108 ms on the server. SQLite and PostgreSQL still led these individual commit tests.
- Exercise [three applications](bench/journeys/) across six configurations. The public record includes the initial failed vote race on MongoDB and the full rerun after fixing the retry policy.
- Experiment separately with pages, an ordered tree, a write-ahead log and checkpoints. Logical journaling remains the SQL default.

Use trusted local machines and disposable data. Vampiric still defaults to SQLite.
