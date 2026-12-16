/*
 * Karma -- the official XPRS network bot (XPRS.md 3.3). On XPRS she is an
 * X2 callsign you write to in the Chat; on Telegram she is @XPRSkarmabot.
 * The first thing she does is link the two: a Telegram account to the X1
 * of the same person, and back.
 *
 *   on XPRS      link      a one-time code and the t.me link to finish it
 *                <code>    finish a link started on Telegram with /link
 *                unlink, whoami, help
 *   on Telegram  /start <code>  finish a link started on XPRS
 *                /link     a one-time code to send to Karma on XPRS
 *                /unlink, /whoami, /help
 *
 * Each side proves itself: on XPRS the core verified the signature of the
 * message (m->from), on Telegram the Bot API names the account that wrote.
 * A code is random (hal_crypto_random), used once, good for 10 minutes;
 * five wrong codes an hour per sender, then no more tries that hour.
 *
 * The Telegram door is the Bot API over the web (http_get): getUpdates as
 * a long poll, each answer starting the next one, every_minute starting it
 * again when one failed. The token is in her kv ("telegram_token"), put
 * there on the server with `xprs-server bot kv`, never in this source.
 */
#include "../../sdk/bot.h"

#define TG_USER_MAX 48
#define CODE_LEN 6
#define CODE_MINUTES 10
#define TRIES_PER_HOUR 5

static char token[128];
static char api[128] = "https://api.telegram.org";
static long minute;          /* minutes since she started: her clock */
static int polling;

/* ── small text helpers ───────────────────────────────────────────────── */

static unsigned len_of(const char *s) { unsigned n = 0; while (s && s[n]) n++; return n; }

static int same(const char *a, const char *b) { return bot__eq(a, b); }

static void lower_trim(char *out, unsigned cap, const char *in)
{
    while (*in == ' ' || *in == '\n' || *in == '\t') in++;
    unsigned o = 0;
    for (; *in && o + 1 < cap; in++) {
        char c = *in;
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        out[o++] = c;
    }
    while (o && (out[o - 1] == ' ' || out[o - 1] == '\n' || out[o - 1] == '\t')) o--;
    out[o] = 0;
}

/* The bare callsign: X1ABCD-2 is X1ABCD on another device (XPRS.md 3.1). */
static void bare_call(char *out, unsigned cap, const char *call)
{
    unsigned o = 0;
    for (; call[o] && call[o] != '-' && o + 1 < cap; o++) {
        char c = call[o];
        out[o] = (c >= 'a' && c <= 'z') ? (char)(c - 32) : c;
    }
    out[o] = 0;
}

static void url_add(char *dst, const char *text, unsigned cap)
{
    static const char hex[] = "0123456789ABCDEF";
    unsigned n = len_of(dst);
    for (const unsigned char *p = (const unsigned char *)text; *p && n + 4 < cap; p++) {
        unsigned char c = *p;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~') {
            dst[n++] = (char)c;
        } else {
            dst[n++] = '%';
            dst[n++] = hex[c >> 4];
            dst[n++] = hex[c & 15];
        }
    }
    dst[n] = 0;
}

/* ── JSON in: walking a Telegram answer ───────────────────────────────── */

/* The end of the value starting at [p]. */
static const char *j_skip(const char *p)
{
    while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t') p++;
    if (*p == '"') {
        for (p++; *p && *p != '"'; p++) if (*p == '\\' && p[1]) p++;
        return *p ? p + 1 : p;
    }
    if (*p == '{' || *p == '[') {
        int depth = 0;
        for (; *p; p++) {
            if (*p == '"') { p = j_skip(p) - 1; continue; }
            if (*p == '{' || *p == '[') depth++;
            else if (*p == '}' || *p == ']') { if (--depth == 0) return p + 1; }
        }
        return p;
    }
    while (*p && *p != ',' && *p != '}' && *p != ']') p++;
    return p;
}

static const char *j_ws(const char *p)
{
    while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t') p++;
    return p;
}

