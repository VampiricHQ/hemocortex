# Loopback PostgreSQL v3 endpoint (`hc_pgwire`)

[SQL subset](../spec/sql.md) · [Support limits](../spec/support.md) · [Server (protocol v1)](../server/README.md) · [Outcomes](../spec/outcomes.md)

Hemocortex has an opt-in PostgreSQL v3.0 wire-protocol adapter so local tools such as `psql` can talk to a Hemocortex store without the native Hemocortex client (`hc_client`). It is a translation layer over the existing Hemocortex SQL engine, transaction manager and store. It is not PostgreSQL, and it does not embed PostgreSQL.

The adapter does **not** change the Vampiric database default (SQLite remains the default), does not change journal durability settings, and does not satisfy any R01 or R04 adoption gate. The native Hemocortex server and client (`hc_server` + `hc_client`, [protocol v1](../spec/protocol.md)) are unchanged and remain separate binaries.

## Security boundary and ownership

Read this before running the binary on a shared machine.

- **IPv4 loopback only.** The listener binds to `127.0.0.1` and exposes no configuration for non-loopback addresses.
- **No TLS and no password authentication.** `SSLRequest` and `GSSENCRequest` are answered with `'N'` (unencrypted), and every startup message receives `AuthenticationOk` ("trust"). Any process that can reach the loopback port gets full read and write SQL access to the store.
- **Do not forward or expose the port.** Do not publish it on container bridges, reverse-proxy it, or forward it with SSH or TCP relays to untrusted networks. Remote or multi-user exposure is unsupported until a dedicated authenticated/TLS transport exists.
- **`user` and `database` startup values are labels, not credentials or database selectors.** `user` is reported in `session_authorization` and checked only for length (1–128 bytes). `database` is accepted for client compatibility (up to 128 bytes) and ignored: the endpoint always serves the single store given on the command line.
- **One exclusive store owner.** `hc_pgwire` opens the journal or page store with `hemocortex.Open` or `hemocortex.Paged`. Stop `hc_pgwire` cleanly before opening the same files with the embedded library, `hc_server`, or Studio. Never run two owners on the same files.
- **Durability is unchanged.** Journal-backed stores use the same logical journal (format 2 for new stores, three-sync protocol retained for existing format 1 journals), file and directory syncs, and transaction rules as embedded and protocol-v1 server modes. Page-backed stores use the experimental SQL page store and its page WAL. See [format](../spec/format.md) and [write reliability](../spec/write-reliability.md). Physical power-loss testing is still out of scope.

## Build and run the CLI

Requires Blood 0.0.30 (matching `workspace.blood`). From the repository root:

```sh
mkdir -p tmp
blood build hc_pgwire_cli.main --release --frozen -o tmp/hc_pgwire
```

Usage:

```text
hc_pgwire <journal-path> <port>
hc_pgwire --pages|--create-pages <directory> <identity> <port>
hc_pgwire --version [--json]
```

| Mode | Arguments | Behavior |
| --- | --- | --- |
| Logical journal | `hc_pgwire app.hcx 55432` | Opens or creates journal `app.hcx` (keep `app.hcx.head` beside it). |
| Page store, create | `hc_pgwire --create-pages ./pages 314 0` | Creates the page-backed store in `./pages` with non-zero identity `314` and listens on an OS-assigned port (`0`). |
| Page store, reopen | `hc_pgwire --pages ./pages 314 55433` | Opens existing page store `./pages` only if its identity matches `314`. A wrong identity fails without serving or modifying data. |
| Version | `hc_pgwire --version` or `hc_pgwire --version --json` | Prints `hemocortex 0.0.1` or a JSON object, then exits `0`. |

Rules and exit codes:

- `port` must parse as an unsigned 16-bit integer (`0`–`65535`); `0` asks the OS for an ephemeral port. `identity` must be a non-zero `u64`.
- Invalid arguments (unknown flags, wrong argument counts, non-numeric/out-of-range port, zero page identity, or flags after `--version` other than a lone `--json`) print usage to stderr and exit with status **`2`** before opening or creating any store.
- Runtime open or startup failure (wrong page identity, unreadable store, bind failure, invalid `ServerConfig`) exits with status **`1`** and writes a diagnostic to stderr.
- After recovery and `listen()` succeed, stdout prints exactly one readiness line:
  ```text
  READY 127.0.0.1:<actual-port> <hemocortex-version> <pid>
  ```
- **Graceful shutdown:** `SIGINT` or `SIGTERM` stops accepting new connections, rolls back uncommitted client transactions, closes the store and listener, and exits with status **`0`**. Workers waiting on database replies or socket writes poll the stop flag on 1–2 ms slices and frame/startup reads check it on their read slices, so shutdown does not block on idle or unresponsive sockets. Stop with Ctrl+C or `SIGTERM`, never by deleting `.head` files.
- **Crash behavior:** `SIGKILL` or a process crash abandons open transactions; acknowledged committed transactions recover on the next open. Recovery and crash handoff are covered by native process tests with `psql`.

Example session with PostgreSQL's client:

```sh
PGCONNECT_TIMEOUT=5 psql "host=127.0.0.1 port=55432 user=alice dbname=appdb sslmode=disable" \
  -c "CREATE TABLE notes (id INTEGER PRIMARY KEY, body TEXT NOT NULL)" \
  -c "INSERT INTO notes VALUES (1, 'alpha'), (2, 'beta')"
psql "host=127.0.0.1 port=55432 user=alice dbname=appdb sslmode=disable"
```

`psql` default SSL negotiation also works: it sends `SSLRequest`, receives `'N'`, and continues on the same socket in cleartext. `PGPASSWORD` is not needed and is ignored by libpq after `AuthenticationOk`. Pass `-w` in scripts so `psql` never prompts for a password.

## Embedding in a Blood host (`hc_pgwire` library)

Package `pgwire/` is the `hc_pgwire` library. Package `pgwire_cli/` is the thin `hc_pgwire_cli.main` entry point. A host that already owns signal handling or lifecycle control can call the managed entry points instead of the signal-owning ones:

- `serve_file(path, config)` and `serve_pages(path, identity, create, config)` — handle `SIGINT`/`SIGTERM` themselves, print the `READY` line to stdout, and run until signaled.
- `serve_managed_file(path, ports: std.sync.Channel<u16>, stop: std.sync.Atomic<bool>, config = ...)` and `serve_managed_pages(path, identity, create, ports, stop, config = ...)` — push the bound port onto `ports` via `try_send` (use channel capacity >= 1) and run until `stop.load(.SeqCst)` becomes `true` or a fatal server error occurs. They do not install process signal handlers and do not print `READY`. Both `ports` and `stop` (`std.sync.Atomic.new<bool>(false)`) are `Shareable` and borrowed across a scoped `fork`, so the host stops the server with `stop.store(true, .SeqCst)` and joins the forked task before reopening the store. See `pgwire/server_tests.blood` for working callers.

`ServerConfig` (`Copy`):

| Field | Default | Allowed range | Meaning |
| --- | --- | --- | --- |
| `port` | `0` | `0`–`65535` (`u16`) | Loopback TCP port (`0` = ephemeral). |
| `max_clients` | `16` | `1`–`64` | Maximum concurrent sessions with an open database session. |
| `idle_timeout_ms` | `60_000` | `100`–`3_600_000` | Connection-level socket idle limit: close an idle connection after this many ms without an inbound frame header. Distinct from the session GUC `idle_in_transaction_session_timeout` (see below). |
| `max_frame_bytes` | `4_194_304` | `4_096`–`16_777_216` | Maximum frontend frame length field (excluding the 1-byte tag). |

When `max_clients` sessions are active, additional startup attempts receive `ErrorResponse` SQLSTATE `53300` ("too many clients") and are closed; already-connected clients are unaffected. Idle-timeout disconnects and abrupt client disconnects roll back any open transaction on the database-owner task before releasing the session slot.

## Architecture and transaction model

One task in the server process owns `sql.Db` and every `hemocortex.Session`. Socket worker tasks only read and write TCP frames, decode startup packets, and handle `CancelRequest`. Engine transactions bind to the task that opened them, so all statement execution, `BEGIN`, `COMMIT`, `ROLLBACK` and savepoint operations for every client run on that single database-owner task. Clients are isolated by separate `hemocortex.Session` handles and snapshots, while commits serialize through the engine's normal writer rules.

### Implicit and explicit transactions

