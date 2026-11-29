/*
 * The bot SDK (sdk/bot.h) and the template script (bots/template.c),
 * against a stand-in host: messages and commands arrive as `xprs.bot`
 * rows, answers leave through hal_bot_say, the web answers on http.done,
 * the database is a tiny table of one counter per person.
 *
 *   sh tests/native/run.sh
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../t_hello.c"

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
void hal_log(int32_t level, const char *m, uint32_t n)
{
    (void)level;
    if (g_logs_n < 16) snprintf(g_logs[g_logs_n++], sizeof g_logs[0], "%.*s", (int)n, m);
}
uint32_t hal_kv_get(const char *k, uint32_t kl, char *v, uint32_t c) { (void)k; (void)kl; (void)v; (void)c; return 0; }
int32_t hal_kv_set(const char *k, uint32_t kl, const char *v, uint32_t vl) { (void)k; (void)kl; (void)v; (void)vl; return 0; }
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

/* ── driving it ───────────────────────────────────────────────────────── */
static int g_fail;
#define CHECK(c, what) do { if (!(c)) { printf("FAIL: %s\n", what); g_fail++; } else printf("ok:   %s\n", what); } while (0)

static void host_msg(const char *json)
{
    snprintf(g_msgq[g_msg_n++], sizeof g_msgq[0], "%s", json);
    module_handle_event();
}

static void packet(const char *bot, const char *type, const char *id, const char *from,
                   const char *text, const char *fields)
{
    snprintf(g_evq[g_ev_n].t, sizeof g_evq[0].t, "xprs.bot");
    snprintf(g_evq[g_ev_n].d, sizeof g_evq[0].d,
             "{\"bot\":\"%s\",\"id\":\"%s\",\"type\":\"%s\",\"from\":\"%s\",\"sig\":\"verified\","
             "\"sealed\":false%s%s%s,\"fields\":[[\"t\",\"%s\"],[\"f\",\"%s\"]%s]}",
             bot, id, type, from, text ? ",\"text\":\"" : "", text ? text : "", text ? "\"" : "",
             type, from, fields);
    g_ev_n++;
    module_handle_event();
}

static const char *last(void) { return g_said_n ? g_said[g_said_n - 1] : ""; }

int main(void)
{
    module_init();
    packet("X2ME00", "message", "aaaaaa", "X1ANA0", "hello", "");
    CHECK(g_said_n == 0, "nothing is answered before the host says which bot this is");

    host_msg("{\"type\":\"bot.start\",\"call\":\"X2ME00\"}");
    CHECK(g_tables == 1 && g_logs_n == 1 && !strcmp(g_logs[0], "started"), "setup ran once, with the bot's database");
    CHECK(!strcmp(last(), "t:message f:X2ME00 d:X1ANA0 r:aaaaaa m:hello world, nice to meet you"),
          "what waited for the start is answered then, as a reply to it");
    host_msg("{\"type\":\"bot.start\",\"call\":\"X2ME00\"}");
    CHECK(g_tables == 1, "and only once");

    packet("X2ME00", "message", "bbbbbb", "X1ANA0", "hello", "");
    CHECK(!strcmp(last(), "t:message f:X2ME00 d:X1ANA0 r:bbbbbb m:hello world, you again"),
          "the bot's own database remembers the person");
    packet("X2ME00", "message", "dddddd", "X1ANA0", "/", "");
    CHECK(strstr(last(), "r:dddddd m:I know: /hello /weather /help") != 0, "a slash gets the menu");

    int before = g_said_n;
    packet("X2OTHR", "message", "eeeeee", "X1ANA0", "hello", "");
    CHECK(g_said_n == before, "a row for another bot is not this bot's");

    packet("X2ME00", "message", "ffffff", "X1BEA0", "/weather now", "");
    CHECK(g_http_open && !strcmp(g_http_url, "https://wttr.in/Lisbon?format=3"), "a web page is asked for");
    CHECK(g_said_n == before, "and nothing is said until it answers");
    CHECK(g_logs_n == 2 && !strcmp(g_logs[1],
              "on_message returned without an answer to a message from X1BEA0"),
          "the Log says on_message left it unanswered (who wrote, not their words)");
    host_msg("{\"type\":\"http.done\",\"id\":7}");
    CHECK(!strcmp(last(), "t:message f:X2ME00 d:X1BEA0 r:ffffff m:Lisbon: sunny +18C"),
          "its answer is the reply, to the right person and message");

    packet("X2ME00", "command", "111111", "X1ANA0", 0, ",[\"cmd\",\"hello\"]");
    CHECK(!strcmp(last(), "t:result f:X2ME00 d:X1ANA0 r:111111 code:200 m:hello world"), "a command gets a result");
    packet("X2ME00", "command", "222222", "X1ANA0", 0, ",[\"cmd\",\"door-open\"],[\"arg\",\"north\"]");
    CHECK(strstr(last(), "r:222222 code:404 m:unknown command, try help") != 0, "an unknown word is 404");

    host_msg("{\"type\":\"bot.stop\"}");
    CHECK(g_logs_n == 3 && !strcmp(g_logs[2], "stopped"), "on_stop runs when the host stops it");
    CHECK(module_tick_interval_ms() == 60000, "the clock is once a minute, no faster");

    printf(g_fail ? "\n%d FAILED\n" : "\nall passed\n", g_fail);
    return g_fail ? 1 : 0;
}
