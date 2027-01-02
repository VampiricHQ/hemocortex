# Two builds and one Vampiric extension

[Roadmap](../ROADMAP.md) · [Application contracts](05-applications.md)

Use the same commit path for the embedded library and server. The server owns local files. A client never needs their path. In embedded mode the application owns the store once and lends sessions to workers. This chapter proposes a loopback transport for the prototype. Public visitors use the Vampiric apps.

## N01 Define a shared session contract

**Requires** F04 F03

**Files** In `hemocortex`, `engine/session.blood`, `protocol/{request,response,error}.blood`, `test/session_tests.blood` and `spec/protocol.md`.

1. Specify open, begin, bound execution, savepoint, commit, rollback and close. Define typed rows, change counts, constraint failures, timeouts, capacity errors and an explicit unknown commit outcome. Scope transaction handles to the owning session.
2. Keep framing separate from the engine. Define request IDs, protocol version, maximum message and result sizes, deadlines and clean shutdown behavior. Start with one in-flight operation per connection.
3. Write a Blood contract test that drives the same prescribed state transitions locally and through a recording transport. Reject stale handles, overlapping transactions and attempts to write through a read-only session.

**Verify** Run the same trace in both harnesses. Compare states and errors after every step. Simulate a missing commit reply. The caller must observe an unknown outcome and issue no automatic replay. Closing an active session must release its transaction.

**Stop** This tests the contract with a test double. It cannot satisfy the durable end-to-end checks in N02 and N04.

## N02 Prove one durable operation across a process boundary

**Requires** N01 S02

**Files** In `hemocortex`, `protocol/codec.blood`, `server/{listener,connection}.blood`, `client/transport.blood`, `test/two_modes_tests.blood`.

1. Frame bounded commands and replies. Validate lengths and versions before allocation. Handle fragmented reads, partial writes, stalled clients and orderly closure. Keep the listener on loopback and bind a fixed server-owned store at startup.
2. Drive the S02 two-page transaction using a test-only operation over the real transport and the embedded session. Reuse the same log and commit code. The public protocol must never expose raw page writes or arbitrary file selection.
3. End ownership cleanly before opening the same store in the other mode. Simulate losing a reply after the server records a commit. Resolve by reading its operation ID in a fresh session.

**Verify** Commit in the embedded harness, stop it and observe the result from the server. Commit from a client, stop the server and verify through the embedded harness. Compare results after interrupted connections. Require a clear ownership error if both attempt to open the same store simultaneously.

**Stop** No user-facing write path until the full recovery tests pass. Keep the internal probe out of release artifacts.

## N03 Run the relational engine through both builds

**Requires** N02 Q03 Q04

**Files** In `hemocortex`, `engine/{database,session}.blood`, `server/{dispatch,workers}.blood`, `client/session.blood`, `test/sql_modes_tests.blood`.

1. Wire typed bound statements and transactions to the real parser, catalog and executor. Give each client a separate transaction context. Share one store per process. Keep row and byte limits consistent across local and remote APIs.
2. Add bounded worker admission, backpressure, read and transaction deadlines, idle cleanup and orderly shutdown. Readiness requires successful recovery and a readable catalog. Drain active work within a deadline and roll back uncommitted changes.
3. Exercise create, insert, join, update, delete and savepoints from the same client test in both modes. Make a second connection read before and after a commit. Confirm request values never appear in diagnostic data by default.

**Verify** Compare returned types, columns, affected counts and failures across modes. Disconnect a client during a transaction. A new client sees no partial change and can acquire released resources. Exceed admission limits, verify bounded rejection, drain and accept the next valid request.

**Stop** Reject unsupported options before changing data. Keep a lost confirmation distinct from a known rollback throughout the transport.

## N04 Repeat crash and concurrency tests on release binaries

**Requires** N03 Q06

**Files** In `hemocortex`, `test/{process_faults,mode_parity,parallel_clients}_tests.blood`, `spec/release-evidence.md` and the release build configuration.

1. Run the Fangmates transaction through a real embedded host and a standalone client and server. Exercise S04’s phase markers in instrumented builds. Repeat externally observable termination cases against release builds with no test-only operations.
2. Terminate the client alone, the storage owner alone and the owner during reopen. Record the last acknowledged operation outside the process. Verify database contents with a fresh process, then exchange modes with one owner at a time.
3. Coordinate two writers on independent keys and two on a conflicting pair. Include one slow reader. Validate serial outcomes, bounded waiting, admission failures and recovery after pressure clears.

**Verify** For each executable retain versions, command lines without secrets, fault schedule and recovered state. Prove the final pair has either one original like or both likes with exactly one match according to commit evidence. Repeated retries must not duplicate the match. Neither release binary accepts the test probe.

**Stop** A reproducible violation blocks R01. Record untested platforms without inferring support.

## N05 Serve a bounded PostgreSQL v3 loopback subset

**Requires** N03

**Files** In `hemocortex`, `pgwire/{package,error,wire,types,sqltext,session,server}.blood`, `pgwire/{wire,session,server,process_pgwire}_tests.blood`, `pgwire_cli/{package,main}.blood`, `engine/{read_limits,sql_reads}.blood`, `workspace.blood` and `docs/pgwire.md`.

1. Frame PostgreSQL protocol 3.0 messages with checked lengths (`PG_MAX_FRAME` cap 16 MiB, startup cap 10,000 bytes) before allocation. Bind only IPv4 `127.0.0.1`. Answer `SSLRequest` and `GSSENCRequest` with `'N'` and send `AuthenticationOk` with no password exchange. Refuse non-loopback binding entirely and keep the endpoint opt-in beside the protocol-v1 `hc_server` rather than replacing it.
2. Keep `sql.Db` and every `hemocortex.Session` on one database-owner task, because engine transactions bind to their opening task. Isolate socket I/O on a bounded pool of `max_clients + 8` worker tasks communicating over bounded channels, pass one long-lived producer `Sink` per reply channel so idle sockets never observe a premature close, enforce `max_clients` in the owner task with SQLSTATE `53300` on excess startups, roll back on idle timeout or abrupt disconnect, and handle `CancelRequest` on workers without touching the database task.
3. Support simple multi-statement `Query` (atomic implicit block on multi-statement scripts), extended `Parse`/`Bind`/`Describe`/`Execute`/`Close`/`Sync`/`Flush`/`Terminate`, unnamed and named handles with PostgreSQL-style replacement/duplicate rules, explicit `BEGIN`/`COMMIT`/`ROLLBACK`, failed-transaction `25P02` and failed-`COMMIT`-as-`ROLLBACK` behavior, up to 16 savepoints, implicit pipeline transactions settled at `Sync`, `max_rows` suspension with `PortalSuspended` and cached portal rows, session `SET`/`RESET`/`DISCARD ALL`/`DEALLOCATE` for the fixed local GUC subset, and OID 0 parameter decoding hints plus scalar text/binary codecs. Map engine failures to static redacted SQLSTATEs that never echo SQL text or parameter values, and surface unknown commit outcomes as `40003` that closes the connection and never replays a write.
4. Cancel long reads cooperatively with `CancelRequest` using a per-session monotonic counter and a scoped cancel token on the same task. Place cancellation checkpoints only in engine read scan/group/result loops, never in write, commit or sync paths. Document every limit and command in `docs/pgwire.md`.

