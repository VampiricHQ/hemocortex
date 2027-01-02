/* N07 differential wire-protocol conformance client: runs identical libpq
 * sequences against disposable PostgreSQL 18 and hc_pgwire over loopback.
 * Never prints passwords or full connection strings. Fictional fixtures only. */
#define _GNU_SOURCE
#include <libpq-fe.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MAX_ITEMS 128
#define MAX_NOTICES 64

typedef struct {
    int n;
    char codes[MAX_NOTICES][8];
    char msgs[MAX_NOTICES][192];
} Notices;

typedef struct {
    int st;
    char code[8];
    char tag[80];
    int rows;
    int cols;
    unsigned int oids[32];
    int formats[32];
    int nparams;
    unsigned int param_oids[32];
    /* cell snapshot: up to 32 rows x 16 cols, hex bytes or "-1" for NULL */
    char cells[32][16][192];
} Item;

typedef struct {
    int n;
    Item items[MAX_ITEMS];
    int txn_after;
    int notice_count;
    char notice_codes[MAX_NOTICES][8];
    char notice_msgs[MAX_NOTICES][192];
} Trace;

static int failures = 0;
static int strict_cases = 0;
static int divergence_cases = 0;

static void notice_rx(void *arg, const PGresult *res) {
    Notices *ns = (Notices *)arg;
    if (ns->n >= MAX_NOTICES) return;
    const char *c = PQresultErrorField(res, PG_DIAG_SQLSTATE);
    const char *m = PQresultErrorField(res, PG_DIAG_MESSAGE_PRIMARY);
    snprintf(ns->codes[ns->n], 8, "%s", c ? c : "");
    snprintf(ns->msgs[ns->n], 192, "%s", m ? m : "");
    ns->n++;
}

static void fill_item(Item *it, PGresult *r, int include_cells) {
    memset(it, 0, sizeof(*it));
    it->st = (int)PQresultStatus(r);
    snprintf(it->code, sizeof(it->code), "%s", PQresultErrorField(r, PG_DIAG_SQLSTATE) ? PQresultErrorField(r, PG_DIAG_SQLSTATE) : "");
    snprintf(it->tag, sizeof(it->tag), "%s", PQcmdStatus(r));
    it->rows = PQntuples(r);
    it->cols = PQnfields(r);
    it->nparams = PQnparams(r);
    for (int f = 0; f < it->cols && f < 32; f++) {
        it->oids[f] = PQftype(r, f);
        it->formats[f] = PQfformat(r, f);
    }
    for (int f = 0; f < it->nparams && f < 32; f++) it->param_oids[f] = PQparamtype(r, f);
    if (include_cells) {
        int nr = it->rows < 32 ? it->rows : 32;
        int nc = it->cols < 16 ? it->cols : 16;
        for (int y = 0; y < nr; y++) {
            for (int x = 0; x < nc; x++) {
                if (PQgetisnull(r, y, x)) {
                    snprintf(it->cells[y][x], sizeof(it->cells[y][x]), "NULL");
                } else {
                    const unsigned char *p = (const unsigned char *)PQgetvalue(r, y, x);
                    int len = PQgetlength(r, y, x);
                    /* up to 64 bytes hex */
                    int cap = len > 64 ? 64 : len;
                    char *out = it->cells[y][x];
                    for (int b = 0; b < cap; b++) snprintf(out + b * 2, 3, "%02x", p[b]);
                    if (cap != len) strcpy(out + cap * 2, "...");
                }
            }
        }
    }
}

static int item_eq(const Item *a, const Item *b, const char *label, int idx, int compare_cells, int compare_param_oids, int compare_row_oids) {
    int ok = 1;
    if (a->st != b->st || strcmp(a->code, b->code) != 0 || strcmp(a->tag, b->tag) != 0 ||
        a->rows != b->rows || a->cols != b->cols || a->nparams != b->nparams) {
        ok = 0;
    }
    if (compare_row_oids) {
        for (int f = 0; f < a->cols && f < 32; f++) {
            if (a->oids[f] != b->oids[f] || a->formats[f] != b->formats[f]) ok = 0;
        }
    }
    if (compare_param_oids) {
        for (int f = 0; f < a->nparams && f < 32; f++) if (a->param_oids[f] != b->param_oids[f]) ok = 0;
    }
    if (compare_cells && ok) {
        int nr = a->rows < 32 ? a->rows : 32;
        int nc = a->cols < 16 ? a->cols : 16;
        for (int y = 0; y < nr; y++) for (int x = 0; x < nc; x++) {
            if (strcmp(a->cells[y][x], b->cells[y][x]) != 0) ok = 0;
        }
    }
    if (!ok) {
        printf("DIFF %s[%d]:\n  PG st=%d code=%s tag='%s' rows=%d cols=%d\n  HC st=%d code=%s tag='%s' rows=%d cols=%d\n",
               label, idx, a->st, a->code, a->tag, a->rows, a->cols, b->st, b->code, b->tag, b->rows, b->cols);
        if (a->rows > 0 && b->rows > 0 && a->cols > 0 && b->cols > 0) {
            printf("  row0 PG=[%s|%s] HC=[%s|%s]\n", a->cells[0][0], a->cols > 1 ? a->cells[0][1] : "-",
                   b->cells[0][0], b->cols > 1 ? b->cells[0][1] : "-");
        }
    }
    return ok;
}

