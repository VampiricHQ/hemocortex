# Try Hemocortex 0.0.5

This experimental pre-release requires a Linux x86-64 machine with `psql` installed. `readelf -n` reports `x86 ISA needed: x86-64-baseline` (no x86-64-v3 CPU requirement) and Linux ABI 4.4.0. It links against glibc and was built and run with glibc 2.44 on the build host (the oldest `GLIBC_` symbol version required by `hc_pgwire` is `GLIBC_2.34` — check your own host with `ldd` before use). Use a trusted development machine, a local filesystem supporting durable file and directory sync, and disposable data.

- `hc_pgwire` is an unauthenticated PostgreSQL v3 endpoint bound to IPv4 `127.0.0.1`. It has **no TLS and no passwords** (trust on loopback). Never forward or expose its port.
- Stop `hc_pgwire` cleanly (Ctrl+C / `SIGTERM`) before opening the same journal with `hc_example`, `hc_server`, or Studio. Keep `<journal>` and its entire sibling `<journal>.head` directory together.
- SQLite remains Vampiric's default. See [support limits](../../spec/support.md), [pgwire reference](../../docs/pgwire.md) and [release evidence](README.md).
- `0.0.5` adds session GUCs `default_transaction_read_only` and `idle_in_transaction_session_timeout` (`SET`/`RESET`/`SHOW`), `SET TRANSACTION` and `SET SESSION CHARACTERISTICS AS TRANSACTION`, savepoints in read-only transactions (matching PostgreSQL 18), and live idle-in-transaction timeout termination with `FATAL` `25P03` after rollback. Differential tests against disposable PostgreSQL 18 verify both N07 wire scenarios (73 strict matches, 4 asserted divergences) and N08 GUC/timeout scenarios (87 strict matches, live timeout case, 0 failures). The binary quickstart below only needs `psql` and does not run Docker. To try the GUC interactively in `psql`: `SET idle_in_transaction_session_timeout = 500;` (milliseconds; `0` disables; `SHOW idle_in_transaction_session_timeout;` prints `500ms`).

## Verify the downloads

From an empty directory on a disk-backed filesystem, download the assets from the [GitHub prerelease](https://github.com/VampiricHQ/hemocortex/releases/tag/v0.0.5). With GitHub CLI (`gh`) and GNU coreutils installed:

```sh
set -eu
gh release download v0.0.5 -R VampiricHQ/hemocortex
sha256sum -c SHA256SUMS
tar -xzf hemocortex-0.0.5-linux-x86_64.tar.gz
root="$PWD/hemocortex-0.0.5-linux-x86_64"
cmp manifest.json "$root/manifest.json"
"$root/bin/hc_pgwire" --version --json
```

Expect `"component":"hc_pgwire"`, `"pg_protocol":3`, `"ssl":false` and `"remote":false` in the JSON line. Version labels are explicit: `hc_pgwire --version` and `ParameterStatus hemocortex_version` report the Hemocortex engine version string (`0.0.1`), `manifest.json.version` and the Git tag are `0.0.5`, and `ParameterStatus server_version` is `"16.0"` (a protocol-compatibility label so libpq reports `PQserverVersion() == 160000` rather than treating the endpoint as pre-PostgreSQL 7.3). Identify Hemocortex via `hemocortex_engine`/`hemocortex_version`, never `server_version`.

## Commit embedded, write with `psql`, recover in both modes

Keep the shell open and run from the same directory. This requires `psql` (PostgreSQL client, tested with 18.7) on `PATH`.

```sh
data=$(mktemp -d "${TMPDIR:-/var/tmp}/hc-try-XXXXXXXX")
"$root/bin/hc_example" "$data/likes.hcx" init
"$root/bin/hc_example" "$data/likes.hcx" reply

"$root/bin/hc_pgwire" "$data/likes.hcx" 0 > "$data/ready.txt" 2> "$data/server.err" &
pg_pid=$!
for _ in $(seq 1 100); do
  [ -s "$data/ready.txt" ] && break
  sleep 0.05
done
cat "$data/ready.txt"
port=$(cut -d: -f2 "$data/ready.txt" | awk '{print $1}')

psql "host=127.0.0.1 port=$port user=alice dbname=appdb sslmode=disable" \
  -c "SELECT actor, target FROM likes ORDER BY actor" \
  -c "INSERT INTO likes VALUES (33, 44)"

kill -TERM "$pg_pid"
wait "$pg_pid"
"$root/bin/hc_example" "$data/likes.hcx" read
```

Expected results:

- `init` prints `likes=1 matches=0`, `reply` prints `likes=2 matches=1`.
- `hc_pgwire` prints `READY 127.0.0.1:<port> 0.0.1 <pid>`. Default SSL negotiation (`psql` without `sslmode=disable`) also works: the server answers `'N'` and continues in cleartext on loopback.
- The `SELECT` returns rows `11 | 22` and `22 | 11`, and `INSERT` reports `INSERT 0 1`.
- `SIGTERM` stops `hc_pgwire` with exit code `0`. The final `hc_example` read prints `likes=3 matches=1` — the `psql` insert committed durably and the one-way like `33 -> 44` correctly creates no match.

## Try the page-backed store with `psql`

`--create-pages` creates a new page store once with a non-zero identity. `--pages` reopens an existing store and refuses a mismatched identity with exit code `1`. Never pass `--create-pages` to an existing store you intend to keep.

```sh
"$root/bin/hc_pgwire" --create-pages "$data/pages" 314 0 > "$data/pages-ready.txt" 2> "$data/pages.err" &
page_pid=$!
for _ in $(seq 1 100); do
  [ -s "$data/pages-ready.txt" ] && break
  sleep 0.05
done
pport=$(cut -d: -f2 "$data/pages-ready.txt" | awk '{print $1}')
psql "host=127.0.0.1 port=$pport user=alice dbname=appdb" -v ON_ERROR_STOP=1 \
  -c "CREATE TABLE notes (id INTEGER PRIMARY KEY, body TEXT NOT NULL)" \
  -c "INSERT INTO notes VALUES (1, 'alpha'), (2, 'beta')" \
  -c "SELECT id, body FROM notes ORDER BY id"
kill -TERM "$page_pid"
wait "$page_pid"

"$root/bin/hc_pgwire" --pages "$data/pages" 314 0 > "$data/pages-ready2.txt" 2> "$data/pages2.err" &
page_pid2=$!
for _ in $(seq 1 100); do
  [ -s "$data/pages-ready2.txt" ] && break
  sleep 0.05
done
pport2=$(cut -d: -f2 "$data/pages-ready2.txt" | awk '{print $1}')
psql "host=127.0.0.1 port=$pport2 user=alice dbname=appdb" -c "SELECT id, body FROM notes ORDER BY id"
kill -TERM "$page_pid2"
wait "$page_pid2"
```

Expected `SELECT` output is rows `1 | alpha` and `2 | beta` on both connections.
