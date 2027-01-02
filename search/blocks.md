# Refresh and search individual passages

Use `hc_search` when a local model can embed individual passages independently. An edit to a paragraph needs one call for that new text. Moving a paragraph or repeating the same line in a story needs no additional call. Every result identifies its source revision and passage.

Install [the story schema](README.md#connect-an-application) and [`VECTOR_SCHEMA`](vector.blood). Use [the two read grants](vector.md#read-permitted-stories) on the authenticated owner's project. Keep the raw database, worker, provider and grant definitions in a trusted host. Enabling the worker gives the host explicit authority to write derived vectors. Ordinary app sessions need no vector write permissions.

## Run a local refresh

Supply a Blood layer implementing [`LocalEmbedder`](block_refresh.blood). Its `provider()` returns the pinned provider ID and `embed(model, dimensions, text)` returns a finite `Vec<f32>` of that exact width. Use a trusted in-process encoder that depends only on the named model, dimensions and input bytes. The package has no network capability, external client or default model. Do not log passages or bind a provider that forwards them.

Pin both versioned names in host configuration. Each name follows the [model rules](vector.md#pin-a-model-and-prepare-data). Change the name when changing the encoder or preprocessing. A different provider, model or width starts a separate set of vectors.

```blood
namespace example

pub fn run_one(db: hemocortex.HistoryDb, who: hemocortex.AppPrincipal, grants: [hemocortex.TableGrant])
    -> bool needs { hc_search.LocalEmbedder, std.sys.Fs, std.sys.Clock } fails { sql.Error } {
    let space = hc_search.BlockSpace.local("host-v1", hc_search.Space.approve("passages-v2", 128)?)?
    let worker = hc_search.block_worker(db, who, grants, space)?
    defer hc_search.BlockWorker.close(move worker)
    let jobs = hc_search.block_jobs(db, worker)?
    if jobs.is_empty() { return false }
    hc_search.refresh_blocks(db, worker, jobs[0])?
}
```

Call from a host worker after commit, on a schedule or after a restart. The committed stories and completed vector bundles determine the backlog. Each job covers one published story revision. `changed` counts distinct texts that need an encoder call. `reused` counts all remaining passage occurrences, including duplicates. A job with zero changed blocks still records the new revision and drops obsolete vectors. Multiple edits before the next poll coalesce into the latest visible revision. There is no persistent queue of story text.

The worker uses the authenticated principal's own published stories. A read share cannot authorize a refresh for another owner. The worker checks the physical journal, role, membership epoch, publication, source version and exact text before each local call. It checks again under an immediate writer transaction before publishing one complete bundle. A callback already in progress may finish after access changes. Its result is discarded on a failed recheck. On stale work, discard the job and poll again. Correct missing authority before retrying.

A successful publication returns `true`. Already completed work returns `false`. A failed encoder call publishes nothing for that attempt. Parallel attempts or retries can compute the same passage more than once. Use one worker per owner and space to avoid duplicate work, bound retries, and let other jobs progress after an error. Check the history receipt and gap independently of SQL success.

## Search exact blocks

With the same trusted `BlockSpace`, call `nearest_blocks(store, session, space, query)` or `nearest_blocks_history(db, session, space, query)`. Supply a [`VectorQuery`](vector.md#read-permitted-stories) produced for that provider, model and width. The host is responsible for the provenance of query vectors.

Each `BlockHit` contains `hit.source`, the passage's `block_id`, its field in `hit.block`, and a half-open UTF-8 byte range `[start,end)` in the original field. The nonempty title is block 1. Body lines split on LF and start at 2. Empty lines reserve their number and produce no hit. Other bytes, including whitespace, are preserved. IDs belong to one revision. A new revision can move a passage. This format uses plain text and does not interpret rich document nodes.

One authorized snapshot supplies both rankings. Missing, stale or unshared bundles contribute no vectors. A visible passage can still match the optional text query. Search ranks each occurrence independently, including identical lines. Terms and phrases must match within one passage. `hit.highlight` uses field-relative offsets. The [exact distance and reciprocal rank rules](vector.md#ranking-rules-and-bounds) apply per passage, with ties resolved by owner, story ID and block ID. Recheck access and revision before displaying any text.

## Storage and recovery

The reserved model name `blocks-v1/PROVIDER/MODEL` keeps bundles separate from single-vector entries. The [HSB1 format](block_codec.blood) holds source and text fingerprints, one digest and little-endian binary32 vector per distinct passage, and a checksum. Reuse is limited to the same project, owner, story, provider, model and dimensions. Treat vectors and hashes as private. Checksums detect damage and do not authenticate a producer.

The existing [story limits](README.md#limits-and-checks) apply, with a maximum of 32 nonempty passages per story and 4,096 per scan. Lexical token limits apply to hybrid queries. A bundle is at most 33,892 bytes at 256 dimensions. Underlying SQL limits can reject a scan earlier. An invalid bundle or exceeded budget fails the operation without partial ranking.

After a journal restore, reconcile current permissions and publication state, then open new sessions. Poll again on a new history owner to resume missing work. Search immediately ignores deleted or withdrawn stories. Prefer a fresh provider or model version for a rebuild, verify results, then switch readers. Keep the previous space until rollback is no longer needed.

## Retire passages after deletion or withdrawal

After the story change commits, call `hc_search.retire_blocks(db, worker, story_id)` once for each provider, model and width you use. Use the same owner's worker. The operation checks current membership and refuses removal if the story is published. It returns `true` when it removes a bundle and `false` when the bundle is already absent. A share never grants removal of another owner's passages.

Use fresh IDs for new stories. If your app reuses IDs, retire every bundle and cancel outstanding jobs before assigning the ID again. A leftover bundle with a higher revision than the new story can block the owner's refresh poll. The host still manages whole-story vectors and backup retention. Retiring passages leaves earlier recovery points intact.

The focused native fixtures exercise [reuse and ranking](block_refresh_tests.blood), [authorization changes during provider lookup and embedding](block_access_tests.blood), [failure, corruption and point-in-time restore](block_history_tests.blood) and [retirement before ID reuse](block_retire_tests.blood). Run `blood test --engine native --frozen search/block*tests.blood` from the workspace root with Blood 0.0.24.
