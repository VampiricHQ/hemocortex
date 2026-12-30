# Hemocortex candidate bc7a0a4 on Ubuntu 26.04.1

On 2026-12-30, two fresh Ubuntu containers each passed six application journeys. Both recovered the same JSON bytes as the reference fixture. Each verifier reported `journal=2 wire=1 likes=2 matches=1` for development build `bc7a0a4cf82acad02de6f2f0d74998df6f2be4f8`.

| App | Requests in embedded mode per run | Requests in server mode per run |
| --- | ---: | ---: |
| Nightwire | 22 | 22 |
| Coven | 29 | 29 |
| Fangmates | 33 | 33 |

- The [first run](ubuntu-pinned.txt) used each app's bundled `demo_db`.
- The [second run](ubuntu-candidate.txt) copied the standalone candidate `hc_server` over each `tmp/demo_db` inside the container. The app binaries and embedded dependencies stayed at their published pins in both runs. The standalone candidate was exercised by the server journeys.
- A [third container](ubuntu-negative.txt) tested rejection of a modified example executable and a manifest with journal version 1. Each verification failed with exit status 1 as expected.

These are functional checks of existing Blood 0.0.24 binaries on Linux x86-64 with glibc 2.43. Containers shared the host kernel and had only loopback. Each container received a fresh payload via standard input, used tmpfs for executables and its writable overlay for database state under `/tmp`, and exited after verification. The checks cover process recovery. They do not measure performance, simulate power loss or drive a browser.

## Reproduce

Check this directory with `sha256sum -c SHA256SUMS`. To repeat the runs, use Bash, Git 2.56.1, Docker with the Ubuntu image already cached, `bjq`, and the runtime libraries listed below. The [input digests](ubuntu-inputs.sha256) cover the host Git executable and libraries as well as the test artifacts.

Set these variables to absolute paths before running the commands.

- `hc` points to the Hemocortex checkout with the candidate manifest and the published recovery fixture.
- `staged` contains clean local Git checkouts of `nightwire`, `coven` and `fangmates` at the revisions in the manifest. Each checkout has its app executable and `demo_db` in `tmp/`.
- `release` contains `bin/hc_server`, `bin/hc_example`, `bin/hc_release_probe` and `evidence/records.json` from the candidate build.
- `journeys` and `verifier` point to the journeys executable and candidate `hc_verify` respectively.

The following commands create local shallow clones in a fresh working directory, exclude Git configuration and run each scenario in a separate disposable container. Compare the resulting `evidence/ubuntu-inputs.sha256` with the recorded one to confirm identical inputs.

