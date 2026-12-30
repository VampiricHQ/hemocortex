# Try Hemocortex 0.0.1

This experimental build requires a Linux x86-64-v3 machine with glibc. Tested with glibc 2.43 and 2.44. Use a trusted development machine, a local filesystem supporting durable directory sync and disposable data. The server is unauthenticated and listens on IPv4 loopback.

## Verify the downloads

From an empty directory, download the assets from the [GitHub prerelease](https://github.com/maplepreneur/hemocortex/releases/tag/v0.0.1). With GitHub CLI and GNU tools installed, run this block in Bash.

```sh
set -eu
gh release download v0.0.1 -R maplepreneur/hemocortex
sha256sum -c SHA256SUMS
tar -xzf hemocortex-0.0.1-linux-x86_64-v3.tar.gz
root="$PWD/hemocortex-0.0.1-linux-x86_64-v3"
cmp manifest.json "$root/manifest.json"
"$root/bin/hc_verify" "$root/manifest.json" "$root/bin"
```

The checksums detect changes relative to the downloaded list. This release has no independent signature. The verifier checks the exact packaged executables, commits a pair of likes, retries a duplicate, and checks for one match. Then it exercises a bound join, rejection of an invalid reference, rollback, a forced server exit and recovery through both owners. Expect `verified 0.0.1 journal=2 wire=1 likes=2 matches=1` followed by two records.

## Switch from embedded to server

Keep that shell open. Start with a new directory. Each example invocation releases ownership on exit.

```sh
data=$(mktemp -d "$PWD/try-XXXXXXXX")
"$root/bin/hc_example" "$data/likes.hcx" init
"$root/bin/hc_example" "$data/likes.hcx" reply
"$root/bin/hc_example" "$data/likes.hcx" read
"$root/bin/hc_server" "$data/likes.hcx" 0
```

The first operation reports one like. The next two report two likes and one match. The server prints its address after recovery. Stop it with Ctrl+C before using the example again. Keep `likes.hcx` and its entire `likes.hcx.head` directory together. The [Blood examples](https://github.com/maplepreneur/hemocortex/tree/v0.0.1/examples) and [extension](https://github.com/maplepreneur/vamp_hemocortex/tree/v0.0.1) show how to embed the library in your own program.

## Optional application checks

The second archive includes a workflow runner, application binaries and their pinned server launchers. It uses Git, `libmariadb.so.3` and its runtime dependencies. The six Hemocortex runs use new private fixtures, HTTP over loopback and a restart. They require neither Docker nor a running MySQL server. The public app checkouts supply the templates, lockfiles and exact Git revisions.

```sh
tar -xzf hemocortex-0.0.1-app-checks-linux-x86_64-v3.tar.gz
checks="$PWD/hemocortex-0.0.1-app-checks-linux-x86_64-v3"
apps=$(mktemp -d "$PWD/apps-XXXXXXXX")
for app in nightwire coven fangmates; do
  git clone -q "https://github.com/maplepreneur/$app.git" "$apps/$app"
done
git -C "$apps/nightwire" checkout --detach 089b56ab8c0f8ffd3c5682e686ff9efc2459da26
git -C "$apps/coven" checkout --detach 993bd98ae86e8e0af999df61919f9314fe3f13c9
git -C "$apps/fangmates" checkout --detach 1cf583471e342adf145fb0791df8606cab47b3a8
for app in nightwire coven fangmates; do
  mkdir -p "$apps/$app/tmp"
  cp "$checks/$app/$app" "$checks/$app/demo_db" "$apps/$app/tmp/"
done
"$root/bin/hc_verify" "$root/manifest.json" "$root/bin" --apps "$apps" "$checks/journeys"
for app in nightwire coven fangmates; do
  cp "$root/bin/hc_server" "$apps/$app/tmp/demo_db"
done
"$root/bin/hc_verify" "$root/manifest.json" "$root/bin" --apps "$apps" "$checks/journeys"
```

The second pass replaces only the temporary server launchers. Expect six `pass` rows each time. The apps keep their locked embedded engine. See [source builds and evidence](https://github.com/maplepreneur/hemocortex/tree/v0.0.1/releases/0.0.1) for the separate browser suite and platform limits.