**Verify** With Blood 0.0.30 run `blood check --frozen`, `blood lint --frozen` (0 findings), `blood test -k pgwire --frozen` and `blood test -k pgwire --engine native --frozen` (21/21 each), and full workspace `blood test --frozen` and `blood test --engine native --frozen` (369 passed, 1 opt-in `HC_STUDIO_BROWSER` skip, 0 failed on each engine). Native tests must include real `psql` (libpq) sessions against the release `hc_pgwire` binary covering default SSL negotiation, `\bind` extended parameters, `VERBOSITY=verbose` `23505` and canary redaction, savepoint recovery, `SIGKILL` with an open transaction followed by embedded `hemocortex.Open` and restart handoff on both journal and page stores, wrong page identity exit 1, usage error exit 2 without creating files, and clean `SIGTERM` exit 0. Fault-injection tests must show `CommitDropsAck` returning `40003` and closing while the row is durable exactly once. Native cancellation tests must pass repeatedly without leaks into later statements, and graceful shutdown with connected idle, partial-frame and open-transaction clients must complete well within 3–5 s (verified over 20 consecutive native release-process runs and 20 default/native managed shutdown stress runs).

**Stop** No TLS, SCRAM/password authentication, `pg_hba.conf` or non-loopback listener; never forward the port off-host. No `COPY`, replication connections, PostgreSQL system catalogs (`pg_catalog`) or general ORM introspection compatibility. `server_version` is a protocol-compatibility label (see N06); `hemocortex_engine` and `hemocortex_version` report real engine identity. Local `psql` qualification is not differential equivalence against a PostgreSQL server and not a production or remote deployment claim. Close `hc_pgwire` before opening the same store in embedded, `hc_server` or Studio modes. Durability settings, journal format rules, the SQLite default and the R01/R04 adoption gates are unchanged.

## N06 Harden pgwire cancellation, type OIDs and multi-driver journeys

**Requires** N05

**Files** In `hemocortex`, `pgwire/{session,server}.blood`, `pgwire/{session_tests,server_tests,driver_tests}.blood`, `pgwire/fixtures/{libpq_driver.c,ruby_pg_driver.rb,bun_driver.js}`, `docs/pgwire.md`, `spec/support.md` and `CHANGELOG.md`.

1. Make `CancelRequest` semantics match PostgreSQL idle safety using a single per-session `u64` CAS state word: bit 62 `QUEUED` set by the socket worker when it enqueues a frame and cleared on `T_db` at request completion, bit 63 `EXEC` set around `s.session.run` in `pg_run_sql`, and a 62-bit cancel counter. Ignore cancels when both flags are clear; fail pre-start cancels that targeted queued/executing work with `57014`; advance `cancel_applied` atomically with the `QUEUED` clear (and after each statement) so no cancel ever leaks into a later command.
2. Unify parameter OID resolution in one `pg_effective_param_oids` function used by both `Describe('S')` (`ParameterDescription`) and `Bind` decoding, reading fresh `SHOW COLUMNS` whenever `0` OIDs need catalog types so cross-session DDL is never hidden by a stale cache. Resolve `RowDescription` OIDs from non-null consistent value types first and from uniform catalog column types (by output label) for zero-row or all-NULL columns before falling back to `TEXT`, so formatting never disagrees with non-null values and empty/`NULL`-only bytea columns no longer misreport as `TEXT`. Report PostgreSQL-compatible `server_version = "16.0"` (`PQserverVersion` 160000) while keeping real engine identity in `hemocortex_engine`, `hemocortex_version`, `--version` and `READY`.
3. Qualify real client stacks against release `hc_pgwire` processes on loopback in automated Blood tests: a compiled C program against system libpq (`libpq-fe.h`, `-lpq`, libpq 18.7) with binary `PQexecParams` and `PQgetCancel`/`PQcancel`; Ruby `pg` 1.7.1 (bundled libpq 19.0) with transactions, savepoints, bytea OIDs and live `c.cancel` on `async_exec`/`async_exec_params`; and Bun 1.5 `Bun.SQL` (non-libpq) with template parameters and `sql.begin` commit/rollback. Document exact driver boundaries including `pg_catalog` dependence of `PG::BasicTypeMap*` and Rails.

**Verify** `blood check --frozen` and `blood lint --frozen` pass (0 findings). `pgwire` suites pass 25/25 on both default and native engines with 0 skips on the qualification host; full workspace suites pass 373 passed, 1 opt-in `HC_STUDIO_BROWSER` skip, 0 failed on both engines. Negative control: before the idle-cancel fix, a real Ruby `pg` / libpq idle `PQcancel` followed by `SELECT COUNT(*)` deterministically failed with `57014` (`PG::QueryCanceled`); after the fix that exact sequence returns the expected rows and passes 12 consecutive stress runs alongside live-cancel suites on native. Also fix `PgSession` unit test that had codified the wrong idle-cancel-consumes-next-statement assumption.

**Stop** No TLS/passwords/non-loopback binding. Do not implement partial `pg_catalog` or claim Rails/ActiveRecord/`PG::BasicTypeMap*`/Node `pg` support from libpq and Bun tests. Cancel racing a socket still has PostgreSQL's documented `PQcancel` race (`57014` or normal completion before server dequeue); clients must handle both. Writes/commits stay uninterruptible. Durability settings, SQLite default and R01/R04 unchanged.

