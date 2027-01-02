# Strict psycopg 3 (binary backend) journey against loopback hc_pgwire.
# Usage: <python3.12> psycopg_driver.py <port>
import sys
import psycopg
import psycopg_binary

failures = []


def check(cond, msg):
    if not cond:
        failures.append(str(msg))


def main():
    port = sys.argv[1]
    check(psycopg.__version__.startswith("3."), f"psycopg version {psycopg.__version__}")
    impl = psycopg.pq.__impl__

    conn = psycopg.connect(
        f"host=127.0.0.1 port={port} user=py_pg dbname=appdb sslmode=prefer",
        autocommit=True,
    )
    try:
        conn.execute("CREATE TABLE py_items (id BIGINT PRIMARY KEY, name TEXT NOT NULL, price FLOAT8, ok BOOLEAN)")
        cur = conn.cursor()
        cur.execute("INSERT INTO py_items VALUES (%s, %s, %s, %s)", (1, "alpha", 1.25, True))
        cur.execute("INSERT INTO py_items VALUES (%s, %s, %s, %s)", (2, "beta", 2.5, False))
        cur.execute("SELECT id, name, price, ok FROM py_items ORDER BY id")
        rows = cur.fetchall()
        check(len(rows) == 2, f"expected 2 rows got {rows}")
        check(rows[0] == (1, "alpha", 1.25, True), f"row0 exact values {rows[0]}")
        types = [type(v).__name__ for v in rows[0]]
        check(types == ["int", "str", "float", "bool"], f"typed Python types {types}")

        cur.execute("SELECT id, name FROM py_items WHERE id = %s", (2,))
        check(cur.fetchall() == [(2, "beta")], "param %s row")

        cur.execute("SELECT id FROM py_items WHERE id = %s", (1,), prepare=True)
        check(cur.fetchall() == [(1,)], "prepare=True first")
        cur.execute("SELECT id FROM py_items WHERE id = %s", (2,), prepare=True)
        check(cur.fetchall() == [(2,)], "prepare=True second")

        # Nested transaction inner rollback without aborting outer
        with conn.transaction():
            conn.execute("INSERT INTO py_items VALUES (10, 'outer10', 1.0, true)")
            try:
                with conn.transaction():
                    conn.execute("INSERT INTO py_items VALUES (11, 'inner_rb', 1.0, true)")
                    raise psycopg.errors.UniqueViolation("deliberate inner savepoint rollback")
            except psycopg.errors.UniqueViolation as e:
                check(e.sqlstate == "23505", f"inner sqlstate {e.sqlstate}")
        with conn.transaction():
            conn.execute("INSERT INTO py_items VALUES (12, 'outer12', 1.0, true)")
        # Full failed transaction rollback discards outer write
        try:
            with conn.transaction():
                conn.execute("INSERT INTO py_items VALUES (13, 'outer13_rb', 1.0, true)")
                conn.execute("INSERT INTO py_items VALUES (1, 'CANARY_PSY_99', 1.0, false)")
        except psycopg.errors.UniqueViolation as e:
            check(e.sqlstate == "23505", f"outer fail sqlstate {e.sqlstate}")
            check("CANARY_PSY_99" not in str(e), f"psycopg error leaked canary: {e}")

        ids = [r[0] for r in conn.execute("SELECT id FROM py_items ORDER BY id").fetchall()]
        check(ids == [1, 2, 10, 12], f"ids after tx tests expected [1,2,10,12] got {ids}")

        # Pipeline mode over libpq
        with conn.pipeline():
            conn.execute("INSERT INTO py_items VALUES (20, 'pipe20', 1.0, true)")
            conn.execute("INSERT INTO py_items VALUES (21, 'pipe21', 1.0, true)")
        ids2 = [r[0] for r in conn.execute("SELECT id FROM py_items ORDER BY id").fetchall()]
        check(ids2 == [1, 2, 10, 12, 20, 21], f"ids after pipeline {ids2}")

        # Transactional SET rollback via psycopg autocommit=False (psycopg opens implicit BEGIN)
        conn.rollback()
        conn.autocommit = False
        conn.execute("SET application_name = 'psycopg_tx_app'")
        conn.rollback()
        app = conn.execute("SHOW application_name").fetchone()[0]
        conn.rollback()
        check(app == "", f"app after rollback of SET should revert to '', got {app!r}")

        # Failed transaction recovery and 25P02 via psycopg-managed implicit transaction
        try:
            conn.execute("INSERT INTO py_items VALUES (1, 'dup_psy_again', 1.0, false)")
            failures.append("expected UniqueViolation")
        except psycopg.errors.UniqueViolation as e:
            check(e.sqlstate == "23505", "expected 23505 in psycopg tx")
        try:
            conn.execute("SELECT 1")
            failures.append("expected InFailedSqlTransaction 25P02")
        except psycopg.errors.InFailedSqlTransaction as e:
            check(e.sqlstate == "25P02", f"InFailedSqlTransaction sqlstate {e.sqlstate}")
        conn.rollback()
        app2 = conn.execute("SHOW application_name").fetchone()[0]
        conn.rollback()
        check(app2 == "", f"app after manual tx rollback {app2!r}")
        conn.autocommit = True

        print(f"PSYCOPG_DRIVER_OK psycopg_version={psycopg.__version__} pq_impl={impl} row_types={','.join(types)}")
    except Exception as e:
        failures.append(f"unexpected exception: {type(e).__name__}: {e} sqlstate={getattr(e, 'sqlstate', None)}")
    finally:
        conn.close()

    if failures:
        print("PSYCOPG_DRIVER_FAILED:\n" + "\n".join(failures), file=sys.stderr)
        sys.exit(1)


main()
