# First cross-project run

All five public projects were cloned into separate empty directories on Linux x86-64. The table records the specific revisions used for the first successful combined run. Later engine changes require a new run with updated pins.

| Project | Checked revision | Native tests |
| --- | --- | ---: |
| Hemocortex | [1e91371](https://github.com/maplepreneur/hemocortex/tree/1e913714fc421be1bb62457d39b937dfd7847171) | 35 |
| Vampiric extension | [c890128](https://github.com/maplepreneur/vamp_hemocortex/tree/c890128fdb74caa48fc939b122a75e6fc558a5e5) | 5 |
| Nightwire | [a7305ae](https://github.com/maplepreneur/nightwire/tree/a7305aed0e56dcb5ebef03a694d077e5beab7419) | 24 |
| Coven | [28c0d16](https://github.com/maplepreneur/coven/tree/28c0d165a2bacab138ee7adb376592e7dae31f7d) | 24 |
| Fangmates | [9d8b76d](https://github.com/maplepreneur/fangmates/tree/9d8b76d3c78a2548326143d8face545d63941768) | 29 |

Use Blood 0.0.24 and its native compiler. From each project run `blood check --frozen`, `blood lint` and `BLOOD_NO_VERDICT_CACHE=1 blood test --engine native`. No test skipped in this run. Each app vendors its generated Vampiric Web 0.0.1 dependencies. Its generator receipt records the exact template inputs by digest.

## Repeat the application checks

For each app, follow its README to build the native binary and `demo_db.main`. Use separate files and HTTP ports. On a new embedded file `db prepare` applied two migrations and a second invocation applied zero. Each app’s standalone tests build the server from locked dependencies, bind an ephemeral loopback port and start a private session.

A separate HTTP harness ran two-worker release builds on SQLite, embedded Hemocortex and standalone Hemocortex. All nine cases passed twice, including shutdown and restart with the same stored state. Each run checked 225 journey requests and 18 readiness responses.

- Nightwire preserved a single vote after replay, stable ranking and nested replies.
- Coven revoked Sol’s feed and direct access while preserving Ren’s access.
- Fangmates opened one conversation, stored one retried message and denied a third reader.

These are local functional checks with fictional fixtures. They exclude browser rendering, public hosting, enforced CPU and memory profiles and competitive performance scoring.
