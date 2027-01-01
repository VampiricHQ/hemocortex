# Fangmates transaction console

This small Blood example plays one side of a reciprocal like. It uses the same SQL commands in the embedded process or through the loopback server. Use a fresh disposable directory on a trusted local machine. The page format is experimental.

Build both programs at the workspace root with Blood 0.0.30.

```sh
mkdir -p tmp
blood build hc_fang.main --frozen --release -o tmp/hc_fang
blood build hc_server_cli.main --frozen --release -o tmp/hc_server
tmp/hc_fang --create tmp/pair 42
```

Enter each command on a separate line.

```text
like 11 22
confirm
read
quit
```

The preview is provisional. Confirming it saves the directed key `11>22`. A read now shows `likes=11>22 matches=-`. Use `cancel` to roll back a preview. Leaving the console with a pending preview also releases it.

Once the console exits, start the server.

```sh
tmp/hc_server --pages tmp/pair 42 0
```

Use the port printed in the startup greeting in another terminal. For example, if it reports port 41001, run `tmp/hc_fang --client 41001`. Only the server opens the files. Enter the reciprocal like.

```text
like 22 11
confirm
read
quit
```

The expected result is `likes=11>22,22>11 matches=11/22`. Repeating a confirmed like leaves a single canonical match. The two directed primary keys and the ordered pair key enforce this property.

A `busy` reply means this attempt was rejected. Start a new preview to retry. An `unknown` reply or a missing final line requires reconciliation. Open a fresh session and read the directed keys before deciding whether to repeat the operation. The console never retries automatically.

After stopping the server, reopen the same store with `tmp/hc_fang --embedded tmp/pair 42`. Use `read` to inspect it again. A store has one owner at a time. See the [server limits](../server/README.md) and [native crash evidence](../spec/release-evidence.md).
