/* N14 SQL PREPARE / EXECUTE differential vs PostgreSQL 18 (disposable loopback container).
 * Strict cases compare status, SQLSTATE on errors, CommandComplete tags, row counts,
 * column labels, cell values/null flags and compatible type OIDs (HC maps INTEGER
 * result columns to INT8 oid 20 vs PG int4 oid 23 and REAL to FLOAT8 701 vs 700).
 * Non-literal/fractional EXECUTE arguments, missing-table SQLSTATE (42P01 vs 42703)
 * are asserted separately as explicit expected divergences.
 */
#define _GNU_SOURCE
#include <libpq-fe.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;
static int strict_cases = 0;
static int expected_divergences = 0;

static const char *sqlstate_of(PGresult *r) {
    const char *c = PQresultErrorField(r, PG_DIAG_SQLSTATE);
    return c ? c : "";
}

static int oid_ok(unsigned int pg_oid, unsigned int hc_oid) {
    if (pg_oid == hc_oid) return 1;
    if (pg_oid == 23 && hc_oid == 20) return 1; /* int4 -> HC INT8 policy */
    if (pg_oid == 700 && hc_oid == 701) return 1; /* real -> HC FLOAT8 policy */
    return 0;
}

static int same_cell(PGresult *a, PGresult *b, int r, int c) {
    int na = PQgetisnull(a, r, c), nb = PQgetisnull(b, r, c);
    if (na != nb) return 0;
    if (!na && strcmp(PQgetvalue(a, r, c), PQgetvalue(b, r, c)) != 0) return 0;
    return 1;
}

static int cmp_results(const char *label, PGresult *a, PGresult *b) {
    int ok = 1;
    int sa = PQresultStatus(a), sb = PQresultStatus(b);
    if (sa != sb) {
        printf("DIFF %s status PG=%d(%s|%s) HC=%d(%s|%s)\n", label, sa, sqlstate_of(a), PQcmdStatus(a),
               sb, sqlstate_of(b), PQcmdStatus(b));
        return 0;
    }
    if (sa == PGRES_FATAL_ERROR) {
        if (strcmp(sqlstate_of(a), sqlstate_of(b)) != 0) {
            printf("DIFF %s SQLSTATE PG=%s HC=%s PGmsg=%s HCmsg=%s\n", label, sqlstate_of(a), sqlstate_of(b),
                   PQresultErrorMessage(a), PQresultErrorMessage(b));
            ok = 0;
        }
        return ok;
    }
    if (strcmp(PQcmdStatus(a), PQcmdStatus(b)) != 0) {
        printf("DIFF %s tag PG='%s' HC='%s'\n", label, PQcmdStatus(a), PQcmdStatus(b));
        ok = 0;
    }
    if (PQnfields(a) != PQnfields(b) || PQntuples(a) != PQntuples(b)) {
        printf("DIFF %s shape PG=%dx%d HC=%dx%d\n", label, PQntuples(a), PQnfields(a), PQntuples(b), PQnfields(b));
        return 0;
    }
    for (int c = 0; c < PQnfields(a); c++) {
        if (strcmp(PQfname(a, c), PQfname(b, c)) != 0) {
            printf("DIFF %s col[%d] name PG='%s' HC='%s'\n", label, c, PQfname(a, c), PQfname(b, c));
            ok = 0;
        }
        if (!oid_ok(PQftype(a, c), PQftype(b, c))) {
            printf("DIFF %s col[%d] oid PG=%u HC=%u\n", label, c, PQftype(a, c), PQftype(b, c));
            ok = 0;
        }
    }
    for (int r = 0; r < PQntuples(a); r++) {
        for (int c = 0; c < PQnfields(a); c++) {
            if (!same_cell(a, b, r, c)) {
                printf("DIFF %s cell(%d,%d) PG=%s HC=%s\n", label, r, c,
                       PQgetisnull(a, r, c) ? "NULL" : PQgetvalue(a, r, c),
                       PQgetisnull(b, r, c) ? "NULL" : PQgetvalue(b, r, c));
                ok = 0;
            }
        }
    }
    return ok;
}

