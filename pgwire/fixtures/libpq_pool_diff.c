/* N09 differential pool/reuse/lifecycle fixture: compares libpq-observable
 * session, statement, portal/close, DISCARD/DEALLOCATE and transaction behavior
 * between disposable PostgreSQL 18 and hc_pgwire. Fictional data; no secrets printed. */
#define _GNU_SOURCE
#include <libpq-fe.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MAX_ITEMS 32
#define MAX_NOTICES 32

typedef struct {
    int n;
    char codes[MAX_NOTICES][8];
    char msgs[MAX_NOTICES][160];
} Notices;

typedef struct {
    int st;
    char code[8];
    char tag[80];
    int rows;
    int cols;
    char fname0[80];
    unsigned int oid0;
    char v0[128];
} Item;

typedef struct {
    int n;
    Item items[MAX_ITEMS];
    int txn_after;
    char app_after[160];
    Notices notices;
} Trace;

static Notices g_np = {0}, g_nh = {0};
static int failures = 0;
static int strict_cases = 0;

static void notice_rx(void *arg, const PGresult *res) {
    Notices *ns = (Notices *)arg;
    if (ns->n >= MAX_NOTICES) return;
    const char *c = PQresultErrorField(res, PG_DIAG_SQLSTATE);
    const char *m = PQresultErrorField(res, PG_DIAG_MESSAGE_PRIMARY);
    snprintf(ns->codes[ns->n], 8, "%s", c ? c : "");
    snprintf(ns->msgs[ns->n], 160, "%s", m ? m : "");
    ns->n++;
}

static void trace_add(Trace *t, PGresult *r) {
    if (t->n >= MAX_ITEMS) return;
    Item *it = &t->items[t->n++];
    memset(it, 0, sizeof(*it));
    it->st = (int)PQresultStatus(r);
    snprintf(it->code, sizeof(it->code), "%s", PQresultErrorField(r, PG_DIAG_SQLSTATE) ? PQresultErrorField(r, PG_DIAG_SQLSTATE) : "");
    snprintf(it->tag, sizeof(it->tag), "%s", PQcmdStatus(r));
    it->rows = PQntuples(r);
    it->cols = PQnfields(r);
    if (it->cols > 0) {
        snprintf(it->fname0, sizeof(it->fname0), "%s", PQfname(r, 0) ? PQfname(r, 0) : "");
        it->oid0 = PQftype(r, 0);
        if (!PQgetisnull(r, 0, 0)) snprintf(it->v0, sizeof(it->v0), "%s", PQgetvalue(r, 0, 0));
        else snprintf(it->v0, sizeof(it->v0), "<NULL>");
    }
}

static void cmp_trace(const char *label, Trace *tp, Trace *th) {
    int ok = 1;
    if (tp->n != th->n || tp->txn_after != th->txn_after || strcmp(tp->app_after, th->app_after) != 0) {
        printf("DIFF %s shape PG(n=%d txn=%d app='%s') HC(n=%d txn=%d app='%s')\n",
               label, tp->n, tp->txn_after, tp->app_after, th->n, th->txn_after, th->app_after);
        ok = 0;
    }
    int m = tp->n < th->n ? tp->n : th->n;
    for (int i = 0; i < m; i++) {
        Item *a = &tp->items[i], *b = &th->items[i];
        if (a->st != b->st || strcmp(a->code, b->code) != 0 || strcmp(a->tag, b->tag) != 0 ||
            a->rows != b->rows || a->cols != b->cols) {
            printf("DIFF %s[%d] PG(st=%d code=%s tag='%s' rows=%d cols=%d) HC(st=%d code=%s tag='%s' rows=%d cols=%d)\n",
                   label, i, a->st, a->code, a->tag, a->rows, a->cols, b->st, b->code, b->tag, b->rows, b->cols);
            ok = 0;
        }
        if (a->cols > 0 && b->cols > 0) {
            if (strcmp(a->fname0, b->fname0) != 0 || a->oid0 != b->oid0 || strcmp(a->v0, b->v0) != 0) {
                printf("DIFF %s[%d] col0 PG=(%s oid=%u val='%s') HC=(%s oid=%u val='%s')\n",
                       label, i, a->fname0, a->oid0, a->v0, b->fname0, b->oid0, b->v0);
                ok = 0;
            }
        }
    }
    if (tp->notices.n != th->notices.n) {
        printf("DIFF %s notices PG=%d HC=%d\n", label, tp->notices.n, th->notices.n);
        for (int i = 0; i < th->notices.n; i++) printf("  HC notice: %s %s\n", th->notices.codes[i], th->notices.msgs[i]);
        ok = 0;
    } else {
        for (int i = 0; i < tp->notices.n; i++) {
            if (strcmp(tp->notices.codes[i], th->notices.codes[i]) != 0 || strcmp(tp->notices.msgs[i], th->notices.msgs[i]) != 0) {
                printf("DIFF %s notice[%d] PG=(%s %s) HC=(%s %s)\n", label, i,
                       tp->notices.codes[i], tp->notices.msgs[i], th->notices.codes[i], th->notices.msgs[i]);
                ok = 0;
            }
        }
    }
    strict_cases++;
    if (!ok) failures++;
}

