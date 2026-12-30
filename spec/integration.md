# Cross-project checks

## Eighteen application journeys

The [Blood runner and reproduction guide](../bench/journeys/) cover all three apps on both Hemocortex transports, SQLite, PostgreSQL, MySQL and MongoDB. The [final receipts](../bench/journeys/results/matrix.csv) contain 504 HTTP requests and 18 subsequent keyboard and touch journeys. The [reciprocal-like cases](../bench/journeys/results/pairs.csv) add 174 requests across six independent Fangmates fixtures. The [worker probes](../bench/journeys/results/workers.csv) use disposable clones to prove cross-worker visibility without changing public response headers.

The [first run](../bench/journeys/results/initial.csv) returned one conflict when two votes arrived together on MongoDB. A bounded wait after definite write aborts corrected that case. The complete rerun retained both requests and the one-vote invariant. The database comparison remains a separate experiment.

## Local HTTPS release rehearsal

The [30 December development build](../releases/candidates/bc7a0a4/shared/) passed 12 local HTTPS runs. Each [self-run example](#self-run-examples) ran from both its README build and its Vamp package, first embedded and then with a separate database process. The archived inputs distinguish the two builds. The same app revisions passed 40 focused tests for moderation, isolation and lifecycle behavior and five restart tutorials.

### Earlier package rehearsal

We ran the packaged applications behind HAProxy on Linux with Blood 0.0.24. Each passed the [two-reader workflow](#two-reader-live-views) with embedded Hemocortex and again with the separate server. The six runs used disposable browser profiles, fictional accounts and databases outside the release directories. Each browser trusted the one-day test certificate only in its temporary profile.

| Release and recovery guide | SHA-256 of the tested `release.json` |
| --- | --- |
| [Nightwire](https://github.com/VampiricHQ/nightwire/blob/fd98fd399722ad8a64e6ce8ae073441b27a273fc/ops/demo.md) | `db6d1282a0240d0b5c6215674f283b51b0f0035cbbd2607bfae5b9773ba0b79a` |
| [Coven](https://github.com/VampiricHQ/coven/blob/2a3d79329d833d85566ccbe4631551b46e0db8e7/ops/demo.md) | `3f9529d62119e10a50050376068ee50b5066221f2f64d11acc75cd33c48de861` |
| [Fangmates](https://github.com/VampiricHQ/fangmates/blob/50dfd09b2b988c65f7453e09ad92ec7054b0f1ca/ops/demo.md) | `e960f7511f8889fca09873efb31ca0c6073428d313b9391512c74e3cfb59b26e` |

All three used the same `demo_db` executable with SHA-256 `5cd345077cecf9011129e6774ec23d945bf4ed951c333cc793189230e95e3fb2`. Follow the [bundle and proxy setup](https://github.com/VampiricHQ/web/blob/e38c1751260770c6a3099d518d26ad26d68beb7b/framework/live/README.md#replay-packaged-releases-behind-local-https), then run from the framework directory.

```sh
VAMP_LIVE_ROOT=/absolute/parent/of/bundles VAMP_LIVE_HTTPS=1 \
  BLOOD_NO_VERDICT_CACHE=1 blood test --frozen --engine native test/browser/live_demo_tests.blood
```

Both health endpoints returned 200 through the proxy. Editor and moderator requests returned 403. The browser checked Secure and HttpOnly on the session cookie, returned to a private view and reset it. Separate outage tests stopped the database. Liveness stayed at 200 while readiness dropped to 503. Draining the web processes and restarting the previous compatible bundle preserved the saved application data.

The adjacent releases had identical app binaries and the same schema. This demonstrates a process rollback only. Schema downgrades and cross-host restores need separate tests.

## Self-run examples

The public sites link to GitHub. The apps run on the reader’s machine. On December 30, 2026 we cloned each public repository over HTTPS, fetched the locked dependencies with Blood 0.0.24, built the app, applied four migrations and reopened the same embedded database after a clean stop. Each browser kept its existing session.

| Repository and instructions | Local port | Result after restart |
| --- | ---: | --- |
| [Nightwire](https://github.com/VampiricHQ/nightwire#run-locally) | 13101 | Sol’s two submissions counted as one vote. A separate visitor saw the original board. |
| [Coven](https://github.com/VampiricHQ/coven#run-locally) | 13102 | Sol’s bookmark for post 42 returned 404 before accepting Mira’s request and 200 after acceptance and restart. |
| [Fangmates](https://github.com/VampiricHQ/fangmates#run-locally) | 13103 | Mira and Sol retained one match and one message. Ren still received 404. |

The optional Linux user services for [Nightwire](https://github.com/VampiricHQ/nightwire/tree/1f8f9a1cb0cbd6b1b312087c76913c7bc4011720/ops/systemd), [Coven](https://github.com/VampiricHQ/coven/tree/a9ed9392311ca465b78fb841cc506ebdde6e2e93/ops/systemd) and [Fangmates](https://github.com/VampiricHQ/fangmates/tree/0344bac72ddd89046e8786c31c244c03a8de9385/ops/systemd) passed `systemd-analyze --user verify`. The packaged releases from Vamp CLI 0.0.1 ran together on IPv4 loopback. The home page, `/up` and `/ready` returned 200 on every start and restart. Each journal and its sibling metadata stayed outside the release. We stopped the services, removed the temporary units and checked all three ports were closed.

## Independent restart tutorials

The [Examples page source](https://github.com/VampiricHQ/vampiric.dev/blob/e5b7c91de9cc85d592d0aa9546c9848979d2cfde/site/pages/examples.html) documents two paths. On December 29, 2026 we replayed each path on Linux x86-64 with Blood 0.0.24. Keep the same browser cookies when restarting and use a fresh profile when changing databases.

| Independent tutorial | After an embedded reopen and after a standalone database restart |
| --- | --- |
| [Nightwire](https://github.com/VampiricHQ/nightwire/blob/5a010e5fbb7238973e2158aba21d5bcda0fff040/test/tutorial_tests.blood) | Sol voted twice for story 42. It stayed first with one vote. |
| [Coven](https://github.com/VampiricHQ/coven/blob/8388b21acce67c0015d8699b1111b36be6ccc1f8/test/tutorial_tests.blood) | Sol went from a 404 to reading Mira’s note 42 after accepting her invitation. Sol could still read the note after restart. |
| [Fangmates](https://github.com/VampiricHQ/fangmates/blob/f03d67304fb030112d0afcb934bdcb42f4c1e72d/test/tutorial_tests.blood) | Mira and Sol kept one match and one note. Ren could not open their conversation. |

Clean Git checkouts verified 18 packages with `blood pkg fetch` and unchanged locks. Each applied four migrations per mode. The real web apps returned 200 on both `/ready` and `/`. The independent test command is `blood test --frozen --engine native test/tutorial_tests.blood`. A first Fangmates run failed because the SQLite fixture compared a boolean column to the number 1. Using the same TRUE literal as the model passed in both Hemocortex modes and SQLite.

We also verified the [Vamp CLI 0.0.2 Linux x64 release](https://github.com/VampiricHQ/cli/releases/tag/v0.0.2) with the published checksum. Its pre-live examples share a 17-package lock. With an empty package cache the installer failed at a frozen check before fetching bsqlite. The [one-time setup](https://github.com/VampiricHQ/vampiric.dev/blob/e5b7c91de9cc85d592d0aa9546c9848979d2cfde/site/pages/examples.html#L83) fetches dependencies from a checksum-verified source archive. Each generated app applied four migrations and had none pending on a second pass. The vote on story 7, friendship and match with a note survived real HTTP and database restarts in both modes.

Site checks passed with 22 native tests, zero lint findings, 40 exported pages and all 15 pinned app source links resolved. Building these static instructions starts no public database or web service.

## Two-reader live views

On December 29, 2026, three [two-profile browser tests](https://github.com/VampiricHQ/web/blob/4078f6e4d177091d2cf69d66cebbaa313a64cfcc/framework/test/browser/live_demo_tests.blood) passed six local workflows. Each app ran twice, once embedded and once against a separate Hemocortex process. The two profiles exchanged roles between runs. Both used Chromium and ChromeDriver 159.0.8154.112 on Linux with scripts disabled. One profile used the desktop layout, the other Chromium's 390 × 844 mobile viewport and touch emulation. These runs did not use an Android or iOS device.

| App and tested revision | Observed in the browser |
| --- | --- |
| [Nightwire](https://github.com/VampiricHQ/nightwire/tree/fc1da3033227d080605d4b6a3fe0ad3181ced513) | No notice for another private board's vote or a rolled-back blank reply. One shared vote changed 0 to 1 with one notice. Reopening a missed comment returned the latest discussion and still one vote. Leaving in another tab ended the old view before the next shared update could appear. |
| [Coven](https://github.com/VampiricHQ/coven/tree/169894855ca0687d55656cf4acbecb59fd07cd78) | A new friend saw one post with one notice. Removing the friendship closed the live view. |
| [Fangmates](https://github.com/VampiricHQ/fangmates/tree/ae10f5613a732087522586f9469d708a27e481cd) | A mutual like revealed the match. A preset note appeared once. Blocking closed the conversation. |

Follow the [build and replay instructions](https://github.com/VampiricHQ/web/blob/4078f6e4d177091d2cf69d66cebbaa313a64cfcc/framework/live/README.md#run-the-two-reader-tests) at these revisions. On a new Blood cache run `blood pkg fetch` in each checkout first. An early Fangmates test hit a duplicate control in the swipe panel. The passing journey selects the always-visible Like button. The app suites separately passed 42, 45 and 53 native tests respectively with PostgreSQL and MySQL enabled. They include an explicit transactional rollback and checks on invalidated permissions, stale forms and expired watches.

**Watch live** opens a read-only page that rechecks session, scope and visible data every two seconds. A change issues a scoped 303 and the browser requests the current page again. Several commits may collapse to one update. A manual link remains available. Reload the last watch after a browser network error. This feature uses the SQL demo builds. The benchmark builds have no live reader traffic. The results establish local behavior only and carry no throughput score.

## Demo expiry and restart

On December 29, 2026, the native app suites passed 131 checks with both PostgreSQL and MySQL opt-ins enabled, zero failures and zero skips. We ran each checkout separately after a parallel attempt failed in each MySQL test during concurrent native builds. The individual results were [Nightwire, 40](https://github.com/VampiricHQ/nightwire/blob/089b56ab8c0f8ffd3c5682e686ff9efc2459da26/test/demo_lifecycle_tests.blood), [Coven, 41](https://github.com/VampiricHQ/coven/blob/993bd98ae86e8e0af999df61919f9314fe3f13c9/test/demo_lifecycle_tests.blood) and [Fangmates, 50](https://github.com/VampiricHQ/fangmates/blob/1cf583471e342adf145fb0791df8606cab47b3a8/test/demo_lifecycle_tests.blood).

For each app, use its PostgreSQL and MySQL guides to create fresh test fixtures, export both sets of test variables, then run `BLOOD_NO_VERDICT_CACHE=1 blood test --frozen --engine native --timeout 430`. The lifecycle test sets private and shared deadlines separately, reopens the journal, aborts a replacement, races cleanup workers and rejects pre-reset forms. The other audience keeps its unexpired data. Repeating cleanup causes no further change.

Each standalone suite also kills its own database child inside an open reset transaction, starts a new process with the same journal and repeats the lifecycle checks. See the [Nightwire](https://github.com/VampiricHQ/nightwire/blob/089b56ab8c0f8ffd3c5682e686ff9efc2459da26/test/standalone_tests.blood), [Coven](https://github.com/VampiricHQ/coven/blob/993bd98ae86e8e0af999df61919f9314fe3f13c9/test/standalone_tests.blood) and [Fangmates](https://github.com/VampiricHQ/fangmates/blob/1cf583471e342adf145fb0791df8606cab47b3a8/test/standalone_tests.blood) launchers. These are local recovery tests. Public demo operations and live audience refresh remain separate work.

## Private sandbox verification

[Nightwire 546db54](https://github.com/VampiricHQ/nightwire/blob/546db54fc169ab94bf478dd2bca1cef8d542e3c1/test/sandbox_tests.blood), [Coven 4abf26a](https://github.com/VampiricHQ/coven/blob/4abf26af5a3aa02e488724a133d1679c692b186e/test/sandbox_tests.blood) and [Fangmates c4ca984](https://github.com/VampiricHQ/fangmates/blob/c4ca984aff86558cdae9241ce901a7e38a474d82/test/sandbox_tests.blood) passed 32, 33 and 41 native tests respectively from clean public checkouts. Both live SQL fixtures were enabled. No tests were skipped. The separate twelve release HTTP and restart cases passed again.

The six new sandbox tests use SQLite and embedded Hemocortex. They keep the same fictional identities and record IDs in two independent browser sessions, replay forms across sessions, follow direct links, reopen twice and check stored rows. Separate votes on story 7, access to post 42 and messages with matching retry keys stay scoped to the intended visitor. These tests exercise HTTP handlers and persisted state. They do not simulate touch input or a rendered browser.

Sharing is off by default. The local opt-in flags are `NIGHTWIRE_SHARED=1`, `COVEN_SHARED=1` and `FANGMATES_SHARED=1`. Do not expose a shared instance publicly while moderation and quotas are still pending.

## Five working app configurations

Clean release builds used [Hemocortex e4fe600](https://github.com/VampiricHQ/hemocortex/tree/e4fe600bb4f5ba5352139a03119ab190c109e952) and [vamp_hemocortex f175c3f](https://github.com/VampiricHQ/vamp_hemocortex/tree/f175c3fa4f2c3822078fd2b5d78f9cb93a18f634). Both Hemocortex modes here use the logical journal. All 100 uncached native tests passed with both PostgreSQL 18.6 and MySQL 8.4.13 enabled. No provider test skipped.

| Public app and MySQL instructions | Native tests | HTTP and restart coverage |
| --- | ---: | --- |
| [Nightwire 3419603](https://github.com/VampiricHQ/nightwire/blob/341960342fdb2070dee13df7be4677913864c1e4/MYSQL.md) | 30 | Votes, ranked pages, comments and nested replies |
| [Coven 0130be1](https://github.com/VampiricHQ/coven/blob/0130be171c9b10519995b37eb39097c6e704ad8e/MYSQL.md) | 31 | Invitations, acceptance, removal and post visibility |
| [Fangmates 981bc22](https://github.com/VampiricHQ/fangmates/blob/981bc22544dcccd76163a840e285fe639e40af1c/MYSQL.md) | 39 | Reciprocal likes, a single match and deduplicated messages |

The standard release executables passed the twelve four-provider HTTP cases below. The separate MySQL comparison binaries exercised the same app routes with private and shared sessions over a private Unix socket. MySQL runs with one worker and one migrator. Its DDL ledger reconciles a table created before the receipt, rejects altered schema and checksums, and verifies binary logging, flush-on-commit, foreign keys and autocommit. The tests bind Unicode and null values, verify duplicate and orphan failures and roll back a two-row write before reconnecting.

The first combined harness used the client's default socket name and failed during fixture setup. The repeat explicitly selected the disposable server's socket. Both external databases used memory-backed storage. These checks establish application behavior across restarts. They give no physical power-loss or comparative performance evidence.

## Application fixtures

The independent [Nightwire](https://github.com/VampiricHQ/nightwire/blob/b816a3fd6d0e6ce6aa1557a1630af27fdf854990/test/a01_tests.blood), [Coven](https://github.com/VampiricHQ/coven/blob/088b569d4a9bbb6c949915c28e99655ce08db551/test/a01_tests.blood) and [Fangmates](https://github.com/VampiricHQ/fangmates/blob/3e39ef6aab991f1974bb59924188efe4e5750071/test/a01_tests.blood) checkouts passed `blood check --frozen`, `blood lint` and `BLOOD_NO_VERDICT_CACHE=1 blood test --engine native -k A01`. Each app uses its own SQLite file, two visitors and the [version 1 seed](workloads.md). The tests run the actual HTTP handler in process, parse forms, submit the selected controls, follow redirects and independently check persisted rows.

Each run prepared twice, rejected a wrong expected member ID, reopened the file and reset disposable data. Two independent runs compared ordered outcomes. Coven’s preparation previously left the reserved cast empty. Its idempotent seed now installs exactly the three members while preserving the published migration checksums.

All 86 application tests passed with the disposable PostgreSQL fixture enabled. The release executables passed all twelve HTTP and restart cases again. The PostgreSQL votes, replies, friendships, posts, matches and message counts matched the earlier verification below.

## Concurrent application checks

The following public checkouts passed frozen dependency checks and lint, then 94 uncached native tests with PostgreSQL 18.6 enabled. The concurrent schedules in this table use SQLite. All checks use fictional accounts.

| App and tested revision | Native tests | Observation |
| --- | ---: | --- |
| [Nightwire 5700542](https://github.com/VampiricHQ/nightwire/blob/5700542b71086e60074795b8ff179c916b4b11ce/test/worker_tests.blood) | 28 | Two concurrent votes for story 42 left one vote and reversed the rank of 7 and 42. A cross-story reply failed without altering either thread. |
| [Coven d22a659](https://github.com/VampiricHQ/coven/blob/d22a6595400e50625886ef441cef3920348a6801/test/independent_readers_tests.blood) | 29 | Independent sessions retained access across an uncommitted removal and rollback. After commit Sol lost access while Mira and Ren retained it. |
| [Fangmates fdefa70](https://github.com/VampiricHQ/fangmates/blob/fdefa70982af827e93defbef843b9a4a82c3c325/test/shared_race_tests.blood) | 37 | Simultaneous likes produced a match before any retry. A retried message remained unique. Ren could neither read nor post to the conversation. |

Fangmates uses native horizontal scrolling for touch previews. Visitors confirm Like or Pass using a button, including from the keyboard. The tests check markup and server behavior. Physical touch input still needs a device check.

All twelve release HTTP and restart cases below passed on these revisions, for 300 journey requests plus 24 readiness checks. Independent PostgreSQL queries confirmed one vote and two comments, one post and one remaining friendship, one match and one message. These runs retain the earlier engine and adapter pins.

## Four configurations per app

The following revisions passed frozen dependency checks, lint and native tests with Blood 0.0.24 on Linux x86-64. Each app was built from its own public checkout. The apps pin the indexed SQL engine and extension below. The later experimental page store is independent of these checks.

| Project | Tested revision | Native tests passed |
| --- | --- | ---: |
| Hemocortex | [1e57883](https://github.com/VampiricHQ/hemocortex/tree/1e578830be1b2e982eafa3c03c0da2ed677e933b) | 42 |
| Vampiric extension | [8c93bde](https://github.com/VampiricHQ/vamp_hemocortex/tree/8c93bdef18e76b78554291e8489727393303f9e9) | 5 |
| Nightwire | [3030882](https://github.com/VampiricHQ/nightwire/tree/3030882f4fa8a54321a126b586b8806503c14fad) | 25 |
| Coven | [4cdb41e](https://github.com/VampiricHQ/coven/tree/4cdb41e5f756b086a49c774c98c1ef73df3a453c) | 25 |
| Fangmates | [304299d](https://github.com/VampiricHQ/fangmates/tree/304299d16db98abffa52d455a6d35d7cb74c1437) | 30 |

The application counts include one opt-in test per project against a new local PostgreSQL 18.6 cluster. Follow each app’s `POSTGRES.md` to enable that test. Offline each suite reports a skip. The databases were on temporary memory-backed storage. The tests include concurrent votes, simultaneous posts and reciprocal likes. The SQL engine’s [fault injection results](crash-evidence.md) cover a separate recovery experiment.

A local Blood runner exercised real two-worker release builds with SQLite, embedded Hemocortex, standalone Hemocortex and PostgreSQL. It kept the session cookie across app restarts, checked the forms and redirects and read the stored state again. Standalone Hemocortex also restarted. PostgreSQL stayed running. All 12 cases passed, with 300 journey requests and 24 readiness checks.

| Workflow | Requests per configuration | Independent PostgreSQL check after restart |
| --- | ---: | --- |
| Nightwire voting and replies | 18 | One vote and two comments |
| Coven post visibility after removing a friend | 27 | One post and one remaining friendship |
| Fangmates mutual likes and retried message | 30 | One match and one message |

The first attempt to repeat the run used two stale executables during compilation. The PostgreSQL preparation step failed in those cases. The final run above used all three completed builds and a new cluster. Finish both the app and `demo_db.main` builds before starting the runner.

At the time of this earlier run, MySQL and MongoDB had separate database-level checks. See the [newer MySQL application checks](#five-working-app-configurations) above. No run described here measures competitive performance.

## First cross-project run

All five public projects were cloned into separate empty directories on Linux x86-64. The table records the specific revisions used for the first successful combined run. Later engine changes require a new run with updated pins.

| Project | Checked revision | Native tests |
| --- | --- | ---: |
| Hemocortex | [1e91371](https://github.com/VampiricHQ/hemocortex/tree/1e913714fc421be1bb62457d39b937dfd7847171) | 35 |
| Vampiric extension | [c890128](https://github.com/VampiricHQ/vamp_hemocortex/tree/c890128fdb74caa48fc939b122a75e6fc558a5e5) | 5 |
| Nightwire | [a7305ae](https://github.com/VampiricHQ/nightwire/tree/a7305aed0e56dcb5ebef03a694d077e5beab7419) | 24 |
| Coven | [28c0d16](https://github.com/VampiricHQ/coven/tree/28c0d165a2bacab138ee7adb376592e7dae31f7d) | 24 |
| Fangmates | [9d8b76d](https://github.com/VampiricHQ/fangmates/tree/9d8b76d3c78a2548326143d8face545d63941768) | 29 |

Use Blood 0.0.24 and its native compiler. From each project run `blood check --frozen`, `blood lint` and `BLOOD_NO_VERDICT_CACHE=1 blood test --engine native`. No test skipped in this run. Each app vendors its generated Vampiric Web 0.0.1 dependencies. Its generator receipt records the exact template inputs by digest.

## Repeat the application checks

For each app, follow its README to build the native binary and `demo_db.main`. Use separate files and HTTP ports. On a new embedded file `db prepare` applied two migrations and a second invocation applied zero. Each app’s standalone tests build the server from locked dependencies, bind an ephemeral loopback port and start a private session.

A separate HTTP harness ran two-worker release builds on SQLite, embedded Hemocortex and standalone Hemocortex. All nine cases passed twice, including shutdown and restart with the same stored state. Each run checked 225 journey requests and 18 readiness responses.

- Nightwire preserved a single vote after replay, stable ranking and nested replies.
- Coven revoked Sol’s feed and direct access while preserving Ren’s access.
- Fangmates opened one conversation, stored one retried message and denied a third reader.

These are local functional checks with fictional fixtures. They exclude browser rendering, public hosting, enforced CPU and memory profiles and competitive performance scoring.

## Adapter and transaction receipts

[Adapter 021dea9](https://github.com/VampiricHQ/vamp_hemocortex/tree/021dea939878d11ec9e56429d6c01ef8810e2a90) passed ten native tests with engine 36de8ee. The same bound queries returned nullable text, apostrophes, UTF-8, booleans, large integers, bytes and RETURNING rows on both embedded stores and over TCP. Oversized results failed before publishing effects. When an applied commit lost its reply, the wrapper preserved the caller’s operation ID and returned a non-retryable connection error. The three-attempt retry helper ran the application callback once.

[Adapter d6e968a](https://github.com/VampiricHQ/vamp_hemocortex/tree/d6e968a673444be302f02934e3fae859900c0ea7) pins the optimized engine at fe67d89. All 14 tests passed with the normal test command and the native engine. An interruption before ledger insertion rolled back the schema. Reapplying a migration made no changes. Nested rollback discarded queued topics. The receipt survives a fresh open so a replay can return the stored response. Event delivery claims are at most once. A crash after a claim can leave the notification undelivered.

## Native MongoDB models

The following isolated packages each passed 3/3 tests with a separate disposable single-member MongoDB 8.0 replica. They use Blood 0.0.24, libmongoc2 and libbson2 2.5.5 and include the licensed connector snapshot. The launchers check replica identity, majority reads, journaled majority writes and disabled retryable writes. Each uses a fresh pool to verify the result. The temporary storage validates transaction behavior only.

| Model | What the live fixture checks |
| --- | --- |
| [Nightwire](https://github.com/VampiricHQ/nightwire/tree/5f4dd4a93c2742e842fc3e9961edf0e295928862/mongodb) | Tied ranks, rollback, idempotent voting and comment ancestry |
| [Coven](https://github.com/VampiricHQ/coven/tree/4881238bd7f581002ec5791186ab271b1e1a9801/mongodb) | Friendship removal, withdrawn post visibility, rollback and isolated spaces |
| [Fangmates](https://github.com/VampiricHQ/fangmates/tree/50eab0a4c72cb47816d9316e886b2b8f76e8cbac/mongodb) | Two simultaneous likes, one stored match, replay, blocking and rollback |

Run `(cd mongodb/replica && blood run replica.main --frozen)` from each checkout with the native dependencies in place and a local Docker image named `mongo:8.0`. Each app's MongoDB README lists the exact requirements. These are native model checks. The subsequent [18-case release suite](#eighteen-application-journeys) also exercised all three MongoDB workflows over HTTP.

## Moderated local playgrounds

| Checkout | Native cases | Controls |
| --- | ---: | --- |
| [Nightwire 6a70da2](https://github.com/VampiricHQ/nightwire/blob/6a70da2bf97f4c5c4e1bd0370b9db72e1be290e5/PLAYGROUND.md) | 35 | Shared story replies, reporting, hiding and block lists |
| [Coven 7ecd1e3](https://github.com/VampiricHQ/coven/blob/7ecd1e3c2bdee65b9917eb753aaa677989497c97/PLAYGROUND.md) | 36 | Post audience, friendship withdrawal and moderation |
| [Fangmates 09a698f](https://github.com/VampiricHQ/fangmates/blob/09a698fa7a8de1ee60b38b8902e52c9606f91123/PLAYGROUND.md) | 44 | Mutual matches, preset greetings, reports and blocked contact |

From clean public revisions with disposable PostgreSQL 18.6 and MySQL 8.4.13 enabled, all 115 tests passed natively with no skips. A separate private-session runner exercised all 12 combinations of three apps with embedded Hemocortex, standalone Hemocortex, SQLite and PostgreSQL. It checked the resulting pages again after restart. PostgreSQL readback showed one vote and two replies, one post and one friendship, and one match and one message. MySQL exercised real HTTP in the native suites.

The first harness attempts omitted a PostgreSQL playground fixture and expected two migrations. The revised harness provisions a distinct database for the playground case and requires the third migration. Every case above used a new database. Hosts must explicitly opt in and configure a separate moderator key. The operator can pause the playground separately from private mode. Public shared hosting remains closed.

## Generated Vampiric provider

V03 was verified in the local Vampiric Web working tree based on
`6358b3f12ecaee5fc05bef94d78c4d011d2a7100`, with the [adapter at 80f44d0](https://github.com/VampiricHQ/vamp_hemocortex/tree/80f44d0c6e953e8eaf6f032cc5328f6141d9adb7) and the [journal engine at 860d7cd](https://github.com/VampiricHQ/hemocortex/tree/860d7cdb43cec4db24e9a4a384fb1182da647bab).
The [Vamp CLI 0.0.2 generator](https://github.com/VampiricHQ/cli/blob/v0.0.2/generate/hemocortex.blood)
includes the provider templates for `vamp new garden --full-stack --hemocortex --no-wasm`.
Check `vamp version` and `vamp help new` for the installed version and available options.

The tested native provider smoke case generated an opt-in full-stack app,
generated a Post scaffold twice, prepared the database twice, seeded from the
CLI and ran two HTTP workers. It exercised readiness, editor submission,
a read from a distinct worker, restart, a named count task and the job list
against both embedded and standalone targets. A second embedded owner was
refused. An independent client could query server status. Invalid endpoints
failed without creating an SQLite file. The unmodified SQLite generation
smoke case also passed. The generator preserves SQLite as the default.
Normal requests use a restricted application layer. The server itself has
no user authentication or role isolation. Keep it on trusted loopback.

The original smoke test ran from that framework workspace with
`VAMP_TEST_HEMOCORTEX_SERVER=/absolute/path/to/hc_server blood test --engine native test/provider_smoke_tests.blood`.
The test builds its own CLI and puts the app and its databases in a temporary
directory. The CLI installation, help, generation and database checks passed
32 native cases with the local Git installation check enabled. Both sets of
adapter tests passed 14/14.

## Installing the adapter and examples

The [experimental v0.0.1 adapter](https://github.com/VampiricHQ/vamp_hemocortex/tree/v0.0.1) resolves to `80f44d0c6e953e8eaf6f032cc5328f6141d9adb7` and pins the engine and client to `860d7cdb43cec4db24e9a4a384fb1182da647bab`. Follow the [installation guide](https://github.com/VampiricHQ/vamp_hemocortex/blob/0292f1329c5fe9a8958b402a3f156f5e102b51f5/README.md#add-to-an-existing-project). Both test engines passed all 14 adapter tests from a fresh public clone.

### Released CLI

On December 30, 2026 we checked the [Vamp CLI 0.0.2 Linux x64 archive](https://github.com/VampiricHQ/cli/releases/tag/v0.0.2) against the published SHA-256 digest `a1f81696925f6f5dded06adb62a7fc262a8db6bebb36e8f33e64f5824fc214ae`. We used that executable with Blood 0.0.24 in a fresh directory. The machine’s installed CLI remained at 0.0.1. Its `vamp docs hemocortex` referenced adapter `f175c3f`, and its `vamp help new` omitted both `--hemocortex` and `--example`.

To repeat the installation, put the extracted release’s `bin` directory first on the current shell’s `PATH` and verify that `vamp version` prints `vamp 0.0.2`.

```sh
vamp new garden --full-stack --no-wasm --json
cd garden
vamp add hemocortex --dry-run --json
vamp add hemocortex --json
vamp check --lint
vamp test
```

The preview and installation listed the same four changes. The CLI pinned the tagged adapter revision in `package.blood` and `package.lock`, added grants for the engine and client to `workspace.blood` and created `app/services/vamp_hemocortex.blood`. The application still opened SQLite. The starter accepts a separate embedded path or a trusted loopback endpoint. The check covered 15,474 definitions with zero lint findings. All 12 app tests passed.

The release also accepted dry runs for `vamp new garden --full-stack --hemocortex --no-wasm` and all three [pinned examples](https://github.com/VampiricHQ/cli/blob/v0.0.2/generate/examples.blood). See the [restart tutorials](#independent-restart-tutorials) for the full example runs and the one-time dependency fetch on an empty cache. The [later independent app builds](https://github.com/VampiricHQ/vampiric.dev/tree/22f4d297b65753224447ad0f7769c43091c42597/benchmarks/database/results/writer-v1) use adapter `9d7a2ff` and engine `7ccfb44`.

### Development CLI and package checks

Blood refused the initial package command when the transitive grants were missing and left the application unchanged. With both grants in place first, a fresh full-stack consumer installed the tag and passed all 12 native tests. The development CLI also accepts the verified tag and matching commit together. Adding the starter twice preserved the hashes of the package manifest, lockfile, workspace and main source. A different tag or stale resolution fails.

The local Vampiric CLI based on `6358b3f12ecaee5fc05bef94d78c4d011d2a7100` installed the [three pinned app revisions](../bench/journeys/) outside the source trees. It checked each downloaded archive digest before extraction, kept each package name, and matched 608 original files across the three checkouts. Offline previews, repeated installs, local edit conflicts, unavailable sources and corrupt archives are covered by the CLI tests. The application default control prepared a SQLite file.

The generated apps ran the same HTTP forms in both modes. Changing the development target selected an embedded journal or a loopback server while keeping the testing target separate. Each app applied four migrations, then zero on restart. Repeating the requests with the same cookie and checking the journal boundary passed in both modes. Nightwire used 22 requests per mode, Coven 29 and Fangmates 33.

The local website build produced 40 pages and both test engines passed all 20 checks, including the order of permissions and the tagged package command. The [published catalog](https://github.com/VampiricHQ/vampiric.dev/blob/22f4d297b65753224447ad0f7769c43091c42597/site/ecosystem/catalog.json#L129) lists the v0.0.1 adapter. Its [guide](https://vampiric-web.voxel-north-technologies-inc.workers.dev/ecosystem/hemocortex/) covers direct package installation with Blood.

## Application checks with journal version 2

| Application | Public revision | Native tests passed |
| --- | --- | ---: |
| Nightwire | [cf3f4c3](https://github.com/VampiricHQ/nightwire/tree/cf3f4c3314bd0bc1f29e4f82d24cb9750ce25642) | 39 |
| Coven | [33a3018](https://github.com/VampiricHQ/coven/tree/33a30180aace2123883c55f78f766579a411d53e) | 40 |
| Fangmates | [981faef](https://github.com/VampiricHQ/fangmates/tree/981faef537284ad8bd0698fb66dbc705b7d86fe2) | 49 |

The three independent app checkouts share the adapter and engine revisions
above. With PostgreSQL 18.6 and MySQL 8.4.13 enabled, all 128 native tests
passed with zero skips. These versions include migration 004 for rotating
isolated demo generations. The [A07 application matrix](../bench/journeys/)
later exercised all six configurations on newer revisions.

The first rerun of the separate HTTP harness rejected new journals because
its file check required version 1. The updated check requires the version 2
header, exactly one canonical empty marker, the expected magic, a valid
checksum and a committed offset matching the closed journal. All 12 local
HTTP and restart journeys then passed across embedded and standalone
Hemocortex, SQLite and PostgreSQL. Independent PostgreSQL reads found one
vote and two comments, one post and one friendship, one match and one message.

Nine separate one-second controls paired each application with SQLite,
Hemocortex embedded and Hemocortex server, with the application group
limited to one CPU and 536,870,912 bytes and swap disabled. All 90 scheduled
actions succeeded, every final state passed and no timeouts, retries or
memory events were reported. These small functional checks cannot establish
sustained capacity or qualify for the full application benchmarks.

## Framework provider parity

V04 used the local framework checkout described above, Blood 0.0.24 and
PostgreSQL 18.7. The combined SQLite, PostgreSQL, journal and Hemocortex
command passed 13/13 native tests with no refusals or skips. The opt-in
Hemocortex fixture generated a disposable app and required four complete
nested native cases, two per mode. An absent or partial verdict is rejected.

The same adapter assertions covered generated IDs, exact 64-bit values,
unique and foreign-key checks and nested writes. The Post model returned
7 then 42 for tied titles. Withdrawing post 7 removed it from both count
and detail. Nested rollback preserved the outer change, outer rollback sent
no event, and after-commit observers saw the committed state. Both modes
reconnected and checked the rows again. A first fixture failed compilation
when a savepoint was inlined. A named helper preserved the assertions.
The separate engine tests cover process death.

The live command from the edited framework workspace was

```sh
VAMP_TEST_PG=1 VAMP_TEST_HEMOCORTEX_SERVER=/absolute/path/to/hc_server \
  BLOOD_NO_VERDICT_CACHE=1 blood test --engine native --frozen \
  web/database_pg_tests.blood web/database_tests.blood \
  journal/test/query_tests.blood journal/test/transaction_tests.blood \
  test/hemocortex_tests.blood
```

## Version 1 copy checks

The [offline copy](format.md#offline-copy-from-version-1) was exercised
on the previous benchmark build's first embedded database with 73 commits.
The new copy returned the expected values for all 1,024 keys and both
original file checksums stayed unchanged. A comparison of the frame region
after the 16-byte header found no differences.

With the three local demo owners active, each copy attempt failed before
creating its destination. After stopping each process, we copied its
closed journal, checked the original pair's SHA-256 digests, compared every
frame, prepared the new database twice with zero pending migrations and
restarted the matching application on the copy. Every readiness and home
request returned HTTP 200. These are local fictional fixtures. They do
not constitute a production restore or upgrade qualification.