static void run_pair(const char *label, PGconn *pg, PGconn *hc, const char *sql) {
    PGresult *a = PQexec(pg, sql), *b = PQexec(hc, sql);
    int ok = cmp_results(label, a, b);
    PQclear(a); PQclear(b);
    strict_cases++;
    if (!ok) failures++;
}

static void run_pair_params(const char *label, PGconn *pg, PGconn *hc, const char *sql, int nparams, const char **vals) {
    PGresult *a = PQexecParams(pg, sql, nparams, NULL, vals, NULL, NULL, 0);
    PGresult *b = PQexecParams(hc, sql, nparams, NULL, vals, NULL, NULL, 0);
    int ok = cmp_results(label, a, b);
    PQclear(a); PQclear(b);
    strict_cases++;
    if (!ok) failures++;
}

static void run_err(const char *label, PGconn *pg, PGconn *hc, const char *sql, const char *want_code) {
    PGresult *a = PQexec(pg, sql), *b = PQexec(hc, sql);
    int ok = cmp_results(label, a, b);
    if (strcmp(sqlstate_of(a), want_code) != 0 || strcmp(sqlstate_of(b), want_code) != 0) {
        printf("DIFF %s expected code=%s got PG=%s HC=%s\n", label, want_code, sqlstate_of(a), sqlstate_of(b));
        ok = 0;
    }
    PQclear(a); PQclear(b);
    strict_cases++;
    if (!ok) failures++;
}

static void health_check(const char *label, PGconn *pg, PGconn *hc) {
    run_pair(label, pg, hc, "SELECT 1 AS hc_health");
}

