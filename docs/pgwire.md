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
| `idle_timeout_ms` | `60_000` | `100`–`3_600_000` | Close a connection after this many milliseconds without a complete inbound message start. |
| `max_frame_bytes` | `4_194_304` | `4_096`–`16_777_216` | Maximum frontend frame length field (excluding the 1-byte tag). |

When `max_clients` sessions are active, additional startup attempts receive `ErrorResponse` SQLSTATE `53300` ("too many clients") and are closed; already-connected clients are unaffected. Idle-timeout disconnects and abrupt client disconnects roll back any open transaction on the database-owner task before releasing the session slot.

## Architecture and transaction model

One task in the server process owns `sql.Db` and every `hemocortex.Session`. Socket worker tasks only read and write TCP frames, decode startup packets, and handle `CancelRequest`. Engine transactions bind to the task that opened them, so all statement execution, `BEGIN`, `COMMIT`, `ROLLBACK` and savepoint operations for every client run on that single database-owner task. Clients are isolated by separate `hemocortex.Session` handles and snapshots, while commits serialize through the engine's normal writer rules.

### Implicit and explicit transactions

- **Autocommit:** A single SQL statement outside a transaction block commits on success and rolls back on error before `ReadyForQuery` (`I`).
- **Multi-statement simple `Query`:** When a `Q` message contains more than one semicolon-separated statement (and the session is not already in an explicit transaction), the statements run in one implicit engine transaction. If a statement fails, remaining statements in that `Q` are skipped, the implicit transaction is rolled back, an `ErrorResponse` is sent, and `ReadyForQuery` reports `'I'`. An empty or whitespace/comment-only `Q` returns `EmptyQueryResponse` and `ReadyForQuery` without running SQL.
- **Extended-protocol pipeline:** In extended mode (`Parse`/`Bind`/`Describe`/`Execute`), statements outside an explicit `BEGIN` run inside an implicit transaction that stays open until **`Sync`**, matching PostgreSQL's implicit transaction block semantics. `Flush` does not settle it; `Sync` commits it (or rolls it back if any statement since the last `Sync` failed).
- **Explicit `BEGIN`:** `BEGIN`, `BEGIN WORK`, `BEGIN TRANSACTION`, and `START TRANSACTION` are supported, optionally with `READ ONLY` or `READ WRITE` and/or `ISOLATION LEVEL SERIALIZABLE` (or omitted isolation level). Any other isolation level is rejected with `0A000`. Once in an explicit transaction, `ReadyForQuery` reports `'T'` (or `'E'` after a failure).
- **Failed explicit transactions:** After any non-fatal statement error inside an explicit transaction, the transaction enters the aborted state (`ReadyForQuery` `'E'`). Subsequent `Parse`, `Bind`, `Describe`, `Execute`, and simple SQL statements fail with `25P02` until `ROLLBACK` (or `ROLLBACK TO SAVEPOINT`). `COMMIT` on a failed explicit transaction performs a rollback and completes with tag `ROLLBACK`, matching PostgreSQL behavior.
- **Savepoints:** `SAVEPOINT name`, `ROLLBACK TO [SAVEPOINT] name`, and `RELEASE [SAVEPOINT] name` map to Hemocortex engine savepoints. Limits: at most **16** active savepoints per session (`54000` above that); names follow engine rules; rolling back to a savepoint discards later savepoints; unknown names fail with `3B001`. Savepoints are rejected in read-only transactions (`0A000`) and `RELEASE` is not a commit.
- **Commit conflict (`Busy` at commit):** Mapped to `40001` (`serialization_failure`) with a static retry hint. The failed explicit transaction rolls back its engine handle or transitions to failed state as reported by the engine; the caller must issue `ROLLBACK` if `'E'` and retry the whole transaction. Nothing is retried automatically. Busy refusal during statement execution maps to `55P03` (`lock_not_available`).
- **Unknown commit outcome:** If the engine reports `.Unknown` (commit acknowledgement uncertain, e.g. an injected post-commit connection failure), the session sends `40003` with a non-retry hint ("Reconnect and reconcile..."), **closes the connection**, and resets its internal session handle without replaying the commit. Clients must reconnect and read durable rows before deciding whether to re-apply a write. See [outcomes](../spec/outcomes.md).

## Session control and SQL surface

