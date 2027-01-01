# Hemocortex session contract and loopback protocol v1

[Session](../engine/session.blood) owns one transaction at a time. It uses the active Blood `sql.Db` provider, either `hemocortex.Open(path)` or `hc_client.Open(port)`. Keep that provider and task fixed for the entire session. Register `defer hemocortex.Session.dispose(move session)` immediately after `let session = hemocortex.Session.open(false)`. The session is linear. Disposal also closes it on early returns.

[Server dispatch](../server/dispatch.blood) gives each connection its own session on the recovered store. Peers can share one task without sharing transaction authority. The [codec](../client/codec.blood) and [value encoding](../client/values.blood) live outside the engine. Only the server operator chooses the file. The listener accepts loopback traffic on 127.0.0.1. There is no authentication or encryption.

## State transitions

| Operation | Precondition and result |
| --- | --- |
| Open | Idle, no handle. Use `Session.open(true)` for a read-only scope or `hc_client.Connection.open_read_only(port)` for a server-enforced read-only connection. A read-only connection retains that restriction on idle renewal. |
| Begin | Idle only. Returns one nonzero store-issued `u64`. Only `ReadOnly` is accepted in a read-only session. |
| Run | Idle uses `Auto`. An active transaction requires `In(id)` with exactly its handle. Binds are separate ordered values. `Query` and `Returning` yield ordered columns and typed records, `Exec` yields signed 64-bit changes. Read-only scopes allow queries only. |
| Script | Idle and writable only. The engine executes one atomic script. |
| Savepoint | Active writable transaction and nonzero sequence. Save pushes a snapshot up to depth 16. Rollback restores the most recent matching snapshot and keeps it. Release discards it. Both discard younger snapshots. |
| Commit | Active owner only. Acknowledgement retires the handle. See the outcome rules below. |
| Rollback | Active owner only. Discards all stages and savepoints and retires the handle. |
| Close | Rolls back outstanding work and closes the session. Repeated close is safe. Disposal attempts cleanup even after an uncertain result. |

Use a fresh handle after every successful commit or rollback. Transaction numbers can repeat across store lifetimes. They are unsuitable as durable application request keys. Overlap, stale handles, forged handles and auto execution during a transaction return `Transaction`. A rejected operation leaves the existing transaction intact. A closed session admits no new work.

### Commit evidence

* `Committed` means the owner confirmed success.
* `Rejected(error)` means this attempt did not commit. For example, a stale snapshot can return `Busy`. Roll back the still-active transaction before beginning another.
* `Unknown { tx }` means publication cannot be decided from this response. A missing, malformed or timed-out reply, or an indeterminate storage failure, closes the session to further operations. No commit or statement is replayed. Reconcile using a fresh authoritative read of the durable application key as described in [transaction outcomes](outcomes.md). Cleanup gives no evidence of rollback.

The fixed Blood SQL interface has no unknown variant. Its client maps a lost commit reply to non-retryable `sql.Error.Connection`. Use `Session.commit` for the explicit outcome. The client also treats lost autocommit write and script replies as connection failures. Only a confirmed rollback permits assuming prior work was discarded.

## Binary framing

Each frame starts with four bytes `48 43 00 01` (HC and version 1) and a big-endian `u32` body length. The length must be 9 through 1,048,576 bytes inclusive for both requests and replies. The body starts with a big-endian `u64` request ID and a one-byte tag. IDs start at 1 and increase by one per request, including failures. The server echoes the ID. ID 0 is reserved for an early error such as admission or version rejection. Allow one outstanding request. A greeting must be first and cannot recur. Reject a wrong ID, unknown tag, invalid UTF-8, truncation or trailing bytes. A malformed request ends the connection.

| Request tag | Body after tag | Successful reply |
| --- | --- | --- |
| 0 Hello, 8 HelloReadOnly | Empty | 0 Hello with process ID (`u32`) and version text |
| 1 Close | Empty | 1 Done, then EOF |
| 2 Begin | Mode byte, deferred 0, immediate 1, exclusive 2, read-only 3 | 2 Began with handle |
| 3 Commit, 4 Rollback | Handle (`u64`) | 1 Done |
| 5 Savepoint | Handle, operation byte (save 0, release 1, rollback 2), sequence (`u64`) | 1 Done |
| 6 Script | Text | 1 Done |
| 7 Run | Scope byte (auto 0 or 1 plus handle), kind byte (exec 0, query 1, returning 2), statement text, parameter count, values | 3 Changes (`i64`) or 4 Rows |

