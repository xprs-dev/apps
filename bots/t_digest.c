/* Daily digest: notes what people write to it, and once a day sends its
 * owner a summary: how many wrote and the last thing each said. */
#include "../sdk/bot.h"

static int g_minutes;

void setup(void)
{
    db_exec("create table if not exists notes(who text, said text, at integer)", 0);
}

void on_message(msg_t *m)
{
    char params[800] = "[\"";
    append(params, m->from, sizeof params);
    append(params, "\",\"", sizeof params);
    /* the words, with their quotes made safe for JSON */
    for (const char *p = m->text; *p; p++) {
        char one[3] = { *p, 0, 0 };
        if (*p == '"' || *p == '\\') { one[0] = '\\'; one[1] = *p; }
        append(params, one, sizeof params);
    }
    append(params, "\"]", sizeof params);
    db_exec("insert into notes(who, said, at) values(?, ?, 0)", params);
    reply(m, "Noted. My owner gets a summary once a day.");
}

void on_command(cmd_t *c)
{
    if (starts(c->word, "digest")) { g_minutes = 24 * 60 - 1; result(c, 202, "sending it now"); return; }
    result(c, 404, "the only command is digest");
}

/* Once a day (counted in minutes while the bot runs). */
void every_minute(void)
{
    if (++g_minutes < 24 * 60) return;
    g_minutes = 0;
    static char rows[4000];
    if (db_query("select who, count(*) as n, max(said) as said from notes group by who", 0,
                 rows, sizeof rows) < 0 || rows[1] == ']') {
        return;
    }
    char line[600] = "Today: ";
    append(line, rows, sizeof line);
    send_to(owner(), line);
    db_exec("delete from notes", 0);
}

void on_stop(void) { }