static void finish_trace_cmp(const char *label, Trace *tp, Trace *th, Notices *np, Notices *nh, int compare_notices) {
    int ok = 1;
    if (tp->n != th->n) {
        printf("DIFF %s result-count PG=%d HC=%d\n", label, tp->n, th->n);
        ok = 0;
    }
    int n = tp->n < th->n ? tp->n : th->n;
    for (int i = 0; i < n; i++) {
        if (!item_eq(&tp->items[i], &th->items[i], label, i, 1, 1, 1)) ok = 0;
    }
    if (tp->txn_after != th->txn_after) {
        printf("DIFF %s txn_status PG=%d HC=%d\n", label, tp->txn_after, th->txn_after);
        ok = 0;
    }
    if (compare_notices) {
        if (np->n != nh->n) {
            printf("DIFF %s notice-count PG=%d HC=%d\n", label, np->n, nh->n);
            ok = 0;
        } else {
            for (int i = 0; i < np->n; i++) {
                if (strcmp(np->codes[i], nh->codes[i]) != 0 || strcmp(np->msgs[i], nh->msgs[i]) != 0) {
                    printf("DIFF %s notice[%d] PG=(%s '%s') HC=(%s '%s')\n", label, i, np->codes[i], np->msgs[i], nh->codes[i], nh->msgs[i]);
                    ok = 0;
                }
            }
        }
    }
    strict_cases++;
    if (!ok) failures++;
    else printf("MATCH %-34s (%d results, txn=%d, notices=%d)\n", label, tp->n, tp->txn_after, np->n);
}

static void trace_from_sync_results(Trace *t, PGresult **arr, int n, PGconn *c) {
    t->n = 0;
    for (int i = 0; i < n && i < MAX_ITEMS; i++) fill_item(&t->items[t->n++], arr[i], 1);
    t->txn_after = (int)PQtransactionStatus(c);
}

static void run_simple_cmp(const char *label, PGconn *pg, PGconn *hc, const char *sql, Notices *np, Notices *nh) {
    np->n = 0; nh->n = 0;
    PGresult *rp[64], *rh[64];
    int npg = 0, nhc = 0;
    PQsendQuery(pg, sql);
    PGresult *r;
    while ((r = PQgetResult(pg)) != NULL && npg < 64) rp[npg++] = r;
    PQsendQuery(hc, sql);
    while ((r = PQgetResult(hc)) != NULL && nhc < 64) rh[nhc++] = r;
    Trace *tp = (Trace *)calloc(1, sizeof(Trace));
    Trace *th = (Trace *)calloc(1, sizeof(Trace));
    if (!tp || !th) { fprintf(stderr, "calloc failed\n"); exit(2); }
    trace_from_sync_results(tp, rp, npg, pg);
    trace_from_sync_results(th, rh, nhc, hc);
    finish_trace_cmp(label, tp, th, np, nh, 1);
    for (int i = 0; i < npg; i++) PQclear(rp[i]);
    for (int i = 0; i < nhc; i++) PQclear(rh[i]);
    free(tp); free(th);
}

static void cmp_single_results(const char *label, PGresult *rp, PGresult *rh, PGconn *pg, PGconn *hc, Notices *np, Notices *nh) {
    Trace *tp = (Trace *)calloc(1, sizeof(Trace));
    Trace *th = (Trace *)calloc(1, sizeof(Trace));
    if (!tp || !th) { fprintf(stderr, "calloc failed\n"); exit(2); }
    PGresult *arrp[1] = {rp}, *arrh[1] = {rh};
    trace_from_sync_results(tp, arrp, 1, pg);
    trace_from_sync_results(th, arrh, 1, hc);
    finish_trace_cmp(label, tp, th, np, nh, 1);
    PQclear(rp); PQclear(rh);
    free(tp); free(th);
}

static void run_param_cmp(const char *label, PGconn *pg, PGconn *hc, const char *sql,
                          int nparams, const unsigned int *oids, const char *const *vals,
                          const int *plens, const int *pformats, int rfmt, Notices *np, Notices *nh) {
    np->n = 0; nh->n = 0;
    PGresult *rp = PQexecParams(pg, sql, nparams, oids, vals, plens, pformats, rfmt);
    PGresult *rh = PQexecParams(hc, sql, nparams, oids, vals, plens, pformats, rfmt);
    cmp_single_results(label, rp, rh, pg, hc, np, nh);
}

static void run_describe_prepared_cmp(const char *label, PGconn *pg, PGconn *hc, const char *stmt, Notices *np, Notices *nh) {
    np->n = 0; nh->n = 0;
    cmp_single_results(label, PQdescribePrepared(pg, stmt), PQdescribePrepared(hc, stmt), pg, hc, np, nh);
}

static void run_prepare_cmp(const char *label, PGconn *pg, PGconn *hc, const char *name, const char *sql,
                            int nparams, const unsigned int *oids, Notices *np, Notices *nh) {
    np->n = 0; nh->n = 0;
    cmp_single_results(label, PQprepare(pg, name, sql, nparams, oids), PQprepare(hc, name, sql, nparams, oids), pg, hc, np, nh);
}

