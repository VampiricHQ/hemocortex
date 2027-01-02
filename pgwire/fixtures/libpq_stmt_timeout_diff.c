/* N13 statement_timeout GUC and startup options differential vs disposable PostgreSQL 18 over libpq 18.7.
 * Compares GUC SET/SET LOCAL/RESET/RESET ALL/SHOW/transaction/savepoint semantics, live slow-read
 * timeout cancellation (57014 and exact static message), and `options` startup overrides.
 */
#define _GNU_SOURCE
#include <libpq-fe.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;
static int strict_cases = 0;
static int expected_divergences = 0;
static char pg_port_s[32], hc_port_s[32], pg_pw_s[128];

static int sqlstate_57014(PGresult *r) {
    const char *c = PQresultErrorField(r, PG_DIAG_SQLSTATE);
    return c && strcmp(c, "57014") == 0;
}

static void quiet_notice(void *arg, const PGresult *r) { (void)arg; (void)r; }

static int exec_ok(PGconn *c, const char *sql) {
    PGresult *r = PQexec(c, sql);
    int ok = PQresultStatus(r) == PGRES_COMMAND_OK || PQresultStatus(r) == PGRES_TUPLES_OK;
    PQclear(r);
    return ok;
}

static void show_val(PGconn *c, const char *sql, char *out, size_t cap) {
    PGresult *r = PQexec(c, sql);
    out[0] = 0;
    if (PQresultStatus(r) == PGRES_TUPLES_OK && PQntuples(r) == 1 && PQnfields(r) == 1) {
        snprintf(out, cap, "%s", PQgetisnull(r, 0, 0) ? "<NULL>" : PQgetvalue(r, 0, 0));
    } else {
        snprintf(out, cap, "<ERR:%s>", PQresultErrorField(r, PG_DIAG_SQLSTATE) ? PQresultErrorField(r, PG_DIAG_SQLSTATE) : "?");
    }
    PQclear(r);
}

static void cmp_sql_step(const char *label, PGconn *pg, PGconn *hc, const char *sql, const char *show_after) {
    PGresult *a = PQexec(pg, sql), *b = PQexec(hc, sql);
    int ok = 1;
    if (PQresultStatus(a) != PQresultStatus(b) || strcmp(PQcmdStatus(a), PQcmdStatus(b)) != 0 ||
        PQntuples(a) != PQntuples(b) || PQtransactionStatus(pg) != PQtransactionStatus(hc)) {
        printf("DIFF %s [%s] status/tag/txn mismatch PG(st=%d tag='%s' txn=%d) HC(st=%d tag='%s' txn=%d)\n",
               label, sql, PQresultStatus(a), PQcmdStatus(a), PQtransactionStatus(pg),
               PQresultStatus(b), PQcmdStatus(b), PQtransactionStatus(hc));
        ok = 0;
    }
    const char *ca = PQresultErrorField(a, PG_DIAG_SQLSTATE);
    const char *cb = PQresultErrorField(b, PG_DIAG_SQLSTATE);
    const char *sa = ca ? ca : "", *sb = cb ? cb : "";
    if (strcmp(sa, sb) != 0) {
        printf("DIFF %s [%s] code PG='%s' HC='%s'\n", label, sql, sa, sb);
        ok = 0;
    }
    PQclear(a); PQclear(b);
    if (show_after) {
        char va[128], vb[128];
        show_val(pg, show_after, va, sizeof(va));
        show_val(hc, show_after, vb, sizeof(vb));
        if (strcmp(va, vb) != 0) {
            printf("DIFF %s SHOW after [%s] PG='%s' HC='%s'\n", label, show_after, va, vb);
            ok = 0;
        }
    }
    strict_cases++;
    if (!ok) failures++;
}

static void set_and_expect_show(const char *label, PGconn *pg, PGconn *hc, const char *set_sql, const char *expect_show) {
    char va[128], vb[128];
    PGresult *a = PQexec(pg, set_sql), *b = PQexec(hc, set_sql);
    int ok = PQresultStatus(a) == PGRES_COMMAND_OK && PQresultStatus(b) == PGRES_COMMAND_OK &&
             strcmp(PQcmdStatus(a), "SET") == 0 && strcmp(PQcmdStatus(b), "SET") == 0;
    PQclear(a); PQclear(b);
    show_val(pg, "SHOW statement_timeout", va, sizeof(va));
    show_val(hc, "SHOW statement_timeout", vb, sizeof(vb));
    if (!expect_show || strcmp(va, expect_show) != 0 || strcmp(vb, expect_show) != 0 || strcmp(va, vb) != 0) {
        printf("DIFF %s SHOW PG='%s' HC='%s' expected='%s'\n", label, va, vb, expect_show ? expect_show : "?");
        ok = 0;
    }
    strict_cases++;
    if (!ok) failures++;
}

