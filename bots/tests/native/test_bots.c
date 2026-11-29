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
static char g_xmsg_to[16], g_xmsg_text[256];
static int g_subs_msg;
int32_t hal_xprs_message(const char *to, uint32_t tl, const char *t, uint32_t l, uint32_t priv,
                         char *id, uint32_t cap)
{
    (void)priv;
    snprintf(g_xmsg_to, sizeof g_xmsg_to, "%.*s", (int)tl, to);
    snprintf(g_xmsg_text, sizeof g_xmsg_text, "%.*s", (int)l, t);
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

static int g_approved;          /* the owner said yes to what the script uses */
int32_t hal_bots(const char *req, uint32_t n, char *out, uint32_t cap)
{
    if (strstr(req, "\"op\":\"approve\"")) g_approved = 1;
    /* As the host: a rebuild using the same things stays approved. */
    if (strstr(req, "\"usage\"")) {
        const char *u = g_approved
            ? "{\"script\":true,\"approved\":true,\"uses\":[\"web\"],\"in\":0,\"out\":0}"
            : "{\"script\":true,\"approved\":false,\"uses\":[\"web\"],\"in\":0,\"out\":0}";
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

static const char *last_said(void) { return g_said_n ? g_said[g_said_n - 1] : ""; }

static void packet(const char *type, const char *id, const char *from,
                   const char *fields, const char *text)
{
    char row[2048];
    snprintf(row, sizeof row,
             "{\"bot\":\"X2WX7K\",\"id\":\"%s\",\"type\":\"%s\",\"from\":\"%s\","
             "\"ts\":\"2026-11-28_12:00:00\",\"sig\":\"verified\",\"sealed\":false,"
             "\"bearer\":\"ble\"%s%s%s,\"fields\":[[\"t\",\"%s\"],[\"f\",\"%s\"]%s]}",
             id, type, from, text ? ",\"text\":\"" : "", text ? text : "",
             text ? "\"" : "", type, from, fields);
    event("xprs.bot", row);
}

int main(void)
{
    module_init();
    CHECK(ui_has("\"field\":\"bots\",\"sections\":[]"), "no bots: an empty list is drawn");

    /* New bot: the wapp asks the core, and opens the one that appears. */
    message("{\"command\":\"new_bot\"}");
    CHECK(strstr(g_last_req, "\"op\":\"create\""), "New bot asks the core to create one");
    strcpy(g_list, "[{\"call\":\"X2WX7K\",\"nick\":\"bot\",\"about\":\"\",\"on\":false,"
                   "\"allow\":\"owner\",\"perHour\":30}]");
    event("core.bots", "{\"bots\":1}");
    CHECK(ui_has("\"id\":\"X2WX7K\"") && ui_has("\"tags\":[\"stopped\"]"), "the list shows it, stopped");
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"Bot\""), "and its page opens");
    CHECK(ui_has("\"field\":\"l_cards\"") && ui_has("\"label\":\"Answers with replies\",\"value\":\"Stopped\""),
          "the page is its figures, the state first");
    CHECK(ui_has("\"field\":\"b_script__hidden\",\"value\":true"), "no script icon for a bot with replies");

    /* Edit: a screen of its own, showing only what the way it answers needs. */
    g_ui_n = 0;
    message("{\"command\":\"b_edit\"}");
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"Edit\""), "Edit opens on its own icon");
    CHECK(ui_has("\"field\":\"b_mode\",\"value\":\"words\"") && ui_has("\"field\":\"b_who\",\"value\":\"all\""),
          "with how it answers and who it answers");
    CHECK(ui_has("\"field\":\"b_prompt__hidden\",\"value\":true") &&
          ui_has("\"field\":\"b_hello__hidden\",\"value\":false") &&
          ui_has("\"field\":\"pick_open__hidden\",\"value\":true"),
          "replies show their fields; the AI's and the people's are hidden");
    g_ui_n = 0;
    message("{\"command\":\"e_mode\",\"fields\":{\"b_mode\":\"ai\",\"b_who\":\"list\"}}");
    CHECK(ui_has("\"field\":\"b_prompt__hidden\",\"value\":false") &&
          ui_has("\"field\":\"b_hello__hidden\",\"value\":true") &&
          ui_has("\"field\":\"pick_open__hidden\",\"value\":false"),
          "choosing the AI and chosen people shows their fields at once");

    /* Teach it and save. */
    g_ui_n = 0;
    message("{\"command\":\"e_save\",\"fields\":{\"b_nick\":\"Weather station of the valley\",\"b_about\":\"Says \\\"rain\\\"\","
            "\"b_rules\":\"forecast = Rain from 16:00\\nOpen=The office opens at nine\","
            "\"b_hello\":\"I only know commands. Write help.\",\"b_mode\":\"words\",\"b_prompt\":\"\","
            "\"b_who\":\"owner\",\"b_reach\":\"local\"}}");
    CHECK(strstr(g_last_req, "\"nick\":\"Weather station of the v\""), "Save sends the name, cut to 24 characters");
    CHECK(ui_has("A name is at most 24 characters"), "and says it was cut");
    CHECK(strstr(g_last_req, "\"about\":\"Says \\\"rain\\\"\""), "a quote in a field survives");
    CHECK(strstr(g_last_req, "\"talk\":\"owner\"") && strstr(g_last_req, "\"allow\":\"owner\""),
          "one answer to who: it answers and takes commands from the same people");
    CHECK(strstr(g_last_req, "\"reach\":\"local\""), "and how far it is heard goes to the core");
    CHECK(ui_has("\"ui.snack\",\"text\":\"Saved") && ui_has("\"ui.screen.open\",\"name\":\"Bot\""),
          "and says Saved, back on its figures");
    message("{\"command\":\"b_edit\"}");
    message("{\"command\":\"e_save\",\"fields\":{\"b_nick\":\"Weather\",\"b_about\":\"\","
            "\"b_rules\":\"forecast = Rain from 16:00\\nOpen=The office opens at nine\","
            "\"b_hello\":\"I only know commands. Write help.\",\"b_mode\":\"words\",\"b_prompt\":\"\","
            "\"b_who\":\"all\",\"b_reach\":\"local\"}}");
    CHECK(strstr(g_last_req, "\"talk\":\"all\"") && strstr(g_last_req, "\"allow\":\"all\""), "Anybody is anybody, for both");

    /* Stopped: it answers nothing. */
    packet("command", "aaaaaa", "X1ABCD", ",[\"cmd\",\"forecast\"]", 0);
    CHECK(g_said_n == 0, "a stopped bot says nothing");

    message("{\"command\":\"b_start\"}");
    CHECK(strstr(g_last_req, "\"on\":true"), "Start switches it on in the core");
    strcpy(g_list, "[{\"call\":\"X2WX7K\",\"nick\":\"Weather\",\"about\":\"\",\"on\":true,"
                   "\"allow\":\"all\",\"talk\":\"all\",\"reach\":\"local\",\"perHour\":30}]");
    event("core.bots", "{\"bots\":1}");
    CHECK(ui_has("\"tags\":[\"running\"]"), "the list shows it running");

    /* Commands. */
    packet("command", "747ae8", "X1ABCD", ",[\"cmd\",\"forecast\"],[\"arg\",\"lisbon\"]", 0);
    CHECK(!strcmp(last_said(), "t:result f:X2WX7K d:X1ABCD r:747ae8 code:200 m:Rain from 16:00"),
          "a taught word is answered 200 with its reply");
    packet("command", "111111", "X1ABCD", ",[\"cmd\",\"OPEN\"]", 0);
    CHECK(strstr(last_said(), "code:200 m:The office opens at nine"), "words match whatever their case");
    packet("command", "222222", "X1ABCD", ",[\"cmd\",\"door-open\"]", 0);
    CHECK(strstr(last_said(), "r:222222 code:404"), "an unknown word is 404");
    packet("command", "333333", "X1ABCD", ",[\"cmd\",\"help\"]", 0);
    CHECK(strstr(last_said(), "code:200 m:I know: forecast, Open"), "help lists the words");
    packet("command", "444444", "X1ABCD", ",[\"cmd\",\"interpret\"],[\"m\",\"open the door\"]", 0);
    CHECK(strstr(last_said(), "r:444444 code:404"), "interpret is 404 while the AI is off");

    /* Messages. */
    packet("message", "555555", "X1EFGH", "", "/forecast please");
    CHECK(!strcmp(last_said(), "t:message f:X2WX7K d:X1EFGH r:555555 m:Rain from 16:00"),
          "a message starting with a word gets the reply as a message");
    packet("message", "666666", "X1EFGH", "", "hello there");
    CHECK(strstr(last_said(), "r:666666 m:I only know commands. Write help."), "any other message gets the fixed line");
    packet("message", "676767", "X1EFGH", "", "/");
    CHECK(strstr(last_said(), "r:676767 m:I know: /forecast /open /help"),
          "a bare slash is answered with the menu, as slash words");
    packet("message", "686868", "X1EFGH", "", "/start");
    CHECK(strstr(last_said(), "r:686868 m:I know: /forecast /open /help"), "and so is /start");
    int before = g_said_n;
    packet("message", "777777", "X2OTHR", "", "forecast");
    CHECK(g_said_n == before, "another bot's message is never answered");

    /* The AI: asked, and its answer sent when it comes. */
    g_said_n = 0;
    message("{\"command\":\"b_edit\"}");
    message("{\"command\":\"e_save\",\"fields\":{\"b_nick\":\"Weather\",\"b_about\":\"\","
            "\"b_rules\":\"forecast = Rain from 16:00\",\"b_hello\":\"\",\"b_mode\":\"ai\","
            "\"b_prompt\":\"You know the weather in Lisbon.\",\"b_who\":\"all\",\"b_reach\":\"local\"}}");
    g_ui_n = 0;
    packet("message", "888888", "X1EFGH", "", "will it rain tomorrow?");
    CHECK(g_said_n == 0, "with the AI on, nothing is said until it answers");
    CHECK(ui_has("\"widget\":\"ai.chat\"") && ui_has("will it rain tomorrow?") &&
          ui_has("You know the weather in Lisbon."), "the AI is asked, with what the owner told it");
    {
        /* The request id the wapp chose, handed back as the broker does. */
        char req[32] = "", resp[512];
        for (int i = 0; i < g_ui_n; i++) {
            const char *p = strstr(g_ui[i], "\"req_id\":\"");
            if (p) sscanf(p + 10, "%31[^\"]", req);
        }
        snprintf(resp, sizeof resp,
                 "{\"type\":\"widget.response\",\"req_id\":\"%s\",\"result\":{\"text\":"
                 "\"Yes,\\nfrom noon.\",\"stop\":\"end\"}}", req);
        message(resp);
    }
    CHECK(!strcmp(last_said(), "t:message f:X2WX7K d:X1EFGH r:888888 m:Yes, from noon."),
          "the AI's answer leaves as one line, replying to the message");
    packet("command", "999999", "X1ABCD", ",[\"cmd\",\"interpret\"],[\"m\",\"is it cold\"]", 0);
    CHECK(strstr(last_said(), "r:999999 code:202"), "interpret is accepted at once (202) with the AI on");

    /* Its page: the figures, and they follow each packet while it is open. */
    g_ui_n = 0;
    packet("command", "abcdef", "X1ABCD", ",[\"cmd\",\"forecast\"]", 0);
    CHECK(ui_has("\"type\":\"ui.stats.set\",\"field\":\"l_cards\""), "a packet redraws the figures on the bot's page");
    CHECK(ui_has("\"label\":\"Answers with the AI\",\"value\":\"Running\""), "the state card says how it answers");
    CHECK(ui_has("heard nearby, answers anybody"), "and where it is heard, and by whom");
    CHECK(ui_has("\"label\":\"Commands today\",\"value\":\"7\""), "commands are counted");
    CHECK(ui_has("\"label\":\"People today\",\"value\":\"3\""), "people are counted once each");
    CHECK(ui_has("\"label\":\"Asked the AI today\""), "a bot with the AI has the AI's card");
    CHECK(!ui_has("Words it did not know") && !ui_has("Script time"), "and not the cards of another way");
    CHECK(ui_has("\"spark\":[0,0,0,0,0,0,0,"), "messages show a week's trend");

    /* Messages: what people wrote, for every bot. */
    g_ui_n = 0;
    message("{\"command\":\"b_logs\"}");
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"Log\"") && ui_has("will it rain tomorrow?") && ui_has("/forecast"),
          "the messages screen lists what people wrote");
    g_ui_n = 0;
    message("{\"command\":\"screen_closed\"}");
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"Bot\""), "back returns to the bot's figures");

    /* A script: chosen on Edit, it opens the editor. */
    g_ui_n = 0;
    message("{\"command\":\"b_edit\"}");
    message("{\"command\":\"e_save\",\"fields\":{\"b_nick\":\"Weather\",\"b_about\":\"\",\"b_rules\":\"\","
            "\"b_hello\":\"\",\"b_mode\":\"script\",\"b_prompt\":\"\",\"b_who\":\"all\",\"b_reach\":\"local\"}}");
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"Script\""), "choosing a script opens the editor");
    CHECK(ui_has("\"field\":\"s_code\"") && ui_has("void on_message(msg_t *m)"), "with the template in it");
    CHECK(ui_has("Not built yet"), "and says it is not built yet");
    CHECK(g_subs_msg == 1, "it listens for the bot's answers while open");

    /* Play builds; what the compiler said is listed. */
    message("{\"command\":\"s_run\",\"fields\":{\"s_code\":\"#include \\\"../sdk/bot.h\\\"\\nvoid setup(void){ }\"}}");
    CHECK(strstr(g_last_req, "\"op\":\"build\"") && strstr(g_last_req, "void setup(void){ }"),
          "play builds what is in the editor");
    g_ui_n = 0;
    event("core.bots", "{\"build\":\"X2WX7K\",\"ok\":false,\"ms\":812,\"log\":\"source.c:2: expected ';'\\nsource.c:5: unknown type\"}");
    CHECK(ui_has("It did not build") && ui_has("source.c:2: expected ';'") && ui_has("source.c:5: unknown type"),
          "a failed build lists what the compiler said, one line each");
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

    /* Try it: a conversation with the bot, under the editor. */
    g_ui_n = 0;
    message("{\"command\":\"s_chat_send\",\"fields\":{\"s_chat_input\":\"/status\","
            "\"s_code\":\"#include \\\"../sdk/bot.h\\\"\\nvoid setup(void){}\"}}");
    CHECK(!strcmp(g_xmsg_to, "X2WX7K") && !strcmp(g_xmsg_text, "/status"),
          "what is written goes to the bot at once when the editor holds what runs");
    CHECK(ui_has("\"field\":\"s_chat\"") && ui_has("\"dir\":\"out\",\"from\":\"You\",\"text\":\"/status\""),
          "and shows as said");
    g_ui_n = 0;
    /* The shape the core delivers a 1:1 it unsealed (as the chat wapp reads it). */
    event("xprs.message", "{\"from\":\"npub1x\",\"call\":\"X2WX7K\",\"title\":\"X2WX7K\","
                          "\"id\":\"a3bf99\",\"content\":\"Watching: nothing\",\"sig\":\"verified\"}");
    CHECK(ui_has("\"dir\":\"in\",\"from\":\"X2WX7K\",\"text\":\"Watching: nothing\"") &&
          ui_has("\"text\":\"/status\""), "its answer follows in the conversation");
    g_ui_n = 0;
    event("xprs.message", "{\"from\":\"X2WX7K\",\"to\":\"X1ME00\","
                          "\"fields\":[[\"t\",\"message\"],[\"m\",\"plain one\"]]}");
    CHECK(ui_has("plain one"), "a plain answer too");
    g_ui_n = 0;
    event("xprs.message", "{\"from\":\"npub1y\",\"call\":\"X1OTHR\",\"content\":\"not the bot\"}");
    CHECK(!ui_has("not the bot"), "somebody else's message is not the bot's answer");

    /* A template, then writing to it: built and run first, then sent. */
    g_ui_n = 0;
    message("{\"command\":\"s_tpl_watch\"}");
    CHECK(ui_has("Web watcher") && ui_has("void every_minute(void)") && ui_has("A template is in the editor"),
          "a template fills the editor");
    g_xmsg_text[0] = 0;
    message("{\"command\":\"s_chat_send\",\"fields\":{\"s_chat_input\":\"hi\","
            "\"s_code\":\"#include \\\"../sdk/bot.h\\\"\\nvoid setup(void){ /* new */ }\"}}");
    CHECK(strstr(g_last_req, "\"op\":\"build\"") && !g_xmsg_text[0],
          "a changed script is built before anything is sent");
    event("core.bots", "{\"build\":\"X2WX7K\",\"ok\":true,\"ms\":500,\"log\":\"\"}");
    CHECK(!strcmp(g_xmsg_text, "hi"), "and what waited is sent once it runs");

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
    CHECK(ui_has("\"ui.screen.open\",\"name\":\"Bot\"") && ui_has("\"field\":\"b_script__hidden\",\"value\":false") &&
          ui_has("\"label\":\"Script time\""), "back on its figures, with the script's icon and cards");

    /* Choosing people: from Edit, and back to Edit. */
    message("{\"command\":\"b_edit\"}");
    g_ui_n = 0;
    message("{\"command\":\"pick_open\",\"fields\":{\"b_nick\":\"Weather\",\"b_about\":\"\",\"b_rules\":\"\","
            "\"b_hello\":\"\",\"b_mode\":\"script\",\"b_prompt\":\"\",\"b_who\":\"list\",\"b_reach\":\"local\"}}");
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
    message("{\"command\":\"e_save\",\"fields\":{\"b_nick\":\"Weather\",\"b_about\":\"\",\"b_rules\":\"\","
            "\"b_hello\":\"\",\"b_mode\":\"script\",\"b_prompt\":\"\",\"b_who\":\"list\",\"b_reach\":\"local\"}}");
    CHECK(strstr(g_last_req, "\"talk\":\"X1RUI9\"") && strstr(g_last_req, "\"allow\":\"X1RUI9\""),
          "and the bot is saved answering only them (and me)");

    /* Back to replies: the script stops, its source is kept. */
    message("{\"command\":\"b_edit\"}");
    message("{\"command\":\"e_save\",\"fields\":{\"b_nick\":\"Weather\",\"b_about\":\"\",\"b_rules\":\"a = b\","
            "\"b_hello\":\"\",\"b_mode\":\"words\",\"b_prompt\":\"\",\"b_who\":\"all\",\"b_reach\":\"local\"}}");
    CHECK(strstr(g_last_req, "\"op\":\"unscript\""), "choosing replies again stops the script");

    /* Delete. */
    message("{\"command\":\"b_delete\"}");
    CHECK(strstr(g_last_req, "\"op\":\"remove\",\"call\":\"X2WX7K\""), "Delete removes it in the core");

    printf(g_fail ? "\n%d FAILED\n" : "\nall passed\n", g_fail);
    return g_fail ? 1 : 0;
}