static void run_exec_prepared_cmp(const char *label, PGconn *pg, PGconn *hc, const char *stmt,
                                  int nparams, const char *const *vals, int rfmt, Notices *np, Notices *nh) {
    np->n = 0; nh->n = 0;
    cmp_single_results(label, PQexecPrepared(pg, stmt, nparams, vals, NULL, NULL, rfmt), PQexecPrepared(hc, stmt, nparams, vals, NULL, NULL, rfmt), pg, hc, np, nh);
}

static void run_pipeline_with_syncs_cmp(const char *label, PGconn *pg, PGconn *hc,
                                        const char *const *batch1, int n1, const char *const *batch2, int n2, int expected_syncs,
                                        Notices *np, Notices *nh) {
    np->n = 0; nh->n = 0;
    PGconn *cs[2] = {pg, hc};
    Trace *t0 = (Trace *)calloc(1, sizeof(Trace));
    Trace *t1 = (Trace *)calloc(1, sizeof(Trace));
    if (!t0 || !t1) { fprintf(stderr, "calloc failed\n"); exit(2); }
    Trace *traces[2] = {t0, t1};
    for (int k = 0; k < 2; k++) {
        PGconn *c = cs[k];
        PQenterPipelineMode(c);
        for (int i = 0; i < n1; i++) PQsendQueryParams(c, batch1[i], 0, NULL, NULL, NULL, NULL, 0);
        PQpipelineSync(c);
        for (int i = 0; i < n2; i++) PQsendQueryParams(c, batch2[i], 0, NULL, NULL, NULL, NULL, 0);
        PQpipelineSync(c);
        PQsetnonblocking(c, 1);
        int syncs = 0, rounds = 0;
        while (syncs < expected_syncs && rounds < 2000) {
            if (!PQconsumeInput(c)) break;
            PGresult *r = PQgetResult(c);
            if (r == NULL) {
                PQflush(c);
                struct pollfd pfd = { PQsocket(c), POLLIN, 0 };
                poll(&pfd, 1, 50);
                rounds++;
                continue;
            }
            rounds = 0;
            if (traces[k]->n < MAX_ITEMS) fill_item(&traces[k]->items[traces[k]->n++], r, 1);
            if (PQresultStatus(r) == PGRES_PIPELINE_SYNC) syncs++;
            PQclear(r);
        }
        PQsetnonblocking(c, 0);
        PQexitPipelineMode(c);
        traces[k]->txn_after = (int)PQtransactionStatus(c);
    }
    Trace *tp = traces[0], *th = traces[1];
    int ok = (tp->n == th->n && tp->txn_after == th->txn_after);
    if (tp->n == th->n) {
        for (int i = 0; i < tp->n; i++) if (!item_eq(&tp->items[i], &th->items[i], label, i, 1, 1, 1)) ok = 0;
    } else {
        printf("DIFF %s pipeline count PG=%d HC=%d\n", label, tp->n, th->n);
    }
    strict_cases++;
    if (!ok) {
        failures++;
        printf("DIFF pipeline %s summary PG txn=%d n=%d HC txn=%d n=%d\n", label, tp->txn_after, tp->n, th->txn_after, th->n);
    } else {
        printf("MATCH %-34s (%d pipeline items, txn=%d)\n", label, tp->n, tp->txn_after);
    }
    free(t0); free(t1);
}

static void run_chunk_mode_cmp(const char *label, PGconn *pg, PGconn *hc, const char *sql, int mode, int chunk,
                               Notices *np, Notices *nh) {
    np->n = 0; nh->n = 0;
    PGconn *cs[2] = {pg, hc};
    Trace *t0 = (Trace *)calloc(1, sizeof(Trace));
    Trace *t1 = (Trace *)calloc(1, sizeof(Trace));
    if (!t0 || !t1) { fprintf(stderr, "calloc failed\n"); exit(2); }
    Trace *ts[2] = {t0, t1};
    int flags[2][2];
    for (int k = 0; k < 2; k++) {
        PGconn *c = cs[k];
        int sent = (mode == 2)
            ? PQsendQueryParams(c, sql, 0, NULL, NULL, NULL, NULL, 0)
            : PQsendQuery(c, sql);
        int mret = (mode == 0) ? PQsetSingleRowMode(c) : PQsetChunkedRowsMode(c, chunk);
        flags[k][0] = sent; flags[k][1] = mret;
        PGresult *r;
        while ((r = PQgetResult(c)) != NULL && ts[k]->n < MAX_ITEMS) {
            fill_item(&ts[k]->items[ts[k]->n++], r, 1);
            PQclear(r);
        }
        ts[k]->txn_after = (int)PQtransactionStatus(c);
    }
    Trace *tp = ts[0], *th = ts[1];
    int ok = (flags[0][0] == flags[1][0] && flags[0][1] == flags[1][1] && flags[0][0] == 1 && flags[0][1] == 1);
    if (tp->n != th->n || tp->txn_after != th->txn_after) ok = 0;
    int m = tp->n < th->n ? tp->n : th->n;
    for (int i = 0; i < m; i++) if (!item_eq(&tp->items[i], &th->items[i], label, i, 1, 0, 1)) ok = 0;
    strict_cases++;
    if (!ok) {
        failures++;
        printf("DIFF chunk %s flags PG=(%d,%d) HC=(%d,%d) n PG=%d HC=%d txn PG=%d HC=%d\n",
               label, flags[0][0], flags[0][1], flags[1][0], flags[1][1], tp->n, th->n, tp->txn_after, th->txn_after);
    } else {
        printf("MATCH %-34s (%d chunk/single results, txn=%d)\n", label, tp->n, tp->txn_after);
    }
    free(t0); free(t1);
}

