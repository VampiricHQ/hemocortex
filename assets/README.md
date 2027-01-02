# Small, versioned attachments

`hc_assets` is a Blood 0.0.24 library for Hemocortex applications. A story can
use the same private image as its cover and in two gallery positions. Each
use carries its own key, alt text, caption, crop and focal point. Replacing
one use leaves the other two pinned to their original bytes.

## Opt in

Add `Dep { name: "hc_assets", caps: [.Clock] }` and the
[shared schema package](../schema/assets.blood) to the consuming workspace.
Review [the three catalog tables](catalog.blood) and run
`sql.exec_script(hc_assets.SCHEMA)?` once on a fresh catalog. Opening a
database never installs the tables or imports existing Studio files.

Bind `hc_assets.Host` from an authenticated session. The [Stories layer and
working example](catalog_tests.blood) use a conventional table with
`(project,id)` as its primary key.

- `subject()` returns the current project and owner from trusted session state.
  Check project membership before returning an identity. Keep raw SQL access
  to the catalog private to trusted code.
- `access(tx, who, target, expected)` validates the table, row and field against
  the host's own schema and checks permissions. Use `sql.InTx(tx)` with the
  supplied transaction ID. On a read, return the field and current row revision.
  On an edit, match the expected revision in the update and advance it once.
  Refuse stale edits with `sql.Error.Transaction`. Treat missing and forbidden
  objects alike with `sql.Error.NotFound`.
- The host owns row lifecycle. Before deleting, transferring or reusing a row,
  detach its fields in the same outer transaction. The generic placement table
  references an exact asset version through a composite foreign key. It cannot
  enforce a physical foreign key to an arbitrary host table.

## Work with a field

This function attaches an existing owner-authorized version to a story.
The caller supplies the revision it read, and receives the new revision.

```blood
namespace example

pub fn set_cover(story: i64, revision: i64, image: hc_schema.AssetRef, alt: str)
    -> i64 needs { sql.Db, hc_assets.Host } fails { sql.Error } {
    let target = hc_assets.Target { table: "stories", row: story, field: "cover" }
    let placement = hc_schema.AssetPlacement { key: "cover", asset: image, alt: alt.clone() }
    hc_assets.edit(target, revision, [placement])?
}
```

| Operation | Behavior |
| --- | --- |
| `save(upload)` | Allocate a project-local ID and version 1. Repeated bytes can have different owners and identities. |
| `save(upload, .Some(previous))` | Require the current version. Append a new version without changing a use. |
| `edit(target, revision, items)` | Authorize the row, validate the entire ordered list and replace that field atomically. Keep placement keys when reordering. Pass `[]` to detach. |
| `replace_here(target, revision, key, upload)` | Require a use of the current version. Add a version and update only this use in one transaction. |
| `expand(target)` | Check both row and original permissions. Return the row revision, ordered placements and version metadata. |
| `used_by(ref, candidates)` and `used_by_rich(ref, candidates)` | Find visible uses of an owned version in ordinary or rich fields. Each hit names its parent field, placement key and zero-based position. |
| `describe(ref)` and `download(ref)` | Read owner-only metadata or separately fetch the bytes and check size, type, dimensions and SHA-256. |
| `remove(current)` | Retire all versions together. Any remaining reference prevents removal, including a use on a hidden row. The ID remains reserved. |

To save a title, upload and placement together, open an immediate transaction
and provide `sql.InTx(tx.id())` and the host inside it. Propagate operation
errors out of the transaction. See `discard_worksheet` in the tests for a
rollback example.

### Mount a private image picker

