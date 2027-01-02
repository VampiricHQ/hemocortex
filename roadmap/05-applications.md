# Three independent Vampiric applications

[Roadmap](../ROADMAP.md) · [Demo requirements](../PLAN.md#local-demonstrations)

Each app owns its schema, HTTP routes, tests and tutorial. Paths below are relative to the named repository. Follow [Vampiric’s application conventions](https://github.com/VampiricHQ/web/blob/main/roadmap/CONVENTIONS.md) and use Blood 0.0.24 throughout. After A01, the three SQLite examples and the connectors can progress in parallel. A07 brings the same journeys to all six configurations.

## A01 Make each example reproducible from a fresh checkout

**Verified work.** [Independent app replays](../spec/integration.md#application-fixtures).

**Requires** F02 F03

**Files** In each of `nightwire`, `coven` and `fangmates`, target `config/app.blood`, `config/routes.blood`, `db/{migrations,seeds}.blood`, `test/{fixtures,journey_tests}.blood`, `package.lock` and `README.md`.

1. Start each app from the same pinned Vampiric release. Create members in migration 001 and render the first page from a local SQLite file. Keep data paths and accounts independent of the other examples.
2. Adopt the F03 action format. Seed fictional adult members Mira (11), Sol (22) and Ren (33) with a fixed clock. Record the fixture version, seed and expected initial state. Use stable public IDs even when storage keys differ.
3. Build a Blood test client that submits actual HTML forms, follows redirects and keeps each visitor’s cookies separate. Capture the resulting status, visible records and independently read persisted state.

**Verify** In each checkout, prepare twice and find exactly three members. Restart, confirm the same IDs and reset a disposable copy. Replay the same seed twice and compare ordered results. Introduce a wrong expected ID to prove the check fails.

**Stop** Each repository must run alone. Keep test resets limited to databases the harness created.

## A02 Rank Nightwire stories and preserve reply threads

**Verified work.** [Nightwire](../spec/integration.md#concurrent-application-checks).

**Requires** A01

**Files** In `nightwire`, target `db/migrate/002_forum.blood`, `app/models/{story,vote,comment}.blood`, `app/controllers/stories.blood`, `app/views/stories.blood`, `config/routes.blood` and `test/stories_tests.blood`.

1. Give each story an author and a URL. Enforce one vote per member and story. A comment references a story and optionally a parent on that same story. Index the vote key and the story’s comment order.
2. Submit a link titled “Midnight edition” through the form. Confirm it reloads with Mira as author. Use a fresh fixture with stories 7 and 42, both at zero, for ranking tests.
3. Order by descending vote count then ascending story ID. Show one story per page. Submit Sol’s upvote for story 42 twice concurrently, then add a comment and a nested reply.

**Verify** The initial pages show 7 then 42. After voting, they show 42 then 7 with exactly one vote stored. The reply appears once under its parent. Attaching a reply on story 7 to the parent on 42 fails without changing either thread.

**Stop** Keep ranking deterministic. Save personalized recommendations for a separate experiment.

## A03 Enforce friendship changes throughout Coven

**Verified work.** [Coven](../spec/integration.md#concurrent-application-checks).

**Requires** A01

**Files** In `coven`, target `db/migrate/002_network.blood`, `app/models/{friendship,post}.blood`, `app/controllers/{friendships,posts}.blood`, `app/views/posts.blood`, `config/routes.blood` and `test/posts_tests.blood`.

1. Store one relationship per pair of member IDs, lower ID first, with a separate requester and acceptance state. Allow only the recipient to accept a pending request. Index membership in both directions.
2. Seed an accepted friendship between Mira and Ren. Have Mira invite Sol and publish friends-only post 42, “Meet at moonrise”. Use one visibility rule for the feed, count and direct lookup.
3. Read the feed and post in independent sessions. Have Sol accept, then have Mira remove Sol. Invalidate cached views only after the transaction commits.

**Verify** While the invitation is pending, Sol sees zero posts and gets 404 for `/posts/42`. After acceptance Sol sees one post and gets 200. Roll back a removal and verify access survives. Commit the removal and repeat the original checks even with a warm cache. Ren and Mira retain access throughout.

**Stop** No template may fetch restricted rows and hide them after loading. Confirm the model returns only visible rows.

## A04 Create a Fangmates match exactly once

**Verified work.** [Fangmates](../spec/integration.md#concurrent-application-checks).

**Requires** A01

**Files** In `fangmates`, target `db/migrate/002_matching.blood`, `app/models/{decision,match,message}.blood`, `app/controllers/{profiles,matches}.blood`, `app/views/profiles.blood`, `config/routes.blood` and `test/matches_tests.blood`.

1. Show fictional adult profiles with swipe gestures and keyboard-accessible Like and Pass buttons. Exclude self and previously reviewed profiles. Mira passes on Ren and likes Sol. Check that neither action opens a conversation.
2. Use a unique key for each directed decision and a single pair for the match, lower ID first. Coordinate both writers on that pair before checking reciprocity. Commit the reciprocal decision and match together. Resolve an uncertain outcome by looking up the pair before retrying.
3. Race two independent sessions starting from no decisions. Repeat each request and verify both members see the same conversation. Persist a message from Mira and reload as Sol.

**Verify** On a failed reciprocal write, only Mira’s original like remains. On the successful race, expect two directed likes, one match for (11, 22) and one copy of the message. Ren cannot read or post to that conversation.

**Stop** A unique match key alone cannot prevent both writers missing each other. Fail if two committed likes leave zero matches.

## A05 Prepare equivalent SQL fixtures on SQLite, PostgreSQL and MySQL

**Verified work.** [Application SQL providers](../spec/integration.md#five-working-app-configurations).

**Requires** A01

**Files** In each app, target `config/databases.blood`, `db/{migrations,mysql_migrations}.blood`, `db/migrate/`, `test/sql_providers_tests.blood` and `package.blood`. Consult [vamp_mysql](https://github.com/VampiricHQ/vamp_mysql) and Vampiric’s [provider tests](https://github.com/VampiricHQ/web/blob/main/framework/web/database_tests.blood).

1. Bind SQLite, PostgreSQL or MySQL at startup. Use per-provider migrations for generated keys, foreign keys, booleans and indexes. Prepare from F03 fixtures while the app workflows are under development.
2. Blood 0.0.24’s `sql.migrate` rejects nonempty MySQL migration lists. Keep a separate MySQL version ledger. Run each schema statement outside managed transactions and verify the resulting schema before recording its version. On restart, reconcile partially applied changes and refuse mismatched definitions.
3. Cap worker connections, enable foreign keys and record effective durability settings. Put disposable server fixtures behind explicit test options. Keep offline checks local.

**Verify** Interrupt MySQL after creating a table and before recording its version. Resume and apply each migration twice. Bind “Sol’s moon” and a nullable note, reject a duplicate member and reject an orphan reference. Roll back a two-row write, reopen and find neither row. An explicitly requested but unavailable provider fails the run.

**Stop** Keep the HTTP contract identical. Record unsupported features and never substitute SQLite after another provider fails.

## A06 Give MongoDB native queries and atomic application updates

**Verified work.** [Native MongoDB models](../spec/integration.md#native-mongodb-models).

**Requires** A01

**Files** In `vamp_mongodb`, target `{native,documents,queries,transactions}.blood`, `documents_tests.blood` and `package.blood`. In each app, target `app/models/mongo_store.blood`, `db/mongo_indexes.blood` and `test/mongo_store_tests.blood`.

1. Extend the [existing connector](https://github.com/VampiricHQ/vamp_mongodb) beyond exact-ID operations. Reuse bounded clients, support typed filters, ordering, pagination and unique indexes. Keep driver options and query structure under application control.
2. Define a keyed vote per member and story, indexed friendship records and a document per matching pair. Apply both likes and the match decision through atomic conditional updates. Add transaction support for invariants that span documents.
3. Prepare an isolated deployment with the required transaction features. Record topology and acknowledged durability settings. Keep the same F03 operations and logical results as the SQL fixtures.

**Verify** Fetch tied stories in stable order, remove a friendship and confirm the post disappears, then race reciprocal likes. Inspect the stored pair and reopen to confirm one match. Verify rollback for multi-document writes and release clients on failure.

**Stop** Reject comparisons that replace a workflow with a key lookup, skip durability checks or hide client setup costs.

## A07 Prove all eighteen application and database combinations

**Verified work.** [All eighteen app journeys](../bench/journeys/).

**Requires** A02 A03 A04 A05 A06 V03 V04

**Files** In each app, target `main.blood`, `config/{app,workers}.blood`, `test/{journey,provider,browser}_tests.blood`, `README.md` and `docs/compatibility.md`.

1. Build each app from its own fresh checkout. Follow the published setup instructions with embedded Hemocortex, standalone Hemocortex, SQLite, PostgreSQL, MySQL and MongoDB. Record app revision, fixture, actual backend, version and mode before the first request.
2. Replay the same form submissions, failures and concurrent actions for each backend. Verify expected HTTP responses, visible records and stored state after restarting. Run the browser journey with keyboard and touch controls, including a narrow viewport.
3. For embedded mode, prove a second worker sees a committed change. For server mode, prove a second client sees it and that disconnecting before commit leaves no partial write.

**Verify** Publish one outcome per app and configuration with reproducible commands and failure details. Require all 18 paths to pass, including the A02–A04 negative cases. Deliberately select the wrong backend once and confirm the runner rejects the result.

**Stop** A skipped or unavailable case stays open. Keep application parity separate from performance claims and public deployment.