typedef struct { PGconn *conn; const char *sql; int status; char code[8]; } SlowQ;
static void *slow_thread(void *p) {
    SlowQ *s = (SlowQ *)p;
    PGresult *r = PQexec(s->conn, s->sql);
    s->status = (int)PQresultStatus(r);
    snprintf(s->code, sizeof(s->code), "%s", PQresultErrorField(r, PG_DIAG_SQLSTATE) ? PQresultErrorField(r, PG_DIAG_SQLSTATE) : "");
    PQclear(r);
    return NULL;
}

static void cancel_compare(const char *label, PGconn *pg, PGconn *hc, const char *pg_sql, const char *hc_sql, int explicit_tx) {
    PGconn *cs[2] = {pg, hc};
    const char *sqls[2] = {pg_sql, hc_sql};
    int all_ok = 1;
    int statuses[2] = {0, 0}, codes_ok[2] = {0, 0}, txn_after[2] = {-1, -1}, txn_after_rb[2] = {-1, -1};
    for (int k = 0; k < 2; k++) {
        if (explicit_tx) {
            PGresult *b = PQexec(cs[k], "BEGIN");
            if (PQresultStatus(b) != PGRES_COMMAND_OK) all_ok = 0;
            PQclear(b);
        }
        SlowQ sq = {cs[k], sqls[k], 0, ""};
        pthread_t th;
        pthread_create(&th, NULL, slow_thread, &sq);
        usleep(80 * 1000); /* 80 ms so slow query is executing on both */
        PGcancel *cn = PQgetCancel(cs[k]);
        char eb[256];
        int crc = cn ? PQcancel(cn, eb, (int)sizeof(eb)) : 0;
        if (cn) PQfreeCancel(cn);
        pthread_join(th, NULL);
        if (crc != 1) all_ok = 0;
        statuses[k] = sq.status;
        codes_ok[k] = (strcmp(sq.code, "57014") == 0);
        txn_after[k] = (int)PQtransactionStatus(cs[k]);
        if (explicit_tx) {
            PGresult *rb = PQexec(cs[k], "ROLLBACK");
            if (PQresultStatus(rb) != PGRES_COMMAND_OK) all_ok = 0;
            PQclear(rb);
            txn_after_rb[k] = (int)PQtransactionStatus(cs[k]);
        }
        /* post-cancel connection usability */
        PGresult *chk = PQexec(cs[k], "SELECT COUNT(*) FROM p_items");
        if (PQresultStatus(chk) != PGRES_TUPLES_OK) all_ok = 0;
        PQclear(chk);
    }
    int ok = all_ok;
    for (int k = 0; k < 2; k++) {
        if (statuses[k] != PGRES_FATAL_ERROR || !codes_ok[k]) ok = 0;
        if (explicit_tx) {
            if (txn_after[k] != PQTRANS_INERROR || txn_after_rb[k] != PQTRANS_IDLE) ok = 0;
        } else {
            if (txn_after[k] != PQTRANS_IDLE) ok = 0;
        }
    }
    strict_cases++;
    printf("CANCEL %-31s %s | PG st=%d code_ok=%d txn=%d | HC st=%d code_ok=%d txn=%d (%s)\n",
           label, ok ? "MATCH" : "DIFF", statuses[0], codes_ok[0], txn_after[0], statuses[1], codes_ok[1], txn_after[1],
           explicit_tx ? "explicit tx + rollback" : "autocommit");
    if (!ok) failures++;
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
    if (argc != 3) { fprintf(stderr, "usage: libpq_pg18_diff <pg_port> <hc_port>\n"); return 2; }
    const char *pw = getenv("HC_PG_DIFF_PW");
    if (!pw || strlen(pw) < 16) { fprintf(stderr, "missing HC_PG_DIFF_PW env\n"); return 2; }
    char pg_ci[512], hc_ci[512];
    snprintf(pg_ci, sizeof(pg_ci), "host=127.0.0.1 port=%s user=hc_n07_ref dbname=hc_n07_ref password=%s sslmode=prefer connect_timeout=10", argv[1], pw);
    snprintf(hc_ci, sizeof(hc_ci), "host=127.0.0.1 port=%s user=hc_n07_ref dbname=hc_n07_ref password=%s sslmode=prefer connect_timeout=10", argv[2], pw);

    PGconn *pg = PQconnectdb(pg_ci);
    PGconn *hc = PQconnectdb(hc_ci);
    Notices np = {0}, nh = {0};
    if (PQstatus(pg) != CONNECTION_OK || PQstatus(hc) != CONNECTION_OK) {
        fprintf(stderr, "connect failed PG=%s HC=%s\n", PQerrorMessage(pg), PQerrorMessage(hc));
        return 1;
    }
    PQsetNoticeReceiver(pg, notice_rx, &np);
    PQsetNoticeReceiver(hc, notice_rx, &nh);

    /* Identity checks (explicitly different, asserted not assumed). */
    int id_ok = PQprotocolVersion(pg) == 3 && PQprotocolVersion(hc) == 3 &&
        PQparameterStatus(hc, "hemocortex_engine") && strcmp(PQparameterStatus(hc, "hemocortex_engine"), "hemocortex") == 0 &&
        PQparameterStatus(hc, "hemocortex_version") && strlen(PQparameterStatus(hc, "hemocortex_version")) > 0 &&
        PQparameterStatus(pg, "hemocortex_engine") == NULL &&
        PQserverVersion(pg) >= 180000 && PQserverVersion(pg) < 190000 && PQserverVersion(hc) == 160000;
    printf("IDENTITY server_version_label PG=%d HC=%d hemocortex_version=%s -> %s\n",
           PQserverVersion(pg), PQserverVersion(hc), PQparameterStatus(hc, "hemocortex_version"), id_ok ? "OK" : "BAD");
    if (!id_ok) failures++;

    /* DDL identical SQL on both stores. */
    run_simple_cmp("ddl items", pg, hc, "CREATE TABLE d_items (id BIGINT PRIMARY KEY, flag BOOLEAN, score FLOAT8, name TEXT, data BYTEA)", &np, &nh);
    run_simple_cmp("ddl p_items", pg, hc, "CREATE TABLE p_items (id BIGINT PRIMARY KEY, v TEXT)", &np, &nh);
    run_simple_cmp("seed p_items", pg, hc, "INSERT INTO p_items VALUES (1, 'one'), (2, 'two'), (3, 'three'), (4, 'four'), (5, 'five')", &np, &nh);

    /* Empty result OIDs and formats (text and binary). */
    run_param_cmp("empty select OIDs text", pg, hc, "SELECT id, flag, score, name, data FROM d_items", 0, NULL, NULL, NULL, NULL, 0, &np, &nh);
    run_param_cmp("empty select OIDs binary", pg, hc, "SELECT id, flag, score, name, data FROM d_items", 0, NULL, NULL, NULL, NULL, 1, &np, &nh);

    /* Binary parameter insert matching text insert. */
    unsigned char b_id[8] = {0,0,0,0,0,0,0,11};
    double dv = 1.25; unsigned long long bits; memcpy(&bits, &dv, 8);
    unsigned char b_f8[8];
    for (int i = 0; i < 8; i++) b_f8[i] = (unsigned char)(bits >> (56 - 8*i));
    unsigned char b_bool[1] = {1};
    unsigned char b_ba[3] = {0x00, 0x10, 0xff};
    const char *bvals[5] = {(char*)b_id, (char*)b_bool, (char*)b_f8, "alpha", (char*)b_ba};
    int bfmts[5] = {1,1,1,0,1}, blens[5] = {8,1,8,5,3};
    unsigned int boids[5] = {20,16,701,25,17};
    run_param_cmp("binary params insert row 11", pg, hc, "INSERT INTO d_items VALUES ($1, $2, $3, $4, $5)", 5, boids, bvals, blens, bfmts, 0, &np, &nh);

    /* OID 0 inferred text params including bytea hex. */
    run_param_cmp("oid0 inferred params row 22", pg, hc, "INSERT INTO d_items (id, name, flag, score, data) VALUES ($1, $2, $3, $4, $5)",
                  5, NULL, (const char *const[]){"22", "beta", "false", "2.5", "\\x0020aa"}, NULL, NULL, 0, &np, &nh);

    run_param_cmp("select rows text", pg, hc, "SELECT id, flag, score, name, data FROM d_items ORDER BY id", 0, NULL, NULL, NULL, NULL, 0, &np, &nh);
    run_param_cmp("select rows binary", pg, hc, "SELECT id, flag, score, name, data FROM d_items ORDER BY id", 0, NULL, NULL, NULL, NULL, 1, &np, &nh);

    /* Describe Prepared: explicit OID and inferred OID 0 ParameterDescription. */
    unsigned int oid23[1] = {23};
    run_prepare_cmp("PQprepare explicit int4 OID", pg, hc, "st_int4", "SELECT id FROM d_items WHERE id = $1", 1, oid23, &np, &nh);
    run_describe_prepared_cmp("describe explicit int4 OID", pg, hc, "st_int4", &np, &nh);
    unsigned int oid0[1] = {0};
    run_prepare_cmp("PQprepare oid0 WHERE id=$1", pg, hc, "st_oid0", "SELECT id, name FROM d_items WHERE id = $1", 1, oid0, &np, &nh);
    run_describe_prepared_cmp("describe oid0 inferred OIDs", pg, hc, "st_oid0", &np, &nh);
    run_exec_prepared_cmp("exec_prepared oid0 text '11'", pg, hc, "st_oid0", 1, (const char *const[]){"11"}, 0, &np, &nh);
    run_exec_prepared_cmp("exec_prepared oid0 binary rfmt", pg, hc, "st_oid0", 1, (const char *const[]){"22"}, 1, &np, &nh);

    /* Multi-statement scripts and atomic implicit rollback on failure. */
    run_simple_cmp("multi-statement inserts", pg, hc, "INSERT INTO p_items VALUES (10, 'ten'); INSERT INTO p_items VALUES (11, 'eleven'); SELECT id FROM p_items WHERE id >= 10 ORDER BY id", &np, &nh);
    run_simple_cmp("multi-statement atomic failure", pg, hc, "INSERT INTO p_items VALUES (30, 'rolled'); INSERT INTO p_items VALUES (1, 'dup'); INSERT INTO p_items VALUES (31, 'skipped')", &np, &nh);
    run_simple_cmp("rows after atomic failure", pg, hc, "SELECT id FROM p_items ORDER BY id", &np, &nh);

    /* Explicit tx, savepoints, failed COMMIT -> ROLLBACK, idle/nested notices. */
    run_simple_cmp("tx BEGIN", pg, hc, "BEGIN", &np, &nh);
    run_simple_cmp("tx duplicate 23505", pg, hc, "INSERT INTO p_items VALUES (1, 'dup')", &np, &nh);
    run_simple_cmp("tx aborted 25P02", pg, hc, "SELECT 1", &np, &nh);
    run_simple_cmp("tx COMMIT on failed -> ROLLBACK", pg, hc, "COMMIT", &np, &nh);
    run_simple_cmp("tx idle after rollback", pg, hc, "SELECT COUNT(*) FROM p_items", &np, &nh);

    run_simple_cmp("savepoint BEGIN", pg, hc, "BEGIN", &np, &nh);
    run_simple_cmp("SAVEPOINT sp1", pg, hc, "SAVEPOINT sp1", &np, &nh);
    run_simple_cmp("insert in sp ok", pg, hc, "INSERT INTO p_items VALUES (40, 'in_sp')", &np, &nh);
    run_simple_cmp("fail in sp 23505", pg, hc, "INSERT INTO p_items VALUES (2, 'dup2')", &np, &nh);
    run_simple_cmp("ROLLBACK TO sp1", pg, hc, "ROLLBACK TO SAVEPOINT sp1", &np, &nh);
    run_simple_cmp("insert after rb-to", pg, hc, "INSERT INTO p_items VALUES (41, 'after_sp')", &np, &nh);
    run_simple_cmp("RELEASE sp1", pg, hc, "RELEASE SAVEPOINT sp1", &np, &nh);
    run_simple_cmp("savepoint COMMIT", pg, hc, "COMMIT", &np, &nh);
    run_simple_cmp("savepoint final rows", pg, hc, "SELECT id FROM p_items ORDER BY id", &np, &nh);

    run_simple_cmp("idle COMMIT notice", pg, hc, "COMMIT", &np, &nh);
    run_simple_cmp("idle ROLLBACK notice 1", pg, hc, "ROLLBACK", &np, &nh);
    run_simple_cmp("idle ROLLBACK notice 2", pg, hc, "ROLLBACK", &np, &nh);
    run_simple_cmp("nested BEGIN outer", pg, hc, "BEGIN", &np, &nh);
    run_simple_cmp("nested BEGIN inner warning", pg, hc, "BEGIN", &np, &nh);
    run_simple_cmp("nested BEGIN COMMIT", pg, hc, "COMMIT", &np, &nh);

    run_param_cmp("extended idle ROLLBACK notice", pg, hc, "ROLLBACK", 0, NULL, NULL, NULL, NULL, 0, &np, &nh);
    run_param_cmp("extended idle COMMIT notice", pg, hc, "COMMIT", 0, NULL, NULL, NULL, NULL, 0, &np, &nh);
    run_param_cmp("ROLLBACK TO outside tx 25P01", pg, hc, "ROLLBACK TO SAVEPOINT sp_missing", 0, NULL, NULL, NULL, NULL, 0, &np, &nh);

    /* Extended protocol recovery from failed transaction (Parse/Bind/Execute of ROLLBACK, COMMIT, ROLLBACK TO). */
    run_simple_cmp("ext rec setup BEGIN 1", pg, hc, "BEGIN", &np, &nh);
    run_simple_cmp("ext rec fail insert 1", pg, hc, "INSERT INTO p_items VALUES (1, 'dup_ext1')", &np, &nh);
    run_param_cmp("ext SELECT still 25P02", pg, hc, "SELECT 1", 0, NULL, NULL, NULL, NULL, 0, &np, &nh);
    run_param_cmp("ext ROLLBACK recovers failed tx", pg, hc, "ROLLBACK", 0, NULL, NULL, NULL, NULL, 0, &np, &nh);

    run_simple_cmp("ext rec setup BEGIN 2", pg, hc, "BEGIN", &np, &nh);
    run_simple_cmp("ext rec fail insert 2", pg, hc, "INSERT INTO p_items VALUES (1, 'dup_ext2')", &np, &nh);
    run_param_cmp("ext COMMIT on failed rolls back", pg, hc, "COMMIT", 0, NULL, NULL, NULL, NULL, 0, &np, &nh);

    run_simple_cmp("ext rec setup BEGIN 3", pg, hc, "BEGIN", &np, &nh);
    run_simple_cmp("SAVEPOINT s_rec", pg, hc, "SAVEPOINT s_rec", &np, &nh);
    run_simple_cmp("ext rec fail insert 3", pg, hc, "INSERT INTO p_items VALUES (1, 'dup_ext3')", &np, &nh);
    run_param_cmp("ext ROLLBACK TO recovers tx", pg, hc, "ROLLBACK TO SAVEPOINT s_rec", 0, NULL, NULL, NULL, NULL, 0, &np, &nh);
    run_param_cmp("ext insert after rb-to ok", pg, hc, "INSERT INTO p_items VALUES (70, 'ext_recovered')", 0, NULL, NULL, NULL, NULL, 0, &np, &nh);
    run_param_cmp("ext COMMIT after recovery", pg, hc, "COMMIT", 0, NULL, NULL, NULL, NULL, 0, &np, &nh);
    run_simple_cmp("rows after ext recovery", pg, hc, "SELECT id FROM p_items ORDER BY id", &np, &nh);

    /* Empty, whitespace, comments, semicolons. */
    run_simple_cmp("empty query", pg, hc, "", &np, &nh);
    run_simple_cmp("whitespace query", pg, hc, "  \n\t ", &np, &nh);
    run_simple_cmp("line comment query", pg, hc, "-- only comment\n", &np, &nh);
    run_simple_cmp("block comment query", pg, hc, "/* block */", &np, &nh);
    run_simple_cmp("semicolon only", pg, hc, ";", &np, &nh);
    run_simple_cmp("two semicolons", pg, hc, ";;", &np, &nh);

    /* libpq pipeline mode: clean implicit pipeline and failed implicit pipeline. */
    run_pipeline_with_syncs_cmp("pipeline clean implicit",
                                pg, hc,
                                (const char *const[]){"INSERT INTO p_items VALUES (50, 'p50')", "INSERT INTO p_items VALUES (51, 'p51')"}, 2,
                                (const char *const[]){"SELECT id FROM p_items WHERE id >= 50 ORDER BY id"}, 1, 2, &np, &nh);
    run_pipeline_with_syncs_cmp("pipeline failed implicit aborted",
                                pg, hc,
                                (const char *const[]){"INSERT INTO p_items VALUES (60, 'p60_rollback')", "INSERT INTO p_items VALUES (1, 'dup')", "INSERT INTO p_items VALUES (61, 'p61_skip')"}, 3,
                                (const char *const[]){"SELECT id FROM p_items WHERE id >= 60 ORDER BY id"}, 1, 2, &np, &nh);
    run_simple_cmp("rows after failed pipeline", pg, hc, "SELECT id FROM p_items ORDER BY id", &np, &nh);

    /* Single-row and chunked retrieval (simple and extended). */
    run_chunk_mode_cmp("single-row simple", pg, hc, "SELECT id FROM p_items ORDER BY id", 0, 0, &np, &nh);
    run_chunk_mode_cmp("chunk-2 simple", pg, hc, "SELECT id FROM p_items ORDER BY id", 1, 2, &np, &nh);
    run_chunk_mode_cmp("chunk-3 extended", pg, hc, "SELECT id FROM p_items ORDER BY id", 2, 3, &np, &nh);

    /* Idle cancels on both servers: subsequent queries unaffected. */
    np.n = 0; nh.n = 0;
    for (int k = 0; k < 2; k++) {
        PGconn *c = k == 0 ? pg : hc;
        for (int j = 0; j < 2; j++) {
            PGcancel *cn = PQgetCancel(c);
            char eb[128];
            if (cn) { PQcancel(cn, eb, (int)sizeof(eb)); PQfreeCancel(cn); }
        }
    }
    run_param_cmp("after idle PQcancel param select", pg, hc, "SELECT id FROM p_items ORDER BY id", 0, NULL, NULL, NULL, NULL, 0, &np, &nh);
    run_simple_cmp("after idle PQcancel simple select", pg, hc, "SELECT COUNT(*) FROM p_items", &np, &nh);

    /* Seed slow-read table with identical SQL on both. */
    run_simple_cmp("ddl slow table", pg, hc, "CREATE TABLE d_big (id BIGINT PRIMARY KEY, v TEXT)", &np, &nh);
    size_t cap = 200000; char *ins = malloc(cap);
    strcpy(ins, "INSERT INTO d_big VALUES ");
    size_t pos = strlen(ins);
    for (int i = 1; i <= 1600; i++) pos += snprintf(ins + pos, cap - pos, "%s(%d,'abcdefghij')", i > 1 ? "," : "", i);
    run_simple_cmp("seed slow table", pg, hc, ins, &np, &nh);
    free(ins);

    /* Active cancel (autocommit and inside explicit tx) on both PG 18 and HC. */
    cancel_compare("active cancel autocommit", pg, hc,
                   "SELECT pg_sleep(5)",
                   "SELECT COUNT(*) FROM d_big a JOIN d_big b ON length(a.v) > 1000000", 0);
    cancel_compare("active cancel inside BEGIN", pg, hc,
                   "SELECT pg_sleep(5)",
                   "SELECT COUNT(*) FROM d_big a JOIN d_big b ON length(a.v) > 1000000", 1);

    /* Explicitly asserted expected divergences (verified on each side). */
    divergence_cases++;
    PGresult *pg_isnd = PQexec(pg, "SELECT id FROM d_items WHERE id IS NOT DISTINCT FROM 11");
    PGresult *hc_isnd = PQexec(hc, "SELECT id FROM d_items WHERE id IS NOT DISTINCT FROM 11");
    int div1 = (PQresultStatus(pg_isnd) == PGRES_TUPLES_OK && PQresultStatus(hc_isnd) == PGRES_FATAL_ERROR &&
                PQresultErrorField(hc_isnd, PG_DIAG_SQLSTATE) && strcmp(PQresultErrorField(hc_isnd, PG_DIAG_SQLSTATE), "42601") == 0);
    printf("EXPECTED-DIVERGENCE IS NOT DISTINCT FROM: PG st=%d HC st=%d code=%s -> %s\n",
           PQresultStatus(pg_isnd), PQresultStatus(hc_isnd), PQresultErrorField(hc_isnd, PG_DIAG_SQLSTATE), div1 ? "OK" : "BAD");
    if (!div1) failures++;
    PQclear(pg_isnd); PQclear(hc_isnd);

    divergence_cases++;
    PGresult *pg_cat = PQexec(pg, "SELECT COUNT(*) FROM pg_catalog.pg_class");
    PGresult *hc_cat = PQexec(hc, "SELECT COUNT(*) FROM pg_catalog.pg_class");
    const char *hcc = PQresultErrorField(hc_cat, PG_DIAG_SQLSTATE);
    int div2 = (PQresultStatus(pg_cat) == PGRES_TUPLES_OK && PQresultStatus(hc_cat) == PGRES_FATAL_ERROR &&
                ((hcc && (strcmp(hcc, "42703") == 0 || strcmp(hcc, "42601") == 0 || strcmp(hcc, "0A000") == 0))));
    printf("EXPECTED-DIVERGENCE pg_catalog.pg_class: PG st=%d HC st=%d code=%s -> %s\n",
           PQresultStatus(pg_cat), PQresultStatus(hc_cat), hcc ? hcc : "-", div2 ? "OK" : "BAD");
    if (!div2) failures++;
    PQclear(pg_cat); PQclear(hc_cat);

    divergence_cases++;
    PQclear(PQexec(pg, "CREATE TABLE d_int4 (id INTEGER PRIMARY KEY)"));
    PQclear(PQexec(hc, "CREATE TABLE d_int4 (id INTEGER PRIMARY KEY)"));
    PGresult *pg_i4 = PQexec(pg, "SELECT id FROM d_int4");
    PGresult *hc_i4 = PQexec(hc, "SELECT id FROM d_int4");
    int div3 = (PQftype(pg_i4, 0) == 23 && PQftype(hc_i4, 0) == 20);
    printf("EXPECTED-DIVERGENCE INTEGER result OID: PG=%u (int4) HC=%u (int8) -> %s\n", PQftype(pg_i4, 0), PQftype(hc_i4, 0), div3 ? "OK" : "BAD");
    if (!div3) failures++;
    PQclear(pg_i4); PQclear(hc_i4);

    divergence_cases++;
    PGresult *pg_red = PQexec(pg, "INSERT INTO d_items (id, name) VALUES (11, 'CANARY_DIFF_SECRET_55')");
    PGresult *hc_red = PQexec(hc, "INSERT INTO d_items (id, name) VALUES (11, 'CANARY_DIFF_SECRET_55')");
    const char *pgd = PQresultErrorField(pg_red, PG_DIAG_MESSAGE_DETAIL);
    const char *hcd = PQresultErrorField(hc_red, PG_DIAG_MESSAGE_DETAIL);
    const char *hcm = PQresultErrorField(hc_red, PG_DIAG_MESSAGE_PRIMARY);
    const char *hch = PQresultErrorField(hc_red, PG_DIAG_MESSAGE_HINT);
    int div4 = (strcmp(PQresultErrorField(pg_red, PG_DIAG_SQLSTATE), "23505") == 0 &&
                strcmp(PQresultErrorField(hc_red, PG_DIAG_SQLSTATE), "23505") == 0 &&
                pgd && strstr(pgd, "11") != NULL && /* real PG includes value detail */
                (!hcd || strlen(hcd) == 0) &&
                hcm && strstr(hcm, "CANARY_DIFF_SECRET_55") == NULL && strstr(hcm, "11") == NULL &&
                (!hch || strstr(hch, "CANARY_DIFF_SECRET_55") == NULL));
    printf("EXPECTED-DIVERGENCE error detail redaction: PG detail present=%d HC redacted code 23505 -> %s\n",
           pgd != NULL, div4 ? "OK" : "BAD");
    if (!div4) failures++;
    PQclear(pg_red); PQclear(hc_red);

    /* Final clean state on both. */
    PGresult *fe_p = PQexec(pg, "DISCARD ALL");
    PGresult *fe_h = PQexec(hc, "DISCARD ALL");
    int final_ok = (PQresultStatus(fe_p) == PGRES_COMMAND_OK && PQresultStatus(fe_h) == PGRES_COMMAND_OK &&
                    PQtransactionStatus(pg) == PQTRANS_IDLE && PQtransactionStatus(hc) == PQTRANS_IDLE);
    PQclear(fe_p); PQclear(fe_h);
    if (!final_ok) { printf("DIFF final DISCARD/IDLE check\n"); failures++; }

    PQfinish(pg); PQfinish(hc);
    printf("SUMMARY strict_cases=%d expected_divergences=%d failures=%d\n", strict_cases, divergence_cases, failures);
    if (failures > 0) {
        printf("PG18_DIFF_FAILED failures=%d\n", failures);
        return 1;
    }
    printf("PG18_DIFF_OK strict_cases=%d expected_divergences=%d\n", strict_cases, divergence_cases);
    return 0;
}
