# Changelog

## Unreleased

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