/* The value of [key] in the object at [obj] (its own keys only), or 0. */
static const char *j_get(const char *obj, const char *key)
{
    const char *p = j_ws(obj);
    if (*p != '{') return 0;
    p++;
    unsigned kn = len_of(key);
    for (;;) {
        p = j_ws(p);
        if (*p != '"') return 0;
        const char *k = p + 1;
        const char *ke = j_skip(p) - 1;
        p = j_ws(ke + 1);
        if (*p != ':') return 0;
        p = j_ws(p + 1);
        if ((unsigned)(ke - k) == kn) {
            unsigned i = 0;
            while (i < kn && k[i] == key[i]) i++;
            if (i == kn) return p;
        }
        p = j_ws(j_skip(p));
        if (*p != ',') return 0;
        p++;
    }
}

static void utf8_put(char *out, unsigned *o, unsigned cap, unsigned cp)
{
    if (cp < 0x80) { if (*o + 1 < cap) out[(*o)++] = (char)cp; }
    else if (cp < 0x800) {
        if (*o + 2 < cap) { out[(*o)++] = (char)(0xC0 | (cp >> 6)); out[(*o)++] = (char)(0x80 | (cp & 63)); }
    } else if (cp < 0x10000) {
        if (*o + 3 < cap) {
            out[(*o)++] = (char)(0xE0 | (cp >> 12));
            out[(*o)++] = (char)(0x80 | ((cp >> 6) & 63));
            out[(*o)++] = (char)(0x80 | (cp & 63));
        }
    } else if (*o + 4 < cap) {
        out[(*o)++] = (char)(0xF0 | (cp >> 18));
        out[(*o)++] = (char)(0x80 | ((cp >> 12) & 63));
        out[(*o)++] = (char)(0x80 | ((cp >> 6) & 63));
        out[(*o)++] = (char)(0x80 | (cp & 63));
    }
}

static unsigned hex4(const char *p)
{
    unsigned v = 0;
    for (int i = 0; i < 4; i++) {
        char c = p[i];
        v <<= 4;
        if (c >= '0' && c <= '9') v |= (unsigned)(c - '0');
        else if (c >= 'a' && c <= 'f') v |= (unsigned)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') v |= (unsigned)(c - 'A' + 10);
        else return 0xFFFD;
    }
    return v;
}

/* A value as text: a string unescaped, a number as written. */
static void j_text(const char *v, char *out, unsigned cap)
{
    unsigned o = 0;
    out[0] = 0;
    if (!v || !cap) return;
    v = j_ws(v);
    if (*v != '"') {
        while (*v && *v != ',' && *v != '}' && *v != ']' && *v != ' ' && o + 1 < cap) out[o++] = *v++;
        out[o] = 0;
        return;
    }
    for (v++; *v && *v != '"'; v++) {
        char c = *v;
        if (c != '\\') { if (o + 1 < cap) out[o++] = c; continue; }
        c = *++v;
        if (!c) break;
        switch (c) {
        case 'n': case 'r': case 't': if (o + 1 < cap) out[o++] = ' '; break;
        case 'u': {
            unsigned cp = hex4(v + 1);
            v += 4;
            if (cp >= 0xD800 && cp < 0xDC00 && v[1] == '\\' && v[2] == 'u') {
                unsigned lo = hex4(v + 3);
                if (lo >= 0xDC00 && lo < 0xE000) { cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00); v += 6; }
            }
            utf8_put(out, &o, cap, cp);
            break;
        }
        default: if (o + 1 < cap) out[o++] = c;
        }
    }
    out[o] = 0;
}

/* ── her database ─────────────────────────────────────────────────────── */

static void db_setup(void)
{
    db_exec("CREATE TABLE IF NOT EXISTS links(tg TEXT PRIMARY KEY, tguser TEXT, x1 TEXT, since TEXT)", 0);
    db_exec("CREATE TABLE IF NOT EXISTS codes(code TEXT PRIMARY KEY, side TEXT, who TEXT, tguser TEXT, made INTEGER)", 0);
    db_exec("CREATE TABLE IF NOT EXISTS tries(who TEXT PRIMARY KEY, n INTEGER)", 0);
    /* Her clock starts again with her: codes from before are gone. */
    db_exec("DELETE FROM codes", 0);
}

