/* N11 COPY FROM STDIN / COPY TO STDOUT differential test vs disposable PostgreSQL 18 over libpq 18.7.
 * Identical libpq calls against PostgreSQL 18.6 and hc_pgwire. Strict cases compare result
 * statuses, SQLSTATEs, command tags, COPY metadata, concatenated COPY OUT payload, transaction
 * status and full table contents after every case, plus explicit redaction invariants on HC.
 * Explicit expected divergences assert both servers' exact behavior.
 */
#define _GNU_SOURCE
#include <libpq-fe.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CAP_BYTES 524288
#define MAX_RESULTS 64

typedef struct {
    int first_st;
    int nfields;
    int binary;
    int fmts_zero;
    int nresults;
    int item_st[MAX_RESULTS];
    char item_tag[MAX_RESULTS][64];
    char code[8];
    char m[512];
    char d[512];
    int d_null;
    int err_count;
    long long data_len;
    unsigned char data[CAP_BYTES];
    int data_trunc;
    int put_rc_ok;
    int txn_after;
} Trace;

static int failures = 0;
static int strict_cases = 0;
static int expected_divergences = 0;
static int prep_seq = 0;

enum { MM_SQLSTATE_ONLY = 0, MM_EXACT = 1, MM_PREFIX = 2 };

static void init_trace(Trace *t) {
    memset(t, 0, sizeof(*t));
    t->binary = -1;
    t->fmts_zero = 1;
    t->d_null = 1;
    t->put_rc_ok = 1;
    t->nfields = -1;
    t->first_st = -1;
}

static void rec_result(Trace *t, PGresult *r) {
    ExecStatusType st = PQresultStatus(r);
    if (t->first_st == -1) t->first_st = (int)st;
    if (t->nresults < MAX_RESULTS) {
        int idx = t->nresults;
        t->item_st[idx] = (int)st;
        snprintf(t->item_tag[idx], sizeof(t->item_tag[idx]), "%s", PQcmdStatus(r));
    }
    t->nresults++;
    if (st == PGRES_FATAL_ERROR || st == PGRES_BAD_RESPONSE) {
        t->err_count++;
        if (t->code[0] == 0) {
            const char *c = PQresultErrorField(r, PG_DIAG_SQLSTATE);
            snprintf(t->code, sizeof(t->code), "%s", c ? c : "");
            const char *m = PQresultErrorField(r, PG_DIAG_MESSAGE_PRIMARY);
            snprintf(t->m, sizeof(t->m), "%s", m ? m : "");
            const char *d = PQresultErrorField(r, PG_DIAG_MESSAGE_DETAIL);
            if (d) {
                snprintf(t->d, sizeof(t->d), "%s", d);
                t->d_null = 0;
            } else {
                t->d_null = 1;
            }
        }
    }
}

static void drain_plain_results(PGconn *c, Trace *t) {
    PGresult *r;
    while ((r = PQgetResult(c)) != NULL) {
        rec_result(t, r);
        PQclear(r);
    }
}

static void drain_copy_out_stream(PGconn *c, Trace *t) {
    char *buf = NULL;
    int n;
    while ((n = PQgetCopyData(c, &buf, 0)) > 0) {
        if (t->data_len < CAP_BYTES) {
            long long room = (long long)CAP_BYTES - t->data_len;
            size_t cp = (size_t)n < (size_t)room ? (size_t)n : (size_t)room;
            memcpy(t->data + t->data_len, buf, cp);
        }
        t->data_len += n;
        if (t->data_len > CAP_BYTES) t->data_trunc = 1;
        PQfreemem(buf);
        buf = NULL;
    }
    drain_plain_results(c, t);
}

static void feed_copy_in(PGconn *c, const unsigned char *data, size_t len, size_t chunk,
                         int use_fail, const char *fail_text, Trace *t) {
    if (chunk == 0) chunk = len ? len : 1;
    size_t off = 0;
    while (off < len) {
        size_t n = (len - off < chunk) ? (len - off) : chunk;
        if (PQputCopyData(c, (const char *)(data + off), (int)n) != 1) t->put_rc_ok = 0;
        off += n;
    }
    if (PQputCopyEnd(c, use_fail ? fail_text : NULL) != 1) t->put_rc_ok = 0;
    drain_plain_results(c, t);
}

static void run_copy_op(PGconn *c, int mode, const char *sql,
                        const unsigned char *data, size_t len, size_t chunk,
                        int use_fail, const char *fail_text, Trace *t) {
    init_trace(t);
    char pname[64];
    if (mode == 0) {
        if (PQsendQuery(c, sql) != 1) { t->txn_after = (int)PQtransactionStatus(c); return; }
    } else if (mode == 1) {
        if (PQsendQueryParams(c, sql, 0, NULL, NULL, NULL, NULL, 0) != 1) {
            t->txn_after = (int)PQtransactionStatus(c);
            return;
        }
    } else {
        snprintf(pname, sizeof(pname), "cp_prep_%d", ++prep_seq);
        PGresult *pr = PQprepare(c, pname, sql, 0, NULL);
        int pst = (int)PQresultStatus(pr);
        PQclear(pr);
        if (pst != (int)PGRES_COMMAND_OK) {
            t->first_st = (int)PGRES_FATAL_ERROR;
            /* Re-fetch prepared status via PQsendQueryParams so error trace captured identically */
            PQsendQueryParams(c, sql, 0, NULL, NULL, NULL, NULL, 0);
            drain_plain_results(c, t);
            t->txn_after = (int)PQtransactionStatus(c);
            return;
        }
        if (PQsendQueryPrepared(c, pname, 0, NULL, NULL, NULL, 0) != 1) {
            t->txn_after = (int)PQtransactionStatus(c);
            return;
        }
    }

    /* All modes: stream results via PQgetResult */
    /* mode 0 (PQsendQuery) or mode 1 (PQsendQueryParams): stream results via PQgetResult */
    PGresult *r;
    while ((r = PQgetResult(c)) != NULL) {
        rec_result(t, r);
        if (PQresultStatus(r) == PGRES_COPY_IN) {
            t->nfields = PQnfields(r);
            t->binary = PQbinaryTuples(r);
            PQclear(r);
            feed_copy_in(c, data, len, chunk, use_fail, fail_text, t);
            t->txn_after = (int)PQtransactionStatus(c);
            if (mode == 2) {
                char ds[96]; snprintf(ds, sizeof(ds), "DEALLOCATE %s", pname);
                PQclear(PQexec(c, ds));
            }
            return;
        } else if (PQresultStatus(r) == PGRES_COPY_OUT) {
            t->nfields = PQnfields(r);
            t->binary = PQbinaryTuples(r);
            for (int i = 0; i < t->nfields; i++) if (PQfformat(r, i) != 0) t->fmts_zero = 0;
            PQclear(r);
            drain_copy_out_stream(c, t);
            t->txn_after = (int)PQtransactionStatus(c);
            if (mode == 2) {
                char ds[96]; snprintf(ds, sizeof(ds), "DEALLOCATE %s", pname);
                PQclear(PQexec(c, ds));
            }
            return;
        }
        PQclear(r);
    }
    t->txn_after = (int)PQtransactionStatus(c);
    if (mode == 2) {
        char ds[96]; snprintf(ds, sizeof(ds), "DEALLOCATE %s", pname);
        PQclear(PQexec(c, ds));
    }
}

