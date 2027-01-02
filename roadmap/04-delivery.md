# Two builds and one Vampiric extension

[Roadmap](../ROADMAP.md) · [Application contracts](05-applications.md)

Use the same commit path for the embedded library and server. The server owns local files. A client never needs their path. In embedded mode the application owns the store once and lends sessions to workers. This chapter proposes a loopback transport for the prototype. Public visitors use the Vampiric apps.

## N01 Define a shared session contract

**Verified work.** [Session contract](../spec/protocol.md).

**Requires** F04 F03

**Files** In `hemocortex`, `engine/session.blood`, `protocol/{request,response,error}.blood`, `test/session_tests.blood` and `spec/protocol.md`.

1. Specify open, begin, bound execution, savepoint, commit, rollback and close. Define typed rows, change counts, constraint failures, timeouts, capacity errors and an explicit unknown commit outcome. Scope transaction handles to the owning session.
2. Keep framing separate from the engine. Define request IDs, protocol version, maximum message and result sizes, deadlines and clean shutdown behavior. Start with one in-flight operation per connection.
3. Write a Blood contract test that drives the same prescribed state transitions locally and through a recording transport. Reject stale handles, overlapping transactions and attempts to write through a read-only session.

**Verify** Run the same trace in both harnesses. Compare states and errors after every step. Simulate a missing commit reply. The caller must observe an unknown outcome and issue no automatic replay. Closing an active session must release its transaction.

**Stop** This tests the contract with a test double. It cannot satisfy the durable end-to-end checks in N02 and N04.

## N02 Prove one durable operation across a process boundary

**Verified work.** [Two-process handoff](../spec/protocol.md).

**Requires** N01 S02

**Files** In `hemocortex`, `protocol/codec.blood`, `server/{listener,connection}.blood`, `client/transport.blood`, `test/two_modes_tests.blood`.

1. Frame bounded commands and replies. Validate lengths and versions before allocation. Handle fragmented reads, partial writes, stalled clients and orderly closure. Keep the listener on loopback and bind a fixed server-owned store at startup.
2. Drive the S02 two-page transaction using a test-only operation over the real transport and the embedded session. Reuse the same log and commit code. The public protocol must never expose raw page writes or arbitrary file selection.
3. End ownership cleanly before opening the same store in the other mode. Simulate losing a reply after the server records a commit. Resolve by reading its operation ID in a fresh session.

**Verify** Commit in the embedded harness, stop it and observe the result from the server. Commit from a client, stop the server and verify through the embedded harness. Compare results after interrupted connections. Require a clear ownership error if both attempt to open the same store simultaneously.

**Stop** No user-facing write path until the full recovery tests pass. Keep the internal probe out of release artifacts.

## N03 Run the relational engine through both builds

