# Hemocortex Studio over MCP

Use an MCP client to work with a local Hemocortex database. Install the [Vamp CLI and Studio bundle](README.md#hemocortex-studio) on a trusted machine. The client launches Studio as a subprocess and exchanges JSON-RPC messages over standard input and output. MCP uses the raw database tools. Run `--mcp` separately from `--backend`. The server still identifies itself as `vampiric-studio` for protocol compatibility.

## Attach to a running project

Run `vamp db studio` and leave it running. Copy the native database address from **Connect**. In a client that accepts an `mcpServers` object, replace the example address below with the one you copied. The executable `vamp` must be on the client's PATH.

```json
{
  "mcpServers": {
    "vampiric-studio": {
      "command": "vamp",
      "args": ["db", "studio", "--mcp", "--database", "hc://127.0.0.1:4949"]
    }
  }
}
```

Clients that use TOML can launch the same process.

```toml
[mcp_servers.vampiric_studio]
command = "vamp"
args = ["db", "studio", "--mcp", "--database", "hc://127.0.0.1:4949"]
```

Only the native `hc://127.0.0.1:PORT` endpoint works here. The private browser link and HTTP API use a different port. Studio checks the server process ID on each connection. After restarting the database, update the address and restart the MCP client. Disconnecting the client leaves an attached database running.

To work without the GUI, replace the address with an absolute path to a closed `.hcx` file. Studio opens it exclusively or creates it, runs a local database listener and closes it at end of input. Keep the entire sibling `.hcx.head` directory or legacy marker file with the database. If another process owns the file, attach to its native listener instead.

## Access and limits

MCP mode starts no HTTP listener and accepts no API key. The native loopback port has no authentication or encryption. Keep it local and use a trusted client. The client can read database contents, change records, create tables and upload images. Review tool calls, particularly deletes and cascading changes. A model provider may receive tool results.

Use the [HTTP data API](README.md#connect-a-backend-over-http) for backend applications. Its data key permits catalog and row access and writes to application tables. The MCP client also has SQL, schema and image tools. Neither interface provides hosted storage, public access or per-user isolation.

| Tool | Input and effect |
| --- | --- |
| `catalog` | Pass `{}` to discover tables, column order, keys, defaults and references. |
| `rows` | Pass `table`, optionally `offset`, `limit` (1–200), `sort`, `desc` and `filter`. Returns the page and total count. |
| `query` | Pass a single read-only SELECT in `sql`. Use LIMIT for large tables. |
| `create_table` | Pass one CREATE TABLE statement in `sql`. Keep application schema changes in migrations too. |
| `save` | Pass `table` and 1–100 `changes`. Inserts, updates and deletes for that table commit together. |
| `upload` | Pass `name` and standard base64 `content` without a data URL prefix. PNG, JPEG, WebP and still AVIF files up to 512 KiB are supported. |
| `assets` | Pass `{}` or `offset` to list up to 100 images. Advance by 100 when `more` is true. |
| `asset` | Pass an image `id` to retrieve native MCP image content. |

Writes take effect immediately. Browser drafts stay separate. For `save`, use JSON strings or null for every cell, including numeric IDs. Omit an insert field for its database default. Updates and deletes require a primary key and the complete `original` array returned by `rows`. For example, to edit a two-column row, pass

```json
{"table":"stories","changes":[{"op":"update","original":["1","Moonrise"],"values":{"title":"Dawn"}}]}
```

If any original value is stale, Studio rolls back the whole batch. Read the current row before retrying. To link an image, use the ID returned by `upload` as a value in a column referencing `studio_assets(id)`. See the [example schema](README.md#store-images-and-link-them-to-records). The reserved table rejects generic saves. Use **Assets** in the GUI to delete an image.

## Try a disposable database

Run this in a shell to create a table, insert a row and read it back without an MCP client.

```sh
dir=$(mktemp -d) || exit 1
vamp db studio --mcp --database "$dir/demo.hcx" <<'JSON'
{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-11-25","capabilities":{},"clientInfo":{"name":"demo","version":"1"}}}
{"jsonrpc":"2.0","method":"notifications/initialized"}
{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"create_table","arguments":{"sql":"CREATE TABLE stories(id INTEGER PRIMARY KEY, title TEXT NOT NULL)"}}}
{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"save","arguments":{"table":"stories","changes":[{"op":"insert","values":{"title":"Moonrise"}}]}}}
{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"rows","arguments":{"table":"stories"}}}
JSON
```

Expect four replies. The last includes the row with ID `1` and title `Moonrise`. Inspect the result with `vamp db studio --database "$dir/demo.hcx"`.

Messages are newline-delimited JSON-RPC 2.0, one object per line, up to 1 MiB per request. End each request with a newline. The server supports `initialize`, `ping`, `tools/list` and `tools/call`. Notifications produce no reply. Tool results carry JSON in text content except for images. Check `isError` before using a result. Malformed requests return protocol errors. Startup failures go to standard error.