static int compare_traces(const char *label, const Trace *pg, const Trace *hc, int mm) {
    int ok = 1;
    if (pg->first_st != hc->first_st) {
        printf("DIFF %s first_st PG=%d HC=%d\n", label, pg->first_st, hc->first_st);
        ok = 0;
    }
    if (pg->nresults != hc->nresults) {
        printf("DIFF %s nresults PG=%d HC=%d (HC item_st[0]=%d code=%s)\n", label, pg->nresults, hc->nresults, hc->item_st[0], hc->code);
        ok = 0;
    }
    int m = pg->nresults < hc->nresults ? pg->nresults : hc->nresults;
    if (m > MAX_RESULTS) m = MAX_RESULTS;
    for (int i = 0; i < m; i++) {
        if (pg->item_st[i] != hc->item_st[i]) {
            printf("DIFF %s item[%d] status PG=%d HC=%d\n", label, i, pg->item_st[i], hc->item_st[i]);
            ok = 0;
        }
        if (strcmp(pg->item_tag[i], hc->item_tag[i]) != 0) {
            printf("DIFF %s item[%d] tag PG='%s' HC='%s'\n", label, i, pg->item_tag[i], hc->item_tag[i]);
            ok = 0;
        }
    }
    if (strcmp(pg->code, hc->code) != 0) {
        printf("DIFF %s code PG='%s' HC='%s' (PG M='%s', HC M='%s')\n", label, pg->code, hc->code, pg->m, hc->m);
        ok = 0;
    }
    if (pg->err_count != hc->err_count) {
        printf("DIFF %s err_count PG=%d HC=%d\n", label, pg->err_count, hc->err_count);
        ok = 0;
    }
    if (pg->txn_after != hc->txn_after) {
        printf("DIFF %s txn_after PG=%d HC=%d\n", label, pg->txn_after, hc->txn_after);
        ok = 0;
    }
    if (pg->first_st == (int)PGRES_COPY_OUT || pg->first_st == (int)PGRES_COPY_IN) {
        if (pg->nfields != hc->nfields || pg->binary != hc->binary || pg->fmts_zero != hc->fmts_zero) {
            printf("DIFF %s copy hdr PG(nf=%d bin=%d fmt0=%d) HC(nf=%d bin=%d fmt0=%d)\n",
                   label, pg->nfields, pg->binary, pg->fmts_zero, hc->nfields, hc->binary, hc->fmts_zero);
            ok = 0;
        }
    }
    if (pg->first_st == (int)PGRES_COPY_OUT && pg->err_count == 0 && pg->nresults > 0) {
        if (pg->data_len != hc->data_len || pg->data_trunc || hc->data_trunc ||
            (pg->data_len <= CAP_BYTES && memcmp(pg->data, hc->data, (size_t)pg->data_len) != 0)) {
            printf("DIFF %s COPY OUT payload mismatch PG(len=%lld) HC(len=%lld)\nPG=[%.*s]\nHC=[%.*s]\n",
                   label, pg->data_len, hc->data_len,
                   (int)(pg->data_len < 400 ? pg->data_len : 400), (const char *)pg->data,
                   (int)(hc->data_len < 400 ? hc->data_len : 400), (const char *)hc->data);
            ok = 0;
        }
    }
    if (pg->err_count > 0 && hc->err_count > 0) {
        int mok = 1;
        if (mm == MM_EXACT) mok = (strcmp(pg->m, hc->m) == 0);
        else if (mm == MM_PREFIX) mok = (strlen(hc->m) > 0 && strncmp(pg->m, hc->m, strlen(hc->m)) == 0);
        if (!mok) {
            printf("DIFF %s message mode=%d mismatch PG M='%s' HC M='%s'\n", label, mm, pg->m, hc->m);
            ok = 0;
        }
        if (hc->d_null != 1 || hc->m[0] == 0 || strstr(hc->m, "CANARY") || strstr(hc->d, "CANARY")) {
            printf("DIFF %s HC redaction invariant failed d_null=%d M='%s' D='%s'\n", label, hc->d_null, hc->m, hc->d);
            ok = 0;
        }
    }
    return ok;
}

static int exec_ok(PGconn *c, const char *sql) {
    PGresult *r = PQexec(c, sql);
    int ok = (PQresultStatus(r) == PGRES_COMMAND_OK || PQresultStatus(r) == PGRES_TUPLES_OK);
    if (!ok) {
        fprintf(stderr, "exec_ok failed for [%s]: %s (state %s)\n", sql, PQerrorMessage(c),
                PQresultErrorField(r, PG_DIAG_SQLSTATE) ? PQresultErrorField(r, PG_DIAG_SQLSTATE) : "");
    }
    PQclear(r);
    return ok;
}

