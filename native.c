/* The C the relay needs: libsecp256k1's BIP-340 verification, libpq, the peer
   address and exit on SIGTERM. Everything above these calls is Blood. A Blood
   slice crosses as (pointer, length). */
#include <arpa/inet.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include <postgresql/libpq-fe.h>
#include <secp256k1.h>
#include <secp256k1_extrakeys.h>
#include <secp256k1_schnorrsig.h>

static void on_term(int sig) { (void)sig; _exit(0); }

/* As PID 1 in a container the default action of SIGTERM is to do nothing. */
void bn_init(void) {
    signal(SIGTERM, on_term);
    signal(SIGINT, on_term);
    signal(SIGPIPE, SIG_IGN);
}

/* The peer's address as text (an IPv4-mapped address as plain IPv4); returns
   its length, or 0 when unknown. */
int64_t bn_peer(int32_t fd, uint8_t *out, size_t cap) {
    struct sockaddr_storage a;
    socklen_t len = sizeof a;
    char s[INET6_ADDRSTRLEN];
    const void *ip;
    int family;
    if (getpeername(fd, (struct sockaddr *)&a, &len) < 0) return 0;
    if (a.ss_family == AF_INET) {
        family = AF_INET;
        ip = &((struct sockaddr_in *)&a)->sin_addr;
    } else if (a.ss_family == AF_INET6) {
        const struct in6_addr *v6 = &((struct sockaddr_in6 *)&a)->sin6_addr;
        int mapped = IN6_IS_ADDR_V4MAPPED(v6);
        family = mapped ? AF_INET : AF_INET6;
        ip = mapped ? (const void *)&v6->s6_addr[12] : (const void *)v6;
    } else {
        return 0;
    }
    if (!inet_ntop(family, ip, s, sizeof s)) return 0;
    size_t n = strlen(s);
    if (n > cap) return 0;
    memcpy(out, s, n);
    return (int64_t)n;
}

/* ---- BIP-340 ---- */

static secp256k1_context *secp;

int32_t bn_schnorr_verify(const uint8_t *sig, size_t ns, const uint8_t *msg, size_t nm, const uint8_t *pubkey, size_t np) {
    if (ns != 64 || nm != 32 || np != 32) return 0;
    if (!secp) secp = secp256k1_context_create(SECP256K1_CONTEXT_NONE);
    secp256k1_xonly_pubkey pk;
    if (!secp256k1_xonly_pubkey_parse(secp, &pk, pubkey)) return 0;
    return secp256k1_schnorrsig_verify(secp, sig, msg, 32, &pk);
}

/* ---- PostgreSQL ---- */

static PGconn *db;
static PGresult *res;
static char **params;
static int nparams, cap_params;

static char *cstr(const uint8_t *p, size_t n) {
    char *s = malloc(n + 1);
    if (!s) abort();
    if (n) memcpy(s, p, n);
    s[n] = 0;
    return s;
}

static void ignore_notice(void *arg, const char *msg) { (void)arg; (void)msg; }

int32_t bn_db_open(const uint8_t *url, size_t n) {
    char *u = cstr(url, n);
    db = PQconnectdb(u);
    free(u);
    PQsetNoticeProcessor(db, ignore_notice, NULL);
    return PQstatus(db) == CONNECTION_OK;
}

static void push_param(char *v) {
    if (nparams == cap_params) {
        cap_params = cap_params ? cap_params * 2 : 16;
        params = realloc(params, (size_t)cap_params * sizeof *params);
        if (!params) abort();
    }
    params[nparams++] = v;
}

/* Queue a text (or NULL) parameter for the next bn_db_exec. */
void bn_db_param(const uint8_t *v, size_t n) { push_param(cstr(v, n)); }
void bn_db_param_null(void) { push_param(NULL); }

/* Run a statement with the queued parameters: the row count of a query, the
   affected count of a command, or -1 on an error. */
int64_t bn_db_exec(const uint8_t *sql, size_t n) {
    if (PQstatus(db) != CONNECTION_OK) PQreset(db);
    char *q = cstr(sql, n);
    PQclear(res);
    res = PQexecParams(db, q, nparams, NULL, (const char *const *)params, NULL, NULL, 0);
    free(q);
    for (int i = 0; i < nparams; i++) free(params[i]);
    nparams = 0;
    switch (PQresultStatus(res)) {
    case PGRES_TUPLES_OK: return PQntuples(res);
    case PGRES_COMMAND_OK: return atoll(PQcmdTuples(res));
    default: return -1;
    }
}

/* Row r's first column, or for r = -1 the last error message. */
int64_t bn_db_len(int64_t r) {
    return r < 0 ? (int64_t)strlen(PQerrorMessage(db)) : PQgetlength(res, (int)r, 0);
}

void bn_db_copy(int64_t r, uint8_t *out, size_t n) {
    if (n) memcpy(out, r < 0 ? PQerrorMessage(db) : PQgetvalue(res, (int)r, 0), n);
}

/* Free the last result, so that a large one is not kept around. */
void bn_db_clear(void) { PQclear(res); res = NULL; }