Use big-endian integers throughout. Counts and byte lengths are `u32`. Text and blobs carry a byte length followed by the bytes. Value tags are null 0, false 1, true 2, signed integer 3, IEEE-754 binary64 4, UTF-8 text 5, blob 6 and extension 7. The extension carries a dialect byte (SQLite 0, PostgreSQL 1, MySQL 2, DuckDB 3), `u32` type tag, binary flag and blob. Encoding a value does not imply SQL support for that type.

Rows carry width, row count, column names, then row-major values. Limits are 1,024 parameters or columns, 16,384 rows and 65,536 cells within the body limit. Encoders return `Usage` for an oversized result. Decoders reject invalid lengths and counts with `Decode`. The server checks an autocommit `Returning` reply fits before committing.

Error reply tag 5 carries one byte identifying Connection 0, Busy 1, Timeout 2, UniqueViolation 3, ForeignKeyViolation 4, Constraint 5, Syntax 6 (plus `u64` offset), NotFound 7, Decode 8, Transaction 9, MigrationMismatch 10 (plus `i64` version), Usage 11 or Internal 12.

## Bounds and shutdown

The client allows three seconds to connect and five seconds for a request and response. It can replace a healthy idle connection after 30 seconds before starting new work. It never renews an active or broken connection. The server allows five seconds for the first frame, five seconds per partial frame or queued reply, 60 seconds between requests and 60 seconds from begin for a transaction. These deadlines run at I/O boundaries. They do not interrupt a running engine call.

The listener admits 32 peers. Overflow receives a best-effort `Busy` reply and disconnect. The engine separately limits active transactions to 32 and rejects incompatible reservations with `Busy`. EOF, deadline expiry and shutdown dispose open sessions and roll back outstanding work. On SIGINT or SIGTERM the server leaves its polling loop, disposes peers and releases the store. Clients missing confirmation must still reconcile.

## Verification

Run with Blood 0.0.30 from the workspace root.

```sh
blood test --engine native -k N01
blood test --engine native server/process_tests.blood
blood test --engine native client/codec_tests.blood
```

The [recording harness](../server/session_tests.blood) replaces the byte stream, uses the real codec and dispatcher, and checks the same state and expected results as a direct session. It drops one encoded success, counts the requests and reopens the store. The [local conflict test](../engine/session_tests.blood) checks that a known rejection leaves the handle available for rollback. [Process checks](../server/process_tests.blood) additionally exercise read-only negotiation and abrupt loss over loopback. This covers the session contract with the current SQL journal.

## N02 cross-process page proof

Run the [native handoff and recovery tests](../pair_probe/two_modes_tests.blood) with disposable files, child processes and loopback ports.

```sh
blood test --engine native -k N02
```

The [test executable](../pair_probe/main.blood) supplies a [fixed fixture provider](../pair_probe/store.blood) to the same listener and dispatcher as the production server. The embedded harness opens that provider directly. Both use `hemocortex.Session` and the same `PageJournal.commit` implementation. The child accepts an existing fixture from its parent before it binds to an ephemeral port. Clients can request the fixture state and submit the single bound action key `SolLike`. They cannot specify files, page numbers or page contents.

Each case seeds a fresh [Fangmates recovery fixture](workloads.md#fangmates). Sequence 1 has only Mira's like on page 1. Sequence 2 atomically updates page 1 with both likes and writes the match and receipt to page 2, the new root. An independent reader checks the exact bytes, root and sequence after ownership changes. An embedded commit is read over loopback and a client commit is read after clean server shutdown. While either owner is live a second owner receives `Busy`.

The fault tests wait for a private pipe marker from the spawned owner, then terminate that child before it can send its commit reply. Both cases yield `Unknown`. A newly started server reads the recovered operation ID before any retry or duplicate check.

| Interruption | Recovered observation | Follow-up |
| --- | --- | --- |
| Immediately before the page commit | No receipt, sequence 1 | Retry once and verify one match at sequence 2. |
| Immediately after the page commit returns | `SolLike`, sequence 2 | A deliberately injected duplicate changes zero rows and leaves sequence 2 intact. |

The fixture limits each server frame send to three bytes and receive to two. [Transport checks](../pair_probe/bounds_tests.blood) send invalid headers without bodies, keep a different client progressing during a stalled header and observe the stalled peer close. A raw peer also disconnects after staging a write. The next session must observe the original state and acquire the writer. A separate test builds the production release server, checks both operation markers are absent from the binary and verifies both requests fail as SQL syntax errors. The release server has no dependency on the fixture package.

This fixture covers the two-page operation. The [page-backed SQL mode](../server/README.md#experimental-page-backed-sql) and [release crash matrix](release-evidence.md) exercise relational transactions through the same wire protocol.
