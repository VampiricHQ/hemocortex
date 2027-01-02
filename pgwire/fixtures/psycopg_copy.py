"""N11 psycopg 3 binary COPY qualification against hc_pgwire on loopback (offline cache only)."""
import sys
import psycopg

port = int(sys.argv[1])
canary = "CANARY_PSYCOPG_COPY_BODY_31337"

conn = psycopg.connect(
    f"host=127.0.0.1 port={port} user=alice dbname=appdb sslmode=disable",
    autocommit=False,
)
cur = conn.cursor()
cur.execute(
    "CREATE TABLE py_copy (id INTEGER PRIMARY KEY, body TEXT, qty INTEGER, flag BOOLEAN, "
    "score REAL, data BYTEA, note TEXT NOT NULL DEFAULT 'dflt')"
)
conn.commit()

# 1. Text COPY via write_row with native Python values including bytes (bytea) and None.
with cur.copy("COPY py_copy (id, body, qty, flag, score, data) FROM STDIN") as copy:
    copy.write_row((1, "a\tb\nc\\d", None, True, 1.5, b"\x00\xff"))
    copy.write_row((2, None, 10, False, -2.25, b""))
assert cur.rowcount == 2, cur.rowcount
conn.commit()

got = cur.execute("SELECT id, body, qty, flag, score, data, note FROM py_copy ORDER BY id").fetchall()
assert len(got) == 2, got
assert got[0][0] == 1 and got[0][1] == "a\tb\nc\\d", got[0]
assert got[0][2] is None and got[0][3] is True and got[0][4] == 1.5, got[0]
assert bytes(got[0][5]) == b"\x00\xff", got[0][5]
assert got[0][6] == "dflt", got[0]
assert got[1][1] is None and got[1][5] == b"", got[1]

# 2. COPY TO STDOUT text bytes and CSV with HEADER + Python csv parser round-trip.
buf = bytearray()
with cur.copy("COPY py_copy (id, body, qty) TO STDOUT") as copy:
    for chunk in copy:
        buf.extend(bytes(chunk))
expected_text = "1\ta\\tb\\nc\\\\d\t\\N\n2\t\\N\t10\n".encode("utf-8")
assert bytes(buf) == expected_text, (bytes(buf), expected_text)

cur.execute("INSERT INTO py_copy (id, body) VALUES (5, 'csv, \"quote\" and newline\ninside')")
conn.commit()
import csv, io
csv_raw = bytearray()
with cur.copy("COPY py_copy (id, body) TO STDOUT WITH (FORMAT csv, HEADER true)") as copy:
    for chunk in copy:
        csv_raw.extend(bytes(chunk))
parsed_csv = list(csv.reader(io.StringIO(bytes(csv_raw).decode("utf-8"))))
assert parsed_csv[0] == ["id", "body"], parsed_csv[:1]
row5 = [r for r in parsed_csv[1:] if r[0] == "5"][0]
assert row5[1] == 'csv, "quote" and newline\ninside', row5

# 3. CSV FROM STDIN via write(str) with quoted comma and doubled quote.
with cur.copy("COPY py_copy (id, body) FROM STDIN WITH (FORMAT csv)") as copy:
    copy.write('6,"x,y\nz"\n7,""\n')
# Note: py_copy requires note default; column list (id, body) applies default to note.
got67 = cur.execute("SELECT id, body, note FROM py_copy WHERE id >= 6 ORDER BY id").fetchall()
# id=6 has embedded newline, id=7 has empty string '' (quoted) not NULL
assert got67[0] == (6, "x,y\nz", "dflt"), got67
assert got67[1] == (7, "", "dflt"), got67
conn.commit()

# 4. Transactional COPY rollback on outer rollback.
try:
    with conn.transaction():
        with cur.copy("COPY py_copy (id, body) FROM STDIN") as copy:
            copy.write_row((30, "rolled_back_outer"))
        raise RuntimeError("force rollback")
except RuntimeError:
    pass
n30 = cur.execute("SELECT COUNT(*) FROM py_copy WHERE id = 30").fetchone()[0]
assert n30 == 0, n30

# 5. Duplicate key in COPY: 23505 on block exit, canary redacted, failed tx -> rollback -> healthy.
raised = False
try:
    with cur.copy("COPY py_copy (id, body) FROM STDIN") as copy:
        copy.write_row((1, canary))
except psycopg.errors.UniqueViolation as e:
    raised = True
    assert e.sqlstate == "23505", e.sqlstate
    assert canary not in str(e), str(e)
assert raised, "expected UniqueViolation from duplicate COPY"
assert conn.info.transaction_status != 0  # in transaction or in error before rollback
conn.rollback()
n_ok = cur.execute("SELECT COUNT(*) FROM py_copy").fetchone()[0]
assert n_ok == 5, n_ok  # ids 1, 2, 5, 6, 7

# 6. Extended-protocol COPY via prepare_threshold=0 (psycopg prepared COPY path).
old_thresh = conn.prepare_threshold
conn.prepare_threshold = 0
with cur.copy("COPY py_copy (id, body) FROM STDIN") as copy:
    copy.write_row((40, "prepared_copy_path"))
conn.prepare_threshold = old_thresh
conn.commit()
n40 = cur.execute("SELECT body FROM py_copy WHERE id = 40").fetchone()
assert n40 == ("prepared_copy_path",), n40

conn.rollback()
conn.close()
print(f"PSYCOPG_COPY_OK psycopg_version={psycopg.__version__} text_csv=true write_row_types=true tx_rollback=true redacted_dup=true")
