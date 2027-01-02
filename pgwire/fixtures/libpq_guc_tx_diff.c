/* N10 differential transactional GUC test vs disposable PostgreSQL 18 over libpq 18.7. */
#define _GNU_SOURCE
#include <libpq-fe.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MAX_ITEMS 64
#define MAX_NOTICES 32

typedef struct { int n; char codes[MAX_NOTICES][8]; char msgs[MAX_NOTICES][160]; } Notices;
typedef struct {
    int st; char code[8]; char tag[64]; int rows; int cols;
    unsigned int oid0; char v0[128];
} Item;
typedef struct {
    int n; Item items[MAX_ITEMS]; int txn_after; char app_param[160]; Notices notices;
} Trace;

static Notices g_np = {0}, g_nh = {0};
static int failures = 0;
static int strict_cases = 0;

static void notice_rx(void *arg, const PGresult *res) {
    Notices *ns = (Notices *)arg;
    if (ns->n >= MAX_NOTICES) return;
    snprintf(ns->codes[ns->n], 8, "%s", PQresultErrorField(res, PG_DIAG_SQLSTATE) ? PQresultErrorField(res, PG_DIAG_SQLSTATE) : "");
    snprintf(ns->msgs[ns->n], 160, "%s", PQresultErrorField(res, PG_DIAG_MESSAGE_PRIMARY) ? PQresultErrorField(res, PG_DIAG_MESSAGE_PRIMARY) : "");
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
        it->oid0 = PQftype(r, 0);
        snprintf(it->v0, sizeof(it->v0), "%s", PQgetisnull(r, 0, 0) ? "<NULL>" : PQgetvalue(r, 0, 0));
    }
}

static void cmp_trace(const char *label, Trace *tp, Trace *th) {
    int ok = 1;
    if (tp->n != th->n || tp->txn_after != th->txn_after || strcmp(tp->app_param, th->app_param) != 0) {
        printf("DIFF %s shape PG(n=%d txn=%d app='%s') HC(n=%d txn=%d app='%s')\n",
               label, tp->n, tp->txn_after, tp->app_param, th->n, th->txn_after, th->app_param);
        ok = 0;
    }
    int m = tp->n < th->n ? tp->n : th->n;
    for (int i = 0; i < m; i++) {
        Item *a = &tp->items[i], *b = &th->items[i];
        if (a->st != b->st || strcmp(a->code, b->code) != 0 || strcmp(a->tag, b->tag) != 0 || a->rows != b->rows || a->cols != b->cols) {
            printf("DIFF %s[%d] PG(st=%d code=%s tag='%s' rows=%d cols=%d) HC(st=%d code=%s tag='%s' rows=%d cols=%d)\n",
                   label, i, a->st, a->code, a->tag, a->rows, a->cols, b->st, b->code, b->tag, b->rows, b->cols);
            ok = 0;
        }
        if (a->cols > 0 && b->cols > 0) {
            if (a->oid0 != b->oid0 || strcmp(a->v0, b->v0) != 0) {
                printf("DIFF %s[%d] val PG(oid=%u '%s') HC(oid=%u '%s')\n", label, i, a->oid0, a->v0, b->oid0, b->v0);
                ok = 0;
            }
        }
    }
    if (tp->notices.n != th->notices.n) {
        printf("DIFF %s notice count PG=%d HC=%d\n", label, tp->notices.n, th->notices.n);
        ok = 0;
    } else {
        for (int i = 0; i < tp->notices.n; i++) {
            if (strcmp(tp->notices.codes[i], th->notices.codes[i]) != 0 || strcmp(tp->notices.msgs[i], th->notices.msgs[i]) != 0) {
                printf("DIFF %s notice[%d] PG=(%s '%s') HC=(%s '%s')\n", label, i,
                       tp->notices.codes[i], tp->notices.msgs[i], th->notices.codes[i], th->notices.msgs[i]);
                ok = 0;
            }
        }
    }
    strict_cases++;
    if (!ok) failures++;
}

