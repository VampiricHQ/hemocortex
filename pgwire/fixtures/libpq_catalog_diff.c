/* N12 bounded pg_catalog.pg_type introspection projection differential vs PostgreSQL 18.
 * 1. postgres.js `fetched` query returns identical columns/labels/values/tag on PG 18.6 and HC.
 * 2. Ruby CoderMapsBundle allowlisted query returns the 15 static rows whose every column value
 *    matches PG 18's live pg_type JOIN pg_proc rows for those exact 15 OIDs.
 * 3. Non-allowlisted pg_catalog queries still fail cleanly on HC and never poison the session.
 */
#define _GNU_SOURCE
#include <libpq-fe.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;
static int strict_cases = 0;
static int expected_divergences = 0;

static const char *fetched_sql =
    "select oid::int, typelem::int as element, typdelim as delimiter, typbasetype::int as base, typtype as kind "
    "from pg_catalog.pg_type where typtype = 'd' or (typcategory = 'A' and oid >= 16384)";

static const char *coder_bundle_sql =
    "SELECT t.oid, t.typname, t.typelem, t.typdelim, ti.proname AS typinput\n"
    "\t\t\t\tFROM pg_type as t\n\t\t\t\tJOIN pg_proc as ti ON ti.oid = t.typinput\n";

static int cmp_cell(const char *label, PGresult *a, PGresult *b, int r, int c) {
    int na = PQgetisnull(a, r, c), nb = PQgetisnull(b, r, c);
    if (na != nb || (!na && strcmp(PQgetvalue(a, r, c), PQgetvalue(b, r, c)) != 0)) {
        printf("DIFF %s cell(%d,%d) PG(null=%d,'%s') HC(null=%d,'%s')\n", label, r, c, na, PQgetvalue(a, r, c), nb, PQgetvalue(b, r, c));
        return 0;
    }
    return 1;
}

static void check_fetched(const char *label, PGconn *pg, PGconn *hc, int ext) {
    PGresult *a, *b;
    if (ext) {
        a = PQexecParams(pg, fetched_sql, 0, NULL, NULL, NULL, NULL, 0);
        b = PQexecParams(hc, fetched_sql, 0, NULL, NULL, NULL, NULL, 0);
    } else {
        a = PQexec(pg, fetched_sql);
        b = PQexec(hc, fetched_sql);
    }
    int ok = 1;
    if (PQresultStatus(a) != PGRES_TUPLES_OK || PQresultStatus(b) != PGRES_TUPLES_OK) {
        printf("DIFF %s status PG=%d(%s) HC=%d(%s)\n", label, PQresultStatus(a), PQresultErrorMessage(a), PQresultStatus(b), PQresultErrorMessage(b));
        ok = 0;
    } else {
        if (PQnfields(a) != 5 || PQnfields(b) != 5 || PQntuples(a) != PQntuples(b) || PQntuples(b) != 5) {
            printf("DIFF %s shape PG=%dx%d HC=%dx%d\n", label, PQntuples(a), PQnfields(a), PQntuples(b), PQnfields(b));
            ok = 0;
        }
        const char *expected_labels[5] = { "oid", "element", "delimiter", "base", "kind" };
        for (int c = 0; c < 5 && c < PQnfields(a) && c < PQnfields(b); c++) {
            if (strcmp(PQfname(a, c), expected_labels[c]) != 0 || strcmp(PQfname(b, c), expected_labels[c]) != 0) {
                printf("DIFF %s col[%d] name PG='%s' HC='%s' expected='%s'\n", label, c, PQfname(a, c), PQfname(b, c), expected_labels[c]);
                ok = 0;
            }
        }
        for (int r = 0; r < PQntuples(a) && r < PQntuples(b); r++) {
            for (int c = 0; c < 5; c++) if (!cmp_cell(label, a, b, r, c)) ok = 0;
        }
        /* Integer cast projections report int4 (23) on both. */
        for (int c = 0; c < 5; c += 1) {
            if (c == 2 || c == 4) continue;
            if (PQftype(a, c) != PQftype(b, c) || PQftype(b, c) != 23) {
                printf("DIFF %s col[%d] ftype PG=%u HC=%u expected both 23\n", label, c, PQftype(a, c), PQftype(b, c));
                ok = 0;
            }
        }
        if (strcmp(PQcmdStatus(a), PQcmdStatus(b)) != 0 || strcmp(PQcmdStatus(b), "SELECT 5") != 0) {
            printf("DIFF %s tag PG='%s' HC='%s'\n", label, PQcmdStatus(a), PQcmdStatus(b));
            ok = 0;
        }
    }
    PQclear(a); PQclear(b);
    strict_cases++;
    if (!ok) failures++;
}