**Verified work.** [Page-backed SQL](../server/README.md#experimental-page-backed-sql).

**Requires** N02 Q03 Q04

**Files** In `hemocortex`, `engine/{database,session}.blood`, `server/{dispatch,workers}.blood`, `client/session.blood`, `test/sql_modes_tests.blood`.

1. Wire typed bound statements and transactions to the real parser, catalog and executor. Give each client a separate transaction context. Share one store per process. Keep row and byte limits consistent across local and remote APIs.
2. Add bounded worker admission, backpressure, read and transaction deadlines, idle cleanup and orderly shutdown. Readiness requires successful recovery and a readable catalog. Drain active work within a deadline and roll back uncommitted changes.
3. Exercise create, insert, join, update, delete and savepoints from the same client test in both modes. Make a second connection read before and after a commit. Confirm request values never appear in diagnostic data by default.

**Verify** Compare returned types, columns, affected counts and failures across modes. Disconnect a client during a transaction. A new client sees no partial change and can acquire released resources. Exceed admission limits, verify bounded rejection, drain and accept the next valid request.

**Stop** Reject unsupported options before changing data. Keep a lost confirmation distinct from a known rollback throughout the transport.

## N04 Repeat crash and concurrency tests on release binaries

**Verified work.** [Native restart and concurrency tests](../spec/release-evidence.md).

**Requires** N03 Q06

**Files** In `hemocortex`, `test/{process_faults,mode_parity,parallel_clients}_tests.blood`, `spec/release-evidence.md` and the release build configuration.

1. Run the Fangmates transaction through a real embedded host and a standalone client and server. Exercise S04’s phase markers in instrumented builds. Repeat externally observable termination cases against release builds with no test-only operations.
2. Terminate the client alone, the storage owner alone and the owner during reopen. Record the last acknowledged operation outside the process. Verify database contents with a fresh process, then exchange modes with one owner at a time.
3. Coordinate two writers on independent keys and two on a conflicting pair. Include one slow reader. Validate serial outcomes, bounded waiting, admission failures and recovery after pressure clears.

**Verify** For each executable retain versions, command lines without secrets, fault schedule and recovered state. Prove the final pair has either one original like or both likes with exactly one match according to commit evidence. Repeated retries must not duplicate the match. Neither release binary accepts the test probe.

**Stop** A reproducible violation blocks R01. Record untested platforms without inferring support.

## V01 Map Blood’s SQL interface to Hemocortex

**Verified work.** [SQL adapter](../spec/integration.md#adapter-and-transaction-receipts).

**Requires** F02 N03

**Files** In `vamp_hemocortex`, `package.blood`, `adapter.blood`, `values.blood`, `errors.blood`, `adapter_tests.blood` and `README.md`.

1. Confirm the interface with `blood show sql.Db sql.Dialect sql.Val sql.Error` in a consuming workspace. Propose `.Postgres` solely to select the supported SQL builder syntax. Identify the provider and deployment mode separately. Document the exact subset and disable unsupported dialect-specific helpers.
2. Implement an embedded provider and a client provider. Translate parameters, typed rows, column order, changes and error categories without string interpolation. Enforce result limits before returning owned rows. Start with uncached execution.
3. Map transaction ownership and read-only rules. Distinguish a retryable pre-commit conflict from a lost commit response. Since `sql.Error` lacks an explicit unknown outcome, use a documented non-retryable mapping and retain a typed diagnostic with the operation ID for reconciliation.

**Verify** Exercise both provider layers with nullable UTF-8, apostrophes, booleans, integers beyond 32 bits, byte values and `RETURNING`. Confirm error mappings for duplicate and orphan rows. Simulate a dropped commit response and prove the SQL retry helper cannot replay it automatically.

**Stop** Do not introduce SQLite or PostgreSQL as a hidden execution dependency. Do not claim PostgreSQL server compatibility from the dialect flag.

## V02 Support migrations, rollback and event delivery

**Verified work.** [Migration and receipt tests](../spec/integration.md#adapter-and-transaction-receipts).

**Requires** V01

**Files** In `vamp_hemocortex`, `transactions.blood`, `migrations_tests.blood`, `transaction_tests.blood` and `test/fixtures.blood`.

1. Exercise the actual `sql.migrate` path. Support creation of the version ledger, ordered reads and bound checksum inserts. Serialize migrators. Commit each migration’s DDL and ledger update together.
2. Implement managed savepoints, rollback, release and failure handling. Cover script boundaries, sequential batch behavior, query budgets and nested `sql.InTx` scopes. Do not rely on private SQL package hooks.
3. Queue application events until the outer transaction succeeds. Discard rolled-back events. Reconcile an uncertain reply by reading a durable action record before accepting another action with the same identity.

**Verify** In both modes apply a migration twice and expect one application then zero. Change an applied checksum and require a mismatch. Interrupt between DDL and ledger insertion. Verify no partial schema. Roll back an inner write, release another and roll back the outer transaction. A later successful commit produces one visible change.

**Stop** Do not send public notifications during a retry or treat an event delivery failure as grounds to replay a committed mutation.

## V03 Select the same provider at every generated entry point

**Verified work.** [Generated provider verification](../spec/integration.md#generated-vampiric-provider).

**Requires** V02

**Files** In `vampiric-web/framework`, `vamp/templates/app/{main.blood.in,config/workers.blood.in,db/migrations.blood.in}`, `vamp/db.blood`, `web/database.blood` and `test/provider_smoke_tests.blood`.

1. Generate one editable provider selection shared by boot, workers, tasks, database preparation, status and readiness. Preserve the current default for apps that omit the setting. Use explicit configuration for the embedded path or private server endpoint.
2. Replace SQLite-only catalog checks in the new path with actual Hemocortex schema inspection. A CLI migration releases embedded ownership before app startup. When a server owns the files, the CLI connects through it. Keep migration grants separate from normal requests.
3. Start two workers and a second client. Pass one engine handle to embedded workers or use bounded connections to the same server. Never open one independent store per request.

**Verify** Generate a disposable app and prepare it twice. Seed through the CLI, read through HTTP, write through one worker and read from another. Restart the app and verify the write. Repeat in both modes. Invalid configuration must fail explicitly. Regenerate the existing SQLite app and run its unchanged smoke tests.

**Stop** No implicit provider fallback or migration of existing application data.

## V04 Prove parity against the existing framework tests

**Verified work.** [Framework provider parity](../spec/integration.md#framework-provider-parity).

**Requires** V03 N04

**Files** In `vampiric-web/framework`, `web/{database_tests,database_pg_tests}.blood`, `journal/test/{query_tests,transaction_tests}.blood`, proposed `test/hemocortex_fixture.blood` and `test/hemocortex_tests.blood`.

1. Extract shared expectations where appropriate. Keep provider-specific DDL and disposable fixture startup outside model code. Use native Blood tests, bounded timeouts and owned temporary directories.
2. Check the adapter contract, generated keys, exact 64-bit values, unique and foreign keys, stable paging, visibility changes, nested rollback, after-commit reads and connection recovery in both Hemocortex modes.
3. Re-run SQLite and explicitly enabled PostgreSQL cases. Record supported, failed and skipped cases. Preserve offline checks when external servers are unavailable.

**Verify** A prepared app returns rows 7 then 42 when titles tie. Withdrawing 7 changes both count and detail. Inner rollback preserves an outer write. Outer rollback publishes nothing. Confirm a requested provider suite fails if no matching cases run. Document actual revisions and command output.

**Stop** Do not weaken existing assertions to achieve parity. Track each gap by test name.

## V05 Install the adapter and generate all three examples

**Verified work.** [Adapter installation and example verification](../spec/integration.md#installing-the-adapter-and-examples).

**Requires** V04 A07

**Files** In `vampiric-web/framework`, `vamp/{extensions,add_starters,commands,project}.blood`, `vamp/README.md` and `test/cli_smoke_tests.blood`. In `vamp_hemocortex`, release metadata and guide. In `vampiric.dev`, `site/ecosystem/catalog.json`.

1. Pin compatible engine, adapter, framework and app revisions. Verify tagged packages from clean consumers. Keep the five project releases acyclic by pinning the CLI’s example sources separately from the framework libraries the apps consume.
2. Implement the proposed `vamp add hemocortex` and `vamp new my_app --example nightwire --database hemocortex` flows. Repeat for Coven and Fangmates. Show dependencies, capabilities and config changes in a preview. Preserve local edits, support repeated setup and leave a usable prior state on failure.
3. Teach a generated example to switch modes through configuration. Document the exact setup, migration and launch commands only after verification. Add the tagged extension to the site’s catalog and test its generated instructions.

**Verify** Begin outside all source trees. Create each example, prepare it, serve a page and replay one action per mode. Compare with the independent app checkout. Test an unavailable dependency, conflicting local edits, a second installation and a plain generated app without the extension.

**Stop** These CLI spellings are proposals. Keep them out of current user instructions until the corresponding command and release tests pass.
