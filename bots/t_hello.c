/* A bot's script. Five functions; bot.h says what each helper does.
 * Build it with the wrench, try it with Test, then Start. */
#include "../sdk/bot.h"

/* setup: once, when the bot starts. */
void setup(void)
{
    db_exec("create table if not exists seen(who text primary key, n integer)", 0);
    bot_log("started");
}

/* How many times [who] wrote, counted in the bot's own database. */
static int count(const char *who)
{
    char params[64] = "[\"";
    char rows[128];
    append(params, who, sizeof params);
    append(params, "\"]", sizeof params);
    db_exec("insert into seen(who, n) values(?, 1) "
            "on conflict(who) do update set n = n + 1", params);
    db_query("select n from seen where who = ?", params, rows, sizeof rows);
    int n = 0;
    for (const char *p = rows; *p; p++)
        if (*p >= '0' && *p <= '9') { n = n * 10 + (*p - '0'); if (p[1] < '0' || p[1] > '9') break; }
    return n;
}

static void weather_in(int status, const char *body, int len, void *ctx)
{
    msg_t *m = (msg_t *)ctx;
    (void)len;
    if (status == 200 && body[0]) reply(m, body);
    else reply(m, "The weather service did not answer.");
}

static msg_t g_asked;          /* the message a web answer is for */
static char g_asked_from[16], g_asked_id[12];

/* on_message: somebody wrote to the bot. */
void on_message(msg_t *m)
{
    char line[80] = "hello world, ";
    if (starts(m->text, "/weather")) {
        g_asked_from[0] = 0; append(g_asked_from, m->from, sizeof g_asked_from);
        g_asked_id[0] = 0; append(g_asked_id, m->id, sizeof g_asked_id);
        g_asked.from = g_asked_from;
        g_asked.id = g_asked_id;
        if (http_get("https://wttr.in/Lisbon?format=3", weather_in, &g_asked) != 0)
            reply(m, "Busy, ask again in a moment.");
        return;
    }
    if (starts(m->text, "/") && !starts(m->text, "/hello")) {
        reply(m, "I know: /hello /weather /help");
        return;
    }
    int n = count(m->from);
    if (n == 1) append(line, "nice to meet you", sizeof line);
    else append(line, "you again", sizeof line);
    reply(m, line);
}

/* on_command: a t:command the core let through (signed, fresh, allowed). */
void on_command(cmd_t *c)
{
    if (starts(c->word, "hello")) result(c, 200, "hello world");
    else result(c, 404, "unknown command, try help");
}

/* every_minute: once a minute while the bot runs. */
void every_minute(void) { }

/* on_stop: before the bot is stopped. */
void on_stop(void) { bot_log("stopped"); }
