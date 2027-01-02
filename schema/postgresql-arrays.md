# Import one-dimensional PostgreSQL arrays

[PgArray](pg_array.blood) validates typed arrays and stores normalized array text in a nullable Hemocortex `TEXT` column. [Queries](pg_array_query.blood) run in the Blood application after the host has authorized a row. The package adds no SQL types, engine operators or indexes.

## Bind and read

Choose a single `PgArrayType` for each mapped column. Record it with the schema. A text column alone cannot distinguish an integer array from a text array containing the same digits.

| Declared kind | Non-null `PgElement` value |
| --- | --- |
| `.Text` | `.Text(str)`, including empty strings and literal `NULL` |
| `.Integer` | `.Integer(i64)` over the full PostgreSQL bigint range |
| `.Boolean` | `.Boolean(bool)`, accepting `t`, `true`, `f`, `false` in either case |
| `.Uuid` | `.Uuid(PgUuid)` |
| `.Date` | `.Date(PgDate)` |
| `.Timestamptz` | `.Timestamptz(PgTimestamptz)` |
| `.Numeric { precision, scale }` | `.Numeric(PgNumeric)` with exactly representable scale and precision |

The [scalar mapping](postgresql-values.md) defines date, instant, UUID and decimal bounds. Timestamps normalize to UTC with six fractional digits. Decimal arrays refuse implicit rounding. The input grammar accepts signed decimal integers without exponent notation.

- Import PostgreSQL array text with `PgArray.parse(raw, kind)` or construct it from `[Option<PgElement>]` via `PgArray.from_values(cells, kind)`.
- Bind `array.sql_value()` as an optional text parameter. Never interpolate an array literal into an SQL statement.
- Decode mapped columns with `PgArray.from_sql(value, kind)`. Pass `.None` for SQL NULL. Noncanonical stored text is refused. Normalize external values through `parse` before storing.
- `cardinality()` returns the number of elements including nulls, or `None` for a null SQL column. `at(i)` returns `.Value(element)`, `.Null`, `.Missing` or `.SqlNull`. Indexes start at one.

```blood
namespace example

pub fn tag_positions(raw: Option<str>, tag: str)
    -> Option<Vec<i64>> fails { hc_schema.PgArrayError } {
    let tags = hc_schema.PgArray.from_sql(raw, .Text)?
    tags.positions(.Some(.Text(tag.clone())))?
}
```

A literal `{NULL,"NULL","","a,b",sun,sun}` has six elements. The first is a null element, the second is a four-letter string, the third is the empty string and the fourth is one tag containing a comma. The example returns positions 5 and 6 for `sun`.

## Query semantics

| Input | `at(1)` | `positions(.None)` | `5 = ANY` | Contains `{NULL}` | Contains `{}` |
| --- | --- | --- | --- | --- | --- |
| SQL NULL | SqlNull | None | Unknown | Unknown | Unknown |
| `{}` | Missing | Empty list | False | False | True |
| `{NULL}` | Null | 1 | Unknown | False | True |
| `{1,NULL,2,1}` | Value(1) | 2 | Unknown | False | True |

- `positions(needle)` follows `array_positions`. It finds every match in order and considers two nulls equal. A present array with no matches yields an empty list.
- `any_eq(needle)` implements `needle = ANY(array)`. A match returns `Some(true)`. A null comparison with no match gives unknown, represented by `None`. Even a null needle returns `Some(false)` on an empty array.
- `contains(other)` implements `@>` for arrays of the same declaration. Order and repeated counts do not affect containment. A requested null element never matches. A null SQL operand yields unknown.

## Bounds and failures

One-dimensional, comma-delimited input with implicit lower bound one is supported. Explicit bounds, nested arrays and NUL characters are rejected. With PostgreSQL’s default `array_nulls` setting, only an unquoted and unescaped case-insensitive `NULL` token is a null element. Double quotes preserve whitespace and delimiters. Backslash protects the next character. The encoder quotes text where required and escapes double quotes and backslashes.

Input and normalized output are each bounded to 16,384 bytes. Each array can have 256 elements of up to 1,024 decoded UTF-8 bytes each. `PgArrayError.Invalid` indicates a malformed or unsupported literal. `.Bounds` means a size or count limit was exceeded. `.Type` means incompatible declarations or element kinds. `.Element` indicates an invalid scalar. `.Noncanonical` indicates stored text that needs explicit conversion.

## Reference checks

Run `blood test --engine native schema/pg_array_tests.blood` from the workspace root. The [offline tests](pg_array_tests.blood) cover data binding, shape checks, quoted text, exact values and a PostgreSQL 18.6 reference matrix. These read-only queries ran on a private disposable instance with networking disabled.

```sql
SET array_nulls = on;
SELECT ARRAY[NULL,'','NULL','null','nuLL','a,b','{field}','two words','"quoted"',E'a\\b','eu€','9']::text[];
SELECT $arr${ null, \NULL, N\ULL, "", a\,b, a\ , " null ", "x\\y", "a\"b"}$arr$::text[];
SELECT '{TRUE,false,t,f,NULL}'::boolean[], '{+001,-0,-9223372036854775808,9223372036854775807}'::bigint[],
       '{null,1.2,-3.40}'::numeric(5,2)[];
SELECT array_positions(a, NULL::int),array_positions(a, 1),array_positions(a, 5),
       NULL::int = ANY(a), 1 = ANY(a), 5 = ANY(a),
       a @> '{NULL}'::int[], a @> '{1,1,1}'::int[], a @> '{}'::int[]
FROM (VALUES(NULL::int[]),('{}'::int[]),('{NULL}'::int[]),('{1,NULL,2,1}'::int[])) AS t(a);

WITH corpus AS (
    SELECT value::bigint[] AS v, i FROM unnest(ARRAY[
      NULL,'{}','{NULL}','{0}','{1}','{-1}','{2}','{1,2}',
      '{2,1}','{1,1,1}','{1,NULL,2,1}','{NULL,NULL}','{0,NULL,-1}',
      '{9007199254740992,9007199254740993}','{-9223372036854775808}','{9223372036854775807}'
    ]) WITH ORDINALITY AS t(value,i)
), needles AS (
    SELECT x,j FROM unnest(ARRAY[
      NULL,0,1,2,-1,3,9007199254740992,9007199254740993,'-9223372036854775808','9223372036854775807'
    ]::bigint[]) WITH ORDINALITY AS n(x,j)
)
SELECT (SELECT encode(sha256(convert_to(string_agg(
    coalesce(array_positions(v,x)::text,'NULL') || ':' || coalesce((x = ANY(v))::text,'NULL') || chr(10),
    '' ORDER BY i,j),'UTF8')),'hex') FROM corpus CROSS JOIN needles),
    encode(sha256(convert_to(string_agg(coalesce((a.v @> b.v)::text,'NULL') || chr(10),
    '' ORDER BY a.i,b.i),'UTF8')),'hex')
FROM corpus a CROSS JOIN corpus b;
```

The first digest covers ordered positions and three-valued membership for 16 arrays and 10 needles. The second covers all 256 ordered array pairs.

| Reference stream | SHA-256 |
| --- | --- |
| Positions and membership | `f34c10337d55065febab77fa0468be814ee17c400bf112d4b6734fe0286c8f5e` |
| Containment | `f06c38dae5e56f1e8662320022622098c0fb553ab0a35a743d5d8ce7ea4dfbc6` |
