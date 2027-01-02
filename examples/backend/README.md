# From a local app to a second backend

These files describe the same empty tables as the development sandbox. Each signed-in user owns their `notes`. The optional `done` field is visible to that user. Anyone using a registered client can read `posts`. Keep real content out of this exercise.

## Run the app locally

If you have the [Linux preview](../../docs/app-clients.md#install-from-the-linux-preview), it includes both example files, Vamp, Studio, the npm tarball and the Rails gem. Follow its install steps from the unpacked directory.

Use matching development builds of Vamp and Studio. From this folder, run

```sh
vamp db schema check --access hemocortex-access.json
vamp db studio --sandbox --schema hemocortex.json --access hemocortex-access.json --app-origin http://localhost:3000 --port 45217 --approve-test-users --no-open
```

This disposable listener approves fictional `.test` sign-ins automatically. Omit `--approve-test-users` for manual approval under **App users**. Keep the terminal open. Ctrl+C removes the temporary database.

From your existing app, install the [JavaScript package or Rails gem](../../docs/app-clients.md#try-a-disposable-backend). To preview the integration, use the environment of the app process.

```sh
export HEMOCORTEX_URL=http://127.0.0.1:45217/api/v1/2
export HEMOCORTEX_CLIENT_ID=1
export HEMOCORTEX_APP_ORIGIN=http://localhost:3000
vamp db connect --from-env --setup nextjs --dry-run
```

Choose `nextjs`, `javascript` or `rails`. After reviewing the proposed files, repeat without `--dry-run`. Check that guest requests can read posts and two signed-in users see separate notes.

## Start a fresh preview

With the development CLI and private Cloud runtime, [create an isolated preview](../../docs/app-clients.md#create-an-isolated-preview) using this folder as `APP_FILES`. You can register your app at creation time. Omit the access file to keep both tables closed. Existing projects use the reviewed deployment below.

## Deploy the definitions and access

For a private Cloud project with [managed environments](../../docs/app-clients.md#connect-and-deploy-using-the-entered-environment), open **Staging Studio** from the manager’s Settings. Check the environment, project number and URL. Use `vamp cloud backend enter --project 2 --environment staging` with your project number. Stay in staging through step 4. With the development CLI, replace `--from-env` below with `--managed staging --project 2` to use the entered environment and saved CA. Keep the same separate schema and access grants.

For a persistent project with its own directory, [initialize a dedicated Cloud runtime and register the app](../../docs/app-clients.md#run-a-dedicated-backend). Keep the editor running during deployment. Use the endpoint printed by `vamp cloud backend serve`, including the project number.

Use a fresh test backend on a separate Studio or [create one with Vamp](../../docs/app-clients.md#create-a-backend-with-vamp) in a development Cloud editor. Never publish this example over real tables with the same names. An existing table can become public as soon as you confirm access. Work from this folder in a separate terminal. For `--from-env` only, set `HEMOCORTEX_URL` to the **destination** endpoint. Use a private environment for each key.

1. With the destination schema key as `VAMP_SCHEMA_KEY`, run `vamp db schema push --from-env`. Review additions and repeat with `--apply CODE` if needed. New tables are closed.
2. With the destination access reader as `VAMP_ACCESS_KEY`, use `vamp db access pull --from-env --output before.json` from a private copy of this folder outside Git. Keep the export for restoration.
3. Switch `VAMP_ACCESS_KEY` to the publish key. Run `vamp db access push --from-env` and check the destination, users, fields and registered clients. To proceed, repeat with `--apply CODE --confirm 'PHRASE'` using the values in this review. Run `vamp db access push --from-env --check` to confirm both tables match.
4. For managed staging, use `vamp cloud backend show --project 2` and register your app there if needed. Print the settings with `vamp db connect --managed staging --project 2 --client 1` using its client number, then run `vamp cloud backend leave`. Other destinations can use their creation receipt or **API clients**. Update the API URL, client ID and app origin together, then sign in again. Rows, accounts, files, sessions and sandbox approvals stay behind. Revoke the deployment keys when finished.

To restore access, [review the saved file](../../docs/app-clients.md#deploy-api-access-with-vamp) with `vamp db access push --from-env --file before.json`. A selective file leaves other tables unchanged. The schema additions stay in the destination.
