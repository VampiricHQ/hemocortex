# Hemocortex schema

`hc_schema` is a standalone Blood 0.0.30 package with no dependencies or capabilities. It owns the file format used by the Studio schema download and import. The same validator runs on local and Cloud Studio. Destination comparison, permissions and storage belong to the backend.
`hc_schema` is a standalone Blood 0.0.24 package with no dependencies or capabilities. It owns the file format used by the Studio schema download and import. The same v1 validator runs on local and Cloud Studio. Destination comparison, permissions and storage belong to the backend. [Content schema v2](#review-a-content-schema-v2) is available for local review and explicit Blood integrations.

## Studio schema v1

Include `schema` as a workspace member and add `Dep { name: "hc_schema", caps: [] }` to the consuming package. For an offline checkout copy the complete package from one revision. Record the source revision or file digests in the consuming project.

```blood
namespace example

pub fn column_count(raw: str) -> Option<u64> {
    let document = hc_schema.parse(raw) ?? return .None
    let count = 0u64
    for table in document.tables { count += table.columns.len() }
    .Some(count)
}
```

`parse` accepts up to 40,960 bytes of UTF-8. The document requires `format` set to `hemocortex-schema`, integer `version` 1 and up to 32 tables. Each table requires a name, body kind and up to 12 columns. Each column requires a name and kind. Supported kinds are `text`, `number` and `boolean`. Names must pass `identifier` and be unique in their scope. Reserved column names, unknown fields and duplicate keys are invalid. Policies, IDs, credentials and rows are outside this format.

`encode` validates a constructed document and preserves table and column order. Review approvals bind the exact supplied bytes. Keep the original file through confirmation. Run `blood test --engine native schema/` from the Hemocortex workspace root.

## Studio API access v1

The owner can export a separate `hemocortex-access.json` from Studio. It contains all table policies and field visibility decisions, including hidden names. Keep it private. A schema deployment key only handles definitions. The [Vamp access commands](../docs/app-clients.md#deploy-api-access-with-vamp) use separate reader and publisher keys. A CLI approval binds the exact file bytes, including whitespace.

```json
{"format":"hemocortex-access","version":1,"tables":[{"name":"forecasts","kind":"text","policy":"public","columns":[{"name":"temp","kind":"number","exposed":true},{"name":"internal","kind":"text","exposed":false}]}]}
```

`hc_schema.parse_access` and `encode_access` accept explicit `closed`, `owner` or `public` policies and a boolean `exposed` on every column. Table and column names, kinds and limits follow schema v1. An empty project can be exported. The [Studio review](../studio/backend/README.md#transfer-api-access) needs at least one table. An upload can include whitespace up to the 56 KiB file limit. Studio normalizes it to compact JSON for confirmation.

`hc_schema.app_projection(schema, access)` returns the app-visible document in schema order. Both inputs must cover exactly the same names and types, including closed tables and hidden fields. It returns `.None` on a mismatch. The projection excludes closed tables and hidden columns. It cannot distinguish an owner-only table from a public one. Review policies separately in the destination.

For offline reviews, `hc_schema.compare_access(source, target)` compares two validated access exports by name, ignoring their order. It separates missing definitions, type changes, policy changes and field exposure changes. A missing table contributes one entry for the whole table. The report contains private names. See the [CLI check](../docs/app-clients.md#check-for-access-drift) for a result without those names.

## Review a content schema v2

The [story schema](../examples/content/schema.json) declares a rich body, a published flag, a cover with required alt text, an ordered gallery and a text file. The [body](../examples/content/body.json) pins the first image version while the [cover](../examples/content/cover.json) uses version 2. The [gallery](../examples/content/gallery.json) uses a different crop for the same original. The [download](../examples/content/download.json) has a caption. All IDs are fictional.

Review the declaration locally in standalone Studio under **Rich text → Review content schema**. The browser accepts up to 16 KiB and offers canonical JSON. For up to 40 KiB, use the development maintenance tool from the repository root.

```sh
blood build --frozen hc_maintain_cli.main -o tmp/hc_maintain
tmp/hc_maintain content review examples/content/schema.json
tmp/hc_maintain content validate examples/content/schema.json stories body 8 examples/content/body.json
tmp/hc_maintain content validate examples/content/schema.json stories gallery 8 examples/content/gallery.json
```

The matching development CLI accepts `vamp db content review` and `vamp db content validate` with the same arguments. Set `VAMP_HC_MAINTAIN` to the trusted absolute executable path. Review reports table and column counts and required capabilities. Validation checks one rich body or one placement list by project. The body example has one placement and one row link. The gallery has two placements. The tool returns counts without echoing the value. A rejected input exits with code 2.

**Keep the two schema versions separate.** The v1 importer rejects v2. The [v2 parser](content.blood) checks 1–32 named tables with 0–12 additional columns per table and the same naming rules as v1. Scalar kinds remain available. A table can also declare a `rich_text` body with explicit `blocks` and `marks` lists, including an empty marks list. Use `list_item` for list entries and a `row` annotation for a linked story. Inline images require alt text. File and image columns use the [placement rules](#file-and-image-fields). Unknown properties, duplicate declarations and options on incompatible kinds fail review.

```blood
namespace example

pub fn article_schema(raw: str) -> Option<hc_schema.ContentSchema> {
    hc_schema.negotiate_content(raw, ["rich_text","row_links","image","gallery","file"])
}
```

For review, use `parse_content`, `content_requirements` and `encode_content`. Before using the fields, supply the host's supported features to `negotiate_content`. A multi-file column requires both `file` and `file_list`. An image gallery needs both `image` and `gallery`. Supporting a field kind does not establish support for every media type. Enforce the host's codec and file limits separately.

Offline validation checks that target tables exist in the declaration. Only the host can check the actual row, asset version, file type, permission and expected revision. The [application test](../assets/content_schema_tests.blood) uses the negotiated field rules in one transaction, checks rollback on an inaccessible link and reopens the committed story. Schema review never creates a table, uploads a file or grants access.

## Daily backup policy v1

The separate [backup policy parser](backup.blood) is shared by the maintenance tool and local Studio. Include this file alongside the package manifest when using `hc_schema.parse_daily`. A policy is a separate JSON file, never part of a schema import. The parser validates the six required fields, a 24-hour UTC time, 1–366 retained copies, a daily or weekly drill and alias syntax. The optional `retainDays` field adds a [minimum age of 1–365 days](../docs/operations.md#choose-when-daily-copies-expire) before a verified replacement can retire older copies. An absent field preserves the count-only policy. An explicit null is invalid. It has no filesystem or environment access. Only the [maintenance tool](../docs/operations.md#schedule-encrypted-offline-backups) resolves aliases, checks the source and prepares an approval.

## Protection lag report v1

The operator, Vamp CLI and standalone Studio share [`parse_protection_lag`](protection_lag.blood) and [the drill goal helpers](recovery_report.blood). The parser checks sequence counts, timestamps and alert conditions in a report of up to 4 KiB. See [Monitor protection lag](../docs/operations.md#monitor-protection-lag) for sampling and operational limits. A report carries no authority to restore or expire a copy.

## File and image fields

[Asset field fragments](assets.blood) are separate from v1 schema import. A host can parse a field with `parse_asset_field` and its value with `parse_placements`. For example, a gallery field can use

```json
{"name":"gallery","kind":"image","many":true,"max":12,"alt":"required"}
```

The value is an ordered array. A placement key belongs to one use of an immutable version. Two placements can reuse a single original with different crops and descriptions.

```json
[
  {"key":"lead","asset":{"project":8,"id":2,"version":1},"alt":"A moonlit harbor"},
  {"key":"detail","asset":{"project":8,"id":2,"version":1},"alt":"A fishing boat","crop":{"x":2000,"y":2500,"width":4000,"height":3000}}
]
```

Coordinates use a top-left origin and integer units of 1/10,000 of the image. The empty array detaches every placement. A single file or image field allows at most one placement. A gallery declares a maximum of 2–32. Fields accept at most 4,096 bytes and placement lists at most 40,960 bytes. See the [boundary tests](assets_tests.blood) for invalid keys, crops, media types and project IDs. Check row and original access before calling `matches_asset` with trusted metadata.

## Structured text values v1

Use the [Portable Text guide](portable-text.md) for bounded import and export, custom image and row annotations, and diagnostics for unsupported nodes. This converter operates on a field value independently of Studio schema transfer.

The [structured text codec](rich_text.blood) validates one field value and returns the references a host must check before saving. Include `document.blood`, `assets.blood` and `rich_text.blood` from the same revision in an offline copy of the package. This value format has its own version. Schema v1 imports still accept only text, number and boolean columns.

For example, this story links the word “next” to another row and uses an image after the paragraph.

```json
{
  "version": 1,
  "blocks": [
    {"key": "intro", "kind": "paragraph", "spans": [
      {"key": "first", "text": "Read ", "marks": ["emphasis"]},
      {"key": "second", "text": "next", "marks": ["next_story", "emphasis"]}
    ]},
    {"key": "photo", "kind": "image", "image": {
      "key": "photo", "asset": {"project": 8, "id": 2, "version": 1}, "alt": "Bay"
    }}
  ],
  "marks": [
    {"key": "emphasis", "kind": "bold"},
    {"key": "next_story", "kind": "row", "target": {"project": 8, "table": "stories", "row": 4}}
  ]
}
```

Choose the project and field policy from the host's trusted context. This example allows a subset of the available block and mark types.

```blood
namespace example

pub fn review_story(raw: str, project: i64) -> Option<hc_schema.RichReview> {
    let field = hc_schema.RichField {
        blocks: ["paragraph", "image"],
        marks: ["bold", "row"]
    }
    hc_schema.review_rich_text(raw, project, field)
}
```

For project 8, `text` is exactly `Read next`. A newline separates successive text blocks. Image metadata, URLs and row identifiers stay out of the projection. The review returns canonical JSON in `canonical`, ordered placements in `images` and one reference per row annotation in `rows`, ordered by first use. Inside the edit transaction, check the expected row revision and authorize every row and image version. Pass trusted image metadata to `matches_asset(rich_image_field(field), project, placement, metadata)`. Save the value, text and references together. Recheck permissions before expansion.

Use `parse_rich_text(raw, project, field)` to obtain editable blocks. After edits, call `project_rich_text(project, field, doc)` for the complete review or `encode_rich_text(project, field, doc)` for just the JSON. A rejected value returns `.None`. Keep the prior revision intact. Escape author text when rendering it.

- Block, span and mark keys share one unique namespace. An image placement repeats its block key. Every mark must be used and every span reference must resolve. A span can have at most one link.
- Defaults allow paragraphs, headings at levels 1–6, quotes, list items and images with required alt text. A list starts at level 1 and can deepen by one level at a time, up to `max_depth` of 4.
- Mark kinds are `bold`, `italic`, `code`, `row` and `link`. A link uses `href` with an absolute HTTPS address, a lowercase ASCII host and no credentials or explicit port. Remove `link` from the field policy to disable external links.
- Both input and canonical JSON must fit `max_bytes`, up to 40,960 bytes. A value allows 128 blocks, 512 spans of up to 4,096 bytes each, 128 marks, 32 linked row annotations and 32 image placements. See the [codec tests](rich_text_tests.blood) for boundaries and rejected edits.
