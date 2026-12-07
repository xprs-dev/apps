/*
 * Native test of the Bots wapp: the real main.c against a stand-in host
 * (docs/architecture.md 6). The host here keeps a list of bots, a key-value
 * store, an event queue and a message queue, and records what the wapp says.
 *
 *   sh tests/native/run.sh
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int32_t module_init(void);
int32_t module_handle_event(void);

/* ── the stand-in host ────────────────────────────────────────────────── */
static char g_list[2048] = "[]";
static char g_last_req[40000];
static char g_said[32][1024];
static int g_said_n;
static char g_ui[64][40000];
static int g_ui_n;
static struct { char k[40]; char v[16384]; } g_kv[32];
static int g_kv_n;
static struct { char t[48]; char d[8192]; } g_evq[8];
static int g_ev_n;
static char g_msgq[8][40000];
static int g_msg_n;

int32_t hal_ui_attached(void) { return 1; }
uint32_t hal_i18n_get(const char *k, uint32_t kl, char *v, uint32_t c) { (void)k; (void)kl; (void)v; (void)c; return 0; }
static char g_xmsg_to[16], g_xmsg_text[256];
static int g_subs_msg;
/* The one door: the person and the words, read back out of the ask. */
static void jfield(const char *j, const char *k, char *o, unsigned cap)
{
    char key[24]; snprintf(key, sizeof key, "\"%s\":\"", k);
    const char *p = strstr(j, key); o[0] = 0;
    if (!p) return;
    p += strlen(key);
    unsigned n = 0;
    while (*p && *p != '"' && n + 1 < cap) { if (*p == '\\' && p[1]) p++; o[n++] = *p++; }
    o[n] = 0;
}
int32_t hal_xprs_post(const char *j, uint32_t l, char *id, uint32_t cap)
{
    char js[1000]; snprintf(js, sizeof js, "%.*s", (int)l, j);
    jfield(js, "to", g_xmsg_to, sizeof g_xmsg_to);
    jfield(js, "text", g_xmsg_text, sizeof g_xmsg_text);
    snprintf(id, cap, "abc123");
    return 1;
}
int32_t hal_event_unsubscribe(const char *t, uint32_t n)
{
    if (n == 12 && !memcmp(t, "xprs.message", 12)) g_subs_msg = 0;
    return 0;
}
uint64_t hal_time_epoch(void) { return 1795900000ull; }

/* The owner's People list and who was heard, as the host hands them. */
int32_t hal_people_find(const char *tag, uint32_t tl, const char *q, uint32_t ql, char *out, uint32_t cap)
{
    (void)tag; (void)tl;
    const char *all = "[{\"id\":\"X1TAXA\",\"ids\":[\"MT1A2B3C4D\",\"X1RUI9\"],\"nick\":\"Rui\","
                      "\"place\":{\"lat\":45.6,\"lon\":0.1,\"r\":5}},"
                      "{\"id\":\"X1ZZ00\",\"ids\":[\"MTFFFF0000\"],\"nick\":\"Only on Meshtastic\"}]";
    const char *rui = "[{\"id\":\"X1TAXA\",\"ids\":[\"MT1A2B3C4D\",\"X1RUI9\"],\"nick\":\"Rui\"}]";
    const char *s = ql ? (q[0] == 'r' || q[0] == 'R' ? rui : "[]") : all;
    uint32_t l = (uint32_t)strlen(s);
    if (l > cap) return -2;
    memcpy(out, s, l);
    return (int32_t)l;
}

int32_t hal_xprs_stations(char *out, uint32_t cap)
{
    const char *s = "[{\"title\":\"Heard over the air (3)\",\"items\":["
                    "{\"id\":\"X1EFGH\",\"title\":\"Ana\",\"subtitle\":\"seen 5s ago\",\"tags\":[\"LAN\"],\"kind\":\"user\"},"
                    "{\"id\":\"X3RLY7\",\"title\":\"X3RLY7\",\"kind\":\"station\"},"
                    "{\"id\":\"X1RUI9\",\"title\":\"X1RUI9\",\"kind\":\"user\"}]}]";
    uint32_t l = (uint32_t)strlen(s);
    if (l > cap) return -2;
    memcpy(out, s, l);
    return (int32_t)l;
}

static int g_approved;
static char g_usage_extra[6144];  /* the figures the host reports */          /* the owner said yes to what the script uses */
uint32_t hal_kv_get(const char *k, uint32_t kl, char *v, uint32_t cap);
int32_t hal_kv_set(const char *k, uint32_t kl, const char *v, uint32_t vl);

/* The string under "key" in a request, unescaped. */
static void jstr(const char *j, const char *key, char *out, size_t cap)
{
    char pat[24];
    size_t o = 0;
    snprintf(pat, sizeof pat, "\"%s\":\"", key);
    const char *p = strstr(j, pat);
    out[0] = 0;
    if (!p) return;
    for (p += strlen(pat); *p && *p != '"' && o + 1 < cap; p++) {
        if (*p == '\\' && p[1]) {
            p++;
            out[o++] = *p == 'n' ? '\n' : *p == 't' ? '\t' : *p;
        } else {
            out[o++] = *p;
        }
    }
    out[o] = 0;
}