static void run_simple(const char *label, PGconn *pg, PGconn *hc, const char *sql) {
    Trace *tp = calloc(1, sizeof(Trace)), *th = calloc(1, sizeof(Trace));
    memset(&g_np, 0, sizeof(g_np)); memset(&g_nh, 0, sizeof(g_nh));
    PQsendQuery(pg, sql);
    PGresult *r;
    while ((r = PQgetResult(pg)) != NULL) { trace_add(tp, r); PQclear(r); }
    PQsendQuery(hc, sql);
    while ((r = PQgetResult(hc)) != NULL) { trace_add(th, r); PQclear(r); }
    tp->txn_after = (int)PQtransactionStatus(pg); th->txn_after = (int)PQtransactionStatus(hc);
    snprintf(tp->app_param, 160, "%s", PQparameterStatus(pg, "application_name") ? PQparameterStatus(pg, "application_name") : "");
    snprintf(th->app_param, 160, "%s", PQparameterStatus(hc, "application_name") ? PQparameterStatus(hc, "application_name") : "");
    tp->notices = g_np; th->notices = g_nh;
    cmp_trace(label, tp, th);
    free(tp); free(th);
}

static void run_param(const char *label, PGconn *pg, PGconn *hc, const char *sql) {
    Trace *tp = calloc(1, sizeof(Trace)), *th = calloc(1, sizeof(Trace));
    memset(&g_np, 0, sizeof(g_np)); memset(&g_nh, 0, sizeof(g_nh));
    PGresult *rp = PQexecParams(pg, sql, 0, NULL, NULL, NULL, NULL, 0);
    PGresult *rh = PQexecParams(hc, sql, 0, NULL, NULL, NULL, NULL, 0);
    trace_add(tp, rp); trace_add(th, rh);
    PQclear(rp); PQclear(rh);
    tp->txn_after = (int)PQtransactionStatus(pg); th->txn_after = (int)PQtransactionStatus(hc);
    snprintf(tp->app_param, 160, "%s", PQparameterStatus(pg, "application_name") ? PQparameterStatus(pg, "application_name") : "");
    snprintf(th->app_param, 160, "%s", PQparameterStatus(hc, "application_name") ? PQparameterStatus(hc, "application_name") : "");
    tp->notices = g_np; th->notices = g_nh;
    cmp_trace(label, tp, th);
    free(tp); free(th);
}

