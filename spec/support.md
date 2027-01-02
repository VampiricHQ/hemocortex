# Experimental support in Hemocortex 0.0.1

Use fictional, disposable data on a trusted Linux development machine. The [preview](../releases/0.0.1/) is opt-in. SQLite remains the default for Vampiric applications. There is no production support, stable file format or compatibility guarantee for a future release.

| Path | What we tested | Limits |
| --- | --- | --- |
| Embedded | Blood 0.0.24, native Linux x86-64, local Btrfs | One exclusive owner per database. Close the provider before switching modes. |
| Standalone | Same engine in a separate process, IPv4 loopback, [wire v1](protocol.md) | At most 32 peers. No authentication, remote listeners or TLS. Use only on a trusted host. |
| Downloaded binaries | x86-64-v3 CPU, glibc 2.44 on the build host and glibc 2.43 in an Ubuntu 26.04.1 container | The container used overlayfs on the same Linux kernel. No other platforms or CPUs qualified. |
| [Vampiric adapter](https://github.com/VampiricHQ/vamp_hemocortex/tree/v0.0.1) | Both providers expose Blood `sql.Db`. The same model code and parameter binding work in both modes. | The extension pins engine and client `860d7cd`. The release server uses `387212a`. See the [handoff test](../releases/0.0.1/probe/). |
| [Application workflows](../bench/journeys/) | Nightwire, Coven and Fangmates, private fixtures and restart | The comparison includes SQLite, PostgreSQL, MySQL and MongoDB. SurrealDB appears only in the [single-client measurements](../bench/preview/). |

## Durability and switching modes

For the current source tree see the [write and recovery results](write-reliability.md). They cover a development build and leave the support boundaries of the downloadable preview unchanged.

The [development candidate review](../releases/candidates/bc7a0a4/decision.md) checks the newer application builds against their benchmark inputs. It keeps Hemocortex opt-in. The supported paths and limits above describe the original 0.0.1 download.

The [offline maintenance guide](../docs/operations.md) describes work added after 0.0.1. Build the tool from a checkout containing that guide. The 0.0.1 downloads remain unchanged.

The optional [Hemocortex Studio development build](../studio/README.md) opens one local journal or attaches to a loopback server with `SHOW COLUMNS`. In the raw editor, the browser owner and application data key can read and modify tables. Both expire when Studio stops. The native database port accepts local clients without authentication. Keep both listeners private.

[`vamp db studio --backend`](../studio/backend/README.md) initializes a dedicated database. Its owner sign-in is separate from the app API’s user sessions and table policies. Older mixed journals and unrelated catalogs are refused. [Start with a separate file](../studio/backend/README.md#keep-an-older-journal-safe) and preserve the original journal and its entire sibling directory. The private JSON export covers selected project data. Use offline maintenance for recovery.

The opt-in PostgreSQL v3 loopback adapter (`hc_pgwire`, [guide](../docs/pgwire.md)) serves either store over protocol 3.0 on IPv4 `127.0.0.1` using trust authentication with no TLS. Default `max_clients` is 16 (range 1–64, excess startups fail `53300`) and default idle timeout is 60,000 ms. It executes [SQL](sql.md) through the same session API, supports a bounded extended-protocol and savepoint subset, bounded `COPY ... FROM STDIN` and `COPY ... TO STDOUT` in text and CSV formats (32 MiB input / 500k row / 1024 column caps; server files, `PROGRAM` and binary `COPY` rejected `0A000`), and reports unknown commit outcomes as `40003` before closing without replay. It does not implement replication or general `pg_catalog` (only two exact allowlisted `pg_catalog.pg_type` introspection patterns are answered from static PG 18.6-measured rows, covering `postgres.js` default `fetch_types: true` startup and Ruby `PG::BasicTypeMapForResults`/`ForQueries`/`BasedOnResult` initialization; all other `pg_catalog` queries and ORM/ActiveRecord reflection fail cleanly). `server_version` is a protocol label (`"16.0"`) while `hemocortex_engine` and `hemocortex_version` ParameterStatus and `--version` report the real engine. Never expose or forward its port beyond loopback, and close it before opening the same store in embedded, `hc_server` or Studio modes. Its verified native runs on this Linux host used `psql` 18.7 (libpq 18.7, including `\copy`), a compiled C libpq 18.7 test client, Ruby `pg` 1.7.1 (libpq 19.0, including `copy_data` and verified `PG::BasicTypeMapForResults`/`ForQueries` typed encode/decode), Bun 1.5 `Bun.SQL`, `node-postgres` `pg` 8.23.1 `Pool` on Node 26, `postgres.js` 4.4.0 on Node 26 (default `fetch_types: true` and `fetch_types: false`) and `psycopg` 3.3.11 (binary backend) on Python 3.12 (including `cur.copy`). Loopback differential runs against disposable local `postgres:18` containers (durability settings `on`, verified cleanup) pass N07 73 strict cases (+4 asserted divergences), N08 87 strict (+1 live timeout and 1 asserted isolation divergence), N09 423 strict, N10 66 strict, N11 `COPY` 74 strict cases (+5 asserted `COPY` divergences) per store on both journal and page stores, and N12 catalog projection 10 strict cases (+1 asserted non-allowlisted divergence) on both journal and page stores with 0 failures — this establishes bounded scenario compatibility only, never general PostgreSQL equivalence or remote deployment support.

The default provider keeps the catalog in memory and replays the full [logical journal](format.md) on open. A growing history increases startup cost. Keep the closed `.hcx` file and the entire sibling `.hcx.head` directory together. On version 1 the sibling is a file. Do not edit, remove or mix these pieces. Never copy an open journal. This preview has no qualified online backup or restore procedure.

A new journal uses version 2. Hemocortex syncs the journal, renames an already synced marker inside its directory and syncs that directory before acknowledging success. This assumes durable file and directory sync, locking and atomic same-directory rename. Existing version 1 journals retain the three-sync protocol. See [process crashes](release-evidence.md) and [simulated storage failures](crash-evidence.md). Pulling power from physical hardware was outside these tests.

Close one owner, then open the same path in the other mode. If a reply is lost or the outcome is unknown, reopen and check the logical result before retrying. For a definite conflict retry the entire transaction from a fresh snapshot. See [outcome rules](outcomes.md).

## Sizing a disposable fixture

- The [SQL subset](sql.md) accepts at most 1 MiB of SQL text and 65,536 tokens. Journal transactions have a 16 MiB body limit, up to 16 savepoints and at most 32 active transactions per database. Stale writes can return `Busy`.
- Protocol v1 caps a body at 1 MiB, parameters or columns at 1,024, rows at 16,384 and cells at 65,536. Embedded page-backed SQL also applies these result limits.
- [Page storage](catalog.md) uses a separate directory and identity. There is no automatic conversion from a logical journal. The catalog materializes at most 4,095 chunks, with blobs up to 65,536 bytes. A write may change at most 1,024 entries and 63 tree pages. Even disjoint writes can conflict when the catalog is read in full. [Page WAL](wal.md) batches hold up to 64 distinct 4 KiB pages including the root.

The [single-operation timings](../bench/preview/) measure latency with one client. The application tests establish behavior. Neither establishes a request rate, a memory budget for deployment or a reason to change the default.
