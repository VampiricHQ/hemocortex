# Hemocortex schema v1

`hc_schema` is a standalone Blood 0.0.30 package with no dependencies or capabilities. It owns the file format used by the Studio schema download and import. The same validator runs on local and Cloud Studio. Destination comparison, permissions and storage belong to the backend.

Include `schema` as a workspace member and add `Dep { name: "hc_schema", caps: [] }` to the consuming package. For an offline checkout copy `package.blood` and `document.blood` together from the same revision. Record the source revision or file digests in the consuming project.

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