static void params1(char *p, unsigned cap, const char *a)
{
    p[0] = 0;
    append(p, "[\"", cap); append_json(p, a, cap); append(p, "\"]", cap);
}

static void params2(char *p, unsigned cap, const char *a, const char *b)
{
    p[0] = 0;
    append(p, "[\"", cap); append_json(p, a, cap);
    append(p, "\",\"", cap); append_json(p, b, cap); append(p, "\"]", cap);
}

/* Too many wrong codes from [who] this hour? Counts this one. */
static int too_many_tries(const char *who)
{
    char p[160], rows[128], n[16];
    params1(p, sizeof p, who);
    db_query("SELECT n FROM tries WHERE who=?", p, rows, sizeof rows);
    json_get(rows, "n", n, sizeof n);
    long k = 0;
    for (const char *c = n; *c >= '0' && *c <= '9'; c++) k = k * 10 + (*c - '0');
    if (k >= TRIES_PER_HOUR) return 1;
    db_exec("INSERT OR REPLACE INTO tries(who,n) VALUES(?, COALESCE((SELECT n FROM tries WHERE who=?),0)+1)",
            (params2(p, sizeof p, who, who), p));
    return 0;
}

static void new_code(char *code)
{
    static const char abc[] = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";
    unsigned char r[CODE_LEN];
    hal_crypto_random((char *)r, CODE_LEN);
    for (int i = 0; i < CODE_LEN; i++) code[i] = abc[r[i] % 32];
    code[CODE_LEN] = 0;
}

static void keep_code(const char *code, const char *side, const char *who, const char *tguser)
{
    char p[400], m[24] = "";
    number(m, minute, sizeof m);
    params2(p, sizeof p, side, who);
    db_exec("DELETE FROM codes WHERE side=? AND who=?", p);
    p[0] = 0;
    append(p, "[\"", sizeof p); append_json(p, code, sizeof p);
    append(p, "\",\"", sizeof p); append_json(p, side, sizeof p);
    append(p, "\",\"", sizeof p); append_json(p, who, sizeof p);
    append(p, "\",\"", sizeof p); append_json(p, tguser, sizeof p);
    append(p, "\",", sizeof p); append(p, m, sizeof p); append(p, "]", sizeof p);
    db_exec("INSERT OR REPLACE INTO codes(code,side,who,tguser,made) VALUES(?,?,?,?,?)", p);
}

/* Take a code of [side]: 1 with who/tguser filled, and the code is spent. */
static int take_code(const char *code, const char *side, char *who, unsigned wcap,
                     char *tguser, unsigned tcap)
{
    char p[160], rows[400], up[16];
    unsigned o = 0;
    for (const char *c = code; *c && o < CODE_LEN; c++) {
        char ch = *c;
        if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
        up[o++] = ch;
    }
    up[o] = 0;
    if (o != CODE_LEN || code[o]) return 0;
    params2(p, sizeof p, up, side);
    db_query("SELECT who, tguser FROM codes WHERE code=? AND side=?", p, rows, sizeof rows);
    json_get(rows, "who", who, wcap);
    json_get(rows, "tguser", tguser, tcap);
    if (!who[0]) return 0;
    params1(p, sizeof p, up);
    db_exec("DELETE FROM codes WHERE code=?", p);
    return 1;
}

/* What [col] names, by tg or x1: 1 when there is a link. */
static int link_of(const char *col, const char *value, char *tg, unsigned tgcap,
                   char *tguser, unsigned ucap, char *x1, unsigned xcap)
{
    char p[160], rows[400];
    params1(p, sizeof p, value);
    if (same(col, "tg")) db_query("SELECT tg, tguser, x1 FROM links WHERE tg=?", p, rows, sizeof rows);
    else db_query("SELECT tg, tguser, x1 FROM links WHERE x1=?", p, rows, sizeof rows);
    json_get(rows, "tg", tg, tgcap);
    json_get(rows, "tguser", tguser, ucap);
    json_get(rows, "x1", x1, xcap);
    return tg[0] != 0;
}