static void connect_options_cmp(const char *label, const char *opt_val,
                                int expect_pg_ok, int expect_hc_ok, int is_ed) {
    char pgc[768], hcc[768];
    snprintf(pgc, sizeof(pgc), "host=127.0.0.1 port=%s user=hc_n13_ref dbname=hc_n13_ref password=%s sslmode=prefer connect_timeout=10 options='%s'",
             pg_port_s, pg_pw_s, opt_val);
    snprintf(hcc, sizeof(hcc), "host=127.0.0.1 port=%s user=hc_n13_ref dbname=hc_n13_ref sslmode=prefer connect_timeout=10 options='%s'",
             hc_port_s, opt_val);
    PGconn *pg = PQconnectdb(pgc), *hc = PQconnectdb(hcc);
    int pg_ok = PQstatus(pg) == CONNECTION_OK;
    int hc_ok = PQstatus(hc) == CONNECTION_OK;
    int ok = (pg_ok == expect_pg_ok) && (hc_ok == expect_hc_ok);
    if (!ok) {
        printf("DIFF %s connect status PG=%d (want %d) HC=%d (want %d)\nPG err=%s\nHC err=%s\n",
               label, pg_ok, expect_pg_ok, hc_ok, expect_hc_ok, PQerrorMessage(pg), PQerrorMessage(hc));
    }
    if (pg_ok && hc_ok) {
        char va[128], vb[128];
        show_val(pg, "SHOW statement_timeout", va, sizeof(va));
        show_val(hc, "SHOW statement_timeout", vb, sizeof(vb));
        if (strcmp(va, vb) != 0 || va[0] == '<') {
            printf("DIFF %s SHOW statement_timeout PG='%s' HC='%s'\n", label, va, vb);
            ok = 0;
        }
        if (strstr(opt_val, "default_transaction_read_only") != NULL) {
            const char *pa = PQparameterStatus(pg, "default_transaction_read_only");
            const char *pb = PQparameterStatus(hc, "default_transaction_read_only");
            if (!pa || !pb || strcmp(pa, pb) != 0 || strcmp(pb, "on") != 0) {
                printf("DIFF %s PQparameterStatus default_transaction_read_only PG='%s' HC='%s'\n",
                       label, pa ? pa : "<null>", pb ? pb : "<null>");
                ok = 0;
            }
        }
    } else if (!hc_ok) {
        const char *hmsg = PQerrorMessage(hc);
        if (strstr(hmsg, "CANARY_OPT_LEAK") != NULL) {
            printf("DIFF %s HC leaked canary in startup error: %s\n", label, hmsg);
            ok = 0;
        }
    }
    PQfinish(pg); PQfinish(hc);
    if (is_ed) expected_divergences++; else strict_cases++;
    if (!ok) failures++;
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 3) return 2;
    const char *pw = getenv("HC_PG_DIFF_PW");
    if (!pw || strlen(pw) < 16) return 2;
    snprintf(pg_port_s, sizeof(pg_port_s), "%s", argv[1]);
    snprintf(hc_port_s, sizeof(hc_port_s), "%s", argv[2]);
    snprintf(pg_pw_s, sizeof(pg_pw_s), "%s", pw);
    char pgc[512], hcc[512];
    snprintf(pgc, sizeof(pgc), "host=127.0.0.1 port=%s user=hc_n13_ref dbname=hc_n13_ref password=%s sslmode=prefer connect_timeout=10", argv[1], pw);
    snprintf(hcc, sizeof(hcc), "host=127.0.0.1 port=%s user=hc_n13_ref dbname=hc_n13_ref password=%s sslmode=prefer connect_timeout=10", argv[2], pw);
    PGconn *pg = PQconnectdb(pgc), *hc = PQconnectdb(hcc);
    PQsetNoticeReceiver(pg, quiet_notice, NULL);
    PQsetNoticeReceiver(hc, quiet_notice, NULL);
    if (PQstatus(pg) != CONNECTION_OK || PQstatus(hc) != CONNECTION_OK) {
        fprintf(stderr, "connect failed\n"); return 1;
    }

    PGresult *vr = PQexec(pg, "SELECT current_setting('server_version_num')");
    int vnum = atoi(PQgetvalue(vr, 0, 0)); PQclear(vr);
    if (vnum < 180000 || vnum >= 190000) { fprintf(stderr, "expected PG 18\n"); return 1; }

    exec_ok(pg, "DROP TABLE IF EXISTS d_big_to");
    exec_ok(pg, "DROP TABLE IF EXISTS t_n13");
    if (!exec_ok(pg, "CREATE TABLE t_n13 (id BIGINT PRIMARY KEY)") || !exec_ok(hc, "CREATE TABLE t_n13 (id BIGINT PRIMARY KEY)")) { return 1; }

    /* SET / SHOW formatting and exact unit rules measured on PG 18.6 */
    set_and_expect_show("default SHOW statement_timeout", pg, hc, "SET statement_timeout = 0", "0");
    set_and_expect_show("500 ms", pg, hc, "SET statement_timeout = 500", "500ms");
    set_and_expect_show("1000 -> 1s", pg, hc, "SET statement_timeout = 1000", "1s");
    set_and_expect_show("1500 -> 1500ms", pg, hc, "SET statement_timeout = 1500", "1500ms");
    set_and_expect_show("60000 -> 1min", pg, hc, "SET statement_timeout = 60000", "1min");
    set_and_expect_show("90000 -> 90s", pg, hc, "SET statement_timeout = 90000", "90s");
    set_and_expect_show("'1s'", pg, hc, "SET statement_timeout = '1s'", "1s");
    set_and_expect_show("'2min'", pg, hc, "SET statement_timeout = '2min'", "2min");
    set_and_expect_show("'0.5s'", pg, hc, "SET statement_timeout = '0.5s'", "500ms");
    set_and_expect_show("'250ms'", pg, hc, "SET statement_timeout = '250ms'", "250ms");
    set_and_expect_show("15 ms", pg, hc, "SET statement_timeout = 15", "15ms");
    cmp_sql_step("RESET statement_timeout", pg, hc, "RESET statement_timeout", "SHOW statement_timeout");

    /* Invalid values 22023 on both and GUC unchanged */
    cmp_sql_step("invalid -1", pg, hc, "SET statement_timeout = -1", "SHOW statement_timeout");
    cmp_sql_step("invalid overflow 2147483648", pg, hc, "SET statement_timeout = 2147483648", "SHOW statement_timeout");
    cmp_sql_step("invalid abc", pg, hc, "SET statement_timeout = 'abc'", "SHOW statement_timeout");
    cmp_sql_step("invalid compound '2min 30s'", pg, hc, "SET statement_timeout = '2min 30s'", "SHOW statement_timeout");

    /* Transactional semantics (rollback, commit, SET LOCAL order permutations, savepoints, error reversion, RESET ALL, DISCARD ALL) */
    cmp_sql_step("reset 0 before tx", pg, hc, "SET statement_timeout = 0", "SHOW statement_timeout");
    cmp_sql_step("tx begin for plain set rb", pg, hc, "BEGIN", "SHOW statement_timeout");
    cmp_sql_step("plain SET in tx 250", pg, hc, "SET statement_timeout = 250", "SHOW statement_timeout");
    cmp_sql_step("ROLLBACK reverts plain SET", pg, hc, "ROLLBACK", "SHOW statement_timeout");
    cmp_sql_step("tx begin for commit set", pg, hc, "BEGIN", "SHOW statement_timeout");
    cmp_sql_step("plain SET 300 in tx", pg, hc, "SET statement_timeout = 300", "SHOW statement_timeout");
    cmp_sql_step("COMMIT persists plain SET", pg, hc, "COMMIT", "SHOW statement_timeout");

    /* SET LOCAL commit reversion to last plain SET */
    cmp_sql_step("begin p", pg, hc, "BEGIN", NULL);
    cmp_sql_step("plain 400", pg, hc, "SET statement_timeout = 400", NULL);
    cmp_sql_step("local 500", pg, hc, "SET LOCAL statement_timeout = 500", "SHOW statement_timeout");
    cmp_sql_step("commit keeps plain 400 over local", pg, hc, "COMMIT", "SHOW statement_timeout");

    cmp_sql_step("begin p2", pg, hc, "BEGIN", NULL);
    cmp_sql_step("local 600 first", pg, hc, "SET LOCAL statement_timeout = 600", NULL);
    cmp_sql_step("plain 700 second", pg, hc, "SET statement_timeout = 700", NULL);
    cmp_sql_step("commit keeps plain 700", pg, hc, "COMMIT", "SHOW statement_timeout");

    /* Savepoints */
    cmp_sql_step("begin sp", pg, hc, "BEGIN", NULL);
    cmp_sql_step("set 110 before sp", pg, hc, "SET statement_timeout = 110", NULL);
    cmp_sql_step("savepoint s1", pg, hc, "SAVEPOINT s1", NULL);
    cmp_sql_step("set 220 after sp", pg, hc, "SET statement_timeout = 220", "SHOW statement_timeout");
    cmp_sql_step("rollback to s1 restores 110", pg, hc, "ROLLBACK TO SAVEPOINT s1", "SHOW statement_timeout");
    cmp_sql_step("commit after sp rb", pg, hc, "COMMIT", "SHOW statement_timeout");

    /* SET LOCAL outside block warning no-op (compare tag and SHOW) */
    cmp_sql_step("SET LOCAL outside tx warning no-op", pg, hc, "SET LOCAL statement_timeout = 99", "SHOW statement_timeout");

    /* Failed tx: SET rejected 25P02 and SHOW rejected 25P02 in failed tx, error-time GUC rollback */
    cmp_sql_step("reset to 0 before fail test", pg, hc, "SET statement_timeout = 0", "SHOW statement_timeout");
    exec_ok(pg, "INSERT INTO t_n13 (id) VALUES (1)");
    exec_ok(hc, "INSERT INTO t_n13 (id) VALUES (1)");
    cmp_sql_step("begin fail test 2", pg, hc, "BEGIN", NULL);
    cmp_sql_step("set 888 before dup err", pg, hc, "SET statement_timeout = 888", NULL);
    cmp_sql_step("dup insert 23505", pg, hc, "INSERT INTO t_n13 (id) VALUES (1)", NULL);
    cmp_sql_step("SHOW in failed tx 25P02", pg, hc, "SHOW statement_timeout", NULL);
    cmp_sql_step("SET in failed tx 25P02", pg, hc, "SET statement_timeout = 50", NULL);
    cmp_sql_step("ROLLBACK after failed tx restores 0", pg, hc, "ROLLBACK", "SHOW statement_timeout");

    cmp_sql_step("set 500 before RESET ALL", pg, hc, "SET statement_timeout = 500", NULL);
    cmp_sql_step("RESET ALL resets statement_timeout", pg, hc, "RESET ALL", "SHOW statement_timeout");
    cmp_sql_step("set 500 before DISCARD ALL", pg, hc, "SET statement_timeout = 500", NULL);
    cmp_sql_step("DISCARD ALL resets statement_timeout", pg, hc, "DISCARD ALL", "SHOW statement_timeout");

    /* Seed slow-read table via autocommit single-row INSERTs (900 rows on each server).
     * Autocommit single-row commits avoid pre-existing engine bulk-split-in-one-tx limits on page store. */
    if (!exec_ok(pg, "CREATE TABLE d_big_to (id BIGINT PRIMARY KEY, v TEXT)") ||
        !exec_ok(hc, "CREATE TABLE d_big_to (id BIGINT PRIMARY KEY, v TEXT)")) {
        fprintf(stderr, "CREATE d_big_to failed\n"); return 1;
    }
    PGconn *seed_conns[2] = { pg, hc };
    for (int si = 0; si < 2; si++) {
        PGconn *sc = seed_conns[si];
        for (int i = 1; i <= 900; i++) {
            char sql_buf[128];
            snprintf(sql_buf, sizeof(sql_buf), "INSERT INTO d_big_to VALUES (%d,'abcdefghij')", i);
            if (!exec_ok(sc, sql_buf)) { fprintf(stderr, "single row seed failed at %d on conn %d\n", i, si); return 1; }
        }
    }
    PGresult *ca = PQexec(pg, "SELECT COUNT(*) FROM d_big_to"), *cb = PQexec(hc, "SELECT COUNT(*) FROM d_big_to");
    int seed_ok = PQresultStatus(ca) == PGRES_TUPLES_OK && PQresultStatus(cb) == PGRES_TUPLES_OK &&
                  strcmp(PQgetvalue(ca, 0, 0), "900") == 0 && strcmp(PQgetvalue(cb, 0, 0), "900") == 0;
    PQclear(ca); PQclear(cb);
    if (!seed_ok) { fprintf(stderr, "slow table row count not 900 on both\n"); return 1; }

    /* Each server runs its own guaranteed-slow statement (pg_sleep is not in HC SQL subset and
     * a cross join slow enough for PG's 60 ms timeout exceeds HC's scan budget). All libpq
     * timeout outcomes below are compared strictly field-for-field between PG and HC. */
    const char *pg_slow_q = "SELECT pg_sleep(2)";
    const char *hc_slow_q = "SELECT COUNT(*) FROM d_big_to a JOIN d_big_to b ON length(a.v) > 1000000";

    /* Live statement_timeout = 10ms slow read outside explicit tx -> 57014 with exact message */
    {
        set_and_expect_show("set 10 before slow read", pg, hc, "SET statement_timeout = 10", "10ms");
        PGresult *a = PQexec(pg, pg_slow_q), *b = PQexec(hc, hc_slow_q);
        char emsg_a[256] = {0}, emsg_b[256] = {0};
        const char *ma = PQresultErrorField(a, PG_DIAG_MESSAGE_PRIMARY);
        const char *mb = PQresultErrorField(b, PG_DIAG_MESSAGE_PRIMARY);
        if (ma) snprintf(emsg_a, sizeof(emsg_a), "%s", ma);
        if (mb) snprintf(emsg_b, sizeof(emsg_b), "%s", mb);
        int ok = PQresultStatus(a) == PGRES_FATAL_ERROR && PQresultStatus(b) == PGRES_FATAL_ERROR &&
                 sqlstate_57014(a) && sqlstate_57014(b) &&
                 strcmp(emsg_a, emsg_b) == 0 && strcmp(emsg_b, "canceling statement due to statement timeout") == 0 &&
                 PQtransactionStatus(pg) == PQTRANS_IDLE && PQtransactionStatus(hc) == PQTRANS_IDLE;
        PQclear(a); PQclear(b);
        char sva[64], svb[64];
        show_val(pg, "SHOW statement_timeout", sva, sizeof(sva));
        show_val(hc, "SHOW statement_timeout", svb, sizeof(svb));
        if (strcmp(sva, "10ms") != 0 || strcmp(svb, "10ms") != 0) { printf("DIFF SHOW after outside timeout PG=%s HC=%s\n", sva, svb); ok = 0; }
        if (!ok) printf("DIFF live slow timeout outside tx PG(M='%s') HC(M='%s')\n", emsg_a, emsg_b);
        if (!exec_ok(pg, "SET statement_timeout = 0") || !exec_ok(hc, "SET statement_timeout = 0")) ok = 0;
        if (!exec_ok(pg, "SELECT 1") || !exec_ok(hc, "SELECT 1")) { printf("DIFF recovery SELECT 1 failed\n"); ok = 0; }
        strict_cases++; if (!ok) failures++;
    }

    /* Live statement_timeout inside explicit tx -> 57014, 'E', 25P02 after, ROLLBACK restores GUC 0 */
    {
        exec_ok(pg, "SET statement_timeout = 0"); exec_ok(hc, "SET statement_timeout = 0");
        exec_ok(pg, "BEGIN"); exec_ok(hc, "BEGIN");
        exec_ok(pg, "SET statement_timeout = 10"); exec_ok(hc, "SET statement_timeout = 10");
        PGresult *a = PQexec(pg, pg_slow_q), *b = PQexec(hc, hc_slow_q);
        const char *ma = PQresultErrorField(a, PG_DIAG_MESSAGE_PRIMARY);
        const char *mb = PQresultErrorField(b, PG_DIAG_MESSAGE_PRIMARY);
        int ok = PQresultStatus(a) == PGRES_FATAL_ERROR && PQresultStatus(b) == PGRES_FATAL_ERROR &&
                 sqlstate_57014(a) && sqlstate_57014(b) &&
                 ma && mb && strcmp(mb, "canceling statement due to statement timeout") == 0 && strcmp(ma, mb) == 0 &&
                 PQtransactionStatus(pg) == PQTRANS_INERROR && PQtransactionStatus(hc) == PQTRANS_INERROR;
        PQclear(a); PQclear(b);
        PGresult *e1 = PQexec(pg, "SELECT 1"), *e2 = PQexec(hc, "SELECT 1");
        const char *c1 = PQresultErrorField(e1, PG_DIAG_SQLSTATE), *c2 = PQresultErrorField(e2, PG_DIAG_SQLSTATE);
        if (!c1 || !c2 || strcmp(c1, "25P02") != 0 || strcmp(c2, "25P02") != 0) ok = 0;
        PQclear(e1); PQclear(e2);
        if (!exec_ok(pg, "ROLLBACK") || !exec_ok(hc, "ROLLBACK")) ok = 0;
        if (PQtransactionStatus(pg) != PQTRANS_IDLE || PQtransactionStatus(hc) != PQTRANS_IDLE) ok = 0;
        char va[128], vb[128];
        show_val(pg, "SHOW statement_timeout", va, sizeof(va));
        show_val(hc, "SHOW statement_timeout", vb, sizeof(vb));
        if (strcmp(va, "0") != 0 || strcmp(vb, "0") != 0) ok = 0;
        if (!ok) printf("DIFF live slow timeout in explicit tx GUC after rb PG='%s' HC='%s'\n", va, vb);
        strict_cases++; if (!ok) failures++;
    }

    /* statement_timeout = 0 disables timeout (each server runs its own slow statement and must finish) */
    {
        exec_ok(pg, "SET statement_timeout = 0"); exec_ok(hc, "SET statement_timeout = 0");
        PGresult *a = PQexec(pg, "SELECT pg_sleep(0.1)"), *b = PQexec(hc, hc_slow_q);
        int ok = PQresultStatus(a) == PGRES_TUPLES_OK && PQresultStatus(b) == PGRES_TUPLES_OK &&
             PQntuples(a) == 1 && PQntuples(b) == 1 && PQtransactionStatus(pg) == PQTRANS_IDLE && PQtransactionStatus(hc) == PQTRANS_IDLE;
        if (!ok) printf("DIFF zero-timeout block st_a=%d(%s) st_b=%d(%s) nt_a=%d nt_b=%d txn_pg=%d txn_hc=%d\n", PQresultStatus(a), PQerrorMessage(pg), PQresultStatus(b), PQerrorMessage(hc), PQntuples(a), PQntuples(b), PQtransactionStatus(pg), PQtransactionStatus(hc));
        PQclear(a); PQclear(b);
        strict_cases++; if (!ok) failures++;
    }

    /* Fast write not interrupted by statement_timeout=50 */
    {
        exec_ok(pg, "SET statement_timeout = 50"); exec_ok(hc, "SET statement_timeout = 50");
        cmp_sql_step("write with statement_timeout active", pg, hc, "INSERT INTO t_n13 (id) VALUES (777)", NULL);
        exec_ok(pg, "SET statement_timeout = 0"); exec_ok(hc, "SET statement_timeout = 0");
    }

    /* Startup `options` overrides via fresh PQconnectdb */
    connect_options_cmp("options -c statement_timeout=1234", "-c statement_timeout=1234", 1, 1, 0);
    connect_options_cmp("options --statement_timeout=250", "--statement_timeout=250", 1, 1, 0);
    connect_options_cmp("options multiple -c timeout+RO", "-c statement_timeout=50 -c default_transaction_read_only=on", 1, 1, 0);
    connect_options_cmp("options -c name value invalid 42601 on both (CONNECTION_BAD)", "-c statement_timeout 500", 0, 0, 0);
    connect_options_cmp("options invalid value -5 CONNECTION_BAD both", "-c statement_timeout=-5", 0, 0, 0);
    connect_options_cmp("options unknown GUC CONNECTION_BAD both", "-c unknown_guc_xyz=1", 0, 0, 0);
    connect_options_cmp("options trailing junk after -c name=value", "-c statement_timeout= 500", 0, 0, 0);

    /* Two expected startup divergences (PG supports lock_timeout and search_path GUCs, HC subset rejects 0A000 FATAL) */
    connect_options_cmp("ED options -c lock_timeout=100", "-c lock_timeout=100", 1, 0, 1);
    connect_options_cmp("ED options -c search_path=public", "-c search_path=public", 1, 0, 1);

    PQfinish(pg); PQfinish(hc);
    printf("STMT_TIMEOUT_SUMMARY strict_cases=%d expected_divergences=%d failures=%d\n", strict_cases, expected_divergences, failures);
    if (failures > 0) { printf("STMT_TIMEOUT_DIFF_FAILED failures=%d\n", failures); return 1; }
    printf("STMT_TIMEOUT_DIFF_OK strict_cases=%d expected_divergences=%d\n", strict_cases, expected_divergences);
    return 0;
}
