/* Chat: talk to it in plain words, no "/" needed. It knows a few answers
 * by heart and asks the AI the rest. Change the answers below. */
#include "../sdk/bot.h"

/* What it knows by heart: a word to look for, and its answer. */
static const char *const known[][2] = {
    { "hello", "Hello! Ask me anything." },
    { "hours", "We are open every day from 9 to 18." },
    { "where", "We are at the main square, next to the fountain." },
    { "thank", "You are welcome!" },
};

/* Does [text] have [word] in it, whatever the case? */
static int has(const char *text, const char *word)
{
    for (; *text; text++)
        if (starts(text, word)) return 1;
    return 0;
}

static msg_t g_asked;                 /* the message the AI answers */
static char g_from[16], g_id[12];

static void ai_in(int ok, const char *text, void *ctx)
{
    msg_t *m = (msg_t *)ctx;
    reply(m, ok && text[0] ? text : "Sorry, I cannot answer that now.");
}

void setup(void) { }

void on_message(msg_t *m)
{
    for (unsigned i = 0; i < sizeof known / sizeof known[0]; i++) {
        if (has(m->text, known[i][0])) {
            reply(m, known[i][1]);
            return;
        }
    }
    /* Anything else: the AI, told who it is first. */
    char q[900] = "You are a friendly helper. Answer in one or two short sentences: ";
    append(q, m->text, sizeof q);
    g_from[0] = 0; append(g_from, m->from, sizeof g_from);
    g_id[0] = 0; append(g_id, m->id, sizeof g_id);
    g_asked.from = g_from;
    g_asked.id = g_id;
    g_asked.sealed = m->sealed;
    if (ask_ai(q, ai_in, &g_asked) != 0) reply(m, "Busy, ask again in a moment.");
}

void on_command(cmd_t *c) { result(c, 404, "just write to me, no command needed"); }

void every_minute(void) { }

void on_stop(void) { }