/* Run identical libpq pipeline sequences and compare pipeline result vectors and post-pipeline state. */
static void run_pipeline_guc(const char *label, PGconn *pg, PGconn *hc,
                             const char *s1, const char *s2, const char *s3, int expected_syncs) {
    Trace *tr[2] = { calloc(1, sizeof(Trace)), calloc(1, sizeof(Trace)) };
    PGconn *cs[2] = {pg, hc};
    for (int k = 0; k < 2; k++) {
        PGconn *c = cs[k];
        PQenterPipelineMode(c);
        if (s1) PQsendQueryParams(c, s1, 0, NULL, NULL, NULL, NULL, 0);
        if (s2) PQsendQueryParams(c, s2, 0, NULL, NULL, NULL, NULL, 0);
        if (s3) PQsendQueryParams(c, s3, 0, NULL, NULL, NULL, NULL, 0);
        PQpipelineSync(c);
        // second tiny pipeline batch to get 2 syncs total (uniform drain loop)
        PQsendQueryParams(c, "SELECT id FROM t_g10 WHERE id = 1", 0, NULL, NULL, NULL, NULL, 0);
        PQpipelineSync(c);
        PQsetnonblocking(c, 1);
        int syncs = 0, rounds = 0;
        Trace *t = tr[k];
        while (syncs < expected_syncs && rounds < 2000) {
            if (!PQconsumeInput(c)) break;
            PGresult *r = PQgetResult(c);
            if (!r) {
                PQflush(c);
                struct pollfd pfd = { PQsocket(c), POLLIN, 0 };
                poll(&pfd, 1, 50);
                rounds++;
                continue;
            }
            rounds = 0;
            trace_add(t, r);
            if (PQresultStatus(r) == PGRES_PIPELINE_SYNC) syncs++;
            PQclear(r);
        }
        PQsetnonblocking(c, 0);
        PQexitPipelineMode(c);
        t->txn_after = (int)PQtransactionStatus(c);
        snprintf(t->app_param, 160, "%s", PQparameterStatus(c, "application_name") ? PQparameterStatus(c, "application_name") : "");
        // compare notices after pipeline (leave notices zero since non-warning queries)
        t->notices.n = 0;
    }
    tr[0]->notices.n = 0; tr[1]->notices.n = 0;
    cmp_trace(label, tr[0], tr[1]);
    free(tr[0]); free(tr[1]);
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 3) return 2;
    const char *pw = getenv("HC_PG_DIFF_PW");
    if (!pw || strlen(pw) < 16) return 2;
    char pgc[512], hcc[512];
    snprintf(pgc, sizeof(pgc), "host=127.0.0.1 port=%s user=hc_n10_ref dbname=hc_n10_ref password=%s sslmode=prefer connect_timeout=10", argv[1], pw);
    snprintf(hcc, sizeof(hcc), "host=127.0.0.1 port=%s user=hc_n10_ref dbname=hc_n10_ref password=%s sslmode=prefer connect_timeout=10", argv[2], pw);
    PGconn *pg = PQconnectdb(pgc), *hc = PQconnectdb(hcc);
    if (PQstatus(pg) != CONNECTION_OK || PQstatus(hc) != CONNECTION_OK) {
        fprintf(stderr, "connect failed\n"); return 1;
    }
    PQsetNoticeReceiver(pg, notice_rx, &g_np);
    PQsetNoticeReceiver(hc, notice_rx, &g_nh);

    run_simple("create t_g10", pg, hc, "CREATE TABLE t_g10 (id BIGINT PRIMARY KEY, v TEXT)");
    run_simple("seed t_g10", pg, hc, "INSERT INTO t_g10 VALUES (1, 'seed')");
    run_simple("base app", pg, hc, "SET application_name = 'base_guc'");

    const char *seq1[] = {
        "SHOW application_name", "SHOW default_transaction_read_only", "SHOW idle_in_transaction_session_timeout",
        "BEGIN",
        "SET application_name = 'in_tx_guc'",
        "SET default_transaction_read_only = on",
        "SET idle_in_transaction_session_timeout = 500",
        "SHOW application_name", "SHOW default_transaction_read_only", "SHOW idle_in_transaction_session_timeout",
        "ROLLBACK",
        "SHOW application_name", "SHOW default_transaction_read_only", "SHOW idle_in_transaction_session_timeout",
    };
    for (int i = 0; i < (int)(sizeof(seq1)/sizeof(seq1[0])); i++) run_simple("seq1 guc rollback step", pg, hc, seq1[i]);

    run_simple("begin commit set", pg, hc, "BEGIN; SET application_name = 'commit_guc'; COMMIT");
    run_simple("show committed app", pg, hc, "SHOW application_name");
    run_simple("set local then commit", pg, hc, "BEGIN; SET LOCAL application_name = 'local_guc'; SHOW application_name; COMMIT");
    run_simple("show after set local commit", pg, hc, "SHOW application_name");
    run_simple("set local then plain set commit", pg, hc, "BEGIN; SET LOCAL application_name = 'l1'; SET application_name = 'p2'; COMMIT");
    run_simple("show after l1 p2 commit", pg, hc, "SHOW application_name");
    run_simple("plain set then set local commit", pg, hc, "BEGIN; SET application_name = 'p1'; SET LOCAL application_name = 'l2'; COMMIT");
    run_simple("show after p1 l2 commit", pg, hc, "SHOW application_name");

    run_simple("sp begin", pg, hc, "BEGIN");
    run_simple("savepoint gsp1", pg, hc, "SAVEPOINT gsp1");
    run_simple("set after sp1", pg, hc, "SET application_name = 'sp1_val'; SET LOCAL idle_in_transaction_session_timeout = 250");
    run_simple("savepoint gsp2", pg, hc, "SAVEPOINT gsp2");
    run_simple("set after sp2", pg, hc, "SET application_name = 'sp2_val'; SET idle_in_transaction_session_timeout = 800");
    run_simple("rollback to gsp1", pg, hc, "ROLLBACK TO SAVEPOINT gsp1");
    run_simple("show after rb to gsp1 app", pg, hc, "SHOW application_name");
    run_simple("show after rb to gsp1 timeout", pg, hc, "SHOW idle_in_transaction_session_timeout");
    run_simple("commit after rb to gsp1", pg, hc, "COMMIT");
    run_simple("show committed after sp rollback", pg, hc, "SHOW application_name");

    run_simple("release merge begin", pg, hc, "BEGIN");
    run_simple("savepoint rel_g", pg, hc, "SAVEPOINT rel_g");
    run_simple("set local inside rel_g", pg, hc, "SET LOCAL idle_in_transaction_session_timeout = 400");
    run_simple("release rel_g", pg, hc, "RELEASE SAVEPOINT rel_g");
    run_simple("commit after release local", pg, hc, "COMMIT");
    run_simple("show timeout after release local commit", pg, hc, "SHOW idle_in_transaction_session_timeout");

    // SET LOCAL outside tx and failed-tx SHOW/SET rules
    run_simple("set local outside tx warning", pg, hc, "SET LOCAL application_name = 'outside_local'");
    run_param("extended set local outside tx warning", pg, hc, "SET LOCAL application_name = 'outside_local2'");
    run_simple("show unchanged after set local outside", pg, hc, "SHOW application_name");

    run_simple("fail tx begin", pg, hc, "BEGIN");
    run_simple("fail tx SET before error", pg, hc, "SET application_name = 'fail_guc'");
    run_simple("fail tx duplicate insert", pg, hc, "INSERT INTO t_g10 VALUES (1, 'dup')");
    run_simple("fail tx SET rejected 25P02", pg, hc, "SET application_name = 'blocked_guc'");
    run_simple("fail tx RESET rejected 25P02", pg, hc, "RESET application_name");
    run_simple("fail tx SHOW rejected 25P02 simple", pg, hc, "SHOW default_transaction_read_only");
    run_param("fail tx SHOW rejected 25P02 ext", pg, hc, "SHOW default_transaction_read_only");
    run_param("fail tx SET via ext rejected 25P02", pg, hc, "SET application_name = 'ext_blocked'");
    run_simple("fail tx COMMIT -> ROLLBACK restores GUC", pg, hc, "COMMIT");
    run_simple("show app after failed commit restore", pg, hc, "SHOW application_name");

    // ROLLBACK path after failed tx restores GUCs
    run_simple("begin failed rb", pg, hc, "BEGIN");
    run_simple("set before fail 2", pg, hc, "SET application_name = 'to_be_rolled_back'");
    run_simple("fail dup 2", pg, hc, "INSERT INTO t_g10 VALUES (1, 'dup')");
    run_simple("explicit ROLLBACK restores GUC", pg, hc, "ROLLBACK");
    run_simple("show restored after ROLLBACK", pg, hc, "SHOW application_name");

    // Multi-statement simple script implicit rollback reverts SET
    run_simple("multi script SET rolled back", pg, hc, "SET application_name = 'multi_script_rb'; INSERT INTO t_g10 VALUES (1, 'dup_m');");
    run_simple("show after multi script rb", pg, hc, "SHOW application_name");

    // libpq pipeline mode implicit transaction rollback/commit of SET GUC
    run_pipeline_guc("pipeline clean SET commits", pg, hc,
                     "SET application_name = 'pipe_guc_commit'", "INSERT INTO t_g10 VALUES (10, 'p10')", NULL, 2);
    run_simple("show after clean pipeline SET", pg, hc, "SHOW application_name");
    run_pipeline_guc("pipeline failed SET rolls back", pg, hc,
                     "SET application_name = 'pipe_guc_rb'", "INSERT INTO t_g10 VALUES (1, 'dup_p')", "INSERT INTO t_g10 VALUES (11, 'skip')", 2);
    run_simple("show after failed pipeline SET rollback", pg, hc, "SHOW application_name");
    run_simple("rows t_g10 exact both", pg, hc, "SELECT id FROM t_g10 ORDER BY id");

    PQfinish(pg); PQfinish(hc);
    printf("GUCTX_SUMMARY strict_cases=%d failures=%d\n", strict_cases, failures);
    if (failures > 0) { printf("GUCTX_DIFF_FAILED failures=%d\n", failures); return 1; }
    printf("GUCTX_DIFF_OK strict_cases=%d\n", strict_cases);
    return 0;
}