static void fill_conn_tail(Trace *t, PGconn *c) {
    t->txn_after = (int)PQtransactionStatus(c);
    const char *app = PQparameterStatus(c, "application_name");
    snprintf(t->app_after, sizeof(t->app_after), "%s", app ? app : "<null>");
}

static void run_simple_cmp(const char *label, PGconn *pg, PGconn *hc, const char *sql) {
    Trace *tp = (Trace *)calloc(1, sizeof(Trace)), *th = (Trace *)calloc(1, sizeof(Trace));
    if (!tp || !th) exit(2);
    memset(&g_np, 0, sizeof(g_np)); memset(&g_nh, 0, sizeof(g_nh));
    PQsendQuery(pg, sql);
    PGresult *r;
    while ((r = PQgetResult(pg)) != NULL) { trace_add(tp, r); PQclear(r); }
    PQsendQuery(hc, sql);
    while ((r = PQgetResult(hc)) != NULL) { trace_add(th, r); PQclear(r); }
    fill_conn_tail(tp, pg); fill_conn_tail(th, hc);
    tp->notices = g_np; th->notices = g_nh;
    cmp_trace(label, tp, th);
    free(tp); free(th);
}

static void run_param_cmp(const char *label, PGconn *pg, PGconn *hc, const char *sql) {
    Trace *tp = (Trace *)calloc(1, sizeof(Trace)), *th = (Trace *)calloc(1, sizeof(Trace));
    if (!tp || !th) exit(2);
    memset(&g_np, 0, sizeof(g_np)); memset(&g_nh, 0, sizeof(g_nh));
    PGresult *rp = PQexecParams(pg, sql, 0, NULL, NULL, NULL, NULL, 0);
    PGresult *rh = PQexecParams(hc, sql, 0, NULL, NULL, NULL, NULL, 0);
    trace_add(tp, rp); trace_add(th, rh);
    PQclear(rp); PQclear(rh);
    fill_conn_tail(tp, pg); fill_conn_tail(th, hc);
    tp->notices = g_np; th->notices = g_nh;
    cmp_trace(label, tp, th);
    free(tp); free(th);
}

static void run_close_prep_cmp(const char *label, PGconn *pg, PGconn *hc, const char *name) {
    Trace *tp = (Trace *)calloc(1, sizeof(Trace)), *th = (Trace *)calloc(1, sizeof(Trace));
    if (!tp || !th) exit(2);
    memset(&g_np, 0, sizeof(g_np)); memset(&g_nh, 0, sizeof(g_nh));
    PGresult *rp = PQclosePrepared(pg, name);
    PGresult *rh = PQclosePrepared(hc, name);
    trace_add(tp, rp); trace_add(th, rh);
    PQclear(rp); PQclear(rh);
    fill_conn_tail(tp, pg); fill_conn_tail(th, hc);
    tp->notices = g_np; th->notices = g_nh;
    cmp_trace(label, tp, th);
    free(tp); free(th);
}

