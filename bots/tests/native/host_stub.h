/* The stand-in host for a bot script's native tests (test_script.c,
 * test_groups.c): answers leave through hal_bot_say, events and host
 * messages are queues, the web answers once, the database counts per
 * person, and a group act is remembered. Include after the script. */
/* ── the stand-in host ────────────────────────────────────────────────── */
static char g_said[16][1024];
static int g_said_n;
static char g_logs[16][256];
static int g_logs_n;
static struct { char t[48]; char d[4096]; } g_evq[8];
static int g_ev_n;
static char g_msgq[8][4096];
static int g_msg_n;
static char g_http_url[256];
static int g_http_open;
static struct { char who[16]; int n; } g_seen[8];
static int g_seen_n;
static char g_param[32];
static int g_tables;

int32_t hal_bot_say(const char *w, uint32_t n)
{
    if (g_said_n < 16) snprintf(g_said[g_said_n++], sizeof g_said[0], "%.*s", (int)n, w);
    return 0;
}
/* The last group request, and the answer the test set (ok by default). */
static char g_greq[512];
static const char *g_gans = "{\"ok\":true,\"group\":\"X5BRG0\"}";
int32_t hal_bot_group(const char *q, uint32_t n, char *o, uint32_t cap)
{
    snprintf(g_greq, sizeof g_greq, "%.*s", (int)n, q);
    uint32_t l = (uint32_t)strlen(g_gans);
    if (l > cap) return -(int32_t)l;
    memcpy(o, g_gans, l);
    return (int32_t)l;
}
void hal_log(int32_t level, const char *m, uint32_t n)
{
    (void)level;
    if (g_logs_n < 16) snprintf(g_logs[g_logs_n++], sizeof g_logs[0], "%.*s", (int)n, m);
}
uint32_t hal_kv_get(const char *k, uint32_t kl, char *v, uint32_t c) { (void)k; (void)kl; (void)v; (void)c; return 0; }
int32_t hal_kv_set(const char *k, uint32_t kl, const char *v, uint32_t vl) { (void)k; (void)kl; (void)v; (void)vl; return 0; }
uint32_t hal_i18n_get(const char *k, uint32_t kl, char *v, uint32_t c) { (void)k; (void)kl; (void)v; (void)c; return 0; }
int32_t hal_db_open(const char *p, uint32_t n) { (void)p; (void)n; return 1; }
static const char *quoted(const char *json)
{
    const char *a = strchr(json, '"');
    if (!a) return "";
    const char *b = strchr(a + 1, '"');
    snprintf(g_param, sizeof g_param, "%.*s", (int)(b - a - 1), a + 1);
    return g_param;
}
int32_t hal_db_exec(int32_t h, const char *sql, uint32_t sl, const char *pj, uint32_t pl)
{
    (void)h; (void)sl; (void)pl;
    if (strstr(sql, "create table")) { g_tables++; return 0; }
    const char *who = quoted(pj);
    for (int i = 0; i < g_seen_n; i++) if (!strcmp(g_seen[i].who, who)) { g_seen[i].n++; return 0; }
    snprintf(g_seen[g_seen_n].who, sizeof g_seen[0].who, "%s", who);
    g_seen[g_seen_n++].n = 1;
    return 0;
}
int32_t hal_db_query(int32_t h, const char *sql, uint32_t sl, const char *pj, uint32_t pl, char *out, uint32_t cap)
{
    (void)h; (void)sql; (void)sl; (void)pl;
    const char *who = quoted(pj);
    for (int i = 0; i < g_seen_n; i++)
        if (!strcmp(g_seen[i].who, who)) return snprintf(out, cap, "[{\"n\":%d}]", g_seen[i].n);
    return snprintf(out, cap, "[]");
}
int32_t hal_http_request2(int32_t m, const char *u, uint32_t ul, const char *h, uint32_t hl,
                          const char *b, uint32_t bl, int32_t t)
{
    (void)m; (void)h; (void)hl; (void)b; (void)bl; (void)t;
    snprintf(g_http_url, sizeof g_http_url, "%.*s", (int)ul, u);
    g_http_open = 1;
    return 7;
}
int32_t hal_http_poll(int32_t id) { (void)id; return 1; }
int32_t hal_http_status(int32_t id) { (void)id; return 200; }
static int g_body_read;
int32_t hal_http_read_response(int32_t id, char *buf, uint32_t cap)
{
    (void)id;
    if (g_body_read) return 0;
    g_body_read = 1;
    return snprintf(buf, cap, "Lisbon: sunny +18C");
}
void hal_http_free(int32_t id) { (void)id; g_http_open = 0; }
void hal_msg_send(const char *j, uint32_t n) { (void)j; (void)n; }
uint32_t hal_msg_recv(char *b, uint32_t cap)
{
    if (!g_msg_n) return 0;
    uint32_t l = (uint32_t)strlen(g_msgq[0]);
    if (l > cap) l = cap;
    memcpy(b, g_msgq[0], l);
    memmove(g_msgq, g_msgq + 1, sizeof g_msgq[0] * 7);
    g_msg_n--;
    return l;
}
int32_t hal_event_subscribe(const char *t, uint32_t n) { (void)t; (void)n; return 0; }
uint32_t hal_event_available(void) { return g_ev_n ? 1 : 0; }
uint32_t hal_event_recv(char *t, uint32_t tc, char *d, uint32_t dc)
{
    if (!g_ev_n) return 0;
    snprintf(t, tc, "%s", g_evq[0].t);
    uint32_t l = (uint32_t)strlen(g_evq[0].d);
    if (l > dc) l = dc;
    memcpy(d, g_evq[0].d, l);
    memmove(g_evq, g_evq + 1, sizeof g_evq[0] * 7);
    g_ev_n--;
    return l;
}

static char g_hidden[64];
static int g_hide_answer;
int32_t hal_xprs_group_moderate(const char *g, uint32_t gl, const char *t, uint32_t tl,
                                const char *x, uint32_t xl, uint32_t kind)
{
    (void)x; (void)xl;
    if (g_hide_answer == 0) snprintf(g_hidden, sizeof g_hidden, "%.*s %.*s %u", (int)gl, g, (int)tl, t, kind);
    return g_hide_answer;
}