```bash
set -euo pipefail
umask 077
export DOCKER_HOST=unix:///var/run/docker.sock
image=ubuntu@sha256:59ece4bf6b7ecc5850550e13c2703fd252715fa4b0108bddb402651f68274c4c
manifest="$hc/releases/candidates/bc7a0a4/manifest.json"
stage=$(mktemp -d)
cd "$stage"
mkdir -p clean-home payload/apps payload/bin payload/libs payload/release evidence
for app in nightwire coven fangmates; do
  rev=$(git -C "$staged/$app" rev-parse HEAD)
  test -z "$(git -C "$staged/$app" status --porcelain)"
  env -i PATH="$PATH" HOME="$stage/clean-home" GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL=/dev/null GIT_TERMINAL_PROMPT=0 git clone --quiet --no-local --no-tags --depth=1 --template= -c core.logAllRefUpdates=false --revision="$rev" "$staged/$app" "payload/apps/$app"
  rm "payload/apps/$app/.git/config"
  test "$(git -C "payload/apps/$app" rev-parse HEAD)" = "$rev"
  test "$(git -C "payload/apps/$app" rev-list --count HEAD)" = 1
  mkdir "payload/apps/$app/tmp"
  install -m755 "$staged/$app/tmp/$app" "$staged/$app/tmp/demo_db" "payload/apps/$app/tmp/"
  git -C "payload/apps/$app" fsck --no-dangling
  test -z "$(git -C "payload/apps/$app" status --porcelain)"
done
install -m755 /usr/bin/git payload/bin/
for f in libz-ng.so.2 libpcre2-8.so.0 libmariadb.so.3 libssl.so.4 libcrypto.so.4 libbrotlicommon.so.1 libbrotlidec.so.1 libbrotlienc.so.1 libz.so.1 libzstd.so.1; do
  install -m644 "/usr/lib/$f" payload/libs/
done
install -m755 "$release/bin/"{hc_server,hc_example,hc_release_probe} payload/release/
install -m755 "$journeys" payload/bin/journeys
install -m644 "$manifest" payload/manifest.json
install -m644 "$hc/releases/0.0.1/evidence/records.json" payload/expected.json
cmp "$release/evidence/records.json" payload/expected.json
bjq '.journal=1' payload/manifest.json >payload/badversion.json
bjq -e '.journal==1' payload/badversion.json
install -m755 "$verifier" payload/release/hc_verify
cmp "$manifest" payload/manifest.json
(cd payload && sha256sum bin/* libs/* release/* apps/*/tmp/* apps/*/package.lock *.json >inputs.sha256)
cp payload/inputs.sha256 evidence/ubuntu-inputs.sha256
for mode in pinned candidate negative; do
  tar --exclude='*/.git/logs' --exclude='*/.git/config' --exclude='*/.git/hooks' --exclude='*/.git/FETCH_HEAD' --exclude='*/.git/ORIG_HEAD' -C payload -cf - . |
  docker run --rm --pull=never --network=none --user=65534:65534 --cap-drop ALL --security-opt no-new-privileges --tmpfs /work:rw,exec,nosuid,nodev,size=512m,uid=65534,gid=65534,mode=0700 --workdir /work --env HOME=/tmp --env PATH=/work/bin:/usr/bin:/bin --env LD_LIBRARY_PATH=/work/libs --entrypoint /bin/sh -i "$image" -eu -c '
    tar xf - --no-same-owner
    id
    uname -mrs
    head -1 /etc/os-release
    getconf GNU_LIBC_VERSION
    stat -f --format=%T /tmp
    test -w /tmp
    test -w /work
    test ! -w /usr
    test ! -e /var/run/docker.sock
    test "$(ls /sys/class/net)" = "lo"
    echo loopback-only
    git --version
    sha256sum -c inputs.sha256
    for app in nightwire coven fangmates; do
      test ! -e "apps/$app/.git/config"
      git -C "apps/$app" rev-parse HEAD
      status=$(git -C "apps/$app" status --porcelain)
      test -z "$status"
      git -C "apps/$app" fsck --no-dangling
      apps/$app/tmp/$app
      apps/$app/tmp/demo_db --version
    done
    for binary in bin/journeys release/*; do
      /lib64/ld-linux-x86-64.so.2 --list "$binary" >/dev/null
    done
    if [ "$1" = candidate ]; then
      for app in nightwire coven fangmates; do
        cp release/hc_server "apps/$app/tmp/demo_db"
        cmp release/hc_server "apps/$app/tmp/demo_db"
      done
      sha256sum release/hc_server apps/*/tmp/demo_db
    fi
    if [ "$1" = negative ]; then
      cp -R release modified
      printf x | dd of=modified/hc_example conv=notrunc bs=1 count=1 status=none
      altered=0; /work/release/hc_verify /work/manifest.json /work/modified || altered=$?
      test "$altered" = 1
      echo "changed executable correctly refused (exit $altered)"
      version=0; /work/release/hc_verify /work/badversion.json /work/release || version=$?
      test "$version" = 1
      echo "unexpected format correctly refused (exit $version)"
      exit 0
    fi
    /work/release/hc_verify /work/manifest.json /work/release --apps /work/apps /work/bin/journeys >/tmp/receipts
    cat /tmp/receipts
    head -2 /tmp/receipts | tail -1 >/tmp/recovered.json
    cmp /work/expected.json /tmp/recovered.json
    sha256sum /tmp/recovered.json /work/manifest.json
    for app in nightwire coven fangmates; do
      status=$(git -C "apps/$app" status --porcelain)
      test -z "$status"
    done
    echo clean-app-checkouts
' replay "$mode" > "evidence/ubuntu-$mode.txt" 2>&1
done
(cd evidence && sha256sum ubuntu-inputs.sha256 ubuntu-pinned.txt ubuntu-candidate.txt ubuntu-negative.txt > SHA256SUMS)
```
