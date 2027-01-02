/* N15 TimeZone (timezone / TIME ZONE) and IntervalStyle transactional GUCs plus
 * fixed read-only SHOW GUC differential vs PostgreSQL 18.
 * Every strict case checks result status, SQLSTATE on errors, CommandComplete tag,
 * field labels/OIDs/values on rows, PQtransactionStatus and PQparameterStatus
 * for TimeZone, IntervalStyle and application_name after the statement.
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

static void quiet_notice(void *arg, const char *msg) {
    (void)arg; (void)msg;
}

static int ps_same(PGconn *pg, PGconn *hc, const char *key) {
    const char *a = PQparameterStatus(pg, key);
    const char *b = PQparameterStatus(hc, key);
    if (a == NULL || b == NULL) return a == b;
    return strcmp(a, b) == 0;
}

static int invariants_ok(const char *label, PGconn *pg, PGconn *hc) {
    int ok = 1;
    if (PQtransactionStatus(pg) != PQtransactionStatus(hc)) {
        printf("DIFF %s txn status PG=%d HC=%d\n", label, (int)PQtransactionStatus(pg), (int)PQtransactionStatus(hc));
        ok = 0;
    }
    if (!ps_same(pg, hc, "TimeZone")) {
        printf("DIFF %s PQparameterStatus TimeZone PG=%s HC=%s\n", label,
               PQparameterStatus(pg, "TimeZone") ? PQparameterStatus(pg, "TimeZone") : "NULL",
               PQparameterStatus(hc, "TimeZone") ? PQparameterStatus(hc, "TimeZone") : "NULL");
        ok = 0;
    }
    if (!ps_same(pg, hc, "IntervalStyle")) {
        printf("DIFF %s PQparameterStatus IntervalStyle PG=%s HC=%s\n", label,
               PQparameterStatus(pg, "IntervalStyle") ? PQparameterStatus(pg, "IntervalStyle") : "NULL",
               PQparameterStatus(hc, "IntervalStyle") ? PQparameterStatus(hc, "IntervalStyle") : "NULL");
        ok = 0;
    }
    if (!ps_same(pg, hc, "application_name")) {
        printf("DIFF %s PQparameterStatus application_name PG=%s HC=%s\n", label,
               PQparameterStatus(pg, "application_name") ? PQparameterStatus(pg, "application_name") : "NULL",
               PQparameterStatus(hc, "application_name") ? PQparameterStatus(hc, "application_name") : "NULL");
        ok = 0;
    }
    return ok;
}

static int cmp_results(const char *label, PGresult *a, PGresult *b, PGconn *pg, PGconn *hc) {
    int ok = invariants_ok(label, pg, hc);
    int sa = PQresultStatus(a), sb = PQresultStatus(b);
    if (sa != sb) {
        printf("DIFF %s status PG=%d(%s) HC=%d(%s)\n", label, sa, sqlstate_of(a), sb, sqlstate_of(b));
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
            printf("DIFF %s col[%d] label PG='%s' HC='%s'\n", label, c, PQfname(a, c), PQfname(b, c));
            ok = 0;
        }
        if (PQftype(a, c) != PQftype(b, c)) {
            printf("DIFF %s col[%d] oid PG=%u HC=%u\n", label, c, PQftype(a, c), PQftype(b, c));
            ok = 0;
        }
    }
    for (int r = 0; r < PQntuples(a); r++) {
        for (int c = 0; c < PQnfields(a); c++) {
            int na = PQgetisnull(a, r, c), nb = PQgetisnull(b, r, c);
            if (na != nb || (!na && strcmp(PQgetvalue(a, r, c), PQgetvalue(b, r, c)) != 0)) {
                printf("DIFF %s cell(%d,%d) PG=%s HC=%s\n", label, r, c,
                       na ? "NULL" : PQgetvalue(a, r, c), nb ? "NULL" : PQgetvalue(b, r, c));
                ok = 0;
            }
        }
    }
    return ok;
}

static void run_pair(const char *label, PGconn *pg, PGconn *hc, const char *sql) {
    PGresult *a = PQexec(pg, sql), *b = PQexec(hc, sql);
    int ok = cmp_results(label, a, b, pg, hc);
    PQclear(a); PQclear(b);
    strict_cases++;
    if (!ok) failures++;
}

static void run_params(const char *label, PGconn *pg, PGconn *hc, const char *sql, int binfmt) {
    PGresult *a = PQexecParams(pg, sql, 0, NULL, NULL, NULL, NULL, binfmt);
    PGresult *b = PQexecParams(hc, sql, 0, NULL, NULL, NULL, NULL, binfmt);
    int ok = cmp_results(label, a, b, pg, hc);
    PQclear(a); PQclear(b);
    strict_cases++;
    if (!ok) failures++;
}

static void run_show_sequence(const char *prefix, PGconn *pg, PGconn *hc, const char *set_sql, const char *show_sql, const char *show2_sql) {
    char lbl[160];
    snprintf(lbl, sizeof(lbl), "%s :: set", prefix);
    run_pair(lbl, pg, hc, set_sql);
    snprintf(lbl, sizeof(lbl), "%s :: show1", prefix);
    run_pair(lbl, pg, hc, show_sql);
    if (show2_sql) {
        snprintf(lbl, sizeof(lbl), "%s :: show2", prefix);
        run_pair(lbl, pg, hc, show2_sql);
    }
}

static void describe_prepared_pair(const char *label, PGconn *pg, PGconn *hc, const char *name) {
    PGresult *a = PQdescribePrepared(pg, name), *b = PQdescribePrepared(hc, name);
    int ok = 1;
    if (PQresultStatus(a) != PQresultStatus(b) || PQresultStatus(a) != PGRES_COMMAND_OK ||
        PQnparams(a) != PQnparams(b) || PQnfields(a) != PQnfields(b)) {
        printf("DIFF %s describe status/params/fields PG=%d,%d,%d HC=%d,%d,%d\n",
               label, PQresultStatus(a), PQnparams(a), PQnfields(a), PQresultStatus(b), PQnparams(b), PQnfields(b));
        ok = 0;
    } else {
        for (int c = 0; c < PQnfields(a); c++) {
            if (strcmp(PQfname(a, c), PQfname(b, c)) != 0 || PQftype(a, c) != PQftype(b, c)) {
                printf("DIFF %s describe col[%d] PG=%s(%u) HC=%s(%u)\n", label, c, PQfname(a, c), PQftype(a, c), PQfname(b, c), PQftype(b, c));
                ok = 0;
            }
        }
    }
    PQclear(a); PQclear(b);
    strict_cases++;
    if (!ok) failures++;
}

static void wire_show_pair(const char *label, PGconn *pg, PGconn *hc, const char *stmt_name, const char *sql) {
    char l2[200];
    snprintf(l2, sizeof(l2), "%s :: PQprepare", label);
    PGresult *a = PQprepare(pg, stmt_name, sql, 0, NULL);
    PGresult *b = PQprepare(hc, stmt_name, sql, 0, NULL);
    int ok = cmp_results(l2, a, b, pg, hc);
    PQclear(a); PQclear(b);
    strict_cases++; if (!ok) failures++;

    snprintf(l2, sizeof(l2), "%s :: PQdescribePrepared", label);
    describe_prepared_pair(l2, pg, hc, stmt_name);

    snprintf(l2, sizeof(l2), "%s :: PQexecPrepared", label);
    a = PQexecPrepared(pg, stmt_name, 0, NULL, NULL, NULL, 0);
    b = PQexecPrepared(hc, stmt_name, 0, NULL, NULL, NULL, 0);
    ok = cmp_results(l2, a, b, pg, hc);
    PQclear(a); PQclear(b);
    strict_cases++; if (!ok) failures++;
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 3) return 2;
    const char *pw = getenv("HC_PG_DIFF_PW");
    if (!pw || strlen(pw) < 16) return 2;
    char pgc[512], hcc[512];
    snprintf(pgc, sizeof(pgc), "host=127.0.0.1 port=%s user=hc_n15_ns dbname=hc_n15_ref password=%s sslmode=disable connect_timeout=10", argv[1], pw);
    snprintf(hcc, sizeof(hcc), "host=127.0.0.1 port=%s user=hc_n15_ns dbname=hc_n15_ref password=%s sslmode=disable connect_timeout=10", argv[2], pw);
    PGconn *pg = PQconnectdb(pgc), *hc = PQconnectdb(hcc);
    if (PQstatus(pg) != CONNECTION_OK || PQstatus(hc) != CONNECTION_OK) {
        fprintf(stderr, "connect failed PG=%s HC=%s\n", PQerrorMessage(pg), PQerrorMessage(hc));
        return 1;
    }
    PQsetNoticeProcessor(pg, quiet_notice, NULL);
    PQsetNoticeProcessor(hc, quiet_notice, NULL);

    /* 1. Initial SHOW values via simple Q (strict labels, OIDs, values, ParameterStatus). */
    run_pair("SHOW timezone", pg, hc, "SHOW timezone");
    run_pair("SHOW TimeZone", pg, hc, "SHOW TimeZone");
    run_pair("SHOW TIME ZONE", pg, hc, "SHOW TIME ZONE");
    run_pair("SHOW intervalstyle", pg, hc, "SHOW intervalstyle");
    run_pair("SHOW server_encoding", pg, hc, "SHOW server_encoding");
    run_pair("SHOW integer_datetimes", pg, hc, "SHOW integer_datetimes");
    run_pair("SHOW is_superuser", pg, hc, "SHOW is_superuser");
    run_pair("SHOW client_encoding", pg, hc, "SHOW client_encoding");
    run_pair("SHOW standard_conforming_strings", pg, hc, "SHOW standard_conforming_strings");
    run_pair("SHOW application_name", pg, hc, "SHOW application_name");
    run_pair("SHOW time_zone underscore -> 42704", pg, hc, "SHOW time_zone");

    /* 2. Extended PQexecParams on SHOW (text and binary result formats). */
    run_params("PQexecParams SHOW timezone", pg, hc, "SHOW timezone", 0);
    run_params("PQexecParams SHOW TIME ZONE", pg, hc, "SHOW TIME ZONE", 0);
    run_params("PQexecParams SHOW intervalstyle", pg, hc, "SHOW intervalstyle", 0);
    run_params("PQexecParams SHOW intervalstyle bin=1", pg, hc, "SHOW intervalstyle", 1);
    run_params("PQexecParams SHOW timezone bin=1", pg, hc, "SHOW timezone", 1);
    run_params("PQexecParams SHOW server_encoding", pg, hc, "SHOW server_encoding", 0);
    run_params("PQexecParams SHOW integer_datetimes", pg, hc, "SHOW integer_datetimes", 0);
    run_params("PQexecParams SHOW is_superuser", pg, hc, "SHOW is_superuser", 0);

    /* 3. Named prepared SHOW over wire protocol. */
    wire_show_pair("wire SHOW timezone", pg, hc, "g15_sh_tz", "SHOW timezone");
    wire_show_pair("wire SHOW intervalstyle", pg, hc, "g15_sh_is", "SHOW intervalstyle");

    /* 4. TimeZone SET / TIME ZONE / DEFAULT / RESET and 42704 on underscore. */
    run_show_sequence("SET TIME ZONE '+00:00'", pg, hc, "SET TIME ZONE '+00:00'", "SHOW timezone", "SHOW TIME ZONE");
    run_show_sequence("SET timezone='+00:00'", pg, hc, "SET timezone = '+00:00'", "SHOW TimeZone", NULL);
    run_show_sequence("SET timezone='utc'", pg, hc, "SET timezone = 'utc'", "SHOW timezone", NULL);
    run_show_sequence("SET TIME ZONE DEFAULT", pg, hc, "SET TIME ZONE DEFAULT", "SHOW timezone", NULL);
    run_show_sequence("SET timezone TO DEFAULT", pg, hc, "SET timezone TO DEFAULT", "SHOW timezone", NULL);
    run_show_sequence("SET timezone = DEFAULT", pg, hc, "SET timezone = DEFAULT", "SHOW timezone", NULL);
    run_show_sequence("SET timezone='UTC' then RESET", pg, hc, "SET timezone = 'UTC'", "SHOW timezone", NULL);
    run_pair("RESET timezone", pg, hc, "RESET timezone");
    run_pair("SHOW timezone after RESET", pg, hc, "SHOW timezone");
    run_pair("SET time_zone underscore -> 42704", pg, hc, "SET time_zone = 'UTC'");
    run_pair("RESET time_zone underscore -> 42704", pg, hc, "RESET time_zone");

    /* 5. IntervalStyle values, DEFAULT keyword vs quoted string, 22023 validation. */
    run_show_sequence("intervalstyle iso_8601", pg, hc, "SET intervalstyle = 'iso_8601'", "SHOW intervalstyle", NULL);
    run_show_sequence("intervalstyle sql_standard", pg, hc, "SET intervalstyle TO 'sql_standard'", "SHOW IntervalStyle", NULL);
    run_show_sequence("intervalstyle postgres_verbose", pg, hc, "SET SESSION intervalstyle = 'postgres_verbose'", "SHOW intervalstyle", NULL);
    run_show_sequence("intervalstyle POSTGRES case norm", pg, hc, "SET intervalstyle = 'POSTGRES'", "SHOW intervalstyle", NULL);
    run_show_sequence("intervalstyle TO DEFAULT", pg, hc, "SET intervalstyle TO DEFAULT", "SHOW intervalstyle", NULL);
    run_show_sequence("intervalstyle = DEFAULT", pg, hc, "SET intervalstyle = DEFAULT", "SHOW intervalstyle", NULL);
    run_pair("intervalstyle 'default' quoted -> 22023", pg, hc, "SET intervalstyle = 'default'");
    run_pair("intervalstyle 'bogus' -> 22023", pg, hc, "SET intervalstyle = 'bogus_style'");
    run_pair("intervalstyle unchanged after 22023", pg, hc, "SHOW intervalstyle");
    run_pair("RESET intervalstyle", pg, hc, "RESET intervalstyle");

    /* 6. Read-only fixed GUC SET/RESET 55P02 (even setting to current value) and RESET ALL. */
    const char *ro_sqls[] = {
        "SET server_encoding = 'UTF8'", "SET server_encoding = 'LATIN1'", "RESET server_encoding",
        "SET integer_datetimes = on", "SET integer_datetimes = off", "RESET integer_datetimes",
        "SET is_superuser = off", "SET is_superuser = on", "RESET is_superuser",
    };
    for (int i = 0; i < 9; i++) run_pair(ro_sqls[i], pg, hc, ro_sqls[i]);
    run_pair("SHOW server_encoding unchanged", pg, hc, "SHOW server_encoding");
    run_pair("SHOW integer_datetimes unchanged", pg, hc, "SHOW integer_datetimes");
    run_pair("SHOW is_superuser unchanged", pg, hc, "SHOW is_superuser");
    run_pair("RESET ALL ignores read-only GUCs", pg, hc, "RESET ALL");

    /* 7. SET LOCAL outside transaction block (SET tag no-op + session unchanged). */
    run_pair("SET LOCAL intervalstyle outside tx", pg, hc, "SET LOCAL intervalstyle = 'iso_8601'");
    run_pair("intervalstyle unchanged after outside SET LOCAL", pg, hc, "SHOW intervalstyle");
    run_pair("SET LOCAL timezone outside tx", pg, hc, "SET LOCAL timezone = '+00:00'");
    run_pair("timezone unchanged after outside SET LOCAL", pg, hc, "SHOW timezone");

    /* 8. Transactional GUC semantics: plain SET, SET LOCAL commit reversion, ROLLBACK. */
    run_pair("base SET timezone +00:00", pg, hc, "SET timezone = '+00:00'");
    run_pair("base SET intervalstyle iso_8601", pg, hc, "SET intervalstyle = 'iso_8601'");
    run_pair("tx1 BEGIN", pg, hc, "BEGIN");
    run_pair("tx1 SET timezone UTC", pg, hc, "SET timezone = 'UTC'");
    run_pair("tx1 SET LOCAL intervalstyle sql_standard", pg, hc, "SET LOCAL intervalstyle = 'sql_standard'");
    run_pair("tx1 SET LOCAL timezone +00:00", pg, hc, "SET LOCAL timezone = '+00:00'");
    run_pair("tx1 SHOW timezone", pg, hc, "SHOW timezone");
    run_pair("tx1 SHOW intervalstyle", pg, hc, "SHOW intervalstyle");
    run_pair("tx1 COMMIT", pg, hc, "COMMIT");
    run_pair("after tx1 SHOW timezone", pg, hc, "SHOW timezone");
    run_pair("after tx1 SHOW intervalstyle", pg, hc, "SHOW intervalstyle");

    run_pair("tx2 BEGIN", pg, hc, "BEGIN");
    run_pair("tx2 SET intervalstyle postgres_verbose", pg, hc, "SET intervalstyle = 'postgres_verbose'");
    run_pair("tx2 SET timezone UTC", pg, hc, "SET timezone = 'UTC'");
    run_pair("tx2 ROLLBACK", pg, hc, "ROLLBACK");
    run_pair("after tx2 SHOW intervalstyle", pg, hc, "SHOW intervalstyle");
    run_pair("after tx2 SHOW timezone", pg, hc, "SHOW timezone");

    /* 9. Savepoints snapshot/restore and recovery from failed savepoint work. */
    run_pair("sp BEGIN", pg, hc, "BEGIN");
    run_pair("sp SAVEPOINT s1", pg, hc, "SAVEPOINT s1");
    run_pair("sp SET intervalstyle sql_standard", pg, hc, "SET intervalstyle = 'sql_standard'");
    run_pair("sp SET LOCAL timezone +00:00", pg, hc, "SET LOCAL timezone = '+00:00'");
    run_pair("sp ROLLBACK TO SAVEPOINT s1", pg, hc, "ROLLBACK TO SAVEPOINT s1");
    run_pair("sp after ROLLBACK TO SHOW timezone", pg, hc, "SHOW timezone");
    run_pair("sp after ROLLBACK TO SHOW intervalstyle", pg, hc, "SHOW intervalstyle");
    run_pair("sp error 22023 after savepoint", pg, hc, "SET intervalstyle = 'not_a_style'");
    run_pair("sp failed tx 25P02 on SHOW", pg, hc, "SHOW intervalstyle");
    run_pair("sp recovery ROLLBACK TO s1", pg, hc, "ROLLBACK TO s1");
    run_pair("sp after recovery SHOW intervalstyle", pg, hc, "SHOW intervalstyle");
    run_pair("sp RELEASE s1", pg, hc, "RELEASE s1");
    run_pair("sp COMMIT", pg, hc, "COMMIT");
    run_pair("sp after COMMIT SHOW intervalstyle", pg, hc, "SHOW intervalstyle");

    /* 10. Failed transaction 25P02 and ROLLBACK / COMMIT-as-ROLLBACK recovery. */
    run_pair("ft BEGIN", pg, hc, "BEGIN");
    run_pair("ft read-only SET 55P02 aborts tx", pg, hc, "SET is_superuser = off");
    run_pair("ft SHOW timezone 25P02", pg, hc, "SHOW timezone");
    run_pair("ft SHOW intervalstyle 25P02", pg, hc, "SHOW intervalstyle");
    run_pair("ft SET timezone 25P02", pg, hc, "SET timezone = 'UTC'");
    run_pair("ft SET intervalstyle 25P02", pg, hc, "SET intervalstyle = 'iso_8601'");
    run_pair("ft RESET intervalstyle 25P02", pg, hc, "RESET intervalstyle");
    run_pair("ft ROLLBACK", pg, hc, "ROLLBACK");
    run_pair("after ft SHOW timezone", pg, hc, "SHOW timezone");
    run_pair("after ft SHOW intervalstyle", pg, hc, "SHOW intervalstyle");

    run_pair("ft2 BEGIN", pg, hc, "BEGIN");
    run_pair("ft2 bad intervalstyle 22023", pg, hc, "SET intervalstyle = 'bad2'");
    run_pair("ft2 COMMIT returns ROLLBACK tag", pg, hc, "COMMIT");
    run_pair("after ft2 SHOW intervalstyle", pg, hc, "SHOW intervalstyle");

    /* 11. RESET ALL / DISCARD ALL transactional behavior and in-tx rejections. */
    run_pair("ra BEGIN", pg, hc, "BEGIN");
    run_pair("ra SET timezone +00:00", pg, hc, "SET timezone = '+00:00'");
    run_pair("ra SET intervalstyle iso_8601", pg, hc, "SET intervalstyle = 'iso_8601'");
    run_pair("ra RESET ALL in tx", pg, hc, "RESET ALL");
    run_pair("ra SHOW timezone in tx", pg, hc, "SHOW timezone");
    run_pair("ra COMMIT", pg, hc, "COMMIT");
    run_pair("ra after COMMIT SHOW intervalstyle", pg, hc, "SHOW intervalstyle");

    run_pair("ra2 BEGIN", pg, hc, "BEGIN");
    run_pair("ra2 SET timezone +00:00", pg, hc, "SET timezone = '+00:00'");
    run_pair("ra2 SET intervalstyle iso_8601", pg, hc, "SET intervalstyle = 'iso_8601'");
    run_pair("ra2 RESET ALL in tx", pg, hc, "RESET ALL");
    run_pair("ra2 ROLLBACK", pg, hc, "ROLLBACK");
    run_pair("ra2 after ROLLBACK SHOW intervalstyle", pg, hc, "SHOW intervalstyle");

    run_pair("da BEGIN", pg, hc, "BEGIN");
    run_pair("da DISCARD ALL in tx -> 25001", pg, hc, "DISCARD ALL");
    run_pair("da ROLLBACK after 25001", pg, hc, "ROLLBACK");
    run_pair("da SET timezone +00:00", pg, hc, "SET timezone = '+00:00'");
    run_pair("da SET intervalstyle sql_standard", pg, hc, "SET intervalstyle = 'sql_standard'");
    run_pair("da DISCARD ALL outside tx", pg, hc, "DISCARD ALL");
    run_pair("da after DISCARD ALL SHOW timezone", pg, hc, "SHOW timezone");
    run_pair("da after DISCARD ALL SHOW intervalstyle", pg, hc, "SHOW intervalstyle");

    /* 12. Extended PQexecParams SET/RESET pipeline commit and error rollback at Sync. */
    run_params("ext SET timezone='+00:00'", pg, hc, "SET timezone = '+00:00'", 0);
    run_pair("after ext SET SHOW timezone", pg, hc, "SHOW timezone");
    run_params("ext SET intervalstyle='iso_8601'", pg, hc, "SET intervalstyle = 'iso_8601'", 0);
    run_pair("after ext SET SHOW intervalstyle", pg, hc, "SHOW intervalstyle");
    run_params("ext SET intervalstyle bad -> 22023", pg, hc, "SET intervalstyle = 'ext_bad'", 0);
    run_pair("after ext failed SET SHOW intervalstyle unchanged", pg, hc, "SHOW intervalstyle");
    run_params("ext RESET ALL", pg, hc, "RESET ALL", 0);
    run_pair("after ext RESET ALL SHOW timezone", pg, hc, "SHOW timezone");
    run_pair("after ext RESET ALL SHOW intervalstyle", pg, hc, "SHOW intervalstyle");

    /* Explicitly asserted expected divergences (2): non-UTC time zone names outside HC UTC subset. */
    {
        const char *tz_divs[2] = { "SET TIME ZONE 'America/New_York'", "SET TIME ZONE 'Europe/London'" };
        const char *expect_tz[2] = { "America/New_York", "Europe/London" };
        for (int i = 0; i < 2; i++) {
            PGresult *a = PQexec(pg, tz_divs[i]);
            PGresult *b = PQexec(hc, tz_divs[i]);
            int pg_ok = PQresultStatus(a) == PGRES_COMMAND_OK && strcmp(PQcmdStatus(a), "SET") == 0;
            int hc_rej = PQresultStatus(b) == PGRES_FATAL_ERROR && strcmp(sqlstate_of(b), "0A000") == 0;
            int ps_div_ok = ps_same(pg, hc, "TimeZone") ? 0 : 1; /* PG TZ changed; HC TZ stayed UTC */
            PQclear(a); PQclear(b);

            PGresult *sa = PQexec(pg, "SHOW timezone");
            PGresult *sb = PQexec(hc, "SHOW timezone");
            int show_ok = PQresultStatus(sa) == PGRES_TUPLES_OK && PQresultStatus(sb) == PGRES_TUPLES_OK &&
                          strcmp(PQgetvalue(sa, 0, 0), expect_tz[i]) == 0 && strcmp(PQgetvalue(sb, 0, 0), "UTC") == 0;
            PQclear(sa); PQclear(sb);
            PQclear(PQexec(hc, "SELECT 1"));
            expected_divergences++;
            if (!(pg_ok && hc_rej && ps_div_ok && show_ok)) {
                printf("EXPECTED_DIVERGENCE_FAIL tz[%d] PGok=%d HCrej=%d psdiff=%d show=%d\n", i, pg_ok, hc_rej, ps_div_ok, show_ok);
                failures++;
            }
            /* Restore PG TimeZone to UTC so shared end state is UTC on both. */
            run_pair("restore PG timezone to UTC", pg, hc, "SET TIME ZONE 'UTC'");
        }
    }

    PQfinish(pg); PQfinish(hc);
    printf("GUC_EXT_DIFF_SUMMARY strict_cases=%d expected_divergences=%d failures=%d\n", strict_cases, expected_divergences, failures);
    if (failures > 0) { printf("GUC_EXT_DIFF_FAILED failures=%d\n", failures); return 1; }
    printf("GUC_EXT_DIFF_OK strict_cases=%d expected_divergences=%d\n", strict_cases, expected_divergences);
    return 0;
}
