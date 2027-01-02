# A repeatable starting point

[Roadmap](../ROADMAP.md) · [Planning brief](../PLAN.md)

Start with one outcome a second process can check. A reciprocal like and its match must survive together. Both delivery modes share this rule from the start. The paths below are proposed. Each card names the repository that owns the changes.

## F01 Pin the workspace and build both entry points

**Verified work.** [Native consumer and server](../README.md#try-a-transaction).

**Requires** none

**Files** In `hemocortex`, the current `lib.blood` and `package.blood`, proposed `workspace.blood`, `engine/`, `server/`, `client/`, `protocol/`, `test/`, `package.lock` and `README.md`.

1. Record the local baseline and inspect the generated greeting test. Pin Blood 0.0.24. Confirm the package layout that a tagged consumer can actually import before moving the generated library into a workspace member. Keep the public library name `hemocortex`.
2. Replace the greeting with an embedded library version check and a server executable that reports the same version. Prove a consumer can link the library without network access. Keep the wire types independent of the engine. The client should not link the storage engine.
3. Add a Blood test package with a temporary data directory per case. Give filesystem, process and network capabilities only to the packages that use them. Generate the lock with Blood. Record commands for a clean native build and a test run on Linux x86-64.

**Verify** Run `blood check`, `blood lint` and `blood test` in the new workspace. Build the server and a separate program importing the engine. Run both outside the source tree, compare their versions and verify the original greeting is gone. Rebuild from the lock in a fresh directory.

**Stop** Version output proves packaging only. Neither entry point accepts database work yet.

## F02 Establish five independent public repositories

**Verified work.** [Five public checkouts](../spec/integration.md).

**Requires** F01

**Files** In `hemocortex`, `vamp_hemocortex`, `coven`, `fangmates` and `nightwire`, the package manifests, lockfiles, readmes, contribution and licensing information, ignores and test entry points.

1. Check the proposed names under `maplepreneur` before publication. Preserve any existing repository. Review the license choice and staged files. Publish only the intended project history, public examples and reproducible fictional data.
2. Give each app its own generated Vampiric starting point, setup instructions and one independently runnable HTTP smoke test. Use the existing provider initially. Keep the extension separate so applications can pin it. Record which Vampiric revision generated each app.
3. Link each project to its responsibilities and test instructions. Mark incomplete functionality explicitly. Keep the framework and website in their existing repositories. Use one tested revision list to reproduce cross-project work.

**Verify** Clone each repository into a clean location without its siblings. Resolve only documented, pinned dependencies and run the package checks. Check that the three apps start on different loopback ports, with separate state. Inspect public URLs and histories for unintended files before announcing them.

**Stop** An empty remote or a build depending on a developer’s local checkout does not qualify. No release tags or demo deployment at this step.

## F03 Freeze the observable examples and failure rules

**Verified work.** [Versioned traces](../spec/workloads.md).

**Requires** F01

**Files** In `hemocortex`, proposed `spec/workloads.md`, `spec/outcomes.md`, `test/fixtures.blood` and `test/outcome_tests.blood`. Use the existing Vampiric [database contract](https://github.com/VampiricHQ/web/blob/main/framework/web/database_tests.blood) for comparison.

1. Define versioned fixtures with fictional adults Mira (11), Sol (22) and Ren (33), stable times, two tied stories (7 and 42) and a friends-only post (42). Start the matching race with no likes and the recovery case with Mira’s like for Sol already committed. Record expected reads and writes by logical ID so each app can own a standalone copy.
2. Specify three traces. Repeat a vote, remove a friendship, then submit reciprocal likes concurrently. Check ordered results, direct lookups, counts and notifications as well as final records. Give each mutation a stable request identity where a client may retry.
3. Define failure outcomes for a rejected request, a known rollback, a successful commit and an unknown outcome after disconnect. Only a successful commit may trigger a notification. Keep the reference model independent of the production parser and storage.

**Verify** Run the Blood checks on the fixture and expected outcomes. Intentionally double a match, change a tie break and expose the withdrawn post in separate negative fixtures. Each must fail for the expected reason. Repeating the good trace gives the same final state.

**Stop** Record expected behavior first. This fixture does not measure performance or require all providers to use the same physical schema.

## F04 Exercise embedded and standalone calls before storage is ready

**Verified work.** [Lifecycle tests](../server/process_tests.blood).

**Requires** F01

**Files** In `hemocortex`, proposed `protocol/version.blood`, `client/connect.blood`, `server/main.blood` and `test/lifecycle_tests.blood`.

1. Define a versioned greeting and a close operation with bounded messages and deadlines. Use loopback and an ephemeral port. Have the parent wait for a ready signal, then connect from a second process. Keep boot errors separate from protocol errors.
2. Exercise the same engine identity through a direct call and the remote path. Capture build version, mode and process ownership for later tests. Reject unknown protocol versions explicitly.
3. Test startup failure, peer disconnect, graceful shutdown and forced cleanup. The harness owns only its own child processes and temporary files.

**Verify** Repeat the start, connect and stop sequence. A second client can connect after the first closes. A mismatched version fails within the deadline. After a failed startup the next test can reuse its temporary resources. No probe reports a database ready before a database has opened.

**Stop** Keep this probe private to tests until the real session and durability checks pass. Do not expose an external network listener.
