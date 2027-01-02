/* Real libpq C driver journey against a loopback hc_pgwire server.
 * Built by pgwire/driver_tests.blood with cc -lpq. Fictional data only. */
#include <libpq-fe.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures = 0;

static void check(int cond, int line, const char *what) {
    if (!cond) {
        fprintf(stderr, "CHECK FAILED line %d: %s\n", line, what);
        failures++;
    }
}
#define CHECK(cond, what) check((cond), __LINE__, (what))

static const char *sqlstate_of(PGresult *r) {
    const char *c = PQresultErrorField(r, PG_DIAG_SQLSTATE);
    return c ? c : "";
}

static void expect_ok(PGresult *r, const char *label) {
    ExecStatusType st = PQresultStatus(r);
    if (st != PGRES_COMMAND_OK && st != PGRES_TUPLES_OK) {
        fprintf(stderr, "%s failed: status=%d sqlstate=%s msg=%s\n",
                label, (int)st, sqlstate_of(r), PQresultErrorMessage(r));
        failures++;
    }
}

static void run_ok(PGconn *c, const char *sql) {
    PGresult *r = PQexec(c, sql);
    expect_ok(r, sql);
    PQclear(r);
}

static long long be_i64(const unsigned char *p) {
    unsigned long long v = 0;
    for (int i = 0; i < 8; i++) v = (v << 8) | p[i];
    return (long long)v;
}

typedef struct {
    PGconn *conn;
    const char *sql;
    ExecStatusType status;
    char code[16];
} CancelJob;

static void *run_cancel_query(void *arg) {
    CancelJob *j = (CancelJob *)arg;
    PGresult *r = PQexec(j->conn, j->sql);
    j->status = PQresultStatus(r);
    const char *code = sqlstate_of(r);
    snprintf(j->code, sizeof(j->code), "%s", code);
    PQclear(r);
    return NULL;
}

static void expect_cancelled_and_reusable(PGconn *c, const char *sql, const char *label) {
    CancelJob job = { c, sql, PGRES_COMMAND_OK, "" };
    pthread_t th;
    CHECK(pthread_create(&th, NULL, run_cancel_query, &job) == 0, "pthread_create");
    usleep(30 * 1000); /* 30 ms: slow join scan runs far longer */
    PGcancel *cancel = PQgetCancel(c);
    CHECK(cancel != NULL, "PQgetCancel non-null");
    char errbuf[256] = {0};
    int rc = cancel ? PQcancel(cancel, errbuf, (int)sizeof(errbuf)) : 0;
    if (cancel) PQfreeCancel(cancel);
    pthread_join(th, NULL);
    CHECK(rc == 1, "PQcancel accepted on active query");
    CHECK(job.status == PGRES_FATAL_ERROR, "active cancelled query returns PGRES_FATAL_ERROR");
    CHECK(strcmp(job.code, "57014") == 0, "active cancelled query SQLSTATE 57014");
    CHECK(PQtransactionStatus(c) == PQTRANS_IDLE, "connection idle after autocommit cancel");

    /* Idle cancels after a cancelled/completed query must NOT hit later statements. */
    for (int i = 0; i < 2; i++) {
        PGcancel *ic = PQgetCancel(c);
        CHECK(ic != NULL, "idle PQgetCancel");
        if (ic) { PQcancel(ic, errbuf, (int)sizeof(errbuf)); PQfreeCancel(ic); }
    }
    PGresult *after = PQexec(c, "SELECT COUNT(*) FROM cbig");
    CHECK(PQresultStatus(after) == PGRES_TUPLES_OK, "simple query after idle PQcancel succeeds");
    CHECK(strcmp(sqlstate_of(after), "") == 0, "idle PQcancel did not leak 57014");
    if (PQresultStatus(after) == PGRES_TUPLES_OK) {
        CHECK(strcmp(PQgetvalue(after, 0, 0), "1600") == 0, "row count intact after idle PQcancel");
    }
    PQclear(after);
    (void)label;
}