static void run_close_portal_cmp(const char *label, PGconn *pg, PGconn *hc, const char *name) {
    Trace *tp = (Trace *)calloc(1, sizeof(Trace)), *th = (Trace *)calloc(1, sizeof(Trace));
    if (!tp || !th) exit(2);
    memset(&g_np, 0, sizeof(g_np)); memset(&g_nh, 0, sizeof(g_nh));
    PGresult *rp = PQclosePortal(pg, name);
    PGresult *rh = PQclosePortal(hc, name);
    trace_add(tp, rp); trace_add(th, rh);
    PQclear(rp); PQclear(rh);
    fill_conn_tail(tp, pg); fill_conn_tail(th, hc);
    tp->notices = g_np; th->notices = g_nh;
    cmp_trace(label, tp, th);
    free(tp); free(th);
}

static void run_prep_both(const char *name, const char *sql, PGconn *pg, PGconn *hc) {
    PGresult *rp = PQprepare(pg, name, sql, 0, NULL);
    PGresult *rh = PQprepare(hc, name, sql, 0, NULL);
    if (PQresultStatus(rp) != PGRES_COMMAND_OK || PQresultStatus(rh) != PGRES_COMMAND_OK) {
        printf("FAIL setup PQprepare %s PG=%d HC=%d\n", name, PQresultStatus(rp), PQresultStatus(rh));
        failures++;
    }
    PQclear(rp); PQclear(rh);
}

static void run_exec_prepared_cmp(const char *label, PGconn *pg, PGconn *hc, const char *name, const char *val) {
    const char *vals[1] = {val};
    int np = val ? 1 : 0;
    Trace *tp = (Trace *)calloc(1, sizeof(Trace)), *th = (Trace *)calloc(1, sizeof(Trace));
    if (!tp || !th) exit(2);
    memset(&g_np, 0, sizeof(g_np)); memset(&g_nh, 0, sizeof(g_nh));
    PGresult *rp = PQexecPrepared(pg, name, np, vals, NULL, NULL, 0);
    PGresult *rh = PQexecPrepared(hc, name, np, vals, NULL, NULL, 0);
    trace_add(tp, rp); trace_add(th, rh);
    PQclear(rp); PQclear(rh);
    fill_conn_tail(tp, pg); fill_conn_tail(th, hc);
    tp->notices = g_np; th->notices = g_nh;
    cmp_trace(label, tp, th);
    free(tp); free(th);
}

/* Multi-threaded pool stress on each server separately (compare final outcomes). */
typedef struct {
    const char *conninfo;
    int tid;
    int fails;
    int retries;
} WorkerArg;

static int exec_status_code(PGconn *c, const char *sql, char *code_out, size_t csz) {
    PGresult *r = PQexec(c, sql);
    int st = (int)PQresultStatus(r);
    const char *code = PQresultErrorField(r, PG_DIAG_SQLSTATE);
    snprintf(code_out, csz, "%s", code ? code : "");
    PQclear(r);
    return st;
}