static int compare_tables(const char *label, PGconn *pg, PGconn *hc, const char *sql) {
    PGresult *a = PQexec(pg, sql), *b = PQexec(hc, sql);
    int ok = 1;
    if (PQresultStatus(a) != PGRES_TUPLES_OK || PQresultStatus(b) != PGRES_TUPLES_OK) {
        printf("DIFF %s table query failed PG st=%d (%s) HC st=%d (%s)\n", label,
               PQresultStatus(a), PQerrorMessage(pg), PQresultStatus(b), PQerrorMessage(hc));
        ok = 0;
    } else if (PQntuples(a) != PQntuples(b) || PQnfields(a) != PQnfields(b)) {
        printf("DIFF %s table shape PG=%dx%d HC=%dx%d\n", label, PQntuples(a), PQnfields(a), PQntuples(b), PQnfields(b));
        ok = 0;
    } else {
        for (int r = 0; r < PQntuples(a); r++) {
            for (int c = 0; c < PQnfields(a); c++) {
                int na = PQgetisnull(a, r, c), nb = PQgetisnull(b, r, c);
                if (na != nb || (!na && strcmp(PQgetvalue(a, r, c), PQgetvalue(b, r, c)) != 0)) {
                    printf("DIFF %s cell(%d,%d) PG(null=%d,'%s') HC(null=%d,'%s')\n", label, r, c, na, PQgetvalue(a, r, c), nb, PQgetvalue(b, r, c));
                    ok = 0;
                }
            }
        }
    }
    PQclear(a);
    PQclear(b);
    return ok;
}

static void ensure_idle(PGconn *c) {
    if (PQtransactionStatus(c) != PQTRANS_IDLE) {
        PGresult *r = PQexec(c, "ROLLBACK");
        PQclear(r);
    }
}

static void reset_tables(PGconn *pg, PGconn *hc) {
    ensure_idle(pg);
    ensure_idle(hc);
    exec_ok(pg, "DELETE FROM cp_child");
    exec_ok(hc, "DELETE FROM cp_child");
    exec_ok(pg, "DELETE FROM cp");
    exec_ok(hc, "DELETE FROM cp");
}

static void case_in(const char *label, PGconn *pg, PGconn *hc, int mode, const char *sql,
                    const char *payload, size_t chunk, int use_fail, const char *fail_text,
                    int mm, const char *canary_in_pg_m) {
    reset_tables(pg, hc);
    Trace tp, th;
    run_copy_op(pg, mode, sql, (const unsigned char *)payload, strlen(payload), chunk, use_fail, fail_text, &tp);
    run_copy_op(hc, mode, sql, (const unsigned char *)payload, strlen(payload), chunk, use_fail, fail_text, &th);
    int ok = compare_traces(label, &tp, &th, mm);
    if (canary_in_pg_m) {
        if (!strstr(tp.m, canary_in_pg_m)) {
            printf("DIFF %s expected PG M to echo '%s' (got '%s')\n", label, canary_in_pg_m, tp.m);
            ok = 0;
        }
    }
    if (!compare_tables(label, pg, hc, "SELECT id, s, n, b, f, by, note FROM cp ORDER BY id")) ok = 0;
    if (!compare_tables(label, pg, hc, "SELECT id, pid FROM cp_child ORDER BY id")) ok = 0;
    strict_cases++;
    if (!ok) failures++;
}

static void case_to(const char *label, PGconn *pg, PGconn *hc, int mode, const char *sql,
                    const char *seed_sql) {
    reset_tables(pg, hc);
    if (seed_sql && seed_sql[0]) { exec_ok(pg, seed_sql); exec_ok(hc, seed_sql); }
    Trace tp, th;
    run_copy_op(pg, mode, sql, NULL, 0, 0, 0, NULL, &tp);
    run_copy_op(hc, mode, sql, NULL, 0, 0, 0, NULL, &th);
    int ok = compare_traces(label, &tp, &th, MM_EXACT);
    if (!compare_tables(label, pg, hc, "SELECT id, s, n, b, f, by, note FROM cp ORDER BY id")) ok = 0;
    strict_cases++;
    if (!ok) failures++;
}

