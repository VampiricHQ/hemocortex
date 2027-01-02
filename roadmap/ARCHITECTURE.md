# Roadmap owners and checks

[Milestones](../ROADMAP.md#milestones) · [Current entry points](../docs/architecture-review.md) · [Verified work](../ROADMAP.md#verified-work)

The owner implements the behavior. Vamp CLI selects compatible tools and invokes their supported interfaces. The library, server and maintenance tool must remain usable independently. Shared Studio behavior lives in Hemocortex. Cloud supplies hosted authorization and operates managed services after the CLI exits.

Each task appears once below. Read the numbered chapter for the full prerequisites, acceptance test and stop conditions. These are checks to perform, including for proposed features. A row here carries no release or support claim.

| Tasks | Owner and entry point | Check to run |
| --- | --- | --- |
| F01 F02 F03 F04 | Hemocortex [workspace](../workspace.blood), fixtures and server lifecycle. Each app and adapter owns its checkout. | Build an independent consumer and run the [outcome](../engine/outcomes_tests.blood) and [process](../server/process_tests.blood) tests. |
| S01 S02 S03 S04 | Hemocortex [engine](../engine/) owns files, commit boundaries and recovery. | Run the [failure matrix](../spec/failure-matrix.md) and repeat recovery after a second interruption. |
| S05 S06 S07 | Hemocortex owns [ordered storage](../spec/ordered-tree.md), concurrency and cache limits. | Compare scans and lookups after rollback and checkpoint. Measure growth and contention with a pinned reader. |
| Q01 Q02 Q03 Q04 Q05 Q06 | Hemocortex owns [SQL](../spec/sql.md), catalog, execution and the independent reference runner. | Run the [corpus](../test/corpus/README.md), explicit provider comparison and catalog recovery tests. |
| N01 N02 N03 N04 | Hemocortex [client](../client/), [server](../server/) and embedded sessions. | Exercise [protocol tests](../spec/protocol.md), lost replies, owner handoff and native crash schedules. |
| N05 N06 N07 N08 N09 N10 N11 N12 N13 N14 N15 | Hemocortex [pgwire](../pgwire/) and [pgwire launcher](../pgwire_cli/) own loopback PostgreSQL v3 wire framing, session GUCs, cancellation and type metadata. | Run the [pgwire suites and PostgreSQL 18 differentials](../docs/pgwire.md) against disposable loopback servers. |
| V01 V02 V03 V04 V05 | The Hemocortex adapter maps Blood SQL. Web owns provider behavior. Vamp CLI owns installation and generated projects. | Run the [integration journeys](../spec/integration.md) with both providers from a fresh app. |
| A01 A02 A03 A04 A05 A06 A07 | Nightwire, Coven and Fangmates own their schemas and workflows. Each connector owns its bindings. | Repeat the [18 app journeys](../bench/journeys/) including concurrent writes and forbidden reads. |
| D01 D02 D03 D04 D05 D06 | Apps own sandbox lifecycle. Web owns live delivery. vampiric.dev owns the [demo guides](06-live-demos.md). | Use two private sessions and shared play, expire fixtures and restart each app from its guide. |
| B01 B02 B03 B04 B05 B06 | vampiric.dev owns the [benchmark harness and report](07-benchmarks.md). | Reconcile the traces, account for every process and independently replay the published measurements and exclusions. |
| R01 R02 R03 R04 | Hemocortex owns [release decisions](08-releases.md) and recovery evidence. Web owns any approved change to its default. | Rebuild from the manifest, rehearse [restore](../docs/operations.md) and check every adoption criterion. |
| H01 H02 H03 | Hemocortex [Studio](../studio/README.md) and [schema](../schema/) own review and validation. Vamp CLI owns launch and schema commands. | Reopen two disposable projects, race a worksheet edit and replay a reviewed schema addition. |
| H04 H05 H06 | Hemocortex [backend](../studio/backend/README.md) owns shared contracts. Cloud owns hosted identities, permissions, branches and provisioning. | Compare [client cases](../docs/app-clients.md) across hosts and require independent hosted isolation and recovery evidence. |
| K01 K02 | Hemocortex [maintenance](../tools/maintenance/) and engine own policy, capture and replay. Cloud operates managed schedules. | Interrupt an archive and restore either side of a complete publication into new locations. |
| K03 K04 | Hemocortex owns the [recovery manifest and restore planner](10-recovery.md). Cloud controls managed access and cutover. | Recover a deleted story without its source bucket. Check historical bytes, current permissions and newer writes. |
| P01 P02 P03 P04 | Hemocortex engine, session, codecs and [reference runner](../test/reference/) own SQL and authorization. | Compare typed values, indexed plans and forbidden operations against pinned PostgreSQL fixtures and both builds. |
| P05 P06 | Hemocortex maintenance and an optional [server adapter](11-postgresql.md) own interchange and wire behavior. | Round-trip a private dataset and exercise prepared statements, errors, cancellation and pool reuse per driver. |
| X01 X02 X03 X04 | Hemocortex planner, optional indexes and [Studio diagnostics](12-extensions.md). | Rehearse upgrade and removal. Compare results with authorized scans and record quality, resource use and rebuild time. |
| C01 C02 C03 | Hemocortex owns [asset references](13-content.md), local storage and Studio. Web supplies rendering. Cloud manages hosted storage. | Resume an interrupted upload, reuse an original with distinct crops and revoke access through a warm cache. |
| C04 C05 | Hemocortex owns the block format and revisions. Web owns reusable renderers. Each consuming app owns its editorial workflow, including CMS approvals and publication in Voxel Sites. | Round-trip keyed blocks, race edits and verify that a failed release leaves the previous public view intact. |
| L01 L02 L03 | Hemocortex backend owns [operations, feeds and outbox](14-apps.md). SDKs own local state. Workers own delivery. | Reconnect after revocation, replay a lost response and crash a worker after its receiver accepts a message. |
| L04 L05 L06 | Hemocortex owns data mapping, admission and replication. Cloud owns hosted migration, preview environments and failover. | Reconcile a migration, expire a preview and demonstrate one writer during a partition. |

Run the [roadmap checks](../ROADMAP.md#how-to-run-the-plan) after changing a task ID, owner or dependency. Use a numbered chapter for task definitions and reserve its `##` lines for task headings. Keep new results in the checkpoint log until the whole card has evidence.