/* ── the Telegram door ────────────────────────────────────────────────── */

static void sent(int status, const char *body, int len, void *ctx)
{
    (void)body; (void)len; (void)ctx;
    if (status != 200) {
        char l[64] = "telegram: sendMessage answered ";
        number(l, status, sizeof l);
        bot_log(l);
    }
}

static void tg_say(const char *chat, const char *text)
{
    if (!token[0] || !chat[0]) return;
    static char url[2400];
    url[0] = 0;
    append(url, api, sizeof url);
    append(url, "/bot", sizeof url);
    append(url, token, sizeof url);
    append(url, "/sendMessage?chat_id=", sizeof url);
    url_add(url, chat, sizeof url);
    append(url, "&text=", sizeof url);
    url_add(url, text, sizeof url);
    if (http_get(url, sent, 0) != 0) bot_log("telegram: no free slot to send");
}

/* Help, written for people: what she does, how to start, what else. */
static void tg_help(const char *chat)
{
    static char t[900];
    t[0] = 0;
    append(t, "Hi, I am Karma, from the XPRS network!\n\n"
              "I can link this Telegram account with your XPRS callsign, so your "
              "friends can find you in both places.\n\n"
              "Just send /link and I will give you a short code. Then open the "
              "XPRS app, write to me in the Chat (I am ", sizeof t);
    append(t, me(), sizeof t);
    append(t, ") and paste the code there.\n\n"
              "Already in the XPRS app? Write link to me there and tap the link "
              "I send you.\n\n"
              "You can check your link any time with /whoami, or remove it with "
              "/unlink.", sizeof t);
    tg_say(chat, t);
}

/* On XPRS she is a general helper: nothing here is about one network. */
static const char *help_x =
    "Hi, I am Karma! I look after things here on the XPRS network, and I keep "
    "learning new tricks. If you are on other networks too, write link and I "
    "will connect them to your callsign. Write whoami any time to see what is "
    "connected, or unlink to undo it. Just write to me whenever you need "
    "something.";

/* Link Telegram account [tg] (@[tguser]) to [x1], telling both sides. */
static void make_link(const char *tg, const char *tguser, const char *x1)
{
    char otg[32], ou[TG_USER_MAX], ox[16];
    /* The X1 had another Telegram account: that one is told it is gone. */
    if (link_of("x1", x1, otg, sizeof otg, ou, sizeof ou, ox, sizeof ox) && !same(otg, tg)) {
        tg_say(otg, "Just so you know, your XPRS callsign is now linked to a different Telegram account, so this one is no longer linked.");
    }
    char p[400];
    params1(p, sizeof p, x1);
    db_exec("DELETE FROM links WHERE x1=?", p);
    p[0] = 0;
    append(p, "[\"", sizeof p); append_json(p, tg, sizeof p);
    append(p, "\",\"", sizeof p); append_json(p, tguser, sizeof p);
    append(p, "\",\"", sizeof p); append_json(p, x1, sizeof p);
    append(p, "\",\"\"]", sizeof p);
    db_exec("INSERT OR REPLACE INTO links(tg,tguser,x1,since) VALUES(?,?,?,?)", p);
    char t[160] = "All set! This Telegram account is now linked to ";
    append(t, x1, sizeof t);
    append(t, " on XPRS.", sizeof t);
    tg_say(tg, t);
    /* Said unsealed, so it names no account: whoami answers in private. */
    send_to(x1, "All set, your account is now connected to this callsign. Write whoami if you want to check.");
    char l[96] = "linked ";
    append(l, x1, sizeof l);
    bot_log(l);
}

