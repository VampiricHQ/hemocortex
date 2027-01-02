# Files, images and rich text in ordinary tables

[Roadmap](../ROADMAP.md) · [Raw Studio images](../studio/README.md#store-images-and-link-them-to-records) · [Backend files](../studio/backend/README.md#replace-a-private-file) · [Current schema](../schema/README.md)

**Proposed workflow.** Add an **Image** column in Studio, choose a cover while editing a story, then reuse it in the article with a different crop. Drag photos into an ordered gallery and attach a PDF. Save once. A list query should return the title, alt text and thumbnail metadata without downloading the PDF or any original images.

Raw Studio already links images up to 512 KiB by digest and foreign key. Backend mode holds up to 32 owner-scoped files of 32 KiB each. Replacement preserves the file ID and currently keeps no history. Schema v1 accepts text, number and boolean. Preserve both existing stores and offer a reviewed migration on a copy.

The [content schema v2](../schema/README.md#review-a-content-schema-v2) below can be reviewed in standalone Studio or checked from the command line. The table's `kind` defines its body field. The column names are additional fields. A Blood host can negotiate each required capability and apply the typed constraints in its own transaction. Automatic schema import and migration remain open. The local asset host accepts plain text files and a bounded PNG subset. A declaration alone cannot add PDF support to a host.

```json
{
  "format": "hemocortex-schema",
  "version": 2,
  "tables": [{
    "name": "stories",
    "kind": "rich_text",
    "blocks": ["paragraph", "heading", "list_item", "quote", "image"],
    "marks": ["bold", "italic", "link", "row"],
    "columns": [
      {"name": "cover", "kind": "image", "alt": "required"},
      {"name": "gallery", "kind": "image", "many": true, "max": 12},
      {"name": "download", "kind": "file", "accept": ["text/plain"]}
    ]
  }]
}
```

| What the author edits | What the database keeps | What the client receives |
| --- | --- | --- |
| Small binary value | A bounded `BYTEA` or `BLOB` on the row | Bytes only when selected |
| Reusable file | Project, asset ID, immutable version, digest, media type, byte length, owner and storage locator | A typed reference with permitted metadata and a separate authorized download |
| Cover, gallery item or inline image | A placement linking a row revision, field or block key and position to one asset version | Dimensions, alt text, caption, crop, focal point and available renditions for that use |
| Article body | A versioned ordered block document plus transactional references and plain text for indexing | Structured blocks with stable keys for rendering, editing and diffs |

## C01 Attach versioned files and images to rows

**Requires** N04 R02

**Files** In Hemocortex, `schema/`, Studio asset picker, backend models and migrations, API descriptions and `docs/app-clients.md`. In Vamp CLI, type generation.

- [x] Validate file and image fields, immutable version references, gallery order, captions, alt text, crop and focal coordinates in the standalone schema package.
- [x] [Parse and negotiate a whole v2 declaration](../schema/content.blood). Review in [standalone Studio](../studio/backend/README.md#review-a-version-2-content-schema), download canonical JSON and validate project-specific values through the maintenance tool and Vamp CLI.
- [x] [Commit a cover, gallery, download and rich document](../assets/content_schema_tests.blood) under the declared constraints. Roll back the entire edit for an inaccessible row link and remount the journal to verify success.
- [x] Exercise [durable inline originals](../assets/README.md), authorized placement updates and [recovery of a pinned PNG](../tools/maintenance/asset_policy_tests.blood) with an ordinary application table.
- [x] [Restore selected inline versions](../assets/README.md#recover-selected-inline-originals) under fresh asset IDs. Verify the selected bytes, share one mapping across repeated uses and roll back the whole set on a stale plan or failing edit. [Compare both gallery editions](../examples/gallery_story_tests.blood) after selective repair.
- [x] [Reuse an existing version](../examples/shared_gallery_tests.blood) when the host explicitly authorizes the current original. Check the exact historical metadata and bytes, preserve a newer cover on another row and consume no new ID for the shared image.
- [x] Query [visible ordinary and rich uses](../assets/README.md#find-visible-uses-of-an-original) of an owned version within a host-selected set of fields. Verify a competing detach and retirement on one read snapshot.
- [x] [Mount a private cover and gallery picker](../studio/backend/README.md#edit-a-cover-or-gallery-in-an-app) in an authenticated app. [Reorder and repin repeated images in Chromium](../studio/backend/local/gallery_browser_tests.blood), check alt text and framing, and [restore the saved order and original bytes](../studio/backend/local/gallery_tests.blood). Deny stale edits and previews after access changes.
- [x] [Filter the approved images](../studio/backend/README.md#arrange-images) by filename, ID or exact version without losing pins outside the results. [Reject stale forms](../studio/backend/local/gallery_tests.blood) when a restored history reuses the same revision and IDs for different placements or bytes.
- [x] Show [**Used by** for an exact image version](../studio/backend/README.md#arrange-images) within up to 32 app-selected ordinary fields. [Recheck read access and stale choices](../studio/backend/local/gallery_tests.blood) in the same snapshot and keep unsaved placements out of the results.
- [x] [Upload a new inline PNG](../studio/backend/README.md#upload-a-png-and-save) through an authenticated app with explicit creation permission. [Select a file in Chromium](../studio/backend/local/gallery_browser_tests.blood), check the project byte quota and save the placement and current edits together. [Verify rollback and restore](../studio/backend/local/gallery_upload_tests.blood) with the original bytes.
- [x] Include [saved rich text uses](../studio/backend/README.md#mount-the-image-picker) in the app picker under a shared 32-field limit. [Check the restored document and revocations](../studio/backend/local/gallery_rich_tests.blood) and [display inline positions in Chromium](../studio/backend/local/gallery_browser_tests.blood). Omit the whole source when a linked row or sibling image is hidden.
- [x] [Drop a PNG onto the native file control](../studio/backend/README.md#upload-a-png-and-save) in supported browsers. [Exercise a desktop cover drop and a phone-width gallery selection](../studio/backend/local/gallery_browser_tests.blood) in Chromium. Require explicit confirmation and verify both persisted originals.
- [x] [Drag gallery cards into order](../studio/backend/README.md#arrange-images) with **Up** and **Down** as keyboard alternatives. [Exercise pointer input in Chromium](../studio/backend/local/gallery_browser_tests.blood), then [restore the edited pins, captions and framing](../studio/backend/local/gallery_order_tests.blood). Reject invalid orders, stale drafts and revoked writes.
- [ ] Add larger file uploads and broader file search to the picker. Ship database import, API and generated clients with a reviewed legacy mapping.

1. Start with small inline originals and single file or image references. Add ordered placements backed by project-scoped foreign keys. Keep file identity stable and create an immutable version on replacement. Offer **Replace here** and a separate review for updating selected uses.
2. Generate the picker, validation, OpenAPI and client types from the same schema. Support drag and drop, upload progress, existing-file search, reorder, detach and a permission-filtered **Used by** view. Load bytes separately. Keep schema exports free of objects and credentials.
3. In one transaction check row version, permission to attach, tenant, owner and asset version. Commit the row and placements together. Check read access to both row and asset on expansion. Restrict deletion while referenced, including references hidden from the current user.

**Verify** Attach one file and reuse an image twice. Reorder the gallery, roll back a mixed worksheet, replace one placement and reopen in both modes. Check references, actual bytes and typed responses. Try a stale edit and an identical numeric file ID in a second project.

**Stop** Preserve legacy IDs through an explicit mapping. Never expose private metadata through reference errors, deduplication, usage counts or a public parent row.

## C02 Stream large objects and resume interrupted uploads

**Requires** C01 K01

**Files** In Hemocortex, backend storage interface, local directory adapter, upload endpoints, client contracts and cleanup tests. In Cloud, an optional managed object adapter and quotas.

- [x] Resume an [embedded local upload](../objects/README.md) after process exit. Validate ownership, size, quota, digest, offsets and ranges. Retry finalization after a lost reply.
- [x] Link published versions by foreign key and restore only the selected versions in a [new private store](../docs/operations.md#recover-a-story-with-external-originals).
- [x] [Resume through the optional HTTP adapter](../objects/http/README.md). Verify a loopback upload, offset checks, repeatable completion and exact-version range delivery with application authorization.
- [x] [Review and clear expired uploads](../objects/README.md#review-expired-uploads) after a grace period. Page past missing stages, distinguish quota from stored length and recheck ownership, current files and publication before cancellation. Rehearse interrupted removal and lost replies.
- [x] [Retire an unlinked version](../objects/README.md#retire-an-unlinked-version) while holding quota through grace and [approved offline collection](../docs/operations.md#collect-one-retired-original). [Verify owner access](../objects/retirement_tests.blood), restrictive references, pending replacements, retries and exact quota release.
- [x] [Copy a retired download to a new ID](../objects/README.md#recover-a-retired-version-under-a-new-id) in an isolated restore. [Exercise private reservations](../objects/recover_retired_tests.blood), verified partial copies, a rolled-back publication, phase and quota guards, and restoration of a middle revision without changing the version chain.
- [x] [Keep completed collection records through schedule retirement](../tools/maintenance/schedule_retirement_tests.blood). Refuse a second deletion even after the retiring schedule’s directory goes offline.
- [x] [Protect retired bytes across schedules](../docs/operations.md#collect-an-original-across-schedules). Check the exact upload, version, owner and payload against each retained export. Verify a required replica before collection and release quota exactly once after the receipt.
- [x] [Pin originals by historical upload ID](../objects/branch.blood) for a named read-only snapshot. Check projected size, source bytes and project identity. Keep unrelated versions eligible for collection and [recheck after release](../tools/maintenance/branch_tests.blood).
- [ ] Add general clients, broader tus compatibility, the S3-compatible adapter and automated collection coordinated with branch and recovery pins.

1. Keep inline storage for small values. Add a local directory and an opt-in S3-compatible adapter behind the same reference API. Support streaming, range reads and [resumable uploads](https://supabase.com/docs/guides/storage/uploads/resumable-uploads) using tus. Set byte, type, time and project quota limits. Keep large payloads out of SQL frames and JSON rows.
2. Stage privately, bind the upload to a project and principal, validate offsets, content, length and digest, then seal a durable immutable object. Recheck permission and quota before linking it in a database transaction. Make finalization idempotent after a lost reply.
3. Reconcile abandoned stages and unreferenced objects after a grace period. Coordinate reference checks and deletion with active uploads, concurrent attaches, revisions, branch leases and [backup pins](10-recovery.md#k03-include-every-referenced-original-in-recovery). Preview cleanup and report missing originals.

**Verify** Resume a file larger than the native frame limit after a process restart. Try duplicate and wrong offsets, quota exhaustion, an expired session and failure on either side of the metadata commit. Repeat against a disposable local object service and compare bytes, references and billed usage.

**Stop** No committed reference may depend on an unfinished upload. Do not promise atomic commits across two stores. Until K03 passes, disclose that external bytes require separate recovery.

## C03 Serve responsive images with per-use art direction

**Requires** C01 L03

**Files** In Hemocortex, Studio placement editor, rendition catalog, delivery and policy tests. In Vampiric Web, reusable image rendering and worker adapters. In Cloud, managed delivery.

- [x] Create [per-placement PNG renditions](../assets/renditions.md) with fixed recipes, crop and focal point, localized text and a color placeholder. Test decoded pixels, changed crops, retry, and delivery after access changes.
- [ ] Connect the Studio editor, worker transport and HTTP delivery. Test additional input formats, orientation handling and expired provider links.

1. Follow [Sanity's image field model](https://www.sanity.io/docs/studio/image-type). Let an editor crop a cover and set a focal point while retaining the original for other uses. Offer alt text or an explicit decorative flag where allowed, caption, credit and locale-specific overrides.
2. Define named recipes for thumbnail, card and hero sizes with fit, format and quality. Run bounded decoding and [image transformations](https://supabase.com/docs/guides/storage/serving/image-transformations) outside the database process. Correct orientation, strip private location metadata and record dimensions and recipe version.
3. Generate responsive sources and placeholders. Scope cache keys to project, immutable version, placement parameters, recipe and audience. Recheck private access on delivery. Distinguish revocable proxy links from provider URLs valid until expiry.

**Verify** Reuse the same portrait on mobile and desktop, change one crop during processing and retry a failed job. Check the selected pixels, dimensions, alt text and missing GPS metadata. Revoke access and repeat through a warm cache and an old URL.

**Stop** Reject oversized decodes and arbitrary transform parameters. Never reuse a private response for a public request or claim immediate revocation for an unrevocable URL.

## C04 Edit structured rich text with typed references

**Requires** C01

**Files** In Hemocortex, schema validator, Studio editor, versioned block codec, reference tables and client fixtures. In Vampiric Web, reusable renderers and export tests.

- [x] Validate a [versioned block document](../schema/rich_text.blood) with stable keys, marks, HTTPS links, row references and inline images. Generate canonical JSON and visible text.
- [x] Save the [document and references](../assets/README.md#structured-story-bodies) atomically in a Blood host. Verify rollback, permission changes and a restored copy.
- [x] Detach a body with its inline placements and outgoing links in the host's delete transaction. Reopen the pinned original and changed cover from [two recovery points](../docs/operations.md#recover-a-story-after-replacing-its-cover).
- [x] Import and export a [bounded Portable Text subset](../schema/portable-text.md). Report an unsupported node's location without returning partial content. Exercise a repaired story with a remapped image and a row annotation.
- [x] [Render and preview](../assets/render.blood) authorized content in one snapshot. Exercise escaped HTML, typed components and snippets under concurrent revocation.
- [x] [Edit a local draft in Studio](../studio/backend/README.md#edit-a-local-rich-text-draft). Reorder keyed blocks, preview marks and links, undo and exchange both document formats. Reject private references in this standalone editor.
- [x] [Declare body rules](../examples/content/schema.json) separately from document values. Restrict blocks and marks, check declared link targets offline and reject a write that violates the host's permissions.
- [x] [Prepare a native attributed-text view](../assets/README.md#display-a-story-in-a-native-app) of a saved field. [Test UTF-16 ranges, inline PNG reuse and row taps](../assets/native_tests.blood) after edits and permission changes.
- [x] [Mount Studio’s editor in an authenticated app](../studio/backend/README.md#edit-a-saved-rich-text-field-in-an-app). Save a field with a private row link and pinned PNG. [Restore the story](../studio/backend/local/rich_field_tests.blood), compare Portable Text and native output, and deny reads after access changes.
- [x] [Save and reopen a field in Chromium](../studio/backend/local/rich_browser_tests.blood) at 390 and 1,440 pixels. Check the linked row, pinned image, caption and alt text. Refuse a save from a tab that still holds the old revision.
- [x] [Display the attributed view in a native Linux terminal app](../examples/reader/README.md). [Compare the span and block keys, row mark and PNG](../examples/native_story_tests.blood) with Portable Text and verify the rendered output [after a Daily restore](PROGRESS.md#read-a-story-after-daily-recovery).
- [x] [Edit an existing field in a Linux terminal](../examples/reader/README.md#edit-a-saved-field) and [download saved Portable Text from Studio](../studio/backend/README.md#edit-a-saved-rich-text-field-in-an-app) with explicit host permission. [Compare independent edits](../studio/backend/local/rich_native_editor_tests.blood), marks, link targets, image versions, crop, focal point and exported bytes after recovery. Reject stale saves and withdrawn access.
- [x] [Insert blocks, spans, typed row links and pinned images](../examples/reader/README.md#insert-blocks-and-references) in the terminal and Studio. [Initialize the same empty field independently](../studio/backend/local/rich_insert_tests.blood) and compare canonical data, Portable Text, links and PNGs after restore. Reject a save if a choice is withdrawn or rebound.
- [x] [Normalize plain-text pastes](../schema/rich_paste.blood) in the [terminal](../examples/reader/README.md#paste-plain-text) and [authenticated Studio](../studio/backend/README.md#edit-a-saved-rich-text-field-in-an-app). Append unmarked paragraphs with stable keys, escape markup and undo the whole paste. [Compare both clients after restore](../studio/backend/local/rich_paste_tests.blood), including withdrawn access and preserved links and image versions.
- [x] [Import Portable Text into a saved field](../assets/README.md#import-portable-text-into-a-saved-field) under the host's current field policy and expected revision. [Test both old and incoming references](../assets/portable_tests.blood), exact image versions, rollback on late denial and export after restore. Reject an empty replacement.
- [x] [Enforce Studio's current editor choices](../studio/backend/README.md#import-portable-text-with-the-editors-permissions) on both bodies before and after import. [Retarget a marked span and move a pinned image in two clients](../studio/backend/local/rich_import_tests.blood). Compare exports and original bytes after restore. Refuse damaged originals and overlong pastes without saving a truncated field.
- [ ] Complete C01, including larger files, database import, legacy mapping and generated clients.

1. Use [Portable Text](https://www.sanity.io/docs/studio/block-content) as an interchange reference. Define ordered blocks, spans, marks, annotations and typed custom blocks with stable keys. Let each field restrict types, link schemes, nesting and size. Validate on write from every client, including direct imports.
2. Provide keyboard editing, paste normalization, links to rows, inline images, undo and a preview. Save document, revision, reverse references and a deterministic plain-text projection atomically. Keep the format usable before native JSONB lands. Add indexed path queries when P02 is available.
3. Render allowed blocks to escaped HTML, plain text and native client components. Include Portable Text import and export with an explicit report of unmapped blocks. Preserve unknown content on read or refuse an unsafe rewrite. Keep generated HTML out of the canonical document.

**Verify** Import a story with a marked link and inline cover, move the block, edit the link, save and export. Compare keys, annotation targets, visible text and image versions across clients. Reject dangling marks, unsafe URLs, missing targets and inaccessible references without changing the original.

**Stop** Never flatten unsupported blocks silently. A renderer must not execute author-supplied markup or reveal a private target through a preview, snippet or static export.

## C05 Review drafts and publish a consistent revision

**Requires** C04 P04 L03

**Files** Hemocortex owns revision history, reference queries and Studio diff. Vampiric Web owns reusable app preview and static export. Voxel North’s Voxel Sites owns Canvas and the editorial workflow for Site + CMS, including approvals, scheduling and publishing.

- [x] [Save and preview private revisions](../publishing/README.md) by locale. Compare keyed blocks, merge independent edits and append a new draft to undo an edit. Recheck access and pinned images.
- [x] Publish or withdraw a reviewed set together with outbox work. Test changed grants, changed dependencies, rollback and simultaneous edits.
- [x] [Check the restored catalog](../tools/maintenance/publication_drill_tests.blood) before retiring an older encrypted copy. Keep unpublished content private.
- [ ] Connect Studio review, presence, comments, scheduled release and delivery through the export and cache workers. Exercise hosted recovery and withdrawal.

1. Keep immutable revisions and separate [draft and published views](https://www.sanity.io/docs/content-lake/perspectives). Pin a preview to an authorized revision set and locale. Show block-level diffs, incoming references and changes to related assets. Undo by creating a new revision.
2. Check expected versions on save. Offer a three-way merge for independent block edits. Present competing edits to the same block for review. Add presence and comments without treating transient cursor events as durable edits.
3. Let a publisher review related stories and assets as a set. Check access and dependencies again at release time. Commit the published pointers and outbox entries for cache invalidation and export together. Dispatch after commit. Keep prior output available until a complete replacement is ready.

**Verify** Have two editors change a story while a reader follows the live page. Schedule a release with an unavailable image, repair and retry. Crash after commit and before dispatch, then resume. The reader sees either complete revision. Withdraw it and confirm search, cached pages and exports converge without exposing drafts.

**Stop** Keep editorial decisions in the consuming app. A database or Studio installation must work independently. A stale approval, failed asset check or denied reference blocks publication.
