# Connect an existing app

The development builds of Vamp CLI, Hemocortex Studio, @vampiric/hemocortex and hemocortex-rails work together. Use adjacent checkouts for the clients until packages ship. The local Studio and Cloud editor both use the project API. Keep listeners on loopback and use fictional accounts.

## Start in an existing repository

Run `vamp db studio --backend --port 45217` in the app. Use the [source build](../studio/README.md#build-from-source) if your CLI predates backend mode. Stop it with Ctrl+C. Keep the journal and its head directory out of Git.

1. Open Studio with the terminal key. Make a text table named `notes` with **Private by owner**.
2. In **API clients**, register the origin your browser actually uses, such as `http://localhost:3000`. Expand **Connect an app**. Copy the endpoint and numeric client ID. These select the project and registration. Only an app user session grants access to private rows.
3. In the JavaScript checkout run `npm ci`, then in the app run `npm install ../hemocortex-js`. For Rails add `gem "hemocortex-rails", path: "../hemocortex-rails"` to the Gemfile and run `bundle install`. Both clients accept the same HEMOCORTEX_URL and HEMOCORTEX_CLIENT_ID settings in their server examples.
4. Start a sign-in request for a fictional .test address. Approve it under **Users**. Exchange the ticket once using the same client. Keep the returned bearer token in the user's session. Create a client per request.

## Use the 0.3.0 browser session helpers

The preview packages handle step 4 for an app with a server. Copy the server environment block from **Connect an app**. Set `HEMOCORTEX_APP_ORIGIN` to the exact browser origin including the port, without a trailing slash. Use HTTPS or loopback HTTP.

### Next.js App Router

Copy the npm package's `examples/session-route.ts` to `app/api/session/route.ts` and `examples/route.ts` to `app/api/notes/route.ts`. Copy `examples/sign-in.tsx` to a new page. The route replaces an HttpOnly pending ticket cookie with the session after approval. Use `createSessions({endpoint, clientId, origin}).client(request)` from `@vampiric/hemocortex/server` in private routes. Check for null before querying. The backend validates the credential on each call.

### Rails

Use a controller with cookie middleware and CSRF protection. Add `post "/api/session", to: "sessions#create"` in routes and keep `csrf_meta_tags` in the layout.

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

## Transfer a reviewed schema

With matching development builds, pull definitions straight into your app workspace. In local Studio reveal the temporary schema key. In Cloud choose **Settings → Schema deployment → Create schema reader**. Set the source key as `VAMP_SCHEMA_KEY` privately. Use the source origin and project ID, and a new output path to avoid truncating an existing schema.

```sh
vamp db schema pull --origin http://127.0.0.1:45217 --project 2 > source.json
vamp db schema check --file source.json
vamp db schema types --file source.json > database.ts
```

With the Cloud reader key, run `vamp db schema pull --origin http://127.0.0.1:4181 --project 2 --check source.json --json` against a local Cloud instance. The check compares ordered definitions without printing them. A difference returns exit 1 and `VAMP_SCHEMA_DRIFT`. A destination can have extra definitions even after all additions are applied. Review differences before deploying. Keep exported files private because they include hidden names.

You can also use **Schema → Download schema** in Studio. The push examples below use the default filename `hemocortex.json`. Append `--file source.json` to both review and apply commands to use the export above.

Use `import type { Database } from './database'` and `createClient<Database>(url, id, token)` in TypeScript. The generated types describe structure. The API grants access separately.

For [standalone Studio](../studio/backend/README.md#deploy-a-schema-from-vamp-cli), open **Deploy schema → Reveal schema key** in local project 2. Supply it only to Vamp CLI as `VAMP_SCHEMA_KEY`. Run `vamp db schema push --origin http://127.0.0.1:45217 --project 2`. Restarting Studio invalidates the key.

For a local Cloud server, sign in as the destination backend owner. In **Settings → Schema deployment**, create a separate key and supply it through your secret manager as `VAMP_SCHEMA_KEY`. Run `vamp db schema push --origin http://127.0.0.1:4181 --project 2` with the actual server origin and project. Revoke the key after use.

On either host, check the destination and additions, then repeat with `--apply CODE` using the review code. If the response is lost, repeat that exact confirmation. A changed file or destination needs another review.

Alternatively, in the destination Cloud backend, [review the same schema file](../studio/backend/README.md#transfer-a-schema-file). Check the project and proposed additions before confirming. An identical second review should report no additions. Configure table policies, exposed fields and client origins on the destination. Switch the app endpoint and client ID together and sign in again. The transfer omits users, credentials, rows, policies and files. Switching back does not remove additions or synchronize writes.

## Acceptance checks

Use an empty private notes table and an approved session on a disposable project. Set HEMOCORTEX_TOKEN in the test environment only. Run `npm run smoke` in the JavaScript checkout and `HC_SMOKE=1 ruby -Ilib test/client_test.rb` in the Rails checkout. Both exercise a duplicate insert, change cursor, stale write, file replacement and stale delete. Revoke the session and verify a private read fails. Avoid logging session values or committing local environment files.

### Development verification

On Linux with Blood 0.0.24, the standalone server and a local Cloud server used separate disposable journals. Both accepted the two SDK smoke tests. A token from the other journal failed even with matching numeric IDs. Refresh and logout invalidated the previous tokens. A Next.js 16 route returned 401 without a session and read a private row with one. A Rails 8 application read notes through the Railtie.

The CLI checked a two-table export. TypeScript accepted the generated numeric body and rejected a string and an unknown table. A Cloud owner reviewed the file, applied it twice with the same approval and found one new table. A subsequent review offered no additions.

An initial workspace run used the wrong compiler in child processes. A second run hit a temporary storage quota. With the pinned compiler on PATH and disk space available, the Hemocortex suite passed 345 tests and skipped the opt-in browser test. A long temporary path prevented Chromium from creating its socket. Retrying with a short path passed the browser journey separately. A mixed CLI development snapshot failed in unrelated deployment and database service code. The schema command test passed, and the CLI package with the schema changes applied to a clean base passed check and lint. Cloud's initial workspace run hit a hosting worker test error and a test process exit. The later Vamp run passed 737 tests with 28 skipped. This evidence covers local processes only.

### CLI deployment verification

On Web 0.0.19 the first server launch required database preparation. After 29 migrations the disposable Cloud project had one table. Studio exported two. A Cloud reader could check the baseline and could not push. A deployment key could review and apply the missing table and could not pull. The original baseline then failed the drift check. A new Cloud export matched the Studio file byte for byte. Project 1 and a revoked reader were denied.

The local Studio deployment rehearsal used a fresh directory, a development CLI and the separate key shown on the owner page. A two-table review succeeded. A changed file and a different project failed. The exact confirmation returned `applied`, then `replayed`. The next review returned `current`. After a restart the original key failed and a fresh key could review the same schema but could not reuse the prior approval. The [native regression](../studio/backend_deploy_tests.blood) also covers repeated headers, rejected browser requests, stale schema state, closed tables and type conflicts. An early build failed because key generation could exit after binding the listener. Generating both keys before binding fixed the build.

With separate loopback journals, the development CLI reviewed the two-table export using a backend schema key. The CLI rejected another project and a modified file. The server added one closed table, recognized the same confirmation on retry and returned no additions on a fresh review. After revocation the old key failed. A second deployment returned `applied` and then `replayed` after restarting the destination process. The tests also exercise changed destination metadata, a second grant, a conflicting field type and rejected content credentials.

The first permission control did not render in Settings. A separate schema key form fixed the live journey. The first duplicate-header test exposed ambiguous request handling. The endpoint now requires single authorization, content type and approval headers. The updated native test passed. A concurrent hosting change temporarily prevented the Cloud root tests from loading. The rerun passed all 83 root checks. Cloud Studio passed 738 tests with 28 browser tests skipped. The two CLI schema tests passed on an isolated CLI base, and the command reference built with 45 site tests passing. No public deployment or package publication was performed.