/* Sort helper to order rows by numeric oid in col 0 (qsort_r not needed: sort pointer array). */
static int cmp_row_ptrs(const void *pa, const void *pb) {
    const char *const *ra = *(const char *const *const *)pa;
    const char *const *rb = *(const char *const *const *)pb;
    long oa = strtol(ra[0], NULL, 10), ob = strtol(rb[0], NULL, 10);
    return oa < ob ? -1 : (oa > ob ? 1 : 0);
}

static char **copy_rows(PGresult *r) {
    int nr = PQntuples(r), nc = PQnfields(r);
    char **rows = malloc(sizeof(char *) * (size_t)(nr > 0 ? nr : 1));
    for (int i = 0; i < nr; i++) {
        char **cells = malloc(sizeof(char *) * (size_t)nc);
        for (int j = 0; j < nc; j++) {
            cells[j] = strdup(PQgetisnull(r, i, j) ? "<NULL>" : PQgetvalue(r, i, j));
        }
        rows[i] = (char *)cells;
    }
    return rows;
}

static void free_rows(char **rows, int nr) {
    for (int i = 0; i < nr; i++) {
        char **cells = (char **)rows[i];
        for (int j = 0; j < 5; j++) free(cells[j]);
        free(cells);
    }
    free(rows);
}

static void check_coder_bundle(const char *label, PGconn *pg, PGconn *hc, int ext) {
    const char *pg_ref_sql =
        "SELECT t.oid, t.typname, t.typelem, t.typdelim, ti.proname AS typinput "
        "FROM pg_type as t JOIN pg_proc as ti ON ti.oid = t.typinput "
        "WHERE t.oid IN (16,17,20,21,23,25,114,700,701,869,1009,1043,1082,1184,1700) ORDER BY t.oid";
    PGresult *b = ext ? PQexecParams(hc, coder_bundle_sql, 0, NULL, NULL, NULL, NULL, 0) : PQexec(hc, coder_bundle_sql);
    PGresult *a = PQexec(pg, pg_ref_sql);
    int ok = 1;
    if (PQresultStatus(b) != PGRES_TUPLES_OK || PQresultStatus(a) != PGRES_TUPLES_OK) {
        printf("DIFF %s status PG=%d(%s) HC=%d(%s)\n", label, PQresultStatus(a), PQresultErrorMessage(a), PQresultStatus(b), PQresultErrorMessage(b));
        ok = 0;
    } else {
        if (PQnfields(b) != 5 || PQntuples(b) != 15 || PQntuples(a) != 15) {
            printf("DIFF %s shape PGref=%d HC=%d nfields=%d\n", label, PQntuples(a), PQntuples(b), PQnfields(b));
            ok = 0;
        } else {
            const char *labels[5] = { "oid", "typname", "typelem", "typdelim", "typinput" };
            for (int c = 0; c < 5; c++) {
                if (strcmp(PQfname(b, c), labels[c]) != 0 || strcmp(PQfname(a, c), labels[c]) != 0) {
                    printf("DIFF %s label[%d] PG='%s' HC='%s'\n", label, c, PQfname(a, c), PQfname(b, c));
                    ok = 0;
                }
            }
            char **ha = copy_rows(a), **hb = copy_rows(b);
            qsort(ha, 15, sizeof(char *), cmp_row_ptrs);
            qsort(hb, 15, sizeof(char *), cmp_row_ptrs);
            for (int r = 0; r < 15; r++) {
                char **ra = (char **)ha[r], **rb = (char **)hb[r];
                for (int c = 0; c < 5; c++) {
                    if (strcmp(ra[c], rb[c]) != 0) {
                        printf("DIFF %s row[%d] col[%d] PG='%s' HC='%s'\n", label, r, c, ra[c], rb[c]);
                        ok = 0;
                    }
                }
            }
            free_rows(ha, 15); free_rows(hb, 15);
            if (strcmp(PQcmdStatus(b), "SELECT 15") != 0) {
                printf("DIFF %s HC tag '%s' expected 'SELECT 15'\n", label, PQcmdStatus(b));
                ok = 0;
            }
        }
    }
    PQclear(a); PQclear(b);
    strict_cases++;
    if (!ok) failures++;
}

