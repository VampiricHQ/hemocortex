# Six database configurations, three Vampiric applications

[Restore the three applications from offline backups](RESTORE.md) and check the same committed data first in embedded mode and then through the standalone server.

[18 private journeys](results/matrix.csv) and [six separate reciprocal-like races](results/pairs.csv) passed on December 29, 2026. [Three additional builds](results/workers.csv) identify the worker that wrote and the worker that read a committed change. These local checks establish application behavior. For single-operation latency see the [separate comparison](../preview/).

| Release build | Nightwire | Coven | Fangmates | Reciprocal likes |
| --- | --- | --- | --- | --- |
| Hemocortex 0.0.1 embedded, journal v2 | Pass | Pass | Pass | Pass |
| Hemocortex 0.0.1 loopback server, journal v2 | Pass | Pass | Pass | Pass |
| SQLite 3.55.0 | Pass | Pass | Pass | Pass |
| PostgreSQL 18.6 | Pass | Pass | Pass | Pass |
| MySQL 8.4.13 | Pass | Pass | Pass | Pass |
| MongoDB 8.0.40 | Pass | Pass | Pass | Pass |

The [initial matrix](results/initial.csv) includes one failed run on [Nightwire 7a27395](https://github.com/VampiricHQ/nightwire/tree/7a2739522652cdd7912cf3377f2787e49ebd5112). Two requests to vote on story 42 returned 303 and 409. Four immediate attempts could end before the other MongoDB transaction committed. [The correction](https://github.com/VampiricHQ/nightwire/commit/089b56ab8c0f8ffd3c5682e686ff9efc2459da26) spaces retries after definite write aborts, retains the error on an uncertain commit and tests sixteen fresh boards. We repeated the full matrix with the original requirement of two redirects and one stored vote.

## What ran

Each `start` row records the application, mode, Git revision, database version and fixture before the first HTTP request. Each `pass` row gives the number of HTTP requests excluding readiness checks and browser automation, followed by the restart, verification and input checks. A failure or a missing pair of rows leaves the case open.

* [Nightwire](https://github.com/VampiricHQ/nightwire/tree/089b56ab8c0f8ffd3c5682e686ff9efc2459da26) ran 22 requests per private fixture. Sol votes twice on two sockets, repeats the vote, sees story 42 move above 7 and adds a reply under its parent. A cross-story reply must fail with 422. The browser also publishes a link as Mira and verifies the title, URL and author after reload.
* [Coven](https://github.com/VampiricHQ/coven/tree/993bd98ae86e8e0af999df61919f9314fe3f13c9) ran 29 requests. The requester cannot accept an invitation. When Sol sends two accepts, exactly one succeeds. A private post goes from hidden to visible to hidden on both the feed and the direct link. Ren keeps access. An aborted SQL removal of Ren’s friendship restores the original row. The [MongoDB fixture](https://github.com/VampiricHQ/coven/tree/993bd98ae86e8e0af999df61919f9314fe3f13c9/mongodb) separately checks visibility across rollback.
* [Fangmates](https://github.com/VampiricHQ/fangmates/tree/1cf583471e342adf145fb0791df8606cab47b3a8) ran 33 requests. It rejects a self-like, hides a one-sided like, creates one match, accepts two simultaneous submissions of the same message once, and denies Ren both reading and posting. The [separate race](race.blood) uses three independent cookies and 29 requests per backend. Both participants read the same match **before** replaying either like. Mira sends one note and both read it after restart. The SQL probe aborts a reciprocal like and match for a second pair and verifies only the original like survives. The [native MongoDB test](https://github.com/VampiricHQ/fangmates/blob/1cf583471e342adf145fb0791df8606cab47b3a8/mongodb/test/mongo_store_tests.blood) covers that rollback separately.

The [runner](trial.blood) prepares each empty store twice, checks the actual backend, and runs the same [HTTP actions](journeys.blood) before and after restarting the app with the original cookie. It reads SQL state via [independent connections](database.blood) or a new MongoDB verification process. The server case also checks a separate client while the application is running, drops a connection after an uncommitted delete, checks the original rows and reacquires the writer lock. The standalone Hemocortex process restarts on the same files. PostgreSQL, MySQL and MongoDB remain running across the application restart.

The [browser check](browser.blood) runs in a new private session after direct readback. Chromium and ChromeDriver 159.0.8154.112 send WebDriver keys and touch taps. The first and last page must fit 390 CSS pixels in a 390 × 844 emulated viewport. The browser verifies its own rendered results. This does not measure physical-device gestures or browser throughput.

Two independent sockets send requests before either response is read. The MySQL comparison app uses a single worker and can serialize the pair. The other builds use two workers. For the [worker check](workers.blood), a disposable clone adds a response header with the worker ID. A different worker must read the saved reply, accepted post or match. Ordinary builds reject unexpected worker headers. A [negative control](smoke_tests.blood) opens a genuine SQLite store named `wrong.hcx` and verifies that the Hemocortex format check rejects it.

## Reproduce on Linux x86-64

Use Blood 0.0.30 with its native compiler, Git, Chromium and matching ChromeDriver on PATH, the MySQL connector dependencies in the [app guide](https://github.com/VampiricHQ/nightwire/blob/089b56ab8c0f8ffd3c5682e686ff9efc2459da26/MYSQL.md), and the MongoDB C driver and BSON development libraries (tested with 2.5.5). For a nonstandard library directory set `LIBRARY_PATH`, `LD_LIBRARY_PATH` and `LD_RUN_PATH`. Build from clean sources. The runner verifies the checkout revision and tracked state. It cannot infer the provenance of arbitrary prebuilt executables.

Run from the Hemocortex root. Keep the same shell for the following commands.

```sh
set -eu
mkdir -p tmp
apps=$(mktemp -d "$PWD/tmp/parity-XXXXXXXX")
git clone https://github.com/VampiricHQ/nightwire.git "$apps/nightwire"
git clone https://github.com/VampiricHQ/coven.git "$apps/coven"
git clone https://github.com/VampiricHQ/fangmates.git "$apps/fangmates"
git -C "$apps/nightwire" checkout --detach 089b56ab8c0f8ffd3c5682e686ff9efc2459da26
git -C "$apps/coven" checkout --detach 993bd98ae86e8e0af999df61919f9314fe3f13c9
git -C "$apps/fangmates" checkout --detach 1cf583471e342adf145fb0791df8606cab47b3a8
for app in nightwire coven fangmates; do
  (
    cd "$apps/$app"
    mkdir -p tmp
    blood check --frozen
    blood lint --frozen
    blood build "$app.main" --release --frozen -o "tmp/$app"
    blood build demo_db.main --release --frozen -o tmp/demo_db
    blood build mysql_demo.main --release --frozen -o tmp/compare
    blood run mongodb/http/build/main.blood -- --release
  )
done
(cd "$apps/fangmates" && blood run mongodb/http/build/main.blood -- --race --release)
(cd bench/preview/replica && blood build replica.main --release --frozen -o ../../../tmp/init_replica)
init="$PWD/tmp/init_replica"
cd bench/journeys
mkdir -p tmp
blood check --frozen
blood lint --frozen
blood test --frozen
BLOOD_NO_VERDICT_CACHE=1 blood test --frozen --engine native
blood build db_smoke.main --release --frozen -o tmp/journeys
```

The following commands use the local Linux Docker daemon at `/var/run/docker.sock`. Have `postgres:18`, `mysql:8.4` and `mongo:8.0` already available. [Recorded image digests](results/images.txt) identify the exact images. Each invocation creates fresh containers with disposable data and checks shutdown. PostgreSQL and the unauthenticated single-member MongoDB replica use ephemeral IPv4 loopback ports. MySQL has networking disabled and uses a socket below a private temporary directory. Run only on a trusted development machine. Do not expose the clients or fixtures to other users. A force-killed runner can leave its own containers behind.

```sh
tmp/journeys --matrix "$apps" "$init"
tmp/journeys --pairs "$apps" "$init"
tmp/journeys nightwire "$apps/nightwire" embedded - --workers
tmp/journeys coven "$apps/coven" embedded - --workers
tmp/journeys fangmates "$apps/fangmates" embedded - --workers
```

For a single local case use `tmp/journeys nightwire "$apps/nightwire" server - --browser`. The modes `embedded`, `server` and `sqlite` get new temporary files. The two suite commands handle external credentials and disposable services. Never point them at existing data. The separate MongoDB race executable lacks moderation and is limited to this local exercise. The private comparison builds do not establish support for public shared playgrounds.

The original HTTP helpers and form journeys are adapted from the Vampiric website harness under its [MIT license](LICENSE). The [vendored browser runner](vendor/README.md) is pinned to Vampiric Web `6358b3f` with the Blood 0.0.27 `tls.Tls` provide. SQL dependencies are pinned in [package.lock](package.lock).