## N07 Differentially qualify pgwire behavior against disposable PostgreSQL 18

**Requires** N06

**Files** In `hemocortex`, `pgwire/{session,server}.blood`, `pgwire/pg18_diff_tests.blood`, `pgwire/session_tests.blood`, `pgwire/fixtures/libpq_pg18_diff.c`, `pgwire/package.blood` (`test_caps` gains `.Random`), `docs/pgwire.md` and `CHANGELOG.md`.

1. Run differential tests only against a fresh disposable `postgres:18` container created and removed by the test itself: `docker --host unix:///var/run/docker.sock`, `--pull=never`, `--rm`, loopback-only ephemeral `--publish 127.0.0.1::5432`, tmpfs data directory, fictional `hc_n07_ref` user/database, random 24-byte password per run, and verified unchanged `fsync`, `synchronous_commit` and `full_page_writes` all `on`. Assert the published endpoint is `127.0.0.1` and remove only that exact 64-character container ID, verifying removal after both pass and failure paths. Never connect to or modify pre-existing local PostgreSQL services.
2. Compare side-by-side with a release `hc_pgwire` process from a compiled C libpq client (`libpq-fe.h`, `-lpq`, libpq 18.7) with `PQsetNoticeReceiver`: 73 strict scenarios covering result statuses, SQLSTATEs, command tags, OIDs/formats, parameter OIDs, text/binary cell bytes, `PQtransactionStatus`, `NoticeResponse` codes/messages, multi-statement atomic rollback, failed-transaction extended recovery, pipeline-mode `PGRES_PIPELINE_ABORTED`/`PGRES_PIPELINE_SYNC` vectors, single-row and chunked modes, and idle/active `PQcancel` in autocommit and explicit transactions. Explicitly assert 4 documented divergences (grammar `IS NOT DISTINCT FROM`, missing `pg_catalog`, `INTEGER` OID `20` vs `23`, and error `DETAIL` redaction vs PG's value detail).
3. Fix protocol bugs exposed by differential and adversarial extended testing without weakening assertions: the process-crashing out-of-bounds portal index in `pg_on_execute` after `pg_run_control` truncated/removed portals, the `25P02` rejection of extended `ROLLBACK`/`ROLLBACK TO SAVEPOINT`/`COMMIT` recovery in failed transactions, and the missing idle `ROLLBACK` `25P01` notice. Also verify `pg_isready` exits `0` on both servers.

**Verify** On the Linux x86-64 qualification host with cached `postgres:18` and Docker running, the N07 differential test runs with `skipped=0` and reports `PG18_DIFF_OK strict_cases=73 expected_divergences=4 failures=0` (real PostgreSQL server `server_version_num` `180006`, libpq client 18.7). `pgwire` suites pass **27/27 with 0 skips** on both default and native engines. Full workspace suites pass **375 passed, 1 opt-in `HC_STUDIO_BROWSER` skip, 0 failed** (`376` picked) on both default and native. N07 differential suite passes 5 consecutive native runs and leaves zero labeled containers behind (`docker ps -a --filter label=hc.owner=pg18-diff-n07` empty). Blood unit test `pgwire extended Execute of control portals never traps and matches status` covers idle/committed/rolled-back/failed-commit `COMMIT`/`ROLLBACK`, `DISCARD ALL` and `DEALLOCATE` of a statement matching the executing wire statement name on a real journal.

**Stop** Differential match on 73 wire scenarios is **not** general PostgreSQL equivalence or PostgreSQL SQL dialect equivalence. Explicit divergences stay documented and asserted. No TLS/passwords/non-loopback endpoint, `pg_catalog`, `COPY` or Rails/ORM introspection support. Reference PostgreSQL durability settings must remain on; never lower `hc_pgwire` durability either. SQLite default and R01/R04 gates unchanged.

## N08 Session GUC and transaction characteristics with idle-in-transaction timeout

**Requires** N07

**Files** In `hemocortex`, `pgwire/{sqltext,session,server}.blood`, `pgwire/{wire_tests,session_tests,pg18_diff_tests}.blood`, `pgwire/fixtures/libpq_n08_diff.c`, `docs/pgwire.md` and `CHANGELOG.md`.

1. Support `default_transaction_read_only` and `idle_in_transaction_session_timeout` GUCs (`SET`/`RESET`/`RESET ALL` and bounded `SHOW name` for the six supported session GUCs returning one `TEXT` `25` column and tag `SHOW` in simple and extended protocol). Enforce PostgreSQL value semantics: GUC booleans (`on`/`off`/`true`/`false`/`yes`/`no`/`1`/`0`/`t`/`f`) with invalid values failing `22023`, timeout range `0`–`2147483647` ms (optional `ms`/`s` suffix; `0` default/disabled) with invalid/negative/overflow failing `22023` including signed `-5` token handling, and PostgreSQL unit formatting in `SHOW` (`0`, `250ms`, `1s`, `1min`).
2. Support `SET TRANSACTION [ISOLATION LEVEL SERIALIZABLE] [READ ONLY|READ WRITE]` and `SET SESSION CHARACTERISTICS AS TRANSACTION ...` matching verified PostgreSQL 18 behavior: `BEGIN` inherits `default_transaction_read_only` unless explicit `READ ONLY`/`READ WRITE` overrides it; `SET TRANSACTION` outside a transaction block is a no-op with tag `SET` and `NoticeResponse` `25P01` warning; inside a transaction it switches current read-only mode dynamically (engine transaction opened `.Deferred` with adapter `25006` read-only enforcement). Allow savepoints in read-only transactions (PostgreSQL 18 allows them; writes still fail `25006` and `ROLLBACK TO SAVEPOINT` recovers while keeping read-only mode). Non-serializable isolation levels (`READ COMMITTED`, `REPEATABLE READ`) remain rejected with `0A000` and asserted as an explicit divergence from PG.
3. Enforce `idle_in_transaction_session_timeout` on `T_db` (1 ms loop checking per-slot `last_active_ns` updated after each handled request, only while `s.explicit_tx`) with a per-connection `close_flag` atomic held by the socket worker via retained `Shared` reference. On expiry `T_db` marks close flag and rolls back/disposes session; worker notices close flag on 2 ms read slices, writes `FATAL` `25P03` `terminating connection due to idle-in-transaction timeout` and closes socket without affecting other clients. Add `.Random` use and own-container cleanup verification via a dedicated `pg18_diff_tests.blood` test with container label `hc.owner=pg18-diff-n08`.

**Verify** Blood 0.0.30: `blood check --frozen` and `blood lint --frozen` pass (0 findings). Session unit tests run on both logical journal and page stores. N08 differential suite against disposable PostgreSQL 18 (`postgres:18` server `server_version_num` 180006, durability `fsync`/`synchronous_commit`/`full_page_writes` verified `on`, libpq 18.7) reports **`N08_DIFF_OK strict_cases=87 live_cases=1 failures=0`** (plus 1 asserted `READ COMMITTED` `0A000` divergence and `SHOW COLUMNS` 9-column passthrough check). Live timeout cases verify `300 ms` timeout sends matching `25P03` FATAL notice and rolls back row `99` on both servers, active `250 ms`-spaced writes under `600 ms` timeout commit all rows on both, and `timeout=0` never times out. `pgwire` suites pass **29/29 with 0 skips** on both default and native engines. N08 tests pass 6 consecutive native stress runs with zero leftover labeled containers. Full workspace suites pass **377 passed, 1 opt-in `HC_STUDIO_BROWSER` skip, 0 failed** (`378` picked) on both default and native.

**Stop** Not full GUC coverage (`SET ROLE`, arbitrary GUCs and most `SHOW` names remain unsupported; `SET LOCAL` for tracked GUCs is added and verified in N10), and non-serializable isolation levels stay explicitly unsupported (`0A000`) rather than silently remapped. Connection-level `ServerConfig.idle_timeout_ms` still applies separately. Loopback trust only (no TLS/passwords/remote claim), durability settings and SQLite default unchanged, R01/R04 unchanged.

## N09 Connection pooling reuse, reset/close fidelity and churn hardening

**Requires** N08

**Files** In `hemocortex`, `pgwire/session.blood`, `pgwire/session_tests.blood`, `pgwire/pool_tests.blood`, `pgwire/pg18_diff_tests.blood`, `pgwire/fixtures/libpq_pool_diff.c`, `docs/pgwire.md` and `CHANGELOG.md`.

1. Align wire `Close` and reset/deallocate semantics with PostgreSQL 18 measured via libpq (`PQclosePrepared`, `PQclosePortal`, `PQexecPrepared`, `DISCARD`, `DEALLOCATE`, `RESET`): wire `Close('S')`/`Close('P')` on missing statement or portal returns `CloseComplete` (`'3'`) without `ErrorResponse` (closing a statement still drops its bound portals); `DISCARD ALL` outside a transaction resets GUCs like `RESET ALL` (`application_name` ParameterStatus, `default_transaction_read_only`, `idle_in_transaction_session_timeout`) in addition to clearing statements and portals; `DISCARD ALL` inside a non-failed transaction fails `25001` (not `2D000`) and inside a failed transaction `25P02`; `DEALLOCATE ALL` emits `CommandComplete` tag `DEALLOCATE ALL` while named `DEALLOCATE` emits `DEALLOCATE` (and deallocates wire-named prepared statements on both servers). Preserve the distinction that `RESET ALL` keeps prepared statements while `DISCARD ALL` drops them.
2. Add session and TCP pool lifecycle tests: named portals dropped at explicit `COMMIT`/`ROLLBACK` (`34000` on stale portal `Execute`) while prepared statements survive commit/rollback; `Close` of statement drops bound portals; `Close('P')` leaves statement reusable; on a managed real TCP server with `max_clients = 4` verify 5th startup rejected with `53300` and clean EOF, abrupt close with open transaction reclaims slot and rolls back data and releases writer lock, clean `Terminate` churn, **30 abrupt open-transaction disconnect cycles** with zero leaked rows, tenant `DISCARD ALL` `ParameterStatus` and GUC reset between borrowers, and embedded reopen verification of exact committed rows.
3. Run differential C fixture `libpq_pool_diff.c` against disposable PostgreSQL 18 and release `hc_pgwire` (durability settings `fsync`/`synchronous_commit`/`full_page_writes` verified `on`, loopback-only ephemeral port, random password, owned container label `hc.owner=pg18-diff-n09` cleanup verified before failure reporting): compare strict pool reset/lifecycle scenarios plus **40 cycles of pooled tenant reuse** with per-cycle `SHOW` GUC and `PQparameterStatus("application_name")` checks; run **8 threads × 30 committed transactions** per server with client-side retries limited strictly to definite pre-commit conflict SQLSTATEs (`40001`/`55P03` with `ROLLBACK` — never `40003` unknown commits) verifying **240 committed identical keys** and zero failures on both; and **20 abrupt `PQfinish` mid-transaction disconnect cycles** verifying rollback on both.

**Verify** Blood 0.0.30 `blood check --frozen` and `blood lint --frozen` pass with 0 findings. Differential run reports **`POOL_DIFF_OK strict_cases=423`** with `failures=0`, `CONC stress fails PG=0 HC=0` with 240 committed matching keys on both, and `ABRUPT mid-tx disconnect rollback 20 cycles ok=1`. `pgwire` suites pass **32/32 with 0 skips** on default and native engines. N09 tests pass 5 consecutive native stress runs with zero leftover containers. Uncached full workspace suites (`BLOOD_NO_VERDICT_CACHE=1`) pass **380 passed, 1 opt-in `HC_STUDIO_BROWSER` skip, 0 failed** (`381` picked) on both default and native. Existing `session_tests` expectations updated only where real PG 18 proved old behavior non-standard (wire `Close` on missing handle now expects `'3'` `CloseComplete` instead of `26000`, and `DISCARD ALL` in tx now expects `25001` instead of `2D000`).

**Stop** Poolers must never retry unknown commit outcomes (`40003`); only definite pre-commit conflict codes are retried in tests. Slot cleanup after abrupt TCP close is asynchronous on the owner task so immediate reconnect into a saturated pool may see transient `53300` and should retry briefly. No PgBouncer-specific pooling mode, server-side prepared-plan cache or transaction-pool server affinity is claimed. Loopback trust only, durability settings, SQLite default and R01/R04 unchanged.

## N10 Transactional GUC semantics, failed-tx SHOW state and broader driver qualification

**Requires** N09

**Files** In `hemocortex`, `pgwire/{sqltext,session}.blood`, `pgwire/{guc_tx_tests,cached_drivers_tests}.blood`, `pgwire/wire_tests.blood`, `pgwire/pg18_diff_tests.blood`, `pgwire/fixtures/{libpq_guc_tx_diff.c,node_pg_driver.cjs,postgresjs_driver.mjs,psycopg_driver.py}`, `docs/pgwire.md`, `spec/support.md` and `CHANGELOG.md`.

1. Implement PostgreSQL 18 transactional GUC semantics for tracked session GUCs (`application_name`, `default_transaction_read_only`, `idle_in_transaction_session_timeout`) using per-transaction `guc_tx_base` (pre-transaction rollback target) and `guc_tx_commit` (commit target updated by each plain `SET`/`RESET`) plus a `guc_local_mask` for `SET LOCAL` fields. `COMMIT` reverts local-masked fields to `guc_tx_commit` (so `SET LOCAL`→`SET` persists `SET` and `SET`→`SET LOCAL` keeps the plain `SET` value on commit, matching measured PG 18); `ROLLBACK` and failed-`COMMIT` rollbacks restore `guc_tx_base`. Restore all three on multi-statement simple `Q` and extended implicit-pipeline rollbacks at `Sync` (running extended `SET`/`RESET` inside the pipeline's implicit tx block via `pg_ensure_implicit`). Emit `ParameterStatus("application_name", ...)` whenever reversion changes `application_name` so libpq's cached parameter status stays consistent.
2. Snapshot `(guc_active, guc_commit, guc_local_mask)` into each savepoint and restore all three on `ROLLBACK TO SAVEPOINT` while `RELEASE SAVEPOINT` merges inner local flags into outer transaction state. Support `SET LOCAL` inside explicit transaction blocks and emit `25P01` warning no-op (`SET LOCAL can only be used in transaction blocks`, tag `SET`) outside explicit blocks. Match PG 18 in rejecting `SHOW` GUC in failed transactions with `25P02` (removing N08's ShowGuc failed-tx exemption), and immediately revert transaction GUCs to pre-transaction values on entering failed transaction state (`s.failed` false→true in both simple and extended error paths).
3. Add differential fixture `libpq_guc_tx_diff.c` against disposable PostgreSQL 18 (durability `fsync`/`synchronous_commit`/`full_page_writes` verified `on`, random password, label `hc.owner=pg18-diff-n10`, cleanup verified before failure reporting) comparing status, SQLSTATE, tag, transaction status, `SHOW` column/OID/value, `PQparameterStatus("application_name")` and `NoticeResponse` code/message, plus libpq pipeline-mode result vectors for GUC rollback/commit. Add transactional GUC unit tests on both logical journal and page stores.
4. Qualify three additional client stacks offline from local package caches with no network or global installs: `node-postgres` `pg` 8.23.1 (`Pool` `max=4`, `pg-pool` statement cache) staged by copying its full npm dependency closure from local Bun package cache into `TempDir/node_modules` and run on Node 26; `postgres.js` 4.4.0 with `fetch_types: false` on both `prepare: true` and `prepare: false` clients on Node 26; and `psycopg` 3.3.11 (`psycopg-binary`, `pq.__impl__ == "binary"`) on uv's cached Python 3.12.16 via `PYTHONPATH` from uv cache (`psycopg`, `psycopg_binary`, `typing_extensions`). Tests skip explicitly only when those local caches/interpreters are absent.

**Verify** Blood 0.0.30 `blood check --frozen` and `blood lint --frozen` pass with 0 findings. Differential GUC suite reports **`GUCTX_DIFF_OK strict_cases=66`** (`failures=0`) against PostgreSQL 18 (`server_version_num` 180006, libpq 18.7). Driver outputs: `NODE_PG_DRIVER_OK pg_version=8.23.1 pool_max=4`, `POSTGRESJS_DRIVER_OK postgres_version=4.4.0 prepare_both=true`, `PSYCOPG_DRIVER_OK psycopg_version=3.3.11 pq_impl=binary row_types=int,str,float,bool`. All five N10 tests pass 3 consecutive native stress sweeps with zero leftover containers. `pgwire` suites pass **37/37 with 0 skips** on both default and native engines. Full uncached (`BLOOD_NO_VERDICT_CACHE=1`) workspace suites pass **385 passed, 1 opt-in `HC_STUDIO_BROWSER` skip, 0 failed** (`386` picked) on both default and native.

**Stop** Transactional GUC tracking covers the three mutable session GUCs above; fixed-value GUCs cannot change. `SET LOCAL` outside an explicit transaction block remains PostgreSQL's warning no-op. `postgres.js` requires `fetch_types: false`; `node-postgres` named statement cache does not track server-side DDL invalidation beyond server re-parse per Bind; Rails/`PG::BasicTypeMap*` remain unsupported due to `pg_catalog`. Local cache paths (`Bun`/`uv` under `$HOME/.cache`) are only used by opt-in tests that skip cleanly elsewhere. Loopback trust only, durability settings, SQLite default and R01/R04 unchanged.

## N11 COPY FROM STDIN and COPY TO STDOUT (text and CSV)

**Requires** N10

**Files** In `hemocortex`, `pgwire/{sqltext,session}.blood`, `pgwire/{copy_tests,copy_driver_tests,copy_diff_tests}.blood`, `pgwire/fixtures/{libpq_copy_diff.c,ruby_pg_copy.rb,psycopg_copy.py}`, `docs/pgwire.md`, `spec/support.md`, `ROADMAP.md` and `CHANGELOG.md`.

1. Parse `COPY table [(cols...)] {FROM STDIN|TO STDOUT}` and `COPY (SELECT ...) TO STDOUT` with PostgreSQL 18 option syntax (`WITH (...)` with or without `WITH`, `WITH` bare options and legacy bare options including `CSV`), `FORMAT text|csv` (`binary` rejected `0A000`), `HEADER`/`HEADER MATCH`, single-byte `DELIMITER`/`QUOTE`/`ESCAPE` and `NULL` string defaults per format. Reject server file paths and `PROGRAM` (`0A000`), unsupported options (`FORCE_NOT_NULL`, `FORCE_QUOTE`, `ENCODING`, `FREEZE`, `LOG_VERBOSITY` `0A000`), bare `FORMAT` without `WITH` (`42601`) and multi-byte delimiters (`0A000`) with PG 18 option SQLSTATEs (`22023` for CSV delimiter=quote).
2. Emit and consume PostgreSQL v3 COPY wire messages on both simple `Q` and extended `Parse`/`Bind`/`Describe`/`Execute`/`Sync` paths: `Describe` returns `ParameterDescription`/`NoData` or `NoData`; `COPY TO` emits `CopyOutResponse` (`H`), chunked `CopyData` (`d`) (~64 KiB chunks), `CopyDone` (`c`) and `CommandComplete` `"COPY n"` (ignoring `max_rows` like PG 18 and completing on `Sync` for extended); `COPY FROM` emits `CopyInResponse` (`G`) and handles `CopyData` (`d`), `CopyDone` (`c`) and `CopyFail` (`f`) inside `PgSession.handle` without touching `sql.Db` on socket workers. Stray `d`/`c`/`f` outside COPY IN are ignored (PG 18); `Flush`/`Sync` during COPY IN are ignored; non-copy messages during COPY IN close with `FATAL` `08P01`; `CopyFail` fails `57014` with static redacted message `"COPY from stdin failed"`. Non-copy stray `d`/`c`/`f` and FATAL `08P01` behavior measured on PG 18.
3. Preserve PostgreSQL transaction atomicity and script continuation: `COPY FROM` runs inside an explicit transaction or a single open engine transaction (`pg_ensure_implicit`) with multi-row parameterized `INSERT` batches (`$1..$n`, no SQL literal interpolation) applied on `CopyDone`. Multi-statement simple `Q` pauses after `G` with no `ReadyForQuery`, resumes remaining statements on `CopyDone` and commits the shared implicit transaction at script end; any error rolls back the whole implicit block with zero partial COPY rows and skips remaining script pieces (extended protocol drains until `Sync` and rolls back `implicit_tx` at `Sync`). Match PG 18 text/CSV details: `\.` end-of-data line marker (and `22P04` when trailing chars), `\.` escapes/hex/octal/unknown backslash escapes, backslash-aware delimiter splitting, consistent LF/CRLF line endings (`22P04` on mix or bare CR), last line without newline accepted, CSV NULL-vs-quoted-empty rules, per-field decode order `0..ncols-1` before trailing field-count checks, catalog `nullable` pre-check for `23502`, and preflight catalog validation before `G`/`H` (`42P01` missing table, `42703` missing column, `42701` duplicate column, `25006` in RO tx for `COPY FROM`, `25P02` in failed tx, `COPY TO` allowed in RO tx). Enforce bounded adapter limits (32 MiB input bytes `54000`, 500,000 rows `54000`, 1024 columns `54000`). Redact all values/canaries from error `M`/`D` fields.
4. Qualify live drivers over loopback TCP against release `hc_pgwire` on journal and page stores: `psql` `COPY ... FROM STDIN`, `\copy` CSV/header and `TO STDOUT` including durable process restart/reopen; Ruby `pg` `copy_data` (`put_copy_data`/`get_copy_data`), transaction rollback, `PG::UniqueViolation` `23505` redaction and block-raise `CopyFail` rollback; offline-cached `psycopg` 3.3.11 binary `cur.copy` (`write_row` native types including `bytes`, CSV `write` and Python `csv` round-trip, `conn.transaction` rollback, redacted `23505`, `prepare_threshold=0` prepared/extended COPY). Add C libpq 18.7 differential `libpq_copy_diff.c` against disposable `postgres:18` (`--pull=never`, loopback ephemeral port, tmpfs, random password, label `hc.owner=pg18-diff-n11`, durability `on` verified, container removal verified) run against both journal-backed and page-backed release `hc_pgwire`, asserting strict wire/status/SQLSTATE/tag/COPY payload/table equality plus explicit message modes, HC canary/detail redaction invariants and explicit expected divergences ED1–ED5.

**Verify** Blood 0.0.30 `blood check --frozen` and `blood lint --frozen` pass with 0 findings. Differential COPY suite reports **`COPY_DIFF_OK strict_cases=74 expected_divergences=5`** (`failures=0`) on each store (journal and page; 148 strict case executions and 10 expected-divergence assertions per test run) against PostgreSQL 18 (`server_version_num` 180006, libpq 18.7) with zero leftover containers and `SIGTERM` exit 0. Live driver markers `RUBY_PG_COPY_OK pg_version=1.7.1 libpq=190000 text_csv=true tx_rollback=true copyfail_rollback=true` and `PSYCOPG_COPY_OK psycopg_version=3.3.11 text_csv=true write_row_types=true tx_rollback=true redacted_dup=true` plus all `psql`/`\copy` assertions pass with durable reopen checks. All four N11 tests pass 3 consecutive uncached native stress sweeps with zero leftover containers. `pgwire` suites pass **41/41 with 0 skips** (uncached) on both default and native engines. Full uncached (`BLOOD_NO_VERDICT_CACHE=1`) workspace suites pass **389 passed, 1 opt-in `HC_STUDIO_BROWSER` skip, 0 failed** (`390` picked) on both default and native.

**Stop** Text and CSV `STDIN`/`STDOUT` only — no binary `COPY` format, server-side file paths, `PROGRAM`, `FORCE_NOT_NULL`/`FORCE_QUOTE`/`ENCODING`/`FREEZE`/`LOG_VERBOSITY` options, schema-qualified `COPY` table names, `COPY (VALUES ...)` source queries or `$n` parameters inside COPY SQL text. Input buffering is bounded at 32 MiB per COPY and applied on `CopyDone` (not incremental row-streaming per `CopyData` frame), while `CopyFail` aborts immediately; because values are buffered before insertion, `22P02`/`22P04` messages are static and never echo bad values. `bytea` input uses the adapter's `\x` hex codec (`22P02` on bad hex vs PG `22023`). Integer columns are 64-bit `INT8` (ED4) and `pg_catalog`/ORM introspection remain unsupported. Loopback trust only, durability settings, SQLite default and R01/R04 unchanged.

## N12 Bounded pg_catalog.pg_type introspection projection for default driver type loading

**Requires** N11

**Files** In `hemocortex`, `pgwire/{catalog,session,sqltext}.blood`, `pgwire/{catalog_tests,catalog_diff_tests}.blood`, `pgwire/fixtures/{libpq_catalog_diff.c,postgresjs_default_driver.mjs,ruby_pg_typemap.rb}`, `docs/pgwire.md`, `spec/support.md`, `ROADMAP.md` and `CHANGELOG.md`.

1. Add a static, read-only `pg_catalog.pg_type` projection module (`pgwire/catalog.blood`) matching **exactly two** normalized SQL patterns (ASCII lowercased, `pg_catalog.` schema prefixes removed, whitespace collapsed, one trailing `;` stripped, SQL length capped at 64 KiB): `postgres.js` `src/types.js` `fetched` domain/array loader query (kind 1, returning the exact 5 `information_schema` domain rows measured on PG 18.6 with labels `oid, element, delimiter, base, kind` and `RowDescription` OIDs `[23, 23, 25, 23, 25]`, tag `SELECT 5`) and Ruby `pg` `PG::BasicTypeRegistry::CoderMapsBundle` `pg_type JOIN pg_proc` query (kind 2, returning 15 static rows covering Ruby default encoders and HC result OIDs whose `(oid, typname, typelem, typdelim, proname)` tuples match PG 18.6 values for those OIDs, labels `oid, typname, typelem, typdelim, typinput`, OIDs `[20, 25, 20, 25, 25]`, tag `SELECT 15`). Every other `pg_catalog` query must not match and must continue to fail through the normal engine path.
2. Integrate into simple `Q` (standalone single statement before `pg_scan_script`/`pg_lex_sql` so `::` casts in the allowlisted text do not fail lexing, with `25P02` in failed transactions) and extended `Parse`/`Bind`/`Describe`/`Execute`/`Sync` (`Parse` interception before `pg_scan_script` with `42P05`/`PG_MAX_STMTS` limits via `pg_put_statement` and `25P02` in failed tx; `Describe('S')` `t`+`T`; `Describe('P')` `T` with negotiated format validation; `Execute` via `pg_catalog` arm setting cached rows and deterministic OIDs/formats then using shared `max_rows`/`PortalSuspended` row emission and `pg_ensure_writable(s, true, .Query)` for `25P02` and read-only allowance). Binary format `1` on kind 1 `int4` (`23`) OIDs refused `0A000` via `pg_check_result_formats`; kind 2 supports binary `0` and `1`. Named catalog prepared statements invalidated by `DISCARD ALL`/`DEALLOCATE` like other prepared statements.
3. Add unit/session tests on both stores (`pgwire/catalog_tests.blood`) for matcher positives/negatives, exact labels/OIDs/tags/row values, extended `Describe`/`Execute` portal suspension, binary format 1 on kind 2 and `0A000` on kind 1, `25P02` failed-tx and `Sync` recovery, read-only tx, non-allowlisted `pg_catalog` rejection (`42601`) with session health, and `DISCARD ALL` invalidation (`26000`).
4. Add PG 18 differential `libpq_catalog_diff.c` (disposable `postgres:18` label `hc.owner=pg18-diff-n12`, durability `on` verified, random password, cleanup verified) run on both journal and page stores: 10 strict cases (simple and extended `fetched` exact label/ftype/value/tag equality vs live PG; 2 whitespace/schema/`;` variants; simple and extended `CoderMapsBundle` 15 rows matching PG's filtered `pg_type JOIN pg_proc` reference query on those 15 OIDs cell-for-cell; both queries in `BEGIN READ ONLY`; failed-tx `25P02`/`PQTRANS_INERROR` parity; named prepared catalog statement `Execute` + `DISCARD ALL` `26000` invalidation) plus 1 explicitly asserted expected divergence (non-allowlisted `SELECT oid, typname FROM pg_catalog.pg_type WHERE oid = 16` returns 1 row on PG vs fails `42601` cleanly on HC with session still healthy). Also run live offline-cached `postgres.js` 4.4.0 default `fetch_types: true` driver (`postgresjs_default_driver.mjs`, both `prepare` modes and `Pool` concurrency, transactions/savepoints, redacted `23505`) and Ruby `pg` 1.7.1 basic type-map driver (`ruby_pg_typemap.rb`, all three `BasicTypeMap*` constructors, `BasicTypeMapForResults`/`ForQueries` native typed decoding/encoding, `bytea` decoding, prepared statements, transaction rollback and savepoint `23505` recovery) on both journal-backed and page-backed release `hc_pgwire` servers with durable reopen row-count checks.

**Verify** Blood 0.0.30 `blood check --frozen` and `blood lint --frozen` pass with 0 findings. Catalog differential reports **`CAT_DIFF_OK strict_cases=10 expected_divergences=1`** (`failures=0`) on each of journal and page stores against PostgreSQL 18 (`server_version_num` 180006, libpq 18.7), with container removal and `hc_pgwire` `SIGTERM` exit 0 verified. Driver markers `POSTGRESJS_DEFAULT_DRIVER_OK postgres_version=4.4.0 fetch_types_default=true prepare_both=true` and `RUBY_TYPEMAP_DRIVER_OK pg_version=1.7.1` pass on both stores. All three N12 tests pass 3 consecutive uncached native stress sweeps with zero leftover containers. N07's `pg_catalog.pg_class` expected divergence remains unchanged (covered in the full `pgwire` runs). `pgwire` suites pass **44/44 with 0 skips** (uncached) on both default and native engines. Full uncached (`BLOOD_NO_VERDICT_CACHE=1`) workspace suites pass **392 passed, 1 opt-in `HC_STUDIO_BROWSER` skip, 0 failed** (`393` picked) on both default and native.

**Stop** Only the two exact normalized catalog query strings are answered from static constants — this is **not** general `pg_catalog` implementation. Custom named `types` registration in `postgres.js` (requires `pg_namespace`/`pg_type_is_visible`), Rails ActiveRecord and ORM catalog introspection (`pg_attribute`, `pg_constraint`, `pg_class`, `information_schema`), and any non-allowlisted `pg_catalog.pg_type` query still fail cleanly. Static `CoderMapsBundle` rows include Ruby default encoder types (`timestamptz`, `date`, `numeric`, `json`, `inet`) whose SQL types Hemocortex's engine does not support (using those encoders to send values still fails normal parameter/engine validation). Integer result OIDs on user tables remain `20` (`INT8`); kind 1's `int4` (`23`) columns only support text result format `0` (`0A000` on binary `1`). Loopback trust only, durability settings, SQLite default and R01/R04 unchanged.

## V01 Map Blood’s SQL interface to Hemocortex

**Requires** F02 N03

**Files** In `vamp_hemocortex`, `package.blood`, `adapter.blood`, `values.blood`, `errors.blood`, `adapter_tests.blood` and `README.md`.

1. Confirm the interface with `blood show sql.Db sql.Dialect sql.Val sql.Error` in a consuming workspace. Propose `.Postgres` solely to select the supported SQL builder syntax. Identify the provider and deployment mode separately. Document the exact subset and disable unsupported dialect-specific helpers.
2. Implement an embedded provider and a client provider. Translate parameters, typed rows, column order, changes and error categories without string interpolation. Enforce result limits before returning owned rows. Start with uncached execution.
3. Map transaction ownership and read-only rules. Distinguish a retryable pre-commit conflict from a lost commit response. Since `sql.Error` lacks an explicit unknown outcome, use a documented non-retryable mapping and retain a typed diagnostic with the operation ID for reconciliation.

**Verify** Exercise both provider layers with nullable UTF-8, apostrophes, booleans, integers beyond 32 bits, byte values and `RETURNING`. Confirm error mappings for duplicate and orphan rows. Simulate a dropped commit response and prove the SQL retry helper cannot replay it automatically.

**Stop** Do not introduce SQLite or PostgreSQL as a hidden execution dependency. Do not claim PostgreSQL server compatibility from the dialect flag.

## V02 Support migrations, rollback and event delivery

**Requires** V01

**Files** In `vamp_hemocortex`, `transactions.blood`, `migrations_tests.blood`, `transaction_tests.blood` and `test/fixtures.blood`.

1. Exercise the actual `sql.migrate` path. Support creation of the version ledger, ordered reads and bound checksum inserts. Serialize migrators. Commit each migration’s DDL and ledger update together.
2. Implement managed savepoints, rollback, release and failure handling. Cover script boundaries, sequential batch behavior, query budgets and nested `sql.InTx` scopes. Do not rely on private SQL package hooks.
3. Queue application events until the outer transaction succeeds. Discard rolled-back events. Reconcile an uncertain reply by reading a durable action record before accepting another action with the same identity.

**Verify** In both modes apply a migration twice and expect one application then zero. Change an applied checksum and require a mismatch. Interrupt between DDL and ledger insertion. Verify no partial schema. Roll back an inner write, release another and roll back the outer transaction. A later successful commit produces one visible change.

**Stop** Do not send public notifications during a retry or treat an event delivery failure as grounds to replay a committed mutation.

## V03 Select the same provider at every generated entry point

**Requires** V02

**Files** In `vampiric-web/framework`, `vamp/templates/app/{main.blood.in,config/workers.blood.in,db/migrations.blood.in}`, `vamp/db.blood`, `web/database.blood` and `test/provider_smoke_tests.blood`.

1. Generate one editable provider selection shared by boot, workers, tasks, database preparation, status and readiness. Preserve the current default for apps that omit the setting. Use explicit configuration for the embedded path or private server endpoint.
2. Replace SQLite-only catalog checks in the new path with actual Hemocortex schema inspection. A CLI migration releases embedded ownership before app startup. When a server owns the files, the CLI connects through it. Keep migration grants separate from normal requests.
3. Start two workers and a second client. Pass one engine handle to embedded workers or use bounded connections to the same server. Never open one independent store per request.

**Verify** Generate a disposable app and prepare it twice. Seed through the CLI, read through HTTP, write through one worker and read from another. Restart the app and verify the write. Repeat in both modes. Invalid configuration must fail explicitly. Regenerate the existing SQLite app and run its unchanged smoke tests.

**Stop** No implicit provider fallback or migration of existing application data.

## V04 Prove parity against the existing framework tests

**Requires** V03 N04

**Files** In `vampiric-web/framework`, `web/{database_tests,database_pg_tests}.blood`, `journal/test/{query_tests,transaction_tests}.blood`, proposed `test/hemocortex_fixture.blood` and `test/hemocortex_tests.blood`.

1. Extract shared expectations where appropriate. Keep provider-specific DDL and disposable fixture startup outside model code. Use native Blood tests, bounded timeouts and owned temporary directories.
2. Check the adapter contract, generated keys, exact 64-bit values, unique and foreign keys, stable paging, visibility changes, nested rollback, after-commit reads and connection recovery in both Hemocortex modes.
3. Re-run SQLite and explicitly enabled PostgreSQL cases. Record supported, failed and skipped cases. Preserve offline checks when external servers are unavailable.

**Verify** A prepared app returns rows 7 then 42 when titles tie. Withdrawing 7 changes both count and detail. Inner rollback preserves an outer write. Outer rollback publishes nothing. Confirm a requested provider suite fails if no matching cases run. Document actual revisions and command output.

**Stop** Do not weaken existing assertions to achieve parity. Track each gap by test name.

## V05 Install the adapter and generate all three examples

**Requires** V04 A07

**Files** In `vampiric-web/framework`, `vamp/{extensions,add_starters,commands,project}.blood`, `vamp/README.md` and `test/cli_smoke_tests.blood`. In `vamp_hemocortex`, release metadata and guide. In `vampiric.dev`, `site/ecosystem/catalog.json`.

1. Pin compatible engine, adapter, framework and app revisions. Verify tagged packages from clean consumers. Keep the five project releases acyclic by pinning the CLI’s example sources separately from the framework libraries the apps consume.
2. Implement the proposed `vamp add hemocortex` and `vamp new my_app --example nightwire --database hemocortex` flows. Repeat for Coven and Fangmates. Show dependencies, capabilities and config changes in a preview. Preserve local edits, support repeated setup and leave a usable prior state on failure.
3. Teach a generated example to switch modes through configuration. Document the exact setup, migration and launch commands only after verification. Add the tagged extension to the site’s catalog and test its generated instructions.

**Verify** Begin outside all source trees. Create each example, prepare it, serve a page and replay one action per mode. Compare with the independent app checkout. Test an unavailable dependency, conflicting local edits, a second installation and a plain generated app without the extension.

**Stop** These CLI spellings are proposals. Keep them out of current user instructions until the corresponding command and release tests pass.
