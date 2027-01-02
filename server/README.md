# Hemocortex loopback server

[Hemocortex Studio](../studio/README.md) runs separately. Start this server and pass its printed port to `vamp db studio --database hc://127.0.0.1:PORT` to inspect its tables. Studio requires [`SHOW COLUMNS`](../spec/sql.md#inspecting-the-live-schema). Stopping Studio leaves an attached server running.

For [backend mode](../studio/backend/README.md), attach with `vamp db studio --backend --database hc://127.0.0.1:PORT` only when this server owns a dedicated empty journal or a compatible Studio backend. Studio initializes its database schema on an empty target. Keep both ports on a trusted machine.

Run from the workspace root with Blood 0.0.30.

The development executable accepts `hc_server --version --json` without opening a file or listener. Report version 1 includes the component, engine release, wire version and `show_columns` capability. This describes the executable on disk. An attached server is a separate process. Studio checks the expected process ID on the connection used by the backend, including after a reconnect. This guards against accidental port reuse on a trusted machine.

The journal listener can [share a durable publication](../spec/format.md#group-commit) across eligible autocommit writes that are ready in the same poll turn. It checks session permissions before grouping, queues at most eight writes and 256 KiB of wire data, and flushes before a read or transaction command. A single ready event goes directly to dispatch. No wire change or intentional delay is required. Custom `serve` providers and the page server continue to dispatch serially. See the [loopback comparison](../bench/commits/sync/).

```sh
blood build hc_server_cli.main --release -o ./hc_server
./hc_server --version
./hc_server ./example.hcx 0
```

For a bundled journal server, call `hc_server.serve_file(path, port)?` in your Blood launcher. This uses the engine directly and returns `Busy` to a competing writer immediately. Keep any admission retry on the client. A retry delay inside the listener stalls every session, including the writer that needs to commit before the lock can become available. The [handoff test](process_tests.blood) checks two real connections and verifies that the server requests no sleep.

The arguments are a server-owned database path and a decimal TCP port. Use
0 to request an ephemeral port. The server opens and recovers the database,
binds only IPv4 loopback and registers the listener before writing one line
to stdout.

```text
READY 127.0.0.1:<port> <engine-version> <pid>
```

### PostgreSQL v3 wire endpoint (separate binary)

`hc_server` speaks Hemocortex wire v1 for `hc_client` and Studio. `psql` and other libpq clients cannot connect to it. For standard PostgreSQL v3 client tools use the separate opt-in binary built from `hc_pgwire_cli.main`:

```sh
blood build hc_pgwire_cli.main --release -o tmp/hc_pgwire
tmp/hc_pgwire ./example.hcx 0
psql "host=127.0.0.1 port=<printed-port> user=alice dbname=appdb sslmode=disable"
```

It binds IPv4 loopback with no TLS and no password authentication, serves either a journal path or `--pages`/`--create-pages <dir> <identity> <port>`, and implements only the documented [pgwire subset and limits](../docs/pgwire.md). Never open the same store in `hc_server` and `hc_pgwire` at the same time; stop one cleanly before starting the other.

### Experimental page-backed SQL

Pass an explicit directory and a nonzero store identity to run the [ordered page catalog](../spec/catalog.md) instead of the logical journal. Use the create flag only once. Stop the first server before running the second command.

```sh
./hc_server --create-pages ./example-pages 74 0
./hc_server --pages ./example-pages 74 0
```

The same `hc_client.Open(port)` works with either backend. In an embedded host use `provide { hemocortex.Paged(path, 74, false) }` to reopen the closed directory. Pass `true` for an explicit fresh create. This provider walks the tree and decodes all catalog entries before readiness. The [mode tests](sql_modes_tests.blood) run the same typed queries in both modes and exercise listener admission, reader visibility, disconnection, missing replies and shutdown.

Both page-backed paths enforce protocol v1 limits of 1 MiB per body, at most 1,024 parameters or result columns, 16,384 rows and 65,536 result cells. They reject an oversized returning projection before staging the change. The [catalog size and transaction limits](../spec/catalog.md) apply separately. The entire bounded snapshot is materialized for each statement. Use small test data.

An invalid command exits 2. Open and listener failures exit 1 without
announcing readiness. SIGINT and SIGTERM stop admission and allow up to
250 ms for queued replies before closing sessions and rolling back active
transactions. A signal can interrupt a pending reply.
The loop polls for shutdown at least every 100 ms while idle. Synchronous
engine work completes before the loop handles the next event.

This prototype assumes a trusted local machine. Any local process that can
reach the port can issue SQL. There is no authentication or encryption.
Never expose or forward the port. Neither the greeting nor SQL requests
select a database path. There is no remote shutdown command or storage
probe.

## Using the client

Grant the `hc_client` dependency `[.Clock, .Net]` and the Blood `sql`
dependency `[.Clock]`. A caller holding `std.sys.Net`, `std.sys.Poll`
and `std.sys.Clock` can use the provider directly.

```blood
pub fn label(port: u16, id: i64) -> str
    needs { std.sys.Net, std.sys.Poll, std.sys.Clock } fails { sql.Error } {
    provide { hc_client.Open(port) } {
        sql"SELECT label FROM entries WHERE id = $id".scalar<str>()?
    }
}
```

Tests can provide `std.sys.Net.Live`, `std.sys.Poll.Live` and
`std.sys.Clock.Live`. The independent `hc_client.identity(port)` helper
returns the engine version and server PID from a fresh session. The SQL
dialect is `.Postgres` for builder placeholders such as `$1`. The protocol
is specific to Hemocortex. Prepared statement identifiers are ignored and
the SQL package runs batch operations sequentially.

## Protocol 1

The client sends Hello first. Each frame starts with the bytes `48 43 00 01`
and a big-endian 32-bit body size. The body starts with a big-endian 64-bit
request number and a one-byte tag. Each connection counts requests from 1,
with one request outstanding. Replies echo the number. Zero is reserved
for a pre-request error such as admission or header rejection.

The codec in `client/codec.blood` defines commands and replies. Values and
errors in `client/values.blood` use explicit tags, length-prefixed fields,
validated UTF-8, and lossless 64-bit integer and floating-point bit patterns.
SQL errors preserve their category and any syntax offset or migration version.

- A single nonblocking event loop admits up to 32 sockets. Engine calls
  execute serially. Further peers receive a best-effort Busy reply then
  close. A connection can have one active transaction. Its handle is checked
  on every scoped operation. Use that handle for all operations while active.
- Each body is at most 1 MiB. Parameters and columns are each limited to
  1,024, rows to 16,384 and result cells to 65,536. The server checks output
  size after the engine has executed the statement. An oversized result
  returns Usage. A returning autocommit is checked before commit. Roll
  back an explicit transaction on any statement or transport failure.
- The client allows 3 seconds to connect and 5 seconds per exchange.
  Server handshake, partial reads and writes have 5-second deadlines.
  Idle sessions and active transactions expire after 60 seconds. The
  client renews an idle connection before its next operation once it has
  been idle for 30 seconds, provided there is no open transaction. SQL
  execution itself has no preemptive deadline.
- Close, disconnect and expiry release the session and roll back outstanding
  changes. A transport failure invalidates the client. A missing commit
  confirmation maps to non-retryable `sql.Error.Connection`. The commit may
  have succeeded. Reconnect and reconcile a durable application identifier
  before retrying any uncertain write. Request numbers are connection-local
  and cannot deduplicate operations after reconnection.

## Checks

```sh
blood check
blood lint
blood test client/codec_tests.blood server/process_tests.blood
```

The process test builds a private release executable, uses temporary files
and ephemeral ports, and exercises ownership conflicts, restart, pressure,
malformed greetings, disconnect, loss of a reply and transaction visibility.
The signal and process checks target Linux.