static void describe_pair(const char *label, PGconn *pg, PGconn *hc, const char *name, int exact_poids) {
    PGresult *a = PQdescribePrepared(pg, name), *b = PQdescribePrepared(hc, name);
    int ok = 1;
    if (PQresultStatus(a) != PGRES_COMMAND_OK || PQresultStatus(b) != PGRES_COMMAND_OK) {
        printf("DIFF %s describe status PG=%d(%s) HC=%d(%s)\n", label, PQresultStatus(a), sqlstate_of(a), PQresultStatus(b), sqlstate_of(b));
        ok = 0;
    } else {
        if (PQnparams(a) != PQnparams(b) || PQnfields(a) != PQnfields(b)) {
            printf("DIFF %s describe shape PG nparams=%d nfields=%d HC nparams=%d nfields=%d\n",
                   label, PQnparams(a), PQnfields(a), PQnparams(b), PQnfields(b));
            ok = 0;
        }
        for (int i = 0; i < PQnparams(a) && i < PQnparams(b); i++) {
            if (exact_poids) {
                if (PQparamtype(a, i) != PQparamtype(b, i)) {
                    printf("DIFF %s param[%d] oid PG=%u HC=%u\n", label, i, PQparamtype(a, i), PQparamtype(b, i));
                    ok = 0;
                }
            } else if (PQparamtype(a, i) == 0 || PQparamtype(b, i) == 0) {
                printf("DIFF %s param[%d] unresolved oid PG=%u HC=%u\n", label, i, PQparamtype(a, i), PQparamtype(b, i));
                ok = 0;
            }
        }
        for (int c = 0; c < PQnfields(a) && c < PQnfields(b); c++) {
            if (strcmp(PQfname(a, c), PQfname(b, c)) != 0 || !oid_ok(PQftype(a, c), PQftype(b, c))) {
                printf("DIFF %s describe col[%d] PG=%s(%u) HC=%s(%u)\n", label, c, PQfname(a, c), PQftype(a, c), PQfname(b, c), PQftype(b, c));
                ok = 0;
            }
        }
    }
    PQclear(a); PQclear(b);
    strict_cases++;
    if (!ok) failures++;
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 3) return 2;
    const char *pw = getenv("HC_PG_DIFF_PW");
    if (!pw || strlen(pw) < 16) return 2;
    char pgc[512], hcc[512];
    snprintf(pgc, sizeof(pgc), "host=127.0.0.1 port=%s user=hc_n14_ref dbname=hc_n14_ref password=%s sslmode=disable connect_timeout=10", argv[1], pw);
    snprintf(hcc, sizeof(hcc), "host=127.0.0.1 port=%s user=hc_n14_ref dbname=hc_n14_ref password=%s sslmode=disable connect_timeout=10", argv[2], pw);
    PGconn *pg = PQconnectdb(pgc), *hc = PQconnectdb(hcc);
    if (PQstatus(pg) != CONNECTION_OK || PQstatus(hc) != CONNECTION_OK) {
        fprintf(stderr, "connect failed\n");
        return 1;
    }

    /* Schema + deterministic fixture rows (autocommit single statements). */
    run_pair("create", pg, hc, "CREATE TABLE n14_ref (id INTEGER PRIMARY KEY, label TEXT NOT NULL, ok BOOLEAN, amount INTEGER)");
    run_pair("seed1", pg, hc, "INSERT INTO n14_ref (id, label, ok, amount) VALUES (1, 'one', true, 100)");
    run_pair("seed2", pg, hc, "INSERT INTO n14_ref (id, label, ok, amount) VALUES (2, 'two', false, 200)");
    run_pair("seed3", pg, hc, "INSERT INTO n14_ref (id, label, ok, amount) VALUES (3, 'it''s ok', true, -50)");

    /* A. Basic SELECT PREPARE / EXECUTE. */
    run_pair("prepare p1", pg, hc, "PREPARE p1 AS SELECT id, label FROM n14_ref WHERE id = $1");
    run_pair("exec p1(1)", pg, hc, "EXECUTE p1(1)");
    run_pair("exec p1(2)", pg, hc, "EXECUTE p1(2)");
    run_pair("exec p1('2') string literal", pg, hc, "EXECUTE p1('2')");
    run_pair("exec p1(+1) plus literal", pg, hc, "EXECUTE p1(+1)");
    run_pair("exec p1(NULL) 0 rows", pg, hc, "EXECUTE p1(NULL)");
    run_err("exec p1 too many", pg, hc, "EXECUTE p1(1, 2)", "42601");
    run_err("exec p1 too few", pg, hc, "EXECUTE p1()", "42601");
    run_err("exec p1 trailing comma", pg, hc, "EXECUTE p1(1,)", "42601");
    run_err("exec missing", pg, hc, "EXECUTE missing_n14", "26000");
    run_err("duplicate prepare 42P05", pg, hc, "PREPARE p1 AS SELECT 1", "42P05");
    run_pair("original p1 intact after duplicate", pg, hc, "EXECUTE p1(3)");
    run_err("PREPARE missing AS", pg, hc, "PREPARE p_ext", "42601");
    run_err("PREPARE numeric name", pg, hc, "PREPARE 123 AS SELECT 1", "42601");
    run_err("EXECUTE no name", pg, hc, "EXECUTE", "42601");
    run_err("EXECUTE unclosed quote", pg, hc, "EXECUTE p1('unclosed)", "42601");
    health_check("health after grammar errors", pg, hc);

    /* B. Typed PREPARE, type coercion and ParameterDescription parity. */
    run_pair("prepare p2 typed", pg, hc, "PREPARE p2 (INTEGER, TEXT) AS SELECT id, label FROM n14_ref WHERE id = $1 AND label <> $2");
    describe_pair("describe p2 exact oids", pg, hc, "p2", 1);
    run_pair("exec p2(1,'zzz')", pg, hc, "EXECUTE p2(1, 'zzz')");
    run_pair("exec p2('1','it''s')", pg, hc, "EXECUTE p2('1', 'it''s')");
    run_pair("exec p2(1,'it''s ok') match", pg, hc, "EXECUTE p2(1, 'it''s ok')");

    /* Declared type list longer than max $n (PG arity semantics). */
    run_pair("prepare p_arity 2 types 1 slot", pg, hc, "PREPARE p_arity (INTEGER, TEXT) AS SELECT id FROM n14_ref WHERE id = $1");
    run_err("p_arity needs 2 args", pg, hc, "EXECUTE p_arity(1)", "42601");
    run_pair("p_arity ignores extra arg", pg, hc, "EXECUTE p_arity(1, 'ignored')");

    run_pair("prepare p_bool", pg, hc, "PREPARE p_bool (BOOLEAN) AS SELECT id, label FROM n14_ref WHERE ok = $1 ORDER BY id");
    describe_pair("describe p_bool param oid", pg, hc, "p_bool", 1);
    run_pair("p_bool(true)", pg, hc, "EXECUTE p_bool(true)");
    run_pair("p_bool(false)", pg, hc, "EXECUTE p_bool(false)");
    run_pair("p_bool('true')", pg, hc, "EXECUTE p_bool('true')");
    run_pair("p_bool('t')", pg, hc, "EXECUTE p_bool('t')");
    run_pair("p_bool('f')", pg, hc, "EXECUTE p_bool('f')");
    run_pair("p_bool(NULL)", pg, hc, "EXECUTE p_bool(NULL)");
    run_err("p_bool numeric literal 42804", pg, hc, "EXECUTE p_bool(1)", "42804");

    run_pair("prepare p_txt", pg, hc, "PREPARE p_txt (TEXT) AS SELECT id FROM n14_ref WHERE label = $1 ORDER BY id");
    run_pair("p_txt('one')", pg, hc, "EXECUTE p_txt('one')");
    run_pair("p_txt(1) int literal to text", pg, hc, "EXECUTE p_txt(1)");
    run_pair("p_txt(true) bool literal to text", pg, hc, "EXECUTE p_txt(true)");
    run_pair("p_txt(NULL)", pg, hc, "EXECUTE p_txt(NULL)");

    run_pair("prepare p_neg BIGINT", pg, hc, "PREPARE p_neg (BIGINT) AS SELECT id FROM n14_ref WHERE amount > $1 ORDER BY id");
    describe_pair("describe p_neg param oid 20", pg, hc, "p_neg", 1);
    run_pair("p_neg(-100)", pg, hc, "EXECUTE p_neg(-100)");
    run_pair("p_neg(+100)", pg, hc, "EXECUTE p_neg(+100)");
    run_pair("p_neg(- 150) space after minus", pg, hc, "EXECUTE p_neg(- 150)");
    run_err("p_neg('abc') 22P02", pg, hc, "EXECUTE p_neg('abc')", "22P02");
    run_err("p_neg overflow 22003", pg, hc, "EXECUTE p_neg(99999999999999999999999)", "22003");
    run_err("p1(int literal? bool into int) 42804", pg, hc, "EXECUTE p1(true)", "42804");

    /* Untyped $1 projection defaults to TEXT parameter like PG. */
    run_pair("prepare untyped projection", pg, hc, "PREPARE p_unt AS SELECT $1");
    run_pair("exec untyped string", pg, hc, "EXECUTE p_unt('hello')");
    run_pair("exec untyped number as text", pg, hc, "EXECUTE p_unt(42)");
    run_pair("exec untyped NULL", pg, hc, "EXECUTE p_unt(NULL)");

    /* C. DML PREPARE / EXECUTE and PREPARE-time planning checks. */
    run_pair("prepare p_ins", pg, hc, "PREPARE p_ins (INTEGER, TEXT, BOOLEAN) AS INSERT INTO n14_ref (id, label, ok, amount) VALUES ($1, $2, $3, 999)");
    run_pair("PREPARE probe side-effect-free", pg, hc, "SELECT COUNT(*) AS c FROM n14_ref");
    run_pair("exec p_ins(10)", pg, hc, "EXECUTE p_ins(10, 'ten', true)");
    run_err("exec p_ins dup 23505", pg, hc, "EXECUTE p_ins(10, 'dup', false)", "23505");
    run_pair("row 10 committed", pg, hc, "SELECT id, label FROM n14_ref WHERE id = 10");

    run_pair("prepare p_ret", pg, hc, "PREPARE p_ret (INTEGER, TEXT) AS INSERT INTO n14_ref (id, label, amount) VALUES ($1, $2, 777) RETURNING id, label");
    run_pair("exec p_ret(11)", pg, hc, "EXECUTE p_ret(11, 'eleven')");
    run_pair("prepare p_upd", pg, hc, "PREPARE p_upd (TEXT, INTEGER) AS UPDATE n14_ref SET label = $1 WHERE id = $2");
    run_pair("exec p_upd", pg, hc, "EXECUTE p_upd('TEN', 10)");
    run_pair("verify update", pg, hc, "SELECT label FROM n14_ref WHERE id = 10");
    run_pair("prepare p_del", pg, hc, "PREPARE p_del AS DELETE FROM n14_ref WHERE id = $1");
    run_pair("exec p_del(11)", pg, hc, "EXECUTE p_del(11)");
    run_pair("verify delete", pg, hc, "SELECT id FROM n14_ref WHERE id = 11");

    run_err("PREPARE missing column 42703", pg, hc, "PREPARE p_badcol AS SELECT no_such_col_n14 FROM n14_ref", "42703");
    run_err("EXECUTE p_badcol 26000", pg, hc, "EXECUTE p_badcol", "26000");
    run_err("PREPARE DDL 42601", pg, hc, "PREPARE p_ddl AS CREATE TABLE bad_t (id INT)", "42601");
    run_err("PREPARE BEGIN 42601", pg, hc, "PREPARE p_tx AS BEGIN", "42601");
    run_err("PREPARE SET 42601", pg, hc, "PREPARE p_set AS SET application_name = 'x'", "42601");
    run_err("PREPARE nested PREPARE 42601", pg, hc, "PREPARE p_nested AS PREPARE inner_q AS SELECT 1", "42601");
    run_err("PREPARE SHOW 42601", pg, hc, "PREPARE p_show AS SHOW application_name", "42601");
    run_pair("PREPARE p_inj", pg, hc, "PREPARE p_inj AS SELECT id FROM n14_ref WHERE label = $1");
    run_pair("EXECUTE literal injection stays data", pg, hc, "EXECUTE p_inj('x''); DELETE FROM n14_ref; --')");
    run_pair("table intact after injection literal", pg, hc, "SELECT COUNT(*) AS c FROM n14_ref");

    /* D. Transaction semantics. */
    run_pair("BEGIN 1", pg, hc, "BEGIN");
    run_pair("prepare p_rb in tx", pg, hc, "PREPARE p_rb AS SELECT label FROM n14_ref WHERE id = $1");
    run_pair("exec insert in tx", pg, hc, "EXECUTE p_ins(20, 'tx20', true)");
    run_pair("ROLLBACK 1", pg, hc, "ROLLBACK");
    run_pair("prepared survives ROLLBACK", pg, hc, "EXECUTE p_rb(1)");
    run_pair("insert in tx rolled back", pg, hc, "SELECT id FROM n14_ref WHERE id = 20");

    run_pair("BEGIN 2", pg, hc, "BEGIN");
    run_pair("prepare p_cm in tx", pg, hc, "PREPARE p_cm AS SELECT label FROM n14_ref WHERE id = $1");
    run_pair("COMMIT 2", pg, hc, "COMMIT");
    run_pair("prepared survives COMMIT", pg, hc, "EXECUTE p_cm(2)");

    run_pair("BEGIN failed tx", pg, hc, "BEGIN");
    run_err("insert dup inside tx 23505", pg, hc, "EXECUTE p_ins(1, 'dup', true)", "23505");
    run_err("PREPARE in failed tx 25P02", pg, hc, "PREPARE p_inf AS SELECT 1", "25P02");
    run_err("EXECUTE in failed tx 25P02", pg, hc, "EXECUTE p1(1)", "25P02");
    run_err("DEALLOCATE in failed tx 25P02", pg, hc, "DEALLOCATE p1", "25P02");
    run_pair("ROLLBACK failed tx", pg, hc, "ROLLBACK");
    run_pair("EXECUTE works after ROLLBACK of failed tx", pg, hc, "EXECUTE p1(1)");

    run_pair("BEGIN READ ONLY", pg, hc, "BEGIN READ ONLY");
    run_pair("PREPARE DML in read-only", pg, hc, "PREPARE p_ro AS INSERT INTO n14_ref (id, label) VALUES ($1, 'ro')");
    run_pair("EXECUTE read in read-only", pg, hc, "EXECUTE p1(1)");
    run_err("EXECUTE write in read-only 25006", pg, hc, "EXECUTE p_ro(30)", "25006");
    run_pair("ROLLBACK read-only", pg, hc, "ROLLBACK");
    run_pair("EXECUTE p_ro after rollback", pg, hc, "EXECUTE p_ro(30)");
    run_pair("cleanup row 30", pg, hc, "DELETE FROM n14_ref WHERE id = 30");

    /* E. Shared namespace across SQL and wire prepared statements. */
    {
        const Oid tys[1] = { 23 };
        PGresult *wa = PQprepare(pg, "wp_shared", "SELECT id, label FROM n14_ref WHERE id = $1", 1, tys);
        PGresult *wb = PQprepare(hc, "wp_shared", "SELECT id, label FROM n14_ref WHERE id = $1", 1, tys);
        int ok = PQresultStatus(wa) == PGRES_COMMAND_OK && PQresultStatus(wb) == PGRES_COMMAND_OK;
        PQclear(wa); PQclear(wb);
        strict_cases++; if (!ok) failures++;
    }
    run_pair("SQL EXECUTE of wire-prepared wp_shared", pg, hc, "EXECUTE wp_shared(2)");
    run_pair("SQL PREPARE sql_w", pg, hc, "PREPARE sql_w AS SELECT id, label FROM n14_ref WHERE id = $1");
    {
        PGresult *da = PQprepare(pg, "sql_w", "SELECT 1", 0, NULL);
        PGresult *db = PQprepare(hc, "sql_w", "SELECT 1", 0, NULL);
        int ok = PQresultStatus(da) == PGRES_FATAL_ERROR && PQresultStatus(db) == PGRES_FATAL_ERROR &&
                 strcmp(sqlstate_of(da), "42P05") == 0 && strcmp(sqlstate_of(db), "42P05") == 0;
        if (!ok) printf("DIFF wire Parse over SQL PREPARE expected 42P05 got PG=%s HC=%s\n", sqlstate_of(da), sqlstate_of(db));
        PQclear(da); PQclear(db);
        strict_cases++; if (!ok) failures++;
    }
    {
        const char *vals[1] = { "2" };
        PGresult *pa = PQexecPrepared(pg, "sql_w", 1, vals, NULL, NULL, 0);
        PGresult *pb = PQexecPrepared(hc, "sql_w", 1, vals, NULL, NULL, 0);
        int ok = cmp_results("PQexecPrepared on SQL-prepared sql_w", pa, pb);
        PQclear(pa); PQclear(pb);
        strict_cases++; if (!ok) failures++;
    }
    describe_pair("describe SQL-prepared sql_w", pg, hc, "sql_w", 0);
    run_pair("DEALLOCATE wp_shared", pg, hc, "DEALLOCATE wp_shared");
    run_err("EXECUTE deallocated wp_shared", pg, hc, "EXECUTE wp_shared(2)", "26000");
    run_pair("DEALLOCATE ALL", pg, hc, "DEALLOCATE ALL");
    run_err("EXECUTE p1 after DEALLOCATE ALL", pg, hc, "EXECUTE p1(1)", "26000");

    run_pair("PREPARE p_disc", pg, hc, "PREPARE p_disc AS SELECT id FROM n14_ref");
    run_pair("DISCARD ALL", pg, hc, "DISCARD ALL");
    run_err("EXECUTE after DISCARD ALL", pg, hc, "EXECUTE p_disc", "26000");

    /* F. Extended protocol Parse/Bind/Describe/Execute on PREPARE / EXECUTE strings. */
    run_pair("re-prepare p1", pg, hc, "PREPARE p1 AS SELECT id, label FROM n14_ref WHERE id = $1");
    run_pair_params("PQexecParams EXECUTE p1(2)", pg, hc, "EXECUTE p1(2)", 0, NULL);
    run_pair_params("PQexecParams EXECUTE p1(NULL)", pg, hc, "EXECUTE p1(NULL)", 0, NULL);
    run_pair_params("PQexecParams EXECUTE p_ins(40...)", pg, hc, "EXECUTE p_ins(40, 'via-pqparams', true)", 0, NULL);
    run_pair_params("PQexecParams PREPARE p_ep", pg, hc, "PREPARE p_ep AS SELECT id FROM n14_ref WHERE id = $1", 0, NULL);
    run_pair("EXECUTE p_ep(3)", pg, hc, "EXECUTE p_ep(3)");
    {
        const char *vals[1] = { "1" };
        run_pair_params("PQexecParams EXECUTE p1($1) outer bind count -> 08P01", pg, hc, "EXECUTE p1($1)", 1, vals);
        run_pair_params("PQexecParams EXECUTE p1($1) 0 outer params -> 42P02 at exec", pg, hc, "EXECUTE p1($1)", 0, NULL);
        run_pair("EXECUTE p1($1) simple -> 42P02", pg, hc, "EXECUTE p1($1)");
    }
    {
        PGresult *pa = PQprepare(pg, "ext_miss", "EXECUTE missing_ext_n14", 0, NULL);
        PGresult *pb = PQprepare(hc, "ext_miss", "EXECUTE missing_ext_n14", 0, NULL);
        int ok = PQresultStatus(pa) == PGRES_COMMAND_OK && PQresultStatus(pb) == PGRES_COMMAND_OK;
        PQclear(pa); PQclear(pb);
        strict_cases++; if (!ok) failures++;
        PGresult *ea = PQexecPrepared(pg, "ext_miss", 0, NULL, NULL, NULL, 0);
        PGresult *eb = PQexecPrepared(hc, "ext_miss", 0, NULL, NULL, NULL, 0);
        ok = cmp_results("PQexecPrepared EXECUTE missing -> 26000", ea, eb) && strcmp(sqlstate_of(ea), "26000") == 0 && strcmp(sqlstate_of(eb), "26000") == 0;
        PQclear(ea); PQclear(eb);
        strict_cases++; if (!ok) failures++;
        health_check("healthy after extended 26000", pg, hc);
    }
    run_pair_params("PQexecParams multi PREPARE -> 42601", pg, hc, "PREPARE p_mm AS SELECT 1; SELECT 2", 0, NULL);

    /* Explicitly asserted expected divergences. */
    {
        /* 1. Fractional numeric literal into integer parameter: PG rounds, HC strict decimal codec 22P02. */
        run_pair("re-prepare frac target (p1 still there)", pg, hc, "SELECT 1");
        PGresult *a = PQexec(pg, "EXECUTE p1(1.5)");
        PGresult *b = PQexec(hc, "EXECUTE p1(1.5)");
        const char *hc_code = sqlstate_of(b);
        int pg_ok = PQresultStatus(a) == PGRES_TUPLES_OK && PQntuples(a) == 1 && strcmp(PQgetvalue(a, 0, 0), "2") == 0;
        int hc_strict = PQresultStatus(b) == PGRES_FATAL_ERROR && strcmp(hc_code, "22P02") == 0;
        PQclear(a); PQclear(b);
        health_check("healthy after frac divergence", pg, hc);
        printf("N14_DIV_FRAC_HC_CODE=%s\n", hc_code);
        expected_divergences++;
        if (!(pg_ok && hc_strict)) {
            printf("EXPECTED_DIVERGENCE_FAIL frac PGok=%d HCstrict=%d\n", pg_ok, hc_strict);
            failures++;
        }
    }
    {
        /* 2. Non-literal expression argument: PG evaluates 1+2, HC literal-only subset 42601. */
        PGresult *a = PQexec(pg, "EXECUTE p1(1+2)");
        PGresult *b = PQexec(hc, "EXECUTE p1(1+2)");
        int pg_ok = PQresultStatus(a) == PGRES_TUPLES_OK && PQntuples(a) == 1 && strcmp(PQgetvalue(a, 0, 0), "3") == 0;
        int hc_lit = PQresultStatus(b) == PGRES_FATAL_ERROR && strcmp(sqlstate_of(b), "42601") == 0;
        PQclear(a); PQclear(b);
        health_check("healthy after expr divergence", pg, hc);
        expected_divergences++;
        if (!(pg_ok && hc_lit)) {
            printf("EXPECTED_DIVERGENCE_FAIL expr PGok=%d HClit=%d\n", pg_ok, hc_lit);
            failures++;
        }
    }
    {
        /* 3. Missing table SQLSTATE mapping: PG 42P01 vs HC 42703 (both reject at PREPARE, then 26000 on EXECUTE). */
        PGresult *a = PQexec(pg, "PREPARE p_mt AS SELECT id FROM n14_no_such_table");
        PGresult *b = PQexec(hc, "PREPARE p_mt AS SELECT id FROM n14_no_such_table");
        int pg_42p01 = PQresultStatus(a) == PGRES_FATAL_ERROR && strcmp(sqlstate_of(a), "42P01") == 0;
        int hc_42703 = PQresultStatus(b) == PGRES_FATAL_ERROR && strcmp(sqlstate_of(b), "42703") == 0;
        PQclear(a); PQclear(b);
        printf("N14_DIV_MISSING_TABLE_HC_CODE=%s\n", hc_42703 ? "42703" : "other");
        expected_divergences++;
        int ok = pg_42p01 && hc_42703;
        PGresult *ea = PQexec(pg, "EXECUTE p_mt"), *eb = PQexec(hc, "EXECUTE p_mt");
        if (strcmp(sqlstate_of(ea), "26000") != 0 || strcmp(sqlstate_of(eb), "26000") != 0) ok = 0;
        PQclear(ea); PQclear(eb);
        if (!ok) {
            printf("EXPECTED_DIVERGENCE_FAIL missing table PG42P01=%d HC42703=%d\n", pg_42p01, hc_42703);
            failures++;
        }
    }

    // Drop reference table on PostgreSQL only so the page-store pass in the same
    // container starts from a clean reference schema (HC stores are fresh per pass).
    PQclear(PQexec(pg, "DROP TABLE IF EXISTS n14_ref"));

    PQfinish(pg); PQfinish(hc);
    printf("PREPARE_DIFF_SUMMARY strict_cases=%d expected_divergences=%d failures=%d\n", strict_cases, expected_divergences, failures);
    if (failures > 0) { printf("PREPARE_DIFF_FAILED failures=%d\n", failures); return 1; }
    printf("PREPARE_DIFF_OK strict_cases=%d expected_divergences=%d\n", strict_cases, expected_divergences);
    return 0;
}