The [Studio cover and gallery editor](../studio/backend/README.md#edit-a-cover-or-gallery-in-an-app)
works with an application's existing `Host` and an explicit list of allowed
versions. It checks each placement, including repeated uses, while reading
metadata once per distinct version in the snapshot. The app separately
decides whether the user may fetch complete original PNGs.

If the host already owns a transaction, pass its `sql.Tx` handle directly.
`open_field_in(tx, target)` returns the authorized subject, field rules and
expanded value without loading image bytes. `download_in(tx, asset)` checks
ownership and verifies the exact original. Check the application's delivery
permission in that same transaction before returning bytes. For a write,
use `edit_in(tx, target, expected, placements)` in an immediate transaction.
Propagate failures so any rejected placement or final permission check
rolls back the revision and the entire list.

### Find visible uses of an original

Supply up to 32 candidate fields from the authenticated host's ordinary parent list. Choose the candidates independently of asset usage. Limiting an unfiltered query on the placement table could reveal that other uses exist. The [lookup](usage.blood) checks the complete field on one snapshot and returns visible matches in candidate order. For a rich field the user must also be allowed to follow its linked rows. Only authorized matches are returned, without a global total or pagination cursor.

```blood
let cover = hc_assets.Target { table: "stories", row: 3, field: "cover" }
let body = hc_assets.Target { table: "stories", row: 3, field: "body" }
let covers = hc_assets.used_by(original, [cover])?
let inline = hc_assets.used_by_rich(original, [body])?
```

An empty list cannot authorize removal. Other rows, hidden parents and out-of-scope projects are outside the result. The catalog's foreign keys still protect referenced versions.

## Structured story bodies

Try the [complete recovery exercise](../docs/operations.md#recover-a-story-after-replacing-its-cover). The [application host](../examples/story.blood) reads the cover, body and original bytes together. Start a deferred transaction for this combined read. Nested library calls use savepoints, which the logical journal disallows in a read-only transaction.

The optional [rich text catalog](rich.blood) stores a canonical block document and its searchable text alongside the host row. Use `sql.exec_script(hc_assets.RICH_SCHEMA)?` once after installing the attachment schema. This adds two tables for documents and row links plus a reverse lookup index. Inline images use the same immutable versions and restricted foreign keys as ordinary file fields.

The host provides two services in the same authenticated request.

- `Host.subject` supplies the project and owner. Keep a rich field out of the ordinary file field allowlist.
- `RichHost.authorize` checks that subject against the source row and returns the field rules and current revision. On an edit, compare the requested revision and increment it once. `RichHost.follow` checks the current right to read every referenced row. Perform both checks in `sql.InTx(tx)`. Never resolve a table name from user input as executable SQL.

For example, a host that exposes the body of story 7 can use

```blood
let target = hc_assets.Target { table: "stories", row: 7, field: "body" }
let revision = hc_assets.edit_rich(target, expected, json)?
let value = hc_assets.read_rich(target)?
```

For an editor, `hc_assets.open_rich(target)?` returns the authorized subject,
revision, field rules and optional review. Only a readable host row with no
saved body returns an absent review. An inaccessible source or reference
fails the read. Check edit access separately before displaying controls.
The [app-mounted Studio editor](../studio/backend/README.md#edit-a-saved-rich-text-field-in-an-app)
uses this distinction to support the first save without treating denied
reads as empty fields.

When the authenticated host is already bound and a handler owns the
transaction, pass that transaction directly to `open_rich_in(tx, target)`
or `edit_rich_in(tx, target, expected, json)`. Use an immediate transaction
for edits. Propagate any failure out of the transaction so the row revision,
text and references roll back together. The [HTTP integration test](../studio/backend/local/rich_field_tests.blood)
exercises loss of edit access between the write and the final permission check.

When deleting a story, call `detach_rich(target, expected)` inside the same immediate transaction as the row deletion. This advances the host revision and removes the document's inline placements and outgoing links. The host remains responsible for incoming links and any other fields. Removing the underlying asset is a separate operation that fails if any placement still needs it.

The [working example](rich_tests.blood) authors two styled spans, links a second story, moves an inline image and changes the link. The revision, projections, original references and ordered link rows commit together. A stale edit or inaccessible reference aborts the transaction. Reads recheck permissions and compare the projections to the stored document before returning anything. The text projection contains visible span text. Keep direct catalog access private, including the reverse index.

Use `value.review.canonical` for structured editing and `value.review.text`
for search. Escape author text before rendering HTML. Reauthorize before
export, as in the [story repair example](../docs/operations.md#recover-one-story-in-the-example-app).
Hosts own row deletion, reference cleanup and access decisions.

### Import Portable Text into a saved field

Bind the same authenticated `Host` and `RichHost` as for a native edit. Choose
the source field in the app and pass the revision that the author opened.
Supply a complete [Portable Text array](../schema/portable-text.md) as
`raw`. A successful import replaces the entire body, including its text
projection and reference lists, and returns the new revision.

```blood
let target = hc_assets.Target { table: "stories", row: 7, field: "body" }
let revision = hc_assets.import_portable_text(target, expected, raw, .Some(approved_images))?
```

The optional fourth argument narrows access to a trusted list of up to 32
`hc_schema.AssetRef` values. Include every allowed version in the existing
and proposed body. Use `.Some([])` to allow only bodies without images.
Omitting the argument still enforces the authenticated project, owner and
exact immutable version. Never derive this list from the submitted array.
For a policy stored in SQL, load the list inside an immediate transaction,
call `hc_assets.import_portable_text_in(tx, target, expected, raw, .Some(approved_images))`
and propagate every error out of the transaction.

The [importer](portable.blood) checks that the existing field and its
references are readable, asks the host to authorize the revision change,
converts with the host's field rules, checks every linked row and verifies
the original bytes and digest of each distinct old or new image version.
It reopens the saved value before commit. A readable field with no body
supports its first import. An empty array is refused to prevent accidental
clearing. Use an explicit native edit to clear a body.

Malformed or unsupported input returns `sql.Error.Usage`, a stale revision
returns `sql.Error.Transaction`, and missing and denied references both
return `sql.Error.NotFound` with the host contract above. No partial body
or reference IDs are returned on failure. For syntax diagnostics alone,
use `hc_schema.import_portable_text`. The [recovery test](portable_tests.blood) restores the
saved body with an older image version, exports it again and checks that
revoking a linked row prevents a later overwrite.

### Render a saved story or preview an edit

The [authorized renderer](render.blood) uses the same trusted `Host` and `RichHost` as the editor. Each call checks the source field, indexes, image versions and linked rows in one read snapshot. A preview also checks the expected revision and the draft's references. It leaves the stored document and revision unchanged. The host must check edit access before offering the editor and reauthorize the save.

```blood
let saved = hc_assets.render_rich(target)?
let preview = hc_assets.preview_rich(target, saved.revision, draft_json)?
let excerpt = hc_assets.snippet(target, 120)?
```

- `saved.content` and `preview.content` each include visible `text`, an escaped HTML body fragment in `html` and typed Blood `components`. The [component definitions](../schema/render.blood) retain block, span and mark keys, row targets and pinned image placements. Keep these private to the authorized response.
- HTML renders ordinary HTTPS links, headings, nested lists and styled spans. A row or image appears as a zero-based `data-hc-row` or `data-hc-image` slot. The image fallback shows escaped alt text and caption. Use the matching component's slot to resolve a destination or fetch the authorized image through the host. Recheck permission for the exact target when following it. The fragment contains no private target IDs, image bytes or generated public URLs.
- `snippet` accepts 1–512 visible UTF-8 bytes and returns `text`, escaped `html` and `truncated`. It cuts at a character boundary before escaping. It excludes annotations and image metadata. Even a revoked reference outside the prefix denies the entire snippet.

Render on each authorized read. Keep fragments out of shared caches, static exports and the canonical document. Use `html` only in an HTML body context. Insert raw `text` as text, never as markup. A fragment exceeding 262,144 bytes fails with `sql.Error.Constraint` and leaves the source intact. See the [revocation and preview tests](render_tests.blood) and [markup round-trip tests](../schema/render_tests.blood).

### Display a story in a native app

Try the [Linux terminal reader](../examples/reader/README.md) with a fictional story. The host checks access and the reader displays styled spans and a cropped PNG. Compare the same story after a Daily restore and follow a private link by mark key.

Use [`render_native_rich`](native.blood) to send an attributed text view of
a saved field to a private client. For example, an iOS or Android app can
display a heading, a tappable story link and two crops of the same photo
without parsing HTML or fetching the image twice. Bind the authenticated
`Host` and `RichHost` as for `read_rich`. Only offer this view to readers
who may receive **complete original PNGs**, including pixels outside the
crop. For a rendition-only policy, use [private image delivery](renditions.md).

```blood
let body = hc_assets.Target { table: "stories", row: 7, field: "body" }
let view = hc_assets.render_native_rich(body, 262_144)?
let response = std.json.encode(view)
```

The version 1 response contains the host row `revision`, `text`, `blocks`,
`marks` and `pngs`. Keep the revision as a signed 64-bit integer. Handle
the response as private data and discard it when access ends. The reader
checks the source, stored projections, linked rows and exact image versions
in one snapshot. A missing permission or damaged original fails the entire
read.

1. Use `text` verbatim. Blocks are separated by a newline. Each block and
   span has an absolute, zero-based `start_utf16` and `length_utf16` in
   UTF-16 code units, excluding the separator. For example, `A🌒` occupies
   three units. Keep the unmodified string for range calculations, including
   combining marks.
2. Apply each block's `kind` and `level` to its range. Resolve span mark
   keys against `marks` for bold, italic, code, HTTPS links and row actions.
   Treat text and captions as literal strings. Only `link` has an `href`.
3. For an `image` block, replace its single U+FFFC character with an
   attachment. Use the block range, since ordinary text may contain that
   character too. Decode `pngs[block.image.slot].base64` as standard base64.
   Apply the placement's crop and focus in ten-thousandths of the original
   dimensions. Use its caption and alt text and honor `decorative`. Slots
   are local to this response.
4. When the reader taps a row mark, send its `key` and the displayed
   revision to the host. Resolve the source field from the request's
   authenticated context. For example, call
   `hc_assets.follow_rich_row(body, revision, key)?`. This rechecks access
   to the whole saved document. Reload on `sql.Error.Transaction` because
   the same key could now point elsewhere. Keep the returned table and ID
   on the host and authorize the destination read as usual.

The optional second argument limits the combined compressed bytes of
distinct PNG versions before base64 encoding. The default and maximum
are 1 MiB. Zero allows text-only documents. If the images would exceed
the budget, the call returns `sql.Error.Constraint` before loading blobs.
The [native tests](native_tests.blood) cover repeated placements, old
and new image versions, Unicode ranges and permission changes.

## Limits and recovery

Each original occupies one `BYTEA` value of 1–32,768 bytes. Supported types
are opaque `application/octet-stream`, UTF-8 `text/plain` without NULs, and
a [bounded PNG subset](original.blood). PNGs must be noninterlaced 8-bit
grayscale or RGB, with optional alpha, no ancillary chunks, at most 4,096
pixels per side and 262,144 pixels total. Validation checks the chunk order,
CRCs, zlib stream, scanline lengths, filter codes and Adler-32. Crops and
focal points are placement metadata. No images are transformed. A field
holds up to 32 placements, subject to its own schema limit. The host must
enforce any total project quota.

Inline versions and references travel with a logical backup. Run
`hc_assets.verify_originals()` only as an operator on a private restored
copy, then exercise the host's authorized reads. Verification checks
superseded versions too. This library provides no storage for external
objects, resumable upload API or automatic migration from legacy IDs.

### Recover selected inline originals

Use the [recovery helpers](recovery.blood) to recover exact versions from an
earlier, private recovery point. By default, all selected originals must be
retired in the target. Bind the authenticated project and owner on both sides. The host
must authorize the source story, approve the target and enforce its quota.

1. On the source, call `hc_assets.capture_assets(refs)?` with 1–34 references,
   counting duplicates. Supply every revision from 1 through the highest
   requested revision of each asset. A request for version 2 alone fails.
   The call verifies each selected original and holds its bytes in private
   process memory. Keep the returned selection inside the trusted host.
2. On the target, call `hc_assets.plan_assets(selection)?`. Each old ID must
   belong to the same owner, be retired and have no remaining revisions.
   Compare `selection.versions[i].metadata.asset` with `planned[i]`. The
   review groups assets by first appearance, drops duplicate references
   and orders each group by increasing revision. New IDs start after the
   project's highest ID, including IDs reserved by other owners. For
   example, if the project ends at ID 12, input `8/v2, 3/v1, 8/v1, 8/v2`
   maps `8/v1, 8/v2, 3/v1` to `13/v1, 13/v2, 14/v1`.
3. In an immediate target transaction, provide `sql.InTx(tx.id())` and call
   `hc_assets.restore_assets(selection, planned)?`. Rewrite all affected
   references using the reviewed pairs, then save the story and placements
   through their authorized edit paths in that transaction. Propagate any
   error to roll back the entire edit. Old IDs stay retired. A changed
   selection, owner or allocation invalidates the review.

If a shared original is still live, pass its exact current head in the
optional `existing` list to both operations. For example, if the story used
versions 1 and 2 of asset 8 and another story now uses version 3, include
`8/v3` in that list. Keep both earlier revisions in the source selection.

```blood
let planned = hc_assets.plan_assets(selection, [current_head])?
// After approval, inside the target transaction with sql.InTx.
hc_assets.restore_assets(selection, planned, [current_head])?
```

Record the exact approved heads alongside the mapping. A newer head can
yield the same mapping, so reuse the reviewed values on apply. Each head
must belong to this project and owner, cover the selected revisions and
appear only once. Unselected IDs and stale heads fail the review. Both
operations verify every selected live version's metadata and bytes. A
verified live reference keeps its original ID and revision. It consumes no
new ID and leaves the current head, later versions and existing uses intact.

For a combined source read or target review, use a deferred outer transaction.
The helpers use savepoints when nested. The [recovery tests](recovery_tests.blood)
show how a failed story edit rolls back restored bytes and how to catch an
asset constraint failure without committing a partial selection.

Run `blood test --frozen --engine native --slot c01-catalog assets/` from
the workspace root for journal and page reopen, logical recovery, access
checks, malformed files, stale edits and transaction rollback.
