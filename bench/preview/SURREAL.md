# SurrealDB 4.1.5 preview control

The Blood client opens one [JSON RPC WebSocket](https://surrealdb.com/docs/reference/protocols/rpc-protocol) at `ws://127.0.0.1:PORT/rpc`. It signs in once as the disposable server's `preview` user. Timed operations include query construction, WebSocket masking, a single request and reply, and typed JSON decoding. The client never retries or reconnects during a run.

Each round uses a new `main/previewN` database. The schemafull `stories` table has a signed numeric record ID and an integer score. [Record IDs and record ranges](https://surrealdb.com/docs/reference/query-language/language-primitives/data-types/record-ids) address the primary keys directly. A ten-row query reads a half-open range with explicit ascending ID order and a limit of ten. The update targets a single record and checks the returned ID and new score. A missing record invalidates the update. Both modes check the version, record count and all 1,024 final scores using the common trace.

Use disposable credentials, a fresh local disk-backed [Docker volume](https://surrealdb.com/docs/running/docker), and the exact official image below. The [SurrealKV sync option](https://surrealdb.com/docs/reference/cli/db/commands/start) requests synchronization before acknowledgment of each transaction. The client cannot attest storage settings over RPC, so check the startup log and volume mapping before recording results.

```sh
export HC_PREVIEW_SURREAL_PASSWORD="$(openssl rand -hex 32)"
export SURREAL_USER=preview SURREAL_PASS="$HC_PREVIEW_SURREAL_PASSWORD"
volume=$(docker volume create)
image=surrealdb/surrealdb@sha256:e6be8b4861a993cf2a6214723540c090716efb95c205e8be10904d56327467dc
cid=$(docker run -d --cpuset-cpus=4 -p 127.0.0.1::8000 -e SURREAL_USER -e SURREAL_PASS \
    --mount "type=volume,src=$volume,dst=/data" "$image" start 'surrealkv:/data/preview.db?sync=every')
address=$(docker port "$cid" 8000)
port=${address##*:}
curl -fsS --retry 10 --retry-delay 1 --retry-all-errors "http://127.0.0.1:$port/health"
docker logs "$cid" 2>&1 | bgrep -j1 -F 'Sync mode: every transaction commit'
docker inspect --format '{{json .Mounts}}' "$cid"
```

Run the two calls below in the study's assigned order for each round. Use a fresh output file and check both exit codes. If restarting the server to test persistence, check readiness and read its assigned port again before verification. A successful restart demonstrates persistence across that restart. It does not simulate sudden power loss.

```sh
taskset -c 2 tmp/hc_preview time surreal "$port" "$round" > "tmp/$round-surreal.csv"
taskset -c 2 tmp/hc_preview verify surreal "$port" "$round" >> "tmp/$round-surreal.csv"
```

Remove only this temporary server and its volume after the last round.

```sh
docker stop "$cid"
docker rm -v "$cid"
docker volume rm "$volume"
unset HC_PREVIEW_SURREAL_PASSWORD SURREAL_USER SURREAL_PASS
```
