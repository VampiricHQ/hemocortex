# Localized story revisions

`hc_publish` is an optional Blood 0.0.24 library for one [structured text body](../schema/README.md#structured-text-values-v1) per project, story and locale. An editor can save and preview immutable revisions while readers continue seeing the last publication. A release moves up to eight pointers together and queues work for the [local jobs worker](../jobs/README.md).

## Install and authorize

Include `engine`, `schema`, `jobs` and `publishing` in the workspace. Add `Dep { name: "hc_publish", caps: [.Clock, .Fs] }` alongside the host's SQL provider. Install `hc_jobs.SCHEMA` once if the outbox is new, then run `sql.exec_script(hc_publish.SCHEMA)?` in an explicit migration. Opening an existing database does not change its schema or start a worker.

Bind [`hc_publish.Host`](catalog.blood) from an authenticated session. All three hooks run in the host process. Use `sql.InTx(tx)` over the outer SQL provider with the supplied transaction ID. Keep the raw tables private. Never accept an actor, role, access epoch, image digest or reference authorization from a document.

| Hook | Host responsibility |
| --- | --- |
| `authorize` | Check tenant, story, locale and the requested action. Return a positive actor ID, positive policy epoch and trusted field policy. A live reader may have actor ID zero. Advance the epoch for permission or identity changes and after restoring or switching database lineage. |
| `follow` | Check that the linked row is readable for the action and locale. Return its positive authorized revision. For a `stories` link with a nonzero `required` value, check and return that exact revision. Refuse any other result. |
| `original` | Check current access to the exact image version and its availability. Return trusted metadata and the verified lowercase SHA-256 digest. Protect every revision's dependencies from deletion in the host's retirement workflow. |

Use current SQL catalog facts for dependency checks. Never perform remote calls in these transactions. For external storage the host must maintain verified local availability metadata. Replacing the bytes or metadata under an existing image version invalidates the saved revision. A missing original blocks preview, publication and live reads. Withdrawal remains possible so the host can remove unavailable content.

## Edit privately and read live

A key has a positive project and story ID and a lowercase locale such as `en`, `fr` or `en-us`. Supported locale keys have a two- or three-letter language and an optional two-letter region. A missing locale never selects another translation. Supply native structured text JSON, or validate and convert a [Portable Text draft](../schema/portable-text.md) first.

```blood
let key = hc_publish.Story { project: 4, id: 1, locale: "en" }
let first = hc_publish.save(key, 0, original_json)?
let second = hc_publish.save(key, first, edited_json)?
let earlier = hc_publish.preview(key, .Some(first))?
let restored = hc_publish.undo(key, second, first)?
```

`save` expects zero for creation or the current draft revision for an edit. A stale edit fails with `sql.Error.Transaction`. `preview(key)` returns the latest private draft. Keep preview responses private and discard them when permissions or sessions change.

Use `undo(key, expected, revision)` to restore an earlier body as a new draft. Both the old and current revisions remain unchanged. The host must grant current preview and edit access. The operation checks the original image versions, metadata and content digests against the saved pins. Row links keep their original IDs and resolve against current authorized rows. Both permission checks must agree on those rows' current versions. An unavailable asset, denied row or competing edit prevents restoration. Undo never changes the live pointer or queues a publication. Review and publish the new draft separately. The [historical restore tests](undo_tests.blood) force a late write failure and race a competing transaction.

For a public request call `live(key)` or `live_set(keys)`. The latter reads up to eight distinct stories from one project and locale in a single snapshot. A missing, withdrawn or denied dependency fails the whole read. Each result contains the publication generation and [rendered view](../schema/render.blood), without a draft pointer, author or editor document. Use the HTML fragment only in a body context, reauthorize native links and images at use time and avoid shared caches of private responses.

### Compare and reconcile edits

Call `diff(key, earlier_revision, later_revision)` to compare two authorized revisions on one snapshot. It returns only affected block keys. `before` and `after` are zero-based positions. A missing position indicates insertion or removal. `changed` also detects a new link destination under an existing mark key, an image version change or a changed crop. A pure move has two different positions and `changed` set to false.

If an editor saved while another was typing, call `merge(key, base_revision, edited_json)` with the exact version the second editor started from. The [merge proposal](merge.blood) reads the base and latest drafts and checks both against the current host policy. Disjoint edits to existing blocks combine automatically. Identical competing changes agree. A conflicting edit returns the block key, and incompatible definitions of one mark return the annotation key. Concurrent changes to block order or membership and invalid combinations require manual review. Any conflict leaves `candidate` empty.

Review the complete `candidate` before calling `save(key, proposal.current, candidate.canonical)`. The proposal itself never writes. Another save can still win, in which case repeat the review against the newer draft. The [merge tests](merge_tests.blood) cover shared keys, moves, unauthorized inputs and stale proposals.

## Review and release

Generate a fresh 128-bit operation ID as 32 lowercase hexadecimal characters. Retain that ID separately to reconcile a lost response. Build a plan for one project and locale. A story linked through `stories` must already be live or have its required revision selected in the same plan.

```blood
let choice = hc_publish.Selection {
    key: key.clone(),
    change: .Publish { revision: restored }
}
let checked = hc_publish.review(request_id, [choice])?
let proposed = checked.items()
```

Present `proposed` to the authorized publisher. Each entry includes the selected story, current public generation, canonical body, exact authorized row versions and image metadata with content digests. The entries are copies. Keep `checked` in trusted process memory until confirmation. Bind confirmation to the original review and the authenticated publisher. Re-review after process loss. Never substitute a fresh review for a prior confirmation.

Once confirmed, call `hc_publish.publish(checked)?` with the same SQL provider, host and a trusted wall clock. It repeats every access and dependency check in one immediate transaction. Any stale head, changed epoch, missing dependency or failed enqueue aborts the release. The result follows the plan's order. Use `receipt(key, request_id)` under publisher authorization to reconcile an uncertain commit before retrying.

To withdraw, select `.Withdraw { generation: current_generation }` and follow the same review process. Withdrawal returns no body, leaves private revisions intact and records revision zero in the release receipt. A remaining story that references a withdrawn story fails closed until its links are repaired or the target returns.

## Deliver after commit

Each pointer change appends two immutable notifications. Choose `job_scope(key, .Invalidate)` for cache invalidation and `job_scope(key, .Export)` for export. Each event ID consists of the operation ID, a hyphen and the story ID. Its `revision` is the publication **generation**, including for withdrawals. No draft body travels in the event.

Workers start disabled. Follow the [separate approval process](../jobs/README.md#enable-a-local-worker) after reviewing the journal, especially after recovery. Make receivers idempotent, compare the latest authorized generation and avoid publishing stale output. Keep old output until a complete replacement is ready. The host owns cache eviction, static export, search updates, scheduled releases and receiver supervision. This package provides no network dispatch, hosted approvals or automatic garbage collection of old revisions.

## Check a restored catalog

Run [`hc_publish.verify_catalog()`](verify.blood) on a private restored copy using only its SQL provider. The verifier takes a read-only snapshot. It checks contiguous immutable revisions, canonical documents, image metadata and digest pins, publication generations, release membership, current pointers and the matching cache and export events. It does not invoke an application host or a worker. A successful check cannot confirm external image availability, referenced application rows or current permissions. Recheck those through a separately authorized application read before promotion.

Run `blood test --engine native --frozen publishing/` from the workspace root. The [release tests](release_tests.blood) cover simultaneous edits, a publisher committing during a two-page read, stale dependencies, rollback on the fourth outbox insert, reopening before dispatch, withdrawal and a disabled restored worker. The [restore checks](verify_tests.blood) exercise damaged history and references without any host binding.