/* The host keeps a bot's own keys in the bot (BotStore): here as
 * "bot.<call>.<key>" in the stand-in KV. A build keeps its source as the
 * draft, and as the source built once it built (built_ok). */
static char g_building_src[16384], g_building_call[16];
static int bot_keys(const char *req, char *out, uint32_t cap, int32_t *ret)
{
    int get = strstr(req, "\"op\":\"get\"") != 0, set = strstr(req, "\"op\":\"set\"") != 0;
    int build = strstr(req, "\"op\":\"build\"") != 0;
    if (!get && !set && !build) return 0;
    char call[16], key[16], k[48];
    static char v[16384];
    jstr(req, "call", call, sizeof call);
    if (build) strcpy(key, "draft"); else jstr(req, "key", key, sizeof key);
    snprintf(k, sizeof k, "bot.%s.%s", call, key);
    if (get) { *ret = (int32_t)hal_kv_get(k, (uint32_t)strlen(k), out, cap); return 1; }
    jstr(req, build ? "source" : "value", v, sizeof v);
    hal_kv_set(k, (uint32_t)strlen(k), v, (uint32_t)strlen(v));
    if (build) {
        snprintf(g_building_src, sizeof g_building_src, "%s", v);
        snprintf(g_building_call, sizeof g_building_call, "%s", call);
        return 0; /* the request is still recorded */
    }
    *ret = 0;
    return 1;
}

int32_t hal_bots(const char *req, uint32_t n, char *out, uint32_t cap)
{
    {
        int32_t r;
        if (bot_keys(req, out, cap, &r)) return r;
    }
    if (strstr(req, "\"op\":\"approve\"")) g_approved = 1;
    /* As the host: a rebuild using the same things stays approved. */
    if (strstr(req, "\"usage\"")) {
        static char u[8192];
        snprintf(u, sizeof u, "{\"script\":true,\"approved\":%s,\"uses\":[\"web\"]%s}",
                 g_approved ? "true" : "false", g_usage_extra);
        uint32_t l = (uint32_t)strlen(u);
        if (l > cap) return -(int32_t)l;
        memcpy(out, u, l);
        return (int32_t)l;
    }
    if (strstr(req, "\"list\"")) {
        uint32_t l = (uint32_t)strlen(g_list);
        if (l > cap) return -(int32_t)l;
        memcpy(out, g_list, l);
        return (int32_t)l;
    }
    snprintf(g_last_req, sizeof g_last_req, "%.*s", (int)n, req);
    return 0;
}

int32_t hal_bot_say(const char *w, uint32_t n)
{
    if (g_said_n < 32) snprintf(g_said[g_said_n++], sizeof g_said[0], "%.*s", (int)n, w);
    return 0;
}

uint32_t hal_kv_get(const char *k, uint32_t kl, char *v, uint32_t cap)
{
    for (int i = 0; i < g_kv_n; i++)
        if (strlen(g_kv[i].k) == kl && !memcmp(g_kv[i].k, k, kl)) {
            uint32_t l = (uint32_t)strlen(g_kv[i].v);
            if (l > cap) l = cap;
            memcpy(v, g_kv[i].v, l);
            return l;
        }
    return 0;
}

int32_t hal_kv_set(const char *k, uint32_t kl, const char *v, uint32_t vl)
{
    int i;
    for (i = 0; i < g_kv_n; i++)
        if (strlen(g_kv[i].k) == kl && !memcmp(g_kv[i].k, k, kl)) break;
    if (i == g_kv_n) { g_kv_n++; snprintf(g_kv[i].k, sizeof g_kv[i].k, "%.*s", (int)kl, k); }
    snprintf(g_kv[i].v, sizeof g_kv[i].v, "%.*s", (int)vl, v);
    return 0;
}

void hal_msg_send(const char *j, uint32_t n)
{
    if (g_ui_n < 64) snprintf(g_ui[g_ui_n++], sizeof g_ui[0], "%.*s", (int)n, j);
}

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

int32_t hal_event_subscribe(const char *t, uint32_t n)
{
    if (n == 12 && !memcmp(t, "xprs.message", 12)) g_subs_msg = 1;
    return 0;
}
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

static void event(const char *topic, const char *data)
{
    /* As the host: a build that succeeded keeps its source with its module. */
    if (strstr(data, "\"build\"") && strstr(data, "\"ok\":true") && g_building_call[0]) {
        char k[48];
        snprintf(k, sizeof k, "bot.%s.source", g_building_call);
        hal_kv_set(k, (uint32_t)strlen(k), g_building_src, (uint32_t)strlen(g_building_src));
    }
    snprintf(g_evq[g_ev_n].t, sizeof g_evq[0].t, "%s", topic);
    snprintf(g_evq[g_ev_n].d, sizeof g_evq[0].d, "%s", data);
    g_ev_n++;
    module_handle_event();
}

static void message(const char *json)
{
    snprintf(g_msgq[g_msg_n++], sizeof g_msgq[0], "%s", json);
    module_handle_event();
}

static int ui_has(const char *needle)
{
    for (int i = 0; i < g_ui_n; i++) if (strstr(g_ui[i], needle)) return 1;
    return 0;
}