SQL execution delegates to the Hemocortex SQL parser and engine; the exact accepted SQL shapes are those in [spec/sql.md](../spec/sql.md) (subject to the adapter's stricter single-statement and parameter rules below). The adapter adds PostgreSQL session-control syntax around that engine:

| Group | Accepted syntax | Notes and limits |
| --- | --- | --- |
| Transaction control | `BEGIN` [`WORK`\|`TRANSACTION`] [options], `START TRANSACTION` [options], `COMMIT` [`WORK`\|`TRANSACTION`], `END` [`WORK`\|`TRANSACTION`], `ROLLBACK` [`WORK`\|`TRANSACTION`], `ROLLBACK` [`WORK`\|`TRANSACTION`] `TO` [`SAVEPOINT`] `name` | Transaction options: `ISOLATION LEVEL SERIALIZABLE` (or omit), `READ ONLY`, `READ WRITE`. `COMMIT AND CHAIN` rejected (`0A000`); `ROLLBACK AND CHAIN` and `ABORT` rejected (`42601` syntax — use `ROLLBACK`). |
| Savepoints | `SAVEPOINT name`, `ROLLBACK TO [SAVEPOINT] name`, `RELEASE [SAVEPOINT] name` | `name` is a word or quoted identifier up to 128 bytes (`42602` if longer). Max 16 active (`54000`); missing name `3B001`; not in read-only tx (`0A000`). |
| `SET` | `SET [SESSION] name {=\|TO} value`, `SET TIME ZONE value`, `SET NAMES 'UTF8'` | `name` case-insensitive: `client_encoding` only `UTF8`/`UTF-8`; `standard_conforming_strings` only `on`/`true`; `time_zone` only `UTC`/`+00:00`; `datestyle` only `ISO`/`ISO, MDY`; `application_name` at most 128 bytes without NUL and emits `ParameterStatus`. Unsupported names fail `42704`; wrong fixed values fail `0A000`. `SET LOCAL`, `SET ROLE`/`SET SESSION AUTHORIZATION` fail `0A000`. |
| `RESET` | `RESET ALL` or `RESET name` for the five `SET` names above (`RESET *` is not accepted) | Resets `application_name` to `""` (emitting `ParameterStatus`); fixed parameters are already at their defaults. Unknown `name` fails `42704`. |
| `DEALLOCATE` | `DEALLOCATE [PREPARE] name` or `DEALLOCATE [PREPARE] ALL` | Drops named statement(s) and their portals. Unnamed `""` cannot be deallocated by name (`42601` or `26000`). Unknown name fails `26000`. |
| `DISCARD` | `DISCARD ALL` | Only `ALL` (`0A000` otherwise). Allowed only outside a transaction block (`2D000` otherwise); clears prepared statements and portals (does not disconnect or reset engine identity). |
| Schema & SQL | Hemocortex SQL (`SELECT`, `INSERT`, `UPDATE`, `DELETE`, `CREATE TABLE`, `CREATE INDEX`, `ALTER ...`, `DROP ...`, `SHOW COLUMNS` per engine grammar) | `SHOW` in the engine means `SHOW COLUMNS`; `SHOW server_version` and other PostgreSQL GUC `SHOW` forms are not supported. |
| Not supported | `COPY` (SQL or `CopyIn`/`CopyOut` messages), logical/physical replication (`replication` startup key other than `false`/`off`/`0`), `SET ROLE`, `LISTEN`/`NOTIFY`, `PREPARE`/`EXECUTE` SQL commands beyond the wire protocol, multi-command `Parse`, `FunctionCall` (`F`), password messages | Rejected with `0A000`, `42601` or `08P01` depending on layer. |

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

`AuthenticationOk` is followed by `ParameterStatus` for `server_version` (Hemocortex engine version, currently `0.0.1` — **not** a PostgreSQL major version, so clients must not infer PostgreSQL server feature levels from it), `server_encoding` (`UTF8`), `client_encoding` (`UTF8`), `application_name`, `DateStyle` (`ISO`), `TimeZone` (`UTC`), `integer_datetimes` (`on`), `standard_conforming_strings` (`on`), `is_superuser` (`off`), `session_authorization` (`<user>`), `IntervalStyle` (`postgres`), plus `hemocortex_engine` (`hemocortex`) and `hemocortex_version` (`<hemocortex.version()>`), then `BackendKeyData` and `ReadyForQuery('I')`.

## Extended query protocol, portals and types

Frontend tags handled: `Q`, `P`, `B`, `D` (`'S'` or `'P'`), `E`, `C` (`'S'` or `'P'`), `S`, `H`, `X`. Other tags fail with `08P01`.

- **Unnamed vs named statements/portals:** Both `""` and named handles are supported. The unnamed statement `""` is replaced on each unnamed `Parse` (dropping its existing portals and any existing unnamed `""` portal). The unnamed portal `""` is replaced on each unnamed `Bind`. Named handles are not replaced implicitly: re-using an open named statement name fails `42P05` (`duplicate_prepared_statement`) and re-using an open named portal name fails `42P03` (`duplicate_cursor`); `Close` or `DEALLOCATE` the old handle first.
- **Limits per session:** at most **64** prepared statements (`PG_MAX_STMTS`, `54000`), **64** portals (`PG_MAX_PORTALS`, `54000`), and **1024** parameters (`PG_MAX_PARAMS`). One bound parameter value may be at most **1 MiB** (`54000`).
- **`Parse`:** At most one SQL statement (`42601` on multiple non-empty statements). Parameter OIDs in `Parse` may be omitted or must match the placeholder count (`08P01` otherwise). Only supported OIDs or `0` are accepted (`0A000` otherwise).
- **`Bind`:** Parameter format list must be empty (all text), length 1 (applies to all), or equal to parameter count (`08P01` otherwise; this and parameter-count mismatch are non-fatal `ERROR`s that recover at `Sync`). Result format list follows the same 0/1/N count rule.
- **Transaction/session control via extended protocol:** Allowed without parameters (`0A000` if `$n` placeholders appear in control statements). `DISCARD ALL` inside an explicit transaction fails `2D000`.
- **`Describe('S')`:** Sends `ParameterDescription` followed by `RowDescription` or `NoData`. Parameter OIDs left as `0` are reported as `TEXT` (`25`) in `ParameterDescription`. Row OIDs come from executing a read probe with **`NULL`** bound parameters (or, for `INSERT`/`UPDATE`/`DELETE ... RETURNING`, running the statement inside a savepoint or temporary transaction that is **always rolled back** so `Describe` has no durable side effects). Because null-parameter probes commonly match zero rows, `Describe('S')` column OIDs frequently resolve to `TEXT` (`25`).
- **`Describe('P')` and execution caching:** Describing a portal runs its query with the portal's actual bound parameters (or side-effect-free rolled-back probe for `DML RETURNING`), records column names/OIDs and negotiated result formats, and caches the returned rows. Subsequent `Execute` calls on that portal stream from the cached rows without re-running the query (except `.Exec` statements that were never cached, which run once and record their completion tag). If `Describe('P')` fixed column OIDs before execution (for example `TEXT` for an integer column when a probe returned no rows), `Execute` formats values according to those recorded OIDs; `TEXT` encoding formats any scalar as UTF-8 text in both text format `0` and `TEXT` binary format `1`.
- **`Execute` and `max_rows`:** Executes (or resumes) the portal. When `max_rows > 0` and rows remain, sends that many `DataRow` frames followed by `PortalSuspended` (`s`) and keeps `next_row` for the next `Execute`. When all rows are sent, sends `CommandComplete` (`SELECT <n>`, `INSERT 0 <n>`, `UPDATE <n>`, `DELETE <n>`, etc.) and marks the portal done; executing a completed `.Exec` portal again returns its completion tag without re-running the write. Closing the portal (or `Sync` cleanup for unnamed handles per client `Close`) releases cached rows.
- **`Sync`:** Commits a clean implicit pipeline transaction (or rolls back a failed one) and emits `ReadyForQuery` with `'I'`, `'T'`, or `'E'`.
- **Error recovery:** Non-fatal errors (`severity = ERROR`, `close = false`) in extended messages set `skip_until_sync` and mark any open explicit transaction failed (or implicit transaction failed for `Sync` rollback). Messages other than `Sync`/`Flush`/`Terminate` are ignored until `Sync`, which clears `skip_until_sync` and replies `ReadyForQuery`. Protocol/framing violations (`close = true`, `severity = FATAL`, `08P01`) close the socket after `ErrorResponse`.

### Supported OIDs and formats

Type OIDs in `RowDescription` reflect Hemocortex values, **not PostgreSQL's declared catalog types**:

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
- A result column's OID is inferred by scanning its non-null values: if all non-null values share one supported type it gets that type's OID; if values are mixed types, all null, or the result has zero rows, the OID falls back to **`25` (`TEXT`)** (`Describe('S')` uses null parameters and therefore often reports `TEXT`).
- Binary result format `1` is accepted only for OIDs `16` (bool), `20` (int8), `701` (float8), `17` (bytea) and `25` (text). Requesting binary format for other result OIDs fails `0A000`. When `Describe('P')` resolved a column to `TEXT` (`25`) before execution, binary `TEXT` format writes UTF-8 text bytes (which is standard for `TEXT` binary send).

Parameter OIDs accepted in `Parse` and `Bind` (explicit or inferred):

| OID | Type | Text input (`0`) | Binary input (`1`) |
| --- | --- | --- | --- |
| `0` (unspecified) | inferred or `TEXT` | parsed using resolved/inferred OID; unresolved `0` stays UTF-8 text (`sql.Val.Text`) | rejected (`0A000`); text format required when OID is `0` |
| `16` | bool | `t`/`true`/`yes`/`on`/`1` and `f`/`false`/`no`/`off`/`0` (case-insensitive) | exactly 1 byte (`0` = false, non-zero = true — verified in codec) |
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

At `Bind` time, if any parameter OID is `0` and the statement is SQL, the adapter infers effective OIDs for decoding from:

1. Explicit non-zero `Parse` OIDs (never overridden).
2. SQL context around `$n`: comparisons with integer/real/bool/bytea/string literals or casts/neighbor expressions, `LIMIT`/`OFFSET` (integer), `LIKE` (text), and `INSERT INTO t [(cols...)] VALUES (...)` position-to-column mapping using the target column's declared type (`integer` → `20`/`INT8` decode, `boolean` → `16`, `real` → `701`, `bytes` → `17`, otherwise `25`). Catalog types for column mapping come from a cached `SHOW COLUMNS` lookup (loaded when context hints alone are insufficient).
3. Any remaining unresolved parameter decodes as `TEXT` (`25`) in text format.

This inference is a convenience for common `psql`/driver statements, not full PostgreSQL type resolution. When in doubt, specify explicit parameter OIDs in `Parse` (many drivers do this from their bind types).

## Cancellation semantics

Cancellation uses PostgreSQL's out-of-band `CancelRequest` on a separate connection with the target session's `BackendKeyData` `(pid, secret_key)`.

- Cancel packets are handled **on socket worker tasks** and only bump an atomic counter for the target session. They never block behind `T_db` waiting for the running query, and never touch `sql.Db` from a worker task.
- The executing SQL statement runs inside a child cancellation scope on the database-owner task (keeping task/job identity unchanged for engine transaction ownership), watched by a short-lived helper task that cancels that child scope when the session's cancel counter advances.
- Cancellation is **cooperative and read-only**: `engine/read_limits.blood` and `engine/sql_reads.blood` check `std.tasks.scope_cancelled()` at read scan, candidate-loop (every 64 candidates), grouping (every 64 groups), and result-emission (every 64 ordinals) checkpoints. A cancelled read raises `sql.Error.Timeout`, which the adapter maps to SQLSTATE `57014` ("canceling statement due to user request").
- **Writes, commits, syncs and rollbacks are never interrupted mid-operation.** Cancel checkpoints exist only in read loops. A `CancelRequest` arriving after a write has completed (or while idle between statements) is absorbed by non-execution frontend traffic (`Parse`/`Bind`/`Describe`/`Close`/`Sync`/`Flush` advance the session's `seen_cancel_seq` watermark) so it cannot cancel an unrelated later statement — except a cancel that lands just before `Execute`/statement start on an idle session, which cancels that next statement (`57014`) per PostgreSQL semantics.
- If a statement was executing inside an explicit transaction when cancelled, normal PostgreSQL failure rules apply: the transaction becomes failed (`'E'`) and needs `ROLLBACK` (or `ROLLBACK TO SAVEPOINT`) before further commands. Inside an implicit extended-pipeline transaction, the failure is rolled back at `Sync`.
- On the **BIR VM** (non-native test engine) `std.tasks.scope_cancelled()` is always false, so read-loop scope cancellation is a no-op on VM; a cancel counter that advances before a statement starts is still checked synchronously and returns `57014` before running that statement.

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
| Unknown prepared statement | `26000` | `ERROR` | also `DEALLOCATE` of missing/unnamed name |
| Unknown portal | `34000` | `ERROR` | |
| Missing savepoint on rollback/release | `3B001` | `ERROR` | |
| Control identifier exceeds 128 bytes | `42602` | `ERROR` | savepoint/`RESET`/`DEALLOCATE` identifier length |
| Aborted explicit transaction before rollback | `25P02` | `ERROR` | also `Parse`/`Bind`/`Describe` in failed tx |
| Simple `Query` with `$n` placeholders | `42P18` | `ERROR` | use extended protocol |
| `DISCARD ALL` inside transaction | `2D000` | `ERROR` | |
| Startup `user` missing/bad length | `28000` | `ERROR` | startup phase |
| Startup `database`/`application_name` or `SET application_name` too long | `22023` | `ERROR` | >128 bytes |
| Unsupported `SET`/`RESET` parameter name | `42704` | `ERROR` | undefined parameter |
| `max_clients` session cap exceeded | `53300` | `ERROR` (startup close) | |
| Unknown commit outcome (`sql` commit `.Unknown`) | `40003` | `ERROR` + **closes socket** | never auto-replayed; reconcile by reading |

## What is verified and what is not

Verified in the workspace tests (`pgwire/`):

- Pure codec, framing, SQL lexer/statement-metadata/control-grammar and type tests on default (BIR VM) and native engines.
- Session contract tests over both logical journals (`hemocortex.Open`) and page-backed stores (`hemocortex.Paged`): simple and extended flows, pipelines with implicit rollback and recovery after `Sync`, failed explicit transactions and savepoint recovery, concurrent commit conflict (`40001`), fault-injected post-commit `Connection` failure (`CommitDropsAck` layer producing `40003` + close, with the row committed exactly once and clean dispose), and native slow-read cancellation in autocommit and explicit transactions.
- Real TCP loopback socket tests: fragmented and coalesced `SSLRequest`/`GSSENCRequest`/StartupMessage bytes, pipelined messages, `Terminate`, `CancelRequest` with right/wrong secret and unknown PID, `max_clients` `53300` rejection and admission after slots free, idle-timeout rollback, malformed frame lengths with FATAL `08P01` close, concurrent cross-connection visibility, abrupt disconnect rollback, and commit-before-disconnect.
- Native release-binary process tests spawning `blood build hc_pgwire_cli.main --release`, driving the real `psql` client (libpq, default SSL negotiation, `\bind` extended queries, `VERBOSITY=verbose` `23505` SQLSTATE and canary redaction, multi-line savepoint recovery scripts), `SIGKILL` with open uncommitted transactions, reopen from embedded `hemocortex.Open` while proving cross-mode handoff, restart with the CLI again, wrong page identity exit `1`, invalid CLI argument exit `2` with no directory creation, and clean `SIGTERM` exit `0`.

Not verified / out of scope:

- **PostgreSQL server differential testing (P05):** these tests run `psql` against `hc_pgwire`; they do not run a PostgreSQL server side-by-side on this machine. Passing `psql` is not PostgreSQL server equivalence.
- **No TLS, SCRAM/password auth, or non-loopback listeners.** No `pg_hba.conf`.
- **No `COPY`**, no replication protocol, no PostgreSQL system catalogs (`pg_catalog` tables such as `pg_class` are not populated; ORM introspection queries against `pg_catalog` or `information_schema` beyond Hemocortex `SHOW COLUMNS` will fail). Generic ORMs and migration frameworks that require PostgreSQL catalogs are not supported; tools issuing plain SQL or explicit extended-protocol statements work within [spec/sql.md](../spec/sql.md).
- `server_version` is Hemocortex's version (`0.0.1`), which some drivers read as an old PostgreSQL version and use to disable features; this is expected and safe within the tested `psql` workflows.
- Concurrency between sessions is serialized on one database-owner task for engine calls; statement execution does not run in parallel across sessions inside `T_db`. Read snapshots and engine conflict rules still apply.
- Only Linux x86-64 native and BIR VM runs in this repository have been exercised; macOS/Windows or non-Linux loopback socket behavior is unverified.