int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "usage: libpq_driver <port>\n"); return 2; }
    char conninfo[256];
    snprintf(conninfo, sizeof(conninfo), "host=127.0.0.1 port=%s user=alice dbname=appdb", argv[1]);
    PGconn *c = PQconnectdb(conninfo);
    if (!c || PQstatus(c) != CONNECTION_OK) {
        fprintf(stderr, "connect failed: %s\n", c ? PQerrorMessage(c) : "no conn");
        if (c) PQfinish(c);
        return 1;
    }
    CHECK(PQprotocolVersion(c) == 3, "protocol version 3");
    const char *eng = PQparameterStatus(c, "hemocortex_engine");
    const char *ever = PQparameterStatus(c, "hemocortex_version");
    CHECK(eng && strcmp(eng, "hemocortex") == 0, "hemocortex_engine ParameterStatus");
    CHECK(ever && strlen(ever) > 0, "hemocortex_version ParameterStatus");
    CHECK(PQserverVersion(c) == 160000, "PQserverVersion is 160000 for 16.0 compatibility label");
    CHECK(PQsslInUse(c) == 0, "no TLS negotiated");

    run_ok(c, "CREATE TABLE cdrv_items (id INTEGER PRIMARY KEY, name TEXT NOT NULL, price REAL, ok BOOLEAN, data BYTEA)");

    /* Empty result OIDs come from catalog types, not TEXT fallback. */
    PGresult *empty = PQexec(c, "SELECT id, name, price, ok, data FROM cdrv_items");
    CHECK(PQresultStatus(empty) == PGRES_TUPLES_OK && PQntuples(empty) == 0, "empty select ok");
    unsigned int want_oids[5] = {20, 25, 701, 16, 17};
    for (int i = 0; i < 5; i++) CHECK(PQftype(empty, i) == want_oids[i], "empty RowDescription OID from catalog");
    PQclear(empty);

    /* Extended parameterized inserts with explicit OIDs (int4 param OID 23 into integer col). */
    unsigned int poids[5] = {23, 25, 701, 16, 17};
    const char *vals1[5] = {"11", "alpha", "1.25", "t", "\\x0010ff"};
    const char *vals2[5] = {"22", "beta", "2.50", "f", NULL};
    PGresult *ins1 = PQexecParams(c, "INSERT INTO cdrv_items VALUES ($1, $2, $3, $4, $5)", 5, poids, vals1, NULL, NULL, 0);
    expect_ok(ins1, "insert row 1");
    CHECK(strcmp(PQcmdTuples(ins1), "1") == 0, "insert row 1 count");
    PQclear(ins1);
    PGresult *ins2 = PQexecParams(c, "INSERT INTO cdrv_items VALUES ($1, $2, $3, $4, $5)", 5, poids, vals2, NULL, NULL, 0);
    expect_ok(ins2, "insert row 2");
    PQclear(ins2);

    /* Binary result format via PQexecParams resultFormat=1. */
    PGresult *br = PQexecParams(c, "SELECT id, name, price, ok, data FROM cdrv_items WHERE id >= $1 ORDER BY id",
                                1, NULL, (const char *const[]){"11"}, NULL, NULL, 1);
    CHECK(PQresultStatus(br) == PGRES_TUPLES_OK, "binary PQexecParams ok");
    CHECK(PQntuples(br) == 2 && PQnfields(br) == 5, "binary result shape");
    if (PQresultStatus(br) == PGRES_TUPLES_OK && PQntuples(br) == 2) {
        for (int col = 0; col < 5; col++) {
            CHECK(PQftype(br, col) == want_oids[col], "binary RowDescription OID");
            CHECK(PQfformat(br, col) == 1, "binary RowDescription format code 1");
        }
        CHECK(PQgetlength(br, 0, 0) == 8 && be_i64((const unsigned char *)PQgetvalue(br, 0, 0)) == 11, "binary int8 row0 id=11");
        CHECK(PQgetlength(br, 1, 0) == 8 && be_i64((const unsigned char *)PQgetvalue(br, 1, 0)) == 22, "binary int8 row1 id=22");
        CHECK(PQgetlength(br, 0, 1) == 5 && memcmp(PQgetvalue(br, 0, 1), "alpha", 5) == 0, "binary text alpha");
        CHECK(PQgetlength(br, 0, 2) == 8 && be_i64((const unsigned char *)PQgetvalue(br, 0, 2)) == 0x3ff4000000000000LL, "binary float8 1.25 bits");
        CHECK(PQgetlength(br, 0, 3) == 1 && PQgetvalue(br, 0, 3)[0] == 1, "binary bool true");
        CHECK(PQgetlength(br, 1, 3) == 1 && PQgetvalue(br, 1, 3)[0] == 0, "binary bool false");
        CHECK(PQgetlength(br, 0, 4) == 3 && memcmp(PQgetvalue(br, 0, 4), "\x00\x10\xff", 3) == 0, "binary bytea raw bytes");
        CHECK(PQgetisnull(br, 1, 4) == 1, "binary null bytea is null");
    }
    PQclear(br);

    /* PQprepare / PQdescribePrepared / PQexecPrepared with OID 0 inference. */
    unsigned int zero_oids[1] = {0};
    PGresult *prep = PQprepare(c, "get_item", "SELECT id, name, price FROM cdrv_items WHERE id = $1", 1, zero_oids);
    expect_ok(prep, "PQprepare");
    PQclear(prep);
    PGresult *desc = PQdescribePrepared(c, "get_item");
    expect_ok(desc, "PQdescribePrepared");
    CHECK(PQnparams(desc) == 1 && PQparamtype(desc, 0) == 20, "ParameterDescription inferred INT8 OID 20");
    CHECK(PQnfields(desc) == 3, "Describe('S') nfields 3");
    if (PQnfields(desc) == 3) {
        CHECK(PQftype(desc, 0) == 20 && PQftype(desc, 1) == 25 && PQftype(desc, 2) == 701,
              "Describe('S') RowDescription catalog OIDs despite null probe");
    }
    PQclear(desc);
    for (int i = 0; i < 2; i++) {
        const char *idv = i == 0 ? "11" : "22";
        const char *want_name = i == 0 ? "alpha" : "beta";
        PGresult *ep = PQexecPrepared(c, "get_item", 1, &idv, NULL, NULL, 0);
        CHECK(PQresultStatus(ep) == PGRES_TUPLES_OK && PQntuples(ep) == 1, "PQexecPrepared returns 1 row");
        if (PQresultStatus(ep) == PGRES_TUPLES_OK && PQntuples(ep) == 1) {
            CHECK(strcmp(PQgetvalue(ep, 0, 0), idv) == 0 && strcmp(PQgetvalue(ep, 0, 1), want_name) == 0, "PQexecPrepared row content");
        }
        PQclear(ep);
    }

    /* SQLSTATE, redaction, transaction status transitions. */
    run_ok(c, "BEGIN");
    CHECK(PQtransactionStatus(c) == PQTRANS_INTRANS, "BEGIN -> PQTRANS_INTRANS");
    PGresult *dup = PQexec(c, "INSERT INTO cdrv_items (id, name) VALUES (11, 'CANARY_LIBPQ_SECRET_77')");
    CHECK(PQresultStatus(dup) == PGRES_FATAL_ERROR, "duplicate fails");
    CHECK(strcmp(sqlstate_of(dup), "23505") == 0, "duplicate SQLSTATE 23505");
    const char *dmsg = PQresultErrorField(dup, PG_DIAG_MESSAGE_PRIMARY);
    CHECK(dmsg && strstr(dmsg, "CANARY_LIBPQ_SECRET_77") == NULL, "duplicate message redacts literal");
    PQclear(dup);
    CHECK(PQtransactionStatus(c) == PQTRANS_INERROR, "failed tx -> PQTRANS_INERROR");
    PGresult *blocked = PQexec(c, "SELECT 1");
    CHECK(PQresultStatus(blocked) == PGRES_FATAL_ERROR && strcmp(sqlstate_of(blocked), "25P02") == 0, "25P02 in failed tx");
    PQclear(blocked);
    run_ok(c, "ROLLBACK");
    CHECK(PQtransactionStatus(c) == PQTRANS_IDLE, "ROLLBACK -> PQTRANS_IDLE");

    /* Savepoint recovery and COMMIT-on-failed-tx -> ROLLBACK tag. */
    run_ok(c, "BEGIN");
    run_ok(c, "SAVEPOINT sp_c");
    PGresult *dup2 = PQexec(c, "INSERT INTO cdrv_items (id, name) VALUES (11, 'other')");
    CHECK(strcmp(sqlstate_of(dup2), "23505") == 0, "savepoint inner duplicate 23505");
    PQclear(dup2);
    run_ok(c, "ROLLBACK TO SAVEPOINT sp_c");
    CHECK(PQtransactionStatus(c) == PQTRANS_INTRANS, "rollback to savepoint restores INTRANS");
    run_ok(c, "INSERT INTO cdrv_items (id, name) VALUES (33, 'kept')");
    run_ok(c, "RELEASE SAVEPOINT sp_c");
    run_ok(c, "COMMIT");
    CHECK(PQtransactionStatus(c) == PQTRANS_IDLE, "after savepoint COMMIT idle");

    run_ok(c, "BEGIN");
    PGresult *dup3 = PQexec(c, "INSERT INTO cdrv_items (id, name) VALUES (11, 'again')");
    PQclear(dup3);
    PGresult *rc = PQexec(c, "COMMIT");
    CHECK(PQresultStatus(rc) == PGRES_COMMAND_OK && strcmp(PQcmdStatus(rc), "ROLLBACK") == 0, "COMMIT on failed tx completes as ROLLBACK");
    PQclear(rc);
    CHECK(PQtransactionStatus(c) == PQTRANS_IDLE, "failed COMMIT leaves idle");

    /* Live slow-read cancellation via PQcancel and idle-cancel non-leakage. */
    run_ok(c, "CREATE TABLE cbig (id INTEGER PRIMARY KEY, v TEXT NOT NULL)");
    size_t cap = 1024 * 128;
    char *ins = (char *)malloc(cap);
    CHECK(ins != NULL, "malloc insert buf");
    if (ins) {
        strcpy(ins, "INSERT INTO cbig VALUES ");
        size_t pos = strlen(ins);
        for (int i = 1; i <= 1600; i++) {
            int n = snprintf(ins + pos, cap - pos, "%s(%d, 'abcdefghij')", i > 1 ? "," : "", i);
            pos += (size_t)n;
        }
        run_ok(c, ins);
        free(ins);
    }
    expect_cancelled_and_reusable(c, "SELECT COUNT(*) FROM cbig a JOIN cbig b ON length(a.v) > 1000000", "libpq join cancel");

    /* DISCARD ALL and clean close. */
    run_ok(c, "DISCARD ALL");
    PQfinish(c);

    if (failures > 0) {
        fprintf(stderr, "LIBPQ DRIVER FAILED with %d check failures\n", failures);
        return 1;
    }
    printf("LIBPQ_DRIVER_OK server_version=160000 protocol=3\n");
    return 0;
}