int main(void)
{
    module_init();
    CHECK(ui_has("\"field\":\"bots\",\"sections\":[]"), "no bots: an empty list is drawn");

    /* New bot: the wapp asks the core, and opens its script. */
    message("{\"command\":\"new_bot\"}");
    CHECK(strstr(g_last_req, "\"op\":\"create\""), "New bot asks the core to create one");
    strcpy(g_list, "[{\"call\":\"X2WX7K\",\"nick\":\"bot\",\"about\":\"\",\"on\":false,"
                   "\"allow\":\"owner\",\"perHour\":30}]");
    event("core.bots", "{\"bots\":1}");
    CHECK(ui_has("\"id\":\"X2WX7K\"") && ui_has("\"tags\":[\"stopped\"]"), "the list shows it, stopped");
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"Script\"") && ui_has("void on_message(msg_t *m)"),
          "a new bot opens in the script editor, with a template");
    CHECK(ui_has("Not built yet") && ui_has("it is built and run first"), "which says it is not built yet");

    /* Back: its page, which is its figures. */
    g_ui_n = 0;
    message("{\"command\":\"screen_closed\"}");
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"Bot\",\"title\":\"bot\""), "back is the bot's page");
    CHECK(ui_has("\"field\":\"l_cards\"") && ui_has("\"label\":\"Messages today\""), "its figures");
    CHECK(!ui_has("Answers with") && !ui_has("Runs a script") && !ui_has("Commands today"),
          "and nothing about ways of answering");

    /* Edit: about it, and who. */
    g_ui_n = 0;
    message("{\"command\":\"b_edit\"}");
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"Edit\""), "Edit opens on its own icon");
    CHECK(ui_has("\"field\":\"b_who\",\"value\":\"all\"") && ui_has("\"field\":\"e_people__hidden\",\"value\":true"),
          "answering anybody, with no people to show");
    CHECK(!ui_has("b_mode") && !ui_has("b_rules") && !ui_has("b_prompt"), "no replies, no AI: a bot is its script");
    g_ui_n = 0;
    message("{\"command\":\"e_who\",\"fields\":{\"b_who\":\"list\"}}");
    CHECK(ui_has("\"field\":\"e_people__hidden\",\"value\":false"), "choosing Chosen shows the people at once");
    g_ui_n = 0;
    message("{\"command\":\"e_save\",\"fields\":{\"b_nick\":\"Weather station of the valley\",\"b_about\":\"Says \\\"rain\\\"\","
            "\"b_who\":\"owner\",\"b_reach\":\"local\"}}");
    CHECK(strstr(g_last_req, "\"nick\":\"Weather station of the v\""), "Save sends the name, cut to 24 characters");
    CHECK(ui_has("A name is at most 24 characters"), "and says it was cut");
    CHECK(strstr(g_last_req, "\"about\":\"Says \\\"rain\\\"\""), "a quote in a field survives");
    CHECK(strstr(g_last_req, "\"talk\":\"owner\"") && strstr(g_last_req, "\"allow\":\"owner\""),
          "one answer to who: it answers and takes commands from the same people");
    CHECK(strstr(g_last_req, "\"reach\":\"local\""), "and where it is heard goes to the core");
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"Bot\""), "back on its figures");
    message("{\"command\":\"b_edit\"}");
    message("{\"command\":\"e_save\",\"fields\":{\"b_nick\":\"Weather\",\"b_about\":\"\",\"b_who\":\"all\",\"b_reach\":\"local\"}}");
    CHECK(strstr(g_last_req, "\"talk\":\"all\"") && strstr(g_last_req, "\"allow\":\"all\""), "Anybody is anybody, for both");

    message("{\"command\":\"b_start\"}");
    CHECK(strstr(g_last_req, "\"on\":true"), "Start switches it on in the core");
    strcpy(g_list, "[{\"call\":\"X2WX7K\",\"nick\":\"Weather\",\"about\":\"\",\"on\":true,"
                   "\"allow\":\"all\",\"talk\":\"all\",\"reach\":\"local\",\"perHour\":30}]");
    event("core.bots", "{\"bots\":1}");
    CHECK(ui_has("\"tags\":[\"running\"]"), "the list shows it running");

    /* The figures are the host's (it sees every packet, open or not): the
     * page draws them, and redraws when the host says it counted one. */
    strcpy(g_usage_extra, ",\"in\":14,\"inToday\":3,\"out\":9,\"outToday\":2,"
           "\"week\":[0,0,0,1,0,5,4],\"people\":[\"X1ABCD\",\"X1EFGH\",\"X1RUI9\",\"X1ZZZZ\"],"
           "\"peopleToday\":[\"X1ABCD\",\"X1EFGH\"],\"calls\":30,\"ms\":90,\"worstMs\":12,"
           "\"errors\":0,\"recent\":[{\"ts\":1795899700,\"from\":\"X1EFGH\",\"text\":\"will it rain tomorrow?\"},"
           "{\"ts\":1795896400,\"from\":\"X1ABCD\",\"text\":\"/forecast\"}]");
    g_ui_n = 0;
    event("core.bots", "{\"usage\":\"X2WX7K\"}");
    CHECK(ui_has("\"label\":\"Messages today\",\"value\":\"3\"") && ui_has("\"hint\":\"14 all time"),
          "the host's count of messages is drawn when it says it counted one");
    CHECK(ui_has("\"spark\":[0,0,0,1,0,5,4,3]"), "with the week's trend");
    CHECK(ui_has("\"label\":\"Answers today\",\"value\":\"2\"") && ui_has("\"label\":\"People today\",\"value\":\"2\"")
          && ui_has("\"hint\":\"4 all time\""), "answers and people too");
    CHECK(ui_has("\"label\":\"Script time\",\"value\":\"3\""), "and what a run costs");
    CHECK(!ui_has("\"field\":\"bots\""), "a count redraws the figures, not the list");
    g_ui_n = 0;
    message("{\"command\":\"b_logs\"}");
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"Log\"") &&
          ui_has("\"label\":\"X1EFGH - 5 min ago\",\"value\":\"will it rain tomorrow?\"") &&
          ui_has("\"label\":\"X1ABCD - 1 h ago\",\"value\":\"/forecast\""),
          "the messages screen lists what people wrote, newest first, with when");
    g_ui_n = 0;
    message("{\"command\":\"screen_closed\"}");
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"Bot\""), "back returns to the bot's figures");

    /* Every card opens a panel of its own with the details behind it. */
    CHECK(ui_has("\"id\":\"msg\"") && ui_has("\"tap\":true"), "the cards can be tapped");
    strcat(g_usage_extra, ",\"weekOut\":[0,0,0,1,0,2,3],\"answers\":[{\"ts\":1795899820,\"to\":\"X1EFGH\","
           "\"text\":\"Sunny, 21 C\"}],\"peopleN\":4,\"peopleTodayN\":2,"
           "\"who\":[{\"c\":\"X1EFGH\",\"n\":7,\"f\":1795850000,\"l\":1795899700},"
           "{\"c\":\"X1ABCD\",\"n\":3,\"f\":1795000000,\"l\":1795896400},"
           "{\"c\":\"X1RUI9\",\"n\":1,\"f\":1794000000,\"l\":1794000000},"
           "{\"c\":\"X1ZZZZ\",\"n\":0,\"f\":0,\"l\":0}],"
           "\"runs\":[20,6,3,1,0],\"worstAt\":1795896400,\"starts\":2,\"startedAt\":1795899000,"
           "\"builds\":5,\"builtAt\":1795898990,\"lastBuild\":\"built in 800 ms\","
           "\"stops\":1,\"errorsToday\":1,\"errorLog\":[{\"ts\":1795899400,"
           "\"text\":\"Runtime error in on_message: out of bounds memory access\"}]");
    g_ui_n = 0;
    message("{\"command\":\"l_cards_tap\",\"l_cards_id\":\"msg\"}");
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"Received\""), "Messages opens its panel");
    CHECK(ui_has("\"label\":\"Last 8 days\",\"value\":\"13\"") &&
              ui_has("\"label\":\"Busiest day\",\"value\":\"5\",\"hint\":\"Thu 26 Nov\""),
          "with the last 8 days and the busiest of them");
    CHECK(ui_has("\"field\":\"r_days\"") && ui_has("\"label\":\"Yesterday\",\"value\":\"4\"") &&
              ui_has("\"label\":\"Thu 26 Nov\",\"value\":\"5\"") && ui_has("\"progress\":1}") &&
              ui_has("\"progress\":0.800}"),
          "each day with a bar against the busiest");
    CHECK(ui_has("\"field\":\"r_recent\"") && ui_has("will it rain tomorrow?"), "and the latest messages");
    g_ui_n = 0;
    message("{\"command\":\"screen_closed\"}");
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"Bot\""), "back from a panel is the bot's page");

    g_ui_n = 0;
    message("{\"command\":\"l_cards_tap\",\"l_cards_id\":\"out\"}");
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"Answers\"") &&
              ui_has("\"label\":\"Answered\",\"value\":\"64%\",\"hint\":\"9 answers to 14 messages\"") &&
              ui_has("\"label\":\"Last answer\",\"value\":\"3 min ago\"") &&
              ui_has("\"label\":\"to X1EFGH - 3 min ago\",\"value\":\"Sunny, 21 C\"") &&
              ui_has("\"field\":\"a_days\""),
          "Answers: how many were answered, by day, and the latest answers");

    g_ui_n = 0;
    message("{\"command\":\"l_cards_tap\",\"l_cards_id\":\"people\"}");
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"Writers\"") &&
              ui_has("\"label\":\"All time\",\"value\":\"4\"") &&
              ui_has("\"label\":\"New today\",\"value\":\"1\"") &&
              ui_has("\"label\":\"Writes the most\",\"value\":\"X1EFGH\",\"hint\":\"7 messages\""),
          "People: today, all time, new today, who writes the most");
    CHECK(ui_has("\"field\":\"w_list\"") &&
              ui_has("\"id\":\"X1EFGH\",\"title\":\"X1EFGH\",\"subtitle\":\"7 messages - 5 min ago - since Sat 28 Nov\",\"tags\":[\"new\"]") &&
              ui_has("\"subtitle\":\"1 message - ") &&
              ui_has("\"id\":\"X1ZZZZ\",\"title\":\"X1ZZZZ\",\"subtitle\":\"wrote earlier\"}"),
          "and everybody who wrote, how often and when (or that they wrote before it was kept)");
    g_ui_n = 0;
    message("{\"command\":\"w_list_tap\",\"w_list_id\":\"X1ABCD\"}");
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"Log\"") && ui_has("/forecast") &&
              !ui_has("will it rain tomorrow?"),
          "a person's row shows only their messages");
    g_ui_n = 0;
    message("{\"command\":\"screen_closed\"}");
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"Writers\""), "and back returns to the writers");
    g_ui_n = 0;
    message("{\"command\":\"screen_closed\"}");
    message("{\"command\":\"b_logs\"}");
    CHECK(ui_has("will it rain tomorrow?") && ui_has("/forecast"), "the Messages screen is everybody's again");
    message("{\"command\":\"screen_closed\"}");

    g_ui_n = 0;
    message("{\"command\":\"l_cards_tap\",\"l_cards_id\":\"speed\"}");
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"Speed\"") &&
              ui_has("\"label\":\"Slowest run\",\"value\":\"12\",\"unit\":\"ms\",\"hint\":\"1 h ago\"") &&
              ui_has("\"label\":\"Builds\",\"value\":\"5\",\"hint\":\"built in 800 ms, 16 min ago\"") &&
              ui_has("\"label\":\"Under 10 ms\",\"value\":\"20\",\"hint\":\"66% of 30 runs timed\""),
          "Script time: the slowest, builds, and how long runs take");

    g_ui_n = 0;
    message("{\"command\":\"l_cards_tap\",\"l_cards_id\":\"errors\"}");
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"Errors\"") &&
              ui_has("\"label\":\"Switched off\",\"value\":\"1\"") &&
              ui_has("\"label\":\"10 min ago\",\"value\":\"Runtime error in on_message: out of bounds memory access\",\"mono\":true"),
          "Errors: each with when, and how often it was switched off");
    g_ui_n = 0;
    event("core.bots", "{\"usage\":\"X2WX7K\"}");
    CHECK(ui_has("\"field\":\"x_cards\"") && !ui_has("\"field\":\"l_cards\""),
          "fresh figures redraw the open panel");
    g_ui_n = 0;
    message("{\"command\":\"x_script\"}");
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"Script\""), "and the script is a tap away");
    message("{\"command\":\"screen_closed\"}");

    /* The script: play builds; what the compiler said is listed. */
    g_ui_n = 0;
    message("{\"command\":\"b_script\"}");
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"Script\""), "the script opens on its icon");
    CHECK(g_subs_msg == 1, "it listens for the bot's answers while open");
    CHECK(ui_has("\"field\":\"s_code__snippets\",\"value\":{\"button\":\"Insert\"") &&
          ui_has("\"label\":\"Make an index\""), "the editor is handed the Insert examples");
    message("{\"command\":\"s_run\",\"fields\":{\"s_code\":\"#include \\\"../sdk/bot.h\\\"\\nvoid setup(void){ }\"}}");
    CHECK(strstr(g_last_req, "\"op\":\"build\"") && strstr(g_last_req, "void setup(void){ }"),
          "play builds what is in the editor");
    g_ui_n = 0;
    event("core.bots", "{\"build\":\"X2WX7K\",\"ok\":false,\"ms\":812,\"log\":\"the compiler exited with 1\\n/work/source.c(2): expected ';'\\n  void x\\n     ^~\\n/sdk/bot.h(230): warning: unused function\\n/work/source.c(7): warning: unused x\\n/work/source.c(5): unknown type\"}");
    CHECK(ui_has("\"label\":\"It did not build\",\"value\":\"Line 2: expected ';'\\nLine 5: unknown type\""),
          "a failed build says the script's own errors by line, in one place");
    CHECK(!ui_has("bot.h") && !ui_has("unused x") && !ui_has("^~"), "not the warnings or the carets");
    g_ui_n = 0;
    message("{\"command\":\"s_say\",\"fields\":{\"s_say\":\"hello\","
            "\"s_code\":\"#include \\\"../sdk/bot.h\\\"\\nvoid setup(void){ x }\"}}");
    event("core.bots", "{\"build\":\"X2WX7K\",\"ok\":false,\"ms\":700,\"log\":\"/work/source.c(2): undeclared x\"}");
    CHECK(ui_has("\"label\":\"It did not build\",\"value\":\"Line 2: undeclared x\"") &&
          !ui_has("You wrote"),
          "writing to a script that does not build says so, with what the compiler said");
    message("{\"command\":\"s_run\",\"fields\":{\"s_code\":\"#include \\\"../sdk/bot.h\\\"\\nvoid setup(void){}\"}}");
    strcpy(g_list, "[{\"call\":\"X2WX7K\",\"nick\":\"Weather\",\"about\":\"\",\"on\":true,\"script\":true,"
                   "\"allow\":\"all\",\"talk\":\"all\",\"reach\":\"local\",\"perHour\":30}]");
    g_ui_n = 0;
    event("core.bots", "{\"build\":\"X2WX7K\",\"ok\":true,\"ms\":640,\"log\":\"\"}");
    CHECK(ui_has("Built in 640 ms"), "a good build says so");
    CHECK(ui_has("\"ui.prompt\",\"id\":\"approve:X2WX7K\"") && ui_has("the web (it fetches pages)"),
          "and asks at once whether it may use the web");
    g_ui_n = 0;
    message("{\"command\":\"prompt\",\"fields\":{\"prompt_id\":\"approve:X2WX7K\",\"prompt_value\":\"yes\"}}");
    CHECK(strstr(g_last_req, "\"on\":true") != 0, "yes starts it");

    /* Test it: what was written and the answer, above the editor. */
    g_ui_n = 0;
    message("{\"command\":\"s_say\",\"fields\":{\"s_say\":\"/status\","
            "\"s_code\":\"#include \\\"../sdk/bot.h\\\"\\nvoid setup(void){}\"}}");
    CHECK(!strcmp(g_xmsg_to, "X2WX7K") && !strcmp(g_xmsg_text, "/status"),
          "what is written goes to the bot at once when the editor holds what runs");
    CHECK(ui_has("\"field\":\"s_out\"") && ui_has("\"label\":\"Answer\",\"value\":\"Waiting for its answer"),
          "one box under the line: waiting for the answer");
    CHECK(!ui_has("\"field\":\"s_say\""), "what was written stays in the line, to send again");
    g_ui_n = 0;
    /* The shape the core delivers a 1:1 it unsealed (as the chat wapp reads it). */
    event("xprs.message", "{\"from\":\"npub1x\",\"call\":\"X2WX7K\",\"title\":\"X2WX7K\","
                          "\"id\":\"a3bf99\",\"content\":\"Watching: nothing\",\"sig\":\"verified\"}");
    CHECK(ui_has("\"label\":\"Answer\",\"value\":\"Watching: nothing\"") && !ui_has("/status"),
          "its answer, and only that");
    g_ui_n = 0;
    event("xprs.message", "{\"from\":\"X2WX7K\",\"to\":\"X1ME00\","
                          "\"fields\":[[\"t\",\"message\"],[\"m\",\"plain one\"]]}");
    CHECK(ui_has("Watching: nothing\\nplain one"), "a second answer is added under the first");
    g_ui_n = 0;
    event("xprs.message", "{\"from\":\"npub1y\",\"call\":\"X1OTHR\",\"content\":\"not the bot\"}");
    CHECK(!ui_has("not the bot"), "somebody else's message is not the bot's answer");

    /* A failed edit put back as it was built: no stale error, it answers. */
    message("{\"command\":\"s_say\",\"fields\":{\"s_say\":\"x\","
            "\"s_code\":\"#include \\\"../sdk/bot.h\\\"\\nvoid setup(void){ y }\"}}");
    event("core.bots", "{\"build\":\"X2WX7K\",\"ok\":false,\"ms\":700,\"log\":\"/work/source.c(2): undeclared y\"}");
    g_ui_n = 0;
    g_xmsg_text[0] = 0;
    message("{\"command\":\"s_say\",\"fields\":{\"s_say\":\"back\","
            "\"s_code\":\"#include \\\"../sdk/bot.h\\\"\\nvoid setup(void){}\"}}");
    CHECK(!strcmp(g_xmsg_text, "back") && ui_has("Waiting for its answer") && !ui_has("undeclared y"),
          "the script put back as it was built is written to at once, the old error gone");

    /* Turbo Pascal's way: the first build error marks its line in the editor. */
    g_ui_n = 0;
    message("{\"command\":\"s_say\",\"fields\":{\"s_say\":\"z\","
            "\"s_code\":\"#include \\\"../sdk/bot.h\\\"\\nvoid setup(void){ z }\"}}");
    CHECK(ui_has("\"field\":\"s_code__error\",\"value\":{}"), "a build clears the old mark");
    event("core.bots", "{\"build\":\"X2WX7K\",\"ok\":false,\"ms\":700,\"log\":\"/sdk/bot.h(230): warning: unused\\n"
                       "/work/source.c(2): undeclared z\\n/work/source.c(3): unexpected token\"}");
    CHECK(ui_has("\"field\":\"s_code__error\",\"value\":{\"line\":2,\"text\":\"Line 2: undeclared z\"}"),
          "the first error of the script's own is marked on its line");
    CHECK(ui_has("\"label\":\"Output - Did not build\""), "Output's head says it did not build");

    /* A handler left out: the linker's words, said so a person can act. */
    g_ui_n = 0;
    message("{\"command\":\"s_say\",\"fields\":{\"s_say\":\"z\","
            "\"s_code\":\"#include \\\"../sdk/bot.h\\\"\\nvoid setup(void){ }\\n\"}}");
    event("core.bots", "{\"build\":\"X2WX7K\",\"ok\":false,\"ms\":700,\"log\":\"/sdk/bot.h(152): warning: unused function: `json_get'\\n"
                       "Unresolved: env.on_stop\\nUnresolved: env.every_minute\"}");
    CHECK(ui_has("\"field\":\"s_code__error\",\"value\":{\"line\":2,\"text\":\"The script has no on_stop."),
          "a missing handler is said in words, marked where it would go");
    CHECK(ui_has("void on_stop(void) { }") && !ui_has("unused function"),
          "with what to add, and never a header's warning as the reason");
    message("{\"command\":\"s_run\",\"fields\":{\"s_code\":\"#include \\\"../sdk/bot.h\\\"\\nvoid setup(void){}\"}}");

    /* A runtime error marks the function it came from; Output says what ran. */
    strcpy(g_usage_extra, ",\"errors\":1,\"lastError\":\"Runtime error in setup: out of bounds memory access\","
           "\"log\":[\"10:00:01 started\",\"10:00:02 error: Runtime error in setup: out of bounds memory access\","
           "\"10:00:03 on_message returned without an answer to a message from X1ABCD\"]");
    g_ui_n = 0;
    event("core.bots", "{\"usage\":\"X2WX7K\"}");
    CHECK(ui_has("\"field\":\"s_code__error\",\"value\":{\"line\":2,\"text\":\"Runtime error in setup: out of bounds"),
          "a runtime error is marked on the function it happened in");
    CHECK(ui_has("\"label\":\"No answer\",\"value\":\"The script stopped with an error"),
          "the message it failed on is said to have no answer, not left waiting");
    CHECK(ui_has("\"label\":\"Output - ") && ui_has("10:00:01 started\\n10:00:02 error: Runtime error in setup")
          && ui_has("without an answer to a message from X1ABCD"),
          "Output shows what the runner and the script wrote, as it comes");
    g_ui_n = 0;
    event("core.bots", "{\"usage\":\"X2WX7K\"}");
    CHECK(!ui_has("s_code__error"), "an error already marked is not marked again");

    /* The stop icon stops it. */
    message("{\"command\":\"s_stop\",\"fields\":{\"s_code\":\"#include \\\"../sdk/bot.h\\\"\\nvoid setup(void){}\"}}");
    CHECK(strstr(g_last_req, "\"on\":false") != 0, "the stop icon switches the bot off");

    /* Play with a command in the line sends it; a script that returns
     * without answering it says No answer at once, not Waiting forever. */
    strcpy(g_usage_extra, ",\"log\":[\"10:00:05 started\"]");
    g_xmsg_text[0] = 0;
    g_ui_n = 0;
    message("{\"command\":\"s_run\",\"fields\":{\"s_say\":\"/nope\","
            "\"s_code\":\"#include \\\"../sdk/bot.h\\\"\\nvoid setup(void){}\"}}");
    CHECK(!strcmp(g_xmsg_text, "/nope"), "play sends what is written in the line");
    CHECK(ui_has("Waiting for its answer"), "and waits for its answer");
    strcpy(g_usage_extra, ",\"log\":[\"10:00:05 started\","
           "\"10:00:06 on_message returned without an answer to a message from X1ME00\"]");
    g_ui_n = 0;
    event("core.bots", "{\"usage\":\"X2WX7K\"}");
    CHECK(ui_has("\"label\":\"No answer\",\"value\":\"The script returned without answering"),
          "a message the script left unanswered says No answer at once");
    strcpy(g_usage_extra, "");

    /* A template, then writing to it: built and run first, then sent. */
    g_ui_n = 0;
    message("{\"command\":\"s_tpl_watch\"}");
    CHECK(ui_has("Web watcher") && ui_has("void every_minute(void)") && ui_has("A template is in the editor"),
          "a template fills the editor");
    g_xmsg_text[0] = 0;
    message("{\"command\":\"s_say\",\"fields\":{\"s_say\":\"hi\","
            "\"s_code\":\"#include \\\"../sdk/bot.h\\\"\\nvoid setup(void){ /* new */ }\"}}");
    CHECK(strstr(g_last_req, "\"op\":\"build\"") && !g_xmsg_text[0],
          "a changed script is built before anything is sent");
    event("core.bots", "{\"build\":\"X2WX7K\",\"ok\":true,\"ms\":500,\"log\":\"\"}");
    CHECK(!strcmp(g_xmsg_text, "hi"), "and what waited is sent once it runs");

    /* A stopped bot: switched on first, written to only once the core says
     * it is on (the core drops a message to a bot still off). */
    {
        char was[2048];
        strcpy(was, g_list);
        strcpy(g_list, "[{\"call\":\"X2WX7K\",\"nick\":\"Weather\",\"about\":\"\",\"on\":false,\"script\":true,"
                       "\"allow\":\"all\",\"talk\":\"all\",\"reach\":\"local\",\"perHour\":30}]");
        event("core.bots", "{}");
        g_xmsg_text[0] = 0;
        message("{\"command\":\"s_say\",\"fields\":{\"s_say\":\"again\","
                "\"s_code\":\"#include \\\"../sdk/bot.h\\\"\\nvoid setup(void){ /* new */ }\"}}");
        CHECK(strstr(g_last_req, "\"on\":true") && !g_xmsg_text[0],
              "a stopped bot is switched on, and nothing is sent to it yet");
        strcpy(g_list, was);
        event("core.bots", "{}");
        CHECK(!strcmp(g_xmsg_text, "again"), "it is written to once the core says it is on");
    }

    /* Describe it: the AI writes the script into the editor. */
    g_ui_n = 0;
    message("{\"command\":\"s_describe\"}");
    CHECK(ui_has("\"name\":\"Describe\""), "Describe it opens");
    g_ui_n = 0;
    message("{\"command\":\"d_write\",\"fields\":{\"d_text\":\"answer /ping with pong\"}}");
    CHECK(ui_has("\"widget\":\"ai.chat\"") && ui_has("answer /ping with pong") && ui_has("void on_command(cmd_t *c)"),
          "the AI is asked, with the rules and an example");
    {
        char req[32] = "", resp[600];
        for (int i = 0; i < g_ui_n; i++) {
            const char *p = strstr(g_ui[i], "\"req_id\":\"");
            if (p) sscanf(p + 10, "%31[^\"]", req);
        }
        g_ui_n = 0;
        snprintf(resp, sizeof resp,
                 "{\"type\":\"widget.response\",\"req_id\":\"%s\",\"result\":{\"text\":"
                 "\"```c\\n#include \\\"../sdk/bot.h\\\"\\nvoid setup(void){}\\n```\",\"stop\":\"end\"}}", req);
        message(resp);
    }
    CHECK(ui_has("\"name\":\"Script\"") && ui_has("void setup(void){}") && !ui_has("```"),
          "its script lands in the editor without the fences");
    CHECK(ui_has("Written by the AI"), "and says who wrote it");
    g_ui_n = 0;
    message("{\"command\":\"screen_closed\"}");
    CHECK(g_subs_msg == 0, "leaving the script stops listening for answers");
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"Bot\"") && ui_has("\"label\":\"Script time\""),
          "back on its figures, with the script's cards");

    /* Choosing people: from Edit, and back to Edit. */
    message("{\"command\":\"b_edit\"}");
    g_ui_n = 0;
    message("{\"command\":\"pick_open\",\"fields\":{\"b_nick\":\"Weather\",\"b_about\":\"\",\"b_who\":\"list\",\"b_reach\":\"local\"}}");
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"People\""), "the picker opens");
    CHECK(ui_has("\"title\":\"People I know\"") && ui_has("\"title\":\"Rui\",\"subtitle\":\"X1RUI9\""),
          "a person from the People list is offered under the callsign they were met with");
    CHECK(!ui_has("MT1A2B3C4D\"}") && !ui_has("Only on Meshtastic"), "a node of another network is not offered");
    CHECK(ui_has("\"title\":\"Heard lately\"") && ui_has("\"title\":\"Ana\",\"subtitle\":\"X1EFGH\""),
          "people heard lately are offered too");
    CHECK(!ui_has("X3RLY7"), "a station is not a person to choose");
    g_ui_n = 0;
    message("{\"command\":\"pick_tap\",\"fields\":{\"pick_id\":\"X1RUI9\"}}");
    CHECK(ui_has("\"subtitle\":\"X1RUI9\",\"tags\":[\"chosen\"]"), "a tap marks them chosen");
    message("{\"command\":\"pick_tap\",\"fields\":{\"pick_id\":\"X1EFGH\"}}");
    message("{\"command\":\"pick_tap\",\"fields\":{\"pick_id\":\"X1EFGH\"}}");
    g_ui_n = 0;
    message("{\"command\":\"pick_search\",\"fields\":{\"pick_query\":\"rui\"}}");
    CHECK(ui_has("X1RUI9") && !ui_has("X1EFGH"), "the search narrows both lists");
    g_ui_n = 0;
    message("{\"command\":\"pick_done\"}");
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"Edit\"") && ui_has("\"label\":\"Chosen\",\"value\":\"X1RUI9\""),
          "Done returns to Edit with the chosen people in it");
    CHECK(ui_has("\"field\":\"b_who\",\"value\":\"list\""), "and the choice made before picking is still made");
    message("{\"command\":\"e_save\",\"fields\":{\"b_nick\":\"Weather\",\"b_about\":\"\",\"b_who\":\"list\",\"b_reach\":\"local\"}}");
    CHECK(strstr(g_last_req, "\"talk\":\"X1RUI9\"") && strstr(g_last_req, "\"allow\":\"X1RUI9\""),
          "and the bot is saved answering only them (and me)");

    /* Delete. */
    g_ui_n = 0;
    message("{\"command\":\"b_delete\"}");
    CHECK(ui_has("\"ui.prompt\",\"id\":\"delete:X2WX7K\"") && !strstr(g_last_req, "\"op\":\"remove\""),
          "Delete asks first");
    message("{\"command\":\"prompt\",\"fields\":{\"prompt_id\":\"delete:X2WX7K\",\"prompt_value\":\"yes\"}}");
    CHECK(strstr(g_last_req, "\"op\":\"remove\",\"call\":\"X2WX7K\""), "and yes removes it in the core");

    printf(g_fail ? "\n%d FAILED\n" : "\nall passed\n", g_fail);
    return g_fail ? 1 : 0;
}
