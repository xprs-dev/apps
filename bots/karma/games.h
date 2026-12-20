/*
 * games.h -- games with Karma, and the context a conversation is in.
 * Included by karma.c after her Telegram words; her private chats on
 * Telegram and 1:1 chats on XPRS pass here first, groups never do.
 *
 * The context is what a person is doing with her right now: an app and
 * its state, one row per person in table ctx (who is "t<telegram id>" or
 * "x<X1>"). While a person has one, what they write goes to that app
 * first; a command ends it (/stop says so, any other runs as usual), and
 * one nobody touched for CTX_IDLE_MIN minutes is dropped by every_minute.
 * A new game is an app here: start it, give it a line, end it.
 *
 *   /games        the list of games: on Telegram as keyboard buttons, on
 *                 XPRS as words ("send 1")
 *   Guess the number   she thinks of a number from 1 to 100, the person
 *                 has GUESS_TRIES guesses, each answered Higher or Lower;
 *                 a guess that is no number, out of 1 to 100 or outside
 *                 what her answers already ruled out costs nothing
 *
 * Telegram answers are in the language of whoever wrote (lang/), XPRS
 * answers in English (her XPRS words have no language of their own).
 */

#define CTX_IDLE_MIN 30
#define GUESS_TRIES 5

/* Where an answer goes: a Telegram chat (in [lang]) or an XPRS message. */
typedef struct { const char *chat; int lang; msg_t *m; } talk_t;

static void games_setup(void)
{
    db_exec("CREATE TABLE IF NOT EXISTS ctx(who TEXT PRIMARY KEY, app TEXT, state TEXT, seen INTEGER)", 0);
    /* Her clock starts again with her: what was going on gets the full
     * idle time from now. */
    db_exec("UPDATE ctx SET seen=0", 0);
}

static void ctx_set(const char *who, const char *app, const char *state)
{
    char p[200], n[16] = "";
    number(n, minute, sizeof n);
    p[0] = 0;
    append(p, "[\"", sizeof p); append_json(p, who, sizeof p);
    append(p, "\",\"", sizeof p); append_json(p, app, sizeof p);
    append(p, "\",\"", sizeof p); append_json(p, state, sizeof p);
    append(p, "\",", sizeof p); append(p, n, sizeof p); append(p, "]", sizeof p);
    db_exec("INSERT OR REPLACE INTO ctx(who,app,state,seen) VALUES(?,?,?,?)", p);
}

/* The app [who] is in, "" when none, and its state. */
static void ctx_get(const char *who, char *app, unsigned acap, char *state, unsigned scap)
{
    char p[96], rows[300];
    params1(p, sizeof p, who);
    db_query("SELECT app,state FROM ctx WHERE who=?", p, rows, sizeof rows);
    if (!json_get(rows, "app", app, acap)) app[0] = 0;
    if (!json_get(rows, "state", state, scap)) state[0] = 0;
}

static void ctx_end(const char *who)
{
    char p[96];
    params1(p, sizeof p, who);
    db_exec("DELETE FROM ctx WHERE who=?", p);
}

static void ctx_expire(void)
{
    char p[32], m[24] = "";
    number(m, minute - CTX_IDLE_MIN, sizeof m);
    p[0] = 0;
    append(p, "[", sizeof p); append(p, m, sizeof p); append(p, "]", sizeof p);
    db_exec("DELETE FROM ctx WHERE seen < ?", p);
}

/* [tpl] with {a} and {b} as numbers. */
static void fill_ab(char *out, unsigned cap, const char *tpl, long a, long b)
{
    out[0] = 0;
    for (const char *p = tpl; *p;) {
        if (starts(p, "{a}") || starts(p, "{b}")) {
            char n[24] = "";
            number(n, p[1] == 'a' ? a : b, sizeof n);
            append(out, n, cap);
            p += 3;
            continue;
        }
        char one[2] = {*p++, 0};
        append(out, one, cap);
    }
}

/* Words [key] in the language of [t]: XPRS is always English. */
static const char *words(const talk_t *t, int key) { return kl_text[t->m ? 0 : t->lang][key]; }

/* Says [text]; on Telegram with [markup] ("" for none). */
static void talk(const talk_t *t, const char *text, const char *markup)
{
    if (t->m) reply(t->m, text);
    else tg_say_html(t->chat, text, markup);
}

/* Buttons under her message, one per game: a tap comes back as the line
 * "/play <game>" (a callback_query, karma.c). A reply keyboard instead
 * did not show on a phone (2026-12-20); buttons under a message always do. */
static void games_keyboard(const talk_t *t, char *out, unsigned cap)
{
    out[0] = 0;
    append(out, "{\"inline_keyboard\":[[{\"text\":\"", cap);
    append_json(out, words(t, L_GAMES_GUESS), cap);
    append(out, "\",\"callback_data\":\"/play guess\"}]]}", cap);
}

/* A number from 1 to 100, each as likely (hal_crypto_random). */
static long guess_pick(void)
{
    for (;;) {
        unsigned char r[8];
        hal_crypto_random((char *)r, sizeof r);
        for (unsigned i = 0; i < sizeof r; i++) if (r[i] < 200) return r[i] % 100 + 1;
    }
}

/* The state of a round, "secret,tries,lo,hi". */
static void guess_state(char *out, unsigned cap, long secret, long tries, long lo, long hi)
{
    long v[4] = {secret, tries, lo, hi};
    out[0] = 0;
    for (int i = 0; i < 4; i++) {
        char n[16] = "";
        if (i) append(out, ",", cap);
        number(n, v[i], sizeof n);
        append(out, n, cap);
    }
}

