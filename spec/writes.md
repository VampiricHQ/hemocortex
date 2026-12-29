# Relational edits on ordered pages

Use `TreeStore.begin()` with [the page transaction coordinator](isolation.md). Pass that ID to [`run`, `script` or `catalog`](../engine/write.blood). Each call sees the transaction’s pending schema and rows. Prepare a statement with numbered placeholders and pass a separate slice of `sql.Val` parameters. Use `.Exec` for affected counts, `.Returning` for projected rows or `.Query` for a read.

1. Read the entire [catalog range](catalog.md) at the transaction snapshot with a sentinel entry to detect overflow. This requires a row budget of 4,096. The observed range covers rows, index order, schema and identities, including absent keys.
2. Run the typed statement against private state. Apply generated identities and defaults, check values, evaluate constraints and rebuild affected indexes and references. A nullable composite reference follows MATCH SIMPLE. A parent delete without cascading is restricted while a child exists. Creating a unique index checks the existing dataset.
3. Compute a sorted before-and-after diff. Admit all changed chunks together or return an error. A failed statement discards its candidate and leaves the outer transaction usable. A script uses one candidate for the entire script. A failed final statement cannot leave a valid prefix. Savepoint rollback restores the pending edits and notices.
4. At commit, the coordinator validates the observed range and applies all edits through one durable page batch. A concurrent change anywhere in the catalog can reject the writer. This conservative rule prevents two reciprocal decisions from independently missing each other. Raw tree writers on disjoint keys can still commit independently.

Rows, counts and identity values returned before commit are provisional. An application that receives `Busy` when committing a decision can start over from a new snapshot and reconsider that decision. An uncertain commit instead needs a fresh read by a stable application key. Never deliver a pending notification on a failed commit.

## Evidence

Run `BLOOD_NO_VERDICT_CACHE=1 blood test --engine native -k Q03`. The [tests](../engine/mutations_tests.blood) check multi-row duplicate rejection, orphan and cross-story refusal, restricted delete, creating a unique index over duplicates, bound updates, returning rows, outer rollback and the capacity boundary. They reopen after checkpoint and verify schema, identity, index and row contents. Two worker jobs race identical votes, then race reciprocal likes. Both workers must reach the barrier before either commits. A new transaction reconciles the vote and repeats the losing decision. Replaying both directions after restart finds two likes, one canonical match and no second notification.

The default logical journal and the page-backed APIs currently have separate file formats. Never open the same path as both types of store.