- **Autocommit:** A single SQL statement outside a transaction block commits on success and rolls back on error before `ReadyForQuery` (`I`).
- **Multi-statement simple `Query`:** When a `Q` message contains more than one semicolon-separated statement (and the session is not already in an explicit transaction), the statements run in one implicit engine transaction. If a statement fails, remaining statements in that `Q` are skipped, the implicit transaction is rolled back, an `ErrorResponse` is sent, and `ReadyForQuery` reports `'I'`. An empty or whitespace/comment-only `Q` returns `EmptyQueryResponse` and `ReadyForQuery` without running SQL.
- **Extended-protocol pipeline:** In extended mode (`Parse`/`Bind`/`Describe`/`Execute`), statements outside an explicit `BEGIN` run inside an implicit transaction that stays open until **`Sync`**, matching PostgreSQL's implicit transaction block semantics. `Flush` does not settle it; `Sync` commits it (or rolls it back if any statement since the last `Sync` failed).
- **Explicit `BEGIN` and read-only modes:** `BEGIN`, `BEGIN WORK`, `BEGIN TRANSACTION`, and `START TRANSACTION` support optional `READ ONLY` or `READ WRITE` and/or `ISOLATION LEVEL SERIALIZABLE` (any other isolation level fails `0A000`). Without an explicit `READ ONLY`/`READ WRITE` option, `BEGIN` inherits the session's `default_transaction_read_only` GUC (`SET default_transaction_read_only` or `SET SESSION CHARACTERISTICS AS TRANSACTION`); explicit `READ WRITE` overrides an `on` default. Read-only mode is enforced at the adapter layer (`pg_ensure_writable` rejects non-`Query` SQL with SQLSTATE `25006`) over an engine `.Deferred` snapshot handle so **`SET TRANSACTION READ ONLY` / `READ WRITE` can switch mode dynamically inside the open transaction**, matching PostgreSQL 18 behavior (snapshot semantics unchanged; writes only happen once mode is read-write). Once in an explicit transaction, `ReadyForQuery` reports `'T'` (or `'E'` after a failure). `SET SESSION CHARACTERISTICS` changes defaults for **subsequent** transactions only (even when issued inside an open transaction block).
- **Failed explicit transactions:** After any non-fatal statement error inside an explicit transaction, the transaction enters the aborted state (`ReadyForQuery` `'E'`). Ordinary SQL and non-recovery control statements fail with `25P02` until recovery. Matching PostgreSQL 18's extended-protocol behavior, **`ROLLBACK`, `ROLLBACK TO [SAVEPOINT] name`, and `COMMIT` are permitted through extended `Parse`/`Bind`/`Execute` (and simple `Query`) while failed**: `ROLLBACK` rolls back to idle (`'I'`); `COMMIT` on a failed transaction rolls back and completes with `CommandComplete` tag **`ROLLBACK`** (`'I'`); `ROLLBACK TO SAVEPOINT` rolls back to the savepoint and returns the transaction to `'T'` (`PQTRANS_INTRANS`), clearing the failed state so subsequent statements can run. Non-recovery controls such as `SAVEPOINT` or `SET` in a failed transaction fail `25P02`.
- **Transaction warnings (`NoticeResponse`):** Idle `COMMIT` and idle `ROLLBACK` (outside any transaction block) complete with their normal tags and emit a `WARNING` `NoticeResponse` with SQLSTATE `25P01` and message `there is no transaction in progress`; nested `BEGIN` inside an explicit transaction is a no-op with tag `BEGIN` and emits SQLSTATE `25001` (`there is already a transaction in progress`) — matching PostgreSQL 18 notices verified via libpq `PQsetNoticeReceiver`.
- **Savepoints (including read-only transactions):** `SAVEPOINT name`, `ROLLBACK TO [SAVEPOINT] name`, and `RELEASE [SAVEPOINT] name` map to Hemocortex engine savepoints. Limits: at most **16** active savepoints per session (`54000` above that); names follow engine rules; rolling back to a savepoint discards later savepoints; unknown names fail with `3B001`. Matching PostgreSQL 18, **savepoints are allowed inside read-only transactions**: writes still fail `25006`, and `ROLLBACK TO SAVEPOINT` recovers the transaction to `'T'` while keeping `transaction_read_only` on. `RELEASE` is never a commit.
- **Commit conflict (`Busy` at commit):** Mapped to `40001` (`serialization_failure`) with a static retry hint. The failed explicit transaction rolls back its engine handle or transitions to failed state as reported by the engine; the caller must issue `ROLLBACK` if `'E'` and retry the whole transaction. Nothing is retried automatically. Busy refusal during statement execution maps to `55P03` (`lock_not_available`).
- **Unknown commit outcome:** If the engine reports `.Unknown` (commit acknowledgement uncertain, e.g. an injected post-commit connection failure), the session sends `40003` with a non-retry hint ("Reconnect and reconcile..."), **closes the connection**, and resets its internal session handle without replaying the commit. Clients must reconnect and read durable rows before deciding whether to re-apply a write. See [outcomes](../spec/outcomes.md).

## Session control and SQL surface

