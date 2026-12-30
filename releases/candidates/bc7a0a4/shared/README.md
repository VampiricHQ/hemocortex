# Run the demos on your own machine

Start with the **Run locally** links below. Git and Blood 0.0.24 are enough for the embedded walkthroughs. Each guide also shows how to start a separate Hemocortex server on loopback. The applications use fictional profiles. There is no hosted demo.

| Run locally | What two readers saw | Tested source |
| --- | --- | --- |
| [Nightwire](https://github.com/VampiricHQ/nightwire#run-locally) | A private vote produced no peer update. A shared vote changed the score once. A reconnect recovered a missed reply. Leaving in another tab closed the old view. | [ff27be3](https://github.com/VampiricHQ/nightwire/tree/ff27be39cc319b32bd52173f5ff9b0729e2fdfa6) |
| [Coven](https://github.com/VampiricHQ/coven#run-locally) | Accepting an invitation let a friend read a new post. Removing the friend stopped the live view. | [7144c13](https://github.com/VampiricHQ/coven/tree/7144c139775facdbed5b4227eb338073d9757c7d) |
| [Fangmates](https://github.com/VampiricHQ/fangmates#run-locally) | A second like revealed the match. One reader saw the other's greeting. Blocking closed the conversation. | [7b1f66f](https://github.com/VampiricHQ/fangmates/tree/7b1f66ffbfaf8be6d21642c2a85367036cbddf14) |

## What passed on 30 December 2026

All **12 local HTTPS runs** passed on Linux x86-64. Each [browser test](https://github.com/VampiricHQ/web/blob/aeac42496efa2bf0e000918a55ffff6d72b2276d/framework/test/browser/live_demo_tests.blood) runs one app embedded and then against a separate database process. We ran the three tests on the [candidate executables](../manifest.json) and again on the three Vamp release packages. The [test output](results.txt) therefore shows two groups of three tests. No performance measurements enter these results.

Each run used two web workers, an empty database and separate Chromium profiles with scripts disabled. Desktop and touch-emulated readers swapped roles between modes. The local [HTTPS proxy](https://github.com/VampiricHQ/web/blob/aeac42496efa2bf0e000918a55ffff6d72b2276d/framework/test/browser/demo_proxy_tests.blood) checked health and readiness, denied the editor and moderator paths and served a session cookie with Secure and HttpOnly. The first reader returned to a private view and reset it.

The source suites passed **40 focused tests and five restart tutorials**. They exercised shared access, moderator actions, private isolation, interrupted resets, storage outages and recovery. They ran moderation checks directly against the applications, including embedded and standalone Hemocortex. Six framework checks passed separately. These tests use disposable local data. They leave physical devices, public network operation and sustained capacity untested.

## Check the builds

Blood's `--release` flag optimizes the direct builds in the three READMEs. The [Vamp packaging step](https://github.com/VampiricHQ/cli/blob/840724acad5491ccf1eada8c7f769e602e70a02b/release.blood#L74-L113) sets `RELEASE_BUILD` in a staging copy to disable local editing. Our initial comparison of those packages with the direct builds failed for all three executables. We kept the two sets separate and checked each against its own manifest. The locks and launchers matched across both.

The [input checksums](inputs.sha256) include the locks, launchers, six programs, package manifests and web assets. The [verifier test](../../../0.0.1/verify/verify_tests.blood) checks the direct hashes against the trusted candidate and the package hashes against [Nightwire](nightwire.json), [Coven](coven.json) and [Fangmates](fangmates.json). Substituting Nightwire's packaged hash for its direct hash in a disposable copy made that test fail.

## Repeat the full check

Use Bash on Linux x86-64 from a Hemocortex checkout containing this directory. The full test also used Vamp 0.0.1, bjq, Chromium and ChromeDriver 159.0.8154.112, OpenSSL, NSS certutil, curl and local Docker with the pinned HAProxy image. See the [browser setup](https://github.com/VampiricHQ/web/blob/aeac42496efa2bf0e000918a55ffff6d72b2276d/framework/live/README.md#replay-packaged-releases-behind-local-https) for the temporary certificate and loopback setup. The Web checkout below supplies the test runner. App dependencies stay pinned by each lock.

```sh
set -euo pipefail
umask 077
proof="$PWD/releases/candidates/bc7a0a4/shared"
(cd "$proof" && sha256sum -c SHA256SUMS)
(cd releases/0.0.1/verify && blood test --frozen --engine native -k 'local HTTPS inputs')
work=$(mktemp -d)
mkdir "$work/apps" "$work/bundles"
export BLOOD_NO_VERDICT_CACHE=1
for app in nightwire coven fangmates; do
  rev=$(bjq -r ".apps[] | select(.name == \"$app\") | .revision" "$proof/../manifest.json")
  git clone "https://github.com/VampiricHQ/$app.git" "$work/apps/$app"
  (
    cd "$work/apps/$app"
    git checkout --detach "$rev"
    blood pkg fetch
    git diff --exit-code -- package.lock
    blood check --frozen
    blood lint --frozen
    blood test --frozen --engine native test/{sandbox,playground,demo_lifecycle,live_demo,standalone,release_demo}_tests.blood
    blood test --frozen --engine native test/tutorial_tests.blood
    mkdir -p tmp
    blood build demo_db.main --frozen --release -o tmp/demo_db
    blood build "$app.main" --frozen --release -o "tmp/$app"
    cp "tmp/$app" tmp/live_app
    vamp build --release --json > "$work/$app-build.json"
    binary=$(bjq -r '.data.binary' "$work/$app-build.json")
    bundle="$work/bundles/$app"
    cp -R "$(dirname "$(dirname "$binary")")" "$bundle"
    cmp "$bundle/release.json" "$proof/$app.json"
    mkdir "$bundle/tmp"
    cp tmp/demo_db "$bundle/tmp/"
    ln -s "../bin/$app" "$bundle/tmp/live_app"
  )
done
(cd "$work" && sha256sum -c "$proof/inputs.sha256")
```

Use a regular file for `tmp/live_app` in each source tree. An initial Coven tutorial invocation refused a symlink there before any tests ran. A regular copy with the same hash let the suite run. The separate package directories are outside Blood's source tree.

```sh
git clone https://github.com/VampiricHQ/web.git "$work/web"
git -C "$work/web" checkout --detach aeac42496efa2bf0e000918a55ffff6d72b2276d
docker pull haproxy@sha256:eafff59d618230cbbfac285637a1d4e8320b44f36d5fafde41926e86b2bb126e
(
  cd "$work/web/framework"
  blood check --frozen
  blood lint --frozen
  blood test --frozen --engine native live/live_tests.blood browser/refresh_tests.blood test/browser/demo_proxy_tests.blood
  for group in bundles apps; do
    VAMP_LIVE_ROOT="$work/$group" VAMP_LIVE_HTTPS=1 \
      blood test --frozen --engine native test/browser/live_demo_tests.blood
  done
)
(cd "$work" && sha256sum -c "$proof/inputs.sha256")
```

Remove the disposable `$work` directory after checking the output. Keep the [opt-in decision](../decision.md) separate from any future performance results.
