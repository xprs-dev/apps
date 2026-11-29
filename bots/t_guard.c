/* Spam guard: watches the posts in your groups and hides spam where you are
 * a moderator or the admin. Write to it to see what it hid. Change the
 * words and limits below. */
#include "../sdk/bot.h"

/* Words that make a post spam. */
static const char *const bad[] = { "airdrop", "free money", "crypto giveaway", "click here" };

/* More posts than this from one person in a minute is a flood. */
#define FLOOD_PER_MINUTE 5

/* Does [text] have [word] in it, whatever the case? */
static int has(const char *text, const char *word)
{
    for (; *text; text++)
        if (starts(text, word)) return 1;
    return 0;
}

/* Who posted how often this minute (cleared by every_minute). */
static struct { char who[16]; int n; } g_recent[32];

static int same(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

static int posts_this_minute(const char *who)
{
    for (unsigned i = 0; i < 32; i++) {
        if (g_recent[i].who[0] && !same(g_recent[i].who, who)) continue;
        if (!g_recent[i].who[0]) append(g_recent[i].who, who, sizeof g_recent[i].who);
        return ++g_recent[i].n;
    }
    return 0;
}

static void hide(post_t *p, const char *why)
{
    if (!hide_post(p)) return;
    char l[160] = "hid a post by ";
    append(l, p->from, sizeof l);
    append(l, " in ", sizeof l);
    append(l, p->group, sizeof l);
    append(l, ": ", sizeof l);
    append(l, why, sizeof l);
    bot_log(l);
    char n[16] = "";
    kv_get("hidden", n, sizeof n);
    long k = 0;
    for (const char *q = n; *q >= '0' && *q <= '9'; q++) k = k * 10 + (*q - '0');
    n[0] = 0;
    number(n, k + 1, sizeof n);
    kv_set("hidden", n);
}

static void on_post(post_t *p)
{
    for (unsigned i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        if (has(p->text, bad[i])) { hide(p, bad[i]); return; }
    }
    if (posts_this_minute(p->from) > FLOOD_PER_MINUTE) hide(p, "too many posts in a minute");
}

void setup(void) { watch_groups(on_post); }

void on_message(msg_t *m)
{
    char n[16] = "";
    kv_get("hidden", n, sizeof n);
    char line[120] = "Posts hidden so far: ";
    append(line, n[0] ? n : "0", sizeof line);
    reply(m, line);
}

void on_command(cmd_t *c) { result(c, 404, "just write to me"); }

void every_minute(void)
{
    for (unsigned i = 0; i < 32; i++) g_recent[i].who[0] = 0, g_recent[i].n = 0;
}

void on_stop(void) { }