SQL execution delegates to the Hemocortex SQL parser and engine; the exact accepted SQL shapes are those in [spec/sql.md](../spec/sql.md) (subject to the adapter's stricter single-statement and parameter rules below). The adapter adds PostgreSQL session-control syntax around that engine:

| Group | Accepted syntax | Notes and limits |
| --- | --- | --- |
| Transaction control | `BEGIN` [`WORK`\|`TRANSACTION`] [options], `START TRANSACTION` [options], `COMMIT` [`WORK`\|`TRANSACTION`], `END` [`WORK`\|`TRANSACTION`], `ROLLBACK` [`WORK`\|`TRANSACTION`], `ROLLBACK` [`WORK`\|`TRANSACTION`] `TO` [`SAVEPOINT`] `name`, `SET TRANSACTION ...`, `SET SESSION CHARACTERISTICS AS TRANSACTION ...` | Transaction options: `ISOLATION LEVEL SERIALIZABLE` (or omit), `READ ONLY`, `READ WRITE`. `COMMIT AND CHAIN` rejected (`0A000`); `ROLLBACK AND CHAIN` and `ABORT` rejected (`42601`); non-serializable isolation levels (`READ COMMITTED`, `REPEATABLE READ`) rejected (`0A000`). `SET TRANSACTION` inside an open transaction sets current `READ ONLY`/`READ WRITE` mode; outside a transaction block it is a no-op with tag `SET` and `WARNING` notice `25P01` (`SET TRANSACTION can only be used in transaction blocks`) — verified against PostgreSQL 18. `SET SESSION CHARACTERISTICS AS TRANSACTION` sets session default for subsequent transactions. |
| Savepoints | `SAVEPOINT name`, `ROLLBACK TO [SAVEPOINT] name`, `RELEASE [SAVEPOINT] name` | `name` is a word or quoted identifier up to 128 bytes (`42602` if longer). Max 16 active (`54000`); missing name `3B001`; allowed in read-only transactions (writes inside them fail `25006`). |
| `SET` | `SET [SESSION] name {=\|TO} value`, `SET TIME ZONE value`, `SET NAMES 'UTF8'`, plus negative/positive signed numeric values | Supported `name`s (case-insensitive): `client_encoding` (`UTF8`/`UTF-8`), `standard_conforming_strings` (`on`/`true`), `time_zone` (`UTC`/`+00:00`), `datestyle` (`ISO`/`ISO, MDY`), `application_name` (≤128 bytes, no NUL, emits `ParameterStatus`), `default_transaction_read_only` (GUC booleans `on`/`off`/`true`/`false`/`yes`/`no`/`1`/`0`/`t`/`f` case-insensitive; invalid values fail `22023`), `idle_in_transaction_session_timeout` (integer `0`–`2147483647` ms with optional `ms`/`s` suffix; `0` disables; default `0`; invalid/negative/overflow fail `22023` like PostgreSQL). Unsupported names fail `42704`; wrong fixed string values fail `0A000`. `SET LOCAL name = value` supported inside an explicit transaction block (transactional local GUC override — see [Transactional GUC semantics](#transactional-guc-semantics)); outside an explicit transaction block `SET LOCAL` is a no-op with `SET` tag and `25P01` warning notice (`SET LOCAL can only be used in transaction blocks`). `SET ROLE` and `SET SESSION AUTHORIZATION` fail `0A000`. |
| `RESET` | `RESET ALL` or `RESET name` for the seven `SET` names above (`RESET *` is not accepted) | Resets named parameter to default (`application_name` → `""` with `ParameterStatus` if changed, `default_transaction_read_only` → `off`, `idle_in_transaction_session_timeout` → `0`; fixed values already at defaults). `RESET ALL` resets all of these together. Unknown `name` fails `42704`. |
| `SHOW` | `SHOW name` for the six session GUCs `default_transaction_read_only`, `transaction_read_only`, `idle_in_transaction_session_timeout` (formatted `0`, `250ms`, `1s`, `1min`), `client_encoding`, `standard_conforming_strings`, `application_name`; `SHOW COLUMNS` delegates to engine | Returns one column (label = GUC name, OID `25` `TEXT`) and `CommandComplete` tag `SHOW`, supported in both simple and extended protocol. `SHOW COLUMNS` uses engine catalog query. Other PostgreSQL `SHOW` names (`SHOW server_version`, `SHOW TimeZone`, etc.) are not specially handled and fail through the engine (`42601`). |
| `DEALLOCATE` | `DEALLOCATE [PREPARE] name` or `DEALLOCATE [PREPARE] ALL` | `DEALLOCATE name` completes with tag `DEALLOCATE`; `DEALLOCATE ALL` with tag `DEALLOCATE ALL` (matching PostgreSQL). Drops wire-protocol prepared statements and their bound portals (`26000` on later `Bind`/`Describe`/`Execute`/`PQexecPrepared`); `DEALLOCATE` does not affect `application_name` or other GUCs. Allowed inside transaction blocks (`25P02` in failed transactions); unknown name fails `26000`, bare `DEALLOCATE` fails `42601`, `DEALLOCATE ""` fails `26000`. SQL `PREPARE`/`EXECUTE` commands are unsupported. |
| `DISCARD` | `DISCARD ALL` | Only `ALL` (`0A000` otherwise). Outside a transaction block clears prepared statements and portals **and runs `RESET ALL`** (resets `application_name` to `""` emitting `ParameterStatus` if changed, `default_transaction_read_only` → `off`, `idle_in_transaction_session_timeout` → `0`). Inside a non-failed transaction block fails **`25001`** (`DISCARD ALL cannot run inside a transaction block`); inside a failed transaction block fails **`25P02`** — all verified differentially against PostgreSQL 18. |
| Schema & SQL | Hemocortex SQL (`SELECT`, `INSERT`, `UPDATE`, `DELETE`, `CREATE TABLE`, `CREATE INDEX`, `ALTER ...`, `DROP ...`, `SHOW COLUMNS` per engine grammar) | Engine SQL subset unchanged; `SHOW COLUMNS` is engine's catalog query (9 columns). |
| Not supported | `COPY` (SQL or `CopyIn`/`CopyOut` messages), logical/physical replication (`replication` startup key other than `false`/`off`/`0`), `SET ROLE`, `SET SESSION AUTHORIZATION`, `LISTEN`/`NOTIFY`, `PREPARE`/`EXECUTE` SQL commands beyond the wire protocol, multi-command `Parse`, `FunctionCall` (`F`), password messages | Rejected with `0A000`, `42601` or `08P01` depending on layer. |

### Transactional GUC semantics

PostgreSQL treats `SET`/`RESET` (with or without `SESSION`) inside a transaction as **transactional** (reverted on `ROLLBACK`), while `SET LOCAL` lasts only until transaction end even on `COMMIT`. `hc_pgwire` implements these exact PostgreSQL 18 rules (verified differentially against PostgreSQL 18 and from Python `psycopg` and Node `node-postgres` drivers):

- Tracked session GUCs: `application_name`, `default_transaction_read_only` and `idle_in_transaction_session_timeout` (the other four supported `SET` GUCs only accept fixed values already at their defaults, so nothing changes to revert).
- **Two snapshots per open engine transaction** (explicit `BEGIN` or implicit pipeline/multi-statement transaction):
  - `guc_tx_base` = pre-transaction GUC values, captured when the engine transaction starts (not re-captured when an implicit transaction is promoted by `BEGIN`).
  - `guc_tx_commit` = transaction commit-target values, initialized to `guc_tx_base` and updated by every plain `SET`/`RESET` on a tracked field (which also clears that field's `local_mask` bit).
  - `guc_local_mask` tracks fields most recently set with `SET LOCAL` since their last plain `SET`/`RESET`.
- **On `COMMIT`** (explicit commit or clean implicit pipeline settle at `Sync`): fields whose `local_mask` bit is set revert to `guc_tx_commit` (the most recent plain `SET` value in this transaction, or the entry value if no plain `SET` occurred), while plain `SET` values persist. This matches PostgreSQL's exact behavior on both `SET LOCAL` → `SET` (persists plain `SET`) and `SET` → `SET LOCAL` (keeps the earlier plain `SET` value, reverting `SET LOCAL` — verified against PG 18).
- **On `ROLLBACK`** (explicit `ROLLBACK`, `COMMIT` on a failed transaction which rolls back, failed multi-statement simple `Q` implicit block, failed extended pipeline rollback at `Sync`, and failed implicit commit conflict at `Sync`): all three tracked GUCs revert to `guc_tx_base` (pre-transaction values).
- **Immediate GUC restore on entering failed state:** when a statement fails inside an explicit transaction (`s.failed` transitions false → true), PostgreSQL immediately aborts the transaction's GUC stack back to pre-transaction values. `hc_pgwire` restores `guc_tx_base` at that transition (both simple `Q` and extended error paths) and emits `ParameterStatus("application_name", ...)` whenever `application_name` reverts (`COMMIT`, `ROLLBACK` and `ROLLBACK TO SAVEPOINT` also emit `ParameterStatus` if `application_name` changes, so libpq's `PQparameterStatus` stays consistent).
- **Savepoints:** each savepoint stores `(guc_active, guc_commit, guc_local_mask)`. `ROLLBACK TO SAVEPOINT` restores all three from the savepoint snapshot (and clears `failed`); `RELEASE SAVEPOINT` keeps current `guc_local_mask` and active values so inner `SET LOCAL` changes merge into the outer transaction's local state and still revert at outer `COMMIT` (matching PostgreSQL).
- **`SET LOCAL` outside an explicit transaction block:** returns `SET` tag and emits `NoticeResponse` SQLSTATE `25P01` with message `SET LOCAL can only be used in transaction blocks` (warning no-op — PostgreSQL checks explicit transaction blocks, not implicit pipeline blocks, for `SET LOCAL`). Non-`LOCAL` `SET`/`RESET` via extended `Execute` still runs inside the pipeline's implicit transaction block (`pg_ensure_implicit`) so GUC changes group and roll back with that pipeline.
- **`SHOW` in failed transactions:** rejected with `25P02` like PostgreSQL 18 (measured with `PQexecParams("SHOW default_transaction_read_only")` on PG 18.6; corrects N08's temporary exemption that had allowed `SHOW` in failed transactions). Invalid `SET` values still validate before mutating state so a rejected `SET` never corrupts GUC values or the local mask.

### Idle-in-transaction timeout (`idle_in_transaction_session_timeout`)

- Session GUC in **milliseconds** (`0`–`2147483647`, default `0` = disabled — same range and default as PostgreSQL 18; accepts plain integers and `ms`/`s` unit suffixes). `SHOW idle_in_transaction_session_timeout` formats like PostgreSQL (`0` → `"0"`, `250` → `"250ms"`, `1000`/`1s` → `"1s"`, `60000` → `"1min"`). Invalid strings, negative numbers or overflow fail with `22023` (`invalid_parameter_value`), and the session remains usable.
- Enforced by the database-owner task (`T_db`) on its 1 ms idle loop: each slot tracks the completion time of its last client request (`last_active_ns`). A timeout applies **only while the session has an open explicit transaction** (`s.explicit_tx`); an idle session in autocommit is never terminated by this GUC. Query execution time itself does not count toward idle time (`last_active_ns` updates after statement handling completes).
- On expiry, `T_db` sets the connection's `close_flag` atomic and disposes the session (rolling back its open engine transaction before releasing the slot), and the socket worker — polling `close_flag` on its 2 ms read slices — sends the exact PostgreSQL FATAL `ErrorResponse` (`S=FATAL`, `V=FATAL`, `C=25P03`, `M="terminating connection due to idle-in-transaction timeout"`) and closes the TCP socket. Other sessions and the server are unaffected.
- Verified differentially against real PostgreSQL 18: timeout at `300 ms` fired `25P03` `FATAL` with the same message and rolled back uncommitted rows on both servers (committed rows identical after reconnect); traffic every `250 ms` inside a transaction with a `600 ms` timeout never timed out on either server (all rows committed); and `timeout = 0` never timed out.

Placeholders in SQL text use **PostgreSQL `$1`, `$2`, ...** numbering (matching Blood's `sql.Dialect.Postgres` placeholder style used by Hemocortex). Simple `Query` rejects any `$n` parameters with `42P18`; bind parameters through the extended protocol (`Parse` + `Bind`).

## Startup parameters and backend status

Pre-startup packets:

- `SSLRequest` (`80877103`) and `GSSENCRequest` (`80877104`): length must be 8 bytes; answered `'N'`, then startup reading continues on the same connection.
- `CancelRequest` (`80877102`): length must be exactly 16 bytes. Looked up in an in-memory `(backend_pid, secret_key)` table; a matching key increments that session's cancel counter. Wrong secrets or unknown/expired PIDs are silently ignored. No reply is sent and the cancel socket closes immediately.
- Startup message: protocol `196608` (3.0), maximum total length **10,000** bytes, NUL-terminated key/value pairs with no trailing bytes. Duplicate `user`, `database`, or `application_name` keys fail `08P01`.

Startup key policy:

| Key | Rule |
| --- | --- |
| `user` | Required, 1–128 bytes (`28000` if missing or wrong length). |
| `database` | Optional, up to 128 bytes (`22023` if longer). Informational only. |
| `application_name` | Optional, up to 128 bytes (`22023` if longer). Stored and reported in `ParameterStatus`. |
| `client_encoding` | Optional; only `UTF8` or `UTF-8` (`0A000` otherwise). |
| `replication` | Optional; only `false`, `off`, or `0` (`0A000` otherwise). |
| `DateStyle` / `datestyle` | Optional; only `ISO` or `ISO, MDY` (`0A000` otherwise). |
| `options` | Optional; must be empty (`0A000` if non-empty command-line overrides are requested). |
| Any other key | Rejected with `0A000` (e.g. libpq `TimeZone` or `search_path` startup overrides must not be passed at startup; `SET TimeZone` after connect works for `UTC`). |

`AuthenticationOk` is followed by `ParameterStatus` for `server_version` (`"16.0"` — a PostgreSQL-compatible major.minor label so libpq's `PQserverVersion()` is `160000` and drivers do not mistake the endpoint for a pre-7.3 server; **this is a protocol compatibility label, not PostgreSQL server equivalence**), `server_encoding` (`UTF8`), `client_encoding` (`UTF8`), `application_name`, `DateStyle` (`ISO`), `TimeZone` (`UTC`), `integer_datetimes` (`on`), `standard_conforming_strings` (`on`), `is_superuser` (`off`), `session_authorization` (`<user>`), `IntervalStyle` (`postgres`), plus `hemocortex_engine` (`hemocortex`) and `hemocortex_version` (`<hemocortex.version()>`, currently `0.0.1`) — **use `hemocortex_engine`/`hemocortex_version`, `hc_pgwire --version` or the `READY` line to identify the actual engine**, not `server_version` — then `BackendKeyData` and `ReadyForQuery('I')`.

## Extended query protocol, portals and types

Frontend tags handled: `Q`, `P`, `B`, `D` (`'S'` or `'P'`), `E`, `C` (`'S'` or `'P'`), `S`, `H`, `X`. Other tags fail with `08P01`.

- **Unnamed vs named statements/portals:** Both `""` and named handles are supported. The unnamed statement `""` is replaced on each unnamed `Parse` (dropping its existing portals and any existing unnamed `""` portal). The unnamed portal `""` is replaced on each unnamed `Bind`. Named handles are not replaced implicitly: re-using an open named statement name fails `42P05` (`duplicate_prepared_statement`) and re-using an open named portal name fails `42P03` (`duplicate_cursor`); `Close` or `DEALLOCATE` the old handle first.
- **`Close` (`'S'`/`'P'`) is idempotent per PostgreSQL wire protocol:** `Close('S', name)` closes the named statement and drops its bound portals; `Close('P', name)` closes only that portal. Closing a **missing** statement or portal still returns `CloseComplete` (`'3'`) with **no `ErrorResponse`** — verified against PostgreSQL 18 via `PQclosePrepared`/`PQclosePortal`. Executing, binding or describing a missing handle still fails `26000` (`invalid_sql_statement_name`) or `34000` (`invalid_cursor_name`); SQL `DEALLOCATE` of a missing name also still fails `26000`.
- **Statement and portal lifetime across transactions (verified against PostgreSQL 18):** named and unnamed prepared statements **survive** explicit `COMMIT` and `ROLLBACK` (including failed-transaction `ROLLBACK` and `COMMIT`→`ROLLBACK`), so `PQprepare`/`PQexecPrepared` can be reused across pooled transactions until `DEALLOCATE`, wire `Close` or `DISCARD ALL`. Portals **do not survive** explicit `COMMIT`/`ROLLBACK`: portals created inside the transaction are closed, and executing a named portal after commit/rollback fails with `34000`. `RESET ALL` resets GUCs only and **keeps** prepared statements (matching PostgreSQL's distinction from `DISCARD ALL`). `pg_isready` and pool reuse with `DISCARD ALL` between borrowers leave no `application_name` or GUC residue between tenants.

- **Limits per session:** at most **64** prepared statements (`PG_MAX_STMTS`, `54000`), **64** portals (`PG_MAX_PORTALS`, `54000`), and **1024** parameters (`PG_MAX_PARAMS`). One bound parameter value may be at most **1 MiB** (`54000`).
- **`Parse`:** At most one SQL statement (`42601` on multiple non-empty statements). Parameter OIDs in `Parse` may be omitted or must match the placeholder count (`08P01` otherwise). Only supported OIDs or `0` are accepted (`0A000` otherwise).
- **`Bind`:** Parameter format list must be empty (all text), length 1 (applies to all), or equal to parameter count (`08P01` otherwise; this and parameter-count mismatch are non-fatal `ERROR`s that recover at `Sync`). Result format list follows the same 0/1/N count rule.
- **Transaction/session control via extended protocol:** Allowed without parameters (`0A000` if `$n` placeholders appear in control statements). `DISCARD ALL` inside a non-failed transaction fails `25001` and inside a failed transaction fails `25P02`.
- **`Describe('S')`:** Sends `ParameterDescription` followed by `RowDescription` or `NoData`. `ParameterDescription` reports the **exact effective non-zero OIDs that `Bind` will use to decode parameters** (explicit `Parse` OIDs preserved; `0` OIDs resolved through context/catalog inference, falling back to `TEXT` `25`), so a client that chooses parameter encodings from `ParameterDescription` never disagrees with `Bind`. Row OIDs come from a read probe with **`NULL`** bound parameters (or, for `INSERT`/`UPDATE`/`DELETE ... RETURNING`, running the statement inside a savepoint or temporary transaction that is **always rolled back** so `Describe` has no durable side effects), resolved with the catalog-backed OID rules below so direct table columns report their column types even when the probe matches zero rows.
- **`Describe('P')` and execution caching:** Describing a portal runs its query with the portal's actual bound parameters (or side-effect-free rolled-back probe for `DML RETURNING`), records column names/OIDs and negotiated result formats, and caches the returned rows. Subsequent `Execute` calls on that portal stream from the cached rows without re-running the query (except `.Exec` statements that were never cached, which run once and record their completion tag). If `Describe('P')` fixed column OIDs before execution (for example `TEXT` for an integer column when a probe returned no rows), `Execute` formats values according to those recorded OIDs; `TEXT` encoding formats any scalar as UTF-8 text in both text format `0` and `TEXT` binary format `1`.
- **`Execute` and `max_rows`:** Executes (or resumes) the portal. When `max_rows > 0` and rows remain, sends that many `DataRow` frames followed by `PortalSuspended` (`s`) and keeps `next_row` for the next `Execute`. When all rows are sent, sends `CommandComplete` (`SELECT <n>`, `INSERT 0 <n>`, `UPDATE <n>`, `DELETE <n>`, etc.) and marks the portal done; executing a completed `.Exec` portal again returns its completion tag without re-running the write. Closing the portal (or `Sync` cleanup for unnamed handles per client `Close`) releases cached rows.
- **`Sync`:** Commits a clean implicit pipeline transaction (or rolls back a failed one) and emits `ReadyForQuery` with `'I'`, `'T'`, or `'E'`.
- **Error recovery:** Non-fatal errors (`severity = ERROR`, `close = false`) in extended messages set `skip_until_sync` and mark any open explicit transaction failed (or implicit transaction failed for `Sync` rollback). Messages other than `Sync`/`Flush`/`Terminate` are ignored until `Sync`, which clears `skip_until_sync` and replies `ReadyForQuery`. Protocol/framing violations (`close = true`, `severity = FATAL`, `08P01`) close the socket after `ErrorResponse`.

### Supported OIDs and formats

Type OIDs in `RowDescription` prefer actual result values and use catalog types when no values are present (Hemocortex integers are 64-bit, so integer OIDs are `20` `INT8`):

| Hemocortex value | Result OID | Result type name OID reported | Text format (`0`) | Binary result format (`1`) |
| --- | --- | --- | --- | --- |
| `Bool` | `16` (`BOOL`) | `16` | `t` or `f` | 1 byte (`1`/`0`) |
| `Int` (64-bit integer) | `20` (`INT8`) | `20` | decimal integer | 8-byte big-endian signed |
| `Real` (64-bit float) | `701` (`FLOAT8`) | `701` | decimal float | 8-byte IEEE-754 big-endian |
| `Bytes` | `17` (`BYTEA`) | `17` | PostgreSQL hex bytea (`\x...`) | raw bytes |
| `Text` | `25` (`TEXT`) | `25` | UTF-8 text | UTF-8 bytes |
| `Null` | column's resolved OID | — | SQL NULL (`-1` length) | SQL NULL (`-1` length) |

Important type notes for client drivers:

- Result integer columns always carry OID **`20` (`INT8`)**, never `INT4` (`23`) or `INT2` (`21`), even for columns declared `INTEGER`. Drivers that special-case `INT2`/`INT4` OIDs must also handle `INT8`.
- A result column's OID is resolved deterministically so `RowDescription` can never disagree with how non-null `DataRow` values are formatted: (1) if the column has non-null values of one consistent Hemocortex type, that value type's OID wins (`Bool`→`16`, `Int`→`20`, `Real`→`701`, `Bytes`→`17`, `Text`→`25`); (2) for columns with **zero non-null values** (zero rows, or every value `NULL`), a uniform catalog column type hint from a fresh `SHOW COLUMNS` lookup matched by output column label is used (`integer`→`20`, `boolean`→`16`, `real`→`701`, `bytes`→`17`, `text`→`25`); (3) mixed non-null value types or labels not uniquely typed in the catalog fall back to **`25` (`TEXT`)**. Therefore an empty `SELECT id, name, price, data FROM items` still reports `[20, 25, 701, 17]` (with `ok` boolean `16` in between when selected) and a `NULL`-only `BYTEA` column still reports `17`.
- Binary result format `1` is accepted only for OIDs `16` (bool), `20` (int8), `701` (float8), `17` (bytea) and `25` (text). Requesting binary format for other result OIDs fails `0A000`. When `Describe('P')` resolved a column to `TEXT` (`25`) before execution, binary `TEXT` format writes UTF-8 text bytes (which is standard for `TEXT` binary send).

Parameter OIDs accepted in `Parse` and `Bind` (explicit or inferred):

| OID | Type | Text input (`0`) | Binary input (`1`) |
| --- | --- | --- | --- |
| `0` (unspecified in `Parse`) | resolved before decode via inference, else `25` | parsed using the resolved OID (`25` for unresolved) | decoded using the resolved OID (`TEXT` binary = UTF-8 bytes for unresolved `0`) |
| `16` | bool | `t`, `true`, `1` or `f`, `false`, `0` (ASCII case-insensitive only; `22P02` otherwise) | exactly 1 byte, `0` or `1` (`22P03` otherwise) |
| `17` | bytea | hex format only, starting with `\x` followed by an even number of hex digits (`22P02` otherwise) | raw bytes |
| `20` | int8 | signed 64-bit decimal | 8-byte big-endian |
| `21` | int2 | signed integer checked to `-32768..32767` | 2-byte big-endian, range-checked |
| `23` | int4 | signed integer checked to `-2147483648..2147483647` | 4-byte big-endian, range-checked |
| `25`, `1043` | text, varchar | UTF-8 text | UTF-8 text |
| `700`, `701` | float4, float8 | finite/parseable float decimal | 4-byte or 8-byte IEEE-754 big-endian |

Parameter decode failure SQLSTATEs (all static messages, never echoing input):
- `22P02` (`invalid_text_representation`): malformed integer/decimal syntax, invalid boolean token, malformed `\x` bytea hex, or invalid parameter type/value reported by the engine during execution.
- `22P03` (`invalid_binary_representation`): wrong byte length for binary `bool`/`int2`/`int4`/`int8`/`float4`/`float8`, or binary boolean byte other than `0`/`1`.
- `22003` (numeric value out of range): `int8` decimal overflow, `int2`/`int4` range overflow, or non-finite (`NaN`/`Inf`) float input (text or binary) and non-finite result float values.
- `22021` (`character_not_in_repertoire`): non-UTF-8 bytes in a text/varchar parameter or boolean text parameter.

Unsupported parameter OIDs or binary format with OID `0` fail `0A000`. Result `.Ext` extension values (outside the scalar engine types) are rejected at formatting with `0A000`.

### Parameter OID inference when `Parse` specifies `0`

Both `Describe('S')` (`ParameterDescription`) and `Bind` call the same `pg_effective_param_oids` resolver when a SQL statement has any parameter OID `0`:

1. Explicit non-zero `Parse` OIDs are never overridden.
2. Otherwise the resolver reads **fresh catalog columns via `SHOW COLUMNS` on every inference call** (no stale cross-transaction cache) and infers from SQL context around `$n`: comparisons with literals and column neighbors, `LIMIT`/`OFFSET`, `LIKE`, and `INSERT INTO t [(cols...)] VALUES (...)` position-to-column mapping using target column types (`integer` → `20`/`INT8`, `boolean` → `16`, `real` → `701`, `bytes` → `17`, otherwise `25`). Cross-session `CREATE TABLE` and `ALTER TABLE ADD COLUMN` statements are immediately visible on the next `Parse`/`Describe`/`Bind`.
3. Any remaining unresolved parameter resolves to **`25` (`TEXT`)** — in both `ParameterDescription` and `Bind` decoding.

This inference is a convenience for common `psql`/driver statements, not full PostgreSQL type resolution. When in doubt, specify explicit parameter OIDs in `Parse`.

## Driver compatibility notes

Verified real client drivers against release `hc_pgwire` on loopback (all covered by automated tests in `pgwire/driver_tests.blood` and `pgwire/fixtures/`):

- **`psql` 18.7** (system libpq 18.7, `PQlibVersion` 180007): simple `Query`, `-c` multi-statement, default `SSLRequest` `'N'` negotiation, `\bind` extended parameters, `VERBOSITY=verbose` SQLSTATEs, multi-statement transactions and savepoints.
- **Compiled C libpq program** (`pgwire/fixtures/libpq_driver.c`, `libpq-fe.h` and `-lpq`, system libpq 18.7): `PQconnectdb` with default `sslmode=prefer`, `PQexecParams` with explicit OIDs and `resultFormat=1` binary results (binary `int8`/`float8`/`bool`/`bytea`/`text` verified byte for byte), `PQprepare`/`PQdescribePrepared`/`PQexecPrepared`, `PG_DIAG_SQLSTATE` `23505`/`25P02` and canary redaction, `PQtransactionStatus` transitions, savepoints, `COMMIT`→`ROLLBACK` tag on failed tx, live `PQgetCancel`/`PQcancel` on a slow read (`57014`, connection reusable afterwards) and idle `PQcancel` non-leakage. Verified `PQserverVersion() == 160000` and `hemocortex_engine`/`hemocortex_version` ParameterStatus.
- **Ruby `pg` 1.7.1** (`pgwire/fixtures/ruby_pg_driver.rb`, precompiled `pg` gem bundling **libpq 19.0** — `PG.library_version == 190000`): raw `PG.connect` with `sslmode=prefer`, `exec`, `exec_params`, `prepare`/`exec_prepared`/`DEALLOCATE`, bytea parameter via OID 0 inference and `ftype` 17 checks (including NULL-only and empty result columns), Ruby `transaction` block, savepoint recovery with `PG::UniqueViolation` SQLSTATE `23505` and `PQTRANS_INERROR`→`PQTRANS_INTRANS`, `COMMIT` on failed tx → `"ROLLBACK"`, live `c.cancel` from another thread during `async_exec` and `async_exec_params` (`PG::QueryCanceled`, SQLSTATE `57014`, session reusable and drained with `get_result`), and repeated idle `c.cancel` calls not affecting later simple or extended queries.
- **Bun 1.5.0 `Bun.SQL`** (`pgwire/fixtures/bun_driver.js`, non-libpq PostgreSQL wire client): `sql.unsafe` simple SQL, template-parameterized queries (`$n`), `sql.begin` interactive transactions committing on return and rolling back on thrown errors, duplicate key errors with `error.errno == "23505"` and redacted `error.message`, and typed results (`price` number, `ok` boolean). Bun maps `int8` (`20`) result OIDs to JS **strings** (`"1"`) to preserve 64-bit integer precision (standard PostgreSQL driver behavior for `int8`).

Known driver boundaries:

- **`node-postgres` (`pg` 8.23.1 with `pg-pool`) on Node.js 26** (`pgwire/fixtures/node_pg_driver.cjs` in `pgwire/cached_drivers_tests.blood`, pure-JavaScript non-libpq PostgreSQL wire client, staged offline from the local Bun package cache into a temporary `node_modules` by copying packages — zero network or global install): `Pool` with `max: 4` (20 concurrent queries multiplexed across pool connections with `totalCount <= 4` and `waitingCount == 0`), field OIDs `20, 25, 701, 16` (pg-types parses `int8` OID 20 to JS string `"1"`, `float8` to number, `bool` to boolean), `$1` extended parameters, **named prepared statement reuse** via `pg`'s per-client statement cache (`name` option reused with different values), borrowed-client transaction with `SAVEPOINT` / `23505` (`error.code`) / `ROLLBACK TO SAVEPOINT` recovery / `COMMIT`, `SET LOCAL` reverting after `COMMIT` (verified from this client too), `DISCARD ALL` resetting `application_name` to `""`, and a `pg_type` query failing cleanly with `code === "42703"` without breaking subsequent pool queries. `node_pg_driver.cjs` output: `NODE_PG_DRIVER_OK pg_version=8.23.1 pool_max=4`.
- **`postgres.js` (`postgres` 4.4.0) on Node.js 26** (`pgwire/fixtures/postgresjs_driver.mjs`, pure-JavaScript non-libpq wire client, staged offline from local Bun cache): tested with **`fetch_types: false`** (required so `postgres.js` does not query `pg_type` on startup) on **both `prepare: true` and `prepare: false` clients** — template parameter queries, typed results (`int8` as string `"1"`, `price` number `1.25`, `ok` boolean), `sql.begin` commit and rollback-on-throw, nested `sql.begin` (savepoints), and duplicate errors with `error.code === "23505"` and redacted `message` (`POSTGRESJS_DRIVER_OK postgres_version=4.4.0 prepare_both=true`). Default `fetch_types: true` is **not** supported because it queries `pg_catalog` type tables.
- **`psycopg` 3.3.11 (`psycopg` + `psycopg-binary` 3.3.11, `psycopg.pq.__impl__ == "binary"`) on Python 3.12.16** (`pgwire/fixtures/psycopg_driver.py`, staged offline via `PYTHONPATH` from local uv cache archives with `typing_extensions.py` — no install): exact Python native types (`int, str, float, bool`), `%s` placeholder translation to `$1` extended queries, `prepare=True` server-side prepared reuse, nested `conn.transaction()` savepoint rollback (`psycopg.errors.UniqueViolation`, `sqlstate == "23505"`), outer transaction rollback discarding prior uncommitted write, `conn.pipeline()` over libpq pipeline mode committing batches cleanly, `autocommit=False` implicit transactions with transactional `SET` rollback and `psycopg.errors.InFailedSqlTransaction` (`sqlstate == "25P02"`), and canary-free redacted error text (`PSYCOPG_DRIVER_OK psycopg_version=3.3.11 pq_impl=binary row_types=int,str,float,bool`). These cached-driver tests skip explicitly only on machines lacking the local package cache or Python 3.12 (0 skips on the qualification host).

- **`PG::BasicTypeMapForResults`, `PG::BasicTypeMapForQueries`, Rails ActiveRecord and ORM catalog introspection are not supported.** Constructing `PG::BasicTypeMapForResults.new(conn)` in Ruby `pg` queries `pg_catalog.pg_type` on startup and fails cleanly with `PG::UndefinedColumn` (`42703`) because `pg_catalog` is not implemented. Rails' PostgreSQL adapter likewise requires extensive `pg_catalog` reflection. Use raw `PG.connect`/`exec`/`exec_params`/`prepare` (or explicit hand-registered `PG::TypeMap` coders that do not query `pg_catalog`) for Ruby `pg` today. `node-postgres` (`pg`) and `postgres.js` (with `fetch_types: false`) are now tested directly (see above); Rails ActiveRecord and catalog-dependent type-map initialization remain unsupported. `postgres.js` default `fetch_types: true` queries `pg_type` and will fail unless disabled.
- Integer result columns report **`INT8` (`20`)**, never `INT4` (`23`) or `INT2` (`21`), even for columns declared `INTEGER`. Parameter OIDs `21`/`23` are accepted on `Bind` input, but result OIDs are `20` (or `16`/`701`/`17`/`25`).
- Parameters in simple `Query` (`$n` in `Q`) are rejected with `42P18`; use extended protocol (`exec_params`, `PQexecParams`, `\bind`, `Bun.SQL` templates).

## Cancellation semantics

Cancellation uses PostgreSQL's out-of-band `CancelRequest` on a separate connection with the target session's `BackendKeyData` `(pid, secret_key)`, with the same idle safety as PostgreSQL: **a cancel that arrives while a session is idle at `ReadyForQuery` is ignored and never cancels a later query.**

- Cancel packets are handled **on socket worker tasks** and touch only a per-session atomic `u64` state word — they never touch `sql.Db` or `T_db` and never block behind an executing query.
- That atomic word packs two flags plus a 62-bit cancel counter:
  - **`QUEUED`** (bit 62): set by a session's socket worker via CAS right after it reads a complete frontend frame and before enqueueing it to `T_db`; cleared on `T_db` at the atomic end of op-2 request handling.
  - **`EXEC`** (bit 63): set via CAS on `T_db` around `s.session.run(...)` inside `pg_run_sql` (so task/job identity for engine transaction ownership is unchanged), and cleared right after `session.run` returns.
  - A `CancelRequest` handler does a CAS loop: if both `QUEUED` and `EXEC` are `0`, it **returns without incrementing the counter** (idle cancel ignored). Otherwise it increments the low counter bits and returns.
- **Queued but not-yet-started SQL statements:** `pg_run_sql` enters by setting `EXEC` and reading the counter value. If that counter differs from the session's `cancel_applied` watermark (a cancel targeted work that was already `QUEUED`/`EXEC` before this statement started), it clears `EXEC` and fails immediately with `57014` before running engine SQL.
- **Actively executing SQL statements:** `pg_run_sql` runs `s.session.run` inside a child task scope watched by a helper task that cancels the scope's `CancelToken` if the counter advances past the entry value. Cooperative cancellation checkpoints in `engine/read_limits.blood` and `engine/sql_reads.blood` (`std.tasks.scope_cancelled()` at read scan, candidate-loop every 64 candidates, grouping every 64 groups, and result-emission every 64 ordinals) turn a cancelled read into `sql.Error.Timeout`, mapped to SQLSTATE `57014` ("canceling statement due to user request").
- **No leakage across command boundaries:** at the end of every `pg_run_sql` and again inside `PgSession.end_queued` (the CAS that clears `QUEUED` on `T_db` just before replying to the socket worker), `cancel_applied` is atomically advanced to the exact counter value at that CAS. Any cancel counted up to that transition is absorbed into the command that just completed; any cancel after that transition sees `QUEUED = 0` and is ignored. This holds for simple `Query` (`Q`), multi-statement `Query`, and extended `Execute` alike — no reliance on later protocol messages absorbing a leaked counter.
- **Writes, commits, syncs and rollbacks are never interrupted mid-operation.** Cancel checkpoints exist only in engine read loops, and non-SQL control statements (`COMMIT`, `ROLLBACK`, `SET`, etc.) do not run inside `pg_run_sql`'s cancellable scope.
- If a statement inside an explicit transaction is cancelled, normal transaction failure rules apply: transaction becomes `'E'` (`PQTRANS_INERROR`) and requires `ROLLBACK` (or `ROLLBACK TO SAVEPOINT`) before further commands. Inside an implicit extended-pipeline transaction, failure is rolled back at `Sync`.
- **Client-visible race allowance:** PostgreSQL's `PQcancel` documentation explicitly allows that a cancel racing a command not yet read/dequeued may complete normally instead of returning `57014`. In `hc_pgwire`, a cancel arriving before the socket worker marks the session `QUEUED` is ignored; once marked `QUEUED` it cancels that queued/running statement. Clients must always handle both outcomes of `PQcancel` on a query, just as against PostgreSQL.
- On the **BIR VM** (default non-native test engine), `std.tasks.scope_cancelled()` is always false, so an in-progress `session.run` read loop cannot be interrupted mid-scan; pre-start queued cancels (`enter_seq != cancel_applied`) still fail with `57014`, idle cancels are ignored, and `cancel_applied` advances after the run so no cancel ever leaks into a subsequent statement.

## SQLSTATE mapping and error redaction

`ErrorResponse` fields contain only static messages, fixed hints and codes. **SQL text, parameter values, and row contents are never included** in error `M` (message), `D` (detail) or `H` (hint) fields, even when a unique constraint fails on a canary string literal. `P` (position) is included for syntax errors.

| Condition | SQLSTATE | Severity / close | Notes |
| --- | --- | --- | --- |
| Engine `UniqueViolation` | `23505` | `ERROR` | `duplicate key value violates a unique constraint` (no key values echoed) |
| Engine `ForeignKeyViolation` | `23503` | `ERROR` | static message |
| Engine `Constraint` (non-unique/FK value/type rule) | `23000` | `ERROR` | `integrity constraint or value type restriction violated` |
| Engine `Busy` during statement execution | `55P03` | `ERROR` | writer lock busy; retry whole statement/tx after rollback |
| Engine `Busy` at commit (serialization conflict) | `40001` | `ERROR` | static hint to retry in a new transaction |
| Query cancellation (`CancelRequest`) or engine read budget `.Timeout` | `57014` | `ERROR` | explicit tx enters `'E'` |
| Engine `Syntax { at }` or `pg_syntax` grammar error | `42601` | `ERROR` | includes 1-based `Position`; message names supported subset, not SQL text |
| Engine `NotFound` | `42703` | `ERROR` | undefined column / catalog item |
| Engine `Transaction` state mismatch | `25000` | `ERROR` | static message |
| Engine `Usage` / unsupported SQL shape / unsupported dialect option | `0A000` | `ERROR` | `feature_not_supported` |
| Engine `MigrationMismatch` | `0A000` | `ERROR` | static message |
| Engine `Connection` | `08006` | `FATAL` (closes) | connection/session closed |
| Engine `Decode` or `Internal` | `XX000` | `FATAL` (closes) | internal engine error |
| Parameter decode failure | `22P02` / `22P03` / `22003` / `22021` | `ERROR` | invalid text syntax / binary format / out of range or non-finite float / invalid UTF-8 (no value echoed) |
| Parameter value rejected by engine column/type rules | `22P02` or `23000` per engine error | `ERROR` | static message |
| Result format code not `0` or `1` | `08P01` | `FATAL` (closes) | negotiated format validation |
| Non-fatal `08P01` extended-protocol mismatches | `08P01` | `ERROR` (skips to `Sync`) | Bind parameter count mismatch, Bind result-format count mismatch, Parse OID count mismatch |
| Wire framing length violations (`frame_len < 4`, exceeds `max_frame_bytes`, startup >10,000 or <8 bytes), unsupported frontend tag, duplicate startup key, trailing startup bytes | `08P01` | `FATAL` (closes) | lengths validated before allocation |
| Duplicate named prepared statement / duplicate named portal | `42P05` / `42P03` | `ERROR` | close/deallocate before reuse |
| Unknown prepared statement on Bind/Describe/Execute or `DEALLOCATE` | `26000` | `ERROR` | wire `Close` on missing name is idempotent `CloseComplete` instead |
| Unknown portal | `34000` | `ERROR` | |
| Missing savepoint on rollback/release | `3B001` | `ERROR` | |
| Control identifier exceeds 128 bytes | `42602` | `ERROR` | savepoint/`RESET`/`DEALLOCATE` identifier length |
| Aborted explicit transaction before rollback | `25P02` | `ERROR` | blocks SQL, `SHOW`, `SET`/`RESET` (non-recovery controls); `ROLLBACK`/`COMMIT`/`ROLLBACK TO SAVEPOINT` exempt |
| Write statement in read-only transaction | `25006` | `ERROR` | `cannot execute write in a read-only transaction` |
| Invalid GUC value (`default_transaction_read_only` non-boolean, `idle_in_transaction_session_timeout` invalid/out of range) | `22023` | `ERROR` | `invalid_parameter_value` |
| Simple `Query` with `$n` placeholders | `42P18` | `ERROR` | use extended protocol |
| `DISCARD ALL` inside non-failed transaction block | `25001` | `ERROR` | `active_sql_transaction`; `25P02` in failed transaction |
| Startup `user` missing/bad length | `28000` | `ERROR` | startup phase |
| Startup `database`/`application_name` or `SET application_name` too long | `22023` | `ERROR` | >128 bytes |
| Unsupported `SET`/`RESET` parameter name | `42704` | `ERROR` | undefined parameter |
| `max_clients` session cap exceeded | `53300` | `ERROR` (startup close) |
| Idle-in-transaction timeout expiry | `25P03` | `FATAL` (closes) | `terminating connection due to idle-in-transaction timeout` — matches PostgreSQL wire frame | |
| Unknown commit outcome (`sql` commit `.Unknown`) | `40003` | `ERROR` + **closes socket** | never auto-replayed; reconcile by reading |

## What is verified and what is not

Verified in the workspace tests (`pgwire/`):

- Pure codec, framing, SQL lexer/statement-metadata/control-grammar and type tests on default (BIR VM) and native engines.
- Session contract tests over both logical journals (`hemocortex.Open`) and page-backed stores (`hemocortex.Paged`): simple and extended flows, pipelines with implicit rollback and recovery after `Sync`, failed explicit transactions and savepoint recovery, concurrent commit conflict (`40001`), fault-injected post-commit `Connection` failure (`CommitDropsAck` layer producing `40003` + close, with the row committed exactly once and clean dispose), native slow-read cancellation in autocommit and explicit transactions, idle-cancel non-leakage on simple and extended paths, shared `ParameterDescription`/`Bind` OID agreement verified via binary binds, catalog OIDs for empty/all-NULL columns and `Describe('S')`, and cross-session DDL freshness on `PgSession`.
- Real TCP loopback socket tests: fragmented and coalesced `SSLRequest`/`GSSENCRequest`/StartupMessage bytes, pipelined messages, `Terminate`, `CancelRequest` with right/wrong secret and unknown PID, `max_clients` `53300` rejection and admission after slots free, idle-timeout rollback, malformed frame lengths with FATAL `08P01` close, concurrent cross-connection visibility, abrupt disconnect rollback, and commit-before-disconnect.
- **37 `pgwire` tests pass on both default (BIR VM) and native engines (0 skips on this machine)**; full workspace suites pass **385 passed, 1 opt-in `HC_STUDIO_BROWSER` skip, 0 failed** (`386` total, uncached `BLOOD_NO_VERDICT_CACHE=1`) on each engine. Real driver suites run on both engines: compiled C libpq (`libpq-fe.h`, system libpq 18.7), Ruby `pg` 1.7.1 (bundled libpq 19.0) and Bun 1.5.0 `Bun.SQL`, each against its own spawned release `hc_pgwire` process on loopback (skipped explicitly via `std.r#test.skip` only on hosts lacking `cc`/`libpq-fe.h`, Ruby `pg` or `bun`, respectively). The libpq and Ruby tests were also run 12 consecutive times together with native cancel tests with 0 failures.
- Native release-binary process tests spawning `blood build hc_pgwire_cli.main --release`, driving the real `psql` client (libpq, default SSL negotiation, `\bind` extended queries, `VERBOSITY=verbose` `23505` SQLSTATE and canary redaction, multi-line savepoint recovery scripts), `SIGKILL` with open uncommitted transactions, reopen from embedded `hemocortex.Open` while proving cross-mode handoff, restart with the CLI again, wrong page identity exit `1`, invalid CLI argument exit `2` with no directory creation, and clean `SIGTERM` exit `0`.

- **Differential wire-protocol conformance against real PostgreSQL 18** (`pgwire/pg18_diff_tests.blood` + `pgwire/fixtures/libpq_pg18_diff.c`, N07): on every run (when Docker and the cached `postgres:18` image are present) the test creates its own disposable `postgres:18` Docker container (`--pull=never`, `--rm`, published only on `127.0.0.1` ephemeral port, tmpfs data directory, fictional user/db `hc_n07_ref`, per-run random 24-byte password, and verifies `server_version_num` in `180000..189999` (observed `180006`, PostgreSQL 18.6) plus `fsync=on`, `synchronous_commit=on`, `full_page_writes=on` unchanged), runs a release `hc_pgwire` binary beside it on another ephemeral loopback port, and drives both from a compiled C program over system libpq 18.7. **73 strict cases match real PostgreSQL** field-for-field (result statuses, SQLSTATEs, `CommandComplete` tags, column OIDs and format codes, `ParameterDescription` OIDs, text and binary cell bytes, `PQtransactionStatus` transitions, `NoticeResponse` SQLSTATEs and messages, multi-statement implicit rollback, extended-protocol recovery from failed transactions, libpq pipeline mode `PGRES_PIPELINE_ABORTED`/`PGRES_PIPELINE_SYNC` sequences, single-row and chunked retrieval in both simple and extended modes, and idle and active `PQcancel` outcomes in autocommit and explicit transactions including `ROLLBACK` cleanup). **4 expected divergences are explicitly asserted** (see below). Cleanup removes only that exact owned container ID and verifies removal (`docker container inspect` fails afterwards); test failures run cleanup before failing. On hosts without a reachable Docker daemon, cached `postgres:18` image, or `cc`/`libpq-fe.h`, the test skips explicitly via `std.r#test.skip` (never pulls images).
- **Bugs caught by differential/real-driver testing and fixed in N07:** (1) extended `Execute` of `COMMIT`, `ROLLBACK`, `DISCARD ALL` or `DEALLOCATE` that removed its own portal from `s.portals` followed by writing `s.portals[pi]` caused a `bounds_check` trap that crashed the entire `hc_pgwire` process with exit `101` — now `pg_on_execute` marks the portal before calling `pg_run_control` and never indexes `s.portals` afterwards; (2) extended `Parse`/`Bind`/`Execute` wrongly rejected `ROLLBACK`/`ROLLBACK TO SAVEPOINT`/`COMMIT` in failed transactions with `25P02` (blocking transaction recovery over extended protocol) — now matches PostgreSQL 18's recovery rules verified above; (3) idle `ROLLBACK` now emits the PostgreSQL `25P01` warning notice. The N07 differential suite was run 5 consecutive times on native with 0 failures and 0 leftover containers.

- **N08 GUC and idle-in-transaction timeout differential vs PostgreSQL 18** (`pgwire/fixtures/libpq_n08_diff.c` in `pgwire/pg18_diff_tests.blood`, own disposable `postgres:18` container with label `hc.owner=pg18-diff-n08`, same durability and cleanup checks): reports **`N08_DIFF_OK strict_cases=87 live_cases=1 failures=0`** — 87 strict simple/extended `SET`/`RESET`/`SHOW` and `BEGIN`/`SET TRANSACTION`/`SET SESSION CHARACTERISTICS`/savepoint-in-RO/recovery cases match PostgreSQL 18 field-for-field (including column labels, `ftype=25`, tags, SQLSTATEs `22023`/`25006` and `25P01` warnings), plus 1 explicitly asserted isolation-level divergence (`READ COMMITTED` accepted on PG vs `0A000` on `hc_pgwire`), plus live socket timeout tests (300 ms timeout firing `25P03` FATAL and rolling back uncommitted rows, 600 ms timeout with active 250 ms-spaced writes never firing, and `timeout=0` never firing). N08 unit session tests run on both logical journal and page stores; N08 tests passed 6 consecutive native stress runs with zero leftover containers.

- **N09 connection pooling, reuse and lifecycle stress** (`pgwire/pool_tests.blood` and `pgwire/fixtures/libpq_pool_diff.c` in `pg18_diff_tests.blood`, own disposable `postgres:18` container with label `hc.owner=pg18-diff-n09` and verified cleanup):
  - Differential result: **`POOL_DIFF_OK strict_cases=423`** (`failures=0`) — 423 strict comparisons match PostgreSQL 18 on `DISCARD ALL` GUC/statement resets, `25001`/`25P02` in-transaction rejections, `DEALLOCATE`/`DEALLOCATE ALL` tags and effects on wire prepared statements, idempotent `Close` (`PQclosePrepared`/`PQclosePortal` on existing, missing, twice, unnamed and `"ALL"` literal names), prepared statement reuse across commit/rollback, and **40 cycles of pooled tenant reuse** with `application_name` and GUC `SHOW`/`ParameterStatus` checks after every `DISCARD ALL`/`RESET ALL` (zero cross-tenant state leakage).
  - Multi-connection pool stress inside the differential client: **8 threads × 30 transactions per server** with disjoint keys -> **240 committed rows with identical key sets on both PostgreSQL 18 and `hc_pgwire`** (`fails=0` on both). On `hc_pgwire` logical journal optimistic commit conflicts surfaced as `40001`/`55P03` and the test client retried only definite pre-commit conflicts (`40001`/`55P03`, after `ROLLBACK`, bounded backoff — never `40003` unknown commits): 585 retries in the recorded run. Also **20 abrupt mid-transaction `PQfinish` disconnect cycles** on both servers left zero uncommitted rows visible.
  - Blood TCP socket test on managed server with `max_clients = 4`: verifies 5th connection rejected with `53300` and EOF while existing connections keep working, abrupt close with open transaction reclaims slot and rolls back row, clean `Terminate` churn frees slots, **30 abrupt open-transaction disconnect cycles** leak zero rows and no writer lock, and `DISCARD ALL` resets tenant `application_name` ParameterStatus and GUCs between borrowers; persisted rows verified by embedded `hemocortex.Open` after shutdown. Session lifecycle test runs on both logical journal and page stores. N09 tests passed 5 consecutive native stress runs with zero leftover containers. **Pool operator note:** slot cleanup after abrupt TCP close is asynchronous on the owner loop, so an aggressive pool immediately reconnecting into a full pool should retry `53300` with brief bounded backoff (our tests allow up to 100 retries at 10 ms and typically succeed on the next attempt).

- **N10 transactional GUC differential and broader driver qualification**:
  - Differential fixture `pgwire/fixtures/libpq_guc_tx_diff.c` (own disposable `postgres:18` container label `hc.owner=pg18-diff-n10`, durability verified on, container removal verified) reports **`GUCTX_DIFF_OK strict_cases=66`** (`failures=0`) vs PostgreSQL 18 over libpq 18.7 — covering `SET` rollback/commit, `SET LOCAL` commit reversion to last plain `SET` value and `ROLLBACK` reversion to pre-tx entry, `SET LOCAL` outside-block `25P01` warnings, savepoint GUC snapshots and `RELEASE` local merge, failed-transaction `25P02` on `SHOW`/`SET`/`RESET`, error-time GUC reversion with `ParameterStatus` updates, multi-statement implicit rollback of `SET`, and libpq pipeline-mode GUC commit/rollback. Transactional GUC unit test runs on both logical journal and page stores.
  - The three additional cached driver suites (`node-postgres`, `postgres.js`, `psycopg`) stage packages offline from local caches into `TempDir` (no network, no global installs, caches left untouched) and run against their own release `hc_pgwire` processes. All five N10 tests passed 3 consecutive native stress sweeps (`passed=5 failed=0 skipped=0` each) with zero leftover containers, and run in both full workspace suites above.

Not verified / out of scope:

- **Scope of differential comparisons:** N07–N10 differential suites do run side-by-side comparisons against disposable PostgreSQL 18 containers on ephemeral loopback ports, but only for the specific wire scenarios and SQL subset in those suites (73 + 87 + 423 + 66 strict cases) with all expected divergences explicitly asserted — this is not general PostgreSQL server equivalence. Driver coverage is loopback-only across 7 client stacks (`psql`/libpq 18.7, C libpq 18.7, Ruby `pg` 1.7.1 on libpq 19, Bun.SQL 1.5, `node-postgres` 8.23.1 on Node 26, `postgres.js` 4.4.0 on Node 26 with `fetch_types: false`, and `psycopg` 3.3.11 binary on Python 3.12); it does not qualify Rails ActiveRecord, `PG::BasicTypeMap*`, `postgres.js` `fetch_types: true`, general remote endpoints or production deployments.
- **No TLS, SCRAM/password auth, or non-loopback listeners.** No `pg_hba.conf`.
- **Explicitly asserted protocol divergences vs PostgreSQL 18** (differential tests assert these exact differences on each server rather than hiding them): `IS NOT DISTINCT FROM` is outside Hemocortex SQL grammar (`42601` on `hc_pgwire`, succeeds on PostgreSQL); `pg_catalog.pg_class` query fails on `hc_pgwire` (`42601`) and succeeds on PostgreSQL; `INTEGER` column result OID is `20` (`INT8`) on `hc_pgwire` vs `23` (`INT4`) on PostgreSQL (`BIGINT` on PG matches `20`); unique-violation errors on `hc_pgwire` omit PostgreSQL's value-bearing `DETAIL: Key (id)=(...) already exists.` field and never echo values, while PostgreSQL includes that `DETAIL`.
- **No `COPY`**, no replication protocol, no PostgreSQL system catalogs (`pg_catalog` tables such as `pg_class` are not populated; ORM introspection queries against `pg_catalog` or `information_schema` beyond Hemocortex `SHOW COLUMNS` will fail). Generic ORMs and migration frameworks that require PostgreSQL catalogs are not supported; tools issuing plain SQL or explicit extended-protocol statements work within [spec/sql.md](../spec/sql.md).
- Concurrency between sessions is serialized on one database-owner task for engine calls; statement execution does not run in parallel across sessions inside `T_db`. Read snapshots and engine conflict rules still apply.
- Only Linux x86-64 native and BIR VM runs in this repository have been exercised; macOS/Windows or non-Linux loopback socket behavior is unverified.