static void on_telegram(const char *chat, const char *tg, const char *tguser, const char *text)
{
    char cmd[300];
    lower_trim(cmd, sizeof cmd, text);
    char ttg[32], tu[TG_USER_MAX], tx[16];
    if (starts(cmd, "/start") && cmd[6] == ' ') {
        char who[32], unused[TG_USER_MAX];
        const char *code = text;
        while (*code && *code != ' ') code++;
        while (*code == ' ') code++;
        if (too_many_tries(tg)) {
            tg_say(chat, "That is a few too many wrong codes. Give it an hour and try again.");
        } else if (take_code(code, "x", who, sizeof who, unused, sizeof unused)) {
            make_link(tg, tguser, who);
        } else {
            tg_say(chat, "Hmm, I do not recognise that code. It may have expired, so write link to me in the XPRS app for a fresh one.");
        }
    } else if (same(cmd, "/link") || starts(cmd, "/link@")) {
        char code[CODE_LEN + 1], t[200] = "Here is your code: ";
        new_code(code);
        keep_code(code, "t", tg, tguser);
        append(t, code, sizeof t);
        append(t, "\nWrite it to me in the Chat of the XPRS app within the next 10 minutes.", sizeof t);
        tg_say(chat, t);
    } else if (same(cmd, "/whoami") || starts(cmd, "/whoami@")) {
        if (link_of("tg", tg, ttg, sizeof ttg, tu, sizeof tu, tx, sizeof tx)) {
            char t[120] = "This account is linked to ";
            append(t, tx, sizeof t);
            append(t, " on XPRS.", sizeof t);
            tg_say(chat, t);
        } else {
            tg_say(chat, "This account is not linked yet. Send /link whenever you want to set it up.");
        }
    } else if (same(cmd, "/unlink") || starts(cmd, "/unlink@")) {
        if (link_of("tg", tg, ttg, sizeof ttg, tu, sizeof tu, tx, sizeof tx)) {
            char p[160];
            params1(p, sizeof p, tg);
            db_exec("DELETE FROM links WHERE tg=?", p);
            tg_say(chat, "Done, this account is no longer linked to XPRS.");
            send_to(tx, "Just so you know, the connection with your other account was removed.");
        } else {
            tg_say(chat, "There is nothing linked to remove.");
        }
    } else {
        tg_help(chat);
    }
}

static void poll_telegram(void);

static void polled(int status, const char *body, int len, void *ctx)
{
    (void)len; (void)ctx;
    polling = 0;
    if (status != 200) {
        char l[64] = "telegram: getUpdates answered ";
        number(l, status, sizeof l);
        bot_log(l);
        return; /* every_minute asks again */
    }
    const char *res = j_get(body, "result");
    if (!res || *j_ws(res) != '[') return;
    long last = -1;
    const char *p = j_ws(res) + 1;
    while (*(p = j_ws(p)) == '{') {
        const char *u = p;
        p = j_ws(j_skip(p));
        char id[24];
        j_text(j_get(u, "update_id"), id, sizeof id);
        long v = 0;
        for (const char *c = id; *c >= '0' && *c <= '9'; c++) v = v * 10 + (*c - '0');
        if (v > last) last = v;
        const char *m = j_get(u, "message");
        if (m) {
            const char *chat = j_get(m, "chat"), *from = j_get(m, "from");
            char type[16], chat_id[32], tg[32], user[TG_USER_MAX], bot[8], text[1200];
            j_text(chat ? j_get(chat, "type") : 0, type, sizeof type);
            j_text(chat ? j_get(chat, "id") : 0, chat_id, sizeof chat_id);
            j_text(from ? j_get(from, "id") : 0, tg, sizeof tg);
            j_text(from ? j_get(from, "username") : 0, user, sizeof user);
            j_text(from ? j_get(from, "is_bot") : 0, bot, sizeof bot);
            j_text(j_get(m, "text"), text, sizeof text);
            /* Private chats only, with people: groups wait for later. */
            if (same(type, "private") && tg[0] && !same(bot, "true") && text[0]) {
                on_telegram(chat_id, tg, user, text);
            }
        }
        if (*p != ',') break;
        p++;
    }
    if (last >= 0) {
        char off[24] = "";
        number(off, last + 1, sizeof off);
        kv_set("telegram_offset", off);
    }
    poll_telegram();
}

