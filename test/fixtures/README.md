# Reciprocal likes from the version 1 engine

The two files are a single closed journal and its 32-byte marker. They contain only the public fictional example from [2c0a313](https://github.com/VampiricHQ/hemocortex/tree/2c0a3131a94139ba1be8bcc17fba59895a81999a). The migration and two committed requests end at sequence 4. [Upgrade tests](../upgrade_tests.blood) verify the exact bytes before use.

| File | SHA-256 |
| --- | --- |
| `likes-v1.bin` | `a228fa1d2f3fc06170c4526d746d9370a1591130c6dfc737e4aca3763d1f8fa7` |
| `likes-v1-head.bin` | `6b5c53ece78597f2643e67b918affa24f5dc102704ce1fb62b72f40f3bde89ed` |

From a full checkout with this history and Blood 0.0.24, recreate the files in a new temporary directory.

```sh
set -eu
mkdir -p tmp
d=$(mktemp -d "$PWD/tmp/legacy-XXXXXXXX")
mkdir "$d/source"
git archive 2c0a3131a94139ba1be8bcc17fba59895a81999a | tar -x -C "$d/source"
(cd "$d/source" && blood build hc_example.main --frozen --release -o "$d/hc_v1")
"$d/hc_v1" "$d/original.hcx" init
"$d/hc_v1" "$d/original.hcx" reply
cmp "$d/original.hcx" test/fixtures/likes-v1.bin
cmp "$d/original.hcx.head" test/fixtures/likes-v1-head.bin
```

The earlier executable also read the unconverted [restored copy](../../docs/operations.md#upgrade-and-rollback) with two likes and one match. Keep it away from version 2 journals.
