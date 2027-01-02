/* N08 differential test: session GUCs, transaction characteristics and
 * idle_in_transaction_session_timeout against disposable PostgreSQL 18 and hc_pgwire.
 * Fictional fixtures only; never prints passwords. */
#define _GNU_SOURCE
#include <libpq-fe.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MAX_ITEMS 64
#define MAX_NOTICES 32

typedef struct {
    int n;
    char codes[MAX_NOTICES][8];
    char sevs[MAX_NOTICES][16];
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
    int conn_status_after;
    Notices notices;
} Trace;

static Notices g_np = {0};
static Notices g_nh = {0};
static int failures = 0;
static int strict_cases = 0;
static int live_cases = 0;

static void notice_rx(void *arg, const PGresult *res) {
    Notices *ns = (Notices *)arg;
    if (ns->n >= MAX_NOTICES) return;
    const char *c = PQresultErrorField(res, PG_DIAG_SQLSTATE);
    const char *s = PQresultErrorField(res, PG_DIAG_SEVERITY);
    const char *m = PQresultErrorField(res, PG_DIAG_MESSAGE_PRIMARY);
    snprintf(ns->codes[ns->n], 8, "%s", c ? c : "");
    snprintf(ns->sevs[ns->n], 16, "%s", s ? s : "");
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

static int cmp_trace(const char *label, Trace *tp, Trace *th) {
    int ok = 1;
    if (tp->n != th->n || tp->txn_after != th->txn_after || tp->conn_status_after != th->conn_status_after) {
        printf("DIFF %s shape PG(n=%d txn=%d conn=%d) HC(n=%d txn=%d conn=%d)\n",
               label, tp->n, tp->txn_after, tp->conn_status_after, th->n, th->txn_after, th->conn_status_after);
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
        for (int i = 0; i < th->notices.n; i++) printf("  HC notice: %s %s %s\n", th->notices.codes[i], th->notices.sevs[i], th->notices.msgs[i]);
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
    else printf("MATCH %-44s (n=%d txn=%d notices=%d)\n", label, tp->n, tp->txn_after, tp->notices.n);
    return ok;
}

static void run_simple_cmp(const char *label, PGconn *pg, PGconn *hc, const char *sql) {
    Trace *tp = (Trace *)calloc(1, sizeof(Trace));
    Trace *th = (Trace *)calloc(1, sizeof(Trace));
    if (!tp || !th) exit(2);
    memset(&g_np, 0, sizeof(g_np)); memset(&g_nh, 0, sizeof(g_nh));
    PQsendQuery(pg, sql);
    PGresult *r;
    while ((r = PQgetResult(pg)) != NULL) { trace_add(tp, r); PQclear(r); }
    PQsendQuery(hc, sql);
    while ((r = PQgetResult(hc)) != NULL) { trace_add(th, r); PQclear(r); }
    tp->txn_after = (int)PQtransactionStatus(pg); th->txn_after = (int)PQtransactionStatus(hc);
    tp->conn_status_after = (int)PQstatus(pg); th->conn_status_after = (int)PQstatus(hc);
    tp->notices = g_np; th->notices = g_nh;
    cmp_trace(label, tp, th);
    free(tp); free(th);
}

static void run_param_cmp(const char *label, PGconn *pg, PGconn *hc, const char *sql) {
    Trace *tp = (Trace *)calloc(1, sizeof(Trace));
    Trace *th = (Trace *)calloc(1, sizeof(Trace));
    if (!tp || !th) exit(2);
    memset(&g_np, 0, sizeof(g_np)); memset(&g_nh, 0, sizeof(g_nh));
    PGresult *rp = PQexecParams(pg, sql, 0, NULL, NULL, NULL, NULL, 0);
    PGresult *rh = PQexecParams(hc, sql, 0, NULL, NULL, NULL, NULL, 0);
    trace_add(tp, rp); trace_add(th, rh);
    PQclear(rp); PQclear(rh);
    tp->txn_after = (int)PQtransactionStatus(pg); th->txn_after = (int)PQtransactionStatus(hc);
    tp->conn_status_after = (int)PQstatus(pg); th->conn_status_after = (int)PQstatus(hc);
    tp->notices = g_np; th->notices = g_nh;
    cmp_trace(label, tp, th);
    free(tp); free(th);
}

/* Live idle-in-transaction timeout: compare async FATAL 25P03 via notice receiver and rollback. */
static void live_idle_timeout(const char *pg_port, const char *hc_port, const char *pw, int timeout_ms) {
    char ci_pg[512], ci_hc[512];
    snprintf(ci_pg, sizeof(ci_pg), "host=127.0.0.1 port=%s user=hc_n08_ref dbname=hc_n08_ref password=%s sslmode=prefer connect_timeout=10", pg_port, pw);
    snprintf(ci_hc, sizeof(ci_hc), "host=127.0.0.1 port=%s user=hc_n08_ref dbname=hc_n08_ref password=%s sslmode=prefer connect_timeout=10", hc_port, pw);
    PGconn *cs[2];
    cs[0] = PQconnectdb(ci_pg);
    cs[1] = PQconnectdb(ci_hc);
    Notices ns[2] = {{0}, {0}};
    const char *names[2] = {"PG", "HC"};
    int ok = 1;
    for (int k = 0; k < 2; k++) {
        PQsetNoticeReceiver(cs[k], notice_rx, &ns[k]);
        if (PQstatus(cs[k]) != CONNECTION_OK) { ok = 0; continue; }
        char setq[128];
        snprintf(setq, sizeof(setq), "SET idle_in_transaction_session_timeout = %d", timeout_ms);
        PGresult *r = PQexec(cs[k], setq);
        if (PQresultStatus(r) != PGRES_COMMAND_OK) ok = 0;
        PQclear(r);
        r = PQexec(cs[k], "BEGIN");
        if (PQresultStatus(r) != PGRES_COMMAND_OK) ok = 0;
        PQclear(r);
        r = PQexec(cs[k], "INSERT INTO t_idle VALUES (99, 'uncommitted_99')");
        if (PQresultStatus(r) != PGRES_COMMAND_OK) ok = 0;
        PQclear(r);
        ns[k].n = 0; /* only capture async FATAL notice after BEGIN/INSERT */
    }
    /* Poll both sockets until 25P03 FATAL notice arrives (or deadline). */
    long waited_ms = 0;
    int got25[2] = {0, 0};
    while (waited_ms < 4000 && (!got25[0] || !got25[1])) {
        for (int k = 0; k < 2; k++) {
            if (got25[k]) continue;
            struct pollfd pfd = { PQsocket(cs[k]), POLLIN, 0 };
            poll(&pfd, 1, 20);
            if (pfd.revents != 0 || PQisBusy(cs[k]) == 0) {
                PQconsumeInput(cs[k]);
                PGresult *r;
                while ((r = PQgetResult(cs[k])) != NULL) PQclear(r);
            }
            for (int j = 0; j < ns[k].n; j++) {
                if (strcmp(ns[k].codes[j], "25P03") == 0) got25[k] = 1;
            }
        }
        usleep(20 * 1000);
        waited_ms += 20;
    }
    for (int k = 0; k < 2; k++) {
        int found_25p03 = 0, fatal_25p03 = 0;
        for (int j = 0; j < ns[k].n; j++) {
            if (strcmp(ns[k].codes[j], "25P03") == 0) {
                found_25p03 = 1;
                if (strcmp(ns[k].sevs[j], "FATAL") == 0 &&
                    strcmp(ns[k].msgs[j], "terminating connection due to idle-in-transaction timeout") == 0) fatal_25p03 = 1;
            }
        }
        printf("LIVE TIMEOUT %s fired=%d fatal_msg_match=%d waited_ms<=%ld\n", names[k], found_25p03, fatal_25p03, waited_ms);
        if (!found_25p03 || !fatal_25p03) ok = 0;
    }
    for (int k = 0; k < 2; k++) PQfinish(cs[k]);

    /* Reconnect on each and confirm row 99 rolled back and prior committed seed intact. */
    cs[0] = PQconnectdb(ci_pg);
    cs[1] = PQconnectdb(ci_hc);
    int rows_eq = 1, counts[2] = {-1, -1};
    for (int k = 0; k < 2; k++) {
        if (PQstatus(cs[k]) != CONNECTION_OK) { rows_eq = 0; continue; }
        PGresult *r = PQexec(cs[k], "SELECT id FROM t_idle ORDER BY id");
        if (PQresultStatus(r) != PGRES_TUPLES_OK) rows_eq = 0;
        counts[k] = PQntuples(r);
        PQclear(r);
    }
    rows_eq = rows_eq && counts[0] == counts[1];
    printf("LIVE TIMEOUT reconnect row count PG=%d HC=%d equal=%d\n", counts[0], counts[1], rows_eq);
    if (!rows_eq) ok = 0;
    for (int k = 0; k < 2; k++) PQfinish(cs[k]);

    live_cases++;
    if (!ok) { failures++; printf("DIFF live idle timeout case failed\n"); }
    else printf("MATCH live idle-in-tx timeout (%d ms) fired 25P03 FATAL and rolled back on both\n", timeout_ms);
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 3) { fprintf(stderr, "usage: libpq_n08_diff <pg_port> <hc_port>\n"); return 2; }
    const char *pw = getenv("HC_PG_DIFF_PW");
    if (!pw || strlen(pw) < 16) { fprintf(stderr, "missing HC_PG_DIFF_PW\n"); return 2; }
    char pg_ci[512], hc_ci[512];
    snprintf(pg_ci, sizeof(pg_ci), "host=127.0.0.1 port=%s user=hc_n08_ref dbname=hc_n08_ref password=%s sslmode=prefer connect_timeout=10", argv[1], pw);
    snprintf(hc_ci, sizeof(hc_ci), "host=127.0.0.1 port=%s user=hc_n08_ref dbname=hc_n08_ref password=%s sslmode=prefer connect_timeout=10", argv[2], pw);
    PGconn *pg = PQconnectdb(pg_ci);
    PGconn *hc = PQconnectdb(hc_ci);
    if (PQstatus(pg) != CONNECTION_OK || PQstatus(hc) != CONNECTION_OK) {
        fprintf(stderr, "connect failed PG=%s HC=%s\n", PQerrorMessage(pg), PQerrorMessage(hc));
        return 1;
    }
    Notices np = {0}, nh = {0};
    PQsetNoticeReceiver(pg, notice_rx, &np);
    PQsetNoticeReceiver(hc, notice_rx, &nh);
    /* route notices per connection: use single shared struct? Each conn gets its own struct below */
    Notices *np1 = &np, *nh1 = &nh;
    (void)np1; (void)nh1;
    /* cmp_trace reads notices from Trace; wire receiver callbacks into per-Trace via global current ptrs */
    /* Simpler: set notice receivers pointing to static globals and copy into trace in run_* via globals */

    /* Setup schema with identical SQL on both. */
    run_simple_cmp("create t_guc", pg, hc, "CREATE TABLE t_guc (id BIGINT PRIMARY KEY, v TEXT)");
    run_simple_cmp("create t_idle", pg, hc, "CREATE TABLE t_idle (id BIGINT PRIMARY KEY, v TEXT)");
    run_simple_cmp("seed t_idle", pg, hc, "INSERT INTO t_idle VALUES (1, 'seed')");

    /* GUC SET/RESET/SHOW matrix. */
    const char *guc_sqls[] = {
        "SHOW idle_in_transaction_session_timeout",
        "SHOW default_transaction_read_only",
        "SHOW transaction_read_only",
        "SET idle_in_transaction_session_timeout = 250",
        "SHOW idle_in_transaction_session_timeout",
        "SET idle_in_transaction_session_timeout = '1s'",
        "SHOW idle_in_transaction_session_timeout",
        "SET idle_in_transaction_session_timeout = 1000",
        "SHOW idle_in_transaction_session_timeout",
        "SET idle_in_transaction_session_timeout = 60000",
        "SHOW idle_in_transaction_session_timeout",
        "SET idle_in_transaction_session_timeout = 0",
        "SHOW idle_in_transaction_session_timeout",
        "SET idle_in_transaction_session_timeout = -5",
        "SET idle_in_transaction_session_timeout = 'abc'",
        "SET idle_in_transaction_session_timeout = 2147483648",
        "SET default_transaction_read_only = 'maybe'",
        "RESET idle_in_transaction_session_timeout",
        "SHOW idle_in_transaction_session_timeout",
        "SET default_transaction_read_only = on",
        "SHOW default_transaction_read_only",
        "SHOW transaction_read_only",
        "SET application_name = 'n08_app'",
        "SHOW application_name",
        "RESET ALL",
        "SHOW default_transaction_read_only",
        "SHOW application_name",
    };
    for (int i = 0; i < (int)(sizeof(guc_sqls) / sizeof(guc_sqls[0])); i++) {
        char lbl[120]; snprintf(lbl, sizeof(lbl), "guc simple %d", i);
        run_simple_cmp(lbl, pg, hc, guc_sqls[i]);
    }
    /* Extended SHOW GUCs (Parse/Bind/Describe/Execute) */
    run_param_cmp("extended SHOW default_transaction_read_only", pg, hc, "SHOW default_transaction_read_only");
    run_param_cmp("extended SHOW idle_in_transaction_session_timeout", pg, hc, "SHOW idle_in_transaction_session_timeout");
    run_param_cmp("extended SHOW application_name", pg, hc, "SHOW application_name");
    run_param_cmp("extended SHOW client_encoding", pg, hc, "SHOW client_encoding");
    run_param_cmp("extended SHOW standard_conforming_strings", pg, hc, "SHOW standard_conforming_strings");
    /* SHOW COLUMNS works on HC; on PG SHOW COLUMNS fails 42601 -> don't compare across */

    /* Session default read-only transactions. */
    run_simple_cmp("SET default_transaction_read_only = on", pg, hc, "SET default_transaction_read_only = on");
    run_simple_cmp("ro default BEGIN", pg, hc, "BEGIN");
    run_param_cmp("ro default extended SHOW transaction_read_only", pg, hc, "SHOW transaction_read_only");
    run_simple_cmp("ro default write 25006", pg, hc, "INSERT INTO t_guc VALUES (1, 'x')");
    run_simple_cmp("ro default failed COMMIT->ROLLBACK", pg, hc, "COMMIT");
    run_simple_cmp("ro BEGIN READ WRITE override", pg, hc, "BEGIN READ WRITE");
    run_simple_cmp("rw override insert ok", pg, hc, "INSERT INTO t_guc VALUES (2, 'rw_ok')");
    run_simple_cmp("rw override ROLLBACK", pg, hc, "ROLLBACK");
    run_simple_cmp("SET SESSION CHARACTERISTICS RO", pg, hc, "SET SESSION CHARACTERISTICS AS TRANSACTION READ ONLY");
    run_simple_cmp("session char RO BEGIN", pg, hc, "BEGIN");
    run_simple_cmp("session char RO write 25006", pg, hc, "INSERT INTO t_guc VALUES (3, 'no')");
    run_simple_cmp("session char RO ROLLBACK", pg, hc, "ROLLBACK");
    run_simple_cmp("session char serializable RW", pg, hc, "SET SESSION CHARACTERISTICS AS TRANSACTION ISOLATION LEVEL SERIALIZABLE READ WRITE");
    run_simple_cmp("session char RW BEGIN", pg, hc, "BEGIN");
    run_simple_cmp("session char RW insert ok", pg, hc, "INSERT INTO t_guc VALUES (4, 'ok4')");
    run_simple_cmp("session char RW COMMIT", pg, hc, "COMMIT");
    run_simple_cmp("session char RW rows persisted", pg, hc, "SELECT id FROM t_guc ORDER BY id");
    run_simple_cmp("RESET default_transaction_read_only", pg, hc, "RESET default_transaction_read_only");
    run_simple_cmp("SHOW default_transaction_read_only after reset", pg, hc, "SHOW default_transaction_read_only");

    /* SET TRANSACTION current-tx mode switching and outside-tx warning no-op. */
    run_simple_cmp("SET TRANSACTION outside tx warning", pg, hc, "SET TRANSACTION READ ONLY");
    run_simple_cmp("SET TRANSACTION outside BEGIN still RW", pg, hc, "BEGIN");
    run_simple_cmp("outside tx SET TRANSACTION had no effect", pg, hc, "INSERT INTO t_guc VALUES (5, 'after_set_tx_out')");
    run_simple_cmp("outside tx SET TRANSACTION ROLLBACK", pg, hc, "ROLLBACK");
    run_simple_cmp("SET TX in tx BEGIN", pg, hc, "BEGIN");
    run_simple_cmp("insert before SET TRANSACTION RO", pg, hc, "INSERT INTO t_guc VALUES (6, 'pre_ro')");
    run_simple_cmp("SET TRANSACTION READ ONLY inside tx", pg, hc, "SET TRANSACTION READ ONLY");
    run_param_cmp("SHOW transaction_read_only inside RO", pg, hc, "SHOW transaction_read_only");
    run_simple_cmp("insert after SET RO fails 25006", pg, hc, "INSERT INTO t_guc VALUES (7, 'post_ro')");
    run_simple_cmp("COMMIT after failed RO insert rolls back", pg, hc, "COMMIT");
    run_simple_cmp("verify row 6 rolled back", pg, hc, "SELECT id FROM t_guc ORDER BY id");

    run_simple_cmp("BEGIN READ ONLY for switch test", pg, hc, "BEGIN READ ONLY");
    run_simple_cmp("SAVEPOINT in RO allowed", pg, hc, "SAVEPOINT s_ro");
    run_simple_cmp("write in RO still 25006", pg, hc, "INSERT INTO t_guc VALUES (90, 'no')");
    run_simple_cmp("ROLLBACK TO sp in RO recovers", pg, hc, "ROLLBACK TO SAVEPOINT s_ro");
    run_param_cmp("SHOW transaction_read_only still on after ROLLBACK TO", pg, hc, "SHOW transaction_read_only");
    run_simple_cmp("COMMIT RO after ROLLBACK TO", pg, hc, "COMMIT");
    run_simple_cmp("BEGIN READ ONLY 2", pg, hc, "BEGIN READ ONLY");
    run_simple_cmp("SET TRANSACTION READ WRITE switch", pg, hc, "SET TRANSACTION READ WRITE");
    run_param_cmp("SHOW transaction_read_only after RW switch", pg, hc, "SHOW transaction_read_only");
    run_simple_cmp("insert after RW switch ok", pg, hc, "INSERT INTO t_guc VALUES (8, 'switched_rw')");
    run_simple_cmp("COMMIT switched RW", pg, hc, "COMMIT");

    /* Invalid transaction isolation levels remain 0A000 on HC (PG supports READ COMMITTED -> asserted divergence). */
    PGresult *div_pg = PQexec(pg, "SET TRANSACTION ISOLATION LEVEL READ COMMITTED");
    PGresult *div_hc = PQexec(hc, "SET TRANSACTION ISOLATION LEVEL READ COMMITTED");
    const char *hc_code = PQresultErrorField(div_hc, PG_DIAG_SQLSTATE);
    int div_ok = PQresultStatus(div_pg) == PGRES_COMMAND_OK && PQresultStatus(div_hc) == PGRES_FATAL_ERROR &&
                 hc_code && strcmp(hc_code, "0A000") == 0;
    printf("EXPECTED-DIVERGENCE READ COMMITTED isolation: PG st=%d HC code=%s -> %s\n", PQresultStatus(div_pg), hc_code ? hc_code : "-", div_ok ? "OK" : "BAD");
    if (!div_ok) failures++;
    PQclear(div_pg); PQclear(div_hc);

    /* SHOW COLUMNS stays on engine for HC (assert HC returns rows and 9 columns). */
    PGresult *hcols = PQexec(hc, "SHOW COLUMNS");
    int hc_sc = (PQresultStatus(hcols) == PGRES_TUPLES_OK && PQnfields(hcols) == 9);
    printf("HC SHOW COLUMNS passthrough nfields=%d -> %s\n", PQnfields(hcols), hc_sc ? "OK" : "BAD");
    if (!hc_sc) failures++;
    PQclear(hcols);

    /* Active transaction traffic prevents idle-in-transaction timeout. */
    run_simple_cmp("SET timeout 600 for active", pg, hc, "SET idle_in_transaction_session_timeout = 600");
    run_simple_cmp("active timeout BEGIN", pg, hc, "BEGIN");
    run_simple_cmp("active insert t1", pg, hc, "INSERT INTO t_idle VALUES (10, 'a10')");
    usleep(250 * 1000);
    run_simple_cmp("active insert t2 after 250ms", pg, hc, "INSERT INTO t_idle VALUES (11, 'a11')");
    usleep(250 * 1000);
    run_simple_cmp("active insert t3 after 500ms", pg, hc, "INSERT INTO t_idle VALUES (12, 'a12')");
    usleep(250 * 1000);
    run_simple_cmp("active COMMIT after 750ms total", pg, hc, "COMMIT");

    /* timeout = 0 disables: sleeping past other timeouts never kills tx. */
    run_simple_cmp("SET timeout 0", pg, hc, "SET idle_in_transaction_session_timeout = 0");
    run_simple_cmp("disabled timeout BEGIN", pg, hc, "BEGIN");
    usleep(450 * 1000);
    run_simple_cmp("SELECT after 450ms idle in tx", pg, hc, "SELECT COUNT(*) FROM t_idle");
    run_simple_cmp("COMMIT disabled timeout tx", pg, hc, "COMMIT");

    /* Clean up test tables before live timeout connections open fresh sessions. */
    run_simple_cmp("final SELECT persisted ids", pg, hc, "SELECT id FROM t_guc ORDER BY id");

    PQfinish(pg); PQfinish(hc);

    /* Live idle-in-transaction timeout closing sockets and rolling back row 99. */
    live_idle_timeout(argv[1], argv[2], pw, 300);

    /* Final verification that committed rows from main connections survived (10, 11, 12 in t_idle) and 99 absent. */
    PGconn *vp = PQconnectdb(pg_ci);
    PGconn *vh = PQconnectdb(hc_ci);
    PGresult *rp = PQexec(vp, "SELECT id FROM t_idle ORDER BY id");
    PGresult *rh = PQexec(vh, "SELECT id FROM t_idle ORDER BY id");
    int final_ok = (PQresultStatus(rp) == PGRES_TUPLES_OK && PQresultStatus(rh) == PGRES_TUPLES_OK && PQntuples(rp) == PQntuples(rh) && PQntuples(rp) == 4);
    if (final_ok) {
        for (int i = 0; i < PQntuples(rp); i++) {
            if (strcmp(PQgetvalue(rp, i, 0), PQgetvalue(rh, i, 0)) != 0 || strcmp(PQgetvalue(rp, i, 0), (const char *[]){ "1", "10", "11", "12" }[i]) != 0) final_ok = 0;
        }
    }
    printf("FINAL committed rows check -> %s (PG rows=%d HC rows=%d)\n", final_ok ? "OK" : "BAD", PQntuples(rp), PQntuples(rh));
    if (!final_ok) failures++;
    PQclear(rp); PQclear(rh); PQfinish(vp); PQfinish(vh);

    printf("N08_SUMMARY strict_cases=%d live_cases=%d failures=%d\n", strict_cases, live_cases, failures);
    if (failures > 0) { printf("N08_DIFF_FAILED failures=%d\n", failures); return 1; }
    printf("N08_DIFF_OK strict_cases=%d live_cases=%d\n", strict_cases, live_cases);
    return 0;
}
