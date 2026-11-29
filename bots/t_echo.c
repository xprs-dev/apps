/* Echo: says back whatever it is told. The smallest bot there is. */
#include "../sdk/bot.h"

void setup(void) { }

void on_message(msg_t *m)
{
    char line[700] = "You said: ";
    append(line, m->text, sizeof line);
    reply(m, line);
}

void on_command(cmd_t *c)
{
    char line[200] = "";
    append(line, c->word, sizeof line);
    if (c->arg[0]) { append(line, " ", sizeof line); append(line, c->arg, sizeof line); }
    result(c, 200, line);
}

void every_minute(void) { }

void on_stop(void) { }
