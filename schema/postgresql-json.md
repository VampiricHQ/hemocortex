# Project JSON fields in a Blood host

[PgJson](pg_json.blood) and its [query methods](pg_json_query.blood) provide explicit application-level conversions for nullable Hemocortex `TEXT` columns. They work in the dependency-free `hc_schema` package. The host owns column mappings, SQL binding and permission checks. Native JSON types, SQL operators, indexes, client negotiation and automatic schema imports remain outside this package.

## Import and read

Choose one `PgJsonMode` per column and keep it in the host schema.

- `.Json` preserves the complete input as supplied, including whitespace, repeated keys, escapes and numeric spelling. Projections return the selected value's original JSON text. Object-key lookup selects the last occurrence of a decoded key.
- `.Jsonb` keeps the last occurrence of each decoded key. It orders object fields by UTF-8 key length, then by byte value. Every array keeps its original order and repetitions. Strings are decoded and re-encoded. Exact numbers keep their fractional scale and negative zero becomes zero. This representation is normalized JSON text for the host, independent of PostgreSQL’s internal binary layout.

Use `PgJson.parse(raw, mode)` to validate an import and bind `doc.sql_value()` as optional text. Read that column with `PgJson.from_sql(value, mode)`. An absent SQL value represents SQL NULL. For JSONB, the decoder refuses noncanonical stored spellings. Pass external text through `parse` before storing it.

```blood
namespace example

pub fn final_title(raw: Option<str>) -> hc_schema.PgProjection
    fails { hc_schema.PgJsonError } {
    let doc = hc_schema.PgJson.from_sql(raw, .Jsonb)?
    doc.path(["parts", "-1", "title"])?
}
```

For a JSONB input of `{"parts":[{"title":"First"},{"title":null}]}`, this path returns `.JsonNull`. Swapping the array elements selects `"First"`.

## Projections and containment

| PostgreSQL expression | Host call |
| --- | --- |
| `doc -> 'part'` | `doc.key("part")?.json_value()` |
| `doc ->> 'part'` | `doc.key("part")?.text_value()` |
| `doc -> -1` | `doc.index(-1)?.json_value()` |
| `doc #> '{parts,0,title}'` | `doc.path(["parts","0","title"])?.json_value()` |
| `doc #>> '{parts,0,title}'` | `doc.path(["parts","0","title"])?.text_value()` |
| `doc @> other` | `doc.contains(other)?` for two JSONB inputs |

Inspect the `PgProjection` before reducing it to SQL-compatible output when the reason for an absent value matters.

| Projection | Meaning | JSON result | Text result |
| --- | --- | --- | --- |
| `.SqlNull` | The source SQL column was NULL | None | None |
| `.Missing` | The key, index or complete path did not match | None | None |
| `.JsonNull` | An actual JSON null | Some(`null`) | None |
| `.Value { json, text }` | A present non-null value | JSON spelling | Decoded string or the JSON spelling for other values |

The JSON string `"null"` produces `.Value`. Its text result is the four letters `null`. Array indexes start at zero and count backwards from the end for negative integers. A text key of `"0"` looks for that object member. A path interprets it as an index only when it reaches an array. An empty path selects the root. On a JSONB scalar root, the integer operator accepts 0 and −1, while a nonempty path finds no nested structure.

For JSON, a path picks the last **complete** match. In `{"k":{"a":1},"k":{}}`, the path `["k","a"]` still finds 1. Looking up `"k"` alone selects the empty object. JSONB has already dropped the earlier member, so the nested path is missing.

JSONB containment returns `None` if either SQL operand is NULL. Objects require every requested key with a containing value. Arrays require each requested element to match one peer at that level. Ordering and multiplicity do not constrain containment. A top-level array can contain a primitive directly. Nested arrays do not flatten, and fields from distinct array elements cannot be combined into a match. Numeric comparisons use the [exact decimal codec](postgresql-values.md) across scales.

## Limits and failures

- Input and normalized output are each bounded to 16,384 UTF-8 bytes. Documents have up to 256 values, 64 members or elements per container and 16 levels below the root. Duplicate occurrences count toward input limits.
- Keys and non-null path segments allow up to 256 UTF-8 bytes. Paths allow up to 16 segments. Direct integer indexes must fit signed 32 bits. A nonmatching path subscript returns `.Missing`.
- Both modes accept fixed-point JSON numbers exactly representable with precision 18 at the supplied scale. They reject exponent notation and values requiring rounding. Neither mode accepts NUL characters or unpaired surrogate escapes.
- `PgJsonError.Invalid` covers malformed JSON, invalid strings and inputs refused by the underlying parser. `.Bounds` signals a size, shape or query limit. `.Number` signals an unsupported numeric representation. `.Noncanonical` signals a JSONB column written outside its mapping. `.RequiresJsonb` rejects containment on JSON inputs. Errors contain no document values.

## PostgreSQL reference

Run `blood test --engine native schema/pg_json_tests.blood` with Blood 0.0.24. The [tests](pg_json_tests.blood) check all projection states and malformed input, including repeated decoded keys, string escaping, large adjacent integers, ordering, bounds and exact decimal equality.

These sample projections ran in a disposable PostgreSQL 18.6 instance. The first row gives 1 and SQL NULL. The second gives JSON null followed by three SQL NULL results.

```sql
SELECT '{"k":{"a":1},"k":{}}'::json #> '{k,a}',
       '{"k":{"a":1},"k":{}}'::jsonb #> '{k,a}';
SELECT '{"n":null}'::json -> 'n', '{"n":null}'::json ->> 'n',
       '{}'::json -> 'n', NULL::json -> 'n';
```

The following query supplies the ordered output digest for 32 JSONB documents and the result digest for their 1,024 pairwise containment checks. Each canonical document ends with a newline. Containment contributes one ASCII 0 or 1 per pair in row-major order.

```sql
WITH corpus AS (
    SELECT v, i FROM unnest(ARRAY[
        'null','false','true','0','0.00','1','1.00','"1"','"é"',
        '9007199254740992','9007199254740993','0.000000000000000001',
        '[]','[1]','[2,1]','[1,2,2]','[null]','[[1]]','[["1",1],2]',
        '{}','{"a":null}','{"a":1}','{"a":[1]}','{"a":[2,1,2]}',
        '{"b":2,"a":1}', '[{"a":1}]', '[{"a":1},{"b":2}]', '[{"a":1,"b":2}]',
        '{"a":[{"b":1,"q":2}]}','{"a":[{"q":2}]}',
        '{"long":1,"é":[],"aa":3,"k":0,"u":"\u0061","\u006b":2}',
        '[-0.00,0.10,{"aaa":2,"a":1.00,"aa":3}]'
    ]::jsonb[]) WITH ORDINALITY AS input(v,i)
)
SELECT
    (SELECT encode(sha256(convert_to(string_agg(v::text || chr(10),'' ORDER BY i),'UTF8')),'hex') FROM corpus),
    encode(sha256(convert_to(string_agg(CASE WHEN a.v @> b.v THEN '1' ELSE '0' END,
                                       '' ORDER BY a.i,b.i),'UTF8')),'hex')
FROM corpus a CROSS JOIN corpus b;
```

| Reference stream | SHA-256 |
| --- | --- |
| JSONB text | `348837c52b3047f9b5233a7a3de060cc439831c21840b58d2459cf2418053a78` |
| Containment | `b83c58b468a5dbd09862c56e54e802dbcaba0e02a7de4a668d1e3a9f6ae74a32` |
