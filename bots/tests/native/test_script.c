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

#include "host_stub.h"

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
             "\"sealed\":false%s%s%s,\"packet\":{\"t\":\"%s\",\"f\":\"%s\"%s}}",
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
    CHECK(!strcmp(last(), "{\"t\":\"message\",\"f\":\"X2ME00\",\"d\":\"X1ANA0\",\"r\":\"aaaaaa\",\"m\":\"hello world, nice to meet you\"}"),
          "what waited for the start is answered then, as a reply to it");
    host_msg("{\"type\":\"bot.start\",\"call\":\"X2ME00\"}");
    CHECK(g_tables == 1, "and only once");

    packet("X2ME00", "message", "bbbbbb", "X1ANA0", "hello", "");
    CHECK(!strcmp(last(), "{\"t\":\"message\",\"f\":\"X2ME00\",\"d\":\"X1ANA0\",\"r\":\"bbbbbb\",\"m\":\"hello world, you again\"}"),
          "the bot's own database remembers the person");
    packet("X2ME00", "message", "dddddd", "X1ANA0", "/", "");
    CHECK(strstr(last(), "\"r\":\"dddddd\",\"m\":\"I know: /hello /weather /help\"}") != 0, "a slash gets the menu");

    int before = g_said_n;
    packet("X2OTHR", "message", "eeeeee", "X1ANA0", "hello", "");
    CHECK(g_said_n == before, "a row for another bot is not this bot's");

    packet("X2ME00", "message", "ffffff", "X1BEA0", "/weather now", "");
    CHECK(g_http_open && !strcmp(g_http_url, "https://wttr.in/Lisbon?format=3"), "a web page is asked for");
    CHECK(g_said_n == before, "and nothing is said until it answers");
    CHECK(g_logs_n == 1, "a page on its way is an answer coming, not a message left unanswered");
    host_msg("{\"type\":\"http.done\",\"id\":7}");
    CHECK(!strcmp(last(), "{\"t\":\"message\",\"f\":\"X2ME00\",\"d\":\"X1BEA0\",\"r\":\"ffffff\",\"m\":\"Lisbon: sunny +18C\"}"),
          "its answer is the reply, to the right person and message");

    packet("X2ME00", "command", "111111", "X1ANA0", 0, ",\"cmd\":\"hello\"");
    CHECK(!strcmp(last(), "{\"t\":\"result\",\"f\":\"X2ME00\",\"d\":\"X1ANA0\",\"r\":\"111111\",\"code\":\"200\",\"m\":\"hello world\"}"), "a command gets a result");
    packet("X2ME00", "command", "222222", "X1ANA0", 0, ",\"cmd\":\"door-open\",\"arg\":\"north\"");
    CHECK(strstr(last(), "\"r\":\"222222\",\"code\":\"404\",\"m\":\"unknown command, try help\"}") != 0, "an unknown word is 404");

    {
        int json = g_said_n > 0;
        for (int i = 0; i < g_said_n; i++)
            if (g_said[i][0] != '{' || strstr(g_said[i], " m:") || strstr(g_said[i], "t:message")) json = 0;
        CHECK(json, "every packet said is the JSON form, never a wire");
    }
    host_msg("{\"type\":\"bot.stop\"}");
    CHECK(g_logs_n == 2 && !strcmp(g_logs[1], "stopped"), "on_stop runs when the host stops it");
    CHECK(module_tick_interval_ms() == 60000, "the clock is once a minute, no faster");

    printf(g_fail ? "\n%d FAILED\n" : "\nall passed\n", g_fail);
    return g_fail ? 1 : 0;
}
