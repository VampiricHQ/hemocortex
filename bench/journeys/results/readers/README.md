# Local app checks after the duplicate vote fix

On 30 December 2026, all three public apps ran against the [same Hemocortex revision](https://github.com/VampiricHQ/hemocortex/tree/bc7a0a4cf82acad02de6f2f0d74998df6f2be4f8) through the [Vampiric adapter](https://github.com/VampiricHQ/vamp_hemocortex/tree/6f7f7bc57bc3c814ec057a7799df56be6ad95093). Each app runs on your own machine. Follow its setup guide to try it with embedded Hemocortex or a local server.

| Run locally | Tested app source | Requests per journey in each mode | Last restored transaction | Records |
| --- | --- | ---: | ---: | ---: |
| [Nightwire](https://github.com/VampiricHQ/nightwire#run-locally) | [ff27be3](https://github.com/VampiricHQ/nightwire/tree/ff27be39cc319b32bd52173f5ff9b0729e2fdfa6) | 22 | 11 | 21 |
| [Coven](https://github.com/VampiricHQ/coven#run-locally) | [7144c13](https://github.com/VampiricHQ/coven/tree/7144c139775facdbed5b4227eb338073d9757c7d) | 29 | 13 | 15 |
| [Fangmates](https://github.com/VampiricHQ/fangmates#run-locally) | [7b1f66f](https://github.com/VampiricHQ/fangmates/tree/7b1f66ffbfaf8be6d21642c2a85367036cbddf14) | 33 | 15 | 20 |

All six [browser runs](browser.csv) verified the saved data after restarting the app and used keyboard and touch input in Chromium. The separate [Fangmates race](pairs.csv) checked simultaneous reciprocal likes and a message after restart in 29 requests per mode. These counts refer to the scripted HTTP checks. Browser actions run separately.

The [offline backup checks](../../RESTORE.md) restored all three journals twice. In each run the embedded app read the restored data first, then a server read the same files. Both the [app's bundled server](restore.csv) and the [independently built server](standalone.csv) preserved the commit markers and journal bytes. Each duration is a single observation. The [performance comparison](../../../../spec/performance.md) held the app binary fixed and measured a different set of runs.

All three apps also passed `vamp check` and `vamp lint`. The ordinary test runs passed 43 of 45 Nightwire cases, 45 of 47 Coven cases and 54 of 56 Fangmates cases. Each skipped two opt-in cases. Rerunning `test/postgres_tests.blood` and `test/sql_providers_tests.blood` with fresh local PostgreSQL 18.6 and MySQL 8.4.13 fixtures passed three of three per app, including both skipped cases. This is a focused check of the updated dependencies. The [earlier six-configuration recovery study](https://github.com/VampiricHQ/vampiric.dev/tree/32aee2c2172b7ba8baca4eb289979621f5925fd7/benchmarks/database/results/qualification-v1/) used its own pinned revisions.

## Audit the archive

From the Hemocortex root, verify the files and run the [journey](../../evidence_tests.blood) and [restore](../../restore_tests.blood) tests. The tests also reject mixed app versions, missing modes and altered journal sizes.

```sh
(cd bench/journeys/results/readers && sha256sum -c SHA256SUMS)
(cd bench/journeys && blood test --frozen && blood test --frozen --engine native)
```

## Reproduce on Linux x86-64

Use Blood 0.0.24 with its native compiler, Git, Chromium and matching ChromeDriver on PATH, and the [MySQL development dependencies](https://github.com/VampiricHQ/nightwire/blob/ff27be39cc319b32bd52173f5ff9b0729e2fdfa6/MYSQL.md) needed to link the runner. This run used Chromium and ChromeDriver 159.0.8154.112. No external database is needed for the following Hemocortex checks. Use a full Git checkout of Hemocortex. Start at its root in Bash and keep the same shell.

```sh
set -eo pipefail
umask 077
work=$(mktemp -d)
export TMPDIR="$work"
apps="$work/apps"
mkdir "$apps" "$work/engine" "$work/journeys"
git clone https://github.com/VampiricHQ/nightwire.git "$apps/nightwire"
git -C "$apps/nightwire" checkout --detach ff27be39cc319b32bd52173f5ff9b0729e2fdfa6
git clone https://github.com/VampiricHQ/coven.git "$apps/coven"
git -C "$apps/coven" checkout --detach 7144c139775facdbed5b4227eb338073d9757c7d
git clone https://github.com/VampiricHQ/fangmates.git "$apps/fangmates"
git -C "$apps/fangmates" checkout --detach 7b1f66ffbfaf8be6d21642c2a85367036cbddf14
for app in nightwire coven fangmates; do
  (cd "$apps/$app"
   blood pkg fetch
   mkdir -p tmp
   blood build demo_db.main --frozen --release -o tmp/demo_db
   blood build "$app.main" --frozen --release -o "tmp/$app")
done

git archive bc7a0a4cf82acad02de6f2f0d74998df6f2be4f8 | tar -x -C "$work/engine"
(cd "$work/engine"
 blood build hc_maintain_cli.main --frozen --release -o "$work/maintain"
 blood build hc_server.main --frozen --release -o "$work/server")
```

Build the runner from the source used for this check. Select the same browser library and engine as the apps in the disposable copy. The original checkout keeps its historical dependency versions.

```sh
git archive 58f4a54a943be219b125a3d1635baffe0f7e3f2e:bench/journeys | tar -x -C "$work/journeys"
cd "$work/journeys"
sed -i \
  -e 's/860d7cdb43cec4db24e9a4a384fb1182da647bab/bc7a0a4cf82acad02de6f2f0d74998df6f2be4f8/g' \
  -e 's/6358b3f12ecaee5fc05bef94d78c4d011d2a7100/025a6d850575a88abae239790e97b05513556815/g' package.blood
blood pkg lock
blood build db_smoke.main --release --frozen -o "$work/check"
for app in nightwire coven fangmates; do
  for mode in embedded server; do
    "$work/check" "$app" "$apps/$app" "$mode" - --browser
  done
done
for mode in embedded server; do
  "$work/check" fangmates "$apps/fangmates" "$mode" - --race
done
"$work/check" --restore "$apps" "$work/maintain"
"$work/check" --restore "$apps" "$work/maintain" "$work/server"
```

[Binary digests](binaries.sha256) are relative to `$apps`. All three app lock files had SHA-256 `78e69c769099f0f4b1be5a9db114d707c64ec3fc0128774ff182937713003789`. The runner lock digest was `591165efba1ce6367a278a8760fc8a6523b1d527a83521b5e1da92c8fa39f943`. Local toolchains can produce different binaries.

| Tool | SHA-256 of the measured build |
| --- | --- |
| Journey runner | `94cdd418dc8c92514a5dad1f10c44ff92b0551d751fb10c445e8304cc064d37a` |
| Maintenance | `d3d06899ed8e46b01276a3e9e6717c0798156f29ecad5296f6d7b01265a8c506` |
| Standalone server | `bd304eec7b286d13a1799c2f71030da774e418bac6919480f38619e45f94bc8e` |
