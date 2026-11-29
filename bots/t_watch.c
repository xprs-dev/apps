/* Web watcher: looks at a page every few minutes and tells its owner
 * when it changed. Write "/watch https://..." to choose the page,
 * "/status" to see what it watches. */
#include "../sdk/bot.h"

static char g_url[300];
static int g_minutes;

/* A short fingerprint of a page: enough to tell that it changed. */
static unsigned long fingerprint(const char *s, int len)
{
    unsigned long h = 5381;
    for (int i = 0; i < len; i++) h = h * 33 + (unsigned char)s[i];
    return h;
}

static void checked(int status, const char *body, int len, void *ctx)
{
    (void)ctx;
    if (status != 200) { bot_log("the page did not answer"); return; }
    char now[24] = "", before[24] = "";
    number(now, (long)(fingerprint(body, len) & 0x7fffffff), sizeof now);
    kv_get("seen", before, sizeof before);
    if (before[0] && now[0] && !starts(now, before)) {
        char line[400] = "The page changed: ";
        append(line, g_url, sizeof line);
        send_to(owner(), line);
    }
    kv_set("seen", now);
}

void setup(void)
{
    kv_get("url", g_url, sizeof g_url);
    bot_log(g_url[0] ? "watching" : "nothing to watch yet");
}

void on_message(msg_t *m)
{
    if (starts(m->text, "/watch ")) {
        g_url[0] = 0;
        append(g_url, m->text + 7, sizeof g_url);
        kv_set("url", g_url);
        kv_set("seen", "");
        reply(m, "Watching it. I will tell my owner when it changes.");
        return;
    }
    if (starts(m->text, "/status")) {
        char line[400] = "Watching: ";
        append(line, g_url[0] ? g_url : "nothing", sizeof line);
        reply(m, line);
        return;
    }
    reply(m, "I know: /watch <address> /status");
}

void on_command(cmd_t *c) { result(c, 404, "write to me instead: /watch <address>"); }

/* Every five minutes, not every minute: a page is somebody else's server. */
void every_minute(void)
{
    if (!g_url[0] || ++g_minutes % 5) return;
    http_get(g_url, checked, 0);
}

void on_stop(void) { }
