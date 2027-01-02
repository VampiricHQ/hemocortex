# Connect an existing app

Use the same project API in standalone Studio and the private Cloud editor. These instructions use development builds. Keep listeners on loopback and use fictional accounts.

The app writes in this guide model the planned [Vampiric Cloud](https://vampiric.cloud/) **Server backend**, where access policies govern reads and writes. Cloud’s **Embedded DB** plan reserves editing for Hemocortex Studio. Clients can read only published snapshots. This restriction applies to that managed service. An application embedding the open-source engine locally can still write its own database.

| What you want to do | Start here |
| --- | --- |
| Test an app now | [Install from the Linux preview](#install-from-the-linux-preview) or [use adjacent source checkouts](#try-a-disposable-backend) |
| Add routes and types | [Generate app files with Vamp](#set-up-the-integration-files), then wire up [Next.js](#nextjs-app-router) or [Rails](#rails) |
| Keep data after restart | [Use a persistent local journal](#start-in-an-existing-repository) or [run a private preview](#run-a-preview-in-the-background) |
| Move a schema and its access rules | [Open staging or production](#manage-staging-and-production), [deploy the schema](#transfer-a-reviewed-schema) and [review access separately](#deploy-api-access-with-vamp) |
| Switch an existing app | [Check the destination’s registration and exported settings](#connect-and-deploy-using-the-entered-environment) with `vamp db client verify --check-env` |
| Save a recovery point | [Checkpoint a suspended managed environment](#checkpoint-a-managed-environment) or [back up a dedicated directory](#recover-a-dedicated-backend) |

## Install from the Linux preview

Unpack the Linux x86-64 developer preview and open a terminal in `checkpoint-preview/`. Earlier `target-preview/` and `owner-preview/` kits support the same local setup. Check `bin/vamp help cloud backend checkpoint` for the managed recovery workflow. The npm tarball and Ruby gem are local previews. You can run this exercise without the private Cloud runtime or a Cloud account.

```sh
sha256sum -c SHA256SUMS
bin/vamp db schema check --access hemocortex-access.json
bin/vamp db studio --sandbox --schema hemocortex.json --access hemocortex-access.json \
  --app-origin http://localhost:3000 --port 45217 --approve-test-users --no-open
```

This disposable database approves sign-ins for fictional `.test` addresses automatically. Anyone with access to this machine can use that feature. Keep it running only for the exercise.

In a second terminal in the same unpacked directory, run these exports, then change to the root of your app.

```sh
export PREVIEW="$PWD"
export PATH="$PREVIEW/bin:$PATH"
export HEMOCORTEX_URL=http://127.0.0.1:45217/api/v1/2
export HEMOCORTEX_CLIENT_ID=1
export HEMOCORTEX_APP_ORIGIN=http://localhost:3000
```

| App | Install in your app | Preview generated files |
| --- | --- | --- |
| JavaScript | `npm install "$PREVIEW/packages/vampiric-hemocortex-0.14.0.tgz"` | `vamp db connect --from-env --setup javascript --dry-run` |
| Next.js App Router | `npm install "$PREVIEW/packages/vampiric-hemocortex-0.14.0.tgz"` | `vamp db connect --from-env --setup nextjs --dry-run` |
| Rails | Run `gem install --local "$PREVIEW/packages/hemocortex-rails-0.15.0.gem"`. Add `gem "hemocortex-rails", "= 0.15.0"` to the Gemfile and run `bundle install --local` with the app’s other dependencies installed. | `vamp db connect --from-env --setup rails --dry-run` |

Run `node node_modules/@vampiric/hemocortex/examples/sandbox.mjs` or `bin/rails runner "$(bundle show hemocortex-rails)/examples/sandbox.rb"`. Each example checks public reads, separate private notes for two users and sign-out.

Review [the generated files](#set-up-the-integration-files), repeat the setup command without `--dry-run` and start the app. Rails also needs `draw :hemocortex` in the routes block. A second setup run leaves matching files unchanged. Stop the sandbox with Ctrl+C to remove its journal. Files created in your app stay in place.

## Try a disposable backend

Use matching development builds. Check that `vamp help db studio` lists `--sandbox`. From an existing app, start a temporary backend with a registered client and two empty tables.

```sh
vamp db studio --sandbox --app-origin http://localhost:3000 --approve-test-users --port 45217 --no-open
```

This example enables unattended sign-in for fictional `.test` addresses on project 2, client 1. **Anyone with local access can sign in as a test user.** Use a trusted machine and disposable data. Omit `--approve-test-users` to approve each sign-in in Studio. Recovery always needs approval.

In another terminal, choose the app you want to test.

| App | Try it |
| --- | --- |
| JavaScript | Run `npm ci && npm run build` in the adjacent `hemocortex-js` checkout, then `npm install ../hemocortex-js` in the app. Run `node node_modules/@vampiric/hemocortex/examples/sandbox.mjs`. |
| Next.js | Install the same package. Preview the [integration files](#set-up-the-integration-files) below and add the [sign-in page](#nextjs-app-router). |
| Rails | Add `gem "hemocortex-rails", path: "../hemocortex-rails"`, run `bundle install`, export the three settings below and run `bin/rails runner ../hemocortex-rails/examples/sandbox.rb`. |

```sh
export HEMOCORTEX_URL=http://127.0.0.1:45217/api/v1/2
export HEMOCORTEX_CLIENT_ID=1
export HEMOCORTEX_APP_ORIGIN=http://localhost:3000
vamp db connect --from-env --json
vamp db query --from-env --table posts
```

The examples require automatic test approval. They read public `posts`, write private `notes` with an optional boolean `done` field, check that two users see separate rows and sign out. Neither example needs the Studio key. Ctrl+C stops the sandbox and deletes its journal. Restart to reset the project.

To try the same tables in a persistent development project, start with the [deployable example](../examples/backend/README.md). It includes the schema and a separate access file you can review before publishing.

### Test your own schema

In standalone Studio or the Cloud editor, open **Schema → Transfer API access → Test this schema in a local sandbox** as the owner. Save both downloads to a private folder and run the displayed command there. For a source project numbered 7, use

```sh
vamp db studio --sandbox --app-origin http://localhost:3000 --port 45218 --schema hemocortex-schema-7.json --access hemocortex-access.json
```

The local client is still project 2, client 1. Use the new `vamp db connect` command from the terminal. Your definitions replace the sample tables. No rows, accounts, sessions, files or credentials follow the schema. Use your own app tests with these definitions. The [sandbox reference](../studio/backend/README.md#run-a-disposable-sandbox) covers CI, cleanup and incompatible files.

## Create a backend with Vamp

Use a development Cloud editor on a trusted machine for a persistent test project. Check that `vamp cloud backend --help` includes `create` and `register`. This workflow works from a plain app directory. Projects created here share the editor journal. For a separate database and listener, [run a dedicated backend](#run-a-dedicated-backend). Both workflows run locally.

1. Open the editor on its numeric loopback address. Enable dashboard sign-in with a fictional account. Under **Account → Connect Vamp CLI**, choose **Create backend sign-in code**.
2. Supply the code privately as `VAMP_CLOUD_CODE` for login. It works once within five minutes. Keep it out of source, command arguments, logs and your app environment. Use the exact editor origin in place of the example below.

```sh
vamp cloud backend login --origin http://127.0.0.1:4181
unset VAMP_CLOUD_CODE
vamp cloud backend list
vamp cloud backend create --name 'Field Notes' --client-name Web --app-origin http://localhost:3000
```

Check the proposed name and exact app origin. Repeat the create command with `--apply CODE` using the returned code. The backend and first registration are saved together. Omit both client options to register an app later. To recover a lost response, retry the same approved command in the same session. If a review is stale, inspect the current state and review again.

Suppose the new project is 3 and the Web client is 1. Use the IDs from your own output. Keep the editor origin and app origin distinct.

```sh
vamp cloud backend show --project 3
export HEMOCORTEX_URL=http://127.0.0.1:4181/api/v1/3
```

The project starts empty. [Deploy your schema and access files](../examples/backend/README.md#deploy-the-definitions-and-access) using separate keys from the project's **Settings**. Check the public and owner-only tables before generating types. In your app directory, install the [npm package or Rails gem](#try-a-disposable-backend) and preview the [setup files](#set-up-the-integration-files).

```sh
vamp db connect --origin http://127.0.0.1:4181 --project 3 --client 1 --app-origin http://localhost:3000 --setup nextjs --dry-run
```

Choose `nextjs`, `javascript` or `rails`. Repeat without `--dry-run` to create the files. Use a fresh app sign-in on this destination. Approve the request in Studio under **App users**.

### Manage registered apps

The backend owner can copy project-specific commands from **Settings → Manage app clients with Vamp CLI**. To add an app on a different origin, review `vamp cloud backend register --project 3 --client-name Rails --app-origin http://localhost:3001`. Check the registration before repeating with its own `--apply CODE`. Run `vamp cloud backend show --project 3` to see client IDs, the endpoint and usage counts.

To remove a registration, review `vamp cloud backend revoke --project 3 --client 1`. Applying it ends that client's sessions and cancels pending sign-ins. Other clients and existing records stay in place. Run `vamp cloud backend logout` when finished. This ends the one-hour management session. Revoke deployment keys separately in **Project keys**.

## Run a dedicated backend

Use this option to test a persistent project with its own directory, writer and API. It requires a matching **private Cloud development runtime** in addition to Vamp. The public CLI and `hc_studio` alone support the [disposable sandbox](#try-a-disposable-backend). No Cloud account or private code is needed for that sandbox.

From the Cloud server's `studio/` directory with built assets, set `RUNTIME` to the absolute path of the trusted runtime. Use a new directory under an existing private parent outside Git. Choose a positive project number and a fictional owner.

```sh
export BACKEND_DIR="$HOME/.local/share/orchard-17"
vamp cloud backend init --runtime "$RUNTIME" --directory "$BACKEND_DIR" --project 17 --name Orchard --owner owner@field.test
vamp cloud backend serve --runtime "$RUNTIME" --directory "$BACKEND_DIR" --project 17 --port 4181 --editor
```

1. Visit `http://127.0.0.1:4181/account`. Sign in with the owner email and the private key saved to `owner.key` in the new directory. Keep that key out of your app. Under **Account**, create a backend sign-in code and supply it privately to the next terminal as `VAMP_CLOUD_CODE`.
2. Run the following commands with the development CLI. Review the registration, then repeat it with `--apply CODE`. The project already exists. Use the actual client ID from the result.

```sh
vamp cloud backend login --origin http://127.0.0.1:4181
unset VAMP_CLOUD_CODE
vamp cloud backend register --project 17 --client-name Web --app-origin http://localhost:3000
```

3. Check **Settings → App connection** for the endpoint, usage and suggested setup step. In this example, set `HEMOCORTEX_URL=http://127.0.0.1:4181/api/v1/17` for the destination. In **Settings**, issue separate deployment keys and [deploy the example schema and access rules](../examples/backend/README.md#deploy-the-definitions-and-access). Keep deployment keys out of app settings. Revoke them when finished.
4. In your app, [install the client](#try-a-disposable-backend) and preview `vamp db connect --origin http://127.0.0.1:4181 --project 17 --client 1 --app-origin http://localhost:3000 --setup nextjs --dry-run`. Substitute your client ID and choose `javascript` or `rails` as needed. Approve app sign-ins under **App users**. Automatic sandbox approval is unavailable here.
5. Run `vamp cloud backend logout`. Stop the editor with Ctrl+C. Check the saved counts and restart just the API.

```sh
vamp cloud backend status --runtime "$RUNTIME" --directory "$BACKEND_DIR" --project 17
vamp cloud backend serve --runtime "$RUNTIME" --directory "$BACKEND_DIR" --project 17 --port 4181 --realtime sse
```

With `--realtime sse` the API also offers authenticated table streams. Omit it to keep continuous streams off. A running writer prevents another launch or offline status. Restart with `--editor` for owner tasks. Each directory is independent of the ordinary Cloud workspace, even with the same project number. There is no data sync or shared account between them. This is a loopback rehearsal for Cloud hosting.

### Create an isolated preview

Use this shortcut instead of empty initialization when the schema already lives in your app. Use the matching private Cloud runtime and check that `vamp cloud backend init --help` lists `--schema`. Keep the source backend running.

From the private runtime directory, set `RUNTIME` to the absolute editor path and `APP_FILES` to your private export directory. For the example, use [the two files in examples/backend](../examples/backend/README.md). To start from Studio, open **Settings → Create an isolated preview**, download both files into a new folder and replace `hemocortex.json` below with `hemocortex-schema-17.json` for project 17.

```sh
export PREVIEW_DIR="$(mktemp -d)/preview"
vamp db schema check --file "$APP_FILES/hemocortex.json" --access "$APP_FILES/hemocortex-access.json"
vamp cloud backend init --runtime "$RUNTIME" --directory "$PREVIEW_DIR" --project 17 --name Preview --owner preview@field.test --schema "$APP_FILES/hemocortex.json" --access "$APP_FILES/hemocortex-access.json" --client-name Web --app-origin http://localhost:3000
vamp cloud backend serve --runtime "$RUNTIME" --directory "$PREVIEW_DIR" --project 17 --editor --port 4182
```

Review the access file before use. Omit `--access` to leave every table closed and custom field hidden. Supplying access requires the complete matching v1 definitions, including hidden fields. Omit both registration flags to start without an app. The preview has a new identity and owner key. It starts without app users, rows, files, sessions or deployment grants.

With the registration above, the new client is **1**. Choose an unused port and use it in both commands. From the app root, preview the [integration files](#set-up-the-integration-files) and repeat without `--dry-run` after review.

```sh
vamp db connect --origin http://127.0.0.1:4182 --project 17 --client 1 --app-origin http://localhost:3000 --setup nextjs --dry-run
```

Use `--setup javascript` or `--setup rails` for the other clients. Sign in at `http://127.0.0.1:4182/account` with the preview email and its own `owner.key`. Approve test users in **App users**. Stop the preview with Ctrl+C. The directory persists for restart. To change an existing backend, use the [reviewed schema](#transfer-a-reviewed-schema) and [access](#deploy-api-access-with-vamp) deployments.

### Run a preview in the background

In dedicated Studio, open **Settings → Create an isolated preview → Run in the background for one hour**. Start from the [initialized preview](#create-an-isolated-preview) above. If `serve` is still running for that directory, press Ctrl+C and wait for it to exit. Run the matching development CLI from the private runtime directory.

```sh
vamp cloud backend start --runtime "$RUNTIME" --directory "$PREVIEW_DIR" --project 17 --port 4182 --editor --ttl 3600
vamp cloud backend inspect --runtime "$RUNTIME" --directory "$PREVIEW_DIR" --project 17
```

`start` exits when the listener is ready. Your app can keep using `http://127.0.0.1:4182/api/v1/17` after you close the terminal. Omit `--editor` to expose just the API and health endpoints. Add `--realtime sse` to enable table streams. To let the OS choose a free port, omit `--port` and read the returned URL.

Use `inspect --json` with the same runtime, directory and project to read `data.backend_service`. Its fields include `state`, `url`, `editor`, `realtime` and `expires_at` in Unix seconds. `--ttl` accepts 1 to 604800 whole seconds from readiness. Without it, `expires_at` is zero and the process runs until stopped or interrupted.

To finish early and check the saved counts, run

```sh
vamp cloud backend stop --runtime "$RUNTIME" --directory "$PREVIEW_DIR" --project 17
vamp cloud backend status --runtime "$RUNTIME" --directory "$PREVIEW_DIR" --project 17
```

`stop` waits for shutdown and can be repeated. `status` and backup require the writer to be offline. Stopping or expiring a preview leaves its data, app registration and owner key in place. Start it again with the same port to keep your app settings. This local process does not create hosted resources or restart after a reboot.

### Connect by preview directory

In dedicated Studio, expand **Settings → Create an isolated preview → Connect an app to the background preview**. Use the CLI build whose `vamp db connect --help` lists `--runtime`. Start the preview above, then switch to your app directory. Keep `RUNTIME` and `PREVIEW_DIR` set to absolute paths. Pick the command for your app.

```sh
vamp db connect --runtime "$RUNTIME" --directory "$PREVIEW_DIR" --project 17 --client 1 --app-origin http://localhost:3000 --setup nextjs --dry-run
vamp db connect --runtime "$RUNTIME" --directory "$PREVIEW_DIR" --project 17 --client 1 --app-origin http://localhost:3000 --setup javascript --dry-run
vamp db connect --runtime "$RUNTIME" --directory "$PREVIEW_DIR" --project 17 --client 1 --app-origin http://localhost:3000 --setup rails --dry-run
```

Vamp asks the trusted editor which port it owns, then checks the live client ID and app origin. It can find an automatically assigned port. The registration here comes from `init` above. Substitute your own project, client and app origin if different. Use `--origin` for a foreground server or a remote URL.

Review the plan, [install the package](#start-in-an-existing-repository) and rerun one command without `--dry-run`. Follow the [framework steps](#set-up-the-integration-files) before booting the app. Vamp saves the resolved URL, so choose a fixed port to keep the same settings on restart. It leaves conflicting files alone.

For type checks, replace `--setup nextjs --dry-run` with `--types typescript --check database.ts` using the actual generated file path. A stopped service, mismatched client or changed schema fails the check.

### Test a dedicated backend over HTTPS

Use the matching development builds. Start with the [initialized preview](#create-an-isolated-preview) stopped, client 1 registered for `http://localhost:3000` and an unused port. From the runtime directory, keep the server identity separate from the journal and out of Git.

```sh
export PREVIEW_TLS="$(mktemp -d)/identity"
vamp cloud backend tls --runtime "$RUNTIME" --directory "$PREVIEW_TLS"
vamp cloud backend start --runtime "$RUNTIME" --directory "$PREVIEW_DIR" --project 17 \
  --editor --port 4182 --ttl 3600 \
  --tls-cert "$PREVIEW_TLS/cert.pem" --tls-key "$PREVIEW_TLS/key.pem"
curl --fail --cacert "$PREVIEW_TLS/ca.pem" https://127.0.0.1:4182/ready
```

The one-day certificate is valid for `127.0.0.1`. Keep `key.pem` private on the server. Use only the public `ca.pem` with clients. To try the editor in a browser, use an isolated profile that trusts this CA. Visit `https://127.0.0.1:4182/account`, sign in with the project owner key and approve fictional sign-ins under **App users**.

From your app directory, check the registration and file plan before applying it. Start with a project that has no conflicting settings. If converting a previous setup, review the new HTTPS URL before editing your existing environment file.

```sh
vamp db connect --runtime "$RUNTIME" --directory "$PREVIEW_DIR" --project 17 \
  --client 1 --app-origin http://localhost:3000 --ca "$PREVIEW_TLS/ca.pem" \
  --setup nextjs --dry-run
```

Choose `javascript` or `rails` for those stacks. After review, repeat without `--dry-run` and load the generated settings. Vamp checks the server identity on each request. Its `--ca` flag applies only to that command. Give your app process the public CA when starting it. The following examples assume your app already loads the three registration settings.

```sh
# Next.js or another Node.js app with a dev script
NODE_EXTRA_CA_CERTS="$PREVIEW_TLS/ca.pem" npm run dev

# Rails with a separate temporary certificate directory
SSL_CERT_FILE="$PREVIEW_TLS/ca.pem" SSL_CERT_DIR="$(mktemp -d)" bin/rails server
```

For a [schema deployment](#transfer-a-reviewed-schema) or [access review](#deploy-api-access-with-vamp), use `--origin https://127.0.0.1:4182 --ca "$PREVIEW_TLS/ca.pem"` on the review, apply and check commands. Issue separate deployment keys in Settings. Use a separate [management login](#manage-a-backend-over-https) to review client registrations.

To finish, run `vamp cloud backend stop --runtime "$RUNTIME" --directory "$PREVIEW_DIR" --project 17`. To renew, issue a new identity in a fresh directory, restart with that pair and update client trust. The one-hour process lifetime is independent of the certificate lifetime. No public certificate, managed renewal or external endpoint is created.

### Manage a backend over HTTPS

Use the development CLI that lists `--ca` in `vamp help cloud backend login`. Start the editor as above. In **Settings → Manage app clients with Vamp CLI**, check the login address. In **Account → Connect Vamp CLI**, create a backend sign-in code. Give only the login process this code as `VAMP_CLOUD_CODE`. It expires after five minutes and works once.

```sh
vamp cloud backend login --origin https://127.0.0.1:4182 --ca "$PREVIEW_TLS/ca.pem"
unset VAMP_CLOUD_CODE
vamp cloud backend list
vamp cloud backend show --project 17
vamp cloud backend register --project 17 --client-name Notes --app-origin https://notes.example.test
```

Check the proposed client, project and exact browser origin. Repeat the last command with `--apply CODE` from that review. Use the returned client ID and the same origin with `vamp db connect`. A dedicated editor manages its one project. The shared Cloud editor can also create projects with `vamp cloud backend create`.

Vamp saves a copy of the public CA with the one-hour management session. Moving or replacing the original file leaves the session's trust unchanged. App servers, `vamp db connect` and deployment commands still need their own trust settings. Management login grants no record access or deployment keys.

Run `vamp cloud backend logout` before stopping or renewing the editor. If the issuer has already changed, logout removes the local session and reports that server revocation was unconfirmed. Use **Account → Revoke all CLI access** to invalidate outstanding codes and sessions for both backend management and Hosting. Sign in again with a fresh code and the new public CA. Never pass `key.pem` to a client.

### Manage staging and production

The private Cloud development editor can run two independent HTTPS backends for one project on the operator’s machine. **Production** is a slot name for this local rehearsal. Both slots start empty. Each has its own journal, owner key, app registrations, grants, app users and files. Changing a slot leaves the other slot and the original project alone.

Use the development CLI with `vamp help cloud backend provision`. [Sign in over HTTPS](#manage-a-backend-over-https) to the **management editor** as the project owner. In **Settings → Managed environments**, copy the commands for your project. If this section is missing, check that the operator enabled management and that you opened the shared editor. These commands use project 2.

```sh
vamp cloud backend provision --project 2 --environment staging
vamp cloud backend provision --project 2 --environment staging --apply CODE
vamp cloud backend environment --project 2 --environment staging --json
```

Replace `CODE` with the value from the review. A successful apply queues the work. Poll the last command until `data.backend_environment.status` is `ready`. Only then use `url`. Rerunning the same accepted apply in that session returns the latest receipt while that revision is current. A new change needs a new review.

Open **Settings → Managed environments** in the management editor. When staging is ready, choose **Open Staging Studio**. Check the environment, project name and ID before confirming within 60 seconds. The Studio header and browser tab keep the environment visible as you work. This signs you into that environment without copying an owner key. If the page expires, open it again from Settings. A copied link alone cannot sign someone in.

Use the same management login in your terminal. The development CLI can switch to the ready environment for client registration. These commands use project 2.

```sh
vamp cloud backend enter --project 2 --environment staging
vamp cloud backend show --project 2
vamp cloud backend register --project 2 --client-name Notes --app-origin http://localhost:3000
```

Verify the HTTPS endpoint and app origin. Repeat the registration with its own `--apply CODE`, then save the client ID. The original project keeps its own registrations. While inside staging, `list`, `show`, `register` and `revoke` operate only there. Run `vamp cloud backend leave` to end the staging session and return to the management session. Use `logout` to sign out of both. If the target is offline during exit, check the revocation warning and revoke outstanding CLI sessions from its **Account** page when available.

#### Connect and deploy using the entered environment

Use a development CLI that lists `--managed` in `vamp help db connect`. In staging Studio, expand **Settings → Connect and deploy to staging with Vamp CLI**. Each active registration has setup commands for Next.js, JavaScript and Rails. Stay in the staging session through deployment and app setup.

Vamp checks the project and environment on each command. It verifies the selected session with the environment and uses the saved public CA. For app commands it also looks up the registered origin by client ID. Omit `--origin`, `--app-origin`, `--ca` and `--from-env` when using `--managed`. Other commands still use their own explicit destinations.

Run the six deployment commands from the folder containing `hemocortex.json` and `hemocortex-access.json`. For other filenames, include the appropriate `--file PATH` on every review, apply and check.

Deploy your definitions and API access before generating types. From the staging project, use the schema deployment grant as `VAMP_SCHEMA_KEY` for the schema commands. Supply the access deployment grant as `VAMP_ACCESS_KEY` only for the access commands. Review the project, slot, URL and proposed changes each time. Replace each `CODE` with that command’s own approval and `PHRASE` with the exact confirmation from the access review.

```sh
vamp db schema push --managed staging --project 2
vamp db schema push --managed staging --project 2 --apply CODE
vamp db schema push --managed staging --project 2 --check
vamp db access push --managed staging --project 2
vamp db access push --managed staging --project 2 --apply CODE --confirm "PHRASE"
vamp db access push --managed staging --project 2 --check
```

The selection also works with `db schema pull`, `db access pull` and `db schema migrate`. Use the corresponding reader grant for each pull. Migration needs both `VAMP_SCHEMA_READ_KEY` and `VAMP_SCHEMA_KEY`. Keep deployment keys outside the app’s environment files.

Now switch to the root of your existing app. Use the client number from `vamp cloud backend show --project 2`. The example uses client 1 and the public `posts` table. Change `nextjs` to `javascript` or `rails` for the other integrations. Review the proposed files before repeating setup without `--dry-run`.

```sh
vamp db connect --managed staging --project 2 --client 1 --setup nextjs --dry-run
vamp db connect --managed staging --project 2 --client 1 --setup nextjs
vamp db client verify --managed staging --project 2 --client 1 --sdk nextjs
vamp db query --managed staging --project 2 --client 1 --table posts --count
vamp cloud backend leave
```

The generated files contain app settings and types. They do not contain CLI credentials, deployment keys or the CA. Configure the app’s HTTPS trust separately using the public CA with `NODE_EXTRA_CA_CERTS` for Node.js or `SSL_CERT_FILE` for Ruby. Queries through `vamp db query` still use guest permissions.

Check `data.backend_context` in successful `--json` replies. A mismatched project or environment returns `VAMP_CLOUD_CONTEXT`, an unavailable registration returns `VAMP_MANAGED_CLIENT` and a revoked session returns `VAMP_CLOUD_DENIED`. Run `leave` before switching environments. For production, enter with `--environment production` and choose `--managed production` in each database command. Review the destination again. Rows and grants stay in their original environment.

**Switch an existing app** by entering the ready destination and running `vamp cloud backend show --project 2`. Register the app there if necessary. Even if the client number is identical, the registered origin and API URL can differ. Setup will refuse to overwrite differing files with `VAMP_PLAN_CONFLICT`.

Run `vamp db connect --managed production --project 2 --client 1` with the destination’s client number to print its settings. Replace `HEMOCORTEX_URL`, `HEMOCORTEX_CLIENT_ID` and `HEMOCORTEX_APP_ORIGIN` together in your deployment configuration. Configure the destination CA. Check the settings in a shell with those same variables exported before restarting the app.

```sh
vamp db client verify --managed production --project 2 --client 1 --sdk nextjs --check-env
vamp cloud backend leave
```

`--check-env` compares the exported values only. It does not read dotenv files. A missing or stale setting returns `VAMP_ENV_DRIFT` and names the variable without printing its value. The SDK check also compares generated types. Use `--check PATH` for a custom type file. Restart the app and sign in again on the new backend.

With an earlier preview or an explicit destination, use the [deployment commands from Settings](#copy-deployment-commands-from-studio). For app setup, set `STAGING_ORIGIN` to the ready HTTPS URL up to the port and use the public CA file.

```sh
vamp db connect --origin "$STAGING_ORIGIN" --ca "$PREVIEW_TLS/ca.pem" \
  --project 2 --client 1 --app-origin http://localhost:3000 --setup nextjs --dry-run
```

To pause staging, review `vamp cloud backend suspend --project 2 --environment staging`, then repeat with its `--apply CODE`. Wait for `suspended` before maintenance. Review and apply `resume` the same way. Suspension retains the data and assigned port. A failed start has no ready URL. Resolve the cause before retrying `resume`. A failed stop needs another reviewed `suspend`. Always suspend both environments before finishing a disposable exercise. They can outlive the management editor.

### Checkpoint a managed environment

Use a development build with `vamp help cloud backend checkpoint` and a manager configured for offline checkpoints. Suspension interrupts this slot’s API.

Choose **Settings → Managed environments** in the management editor. Leave any entered CLI session first. Check that the other environment can serve its own traffic while the selected one is offline. Use the actual project number and slot. Each review has its own approval code.

```sh
vamp cloud backend suspend --project 2 --environment staging
vamp cloud backend suspend --project 2 --environment staging --apply SUSPEND_CODE
vamp cloud backend environment --project 2 --environment staging --json
```

Wait for `suspended`. With checkpoints enabled, open the checkpoint section for that slot. Review its project, environment and suspension revision before approving.

```sh
vamp cloud backend checkpoint --project 2 --environment staging
vamp cloud backend checkpoint --project 2 --environment staging --apply CHECKPOINT_CODE
vamp cloud backend checkpoint --project 2 --environment staging --status --json
```

The manager owns the job after approval. The CLI can disconnect. Check `data.backend_checkpoint` until the matching serial reports `verified` or `failed`. Save the project, environment, revision, serial and verified `checkpoint` ID separately. The dashboard and `--status` show the latest attempt only.

While a capture is pending, Vamp refuses to resume that environment. A failed job releases the suspension for a fresh review or resume. Repeating an accepted approval returns its original result while it remains the latest attempt for that suspension. Each slot allows one verified checkpoint per suspension and eight attempts in this preview, including failures.

```sh
vamp cloud backend resume --project 2 --environment staging
vamp cloud backend resume --project 2 --environment staging --apply RESUME_CODE
vamp cloud backend environment --project 2 --environment staging --json
```

Wait for `ready` and check the URL. Resume reopens the original volume. An isolated restore is a separate operation.

Give the verified serial and checkpoint ID to your operator for recovery into a separate private directory. Keep the original volume in place. The archive contains unencrypted app data.

### Recover a dedicated backend

With the recovery preview, open **Settings → Back up and restore with Vamp** and copy the commands before stopping the server. Set `RUNTIME` and `MAINTENANCE` to the absolute paths of the trusted private editor and matching `hc_maintain`. Set `BACKEND_DIR` to the stopped source. Use a private directory for the checkpoint. It contains unencrypted app data.

```sh
export CHECKPOINT="$(mktemp -d)/orchard-checkpoint"
vamp cloud backend backup --runtime "$RUNTIME" --maintenance "$MAINTENANCE" --directory "$BACKEND_DIR" --project 17 --checkpoint "$CHECKPOINT"
```

Save the checkpoint ID separately. Set `CHECKPOINT_ID` to that 64-character ID and supply the original owner email. Verify a copy after moving it to offline storage. This check needs only the saved files, matching tools and those details.

```sh
vamp cloud backend verify --runtime "$RUNTIME" --maintenance "$MAINTENANCE" --project 17 --checkpoint "$CHECKPOINT" --checkpoint-id "$CHECKPOINT_ID" --owner owner@field.test
```

Compare the reported source environment with the backup record. Stop on a mismatch. To rehearse recovery, choose an unused destination. Restore repeats verification before creating the database.

```sh
export RESTORE_DIR="$(mktemp -d)/orchard-restored"
vamp cloud backend restore --runtime "$RUNTIME" --maintenance "$MAINTENANCE" --directory "$RESTORE_DIR" --project 17 --checkpoint "$CHECKPOINT" --checkpoint-id "$CHECKPOINT_ID" --owner owner@field.test
vamp cloud backend serve --runtime "$RUNTIME" --directory "$RESTORE_DIR" --project 17 --port 4182 --editor
```

Sign in with the new `owner.key`. Verify the user mappings, policies and private files. Reconcile later deletions and revoked permissions before re-registering apps. Replace the endpoint and registration ID together. Approve new sign-ins and reconnect streams from a fresh cursor. Old sessions, grants, registrations and file links are removed. The original project remains independent. This is an offline restore to the checkpoint time, with no automatic cutover.

## Start in an existing repository

Run `vamp db studio --backend --port 45217` in the app. Use the [source build](../studio/README.md#build-from-source) if your CLI predates backend mode. Stop it with Ctrl+C. Keep the journal and its head directory out of Git.

1. Open Studio with the terminal key. Make a text table named `notes` with **Private by owner**.
2. In **API clients**, register the origin your browser actually uses, such as `http://localhost:3000`. Expand **Connect an app**. Copy the endpoint and numeric client ID. These select the project and registration. Only an app user session grants access to private rows.
3. In the JavaScript checkout run `npm ci && npm run build`, then in the app run `npm install ../hemocortex-js`. For Rails add `gem "hemocortex-rails", path: "../hemocortex-rails"` to the Gemfile and run `bundle install`.
4. [Set up the integration files](#set-up-the-integration-files) with Vamp. The server reads `HEMOCORTEX_URL`, `HEMOCORTEX_CLIENT_ID` and `HEMOCORTEX_APP_ORIGIN`.
5. Start a sign-in request for a fictional .test address. Approve it under **Users**. Exchange the ticket once using the same client. Keep the returned bearer token in the user's session. Create a client per request.

## Set up the integration files

In **API clients → Connect an app**, choose the command for your app. Run it at the app root with a matching development build of Vamp. For a Next.js app registered on port 3000, preview and then create the files with

```sh
vamp db connect --origin http://127.0.0.1:45217 --project 2 --client 1 --app-origin http://localhost:3000 --setup nextjs --dry-run
vamp db connect --origin http://127.0.0.1:45217 --project 2 --client 1 --app-origin http://localhost:3000 --setup nextjs
```

Vamp checks the live registration and fetches the schema visible to that app. Install the client as described above. Setup leaves your dependency manifests, existing routes and application pages alone.

| Choose | What Vamp creates | How to use it |
| --- | --- | --- |
| `--setup nextjs` | `.env.local`, `app/api/session/route.ts`, `lib/hemocortex.ts` and `lib/hemocortex-schema.d.ts` | Restart Next.js and use the [sign-in example](#nextjs-app-router). Import `hemocortex` from the server helper and call `hemocortex().client(request)` in a data route. |
| `--setup javascript` | `.env.hemocortex`, `hemocortex.mjs` and `hemocortex-schema.d.ts` | Load the settings on your Node.js server. Import `{hemocortex}` from `./hemocortex.mjs` and pass a Fetch Request to `hemocortex().POST(request)` in your same-origin session route. |
| `--setup rails` | `.env.hemocortex`, `app/models/hemocortex_schema.rb`, `app/controllers/hemocortex_sessions_controller.rb` and `config/routes/hemocortex.rb` | Load the settings before boot. Add `draw :hemocortex` inside the existing `Rails.application.routes.draw` block before any catch-all. Send a Rails authenticity token with session requests. |

JavaScript and Next.js need a `package.json`. Next.js needs exactly one of `app/` or `src/app/`. Vamp puts the helper and types next to that directory and emits JavaScript when there is no root `tsconfig.json`. Next.js JavaScript routes use ES modules. An explicit `"type": "commonjs"` in the root manifest stops this setup before any files are written. The Node.js helper uses `.mjs` and works in CommonJS projects.

Rails needs `config/routes.rb`. Check for an existing `POST /api/session` in your own router before enabling a second handler.

Keep settings files out of Git. If you already export all three settings, replace the four registration flags with `--from-env` to skip creating a settings file. For example, `vamp db connect --from-env --setup rails --dry-run` leaves your environment files alone. Vamp never installs dependencies. The same workflow works against the Cloud project after you [transfer the schema](#transfer-a-reviewed-schema) and register the deployed app there.

Preview and apply both reject conflicting files. Rerunning setup can restore a missing file if the others match exactly. For a schema change, [check the generated types](#verify-the-loaded-environment-in-ci) at the path in the table and review new output separately. Use `--json` to read `data.connection` and `data.changes` without logging generated source or settings.

## Verify an app registration

With matching development builds, run the command shown under **API clients → Connect an app**. For example, if Studio is on port 45217 and Next.js or Rails is on port 3000, run

```sh
vamp db connect --origin http://127.0.0.1:45217 --project 2 --client 1 --app-origin http://localhost:3000
```

For a new Next.js setup, append `--output .env.local` to create the settings file in the app directory. Keep it out of Git and restart the dev server. If the file exists, run the command without `--output` and merge the three printed settings yourself. For Rails, use the same three settings with your usual environment loader.

Use the exact browser origin you registered, including the port. Studio treats `localhost` and `127.0.0.1` as different hosts. Standalone Studio accepts loopback app origins. Cloud also accepts exact HTTPS domains on a TLS listener. Register each deployed app separately, for example `https://notes.example.test`. Omit the default port, paths and trailing slash. The origin controls browser access and does not prove domain ownership.

For CI, append `--json` and check the exit status before reading `data.connection`. The CLI sends the public client ID and origin to `GET /api/v1/{project}/connect`. It checks that the response matches the project, client and origin. This verifies the registration only. Sign in separately to test private data access.

## Verify the loaded environment in CI

Once the three settings are exported to the process running the development CLI, use the same registration as the app. Vamp reads only the three connection variables for this check. It does not load dotenv files or send a user session. Running a Next.js or Rails server in another process does not export its environment to your terminal.

```sh
vamp db connect --from-env --json
vamp db connect --from-env --types typescript --check database.ts
vamp db connect --from-env --types ruby --check app/models/hemocortex_schema.rb
```

Choose the type check for your app. Drop `--check PATH` to print the generated source. Use the exact endpoint from Studio ending in `/api/v1/2` for project 2. Use either `--from-env` or the four explicit registration flags together. Combining them fails before the request. For a local HTTPS rehearsal, add `--ca PATH` to trust your test CA.

## Load the server settings

The 0.8.0 preview packages read the three settings printed by `vamp db connect`. After loading them in your server environment, run a registration check once during setup. The helpers send only the public client ID and app origin. They never use `HEMOCORTEX_TOKEN` as a default user.

```js
import {createBackend} from '@vampiric/hemocortex/server'

const backend = createBackend(process.env)
await backend.verify()
```

In Rails, the Railtie installs a client factory. Plain Ruby can use the same client directly.

```ruby
require "hemocortex"
Hemocortex::Client.from_env.verify_registration!
```

Use `backend.guest` or `Hemocortex::Client.from_env` for public requests. In TypeScript, pass the type generated by `vamp db schema types` to `createBackend<Database>(process.env)`. A successful check confirms the registration. Test private access separately with a signed-in user.

## Generate types from the live app schema

Expand **API clients → Connect an app**. Run the command for your language from the app directory, using the actual client ID and browser origin. Choose a new relative file in an existing directory. To update existing types, generate to a different filename and review the changes first.

```sh
vamp db connect --origin http://127.0.0.1:45217 --project 2 --client 1 --app-origin http://localhost:3000 --types typescript --output database.ts
vamp db connect --origin http://127.0.0.1:45217 --project 2 --client 1 --app-origin http://localhost:3000 --types ruby --output app/models/hemocortex_schema.rb
```

These commands verify the registration and read owner and public tables with only their exposed columns. They require neither a schema key nor a user session. A definition describes data shape. Private rows still require sign-in.

For CI, replace the output option with `--check database.ts --json` or `--check app/models/hemocortex_schema.rb --json`. A mismatch exits with code 1 and `VAMP_TYPES_DRIFT` without printing definitions. The check compares generated text, accepting an optional final newline. It detects field exposure changes and table closures. Changes between owner and public access keep the same type shape.

For offline generation, choose **Schema → Download app schema** and run `vamp db schema types --file PATH` with the desired language. Keep the full **Download schema** export for transfers. It includes hidden definitions.

## Generate a Rails model from a schema

With the development CLI and hemocortex-rails 0.9.0 preview, save **Schema → Download app schema** as `hemocortex.json`. Review the file before generating the model.

```sh
vamp db schema types --lang ruby --file hemocortex.json > hemocortex_schema.rb
```

Place the reviewed output in `app/models/hemocortex_schema.rb`. In a controller, use `hemocortex_client(schema: HemocortexSchema)` and check for nil. In plain Ruby, require the generated file and call `Hemocortex::Client.from_env(token: user_token, schema: HemocortexSchema)`. Invalid table names, field types and malformed transaction rows raise `ArgumentError` before the request. Studio enforces access, exposure and row versions on each operation. Regenerate after schema changes.

## Check the current user

After a reload, call `await createSessionClient().getUser()` from the npm 0.12.0 preview with the session route installed. The Next.js sign-in example does this on mount. For Rails 0.13.0, POST `{"op":"user"}` to the same-origin `/api/session` route with the app's CSRF token. A 401 means the browser has no active session. A pending approval can still be exchanged. Handle service errors separately so an outage does not look like a sign-out.

On the server, use `await db.auth.getUser()` in JavaScript or `db.current_user` in Ruby on a signed-in client. Both call `GET /api/v1/{project}/auth/user` with the client ID and bearer token. The direct API returns 404 for missing, expired, revoked or mismatched credentials. On success it returns the numeric `user` ID, `email` and `expires` in Unix seconds. The lookup leaves the token and expiry unchanged. Keep the response private and let Studio check permissions again on each data request.

## Manage active sessions

With the npm 0.13.0 and Rails 0.14.0 previews, a signed-in user can see every active session for their account in this project. The Next.js example includes controls for this. In Studio, open **App users** and expand the count beside an account to see the registered app names, client IDs and UTC expiry times.

| Action | JavaScript or Next.js | Rails client | Browser session operation |
| --- | --- | --- | --- |
| List sessions | `await auth.listSessions()` | `db.list_sessions` | `sessions` |
| Sign out here | `await auth.logout()` | `db.logout` | `logout` |
| Keep only this session | `await auth.logoutOthers()` | `db.logout_others` | `logout-others` |
| Sign out everywhere | `await auth.logoutAll()` | `db.logout_all` | `logout-all` |

Use `const auth = db.auth` on a signed-in JavaScript client or `const auth = createSessionClient()` in a browser with the same-origin session route. Browser operations use POST with a JSON body such as `{"op":"sessions"}`. Rails needs its CSRF token.

Each item in `sessions` contains `client`, `name`, `expires` in Unix seconds and `current`. Two browsers using the same app can share a client ID. Only the calling session has `current: true`. Keeping it preserves its expiry. Both broader sign-out operations cancel pending sign-in and recovery requests, including approved tickets awaiting exchange. Revoked sessions lose live feeds and their temporary download links. Clear private views and cached data on sign-out or revocation.

<a id="use-the-030-browser-session-helpers"></a>

## Use browser sessions

The generated route handles requests to `/api/session` on your app’s own origin. Set `HEMOCORTEX_APP_ORIGIN` to the exact browser origin including the port, without a trailing slash. Use HTTPS or loopback HTTP.

### Next.js App Router

Keep the session route generated by `vamp db connect --from-env --setup nextjs`. For manual setup, use the npm package's `examples/session-route.ts` at `app/api/session/route.ts`. The route replaces an HttpOnly pending ticket cookie with the session after approval.

In a TypeScript app, copy `examples/route.ts` to `app/api/notes/route.ts` and `examples/sign-in.tsx` to a new page such as `app/sign-in/page.tsx`. Use `src/app` if that is where the router lives. Start the app on the registered origin. With `--approve-test-users`, enter a fictional `.test` address and choose **Finish sign-in** immediately. Open `/api/notes` in the same browser. The example sandbox has no numeric `score` column, so leave the optional score filters unset.

In private routes use `createBackend(process.env).client(request)` from `@vampiric/hemocortex/server`. Check for null before querying. The backend validates the credential on each call.

### Rails

After `vamp db connect --from-env --setup rails`, add `draw :hemocortex` inside the existing routes block and keep `csrf_meta_tags` in the layout. The generated controller needs cookie middleware and CSRF protection. The session helper checks `HEMOCORTEX_APP_ORIGIN` against the request base URL before using a cookie.

For a manual integration, skip the generator and the `draw` line. Add `post "/api/session", to: "sessions#create"` and define this controller.

```ruby
class SessionsController < ApplicationController
  include Hemocortex::Sessions

  def create
    handle_hemocortex_session
  end
end
```

Include the module in controllers that read private data. Call `hemocortex_client` and return 401 if it is nil. Rails uses a dedicated encrypted cookie.

### Browser actions

In either app, call these methods from separate user actions. The browser client posts to the same origin at `/api/session` and reads Rails' CSRF meta tag when present.

```js
import {createSessionClient} from '@vampiric/hemocortex'
const auth = createSessionClient()
const request = await auth.start('mira@field.test')
// Match request.id, email and client under App users and approve in Studio.
const account = await auth.exchange()
// Later, before account.expires (Unix seconds)
await auth.refresh()
// On sign-out, also stop listeners and clear private views.
await auth.logout()
```

An early exchange returns 404 and retains the ticket until it expires after ten minutes. Sessions last up to one hour per refresh and 24 hours total. Serialize refresh calls. In a signed-out browser `auth.recover(email)` starts a separate approval. Completing recovery revokes the user's other sessions. If the server cannot confirm logout, use Studio to end all sessions.

### Direct clients

For JavaScript or a server route with existing session storage, pass the app session explicitly.

```js
import { createClient } from '@vampiric/hemocortex'
const db = createClient(process.env.HEMOCORTEX_URL, Number(process.env.HEMOCORTEX_CLIENT_ID), token)
const rows = await db.from('notes').select({limit: 20, order: 'desc'})
```

In Rails, use the factory registered by the gem.

```ruby
db = Rails.configuration.x.hemocortex.call(session.fetch(:hemocortex_token))
rows = db.select(:notes, limit: 20, order: "desc")
```

Never use a Studio key as a session. Avoid shared caches for private responses. On sign-out revoke the session, clear the local token and discard cached rows.

## Save related rows together

Use the 0.6.0 development clients with a matching backend. Create two **Private by owner** tables in Studio, `notes` with a text body and `scores` with a number body. Use a signed-in app client. The results follow the order of the inputs.

```js
const key = crypto.randomUUID()
const rows = [
  {table: 'notes', title: 'Summit', body: 'Blue sky'},
  {table: 'scores', title: 'Summit', body: 18}
]
const [note, score] = await db.insertBatch(rows, key)
```

In TypeScript use the [generated database type](#transfer-a-reviewed-schema) and add `as const` after the array literal. The compiler can then check the body type of each entry and infer the corresponding result type.

```ruby
key = SecureRandom.uuid
rows = [
  {table: "notes", title: "Summit", body: "Blue sky"},
  {table: "scores", title: "Summit", body: 18}
]
note, score = db.insert_batch(rows, key: key)
```

For one table, omit the table property on each row and use `db.from('notes').insertMany(rows, key)` or `db.insert_many(:notes, rows, key: key)`. Each request can insert 1–16 rows. The backend commits every row and its change events together. If the second row fails validation, the first leaves no record or notification.

Keep the operation key and original request until the write is acknowledged. A retry must use the exact same JSON bytes, including ordering. Both clients retry an explicit `503 retry` twice. If delivery is uncertain, retry with the saved key and original data. See the [batch API contract](../studio/backend/README.md#atomic-app-inserts) for conflicts, limits and visibility.

### Mix inserts, updates and deletes

The 0.7.0 development clients support one ordered transaction across tables in the same project. Try this with the note and score created above on a disposable backend. It removes the original note, updates the score and creates a replacement note.

```js
const tripKey = crypto.randomUUID()
const writes = [
  {op:'delete', table:'notes', id:note.id, version:note.version},
  {op:'update', table:'scores', id:score.id, version:score.version, title:'Summit', body:19},
  {op:'insert', table:'notes', title:'Return', body:'Sunset'}
]
const [removed, updated, created] = await db.transaction(writes, tripKey)
```

In TypeScript, add `as const` after the array literal to preserve the operation and table types. Use the new `updated.version` for subsequent edits.

```ruby
trip_key = SecureRandom.uuid
writes = [
  {op: :delete, table: :notes, id: note.fetch("id"), version: note.fetch("version")},
  {op: :update, table: :scores, id: score.fetch("id"), version: score.fetch("version"), title: "Summit", body: 19},
  {op: :insert, table: :notes, title: "Return", body: "Sunset"}
]
removed, updated, created = db.transaction(writes, key: trip_key)
```

The delete result is `null` in JavaScript or `nil` in Ruby. Each existing row can appear once. If another writer changed the score, the transaction fails with 409 and the original note remains. Reload the current records before deciding whether to submit a revised transaction with a fresh key. After a lost response, retry the original operation key and exact JSON. See the [transaction contract](../studio/backend/README.md#mixed-app-transactions).

## Query public rows with Vamp

In **API clients → Request explorer**, choose a public table and preview the request. Copy **Run with the development Vamp CLI** into a terminal. The command includes the public registration and the current filters. Review the values before saving a command in shell history.

With the three app settings exported, try a public `weather` table with an exposed integer column named `height`. Substitute a row ID from the first response for `25`.

```sh
vamp db query --from-env --table weather --query 'limit=2&order=asc&field=height&gte=-2&lt=10'
vamp db query --from-env --table weather --count --query 'field=height&gte=-2&lt=10'
vamp db query --from-env --table weather --count --query 'field=height&is_null=true' --json
vamp db query --from-env --table weather --row 25
```

The page contains up to two rows. The count covers every match. Quote the URL-encoded query without a leading `?`. Only lists accept `limit`, `order` and `after`. A single-row lookup takes no filters. Add `--json` for a script and read `data.query` after a successful exit. The command sends no user token, dashboard cookie or schema key. Use a signed-in client for private reads.

## Copy a request into your app

Choose **Explore** beside a registered client in Studio. Select a public table and use **Preview** or **Send GET**. Open **Use in JavaScript or Rails** and copy the example. Both examples read the registration from the server environment and assign the response to `result`. They use guest access. Check that your app settings refer to the same project and client.

- For Node.js, install the development npm package, save the JavaScript as `read.mjs` and add `console.log(result)`. With the settings created by `vamp db connect --setup javascript`, run `node --env-file=.env.hemocortex read.mjs`.
- For a Next.js route, keep the import at module scope. Put the client and query inside `export async function GET()` and return `Response.json(result)`. Keep the server import out of client components.
- In a Rails console with the gem and app settings loaded, paste the Ruby example and inspect `result`.

When a page is full, **Next page** starts after its last row and preserves the order and filters. The example changes with the page. A full final page can lead to an empty result. Choose **First page** to restart. **Count matches across all pages** drops the cursor and page size. The SDKs return the count as a number.

For request integers outside JavaScript’s safe range, Studio shows the Ruby example and the CLI command. Use Ruby for exact signed 64-bit integers in responses too.

## Filter by a range or a missing value

The npm 0.14.0 and Rails 0.15.0 development previews accept the same comparisons for a page, a page iterator, a count and their live equivalents. Create an optional integer column named `score` and a boolean column named `done` on `notes`. Enable API access for both. For private rows, use an approved app session.

```ts
const notes = db.from('notes')
const range = {field: 'score', gte: -2, lt: 10} as const
const rows = await notes.select({...range, limit: 20, order: 'desc'})
const total = await notes.count(range)
const undecided = await notes.count({field: 'done', isNull: true})
```

```ruby
range = {field: :score, gte: -2, lt: 10}
rows = db.select(:notes, **range, limit: 20, order: :desc)
total = db.count(:notes, **range)
undecided = db.count(:notes, field: :done, is_null: true)
```

The range includes −2 and excludes 10. Use `gt` or `gte` for a lower bound and `lt` or `lte` for an upper bound. You can omit either side. JavaScript requires safe integers. Rails and the API accept signed 64-bit integers. A range with no possible integer is invalid. In plain JavaScript, omit `as const`.

For any exposed field, `isNull: true` in JavaScript or `is_null: true` in Ruby matches a missing or cleared field. Use false for a stored value, including empty text, false and zero. Choose exactly one comparison mode per field. An exact title can narrow any mode. Keep the filters unchanged between pages.

To try this on a public table, use [Studio’s request explorer](../studio/backend/README.md#filter-table-rows-by-a-column). The server checks access before applying the filter and applies the limit after matching.

## Combine two field comparisons

The JavaScript 0.15.0 and Rails 0.16.0 development clients use `and` to require a second comparison on a different exposed field. The same options work for a page iterator and live reads. For example, count unfinished notes with a score of at least 10.

```ts
const total = await db.from('notes').count({
  field: 'done', equals: false,
  and: {field: 'score', gte: 10},
})
```

```ruby
total = db.count(:notes, field: :done, equals: false, and: {field: :score, gte: 10})
```

Use a backend build that supports two comparisons. For public tables, choose **Match a second field** in the explorer and copy the Vamp command. The CLI can also send the encoded query directly.

```sh
vamp db query --from-env --table notes --count --query 'field=done&equals=false&field2=score&gte2=10' --json
```

The encoded query, including title and page controls, can use up to 2,304 bytes. Use one mode per field. The current table policy and field exposure apply on every read.

## Count matching rows

Use the client configured by `vamp db connect`. The npm 0.10.0 and Rails 0.11.0 previews each make one request and return an integer, including zero.

```ts
const open = await db.from('notes').count({title:'Inbox', field:'done', equals:false})
```

```ruby
open_notes = db.count(:notes, title: "Inbox", field: :done, equals: false)
```

Omit the filters for a total across all visible rows. Studio’s public API explorer can run the same query with **Count matches across all pages**. A signed-in owner can count their own rows on an owner-only table through the SDK. Counts and pages are independent reads. Concurrent writes can change the total between requests.

## Read all matching pages

Use the 0.9.0 npm preview or the 0.10.0 Rails gem preview with an exposed boolean column named `done` on `notes`. [Generate the app types](#generate-types-from-the-live-app-schema) and sign in. Each iterator yields only nonempty pages and stops after the last result.

```js
const notes = db.from('notes')
for await (const page of notes.pages({field: 'done', equals: false, limit: 25, order: 'desc'})) {
  for (const note of page) console.log(note.id)
}
```

```ruby
db.each_page(:notes, field: :done, equals: false, limit: 25, order: :desc) do |page|
  page.each { |note| puts note.fetch("id") }
end
```

Set `limit` to 1–50 rows per request. The default is 20. Pass `after` to resume after a known row ID in the same direction. A cleared field has no stored value and does not match `false`. Use `break` to stop early or pass an AbortSignal as the second argument to `pages`. Each page is a fresh read. Changes during traversal may affect subsequent pages.

With `createBackend<Database>` or `createClient<Database>`, TypeScript checks column names and matching values for `select`, `pages` and `live`. It also checks submitted fields on individual writes, batches and transactions. Ruby checks these at runtime when you pass the generated schema. The backend continues to enforce current permissions.

## Keep a count up to date

Use the npm 0.11.0 or Rails 0.12.0 preview for counters that follow a table without downloading rows. After connecting with Vamp, create a signed-in client and use a filter from the app schema. These examples count notes with an exposed boolean column named `done`.

```js
const controller = new AbortController()
try {
  for await (const update of db.from('notes').liveCount({field:'done', equals:false}, {signal:controller.signal})) {
    showOpenNotes(update.count)
  }
} finally {
  showOpenNotes(null)
}
```

Abort the controller when the view closes. The Next.js example route accepts `/api/notes/live?view=count` for a total across all visible notes. To filter the count, set the query in the route's `liveCount` call. The browser receives an SSE snapshot with a number or a final revoked event with JSON null. Close the EventSource and clear private state when access ends or the stream fails.

In a Rails worker, use a separate client for each signed-in user.

```ruby
begin
  db.live_count(:notes, field: :done, equals: false) do |update|
    show_open_notes(update.fetch(:count))
    break if stopping?
  end
ensure
  show_open_notes(nil)
end
```

Both clients establish a change cursor before reading the first count. They fetch the current visible total on each notification. A transaction can change several matches at once. Unchanged totals are suppressed except on resync. Zero means no matches. A revoked session clears the count and ends the subscription. Invalid filters and transport failures can raise errors. Clear stale values on failure and start a new subscription when filters change.

To test either client, use a fresh disposable session and the three connection settings. Run `HC_LIVE_COUNT=1 node --test test/live.test.mjs` in the built npm checkout or `HC_LIVE_COUNT=1 ruby -Ilib test/live_test.rb` in the gem checkout with `HEMOCORTEX_TOKEN` set. Each test inserts, edits and deletes fictional rows and signs out. Add `HC_STREAM=1` for continuous SSE on a supported host.

## Keep a filtered page up to date

In the 0.2.0 development clients, `live` follows a single page using the same limit, order and filters as `select`. For example, keep the ten newest matching notes on screen. Replace the entire displayed page on each snapshot. A revoked session emits an empty page and ends the subscription.

```js
const stop = new AbortController()
const query = {title: 'Hill', order: 'desc', limit: 10}
for await (const page of db.from('notes').live(query, {signal: stop.signal})) {
  renderNotes(page.rows)
}
```

For Next.js, copy the npm package's `examples/live-route.ts` to `app/api/notes/live/route.ts`. It reads the user's HttpOnly session cookie and sends private, uncached server-sent events. The browser receives `snapshot` or `revoked` with a JSON array of rows. Close the EventSource and clear private rows on error, revocation or user change. The package README includes a React effect. The host must support streaming responses.

In a Rails background worker, supply your own renderer and shutdown check.

```ruby
db.live(:notes, title: "Hill", order: "desc", limit: 10) do |page|
  render_notes(page.fetch(:rows))
  break if stopping?
end
```

The client gets a cursor before the first read, then reads the page again on each change. Deleting a row can bring another row onto the page. Multiple writes may appear in one snapshot. Unchanged row IDs and versions suppress repeat snapshots except when the server requests a resync. A failed page read can end the subscription. Clear private state before reconnecting. Use the lower-level feed below for individual notifications and explicit cursors.

## Follow changes

Use the same signed-in client for the query and the subscription. By default the clients request batches once per second. Set `stream: true` for continuous server-sent events in [standalone development Studio](../studio/backend/README.md#follow-table-changes) or Cloud with continuous events enabled. Check for the table’s stream in OpenAPI first. A streaming 503 switches to batches.

```js
const controller = new AbortController()
// Call controller.abort() when the view closes.
for await (const change of db.from('notes').watch({ signal: controller.signal, stream: true })) {
  console.log(change)
}
```

In a Rails background worker, use a dedicated client. Break from the block to release the connection.

```ruby
db.watch(:notes, stream: true) do |change|
  puts change.inspect
end
```

Use fictional data in these examples. In a real app, handle changes privately. Save the cursor only after processing the corresponding change. Pass it back as `cursor` when resuming the same user's view. Discard the view and cursor on revocation or when switching users. Both clients limit transient retries to five. Some interruptions require a fresh read.

Both development clients stopped on sign-out against local Studio and a separate local Cloud process. These checks used fictional users. They do not establish delivery guarantees during a hosted outage.

For a direct continuous transport check, run `HC_SSE_TEST=1 node --test test/stream.test.mjs` in the built JavaScript checkout. The test needs the project URL, client ID and a disposable session for a private `notes` table. It signs out. On both loopback hosts a single response carried the initial event, an insert, a delete and revocation. A second connection resumed from the first cursor. The fifth connection for one registration received 503, and the batch endpoint remained usable. The first local build could not mutate a capture in the exchange layer. The final implementation protects the connection list with a mutex and releases it before database reads.

### Live query verification

The 0.2.0 preview used a one-row page ordered newest first on each loopback host. Inserting a second matching note replaced the first, editing it changed the displayed body, deleting it brought the first note back and signing out ended the subscription. The JavaScript suite passed 11 checks per host. The installed gem passed 8 checks with 46 assertions per host. The installed npm package also passed a Next.js 16 App Router test for missing cookies, private streaming, inserts, deletes and logout on both hosts.

The first combined npm run let independent tests modify the same session concurrently. The package now runs test files serially. A Next.js development build reused stale code when replacing a tarball with the same version. A fresh build resolved it. Use the versioned 0.2.0 preview for live queries. Neither package has been published.

## Work with private files

In the 0.4.0 previews, use a signed-in client and choose **Functions → v2 → Apply version** to record byte count, format hint and SHA-256 checksum. Use [Process missing files](../studio/backend/README.md#process-existing-files) for files uploaded before you enabled v2. Apps can also request a single result on demand.

In JavaScript, upload a File, Blob or Uint8Array. The original string input still expects padded base64.

```js
const file = await db.storage.upload({name: 'sky.txt', content: new Blob(['Rain'])}, crypto.randomUUID())
const copy = await db.storage.download(file.id)
const text = new TextDecoder().decode(copy.bytes)
const result = await db.functions.fileMetadata(file.id)
```

In Rails, pass a byte string or a readable IO. Rewind the IO before retrying the same operation.

```ruby
file = db.upload("sky.txt", "Rain", key: SecureRandom.uuid)
copy = db.download(file.fetch("id"))
bytes = copy.fetch("bytes")
result = db.file_metadata(file.fetch("id"))
```

Keep the returned ETag with those bytes for replacement or deletion. The function measures the current file, which can change between calls. Other users' files and disabled functions return 404. The format hint does not validate the contents.

### Share one private file

Use the 0.5.0 development clients with a matching Studio or Cloud build. The examples use the file and ETag from the preceding download.

```js
const link = await db.storage.createDownloadLink(file.id, copy.etag, 60)
// Set a download anchor's href to link.url for the intended recipient.
// To stop sharing early, run this when the owner chooses Revoke.
await db.storage.revokeDownloadLink(file.id, copy.etag)
```

```ruby
link = db.create_download_link(file.fetch("id"), etag: copy.fetch("etag"), seconds: 60)
# The recipient can open link.fetch("url") without an app session.
# Run the following line when the owner chooses Revoke.
db.revoke_download_link(file.fetch("id"), etag: copy.fetch("etag"))
```

Expiry is a Unix timestamp in seconds. Request 1 to 900 seconds, default 300. The issuing session can end the link sooner. Opening a link downloads an attachment. Anyone who receives or copies it can use it. Keep the entire URL out of logs, analytics and error reports. A loopback URL works only on the machine running the backend.

## Check deployment readiness in CI

The development CLI can read the destination from the app’s exported `HEMOCORTEX_URL`, for example `https://backend.example.test/api/v1/2`. Set that URL in a trusted job before supplying its matching `VAMP_SCHEMA_KEY` or `VAMP_ACCESS_KEY`. The CLI sends the key to that endpoint. Keep the URL and key under deployment control. Never let a pull request choose the endpoint for a job with a key.

| What should the job verify? | Command | Cloud credential |
| --- | --- | --- |
| All definitions required by this app exist with compatible types | `vamp db schema push --from-env --check --json` | Schema deployment key |
| The entire ordered schema matches the file | `vamp db schema pull --from-env --check hemocortex.json --json` | Schema reader key |
| Selected tables have the proposed access settings | `vamp db access push --from-env --check --json` | Access publish key |
| The entire access export matches by name, type and visibility | `vamp db access pull --from-env --check hemocortex-access.json --json` | Access reader key |
| Generated client types match exposed definitions | `vamp db connect --from-env --types typescript --check database.ts` | App registration settings only |

The schema push check submits `hemocortex.json` for review without applying changes. It accepts additional definitions already on the destination. Missing definitions return exit 1 and `VAMP_SCHEMA_PENDING`. Conflicts return exit 1 and `VAMP_SCHEMA_CONFLICT`. The access push check returns exit 1 and `VAMP_ACCESS_PENDING` for changes that need approval. Access pull reports `VAMP_ACCESS_DRIFT` for a difference anywhere in the project. These checks omit private names and review codes. Treat any other failure as an unsuccessful verification.

To add missing definitions, run `vamp db schema push --from-env` privately. Review the origin, project and additions before repeating with `--apply CODE`. Keep the same file and destination for the retry. Check table policies and field exposure separately.

## Transfer a reviewed schema

With matching development builds, pull definitions straight into your app workspace. In local Studio reveal the temporary schema key. In Cloud choose **Settings → Schema deployment → Create schema reader**. Set the source key as `VAMP_SCHEMA_KEY` privately. Use the source origin and project ID, and a new output path to avoid truncating an existing schema.

```sh
vamp db schema pull --origin http://127.0.0.1:45217 --project 2 --output source.json
vamp db schema check --file source.json
```

The CLI writes an owner-only file in an existing directory relative to the app. Existing files stay untouched. With `--output source.json --json`, check the exit status and read the filename from `data.files`. Keep this export out of public assets and app bundles because it includes hidden names.

With the Cloud reader key, run `vamp db schema pull --origin http://127.0.0.1:4181 --project 2 --check source.json --json` against a local Cloud instance. The check compares ordered definitions without printing them. A difference returns exit 1 and `VAMP_SCHEMA_DRIFT`. A destination can have extra definitions even after all additions are applied. Review differences before deploying.

To investigate drift, download the destination to a separate private file using **Schema → Download schema** or the destination's reader key. Run the development CLI in your app directory.

```sh
vamp db schema diff --source source.json --target target.json
vamp db schema diff --source source.json --target target.json --check --json
```

The first command names hidden definitions, additions, conflicts and differences that an additive import will leave in place. The second checks ordered equality without emitting names. It returns exit 1 on drift. Neither command needs a key. The push examples below use the default filename `hemocortex.json`. Append `--file source.json` to both review and apply commands to use the export above.

Use `import type { Database } from './database'` and `createClient<Database>(url, id, token)` in TypeScript. The generated types describe structure. The API grants access separately.

For [standalone Studio](../studio/backend/README.md#deploy-a-schema-from-vamp-cli), open **Deploy schema → Reveal schema key** in local project 2. Supply it only to Vamp CLI as `VAMP_SCHEMA_KEY`. Run `vamp db schema push --origin http://127.0.0.1:45217 --project 2`. Restarting Studio invalidates the key.

For a local Cloud server, sign in as the destination backend owner. In **Settings → Schema deployment**, create a separate key and supply it through your secret manager as `VAMP_SCHEMA_KEY`. Run `vamp db schema push --origin http://127.0.0.1:4181 --project 2` with the actual server origin and project. Revoke the key after use.

On either host, check the destination and additions, then repeat with `--apply CODE` using the review code. If the response is lost, repeat that exact confirmation. A changed file or destination needs another review.

Alternatively, in the destination Cloud backend, [review the same schema file](../studio/backend/README.md#transfer-a-schema-file). Check the project and proposed additions before confirming. An identical second review should report no additions. Configure table policies, exposed fields and client origins on the destination. Switch the app endpoint and client ID together and sign in again. The transfer omits users, credentials, rows, policies and files. Switching back does not remove additions or synchronize writes.

### Copy deployment commands from Studio

In the destination project, open **Schema → Deploy a schema with Vamp CLI**. Save the current definitions to a new private file. With the proposed `hemocortex.json` in your app directory, run the displayed review command. Check the project, origin and every addition before repeating it with `--apply CODE`. Run the verification command to check the required definitions. Additions are permanent. A saved schema describes the previous structure and cannot undo a deployment.

Next open **Review API access with Vamp CLI**. Use the access reader to save the current policies and switch to the deployment key for review. Check the audience before applying the review with `--apply CODE --confirm 'PHRASE'`. The final `--check` command checks the policies in `hemocortex-access.json`. A management session cannot supply either key.

The numeric HTTPS preview includes `--ca "$PREVIEW_TLS/ca.pem"` in the online commands. Set `PREVIEW_TLS` to the directory containing your server's public CA. Keep the flag on every request, including approvals and checks. Offline file checks and type generation need no connection.

## Check the access file and connect the destination

In the source Studio, download both **Schema → Download schema** and **Transfer API access → Download access**. Save the complete files together in a private folder. Use the development CLI to check that the two files cover exactly the same tables and fields.

```sh
vamp db schema check --file hemocortex.json --access hemocortex-access.json
vamp db schema types --file hemocortex.json --access hemocortex-access.json > database.d.ts
vamp db schema types --file hemocortex.json --access hemocortex-access.json --lang ruby > hemocortex_schema.rb
```

With `--access`, the generated files include owner and public tables with their exposed fields. Without it they include everything in the supplied schema. Use new output paths since shell redirection truncates existing files. These offline commands never change access.

After deploying the definitions, [review the access file in the destination Studio](../studio/backend/README.md#transfer-api-access) or [deploy API access with Vamp](#deploy-api-access-with-vamp). The owner can select a subset by removing whole tables. If the destination has additional tables or a different order, download its complete pair and regenerate the files there. Keep the app’s registration specific to its destination.

Export the destination settings from **API clients → Connect an app**. Run the checks for the languages you use.

```sh
vamp db connect --from-env --types typescript --check database.d.ts
vamp db connect --from-env --types ruby --check hemocortex_schema.rb
vamp db query --from-env --table forecasts --count
```

The last command assumes the [example public forecasts table](../schema/README.md#studio-api-access-v1). An empty table returns zero. A successful type check only proves the visible names and types agree. Check a private table separately with two signed-in accounts since owner and public policies can have identical generated types.

### Deploy API access with Vamp

Use matching development builds. Check `vamp db access push --help` first. In the destination Studio, **Schema → Transfer API access → Review API access with Vamp CLI** shows commands for that project. You can also use the app's trusted `HEMOCORTEX_URL` ending in `/api/v1/ID` as shown below. Registration and row access are separate from deployment.

| Host | Where to get the reader key | Where to get the publish key |
| --- | --- | --- |
| Standalone project 2 | **Deploy schema → Reveal access reader key** | **Deploy schema → Reveal access publish key** |
| Cloud backend | **Settings → API access deployment → Create access reader** | **Settings → API access deployment → Create access key** |

Pass each key separately as `VAMP_ACCESS_KEY` through the deployment environment. Keep it out of app code, browser settings, command arguments and Git. Local keys expire when the process stops. Revoke Cloud keys under **Project keys**. Schema keys remain separate.

1. **Save the destination's current settings.** With the reader key, run `vamp db access pull --from-env --output access-before.json` in a private directory. Use a new relative filename. The file includes hidden field names and closed tables. An existing file will be left intact.
2. **Review the proposed settings.** Switch to the publish key. Run `vamp db access push --from-env --file hemocortex-access.json`. Each listed table must match all its destination fields and types. Other tables keep their current settings. Check the project, clients, affected rows and changes. If the report flags dependencies, inspect the affected pages in Studio. With `--json`, read `data.access_push` privately.
3. **Approve the change.** If the state is `review`, repeat the command with the returned code and exact phrase. For example, `vamp db access push --from-env --file hemocortex-access.json --apply CODE --confirm 'WIDEN 2 TABLES'`. This example changes two tables and widens at least one permission. Public access takes effect on existing rows immediately. A `current` result needs no approval.
4. **Verify and recover.** Check guest access and signed-in users separately. A lost reply can be retried with the same grant, file bytes, code and phrase. An unchanged result returns `replayed`. If the file, destination schema, selected rows, registered clients or affected page dependencies changed before confirmation, review again. To restore a prior policy, review and approve `--file access-before.json` with the publish key. Restoring access cannot recall earlier downloads.

### Check for access drift

Keep a reviewed copy of the destination access export in private storage. Compare it with a fresh download in CI. The development CLI checks every policy and field, even on closed tables. File order does not matter.

```sh
vamp db schema diff --access --source expected-access.json --target cloud-access.json --check --json
```

Exit 1 with `VAMP_ACCESS_DRIFT` means that definitions or access settings differ. An unreadable or invalid export returns `VAMP_BACKEND_ACCESS`. Omit `--check` to inspect individual differences privately. The report includes extra tables even when a selective Studio review intentionally left them alone.

## Acceptance checks

Use an empty private notes table and an approved session on a disposable project. Set HEMOCORTEX_TOKEN in the test environment only. Run `npm run smoke` in the JavaScript checkout and `HC_SMOKE=1 ruby -Ilib test/client_test.rb` in the Rails checkout. Both exercise a duplicate insert, change cursor, stale write, file replacement and stale delete. Revoke the session and verify a private read fails. Avoid logging session values or committing local environment files.

### Development verification

The [Linux preview](#install-from-the-linux-preview) was tested with the npm 0.14.0 tarball and Rails 0.15.0 gem. Setup previewed and wrote files, then reported no changes on a repeat in JavaScript, Next.js 16.5.3 and Rails 8.1.4.1. The Next.js production build and the Rails app with CSRF protection both read a private note created in JavaScript, then denied the same request after sign-out. Stopping the sandbox removed its journal.

For the setup preview, check that `vamp help db connect` lists `--setup`. On standalone Studio and a separate Cloud editor on loopback, the generated Node.js helper verified the registration and all three type checks matched. The installed npm 0.13.0 and Rails 0.14.0 previews passed sign-in, recovery, scoped sign-out, live feed and download revocation checks on both hosts. Chromium exercised the Next.js form. Next.js 16.5.3 production builds passed with root JavaScript and nested TypeScript routes. The TypeScript build ran against the Cloud editor with only its environment changed.

On Linux with Blood 0.0.24, the standalone server and a local Cloud server used separate disposable journals. Both accepted the two SDK smoke tests. A token from the other journal failed even with matching numeric IDs. Refresh and logout invalidated the previous tokens. A Next.js 16 route returned 401 without a session and read a private row with one. A Rails 8 application read notes through the Railtie.

The CLI checked a two-table export. TypeScript accepted the generated numeric body and rejected a string and an unknown table. A Cloud owner reviewed the file, applied it twice with the same approval and found one new table. A subsequent review offered no additions.

An initial workspace run used the wrong compiler in child processes. A second run hit a temporary storage quota. With the pinned compiler on PATH and disk space available, the Hemocortex suite passed 345 tests and skipped the opt-in browser test. A long temporary path prevented Chromium from creating its socket. Retrying with a short path passed the browser journey separately. A mixed CLI development snapshot failed in unrelated deployment and database service code. The schema command test passed, and the CLI package with the schema changes applied to a clean base passed check and lint. Cloud's initial workspace run hit a hosting worker test error and a test process exit. The later Vamp run passed 737 tests with 28 skipped. This evidence covers local processes only.

### CLI deployment verification

The local backend creation rehearsal used a new project numbered 3 and a separate Web registration. After schema deployment, a schema key could not publish permissions and a guest could not list posts. Publishing the access file allowed both installed packages to read a seeded post. Each signed-in account wrote one private note. Usage showed two tables, three rows and two users. Removing Web denied both packages while another registered app remained connected.

The standalone Linux preview used the same two example files with npm 0.14.0 and Rails 0.15.0. Next.js 16.5.3 served its generated session route after a production build. A Rails 8.1.4.1 test app loaded its generated controller and ran the gem example. Both hosts used disposable loopback data.

The access rehearsal used the installed npm 0.14.0 and gem 0.15.0 previews against a disposable Cloud editor. Guest list and count returned 404 for an owner-only table. After a reviewed `WIDEN 1 TABLE` change both clients read the fictional row and counted one. Applying the original access file with `APPLY 1 TABLE` restored the 404 responses. The export matched the saved copy byte for byte and the owner retained the row.

On Web 0.0.19 the first server launch required database preparation. After 29 migrations the disposable Cloud project had one table. Studio exported two. A Cloud reader could check the baseline and could not push. A deployment key could review and apply the missing table and could not pull. The original baseline then failed the drift check. A new Cloud export matched the Studio file byte for byte. Project 1 and a revoked reader were denied.

The local Studio deployment rehearsal used a fresh directory, a development CLI and the separate key shown on the owner page. A two-table review succeeded. A changed file and a different project failed. The exact confirmation returned `applied`, then `replayed`. The next review returned `current`. After a restart the original key failed and a fresh key could review the same schema but could not reuse the prior approval. The [native regression](../studio/backend_deploy_tests.blood) also covers repeated headers, rejected browser requests, stale schema state, closed tables and type conflicts. An early build failed because key generation could exit after binding the listener. Generating both keys before binding fixed the build.

With separate loopback journals, the development CLI reviewed the two-table export using a backend schema key. The CLI rejected another project and a modified file. The server added one closed table, recognized the same confirmation on retry and returned no additions on a fresh review. After revocation the old key failed. A second deployment returned `applied` and then `replayed` after restarting the destination process. The tests also exercise changed destination metadata, a second grant, a conflicting field type and rejected content credentials.

The first permission control did not render in Settings. A separate schema key form fixed the live journey. The first duplicate-header test exposed ambiguous request handling. The endpoint now requires single authorization, content type and approval headers. The updated native test passed. A concurrent hosting change temporarily prevented the Cloud root tests from loading. The rerun passed all 83 root checks. Cloud Studio passed 738 tests with 28 browser tests skipped. The two CLI schema tests passed on an isolated CLI base, and the command reference built with 45 site tests passing. No public deployment or package publication was performed.
