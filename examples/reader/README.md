# Read and edit a saved story in a Linux terminal

This Blood client renders an authorized [native view](../../assets/README.md#display-a-story-in-a-native-app). It reads one JSON document from standard input and writes a styled story to a UTF-8 terminal with truecolor support. It has no filesystem or network access. The [sample host](../native_story.blood) handles the journal, uses a fixed fictional owner and checks each row and image. Use only disposable example data.

## Open the example

Start in the Hemocortex workspace with Blood 0.0.24. Choose a new private directory. The app sends the **whole original PNG**, including any pixels outside a placement’s crop. Pipe the response directly to the client and keep it out of logs.

```sh
set -euo pipefail
umask 077
work=$(mktemp -d)
db="$work/live.hcx"
example="$work/hc_example"
reader="$work/hc_story_reader"
blood build hc_example.main --frozen --release -o "$example"
blood build hc_story_reader.main --frozen --release -o "$reader"
"$example" "$db" story-init
"$example" "$db" story-native | "$reader"
```

The sample shows **Visit Harbor** in bold with an underline, a row action `[3 story]`, one tiny image and the alt text *Moon detail*. The number in an action identifies the displayed revision. The name identifies the mark. Ask the host to open it.

```sh
"$example" "$db" story-follow 3 story
"$example" "$db" story-replace
"$example" "$db" story-native | "$reader"
"$example" "$db" story-follow 4 story
```

Both actions return `"Harbor"`. The cover changes to version 2. The body keeps its original PNG at version 1. Reusing revision 3 after the edit fails. Reload the story before following a link again. The host resolves the current mark, checks the whole field and looks up the destination under the current owner's permissions. Keep the host's project and row IDs out of the request. In a real app derive the principal from the authenticated session and invalidate views when the database lineage changes.

## Edit a saved field

After `story-replace`, use the [terminal editor](interactive.blood) through the trusted example host. Pass the revision you just read. The host opens the saved field and shows its block and span keys. Enter one command per line and finish with `save`. For a repeatable exercise use a private input stream.

The example process owns its local journal while the editor is running. Close other owners first. In a multi-user app, mount the editor in the process that already owns the database and bind the signed-in session for every operation.

```sh
"$example" "$db" story-edit 4 <<'EDIT'
text label Return to Harbor 🌕
style intro h2
alt detail Moon above the harbor
caption detail By moonlight
up detail
show
save
EDIT
"$example" "$db" story-native | "$reader"
"$example" "$db" story-follow 5 story
"$example" "$db" story-export > "$work/edited.json"
```

The edited image now comes first. The heading keeps its bold text and private row action. Its action opens **Harbor** at source revision 5. The inline PNG stays at version 1 even though the cover uses version 2. The export contains private project, table, row and asset references. Keep it private. Use `story-native` to read your changes. The `story-read` fixture check and the recovery recipes expect the original sample text and revisions, so run them on a new fixture.

| Command | Effect |
| --- | --- |
| `text SPAN WORDS` | Replace a single span without changing its marks. |
| `style BLOCK STYLE` | Choose `paragraph`, `quote`, `h1` through `h6`, or `bullet1` through `bullet4` where the field and surrounding list permit. |
| `add STYLE WORDS`, `append BLOCK WORDS` | Create a new text block at the end, or add a separate span to a text block. |
| `paste`, `paste "First\nSecond"` | Preview a multiline plain-text paste, or append paragraphs from one quoted JSON string. One undo removes the entire paste. |
| `row SPAN CHOICE`, `unlink SPAN` | Set or remove a typed row link on this span. Other spans keep their links even if they shared the original annotation. |
| `image CHOICE ALT` | Add a block with the chosen PNG version and its own alt text. |
| `alt IMAGE WORDS`, `caption IMAGE WORDS` | Change presentation while preserving the asset version, crop and focal point. A trailing space after the image key clears the caption. |
| `up BLOCK`, `down BLOCK` | Move a block one place. |
| `show`, `undo` | Check current access and print the draft, or undo the most recent change. |
| `save`, `cancel` | Commit one new revision, or discard the draft. End of input also discards an unfinished edit. |

The editor accepts 64 commands and 65,536 input bytes with at most 4,160 bytes per command line. Invalid commands, unsupported formatting and empty saves fail without changing the field. Reload after conflicts. Only the explicitly authorized host can commit. The original `hc_story_reader.main` entry still accepts display data only.

### Insert blocks and references

Continue from revision 5 above. The example offers `harbor` for the permitted row and `moon` for the image already pinned on the detail block. Use `show` to see available choices and generated keys. The two spaces after `block_1` preserve a leading space in the new span.

```sh
"$example" "$db" story-edit 5 <<'EDIT'
add h2 Sail
append block_1  home 🌕
row span_2 harbor
image moon Harbor at night
caption photo_1 From the water
show
save
EDIT
"$example" "$db" story-follow 6 row_1
"$example" "$db" story-native | "$reader"
```

The heading has two distinct spans. Only the second opens **Harbor**. The new image has its own caption and shares the original PNG at version 1. New keys use Studio’s first available number across the whole document. For a different story, use the keys the editor actually displays.

### Paste plain text

Run `"$example" "$db" story-edit 6` after the insertion exercise. Type `paste`, press Enter and **wait for the paste prompt** before pasting text. The regular command prompt treats each line as a command. In paste mode a line reading `save` becomes an ordinary paragraph. Press Enter, then Ctrl+D on an empty line to preview. Type `undo` to remove all pasted paragraphs together, `save` to commit, or `cancel` to discard the edit.

For a pipe, use one JSON string on the same line as `paste`. Use a JSON encoder for untrusted input. Ending a pipe in multiline paste mode discards the draft.

```sh
"$example" "$db" story-edit 6 <<'EDIT'
paste "The pier\r\n\nMoonlight\t on the water"
show
save
EDIT
```

The [shared normalizer](../../schema/rich_paste.blood) appends one unmarked paragraph per nonblank line. It recognizes CR, LF, CRLF and Unicode line and paragraph separators. It trims and collapses runs of ordinary spaces, tabs and nonbreaking spaces. HTML, Markdown, URLs and apparent commands stay literal. No pasted text can attach a row or image. Existing keys, annotations and exact image versions stay intact.

The two editors accept 4 KiB of UTF-8 per paste after counting CRLF as one byte. The resulting document must fit 24 blocks, 48 spans, 8 KiB of canonical JSON, Studio’s form budget and any tighter field rules. Blank input, control codes, directional overrides, object placeholders or any invalid line reject the whole paste. The field must allow paragraphs. An embedded client can call `hc_story_reader.paste(mut draft, text)` with the original string.

### Embed the editor

Install `hc_story_reader` with Clock and Stdio grants alongside `hc_assets`. Bind the signed-in session's `sql.Db`, `hc_assets.Host` and `hc_assets.RichHost` and implement `hc_story_reader.EditorHost.allow`. Recheck the edit grant and any row and exact-version allowlists using the supplied transaction, subject and target. See the [fictional owner](../story_editor.blood) and a [shared Studio policy](../../studio/backend/local/rich_native_editor_tests.blood).

Allow an empty `opening.review` only when the session may initialize the field. To permit reference insertion, implement [`EditorHost.choices`](choices.blood) in the same transaction. The default menu is empty. Offer at most 16 rows and 16 exact PNG versions. Use a unique identifier and a printable label of up to 96 bytes for each choice. Show only labels and names safe for this session. Keep their order and meaning stable. A changed menu, lost grant or changed image bytes invalidates the edit, including a change between the write and its final check. The terminal accepts choice names and never takes raw target IDs.

Call `hc_story_reader.edit(target, revision)` for the terminal session or use `begin_edit`, `change` and `save` from your own UI. Keep drafts private within that session and discard them on sign-out, recovery or database replacement. The [save path](editor.blood) opens an immediate transaction, rechecks the subject, field rules, revision, saved body, link access, pinned originals and host permissions, then reads the new version before commit. No transaction remains open while waiting for input. `export_saved(target)` rereads the current authorized field and returns Portable Text. Export only to a caller permitted to receive the references.

The cross-client tests start two copies from one journal. They edit an existing story and [initialize an empty field](../../studio/backend/local/rich_insert_tests.blood) through Studio’s signed form and the terminal editor. They compare canonical documents, authorized Portable Text downloads and native responses including pinned bytes after restore, then check for stale revisions and withdrawn access.

```sh
blood test --engine native --frozen examples/reader/insert_tests.blood examples/story_editor_tests.blood \
  examples/story_paste_tests.blood schema/rich_paste_tests.blood studio/backend/local/rich_paste_tests.blood \
  studio/backend/local/rich_native_editor_tests.blood studio/backend/local/rich_insert_tests.blood
```

## Compare a Daily restore

For this exercise, run both blocks in [Open the example](#open-the-example) through `story-replace` and the revision 4 read. Build the maintenance operator and save the authorized responses privately before capture. The CLI action `story-export` produces Portable Text with attachment references. The separate `story-native` response carries the rendered text ranges and pinned PNG bytes.

```sh
maint="$work/hc_maintain"
blood build hc_maintain_cli.main --frozen --release -o "$maint"
"$example" "$db" story-export > "$work/portable.json"
"$example" "$db" story-native > "$work/display.json"
"$reader" < "$work/display.json" > "$work/before.ansi"
```

Follow [Review the policy](../../docs/operations.md#review-the-policy) with the [one-week policy](../backup/daily-week.json) and the same `work` directory. Run [Apply and run](../../docs/operations.md#apply-and-run) through `policy restore`, then return here for the story checks. Replace `from-policy` if you chose a different restore directory.

```sh
restored="$work/from-policy/database.hcx"
"$example" "$restored" story-export | cmp - "$work/portable.json"
"$example" "$restored" story-native | cmp - "$work/display.json"
"$example" "$restored" story-native | "$reader" | cmp - "$work/before.ansi"
"$example" "$restored" story-follow 4 story
```

The [host test](../native_story_tests.blood) checks block and span keys, the row annotation, the exact pinned bytes and denial after a transfer of ownership. The [release rehearsal](../../roadmap/PROGRESS.md#read-a-story-after-daily-recovery) also removed the live journal from the rehearsal before restore.

## Rendering limits

- The reader accepts one host-generated version 1 response up to 1 MiB. This host caps the original PNGs at 256 KiB combined. Keep the authenticated transport and response limits in your own application.
- [Text rendering](ranges.blood) consumes absolute UTF-16 offsets against the original UTF-8 text, including emoji and combining marks. The reader rejects split scalars, mismatched lengths and control sequences. It displays HTTPS links as text and never opens a browser.
- [Image rendering](image.blood) supports bounded, noninterlaced 8-bit PNGs without a palette. It validates the focal point, keeps the selected crop at its original aspect ratio, composites transparency over gray and fits the result into 36 columns by 12 rows. Tiny images keep their natural size.
- The reader validates and renders the full response before showing anything. Invalid input returns exit code 2. The terminal is a private display surface. Anyone who can read the scrollback can see what was displayed.