static void *pool_worker(void *arg) {
    WorkerArg *wa = (WorkerArg *)arg;
    PGconn *c = PQconnectdb(wa->conninfo);
    if (PQstatus(c) != CONNECTION_OK) { wa->fails++; PQfinish(c); return NULL; }
    char sql[256], code[16];
    for (int i = 0; i < 30; i++) {
        long key = 10000L + (long)wa->tid * 1000L + i;
        int committed = 0;
        for (int attempt = 0; attempt < 150 && !committed; attempt++) {
            int st1 = exec_status_code(c, "BEGIN", code, sizeof(code));
            if (st1 != PGRES_COMMAND_OK) {
                exec_status_code(c, "ROLLBACK", code, sizeof(code));
                usleep(2000);
                continue;
            }
            snprintf(sql, sizeof(sql), "INSERT INTO pool_conc VALUES (%ld, 'k%ld')", key, key);
            int st2 = exec_status_code(c, sql, code, sizeof(code));
            if (st2 == PGRES_COMMAND_OK) {
                int st3 = exec_status_code(c, "COMMIT", code, sizeof(code));
                if (st3 == PGRES_COMMAND_OK && strcmp(code, "") == 0) { committed = 1; break; }
                if (strcmp(code, "40001") == 0 || strcmp(code, "55P03") == 0) {
                    wa->retries++;
                    exec_status_code(c, "ROLLBACK", code, sizeof(code));
                    usleep(2000 * (attempt < 20 ? attempt + 1 : 20));
                    continue;
                }
                wa->fails++;
                break;
            }
            if (strcmp(code, "40001") == 0 || strcmp(code, "55P03") == 0) {
                wa->retries++;
                exec_status_code(c, "ROLLBACK", code, sizeof(code));
                usleep(1500 * (attempt < 20 ? attempt + 1 : 20));
                continue;
            }
            wa->fails++;
            exec_status_code(c, "ROLLBACK", code, sizeof(code));
            break;
        }
        if (!committed) wa->fails++;
    }
    PQfinish(c);
    return NULL;
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 3) { fprintf(stderr, "usage: libpq_pool_diff <pg_port> <hc_port>\n"); return 2; }
    const char *pw = getenv("HC_PG_DIFF_PW");
    if (!pw || strlen(pw) < 16) { fprintf(stderr, "missing HC_PG_DIFF_PW\n"); return 2; }
    char pg_ci[512], hc_ci[512];
    snprintf(pg_ci, sizeof(pg_ci), "host=127.0.0.1 port=%s user=hc_n09_ref dbname=hc_n09_ref password=%s sslmode=prefer connect_timeout=10", argv[1], pw);
    snprintf(hc_ci, sizeof(hc_ci), "host=127.0.0.1 port=%s user=hc_n09_ref dbname=hc_n09_ref password=%s sslmode=prefer connect_timeout=10", argv[2], pw);

    PGconn *pg = PQconnectdb(pg_ci);
    PGconn *hc = PQconnectdb(hc_ci);
    if (PQstatus(pg) != CONNECTION_OK || PQstatus(hc) != CONNECTION_OK) {
        fprintf(stderr, "connect failed PG=%s HC=%s\n", PQerrorMessage(pg), PQerrorMessage(hc));
        return 1;
    }
    PQsetNoticeReceiver(pg, notice_rx, &g_np);
    PQsetNoticeReceiver(hc, notice_rx, &g_nh);

    run_simple_cmp("create pool_items", pg, hc, "CREATE TABLE pool_items (id BIGINT PRIMARY KEY, v TEXT)");
    run_simple_cmp("seed pool_items", pg, hc, "INSERT INTO pool_items VALUES (1, 'seed')");
    run_simple_cmp("create pool_conc", pg, hc, "CREATE TABLE pool_conc (id BIGINT PRIMARY KEY, v TEXT)");

    /* DISCARD ALL fidelity: resets GUCs and drops statements outside tx; SQLSTATE 25001 in tx; 25P02 in failed tx. */
    run_simple_cmp("set nondefault GUCs before DISCARD", pg, hc, "SET application_name = 'pool_tenant'; SET default_transaction_read_only = on; SET idle_in_transaction_session_timeout = 500");
    run_prep_both("pd1", "SELECT id FROM pool_items", pg, hc);
    run_simple_cmp("DISCARD ALL resets GUCs and stmts", pg, hc, "DISCARD ALL");
    run_exec_prepared_cmp("after DISCARD exec pd1 -> 26000", pg, hc, "pd1", NULL);
    run_param_cmp("extended DISCARD ALL tag and state", pg, hc, "DISCARD ALL");
    run_simple_cmp("DISCARD inside BEGIN 25001", pg, hc, "BEGIN; DISCARD ALL");
    run_simple_cmp("rollback after DISCARD-in-tx fail", pg, hc, "ROLLBACK");
    run_simple_cmp("DISCARD inside failed tx 25P02", pg, hc, "BEGIN; INSERT INTO pool_items VALUES (1, 'x'); DISCARD ALL");
    run_simple_cmp("rollback after failed DISCARD", pg, hc, "ROLLBACK");

    /* DEALLOCATE tags and effects on wire prepared statements. */
    run_prep_both("da1", "SELECT 1", pg, hc);
    run_prep_both("da2", "SELECT id FROM pool_items", pg, hc);
    run_simple_cmp("DEALLOCATE da1 named tag", pg, hc, "DEALLOCATE da1");
    run_exec_prepared_cmp("after DEALLOCATE da1 exec -> 26000", pg, hc, "da1", NULL);
    run_exec_prepared_cmp("da2 still alive", pg, hc, "da2", NULL);
    run_simple_cmp("DEALLOCATE ALL tag", pg, hc, "DEALLOCATE ALL");
    run_exec_prepared_cmp("after DEALLOCATE ALL da2 -> 26000", pg, hc, "da2", NULL);
    run_simple_cmp("DEALLOCATE missing 26000", pg, hc, "DEALLOCATE da2");
    run_simple_cmp("DEALLOCATE bare syntax 42601", pg, hc, "DEALLOCATE");
    run_simple_cmp("DEALLOCATE inside tx allowed", pg, hc, "BEGIN; DEALLOCATE ALL");
    run_simple_cmp("DEALLOCATE in tx COMMIT", pg, hc, "COMMIT");

    /* Wire Close idempotency (PQclosePrepared / PQclosePortal) and 26000 on later exec. */
    run_prep_both("cl1", "SELECT 1", pg, hc);
    run_close_prep_cmp("close existing cl1", pg, hc, "cl1");
    run_close_prep_cmp("close already-closed cl1", pg, hc, "cl1");
    run_close_prep_cmp("close never-existed name", pg, hc, "never_existed_stmt");
    run_close_prep_cmp("close empty unnamed stmt", pg, hc, "");
    run_close_prep_cmp("close name 'ALL' literal", pg, hc, "ALL");
    run_close_portal_cmp("close missing named portal", pg, hc, "missing_portal_abc");
    run_close_portal_cmp("close unnamed portal", pg, hc, "");
    run_exec_prepared_cmp("exec cl1 after close -> 26000", pg, hc, "cl1", NULL);
    run_prep_both("cl2", "SELECT 1", pg, hc);
    run_prep_both("cl3", "SELECT 1", pg, hc);
    run_simple_cmp("SQL DEALLOCATE after wire Close", pg, hc, "DEALLOCATE cl2");
    run_close_prep_cmp("Close cl2 already SQL-deallocated", pg, hc, "cl2");
    run_simple_cmp("DEALLOCATE cl3 via SQL after named parse", pg, hc, "DEALLOCATE cl3");
    run_exec_prepared_cmp("cl3 exec after SQL DEALLOCATE -> 26000", pg, hc, "cl3", NULL);

    /* Prepared statement survives COMMIT and ROLLBACK until DEALLOCATE/close. */
    /* re-prepare with param OID */
    {
        unsigned int o[1] = {20};
        PGresult *a = PQprepare(pg, "pool_keep2", "SELECT id FROM pool_items WHERE id = $1", 1, o);
        PGresult *b = PQprepare(hc, "pool_keep2", "SELECT id FROM pool_items WHERE id = $1", 1, o);
        PQclear(a); PQclear(b);
    }
    for (int k = 0; k < 5; k++) {
        run_simple_cmp("keep stmt BEGIN", pg, hc, "BEGIN");
        run_simple_cmp("keep stmt insert tx", pg, hc, "INSERT INTO pool_items VALUES (500, 'tmp_tx')");
        run_simple_cmp("keep stmt commit or rollback", pg, hc, (k % 2 == 0) ? "COMMIT" : "ROLLBACK");
        const char *vals[1] = {"1"};
        PGresult *ep = PQexecPrepared(pg, "pool_keep2", 1, vals, NULL, NULL, 0);
        PGresult *eh = PQexecPrepared(hc, "pool_keep2", 1, vals, NULL, NULL, 0);
        Trace *tp = (Trace *)calloc(1, sizeof(Trace)), *th = (Trace *)calloc(1, sizeof(Trace));
        trace_add(tp, ep); trace_add(th, eh);
        PQclear(ep); PQclear(eh);
        fill_conn_tail(tp, pg); fill_conn_tail(th, hc);
        char lbl[64]; snprintf(lbl, sizeof(lbl), "keep stmt reuse after tx %d", k);
        cmp_trace(lbl, tp, th);
        free(tp); free(th);
    }

    /* 40-cycle tenant reuse with pool DISCARD ALL / RESET ALL release steps. */
    for (int i = 0; i < 40; i++) {
        char b1[128], b2[128], b3[192];
        snprintf(b1, sizeof(b1), "SET application_name = 'tenant_%d'", i);
        snprintf(b2, sizeof(b2), "SET default_transaction_read_only = %s", (i % 2 == 0) ? "off" : "on");
        snprintf(b3, sizeof(b3), "INSERT INTO pool_items VALUES (%d, 'cycle')", 1000 + i);
        run_simple_cmp("pool reuse set app", pg, hc, b1);
        run_simple_cmp("pool reuse set ro default", pg, hc, b2);
        run_simple_cmp("pool reuse BEGIN", pg, hc, "BEGIN");
        if (i % 5 == 3) {
            run_simple_cmp("pool reuse induced duplicate", pg, hc, "INSERT INTO pool_items VALUES (1, 'dup_tenant')");
            run_simple_cmp("pool reuse post-error stmt", pg, hc, "SELECT 1");
        } else {
            run_simple_cmp("pool reuse tenant insert", pg, hc, b3);
        }
        run_simple_cmp("pool reuse end tx", pg, hc, (i % 3 == 0 || i % 5 == 3) ? "ROLLBACK" : "COMMIT");
        run_simple_cmp("pool release reset/discard", pg, hc, (i % 5 == 4) ? "RESET ALL" : "DISCARD ALL");
        run_simple_cmp("pool verify ro GUC clean", pg, hc, "SHOW default_transaction_read_only");
        run_simple_cmp("pool verify timeout GUC clean", pg, hc, "SHOW idle_in_transaction_session_timeout");
        run_param_cmp("pool verify app GUC clean", pg, hc, "SHOW application_name");
    }
    run_simple_cmp("pool reuse final row set identical", pg, hc, "SELECT id FROM pool_items ORDER BY id");

    /* Multi-connection concurrent pool stress (8 conns x 30 committed inserts each). */
    WorkerArg wp[8], wh[8];
    pthread_t tp_[8], th_[8];
    for (int t = 0; t < 8; t++) {
        wp[t] = (WorkerArg){pg_ci, t, 0, 0};
        wh[t] = (WorkerArg){hc_ci, t, 0, 0};
        pthread_create(&tp_[t], NULL, pool_worker, &wp[t]);
        pthread_create(&th_[t], NULL, pool_worker, &wh[t]);
    }
    for (int t = 0; t < 8; t++) { pthread_join(tp_[t], NULL); pthread_join(th_[t], NULL); }
    int wf_pg = 0, wf_hc = 0, r_pg = 0, r_hc = 0;
    for (int t = 0; t < 8; t++) { wf_pg += wp[t].fails; wf_hc += wh[t].fails; r_pg += wp[t].retries; r_hc += wh[t].retries; }
    printf("CONC stress fails PG=%d HC=%d retries PG=%d HC=%d\n", wf_pg, wf_hc, r_pg, r_hc);
    if (wf_pg != 0 || wf_hc != 0) failures++;

    /* Abrupt disconnect mid-transaction on both servers (20 cycles) -> rollback and slot free. */
    int abrupt_ok = 1;
    for (int k = 0; k < 20; k++) {
        PGconn *ap = PQconnectdb(pg_ci);
        PGconn *ah = PQconnectdb(hc_ci);
        if (PQstatus(ap) != CONNECTION_OK || PQstatus(ah) != CONNECTION_OK) { abrupt_ok = 0; }
        else {
            char qbuf[160];
            snprintf(qbuf, sizeof(qbuf), "BEGIN");
            PGresult *r1 = PQexec(ap, qbuf); PQclear(r1);
            r1 = PQexec(ah, qbuf); PQclear(r1);
            snprintf(qbuf, sizeof(qbuf), "INSERT INTO pool_conc VALUES (%d, 'uncommitted_disc')", 90000 + k);
            r1 = PQexec(ap, qbuf); PQclear(r1);
            r1 = PQexec(ah, qbuf); PQclear(r1);
        }
        PQfinish(ap); PQfinish(ah);
        /* Immediately reconnect and check not visible */
        usleep(15 * 1000);
        PGconn *cp = PQconnectdb(pg_ci);
        PGconn *ch = PQconnectdb(hc_ci);
        if (PQstatus(cp) != CONNECTION_OK || PQstatus(ch) != CONNECTION_OK) abrupt_ok = 0;
        else {
            char qb[160];
            snprintf(qb, sizeof(qb), "SELECT COUNT(*) FROM pool_conc WHERE id = %d", 90000 + k);
            PGresult *rp = PQexec(cp, qb);
            PGresult *rh = PQexec(ch, qb);
            if (PQresultStatus(rp) != PGRES_TUPLES_OK || PQresultStatus(rh) != PGRES_TUPLES_OK ||
                strcmp(PQgetvalue(rp, 0, 0), "0") != 0 || strcmp(PQgetvalue(rh, 0, 0), "0") != 0) abrupt_ok = 0;
            PQclear(rp); PQclear(rh);
        }
        PQfinish(cp); PQfinish(ch);
    }
    strict_cases++;
    printf("ABRUPT mid-tx disconnect rollback 20 cycles ok=%d\n", abrupt_ok);
    if (!abrupt_ok) failures++;

    /* Final committed concurrency rows must be identical and equal 240 on both. */
    PGresult *cp_res = PQexec(pg, "SELECT id FROM pool_conc ORDER BY id");
    PGresult *ch_res = PQexec(hc, "SELECT id FROM pool_conc ORDER BY id");
    int conc_eq = (PQresultStatus(cp_res) == PGRES_TUPLES_OK && PQresultStatus(ch_res) == PGRES_TUPLES_OK &&
                   PQntuples(cp_res) == 240 && PQntuples(ch_res) == 240);
    if (conc_eq) {
        for (int i = 0; i < 240; i++) if (strcmp(PQgetvalue(cp_res, i, 0), PQgetvalue(ch_res, i, 0)) != 0) conc_eq = 0;
    }
    printf("CONC final committed key sets equal count 240 -> %s (PG=%d HC=%d)\n", conc_eq ? "OK" : "BAD", PQntuples(cp_res), PQntuples(ch_res));
    if (!conc_eq) failures++;
    PQclear(cp_res); PQclear(ch_res);

    run_simple_cmp("final DISCARD ALL clean both", pg, hc, "DISCARD ALL");
    PQfinish(pg); PQfinish(hc);

    printf("POOL_SUMMARY strict_cases=%d failures=%d\n", strict_cases, failures);
    if (failures > 0) { printf("POOL_DIFF_FAILED failures=%d\n", failures); return 1; }
    printf("POOL_DIFF_OK strict_cases=%d\n", strict_cases);
    return 0;
}
