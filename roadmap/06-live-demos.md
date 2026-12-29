# Live examples on vampiric.dev

[Roadmap](../ROADMAP.md) · [Application scenarios](05-applications.md)

Visitors can try a real transaction alone, join other visitors and return to their own work. Each app runs independently. The static site explains and links to the live services. Use Blood 0.0.24 for server, browser and test code. Paths marked “each app” apply separately to Nightwire, Coven and Fangmates. New files and deployment steps below are proposals.

## D01 Give each visitor a private sandbox

**Requires** A02 A03 A04

**Files** In each app, `app/models/sandbox.blood`, `app/controllers/sandboxes.blood`, `app/views/sandboxes.blood`, `db/migrate/` and `test/sandbox_tests.blood`.

1. Create a private sandbox on first entry. Seed fictional adults Mira (11), Sol (22) and Ren (33). Bind the active character and sandbox to the server session. Let visitors switch characters within their own sandbox.
2. Scope records, unique keys, relationships, queries and cache entries to the sandbox. Apply each model’s visibility rules to lists, detail pages and writes. Show the active character and a private mode label on every screen.
3. Use separate sessions with the same starting characters. In Coven, accept a friendship to read post 42. In Nightwire, vote on story 7. In Fangmates, complete a match between Mira and Sol.

**Verify** Reload each app and check the changes persist for the first visitor. The second visitor sees the original fixtures. Check direct links and independent writes against the same fictional records. Read back both sets of rows.

**Stop** Keep shared entry disabled until D02. A private action visible to another visitor blocks further rollout.

## D02 Add an opt-in shared playground

**Requires** D01

**Files** In each app, `app/models/playground.blood`, `app/controllers/playgrounds.blood`, `app/views/playgrounds.blood` and `test/playground_tests.blood`.

1. Show who will see a post before the visitor joins or submits it. Join through an explicit action. Assign each visitor a distinct fictional identity and preserve their private progress. Restrict character switching to private mode.
2. Enforce permissions on the server. Give participants controls to block and report content. Give moderators a separate review queue and the ability to hide content. Limit posting rates, text sizes and total storage. Document the limits and who handles reports.
3. Keep one visitor private while two others join. Let both participants reply to the same Nightwire story. Remove a Coven friendship and block a Fangmates match.

**Verify** The two participants see the shared replies and the private visitor sees neither. Confirm blocked contact stops, withdrawn content disappears from lists and detail pages, and only a moderator can resolve a report. Exceed a quota and check the rejected write leaves counts unchanged.

**Stop** Keep public sharing closed until a moderator can disable it independently of private sessions.

## D03 Expire and reset demo data safely

**Requires** D02 A07

**Files** In each app, `app/models/sandbox.blood`, `app/jobs/expire_demos.blood`, `db/seeds.blood` and `test/demo_lifecycle_tests.blood`.

1. Store separate reset deadlines for private sessions and the shared playground. Show the next reset and explain what it deletes. Allow a visitor to reset only their private data. Schedule shared resets under server control.
2. Replace expired fixtures atomically. Assign each replacement a new generation number. Reject outstanding writes from an earlier generation, invalidate its caches and discard expired records. Make repeated cleanup safe after a restart.
3. Set a test clock just before expiry. Commit a private vote and a shared reply. Restart the app and database, advance the clock past only the private deadline, then race two cleanup workers.

**Verify** Repeat with embedded and standalone Hemocortex. Confirm restart preserves unexpired changes, cleanup restores exactly one fixture set and the shared reply survives. Repeat at shared expiry and verify private data survives. Interrupt a reset and reopen to check for partial fixtures.

**Stop** Block release if a visitor can reset another session or old requests can alter replacement data.

## D04 Deliver live updates only to the right audience

**Requires** D03 A07

**Files** In `vampiric-web`, `framework/server/streams.blood`, `framework/browser/` and `framework/test/browser/live_posts_tests.blood`. In each app, `app/models/demo_events.blood` and `test/live_demo_tests.blood`.

1. Extend the current public refresh mechanism. Have the server select an authorized audience for each subscription. After commit, send a refresh notice and fetch the current HTML under the same visibility rules. Keep a manual refresh control.
2. Implement refresh and reconnect in the browser client. Close old subscriptions on mode changes, reset, permission loss or expiry. On reconnect, fetch the latest visible state. Ignore late responses from the previous session or generation.
3. Adapt the two-reader WebKitGTK test for ordinary desktop and mobile browsers. Record the browser versions, actions and outcomes. Cover private votes, shared votes, a missed event and a rollback.

**Verify** A private vote sends no event to the other browser. Shared readers see one score increment even after reconnect. A rollback emits nothing. After leaving, the former participant receives no shared events. Repeat with restricted Coven posts and Fangmates matches.

**Stop** A result from the dedicated WebKitGTK host alone leaves ordinary browser support unverified.

## D05 Reproduce each live workflow from a clean checkout

**Requires** D04 V05

**Files** In `vampiric.dev`, `site/pages/examples.html`, `site/ecosystem/app/views/{site,guides}.blood` and `site/ecosystem/catalog.json`. In each app, `README.md` and `test/tutorial_tests.blood`.

1. Add an Examples page with a separate walkthrough and versioned source link for each app. Link the Hemocortex extension guide. Explain private and shared modes, expiration and the reset controls. Stage the launch links until D06.
2. Start each tutorial in an empty directory. Document the exact V05 commands that passed for creating a starter, selecting Hemocortex, preparing data and starting the app. Include a second path from the independent app repository. Identify the model, migration, controller and test behind the action.
3. Repeat the Nightwire vote, Coven friendship and Fangmates match in both Hemocortex modes. Check the results after restarting.

**Verify** Run the tutorials without sibling checkouts. From `vampiric.dev/site/ecosystem` run `blood check --frozen`, `blood lint`, `blood test --engine native` and `vamp build --release`. Check the exported navigation and source links.

**Stop** Keep unverified commands out of the walkthroughs. Building the static site does not launch a service.

## D06 Rehearse recovery and open the live demos

**Requires** D05 R01 R02

**Files** In each app, `ops/demo.md`, `config/demo.blood` and `test/release_demo_tests.blood`. In `vampiric.dev`, `site/pages/examples.html` and `site/README.md`.

1. Stage each native release behind HTTPS with private database listeners, the development editor disabled and durable storage outside the bundle. Pin the app, framework, adapter, engine and schema versions. Run migrations once before traffic. Record readiness, capacity limits and the previous compatible release.
2. Check `/up` and `/ready`. Replay D01–D04 through the proxy, including reconnect and reset. Rehearse a failed deployment by draining requests, restoring the previous release and checking database compatibility. Use the R02 restore procedure on a separate copy if needed.
3. Launch one app at a time. Verify its public workflow with disposable fictional sessions before publishing its site link. Record the release versions and test results.

**Verify** Follow each published link from a fresh browser. Confirm private entry, shared interaction, return and reset. Check that unavailable storage fails readiness.

**Stop** On isolation, recovery or readiness failure, withdraw the affected link, pause traffic and follow the tested rollback procedure.