static void poll_telegram(void)
{
    if (!token[0] || polling) return;
    static char url[400];
    char off[24];
    url[0] = 0;
    append(url, api, sizeof url);
    append(url, "/bot", sizeof url);
    append(url, token, sizeof url);
    append(url, "/getUpdates?timeout=15&limit=5&allowed_updates=%5B%22message%22%5D", sizeof url);
    if (kv_get("telegram_offset", off, sizeof off) > 0) {
        append(url, "&offset=", sizeof url);
        append(url, off, sizeof url);
    }
    if (http_get(url, polled, 0) == 0) polling = 1;
}

/* ── the XPRS door ────────────────────────────────────────────────────── */

void setup(void)
{
    db_setup();
    kv_get("telegram_token", token, sizeof token);
    char a[128];
    if (kv_get("telegram_api", a, sizeof a) > 0) bot__cpy(api, a, sizeof api);
    bot_log(token[0] ? "Karma: up, Telegram door open" : "Karma: up, no Telegram token");
    poll_telegram();
}

void on_message(msg_t *m)
{
    char x1[16], cmd[300];
    bare_call(x1, sizeof x1, m->from);
    lower_trim(cmd, sizeof cmd, m->text);
    char tg[32], tu[TG_USER_MAX], tx[16];
    if (same(cmd, "link")) {
        char code[CODE_LEN + 1], t[300] = "Here you go: open https://t.me/XPRSkarmabot?start=";
        new_code(code);
        keep_code(code, "x", x1, "");
        append(t, code, sizeof t);
        append(t, " and tap Start. The link works for the next 10 minutes.", sizeof t);
        reply(m, t);
    } else if (same(cmd, "whoami")) {
        if (link_of("x1", x1, tg, sizeof tg, tu, sizeof tu, tx, sizeof tx)) {
            char t[160] = "Your callsign is connected to ";
            append(t, tu[0] ? "@" : "number ", sizeof t);
            append(t, tu[0] ? tu : tg, sizeof t);
            append(t, " on Telegram.", sizeof t);
            reply(m, t);
        } else {
            reply(m, "Nothing is connected to your callsign yet. Write link whenever you want to set it up.");
        }
    } else if (same(cmd, "unlink")) {
        if (link_of("x1", x1, tg, sizeof tg, tu, sizeof tu, tx, sizeof tx)) {
            char p[160];
            params1(p, sizeof p, x1);
            db_exec("DELETE FROM links WHERE x1=?", p);
            reply(m, "Done, I removed the connection.");
            tg_say(tg, "Just so you know, your XPRS callsign is no longer linked to this account.");
        } else {
            reply(m, "There is nothing connected to remove.");
        }
    } else if (len_of(cmd) == CODE_LEN) {
        char who[32], tguser[TG_USER_MAX];
        if (too_many_tries(x1)) {
            reply(m, "That is a few too many wrong codes. Give it an hour and try again.");
        } else if (take_code(cmd, "t", who, sizeof who, tguser, sizeof tguser)) {
            make_link(who, tguser, x1);
            reply(m, "All set, you are connected! Write whoami if you want to check.");
        } else {
            reply(m, "Hmm, I do not recognise that code. It may have expired, so ask for a fresh one and try again.");
        }
    } else {
        reply(m, help_x);
    }
}

void on_command(cmd_t *c) { result(c, 404, "I prefer a chat: just write to me, or write help."); }

void every_minute(void)
{
    minute++;
    char p[64], m[24] = "";
    number(m, minute - CODE_MINUTES, sizeof m);
    p[0] = 0;
    append(p, "[", sizeof p); append(p, m, sizeof p); append(p, "]", sizeof p);
    db_exec("DELETE FROM codes WHERE made < ?", p);
    if (minute % 60 == 0) db_exec("DELETE FROM tries", 0);
    poll_telegram();
}

void on_stop(void) { }
