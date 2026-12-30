# R01 isolated Linux replay

These commands replay already-built Blood 0.0.24 artifacts on Ubuntu 26.04.1 x86-64 with glibc 2.43. They use separate containers sharing the host kernel. They test process crashes, with the database in the disposable container’s writable overlay under /tmp. No container gets an external network interface, host mount or Docker socket. The executable files and public repositories are copied into private tmpfs storage in /work. The apps retain their published embedded engine and extension dependencies. The second pass changes only the server launcher inside a new container. Browser automation is off.

Before running, set the following absolute paths in a Bash terminal.

- `release` points to the directory containing `manifest.json`, `bin/{hc_example,hc_server,hc_release_probe,hc_verify}` and `replay/bench/journeys/tmp/journeys`.
- `staged` points to a directory containing `{nightwire,coven,fangmates}/tmp` with each app and its demo_db binary built from the manifest revisions.
- `hc` points to the Hemocortex checkout containing `releases/0.0.1/evidence/records.json`.

Use Git 2.56.1, the Blood JSON CLI bjq, Docker and the explicit runtime dependencies below. The logs include the Ubuntu image release, kernel and glibc. The input list includes SHA-256 digests of the host Git binary and runtime libraries. Use an already present Ubuntu image by digest. Every Docker call below refuses pulls. The public Git clones happen on the host under clean Git configuration.

## Prepare the payload

```sh
set -eu -o pipefail
export DOCKER_HOST=unix:///var/run/docker.sock
image=ubuntu@sha256:59ece4bf6b7ecc5850550e13c2703fd252715fa4b0108bddb402651f68274c4c
stage=$(mktemp -d)
cd "$stage"
mkdir -p clean-home payload/apps payload/bin payload/libs payload/release
for app in nightwire coven fangmates; do
  rev=$(git -C "$staged/$app" rev-parse HEAD)
  env -i PATH="$PATH" HOME="$stage/clean-home" GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL=/dev/null GIT_TERMINAL_PROMPT=0 git clone --quiet --no-tags --depth=1 --template= -c core.logAllRefUpdates=false --revision="$rev" "https://github.com/maplepreneur/$app.git" "payload/apps/$app"
  git -C "payload/apps/$app" rev-parse HEAD
  git -C "payload/apps/$app" status --porcelain
  mkdir "payload/apps/$app/tmp"
  install -m755 "$staged/$app/tmp/$app" "$staged/$app/tmp/demo_db" "payload/apps/$app/tmp/"
  git -C "payload/apps/$app" fsck --no-dangling
done
install -m755 /usr/bin/git payload/bin/
for f in libz-ng.so.2 libpcre2-8.so.0 libmariadb.so.3 libssl.so.4 libcrypto.so.4 libbrotlicommon.so.1 libbrotlidec.so.1 libbrotlienc.so.1 libz.so.1 libzstd.so.1; do
  install -m644 "/usr/lib/$f" payload/libs/
done
manifest="$release/manifest.json"
test "$(git -C "$release/replay" rev-parse HEAD)" = "387212a8cbf6cbb9de03fe8e026c143fd2f4fe69"
install -m755 "$release/bin/"{hc_server,hc_example,hc_release_probe,hc_verify} payload/release/
install -m755 "$release/replay/bench/journeys/tmp/journeys" payload/bin/journeys
install -m644 "$manifest" payload/manifest.json
install -m644 "$hc/releases/0.0.1/evidence/records.json" payload/expected.json
bjq '.journal=1' payload/manifest.json >payload/badversion.json
bjq -e '.journal==1' payload/badversion.json
(cd payload && sha256sum bin/* libs/* release/* apps/*/tmp/* apps/*/package.lock *.json >inputs.sha256)
cat payload/inputs.sha256
```

## Pinned app launchers

```sh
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
' 2>&1 | tee pinned.log
```

## Candidate server in place of each launcher

```sh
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
    for app in nightwire coven fangmates; do
      cp release/hc_server "apps/$app/tmp/demo_db"
      cmp release/hc_server "apps/$app/tmp/demo_db"
    done
    sha256sum release/hc_server apps/*/tmp/demo_db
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
' 2>&1 | tee candidate.log
```

## Negative controls

```sh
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
    cp -R release modified
    printf x | dd of=modified/hc_example conv=notrunc bs=1 count=1 status=none
    altered=0; /work/release/hc_verify /work/manifest.json /work/modified || altered=$?
    test "$altered" = 1
    echo "changed executable correctly refused (exit $altered)"
    version=0; /work/release/hc_verify /work/badversion.json /work/release || version=$?
    test "$version" = 1
    echo "unexpected format correctly refused (exit $version)"
' 2>&1 | tee negative.log
```