static void assert_div(const char *label, int cond_pg, int cond_hc, int healthy_ok) {
    int ok = cond_pg && cond_hc && healthy_ok;
    expected_divergences++;
    if (!ok) {
        printf("EXPECTED_DIVERGENCE_FAIL %s pg=%d hc=%d healthy=%d\n", label, cond_pg, cond_hc, healthy_ok);
        failures++;
    }
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 3) return 2;
    const char *pw = getenv("HC_PG_DIFF_PW");
    if (!pw || strlen(pw) < 16) return 2;
    char pgc[512], hcc[512];
    snprintf(pgc, sizeof(pgc), "host=127.0.0.1 port=%s user=hc_n11_ref dbname=hc_n11_ref password=%s sslmode=prefer connect_timeout=10", argv[1], pw);
    snprintf(hcc, sizeof(hcc), "host=127.0.0.1 port=%s user=hc_n11_ref dbname=hc_n11_ref password=%s sslmode=prefer connect_timeout=10", argv[2], pw);
    PGconn *pg = PQconnectdb(pgc), *hc = PQconnectdb(hcc);
    if (PQstatus(pg) != CONNECTION_OK || PQstatus(hc) != CONNECTION_OK) {
        fprintf(stderr, "connect failed pg=%s hc=%s\n", PQerrorMessage(pg), PQerrorMessage(hc));
        return 1;
    }

    PGresult *vr = PQexec(pg, "SELECT current_setting('server_version_num')");
    int vnum = atoi(PQgetvalue(vr, 0, 0));
    PQclear(vr);
    if (vnum < 180000 || vnum >= 190000) { fprintf(stderr, "expected PG 18, got %d\n", vnum); return 1; }

    /* Reset reference tables from any prior run sharing this disposable PG container (PG side only). */
    exec_ok(pg, "DROP TABLE IF EXISTS cp_child");
    exec_ok(pg, "DROP TABLE IF EXISTS cp");
    if (!exec_ok(pg, "CREATE TABLE cp (id INTEGER PRIMARY KEY, s TEXT, n INTEGER, b BOOLEAN, f REAL, by BYTEA, note TEXT NOT NULL DEFAULT 'dflt')") ||
        !exec_ok(hc, "CREATE TABLE cp (id INTEGER PRIMARY KEY, s TEXT, n INTEGER, b BOOLEAN, f REAL, by BYTEA, note TEXT NOT NULL DEFAULT 'dflt')")) {
        fprintf(stderr, "create cp failed\n"); return 1;
    }
    if (!exec_ok(pg, "CREATE TABLE cp_child (id INTEGER PRIMARY KEY, pid INTEGER REFERENCES cp(id))") ||
        !exec_ok(hc, "CREATE TABLE cp_child (id INTEGER PRIMARY KEY, pid INTEGER REFERENCES cp(id))")) {
        fprintf(stderr, "create cp_child failed\n"); return 1;
    }

    /* Seed bytea via COPY itself and compare exact outcome and table contents. */
    reset_tables(pg, hc);
    exec_ok(pg, "INSERT INTO cp (id, s) VALUES (50, 'b0'), (51, 'b1')");
    exec_ok(hc, "INSERT INTO cp (id, s) VALUES (50, 'b0'), (51, 'b1')");
    const char *bytea_copy_seed = "50\t\\\\x00ff\n51\t\\\\x0102ff\n";
    /* Note: ids 50, 51 already exist above; update via DELETE+reinsert to make bytea COPY non-conflicting. */
    exec_ok(pg, "DELETE FROM cp"); exec_ok(hc, "DELETE FROM cp");
    Trace sbp, sbh;
    run_copy_op(pg, 0, "COPY cp (id, by) FROM STDIN", (const unsigned char *)bytea_copy_seed, strlen(bytea_copy_seed), 3, 0, NULL, &sbp);
    run_copy_op(hc, 0, "COPY cp (id, by) FROM STDIN", (const unsigned char *)bytea_copy_seed, strlen(bytea_copy_seed), 3, 0, NULL, &sbh);
    int sok = compare_traces("seed bytea via COPY FROM", &sbp, &sbh, MM_EXACT);
    if (!compare_tables("bytea seed table", pg, hc, "SELECT id, s, n, b, f, by, note FROM cp ORDER BY id")) sok = 0;
    strict_cases++;
    if (!sok) failures++;

    const char *seed_with_by = "INSERT INTO cp VALUES "
        "(1, 'plain', 10, true, 1.5, NULL, 'n1'), "
        "(2, '', NULL, false, -2.25, NULL, 'n2'), "
        "(3, 'a|b\\c', -42, true, 0.125, NULL, 'NULL')";

    case_to("TO text default simple", pg, hc, 0, "COPY cp TO STDOUT", seed_with_by);
    case_to("TO text default ext params", pg, hc, 1, "COPY cp TO STDOUT", seed_with_by);
    case_to("TO text default prepared stmt", pg, hc, 2, "COPY cp TO STDOUT", seed_with_by);
    case_to("TO text cols reordered", pg, hc, 0, "COPY cp (note, id, s) TO STDOUT", seed_with_by);
    case_to("TO text custom DELIM NULL", pg, hc, 0, "COPY cp (id, s, note) TO STDOUT WITH (DELIMITER '|', NULL 'NIL')", seed_with_by);
    case_to("TO text DELIM pipe escaping", pg, hc, 0, "COPY cp (id, s) TO STDOUT (FORMAT text, DELIMITER '|')", seed_with_by);

    case_to("TO csv default simple", pg, hc, 0, "COPY cp TO STDOUT WITH (FORMAT csv)", seed_with_by);
    case_to("TO csv default ext", pg, hc, 1, "COPY cp TO STDOUT WITH (FORMAT csv)", seed_with_by);
    case_to("TO csv HEADER true", pg, hc, 0, "COPY cp (id, s, n) TO STDOUT WITH (FORMAT csv, HEADER true)", seed_with_by);
    case_to("TO csv legacy CSV HEADER DELIM", pg, hc, 0, "COPY cp (id, s) TO STDOUT CSV HEADER DELIMITER '|'", seed_with_by);
    case_to("TO csv WITH bare CSV HEADER", pg, hc, 0, "COPY cp (id, s) TO STDOUT WITH CSV HEADER", seed_with_by);
    case_to("TO csv QUOTE single-quote NULL 'NULL'", pg, hc, 0, "COPY cp (id, s, note) TO STDOUT (FORMAT csv, QUOTE '''', NULL 'NULL')", seed_with_by);
    case_to("TO csv nullstr matches data", pg, hc, 0, "COPY cp (id, note) TO STDOUT (FORMAT csv, NULL 'n1')", seed_with_by);
    case_to("TO csv FORMAT 'csv' quoted", pg, hc, 0, "COPY cp (id) TO STDOUT WITH (FORMAT 'csv')", seed_with_by);

    case_to("TO empty table default text", pg, hc, 0, "COPY cp TO STDOUT", "");
    case_to("TO empty table CSV HEADER", pg, hc, 0, "COPY cp (id, s) TO STDOUT (FORMAT csv, HEADER)", "");
    case_to("TO COPY (SELECT ...) filtered ordered text", pg, hc, 0,
            "COPY (SELECT id, s FROM cp WHERE id >= 1 ORDER BY id DESC) TO STDOUT", seed_with_by);
    case_to("TO COPY (SELECT ...) CSV HEADER", pg, hc, 1,
            "COPY (SELECT id, n FROM cp ORDER BY id) TO STDOUT WITH (FORMAT csv, HEADER true)", seed_with_by);

    const char *t_in1 =
        "10\talpha\\tbeta\\n\\x41\\101\t\\N\tt\t1.5\t\\\\x00ff\n"
        "11\t\\N\t5\tfalse\t-2.25\t\\N\n"
        "12\tplain\t0\t1\t0.125\t\n"
        "13\t\\\\N\t\t0\t0\t\\\\x4142\n";
    case_in("FROM text escapes NULL bytea hex", pg, hc, 0,
            "COPY cp (id, s, n, b, f, by) FROM STDIN", t_in1, 0, 0, NULL, MM_SQLSTATE_ONLY, NULL);
    case_in("FROM text 1-byte chunks", pg, hc, 0,
            "COPY cp (id, s, n, b, f, by) FROM STDIN", t_in1, 1, 0, NULL, MM_SQLSTATE_ONLY, NULL);
    case_in("FROM text 3-byte chunks ext protocol", pg, hc, 1,
            "COPY cp (id, s, n, b, f, by) FROM STDIN", t_in1, 3, 0, NULL, MM_SQLSTATE_ONLY, NULL);
    case_in("FROM text prepared statement", pg, hc, 2,
            "COPY cp (id, s, n, b, f, by) FROM STDIN", t_in1, 7, 0, NULL, MM_SQLSTATE_ONLY, NULL);

    case_in("FROM text control and octal and unknown escapes", pg, hc, 0,
            "COPY cp (id, s, n) FROM STDIN", "60\t\\b\\f\\v\\r\\001\\7\\12\\z\t\\N\n", 2, 0, NULL, MM_SQLSTATE_ONLY, NULL);
    case_in("FROM text DELIM pipe NULL NIL custom", pg, hc, 0,
            "COPY cp (id, s) FROM STDIN WITH (DELIMITER '|', NULL 'NIL')",
            "70|a\\|b\n71|NIL\n72|\\NIL\n", 4, 0, NULL, MM_SQLSTATE_ONLY, NULL);

    case_in("FROM omitted columns get default and NULL", pg, hc, 0,
            "COPY cp (id, n) FROM STDIN", "80\t9\n", 0, 0, NULL, MM_EXACT, NULL);
    case_in("FROM last line no newline", pg, hc, 0,
            "COPY cp (id, s) FROM STDIN", "90\ta\n91\tb", 0, 0, NULL, MM_EXACT, NULL);
    case_in("FROM CRLF consistent", pg, hc, 0,
            "COPY cp (id, s) FROM STDIN", "92\tx\r\n93\ty\r\n", 5, 0, NULL, MM_EXACT, NULL);
    case_in("FROM CRLF last no newline", pg, hc, 0,
            "COPY cp (id, s) FROM STDIN", "94\tx\r\n95\ty", 2, 0, NULL, MM_EXACT, NULL);
    case_in("FROM backslash-dot marker stops early", pg, hc, 0,
            "COPY cp (id, s) FROM STDIN", "96\tbefore\n\\.\n97\tafter\n", 0, 0, NULL, MM_EXACT, NULL);
    case_in("FROM literal backslash-dot value (escaped)", pg, hc, 0,
            "COPY cp (id, s) FROM STDIN", "98\t\\\\.\n", 0, 0, NULL, MM_EXACT, NULL);

    const char *c_in1 = "100,\"hello, world\",10\n101,\"say \"\"hi\"\"\",20\n102,\"\",30\n103,,40\n104,\"line1\nline2\nline3\",50\n";
    case_in("FROM CSV default empty-vs-NULL quotes newlines", pg, hc, 0,
            "COPY cp (id, s, n) FROM STDIN WITH (FORMAT csv)", c_in1, 0, 0, NULL, MM_EXACT, NULL);
    case_in("FROM CSV 1-byte chunks", pg, hc, 0,
            "COPY cp (id, s, n) FROM STDIN WITH (FORMAT csv)", c_in1, 1, 0, NULL, MM_EXACT, NULL);
    case_in("FROM CSV custom NULL NULL and quoted NULL", pg, hc, 0,
            "COPY cp (id, s) FROM STDIN (FORMAT csv, NULL 'NULL')",
            "110,NULL\n111,\"NULL\"\n112,\"\"\n113,plain\n", 3, 0, NULL, MM_EXACT, NULL);
    case_in("FROM CSV custom ESCAPE backslash", pg, hc, 0,
            "COPY cp (id, s) FROM STDIN WITH (FORMAT csv, ESCAPE '\\')",
            "114,\"a\\\"b\\\\c\"\n", 2, 0, NULL, MM_EXACT, NULL);
    case_in("FROM CSV QUOTE single-quote", pg, hc, 0,
            "COPY cp (id, s) FROM STDIN (FORMAT csv, QUOTE '''')",
            "115,'a,b'\n116,'it''s ok'\n", 2, 0, NULL, MM_EXACT, NULL);
    case_in("FROM CSV literal backslash-N is text", pg, hc, 0,
            "COPY cp (id, s) FROM STDIN WITH (FORMAT csv)", "117,\\N\n", 0, 0, NULL, MM_EXACT, NULL);
    case_in("FROM CSV HEADER true skip", pg, hc, 0,
            "COPY cp (id, s) FROM STDIN WITH (FORMAT csv, HEADER true)", "id,s\n120,after_hdr\n", 0, 0, NULL, MM_EXACT, NULL);
    case_in("FROM CSV HEADER MATCH exact", pg, hc, 0,
            "COPY cp (s, id) FROM STDIN (FORMAT csv, HEADER MATCH)", "s,id\nval,121\n", 0, 0, NULL, MM_EXACT, NULL);
    case_in("FROM CSV legacy HEADER DELIMITER", pg, hc, 0,
            "COPY cp (id, s) FROM STDIN CSV HEADER DELIMITER '|'", "id|s\n122|pipe_csv\n", 0, 0, NULL, MM_EXACT, NULL);

    /* Multi-statement simple Q scripts containing COPY FROM. */
    for (int script_idx = 0; script_idx < 3; script_idx++) {
        reset_tables(pg, hc);
        const char *sql =
            script_idx == 0 ? "COPY cp (id, s) FROM STDIN; SELECT id FROM cp ORDER BY id" :
            script_idx == 1 ? "INSERT INTO cp (id, s) VALUES (300, 'pre'); COPY cp (id, s) FROM STDIN; COPY cp (id, s) FROM STDIN" :
                              "COPY cp (id, s) FROM STDIN; INSERT INTO cp (id, s) VALUES (301, 'dup')";
        const char *data1 = script_idx == 0 ? "301\tfirst\n" : (script_idx == 1 ? "310\ta\n" : "301\tone\n");
        const char *data2 = script_idx == 1 ? "311\tb\n" : NULL;
        Trace tp, th;
        PGconn *conns[2] = { pg, hc };
        Trace *trs[2] = { &tp, &th };
        for (int ci = 0; ci < 2; ci++) {
            PGconn *c = conns[ci];
            Trace *t = trs[ci];
            init_trace(t);
            PQsendQuery(c, sql);
            int fed_first = 0, fed_second = 0;
            PGresult *r;
            while ((r = PQgetResult(c)) != NULL) {
                rec_result(t, r);
                if (PQresultStatus(r) == PGRES_COPY_IN && !fed_first) {
                    t->nfields = PQnfields(r); t->binary = PQbinaryTuples(r);
                    PQclear(r);
                    PQputCopyData(c, data1, (int)strlen(data1));
                    PQputCopyEnd(c, NULL);
                    fed_first = 1;
                    continue;
                } else if (PQresultStatus(r) == PGRES_COPY_IN && fed_first && !fed_second && data2) {
                    t->nfields = PQnfields(r); t->binary = PQbinaryTuples(r);
                    PQclear(r);
                    PQputCopyData(c, data2, (int)strlen(data2));
                    PQputCopyEnd(c, NULL);
                    fed_second = 1;
                    continue;
                }
                PQclear(r);
            }
            t->txn_after = (int)PQtransactionStatus(c);
        }
        int ok = compare_traces(script_idx == 0 ? "multi Q COPY; SELECT" : script_idx == 1 ? "multi Q two COPY FROM" : "multi Q COPY then dup rollback", &tp, &th, MM_SQLSTATE_ONLY);
        if (!compare_tables("multi Q table", pg, hc, "SELECT id, s, n, b, f, by, note FROM cp ORDER BY id")) ok = 0;
        strict_cases++;
        if (!ok) failures++;
    }

    struct { const char *name; const char *sql; const char *data; int mm; const char *canary; } errs[] = {
        {"fewer fields text", "COPY cp (id, s, n) FROM STDIN", "200\tonlytwo\n", MM_PREFIX, NULL},
        {"more fields text", "COPY cp (id, s, n) FROM STDIN", "200\ta\t2\textra\n", MM_EXACT, NULL},
        {"bad int with canary", "COPY cp (id, s) FROM STDIN", "CANARY_INT_900\tfoo\n", MM_SQLSTATE_ONLY, "CANARY_INT_900"},
        {"int overflow", "COPY cp (id, s) FROM STDIN", "9999999999999999999999999\tx\n", MM_SQLSTATE_ONLY, NULL},
        {"bad bool text", "COPY cp (id, b) FROM STDIN", "200\tCANARY_BOOL\n", MM_SQLSTATE_ONLY, "CANARY_BOOL"},
        {"bad float text", "COPY cp (id, f) FROM STDIN", "200\tCANARY_FLOAT\n", MM_SQLSTATE_ONLY, "CANARY_FLOAT"},
        {"null into NOT NULL note", "COPY cp (id, note) FROM STDIN", "200\t\\N\n", MM_SQLSTATE_ONLY, NULL},
        {"mixed LF CRLF", "COPY cp (id, s) FROM STDIN", "200\ta\n201\tb\r\n", MM_SQLSTATE_ONLY, NULL},
        {"bare CR in text", "COPY cp (id, s) FROM STDIN", "200\ta\rb\n", MM_SQLSTATE_ONLY, NULL},
        {"dot marker trailing space", "COPY cp (id, s) FROM STDIN", "200\ta\n\\. \n", MM_EXACT, NULL},
        {"CSV unterminated quote", "COPY cp (id, s) FROM STDIN (FORMAT csv)", "200,\"abc\n", MM_EXACT, NULL},
        {"CSV quote in unquoted", "COPY cp (id, s) FROM STDIN (FORMAT csv)", "200,ab\"cd\n", MM_SQLSTATE_ONLY, NULL},
        {"CSV too few fields", "COPY cp (id, s, n) FROM STDIN (FORMAT csv)", "200,a\n", MM_PREFIX, NULL},
        {"CSV too many fields", "COPY cp (id, s, n) FROM STDIN (FORMAT csv)", "200,a,1,x\n", MM_EXACT, NULL},
        {"CSV HEADER MATCH mismatch", "COPY cp (id, s) FROM STDIN (FORMAT csv, HEADER MATCH)", "s,id\n", MM_SQLSTATE_ONLY, NULL},
        {"unique PK violation", "COPY cp (id, s) FROM STDIN", "200\tfirst\n200\tCANARY_SECOND_DUP\n", MM_SQLSTATE_ONLY, NULL},
        {"FK violation in COPY", "COPY cp_child (id, pid) FROM STDIN", "1\t999999\n", MM_SQLSTATE_ONLY, NULL},
    };
    for (size_t i = 0; i < sizeof(errs) / sizeof(errs[0]); i++) {
        case_in(errs[i].name, pg, hc, 0, errs[i].sql, errs[i].data, 5, 0, NULL, errs[i].mm, errs[i].canary);
    }



    {
        reset_tables(pg, hc);
        const char badutf[] = { '2','1','0','\t', (char)0xff, (char)0xfe, '\n', 0 };
        Trace tp, th;
        run_copy_op(pg, 0, "COPY cp (id, s) FROM STDIN", (const unsigned char *)badutf, sizeof(badutf) - 1, 0, 0, NULL, &tp);
        run_copy_op(hc, 0, "COPY cp (id, s) FROM STDIN", (const unsigned char *)badutf, sizeof(badutf) - 1, 0, 0, NULL, &th);
        int ok = compare_traces("non-UTF8 field bytes", &tp, &th, MM_SQLSTATE_ONLY);
        if (!compare_tables("non-UTF8 table", pg, hc, "SELECT id, s, n, b, f, by, note FROM cp ORDER BY id")) ok = 0;
        strict_cases++;
        if (!ok) failures++;
    }

    case_in("CopyFail outside tx", pg, hc, 0, "COPY cp (id, s) FROM STDIN", "220\tpartial\n", 0, 1,
            "CANARY_FAIL_TEXT_SHOULD_BE_REDACTED", MM_PREFIX, "CANARY_FAIL_TEXT_SHOULD_BE_REDACTED");

    {
        reset_tables(pg, hc);
        exec_ok(pg, "BEGIN"); exec_ok(hc, "BEGIN");
        Trace tp, th;
        const char *pl = "221\tpartial\n";
        run_copy_op(pg, 0, "COPY cp (id, s) FROM STDIN", (const unsigned char *)pl, strlen(pl), 0, 1, "STOP_NOW", &tp);
        run_copy_op(hc, 0, "COPY cp (id, s) FROM STDIN", (const unsigned char *)pl, strlen(pl), 0, 1, "STOP_NOW", &th);
        int ok = compare_traces("CopyFail in explicit tx 57014 'E'", &tp, &th, MM_PREFIX);
        PGresult *ra = PQexec(pg, "SELECT 1"), *rb = PQexec(hc, "SELECT 1");
        const char *ca = PQresultErrorField(ra, PG_DIAG_SQLSTATE);
        const char *cb = PQresultErrorField(rb, PG_DIAG_SQLSTATE);
        if (!ca || !cb || strcmp(ca, cb) != 0 || strcmp(ca, "25P02") != 0) ok = 0;
        PQclear(ra); PQclear(rb);
        exec_ok(pg, "ROLLBACK"); exec_ok(hc, "ROLLBACK");
        if (!compare_tables("CopyFail explicit rollback table", pg, hc, "SELECT id FROM cp ORDER BY id")) ok = 0;
        strict_cases++;
        if (!ok) failures++;
    }

    {
        reset_tables(pg, hc);
        exec_ok(pg, "BEGIN"); exec_ok(hc, "BEGIN");
        exec_ok(pg, "INSERT INTO cp (id, s) VALUES (230, 'in_tx_before')"); exec_ok(hc, "INSERT INTO cp (id, s) VALUES (230, 'in_tx_before')");
        Trace tp, th;
        const char *pl = "231\tok\nBADLINE\n";
        run_copy_op(pg, 0, "COPY cp (id, s) FROM STDIN", (const unsigned char *)pl, strlen(pl), 0, 0, NULL, &tp);
        run_copy_op(hc, 0, "COPY cp (id, s) FROM STDIN", (const unsigned char *)pl, strlen(pl), 0, 0, NULL, &th);
        int ok = compare_traces("COPY bad row in explicit tx", &tp, &th, MM_SQLSTATE_ONLY);
        exec_ok(pg, "ROLLBACK"); exec_ok(hc, "ROLLBACK");
        if (!compare_tables("explicit tx rollback table", pg, hc, "SELECT id FROM cp ORDER BY id")) ok = 0;
        strict_cases++;
        if (!ok) failures++;
    }

    {
        reset_tables(pg, hc);
        exec_ok(pg, "BEGIN"); exec_ok(hc, "BEGIN");
        Trace tp, th;
        const char *pl = "240\tcommitted\n";
        run_copy_op(pg, 0, "COPY cp (id, s) FROM STDIN", (const unsigned char *)pl, strlen(pl), 0, 0, NULL, &tp);
        run_copy_op(hc, 0, "COPY cp (id, s) FROM STDIN", (const unsigned char *)pl, strlen(pl), 0, 0, NULL, &th);
        int ok = compare_traces("COPY in explicit tx commit", &tp, &th, MM_EXACT);
        exec_ok(pg, "COMMIT"); exec_ok(hc, "COMMIT");
        if (!compare_tables("explicit commit table", pg, hc, "SELECT id, s FROM cp ORDER BY id")) ok = 0;
        strict_cases++;
        if (!ok) failures++;
    }

    case_in("missing table FROM 42P01", pg, hc, 0, "COPY nope_tbl_xyz FROM STDIN", "1\n", 0, 0, NULL, MM_SQLSTATE_ONLY, NULL);
    case_in("missing table TO 42P01", pg, hc, 0, "COPY nope_tbl_xyz TO STDOUT", "", 0, 0, NULL, MM_SQLSTATE_ONLY, NULL);
    case_in("missing col FROM 42703", pg, hc, 0, "COPY cp (id, nope_col) FROM STDIN", "1\n", 0, 0, NULL, MM_SQLSTATE_ONLY, NULL);
    case_in("missing col TO 42703", pg, hc, 0, "COPY cp (id, nope_col) TO STDOUT", "", 0, 0, NULL, MM_SQLSTATE_ONLY, NULL);
    case_in("duplicate col FROM 42701", pg, hc, 0, "COPY cp (id, id) FROM STDIN", "1\n", 0, 0, NULL, MM_SQLSTATE_ONLY, NULL);
    case_in("duplicate col TO 42701", pg, hc, 0, "COPY cp (id, id) TO STDOUT", "", 0, 0, NULL, MM_SQLSTATE_ONLY, NULL);

    {
        reset_tables(pg, hc);
        exec_ok(pg, "BEGIN READ ONLY"); exec_ok(hc, "BEGIN READ ONLY");
        Trace tp, th;
        run_copy_op(pg, 0, "COPY cp FROM STDIN", (const unsigned char *)"1\tx\n", 4, 0, 0, NULL, &tp);
        run_copy_op(hc, 0, "COPY cp FROM STDIN", (const unsigned char *)"1\tx\n", 4, 0, 0, NULL, &th);
        int ok = compare_traces("RO tx COPY FROM 25006", &tp, &th, MM_SQLSTATE_ONLY);
        exec_ok(pg, "ROLLBACK"); exec_ok(hc, "ROLLBACK");
        exec_ok(pg, "BEGIN READ ONLY"); exec_ok(hc, "BEGIN READ ONLY");
        run_copy_op(pg, 0, "COPY cp TO STDOUT", NULL, 0, 0, 0, NULL, &tp);
        run_copy_op(hc, 0, "COPY cp TO STDOUT", NULL, 0, 0, 0, NULL, &th);
        if (!compare_traces("RO tx COPY TO allowed", &tp, &th, MM_EXACT)) ok = 0;
        exec_ok(pg, "COMMIT"); exec_ok(hc, "COMMIT");
        if (PQtransactionStatus(pg) != PQTRANS_IDLE || PQtransactionStatus(hc) != PQTRANS_IDLE) ok = 0;
        strict_cases++;
        if (!ok) failures++;
    }

    {
        reset_tables(pg, hc);
        exec_ok(pg, "BEGIN"); exec_ok(hc, "BEGIN");
        PGresult *e1 = PQexec(pg, "SELECT nonexistent_col_xyz_1"), *e2 = PQexec(hc, "SELECT nonexistent_col_xyz_1");
        PQclear(e1); PQclear(e2);
        Trace tp, th;
        run_copy_op(pg, 0, "COPY cp TO STDOUT", NULL, 0, 0, 0, NULL, &tp);
        run_copy_op(hc, 0, "COPY cp TO STDOUT", NULL, 0, 0, 0, NULL, &th);
        int ok = compare_traces("failed tx COPY TO 25P02", &tp, &th, MM_SQLSTATE_ONLY);
        run_copy_op(pg, 0, "COPY cp FROM STDIN", (const unsigned char *)"1\tx\n", 4, 0, 0, NULL, &tp);
        run_copy_op(hc, 0, "COPY cp FROM STDIN", (const unsigned char *)"1\tx\n", 4, 0, 0, NULL, &th);
        if (!compare_traces("failed tx COPY FROM 25P02", &tp, &th, MM_SQLSTATE_ONLY)) ok = 0;
        exec_ok(pg, "ROLLBACK"); exec_ok(hc, "ROLLBACK");
        if (!compare_tables("failed tx after rb", pg, hc, "SELECT id FROM cp ORDER BY id")) ok = 0;
        strict_cases++;
        if (!ok) failures++;
    }

    case_to("extended COPY TO csv via PQsendQueryParams", pg, hc, 1,
            "COPY cp (id, s) TO STDOUT WITH (FORMAT csv)", seed_with_by);

    /* Explicitly asserted expected divergences (both servers' exact behavior asserted). */
    reset_tables(pg, hc);
    exec_ok(pg, seed_with_by); exec_ok(hc, seed_with_by);
    {
        Trace tp, th;
        run_copy_op(pg, 0, "COPY cp (id, s) TO STDOUT WITH (FORMAT binary)", NULL, 0, 0, 0, NULL, &tp);
        run_copy_op(hc, 0, "COPY cp (id, s) TO STDOUT WITH (FORMAT binary)", NULL, 0, 0, 0, NULL, &th);
        assert_div("ED1 COPY TO FORMAT binary",
                   tp.first_st == (int)PGRES_COPY_OUT && tp.binary == 1 && tp.data_len > 0 && tp.err_count == 0,
                   th.first_st == (int)PGRES_FATAL_ERROR && strcmp(th.code, "0A000") == 0 && th.err_count == 1,
                   PQtransactionStatus(hc) == PQTRANS_IDLE);
    }
    {
        Trace tp, th;
        run_copy_op(pg, 0, "COPY cp (id, s) TO STDOUT WITH (FORMAT text, ENCODING 'UTF8')", NULL, 0, 0, 0, NULL, &tp);
        run_copy_op(hc, 0, "COPY cp (id, s) TO STDOUT WITH (FORMAT text, ENCODING 'UTF8')", NULL, 0, 0, 0, NULL, &th);
        assert_div("ED2 COPY ENCODING option",
                   tp.first_st == (int)PGRES_COPY_OUT && tp.err_count == 0,
                   th.first_st == (int)PGRES_FATAL_ERROR && strcmp(th.code, "0A000") == 0,
                   PQtransactionStatus(hc) == PQTRANS_IDLE);
    }
    {
        Trace tp, th;
        run_copy_op(pg, 0, "COPY (VALUES (1), (2)) TO STDOUT", NULL, 0, 0, 0, NULL, &tp);
        run_copy_op(hc, 0, "COPY (VALUES (1), (2)) TO STDOUT", NULL, 0, 0, 0, NULL, &th);
        assert_div("ED3 COPY (VALUES...) TO",
                   tp.first_st == (int)PGRES_COPY_OUT && tp.data_len == 4 && tp.err_count == 0,
                   th.first_st == (int)PGRES_FATAL_ERROR && strcmp(th.code, "0A000") == 0,
                   PQtransactionStatus(hc) == PQTRANS_IDLE);
    }
    {
        reset_tables(pg, hc);
        exec_ok(pg, "BEGIN"); exec_ok(hc, "BEGIN");
        Trace tp, th;
        const char *pl = "500\t3000000000\n";
        run_copy_op(pg, 0, "COPY cp (id, n) FROM STDIN", (const unsigned char *)pl, strlen(pl), 0, 0, NULL, &tp);
        run_copy_op(hc, 0, "COPY cp (id, n) FROM STDIN", (const unsigned char *)pl, strlen(pl), 0, 0, NULL, &th);
        exec_ok(pg, "ROLLBACK"); exec_ok(hc, "ROLLBACK");
        assert_div("ED4 INTEGER width 3000000000",
                   tp.err_count == 1 && strcmp(tp.code, "22003") == 0,
                   th.err_count == 0 && th.nresults >= 1 && strcmp(th.item_tag[th.nresults - 1], "COPY 1") == 0,
                   PQtransactionStatus(hc) == PQTRANS_IDLE);
    }

    {
        reset_tables(pg, hc);
        Trace tp, th;
        run_copy_op(pg, 0, "COPY cp (id, by) FROM STDIN", (const unsigned char *)"200\t\\\\xZZ\n", 10, 0, 0, NULL, &tp);
        run_copy_op(hc, 0, "COPY cp (id, by) FROM STDIN", (const unsigned char *)"200\t\\\\xZZ\n", 10, 0, 0, NULL, &th);
        int tbl_ok = compare_tables("ED5 bytea bad hex table", pg, hc, "SELECT id FROM cp ORDER BY id");
        assert_div("ED5 bytea invalid hex SQLSTATE (PG 22023, HC 22P02)",
                   tp.err_count == 1 && strcmp(tp.code, "22023") == 0,
                   th.err_count == 1 && strcmp(th.code, "22P02") == 0 && strstr(th.m, "ZZ") == NULL,
                   tbl_ok && PQtransactionStatus(hc) == PQTRANS_IDLE);
    }

    PQfinish(pg);
    PQfinish(hc);
    printf("COPY_DIFF_SUMMARY strict_cases=%d expected_divergences=%d failures=%d\n", strict_cases, expected_divergences, failures);
    if (failures > 0) {
        printf("COPY_DIFF_FAILED failures=%d\n", failures);
        return 1;
    }
    printf("COPY_DIFF_OK strict_cases=%d expected_divergences=%d\n", strict_cases, expected_divergences);
    return 0;
}