static int guess_read(const char *state, long v[4])
{
    const char *c = state;
    for (int i = 0; i < 4; i++) {
        if (*c < '0' || *c > '9') return 0;
        v[i] = 0;
        while (*c >= '0' && *c <= '9') v[i] = v[i] * 10 + (*c++ - '0');
        if (i < 3 && *c++ != ',') return 0;
    }
    return 1;
}

static void guess_start(const char *who, const talk_t *t)
{
    char st[48], text[400];
    guess_state(st, sizeof st, guess_pick(), 0, 1, 100);
    ctx_set(who, "guess", st);
    fill_ab(text, sizeof text, words(t, L_GUESS_START), GUESS_TRIES, 0);
    talk(t, text, "");
}

/* A round over: [text], and the way to play again: on Telegram the
 * button under it, on XPRS "send 1" (the list is open again). */
static void guess_over(const char *who, const talk_t *t, const char *text)
{
    if (t->m) {
        char line[500];
        line[0] = 0;
        append(line, text, sizeof line);
        append(line, " ", sizeof line);
        append(line, words(t, L_GAMES_AGAIN_X), sizeof line);
        ctx_set(who, "games", "");
        talk(t, line, "");
        return;
    }
    char kb[300];
    ctx_end(who);
    games_keyboard(t, kb, sizeof kb);
    talk(t, text, kb);
}

static void guess_line(const char *who, const talk_t *t, const char *state, const char *line)
{
    long v[4], n = 0;
    char text[400];
    if (!guess_read(state, v)) { ctx_end(who); return; }
    long secret = v[0], tries = v[1], lo = v[2], hi = v[3];
    int digits = 0;
    const char *c = line;
    while (*c >= '0' && *c <= '9' && digits < 4) { n = n * 10 + (*c++ - '0'); digits++; }
    if (!digits || *c || n < 1 || n > 100) {
        fill_ab(text, sizeof text, words(t, L_GUESS_NOTNUM), lo, hi);
        talk(t, text, "");
        ctx_set(who, "guess", state);
        return;
    }
    if (n < lo || n > hi) {
        fill_ab(text, sizeof text, words(t, L_GUESS_OUTSIDE), lo, hi);
        talk(t, text, "");
        ctx_set(who, "guess", state);
        return;
    }
    tries++;
    if (n == secret) {
        fill_ab(text, sizeof text, words(t, tries == 1 ? L_GUESS_WON1 : L_GUESS_WON), secret, tries);
        guess_over(who, t, text);
        return;
    }
    if (tries >= GUESS_TRIES) {
        fill_ab(text, sizeof text, words(t, L_GUESS_LOST), secret, 0);
        guess_over(who, t, text);
        return;
    }
    if (n < secret) lo = n + 1; else hi = n - 1;
    char st[48], left[200];
    guess_state(st, sizeof st, secret, tries, lo, hi);
    ctx_set(who, "guess", st);
    long l = GUESS_TRIES - tries;
    fill_ab(left, sizeof left, words(t, l == 1 ? L_GUESS_LAST : L_GUESS_LEFT), l, 0);
    text[0] = 0;
    append(text, words(t, n < secret ? L_GUESS_HIGHER : L_GUESS_LOWER), sizeof text);
    append(text, " ", sizeof text);
    append(text, left, sizeof text);
    talk(t, text, "");
}

/* The name of a game in any of her languages (a keyboard button). */
static int is_guess_name(const char *cmd)
{
    for (int i = 0; i < (int)(sizeof kl_codes / sizeof kl_codes[0]); i++) {
        char name[64];
        lower_trim(name, sizeof name, kl_text[i][L_GAMES_GUESS]);
        if (same(cmd, name)) return 1;
    }
    return 0;
}

static void games_menu(const char *who, const talk_t *t)
{
    ctx_set(who, "games", "");
    if (t->m) {
        talk(t, words(t, L_GAMES_MENU_X), "");
    } else {
        char kb[300];
        games_keyboard(t, kb, sizeof kb);
        talk(t, words(t, L_GAMES_MENU), kb);
    }
}

/* What [who] wrote ([cmd]: lowercased and trimmed), if it is for a game:
 * 1 when answered here, 0 for her usual commands. */
static int games_take(const char *who, const talk_t *t, const char *cmd)
{
    char app[16], state[64];
    ctx_get(who, app, sizeof app, state, sizeof state);
    if (same(cmd, "/games") || starts(cmd, "/games@")) {
        games_menu(who, t);
        return 1;
    }
    if (same(cmd, "/play guess")) {   /* a button under her message */
        guess_start(who, t);
        return 1;
    }
    if (cmd[0] == '/') {
        if (!app[0]) return 0;
        ctx_end(who);
        if (!same(cmd, "/stop") && !starts(cmd, "/stop@")) return 0;
        long v[4];
        char text[300];
        if (same(app, "guess") && guess_read(state, v)) {
            fill_ab(text, sizeof text, words(t, L_GUESS_STOPPED), v[0], 0);
        } else {
            text[0] = 0;
            append(text, words(t, L_GAMES_STOPPED), sizeof text);
        }
        talk(t, text, "");
        return 1;
    }
    if (same(app, "guess")) {
        guess_line(who, t, state, cmd);
        return 1;
    }
    if (is_guess_name(cmd) || (same(app, "games") && same(cmd, "1"))) {
        guess_start(who, t);
        return 1;
    }
    if (app[0]) ctx_end(who);   /* the list was shown, and they moved on */
    return 0;
}
