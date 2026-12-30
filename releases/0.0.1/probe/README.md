# Hemocortex 0.0.1 handoff probe

This standalone Blood 0.0.24 workspace uses the published `vamp_hemocortex` tag `v0.0.1`. Its lockfile pins the adapter to `80f44d0`, the embedded engine and TCP client to `860d7cd`, and Blood SQL to `41b020d`. The release server is a separate executable. The consumer checks the version and process ID in the server greeting. Verify the executable against the release manifest before running it.

From a clean copy of this directory, set `HC_RELEASE_SERVER` to the absolute path of the Linux release server and run

```sh
export HC_RELEASE_SERVER=/absolute/path/to/hc_server
blood check --frozen
blood lint --frozen
BLOOD_NO_VERDICT_CACHE=1 blood test --frozen --engine native
blood build hc_release_probe.main --frozen --release -o .blood/hc_release_probe
.blood/hc_release_probe "$HC_RELEASE_SERVER"
```

Without `HC_RELEASE_SERVER`, the test suite skips the two-process test. The executable always requires a server. A successful run writes exactly this UTF-8 line to stdout

```json
[{"id":7,"writer":11,"name":"Mira","body":"Mira's moonrise; $1"},{"id":42,"writer":22,"name":"Sol","body":"Rendez-vous à minuit"}]
```

Each run creates a disposable journal and uses ephemeral loopback ports. In both modes the probe rejects an invalid foreign key, checks a bound writer and note inside a transaction, rolls back, verifies the original counts and join, then commits the same pair. It checks exclusive ownership in both directions. The embedded write survives closing and reopening. The first standalone server receives SIGKILL immediately after acknowledging its commit. The second must recover both rows and exit cleanly on SIGTERM. A final embedded reopen returns the joined records above.

This exercises process death and the logical journal. Disk power loss, the opt-in page store and browser workflows require separate tests.