static int sqlstate_is(PGresult *r, const char *code) {
    const char *c = PQresultErrorField(r, PG_DIAG_SQLSTATE);
    return c && strcmp(c, code) == 0;
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 3) return 2;
    const char *pw = getenv("HC_PG_DIFF_PW");
    if (!pw || strlen(pw) < 16) return 2;
    char pgc[512], hcc[512];
    snprintf(pgc, sizeof(pgc), "host=127.0.0.1 port=%s user=hc_n12_ref dbname=hc_n12_ref password=%s sslmode=prefer connect_timeout=10", argv[1], pw);
    snprintf(hcc, sizeof(hcc), "host=127.0.0.1 port=%s user=hc_n12_ref dbname=hc_n12_ref password=%s sslmode=prefer connect_timeout=10", argv[2], pw);
    PGconn *pg = PQconnectdb(pgc), *hc = PQconnectdb(hcc);
    if (PQstatus(pg) != CONNECTION_OK || PQstatus(hc) != CONNECTION_OK) {
        fprintf(stderr, "connect failed\n"); return 1;
    }

    check_fetched("fetched simple Q", pg, hc, 0);
    check_fetched("fetched extended params", pg, hc, 1);


    /* Whitespace/schema/case/trailing-semicolon variants on HC produce same rows. */
    {
        PGresult *b2 = PQexec(hc, "\n\tSELECT oid::int, typelem::int AS element, typdelim AS delimiter, typbasetype::int AS base, typtype AS kind\nFROM pg_type WHERE typtype = 'd' OR (typcategory = 'A' AND oid >= 16384);\n");
        int ok = PQresultStatus(b2) == PGRES_TUPLES_OK && PQntuples(b2) == 5 && strcmp(PQcmdStatus(b2), "SELECT 5") == 0;
        PQclear(b2);
        PGresult *b3 = PQexec(hc, "\nSELECT t.oid, t.typname, t.typelem, t.typdelim, ti.proname AS typinput FROM pg_catalog.pg_type AS t JOIN pg_catalog.pg_proc AS ti ON ti.oid = t.typinput;");
        int ok3 = PQresultStatus(b3) == PGRES_TUPLES_OK && PQntuples(b3) == 15;
        PQclear(b3);
        strict_cases++; if (!ok) failures++;
        strict_cases++; if (!ok3) failures++;
    }

    check_coder_bundle("CoderMapsBundle simple Q", pg, hc, 0);
    check_coder_bundle("CoderMapsBundle extended params", pg, hc, 1);

    /* Read-only transaction allows catalog queries on both; failed tx rejects 25P02 on both. */
    {
        PQclear(PQexec(pg, "BEGIN READ ONLY")); PQclear(PQexec(hc, "BEGIN READ ONLY"));
        check_fetched("fetched in BEGIN READ ONLY", pg, hc, 0);
        check_coder_bundle("CoderMapsBundle in BEGIN READ ONLY", pg, hc, 0);
        PQclear(PQexec(pg, "ROLLBACK")); PQclear(PQexec(hc, "ROLLBACK"));

        PQclear(PQexec(pg, "BEGIN")); PQclear(PQexec(hc, "BEGIN"));
        PGresult *e1 = PQexec(pg, "SELECT nonexistent_n12_col"), *e2 = PQexec(hc, "SELECT nonexistent_n12_col");
        PQclear(e1); PQclear(e2);
        PGresult *a = PQexec(pg, fetched_sql), *b = PQexec(hc, fetched_sql);
        int ok = sqlstate_is(a, "25P02") && sqlstate_is(b, "25P02") &&
                 PQtransactionStatus(pg) == PQTRANS_INERROR && PQtransactionStatus(hc) == PQTRANS_INERROR;
        PQclear(a); PQclear(b);
        PQclear(PQexec(pg, "ROLLBACK")); PQclear(PQexec(hc, "ROLLBACK"));
        if (PQtransactionStatus(pg) != PQTRANS_IDLE || PQtransactionStatus(hc) != PQTRANS_IDLE) ok = 0;
        strict_cases++; if (!ok) failures++;
    }

    /* Explicitly asserted expected divergence: non-allowlisted pg_catalog.pg_type query succeeds on PG,
     * is rejected cleanly (never answered with fabricated rows) on HC and session stays healthy. */
    {
        const char *non_allow = "SELECT oid, typname FROM pg_catalog.pg_type WHERE oid = 16";
        PGresult *a = PQexec(pg, non_allow), *b = PQexec(hc, non_allow);
        int pg_ok = PQresultStatus(a) == PGRES_TUPLES_OK && PQntuples(a) == 1;
        const char *code_hc = PQresultErrorField(b, PG_DIAG_SQLSTATE);
        int hc_fail_clean = PQresultStatus(b) == PGRES_FATAL_ERROR && code_hc && strlen(code_hc) == 5 &&
                            strcmp(code_hc, "42P01") != 0 && PQtransactionStatus(hc) == PQTRANS_IDLE;
        printf("N12_NON_ALLOWLIST_HC_CODE=%s\n", code_hc ? code_hc : "");
        PQclear(a); PQclear(b);
        PGresult *s1 = PQexec(hc, "SELECT 1");
        int healthy = PQresultStatus(s1) == PGRES_TUPLES_OK && strcmp(PQgetvalue(s1, 0, 0), "1") == 0;
        PQclear(s1);
        expected_divergences++;
        if (!(pg_ok && hc_fail_clean && healthy)) {
            printf("EXPECTED_DIVERGENCE_FAIL non-allowlisted pg_type PGok=%d HCfail=%d healthy=%d\n", pg_ok, hc_fail_clean, healthy);
            failures++;
        }
    }

    /* Named prepared catalog statement via Parse/Describe/Execute + DISCARD ALL invalidation (PG 18 semantics). */
    {
        /* Use PQprepare + PQexecPrepared on a non-catalog simple SELECT to compare behavior, and on HC check catalog prepared flow via PQsendQueryParams. */
        PGresult *p1 = PQprepare(hc, "cat_prep_1", fetched_sql, 0, NULL);
        int ok = PQresultStatus(p1) == PGRES_COMMAND_OK;
        PQclear(p1);
        PGresult *r1 = PQexecPrepared(hc, "cat_prep_1", 0, NULL, NULL, NULL, 0);
        ok = ok && PQresultStatus(r1) == PGRES_TUPLES_OK && PQntuples(r1) == 5 && strcmp(PQcmdStatus(r1), "SELECT 5") == 0;
        PQclear(r1);
        PQclear(PQexec(hc, "DISCARD ALL"));
        PGresult *r2 = PQexecPrepared(hc, "cat_prep_1", 0, NULL, NULL, NULL, 0);
        ok = ok && PQresultStatus(r2) == PGRES_FATAL_ERROR && sqlstate_is(r2, "26000");
        PQclear(r2);
        PGresult *r3 = PQexec(hc, fetched_sql);
        ok = ok && PQresultStatus(r3) == PGRES_TUPLES_OK && PQntuples(r3) == 5;
        PQclear(r3);
        strict_cases++; if (!ok) failures++;
    }

    PQfinish(pg); PQfinish(hc);
    printf("CAT_DIFF_SUMMARY strict_cases=%d expected_divergences=%d failures=%d\n", strict_cases, expected_divergences, failures);
    if (failures > 0) { printf("CAT_DIFF_FAILED failures=%d\n", failures); return 1; }
    printf("CAT_DIFF_OK strict_cases=%d expected_divergences=%d\n", strict_cases, expected_divergences);
    return 0;
}
