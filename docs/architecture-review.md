# Hemocortex entry points and compatibility

This review covers the Blood 0.0.24 development workspace and adjacent development clients. The [published preview](../releases/0.0.1/QUICKSTART.md) has a smaller interface. A matching engine string alone does not establish compatibility.

## Where behavior lives

| Workflow | Entry points and owner | Evidence and limits |
| --- | --- | --- |
| Embed the database | [Engine](../engine) provides `hemocortex.Open` and the experimental paged provider. [Examples](../examples) exercise the SQL interface independently of Web and Vamp CLI. | Ran init, reply and read against one journal, then read the restored copy. Page format and v1 migration have separate [support limits](../spec/support.md). |
| Run a database process | [Server](../server) owns the journal or page directory, process lifecycle and loopback listener. [Client](../client) implements SQL over the wire. | Attached Studio over MCP to an independently launched server and checked it survived client exit. No remote listener or managed connection pool was involved. |
| Maintain data | [Maintenance](../tools/maintenance) owns offline backup, verification, restore, upgrade and page operations. [Recovery tests](../test) cover rollback and reopening. | Journal backup, verify and restore returned matching receipts. Follow [operations](operations.md) for format-specific procedures. Disk pressure is an independent [pinned tool](../tools/pressure/package.blood). |
| Edit an application's own tables | [Raw Studio](../studio/README.md) exposes tables, relationships, images, CSV, a developer API and read-only SQL. [MCP](../studio/MCP.md) uses standard I/O. | Keep the broad developer key local. An MCP initialization check establishes transport compatibility only. |
| Serve an app | [Backend core](../studio/backend/core) owns typed rows, policy checks, users, files, change events, API requests and schema review. [Local adapters](../studio/backend/local) supply development identity and project state. | The private Cloud service supplies hosted identity, routing and deployment grants. Compare the same [client scenarios](app-clients.md) against each loopback host. Both SDKs default to batch reads. Standalone Studio and Cloud with SSE enabled support [continuous subscriptions](../studio/backend/README.md#follow-table-changes). |
| Integrate existing apps | The separate JavaScript and Rails clients consume the project HTTP API. Vamp CLI owns startup, file checks, type generation and the schema push workflow. | Next.js and Rails used locally built clients. Review and retry were exercised against a local Cloud process. The schema workflow adds structure only. Data, account provisioning and production rollout remain separate. |
| Publish guidance | The hemocortex.com Blood site owns the public guide. The CLI site owns command syntax. | Built the site locally and checked the generated docs for the schema command. No public site was published. |

## Launch and process ownership

The [standalone schema package](../schema/README.md) has no database or framework dependency. Both Studio hosts use it when encoding and decoding schema files. The CLI development workspace carries the same two package files for offline checks. The local owner can reveal a separate key for the current launch. The [local adapter](../studio/backend/local/deploy.blood) accepts only project 2. Cloud maintains its own project grants and revocation history. Both hosts compare against the destination again inside the transaction and apply the shared schema diff.

An earlier backend check opened one connection to verify a process and another for database work. Port reuse could direct the second connection to a different process. The backend now uses `hc_client.OpenVerified` for initialization, requests and cleanup. This checks the expected PID on the actual connection and retains it across idle reconnects. Existing `hc_client.Open` callers keep their previous behavior. PID checks assume trusted loopback.

The [server](../server/README.md) and [Studio](../studio/README.md) now support a database-free JSON capability report. A launcher can check report version 1 and pass `--require-launch 1` to Studio. A mismatched launch version exited before creating the requested journal. The tested CLI launches Studio using the existing arguments. Automatic capability negotiation remains open.

### Mixed-version checks

Using the locally archived Linux x64 CLI 0.0.18 bundle after checking its adjacent checksum, set `VAMP_HC_STUDIO` to the absolute path of the development Studio binary. The [MCP example](../studio/MCP.md) created the stories table, saved Moonrise and read row 1. Reversing the pairing with the development CLI and bundled 0.0.18 Studio read the same row on reopening. This checks the raw database and MCP workflow only. Neither schema deployment nor newer backend journals were tested with older binaries.

Both CLI builds created `storage/databases/development.hcx` in fresh directories. Adding a second database at `tmp/development.hcx` made the development CLI return `VAMP_DATABASE_PATH` until the caller selected a file. Keep the backend journal separate.

## Reproduce the independent checks

Build the development executables from the workspace root. Use a fresh private directory for all data and leave the original journal closed during maintenance.

```sh
mkdir -p tmp
blood build hc_example.main -o tmp/hc_example
blood build hc_maintain_cli.main -o tmp/hc_maintain
blood build hc_server.main -o tmp/hc_server
blood build hc_studio.main -o tmp/hc_studio
tmp/hc_server --version --json
tmp/hc_studio --version --json
tmp/hc_example tmp/independent.hcx init
tmp/hc_example tmp/independent.hcx reply
tmp/hc_maintain backup tmp/independent.hcx tmp/archive
tmp/hc_maintain verify tmp/archive
tmp/hc_maintain restore tmp/archive tmp/restored
tmp/hc_example tmp/restored/database.hcx read
```

Expect two likes and one match. For the attachment check, start `tmp/hc_server tmp/independent.hcx 0`. Give an MCP client `vamp db studio --mcp --database hc://127.0.0.1:PORT` with the printed port. Close the client and verify that the original server still owns the listener. Stop the server separately.

For the [paged SQL procedure](operations.md), start the server with `--create-pages` and run the MCP example on its printed port. Stop the server, back up and restore the page directory, then open the restored directory with `--pages`. In this run both receipts reported identity 74 and sequence 3. A new MCP connection read the original Moonrise row. An earlier attempt using `hc_example --create-pages` produced `Error.Decode` at backup. That example writes raw pages, which the SQL-only backup tool cannot interpret. Its independent reply, checkpoint and reopen checks returned sequence 2 with one match.

## Development verification

With Blood 0.0.24 on Linux, `blood check --frozen` and `blood lint` passed. The first workspace pass timed out during a release-server test whose 30-second limit interrupted its nested build. The test now allows the build its existing 180-second budget plus 60 seconds for the loopback exercise, consistent with other release tests. The default `blood test` rerun passed 346 checks and skipped the opt-in browser journey. Eight focused native server and backend checks passed.

The first separate Chromium run returned an I/O error with no specific failing operation. The retry with output enabled passed the backend and raw editor journeys, including reopening the database. The intermittent failure remains unexplained. The public site passed check, lint and all 12 tests in each of the default and native runs. The local release build contained both the explicit database selection example and schema instructions.

## Evidence outside the application path

The [workspace](../workspace.blood) includes the reference implementation, probe, crash child, pair probe, Fang and the storage, commit and group-server benchmark packages. The Studio vendor directories supply the pinned Web runtime. The [application journeys](../bench/journeys), [preview comparison](../bench/preview), commit experiment runners and summaries, pressure tool and [release checks](../releases/0.0.1) have independent inputs or pins. Inventorying those packages does not repeat their historical experiments. No new benchmark scores, durability claims, release certification or changes to the default engine follow from this review. External applications beyond the local examples and SDK checks still need their own upgrade runs.
