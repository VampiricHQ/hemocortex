# Import PostgreSQL scalar values

The dependency-free `hc_schema` package includes [UUID, date and timestamp codecs](pg_values.blood) and an [exact decimal codec](pg_numeric.blood). They map a bounded set of application values to existing Hemocortex SQL columns. These are opt-in Blood conversions. Native type declarations, casts, generated defaults, protocol type IDs and Studio schema imports are unchanged.

## Mapping contract

Keep the type, unit and decimal precision and scale with the application schema. Give each column a single mapping. The integer 125 could otherwise mean a date, a timestamp or different monetary amounts.

| Blood type | Accepted input | Hemocortex column and ordering |
| --- | --- | --- |
| `PgUuid` | 36-character UUID in 8-4-4-4-12 form, either case | `TEXT` in canonical lowercase. Bytewise text order matches UUID order. |
| `PgDate` | Gregorian `YYYY-MM-DD` from 0001-01-01 through 9999-12-31 | `INTEGER` days since 1970-01-01, from −719162 through 2932896 |
| `PgTimestamptz` | The same date, a space or `T`, `HH:MM:SS`, optional fraction of 1–6 digits and required `Z`, `±HH` or `±HH:MM` through 14:00 | `INTEGER` signed UTC microseconds since 1970-01-01. Local and UTC years must both be in 0001–9999. |
| `PgNumeric` | Signed decimal string up to 128 bytes, 1–18 digits of precision and scale from 0 through precision | `INTEGER` signed units of 10⁻ˢ. SQL integer comparison applies within a single scale. |

All four types have `parse`, `from_sql`, `sql_value`, `text` and `compare` methods. Parsing and SQL decoding return `Option`. Reject a failed conversion before writing a row. Handle SQL NULL separately. Bind `sql_value()` as a parameter and decode a retrieved column with `from_sql`. Avoid conversion through floating point, including in JSON clients. When a source generates a UUID or timestamp, capture the committed value once and reuse it across retries.

```blood
namespace example

pub fn amount_units(raw: str) -> Option<i64> {
    let amount = hc_schema.PgNumeric.parse(raw, 5, 2) ?? return .None
    .Some(amount.sql_value())
}

pub fn amount_text(units: i64) -> Option<str> {
    let amount = hc_schema.PgNumeric.from_sql(units, 5, 2) ?? return .None
    .Some(amount.text())
}
```

- UUID import normalizes uppercase. The SQL decoder refuses uppercase because mixed stored spellings could defeat uniqueness and ordering.
- Timestamps render as UTC with exactly six fractional digits. For example, `2000-03-01T00:15:00.000001+05:45` becomes `2000-02-29T18:30:00.000001Z`. Original zone spelling is discarded. Local times without an offset, named zones, infinity, BC dates, leap seconds and additional fractional digits are rejected.
- Decimal input requires at least one digit before the optional point and one after it when present. Signs and leading zeros are allowed. Exponents, special values and whitespace are rejected. Strict `parse("1.2300", 5, 2)` preserves the amount. Strict `parse("1.235", 5, 2)` refuses rounding. Explicit `PgNumeric.rounded("1.235", 5, 2)` returns 1.24. Half ties go away from zero. An overflow after rounding, such as 999.995 at precision 5 and scale 2, is rejected.
- Decimal equality and `compare` work across declared scales. For example, 1.20 and 1.2000 compare equal but keep their own display scale. The raw integers use different units, so applications must keep scale annotations through migration, backup and recovery.

## Reference checks

Run from the Hemocortex workspace root with Blood 0.0.24.

```sh
blood test --engine native schema/pg_values_tests.blood schema/pg_numeric_tests.blood
```

[Scalar tests](pg_values_tests.blood) and [decimal tests](pg_numeric_tests.blood) compare exact values, ordering, refusals and SHA-256 digests of ordered text streams. The following queries ran on a disposable PostgreSQL 18.6 instance with networking disabled. The first queries give representative individual rows. For the three larger comparisons, each rendered value ends in a newline and the tests compare the digest of the complete stream. The tests run offline and need no database credentials.

```sql
SET TIME ZONE 'UTC';
SET DateStyle TO 'ISO, YMD';
SELECT 'A0EEBC99-9C0B-4EF8-BB6D-6BB9BD380A11'::uuid,
       '7fffffff-ffff-ffff-ffff-ffffffffffff'::uuid < '80000000-0000-0000-0000-000000000000'::uuid;
SELECT d, d - DATE '1970-01-01' FROM unnest(ARRAY[
    '0001-01-01', '1900-02-28', '1969-12-31', '1970-01-01',
    '2000-02-29', '2024-02-29', '9999-12-31']::date[]) AS q(d);
SELECT to_char(t,'YYYY-MM-DD"T"HH24:MI:SS.US"Z"'), (extract(epoch FROM t)*1000000)::bigint
FROM unnest(ARRAY[
    '0001-01-01T00:00:00Z', '1969-12-31T23:59:59.999999Z',
    '2000-03-01T00:15:00.000001+05:45', '2024-11-03T01:30:00-04:00',
    '2024-11-03T01:30:00-05:00', '2038-01-19 03:14:08+00',
    '9999-12-31T23:59:59.999999Z']::timestamptz[]) AS q(t);
SELECT x, x::numeric(5,2), (x::numeric(5,2)*100)::bigint FROM unnest(ARRAY[
    '1.005','-1.005','999.994','-0.005','0.0049','1.234999']) AS q(x);
SELECT pg_input_is_valid('999.995','numeric(5,2)'),
       pg_input_is_valid('-999.995','numeric(5,2)'),
       pg_input_is_valid('1900-02-29','date'),
       pg_input_is_valid('0000-01-01','date');
SELECT '0.999999999999999999'::numeric(18,18),
       '-999999999999999999'::numeric(18,0),
       '1.20'::numeric(4,2) = '1.2000'::numeric(5,4);

SELECT encode(sha256(convert_to(string_agg(
    (DATE '0001-01-01' + 365*i)::text || chr(10), '' ORDER BY i), 'UTF8')), 'hex')
FROM generate_series(0, 9999) AS days(i);
SELECT encode(sha256(convert_to(string_agg(
    to_char(TIMESTAMPTZ '2000-03-01T00:15:00.000001Z' - make_interval(mins => i),
            'YYYY-MM-DD"T"HH24:MI:SS.US"Z"') || chr(10), '' ORDER BY i), 'UTF8')), 'hex')
FROM generate_series(-840, 840) AS offsets(i);
SELECT encode(sha256(convert_to(string_agg(
    (i::numeric/1000)::numeric(5,2)::text || chr(10), '' ORDER BY i), 'UTF8')), 'hex')
FROM generate_series(-10000, 10000) AS units(i);
```

| PostgreSQL reference stream | SHA-256 |
| --- | --- |
| 10,000 dates spaced 365 days apart | `6078e2ee9b4f026fe6dd982364da97b5c884ab36eb5791bbfbe6ac9f8627fdc1` |
| 1,681 UTC offsets at one-minute intervals | `0c66c68e9d7f2842a799c33743bfe4b61952faf571f677c84cca4a99846b945e` |
| 20,001 conversions of thousandths to hundredths | `c693af4ca112a1d96810b68691555f913c04821acfbb7d8bad091fe53421f0dc` |

These comparisons cover the stated subset and explicit conversion policy. They do not qualify the rest of PostgreSQL’s type grammar or behavior.
