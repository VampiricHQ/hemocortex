# Portable Text for a structured text field

The [Blood converter](portable_text.blood) exchanges one JSON array with a [structured text v1 field](README.md#structured-text-values-v1). It runs without network, storage or credentials. The [Portable Text specification](https://github.com/portabletext/portabletext#readme) describes the array, blocks, child spans and block-local annotations. The [Sanity block reference](https://www.sanity.io/docs/studio/block-type) describes configurable styles, decorators and lists. This converter supports the subset below. A receiving editor needs explicit definitions for the three `hc` types.

## Import, edit and export

Use the host's trusted project and field policy for both directions. The following array represents the same story as the [native example](README.md#structured-text-values-v1).

```json
[
  {
    "_type": "block", "_key": "intro", "style": "normal",
    "children": [
      {"_type": "span", "_key": "first", "text": "Read ", "marks": ["emphasis"]},
      {"_type": "span", "_key": "second", "text": "next", "marks": ["next_story", "emphasis"]}
    ],
    "markDefs": [
      {"_type": "hcDecorator", "_key": "emphasis", "decorator": "strong"},
      {"_type": "hcRow", "_key": "next_story", "target": {"project": 8, "table": "stories", "row": 4}}
    ]
  },
  {
    "_type": "hcImage", "_key": "photo",
    "placement": {"key": "photo", "asset": {"project": 8, "id": 2, "version": 1}, "alt": "Bay"}
  }
]
```

The [native tests](portable_text_tests.blood) import this story, edit the second span and image version, add crop and focal coordinates, export and reimport it. These are the public functions in `hc_schema`.

```blood
pub fn import_portable_text(raw: str, project: i64, field: RichField) -> RichReview fails { PortableProblem }
pub fn export_portable_text(project: i64, field: RichField, doc: RichText) -> str fails { PortableProblem }
```

Import returns canonical native JSON, visible text (`Read next`), ordered image placements and linked rows. To edit, call `parse_rich_text(review.canonical, project, field)`. Call `project_rich_text(project, field, doc)` again after edits. Export validates the edited value and returns a complete array.

Before saving, authorize and resolve every row and image version, check the host revision and commit the value, text and references together. Authorize any disclosure of target IDs before export. Escape text and attributes for the rendering context. The converter never fetches a URL or resolves a dataset reference.

## Supported shapes

Each top-level item, child span and annotation requires `_type` and `_key`. The table lists its other fields. Additional fields fail validation.

| Type | Fields and meaning |
| --- | --- |
| `block` | Nonempty `children` array of spans. Optional `style` is `normal` (default), `h1` through `h6` or `blockquote`. Optional `markDefs` defaults to `[]`. |
| Bullet block | Use `listItem` set to `bullet` on a normal block. The integer `level` defaults to 1. Start at 1 and deepen by at most one level at a time, up to the field limit of 4. Omit `level` outside lists. |
| `span` | Nonempty `text` without ASCII controls and optional `marks` string array. `strong`, `em` and `code` map to bold, italic and code. Other marks must name a local definition. |
| `link` definition | An `href` of at most 2,048 bytes matching the native HTTPS policy, with a lowercase ASCII hostname containing a dot, no credentials, no explicit port and no control bytes. |
| `hcDecorator` definition | A `decorator` of `strong`, `em` or `code`. This keeps a named style key such as `emphasis` distinct from the style name. |
| `hcRow` definition | A `target` with the same positive `project`, a `table` identifier and positive `row`. Preserve signed 64-bit integer IDs when transferring through other clients. |
| `hcImage` top-level object | One [image placement](README.md#file-and-image-fields) in `placement`. Its `key` repeats `_key`. Keep the same project, asset ID and immutable version. Alt text is required by default. Caption, decorative flag, crop and focal point follow the field policy. |

Block, span and mark keys share one namespace. Each annotation must be used in its defining block. Repeat its definition in other blocks only with identical content. Each span can use at most one mark per style and one link, either external or to a row. The ordinary decorators reserve `strong`, `em` and `code` as native mark keys. A native style with the matching key exports as a plain decorator.

Native keys matching `[a-z][a-z0-9_]{0,47}` pass through unchanged except for the reserved `ptkey_` prefix. Other external keys, including ones starting with that prefix, must match `[A-Za-z0-9_-]{1,21}`. Import encodes those keys as `ptkey_` plus lowercase hexadecimal bytes. Export checks this mapping in reverse. Avoid the reserved prefix when creating native keys. Block order, span order, mark use order, keys and targets survive conversion. Defaults, whitespace and the order of global mark declarations may change as definitions move between blocks and the native document.

## Rejections and limits

Unknown nodes, custom styles, unknown annotations, extra or duplicate fields, unused definitions, inline objects, numbered lists, empty spans, hard line breaks inside spans, raw image references and unresolved marks fail the conversion. Translate dataset-specific references to authorized local targets first. No HTML or asset byte import is provided.

Both the input array and the exported JSON have a 65,536-byte limit. Native canonical JSON must fit the field budget, at most 40,960 bytes. Native limits also apply to 128 blocks, 512 spans of up to 4,096 bytes each, 128 distinct marks, 32 row annotations and 32 images. A frequently reused link may exceed the export limit as each block needs its own definition.

On failure, keep the prior value. `PortableProblem` carries a fixed `code` and one-based `block`, `child` and `mark` positions. Zero means unavailable. With a child, `mark` indexes the span's `marks`. Otherwise it indexes `markDefs`. An `unresolved_mark` at `(2, 1, 4)` identifies the fourth mark on the first span of the second block. `native_constraints` covers final native validation, including its byte budget. `invalid_document` means a typed edit failed native validation. `lossy_key` and `ambiguous_mark` indicate keys that cannot round-trip. The converter returns one diagnostic without source values or partial content.
