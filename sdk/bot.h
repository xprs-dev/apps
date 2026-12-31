/*
 * bot.h -- a bot's script, Arduino style (XPRS.md 3.3).
 *
 * A bot is a program with an X2 callsign of its own. Its key, its
 * signature and the gate in front of it (who may command it, how far it
 * reaches, the budget for strangers) are the core's; a script is what it
 * DOES. Write five functions and include this file:
 *
 *   #include "../sdk/bot.h"
 *
 *   void setup(void)              { }    // once, when the bot starts
 *   void on_message(msg_t *m)     { reply(m, "hello"); }
 *   void on_command(cmd_t *c)     { result(c, 404, "unknown"); }
 *   void every_minute(void)       { }    // once a minute while it runs
 *   void on_stop(void)            { }    // before it is stopped
 *
 * What a script can do, all of it through the host (wapp-interfaces.md):
 *
 *   reply(m, text)           answer a message (sealed if it came sealed)
 *   result(c, code, text)    answer a command: 200 done, 400 bad
 *                            arguments, 404 unknown, 500 failed
 *   send_to(call, text)      write to somebody (they may not answer back)
 *   http_get(url, done, ctx) fetch a web page; done(status, body, len,
 *                            ctx) is called when it is in
 *   http_post(url, headers, body, len, done, ctx)
 *                            send bytes (a form, a picture), answered the same
 *   ask_ai(question, done, ctx)  ask the AI the owner set up
 *   bot_turn()               a number that changes with every call the
 *                            host makes into the script: each call has a
 *                            budget, so heavy work is spread one per turn
 *   db_exec(sql, params) / db_query(sql, params, out, cap)
 *                            the bot's own database (zx, SQL), params a
 *                            JSON array or 0
 *   kv_get(key, out, cap) / kv_set(key, value)   small values
 *   bot_log(text)            a line in the bot's Log
 *   me()                     the bot's callsign
 *   owner()                  its owner's callsign (who made it)
 *   append(dst, src, cap)    add text to a buffer, never past cap
 *   number(dst, n, cap)      add a number to a buffer
 *   field(row, key, out, cap)  any field of the packet (msg_t.row,
 *                            cmd_t.row): "cmd", "arg", "r", "ts", ...
 *   json_get(json, key, out, cap)  one key of a JSON object (a web API's
 *                            answer); of the first row, given db_query's
 *   append_json(dst, text, cap)  add text made safe inside "..." of JSON
 *                            (db_exec's params)
 *   watch_likes(fn)          fn(like_t *l) for every like in those groups
 *   watch_groups(fn)         fn(post_t *p) for every post in the owner's
 *                            groups (p->group, from, id, text)
 *   hide_post(p)             hide that post, where the owner moderates
 *
 * A chat bot needs no "/": on_message gets every word written to it.
 *
 * No clock but every_minute, no sockets, no radio: messages travel as
 * the core decides. A script that runs too long is stopped by the host.
 */
#ifndef XPRS_BOT_H
#define XPRS_BOT_H

#include <stdint.h>

#include "../hal/xprs_wasm_hal.h"
#include "wapp_ai.h"
#include "wapp_xprs.h"

typedef struct {
    const char *from;   /* who wrote, "X1ABCD" */
    const char *id;     /* the message's identifier, for a reply */
    const char *text;   /* the words, opened if they came sealed */
    int sealed;         /* it came sealed: the reply leaves sealed */
    const char *row;    /* the whole packet as the core handed it */
} msg_t;

typedef struct {
    const char *from;   /* who commanded (the core checked they may) */
    const char *id;     /* the command's identifier */
    const char *word;   /* cmd: the command word */
    const char *arg;    /* arg: its arguments, "" when none */
    const char *text;   /* m: words, for cmd:interpret */
    const char *row;
} cmd_t;

void setup(void);
void on_message(msg_t *m);
void on_command(cmd_t *c);
void every_minute(void);
void on_stop(void);

/* ── small string helpers ─────────────────────────────────────────────── */
static unsigned bot__len(const char *s) { unsigned n = 0; while (s && s[n]) n++; return n; }
static void bot__cpy(char *d, const char *s, unsigned cap)
{
    unsigned i = 0;
    if (!cap) return;
    for (; s && s[i] && i + 1 < cap; i++) d[i] = s[i];
    d[i] = 0;
}
static void bot__cat(char *d, const char *s, unsigned cap)
{
    unsigned n = bot__len(d);
    if (n < cap) bot__cpy(d + n, s, cap - n);
}
static int bot__eq(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

/* Does [s] begin with [p], whatever the case? For "/weather" and the like. */
static int starts(const char *s, const char *p)
{
    for (; *p; s++, p++) {
        char a = *s, b = *p;
        if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
        if (b >= 'A' && b <= 'Z') b = (char)(b + 32);
        if (a != b) return 0;
    }
    return 1;
}

/* ── JSON in: one key of an object ────────────────────────────────────── */
static int bot__get(const char *json, const char *key, char *out, unsigned cap)
{
    const char *e = json + bot__len(json);
    const char *v = wapp_ai__get(json, e, key);
    out[0] = 0;
    if (!v) return 0;
    if (*v == '"') return wapp_ai__str(v, e, out, cap);
    unsigned o = 0;
    while (v < e && *v != ',' && *v != '}' && *v != ']' && o + 1 < cap) out[o++] = *v++;
    out[o] = 0;
    return 1;
}

/* A field of a packet row: the core parsed the packet and put it on the row
 * as its JSON form ("packet":{"t":"command","cmd":..}); a bot never reads
 * the wire. */
static int field(const char *row, const char *key, char *out, unsigned cap)
{
    if (pkt_get(row, key, out, cap)) return 1;
    /* A row the core hands a bot keeps the packet as pairs, in order:
     * "fields":[["t","command"],["cmd","ztopic"],...]. */
    const char *p = row ? pkt__member(row, "fields") : 0;
    if (!p || *p != '[') return 0;
    p = pkt__ws(p + 1);
    while (*p == '[') {
        const char *k = pkt__ws(p + 1);
        const char *v = pkt__ws(pkt__skip(k));
        char name[24];
        if (*v == ',' && pkt__str(k, name, sizeof name) && bot__eq(name, key))
            return pkt__str(pkt__ws(v + 1), out, cap);
        p = pkt__ws(pkt__skip(p));
        if (*p != ',') return 0;
        p = pkt__ws(p + 1);
    }
    return 0;
}

/* ── JSON: a web API's answer, a database row ─────────────────────────── */
/* One key of an object, as text ("" when missing). Given an array (the rows
 * db_query writes), the first element's. */
static int json_get(const char *json, const char *key, char *out, unsigned cap)
{
    while (*json == ' ' || *json == '\n') json++;
    if (*json == '[') {
        json++;
        while (*json && *json != '{' && *json != ']') json++;
    }
    return bot__get(json, key, out, cap);
}

/* Add [text] to [dst] made safe inside a JSON string: quotes, backslashes
 * and new lines escaped (a message as a db_exec parameter). */
static void append_json(char *dst, const char *text, unsigned cap)
{
    unsigned o = wapp_ai__esc(dst, bot__len(dst), cap, text);
    dst[o] = 0;
}

/* ── who the bot is ───────────────────────────────────────────────────── */
static char bot__me[16], bot__owner[16];
static int bot__started;
static uint32_t bot__turn;

/* A number that changes with every call the host makes into the script
 * (one call may hand it several events). Each call has a budget of
 * instructions, so a script with heavy steps does one per turn. */
static uint32_t bot_turn(void) { return bot__turn; }
static const char *me(void) { return bot__me; }
static const char *owner(void) { return bot__owner; }

static void append(char *dst, const char *src, unsigned cap) { bot__cat(dst, src, cap); }

static void number(char *dst, long n, unsigned cap)
{
    char t[24];
    unsigned j = 0;
    int neg = n < 0;
    unsigned long v = neg ? (unsigned long)(-n) : (unsigned long)n;
    do { t[j++] = (char)('0' + v % 10); v /= 10; } while (v && j < sizeof t - 1);
    if (neg) bot__cat(dst, "-", cap);
    char r[24];
    unsigned k = 0;
    while (j) r[k++] = t[--j];
    r[k] = 0;
    bot__cat(dst, r, cap);
}

/* ── saying ───────────────────────────────────────────────────────────── */

/* Words made fit for one line of a packet: no line breaks, cut to [max]
 * bytes at a character boundary. */
static void bot__line(char *out, unsigned cap, const char *text, unsigned max)
{
    unsigned o = 0;
    while (*text == ' ' || *text == '\n') text++;
    for (; *text && o + 1 < cap && o < max; text++) {
        char c = *text;
        if (c == '\n' || c == '\r' || c == '\t') c = ' ';
        if (c == ' ' && o && out[o - 1] == ' ') continue;
        out[o++] = c;
    }
    while (o && *text && ((unsigned char)*text & 0xC0) == 0x80) { o--; text--; }
    while (o && out[o - 1] == ' ') o--;
    out[o] = 0;
}

/* Unix seconds [t] as an XPRS time, "2026-12-19_08:10:00" (UTC). */
static void bot_ts(long long t, char *out, unsigned cap)
{
    long long days = t / 86400, sec = t % 86400;
    if (sec < 0) { sec += 86400; days -= 1; }
    long long z = days + 719468, era = (z >= 0 ? z : z - 146096) / 146097;
    long long doe = z - era * 146097;
    long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long long y = yoe + era * 400, doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    long long mp = (5 * doy + 2) / 153, d = doy - (153 * mp + 2) / 5 + 1;
    long long mo = mp < 10 ? mp + 3 : mp - 9;
    if (mo <= 2) y += 1;
    long long v[6] = { y, mo, d, sec / 3600, sec / 60 % 60, sec % 60 };
    const char sep[6] = { '-', '-', '_', ':', ':', 0 };
    unsigned o = 0;
    for (int i = 0; i < 6 && o + 6 < cap; i++) {
        long long x = v[i];
        int w = i ? 2 : 4;
        for (int k = w - 1; k >= 0; k--) { out[o + (unsigned)k] = (char)('0' + x % 10); x /= 10; }
        o += (unsigned)w;
        if (sep[i]) out[o++] = sep[i];
    }
    out[o] = 0;
}

/* The packet a bot says, in its JSON form: the core puts it on the wire
 * (t: first; m:, sig:, via: last), signs and airs it. */
static char bot__w[1600];

static int bot__message(const char *to, const char *r, const char *text)
{
    char m[700];
    bot__line(m, sizeof m, text, 600);
    if (!m[0] || !bot__me[0]) return -1;
    bot__w[0] = 0;
    pkt_put(bot__w, sizeof bot__w, "t", "message");
    pkt_put(bot__w, sizeof bot__w, "f", bot__me);
    pkt_put(bot__w, sizeof bot__w, "d", to);
    pkt_put(bot__w, sizeof bot__w, "r", r);
    pkt_put(bot__w, sizeof bot__w, "m", m);
    unsigned n = pkt_end(bot__w, sizeof bot__w);
    return n ? hal_bot_say(bot__w, n) : -1;
}

/* Set when the message or command being handled was answered: bot__packet
 * says in the Log when it was not (the owner's first question when a test
 * message gets nothing back). */
static int bot__answered;

static int reply(msg_t *m, const char *text)
{
    bot__answered = 1;
    return bot__message(m->from, m->id, text);
}

static int send_to(const char *call, const char *text) { return bot__message(call, 0, text); }

static int result(cmd_t *c, int code, const char *text)
{
    bot__answered = 1;
    char m[200], n[8];
    unsigned k = 0;
    int v = code < 0 ? 500 : code;
    char t[8]; unsigned j = 0;
    do { t[j++] = (char)('0' + v % 10); v /= 10; } while (v && j < sizeof t);
    while (j) n[k++] = t[--j];
    n[k] = 0;
    bot__line(m, sizeof m, text ? text : "", 140);
    bot__w[0] = 0;
    pkt_put(bot__w, sizeof bot__w, "t", "result");
    pkt_put(bot__w, sizeof bot__w, "f", bot__me);
    pkt_put(bot__w, sizeof bot__w, "d", c->from);
    pkt_put(bot__w, sizeof bot__w, "r", c->id);
    pkt_put(bot__w, sizeof bot__w, "code", n);
    pkt_put(bot__w, sizeof bot__w, "m", m);
    unsigned len = pkt_end(bot__w, sizeof bot__w);
    return len ? hal_bot_say(bot__w, len) : -1;
}

static void bot_log(const char *text) { hal_log(1, text, bot__len(text)); }

/* ── small values ─────────────────────────────────────────────────────── */
static int kv_get(const char *key, char *out, unsigned cap)
{
    uint32_t n = hal_kv_get(key, bot__len(key), out, cap ? cap - 1 : 0);
    if (n >= cap) n = 0;
    if (cap) out[n] = 0;
    return (int)n;
}
static void kv_set(const char *key, const char *value)
{
    hal_kv_set(key, bot__len(key), value, bot__len(value));
}

/* ── the bot's database ───────────────────────────────────────────────── */
static int32_t bot__db = -1;
static int32_t bot__dbh(void)
{
    static const char name[] = "bot";
    if (bot__db < 0) bot__db = hal_db_open(name, sizeof name - 1);
    return bot__db;
}
static int db_exec(const char *sql, const char *params_json)
{
    return hal_db_exec(bot__dbh(), sql, bot__len(sql), params_json,
                       params_json ? bot__len(params_json) : 0);
}
static int db_query(const char *sql, const char *params_json, char *out, unsigned cap)
{
    int32_t n = hal_db_query(bot__dbh(), sql, bot__len(sql), params_json,
                             params_json ? bot__len(params_json) : 0, out,
                             cap ? cap - 1 : 0);
    if (n >= 0 && (unsigned)n < cap) out[n] = 0;
    else if (cap) out[0] = 0;
    return n;
}

/* ── the web ──────────────────────────────────────────────────────────── */
typedef void (*http_done_t)(int status, const char *body, int len, void *ctx);
#define BOT_HTTP_MAX 4
#ifndef BOT_BODY_MAX
#define BOT_BODY_MAX 16384
#endif
static struct { int32_t id; http_done_t done; void *ctx; } bot__http[BOT_HTTP_MAX];
static char bot__body[BOT_BODY_MAX];

/* Fetch [url]; [done] is called with its status and up to BOT_BODY_MAX
 * bytes of the page. Returns 0, or -1 when four are already waiting. */
static int http_get(const char *url, http_done_t done, void *ctx)
{
    int slot = -1;
    for (int i = 0; i < BOT_HTTP_MAX; i++) if (!bot__http[i].done) { slot = i; break; }
    if (slot < 0) return -1;
    static const char hdr[] = "Accept: */*";
    int32_t id = hal_http_request2(0, url, bot__len(url), hdr, sizeof hdr - 1, 0, 0, 20000);
    if (id < 0) return -1;
    bot__http[slot].id = id;
    bot__http[slot].done = done;
    bot__http[slot].ctx = ctx;
    bot__answered = 1;  /* the answer may come with the page: not left unanswered */
    return 0;
}

/* Send [body] ([len] bytes, binary is fine) to [url] as a POST with the
 * [headers] given, one "Name: value" a line (the Content-Type at least).
 * [done] as for http_get. The bytes are copied when this returns, so the
 * caller may free them at once. Returns 0, or -1 when four are waiting. */
static int http_post(const char *url, const char *headers,
                     const void *body, int len, http_done_t done, void *ctx)
{
    int slot = -1;
    for (int i = 0; i < BOT_HTTP_MAX; i++) if (!bot__http[i].done) { slot = i; break; }
    if (slot < 0) return -1;
    int32_t id = hal_http_request2(1, url, bot__len(url), headers, bot__len(headers),
                                   (const char *)body, (uint32_t)len, 30000);
    if (id < 0) return -1;
    bot__http[slot].id = id;
    bot__http[slot].done = done;
    bot__http[slot].ctx = ctx;
    bot__answered = 1;
    return 0;
}

static void bot__http_done(int32_t id)
{
    for (int i = 0; i < BOT_HTTP_MAX; i++) {
        if (!bot__http[i].done || bot__http[i].id != id) continue;
        http_done_t done = bot__http[i].done;
        void *ctx = bot__http[i].ctx;
        bot__http[i].done = 0;
        int status = hal_http_status(id);
        int len = 0;
        if (hal_http_poll(id) > 0) {
            for (;;) {
                int32_t n = hal_http_read_response(id, bot__body + len,
                                                   (uint32_t)(BOT_BODY_MAX - 1 - len));
                if (n <= 0) break;
                len += n;
                if (len >= BOT_BODY_MAX - 1) break;
            }
        }
        bot__body[len] = 0;
        hal_http_free(id);
        done(status, bot__body, len, ctx);
        return;
    }
}

/* ── the AI ───────────────────────────────────────────────────────────── */
typedef void (*ai_done_t)(int ok, const char *answer, void *ctx);
#define BOT_AI_MAX 4
static struct { char id[8]; ai_done_t done; void *ctx; } bot__ai[BOT_AI_MAX];
static unsigned bot__ai_seq;

static int ask_ai(const char *question, ai_done_t done, void *ctx)
{
    int slot = -1;
    for (int i = 0; i < BOT_AI_MAX; i++) if (!bot__ai[i].done) { slot = i; break; }
    if (slot < 0) return -1;
    unsigned v = ++bot__ai_seq % 100000u;
    char *id = bot__ai[slot].id;
    unsigned k = 0;
    id[k++] = 'q';
    char t[8]; unsigned j = 0;
    do { t[j++] = (char)('0' + v % 10); v /= 10; } while (v && j < sizeof t);
    while (j && k + 1 < sizeof bot__ai[slot].id) id[k++] = t[--j];
    id[k] = 0;
    if (wapp_ai_ask(id, 0, question) != 0) return -1;
    bot__ai[slot].done = done;
    bot__ai[slot].ctx = ctx;
    bot__answered = 1;  /* the answer may come with the AI's: not left unanswered */
    return 0;
}

static int bot__ai_answer(const char *msg, unsigned n)
{
    static char text[4096];
    char id[32];
    int r = wapp_ai_reply(msg, n, id, sizeof id, text, sizeof text);
    if (r == 0) return 0;
    for (int i = 0; i < BOT_AI_MAX; i++) {
        if (!bot__ai[i].done || !bot__eq(bot__ai[i].id, id)) continue;
        ai_done_t done = bot__ai[i].done;
        bot__ai[i].done = 0;
        done(r == 1, text, bot__ai[i].ctx);
        break;
    }
    return 1;
}

/* ── the host calls these ─────────────────────────────────────────────── */
static char bot__ev[8192], bot__topic[48], bot__msg[8192];

/* "on_message returned without an answer to a message from X1ABCD": who
 * wrote, never their words (the Log reaches the app's log too). */
static void bot__unanswered(const char *what, const char *from)
{
    char l[120] = "";
    bot__cat(l, bot__eq(what, "a command") ? "on_command" : "on_message", sizeof l);
    bot__cat(l, " returned without an answer to ", sizeof l);
    bot__cat(l, what, sizeof l);
    bot__cat(l, " from ", sizeof l);
    bot__cat(l, from, sizeof l);
    bot_log(l);
}

/* ── groups: the posts of the owner's groups, and hiding spam ─────────── */
typedef struct {
    const char *group;  /* "X5ABCD" (a closed group) or an open group's name */
    const char *from;   /* who posted it */
    const char *id;     /* its identifier, for hide_post */
    const char *text;   /* its words */
    const char *row;    /* the whole post as the core handed it */
} post_t;

typedef void (*post_fn)(post_t *p);
static post_fn bot__on_post;
static int bot__owner_posts;  /* the owner's posts too (bridge_groups) */

/* From now on [fn] is called with every post this phone reads in its
 * groups (not the owner's own, not the bot's). Usually called in setup. */
static void watch_groups(post_fn fn)
{
    static const char t[] = "xprs.message";
    if (!bot__on_post) hal_event_subscribe(t, sizeof t - 1);
    bot__on_post = fn;
}

/* As watch_groups, and the owner's own posts too: what a bridge needs, which
 * carries everybody's words elsewhere (watch_groups leaves the owner's out,
 * as a moderator has no reason to read them). */
static void bridge_groups(post_fn fn)
{
    watch_groups(fn);
    bot__owner_posts = 1;
}

/* A like (7.5), given or taken back, on a post of the owner's groups. */
typedef struct {
    const char *group;  /* where the post is */
    const char *from;   /* who likes it */
    const char *id;     /* the post's identifier */
    int on;             /* 1 given, 0 taken back */
    const char *row;
} like_t;

typedef void (*like_fn)(like_t *l);
static like_fn bot__on_like;

/* From now on [fn] is called with every like in the owner's groups, the
 * owner's own too, never one this bot carried in. */
static void watch_likes(like_fn fn)
{
    static const char t[] = "xprs.reaction";
    if (!bot__on_like) hal_event_subscribe(t, sizeof t - 1);
    bot__on_like = fn;
}

/* Hide a post from the group (XPRS.md 10.4.1 removal; for an open group,
 * 10.10.4). Works where the owner is a moderator or the admin; the act is
 * signed as the owner's station. 1 when it went out. */
static int hide_post(post_t *p)
{
    int32_t r = hal_xprs_group_moderate(p->group, bot__len(p->group), p->id, bot__len(p->id),
                                        "", 0, 2u);
    if (r == -2) {
        char l[96] = "hide_post: you are not a moderator of ";
        bot__cat(l, p->group, sizeof l);
        bot_log(l);
    }
    return r == 0;
}

/* ── Closed groups the bot runs, with its own key (XPRS.md 10) ────────── */
/* One request to the core (hal_bot_group): [req] is built with pkt_put, the
 * answer lands in bot__ga. 1 when the core said ok. */
static char bot__ga[1024];

static int bot__group(char *req, unsigned cap)
{
    unsigned n = pkt_end(req, cap);
    bot__ga[0] = 0;
    if (!n) return 0;
    int32_t r = hal_bot_group(req, n, bot__ga, sizeof bot__ga - 1);
    bot__ga[r > 0 && r < (int32_t)sizeof bot__ga ? r : 0] = 0;
    char ok[8];
    bot__get(bot__ga, "ok", ok, sizeof ok);
    if (!bot__eq(ok, "true")) {
        char l[160] = "group: ", why[120];
        bot__get(bot__ga, "error", why, sizeof why);
        bot__cat(l, why[0] ? why : "refused", sizeof l);
        bot_log(l);
        return 0;
    }
    return 1;
}

/* Found a closed group named [nick]; the bot is its admin. Its X5 callsign
 * goes in [out]. 1 when founded. */
static int group_found(const char *nick, char *out, unsigned cap)
{
    char q[256] = "";
    pkt_put(q, sizeof q, "op", "found");
    pkt_put(q, sizeof q, "nick", nick);
    out[0] = 0;
    return bot__group(q, sizeof q) && bot__get(bot__ga, "group", out, cap) && out[0];
}

/* Make a folder named [nick] inside group [group], which the bot
 * administers (10.2); the group's members are offered a place in it. Its
 * X5 callsign goes in [out]. 1 when made. */
static int group_folder(const char *group, const char *nick, char *out, unsigned cap)
{
    char q[256] = "";
    pkt_put(q, sizeof q, "op", "folder");
    pkt_put(q, sizeof q, "group", group);
    pkt_put(q, sizeof q, "nick", nick);
    out[0] = 0;
    return bot__group(q, sizeof q) && bot__get(bot__ga, "group", out, cap) && out[0];
}

/* Take [calls] (callsigns or folders, comma separated) out of [group], one
 * the bot administers. 1 when said. */
static int group_remove(const char *group, const char *calls)
{
    char q[384] = "";
    pkt_put(q, sizeof q, "op", "remove");
    pkt_put(q, sizeof q, "group", group);
    pkt_put(q, sizeof q, "calls", calls);
    return bot__group(q, sizeof q);
}

/* Account [data] of network [idtype] told this bot there that it is [call] on
 * XPRS: one half of the link, the person states the other. 1 when kept. */
static int group_person(const char *idtype, const char *data, const char *call)
{
    char q[256] = "";
    pkt_put(q, sizeof q, "op", "person");
    pkt_put(q, sizeof q, "idtype", idtype);
    pkt_put(q, sizeof q, "data", data);
    pkt_put(q, sizeof q, "call", call);
    return bot__group(q, sizeof q);
}

/* Rename group or folder [group], one the bot administers, to [nick]: the
 * words as people write them, accents kept, up to 50 characters (the core
 * keeps them within the format's bounds). 1 when said. */
static int group_rename(const char *group, const char *nick)
{
    char q[384] = "";
    pkt_put(q, sizeof q, "op", "rename");
    pkt_put(q, sizeof q, "group", group);
    pkt_put(q, sizeof q, "nick", nick);
    return bot__group(q, sizeof q);
}

/* The picture of group or folder [group], one the bot administers: an image
 * of [len] bytes (PNG, JPEG or WebP, up to 16 KB; the core makes a larger
 * one small). 1 when it is the group's picture now. */
static int group_picture(const char *group, const void *image, int len)
{
    static const char abc[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    static char q[22400];
    const unsigned char *d = (const unsigned char *)image;
    if (len <= 0 || len > 16384) return 0;
    q[0] = 0;
    pkt_put(q, sizeof q, "op", "picture");
    pkt_put(q, sizeof q, "group", group);
    unsigned n = bot__len(q);
    static const char key[] = ",\"data\":\"";
    for (unsigned i = 0; key[i]; i++) q[n++] = key[i];
    for (int i = 0; i < len; i += 3) {
        unsigned v = (unsigned)d[i] << 16;
        if (i + 1 < len) v |= (unsigned)d[i + 1] << 8;
        if (i + 2 < len) v |= d[i + 2];
        q[n++] = abc[v >> 18 & 63];
        q[n++] = abc[v >> 12 & 63];
        q[n++] = i + 1 < len ? abc[v >> 6 & 63] : '=';
        q[n++] = i + 2 < len ? abc[v & 63] : '=';
    }
    q[n++] = '"';
    q[n] = 0;
    return bot__group(q, sizeof q);
}

/* The picture of [group] drawn: a disc in [color] (0xRRGGBB, in decimal
 * words) with the first letter of [name], for a conversation on another
 * network that has a colour and no image. [color] "" takes the picture
 * back. 1 when it is so now. */
static int group_drawn(const char *group, const char *color, const char *name)
{
    char q[384] = "";
    pkt_put(q, sizeof q, "op", "picture");
    pkt_put(q, sizeof q, "group", group);
    if (color[0]) {
        bot__cat(q, ",\"color\":", sizeof q);
        bot__cat(q, color, sizeof q);
        pkt_put(q, sizeof q, "name", name);
    }
    return bot__group(q, sizeof q);
}

/* The links the bot carried into [group] before it made cards for them get
 * theirs, one after the other in the core: how many, or -1. */
static int group_cards(const char *group)
{
    char q[128] = "", n[16] = "";
    pkt_put(q, sizeof q, "op", "cards");
    pkt_put(q, sizeof q, "group", group);
    if (!bot__group(q, sizeof q) || !bot__get(bot__ga, "links", n, sizeof n)) return -1;
    int v = 0;
    for (unsigned i = 0; n[i] >= '0' && n[i] <= '9'; i++) v = v * 10 + (n[i] - '0');
    return v;
}

/* Field [key] of message [id] of group [group] (one the bot administers),
 * as this station holds it, in [out]. 1 when there is such a message with
 * that field. */
static int group_held(const char *group, const char *id, const char *key, char *out, unsigned cap)
{
    char q[256] = "";
    pkt_put(q, sizeof q, "op", "held");
    pkt_put(q, sizeof q, "group", group);
    pkt_put(q, sizeof q, "id", id);
    out[0] = 0;
    return bot__group(q, sizeof q) && bot__get(bot__ga, key, out, cap) && out[0];
}

/* Where a message of [group] or one of its folders is: by its identifier
 * [id], or, when [mid] is given, by the other network's own id of a message
 * the bot carried in. The group or folder goes in [where] (16), its
 * identifier in [out] (24). 1 when this station holds it. */
static int group_find(const char *group, const char *id, const char *mid, char *where, char *out)
{
    char q[256] = "";
    pkt_put(q, sizeof q, "op", "find");
    pkt_put(q, sizeof q, "group", group);
    pkt_put(q, sizeof q, "id", id);
    pkt_put(q, sizeof q, "mid", mid);
    where[0] = out[0] = 0;
    return bot__group(q, sizeof q) && bot__get(bot__ga, "group", where, 16) &&
           bot__get(bot__ga, "id", out, 24) && out[0];
}

/* Say what else group [group] is (6.3.3): [idtype] a kind such as
 * "telegram", [data] its identities, comma separated ("-" withdraws).
 * Only the admin can. 1 when said. */
static int group_state(const char *group, const char *idtype, const char *data)
{
    char q[384] = "";
    pkt_put(q, sizeof q, "op", "state");
    pkt_put(q, sizeof q, "group", group);
    pkt_put(q, sizeof q, "idtype", idtype);
    pkt_put(q, sizeof q, "data", data);
    return bot__group(q, sizeof q);
}

/* Let [call] (one callsign, or several comma separated) into [group]. */
static int group_add(const char *group, const char *call)
{
    char q[384] = "";
    pkt_put(q, sizeof q, "op", "add");
    pkt_put(q, sizeof q, "group", group);
    pkt_put(q, sizeof q, "calls", call);
    return bot__group(q, sizeof q);
}

/* The group that states [data] of kind [idtype] (the oldest founding, so
 * every station names the same one), in [out]. 1 when there is one. */
static int group_stating(const char *idtype, const char *data, char *out, unsigned cap)
{
    char q[256] = "";
    pkt_put(q, sizeof q, "op", "stating");
    pkt_put(q, sizeof q, "idtype", idtype);
    pkt_put(q, sizeof q, "data", data);
    out[0] = 0;
    return bot__group(q, sizeof q) && bot__get(bot__ga, "group", out, cap) && out[0];
}

/* Words of somebody on another network carried into [group] (9.11.5): the
 * bot is the gateway. [from] is their callsign there ("TG<user id>"),
 * [mid] that network's own id of the message ("<chat>-<message>", so every
 * copy of it is the same packet), [r] what it answers: that network's id
 * of a message carried before ("<chat>-<message>"), or the identifier of an
 * XPRS message, or 0; [at] when it was said there (Unix
 * seconds, 0 for now), [r] the id of the post answered or 0, [text] the
 * words as written (the core puts the line breaks in XPRS form, 7.6). The
 * group must state that network's group and take posts from the bot.
 * 1 when it went out. */
static int carry_post(const char *group, const char *from, const char *mid,
                      long long at, const char *r, const char *text)
{
    char m[900], ts[24] = "";
    unsigned o = 0;
    for (; text && text[o] && o + 1 < sizeof m; o++) m[o] = text[o];
    while (o && text[o] && ((unsigned char)text[o] & 0xC0) == 0x80) o--;
    m[o] = 0;
    if (!m[0]) return 0;
    if (at > 0) bot_ts(at, ts, sizeof ts);
    bot__w[0] = 0;
    pkt_put(bot__w, sizeof bot__w, "t", "message");
    pkt_put(bot__w, sizeof bot__w, "f", from);
    pkt_put(bot__w, sizeof bot__w, "d", group);
    pkt_put(bot__w, sizeof bot__w, "ts", ts);
    pkt_put(bot__w, sizeof bot__w, "r", r);
    pkt_put(bot__w, sizeof bot__w, "zmid", mid);
    pkt_put(bot__w, sizeof bot__w, "m", m);
    unsigned n = pkt_end(bot__w, sizeof bot__w);
    int32_t k = n ? hal_bot_say(bot__w, n) : -1;
    if (k == -5) bot_log("carry_post: the group does not take these words from this bot");
    return k == 0;
}

/* A like somebody of another network ([from] "TG<id>") gave ([on]) or took
 * back there, on message [id] of [group], carried in as their words are
 * (9.11.5). 1 when it went out. */
static int carry_like(const char *group, const char *from, const char *id, int on)
{
    bot__w[0] = 0;
    pkt_put(bot__w, sizeof bot__w, "t", "reaction");
    pkt_put(bot__w, sizeof bot__w, "f", from);
    pkt_put(bot__w, sizeof bot__w, "d", group);
    pkt_put(bot__w, sizeof bot__w, "r", id);
    pkt_put(bot__w, sizeof bot__w, on ? "add" : "remove", "like");
    unsigned n = pkt_end(bot__w, sizeof bot__w);
    return n && hal_bot_say(bot__w, n) == 0;
}

/* The name somebody of another network goes by there ([from] "TG<id>"),
 * carried in beside their words so readers see a name (9.11.5). Send it
 * once in a while, not with every post. 1 when it went out. */
static int carry_name(const char *from, const char *nick)
{
    char n[64];
    bot__line(n, sizeof n, nick, 48);
    for (unsigned i = 0; n[i]; i++) if (n[i] == ' ') n[i] = '-';  /* a name is one word */
    if (!n[0]) return 0;
    bot__w[0] = 0;
    pkt_put(bot__w, sizeof bot__w, "t", "identity");
    pkt_put(bot__w, sizeof bot__w, "f", from);
    pkt_put(bot__w, sizeof bot__w, "nick", n);
    unsigned k = pkt_end(bot__w, sizeof bot__w);
    return k && hal_bot_say(bot__w, k) == 0;
}

/* A group's name: a closed group's X5 callsign, or an open group's name
 * (letters, never a person's or a station's callsign X1.. X4..). */
static int bot__is_group(const char *to)
{
    if (!to[0]) return 0;
    if (to[0] == 'X' && to[1] >= '0' && to[1] <= '9') return to[1] == '5';
    return 1;
}

static void bot__post(const char *row)
{
    static char to[64], from[16], id[24], text[1200];
    static char seen[16][24];
    static unsigned seen_n;
    bot__get(row, "to", to, sizeof to);
    const char *g = to[0] == '#' ? to + 1 : to;
    if (!bot__is_group(g)) return;
    if (!bot__get(row, "call", from, sizeof from) || !from[0]) bot__get(row, "from", from, sizeof from);
    if (!from[0] || bot__eq(from, bot__me)) return;
    if (bot__eq(from, bot__owner) && !bot__owner_posts) return;
    /* Words this bot carried in from its network never go back there. An
     * answer from a third network, which names it (znet:), is new there; one
     * of a simulated radio (zsim:) goes nowhere. */
    {
        char via[64], net[24], sim[4];
        field(row, "via", via, sizeof via);
        field(row, "znet", net, sizeof net);
        field(row, "zsim", sim, sizeof sim);
        unsigned k = 0;
        while (via[k] && via[k] != ',') k++;
        via[k] = 0;
        if (sim[0] || (via[0] && !net[0] && bot__eq(via, bot__me))) return;
    }
    bot__get(row, "id", id, sizeof id);
    if (!id[0]) return;
    for (unsigned i = 0; i < 16; i++) if (bot__eq(seen[i], id)) return;  /* heard twice */
    bot__cpy(seen[seen_n++ % 16], id, sizeof seen[0]);
    if (!bot__get(row, "content", text, sizeof text) || !text[0]) {
        char sealed[8];
        bot__get(row, "sealed", sealed, sizeof sealed);
        if (bot__eq(sealed, "true")) return;  /* a private group this phone cannot read */
        field(row, "m", text, sizeof text);
    }
    post_t p = { g, from, id, text, row };
    bot__on_post(&p);
}

static void bot__like(const char *row)
{
    static char to[64], from[16], id[24], word[16], via[64];
    bot__get(row, "to", to, sizeof to);
    const char *g = to[0] == '#' ? to + 1 : to;
    if (!bot__is_group(g)) return;
    if (!bot__get(row, "from", from, sizeof from) || !from[0] || bot__eq(from, bot__me)) return;
    field(row, "via", via, sizeof via);
    unsigned k = 0;
    while (via[k] && via[k] != ',') k++;
    via[k] = 0;
    if (via[0] && bot__eq(via, bot__me)) return;
    field(row, "r", id, sizeof id);
    field(row, "add", word, sizeof word);
    int on = bot__eq(word, "like");
    if (!on) field(row, "remove", word, sizeof word);
    if (!id[0] || !bot__eq(word, "like")) return;
    like_t l = { g, from, id, on, row };
    bot__on_like(&l);
}

static void bot__packet(const char *row)
{
    static char bot[16], type[16], from[16], id[12], text[1200], word[40], arg[300], sealed[8];
    if (!bot__get(row, "bot", bot, sizeof bot) || !bot__eq(bot, bot__me)) return;
    bot__get(row, "type", type, sizeof type);
    bot__get(row, "from", from, sizeof from);
    bot__get(row, "id", id, sizeof id);
    if (bot__eq(type, "message")) {
        bot__get(row, "text", text, sizeof text);
        bot__get(row, "sealed", sealed, sizeof sealed);
        msg_t m = { from, id, text, bot__eq(sealed, "true"), row };
        bot__answered = 0;
        on_message(&m);
        if (!bot__answered) bot__unanswered("a message", from);
    } else if (bot__eq(type, "command")) {
        field(row, "cmd", word, sizeof word);
        field(row, "arg", arg, sizeof arg);
        field(row, "m", text, sizeof text);
        cmd_t c = { from, id, word, arg, text, row };
        bot__answered = 0;
        on_command(&c);
        if (!bot__answered) bot__unanswered("a command", from);
    }
}

int32_t module_init(void)
{
    static const char t[] = "xprs.bot";
    hal_event_subscribe(t, sizeof t - 1);
    return 0;
}

int32_t module_handle_event(void)
{
    bot__turn++;
    for (int guard = 0; guard < 32; guard++) {
        uint32_t n = hal_msg_recv(bot__msg, sizeof bot__msg - 1);
        if (n == 0) break;
        if (n >= sizeof bot__msg) n = sizeof bot__msg - 1;
        bot__msg[n] = 0;
        char type[24];
        bot__get(bot__msg, "type", type, sizeof type);
        if (bot__eq(type, "bot.start")) {
            bot__get(bot__msg, "call", bot__me, sizeof bot__me);
            bot__get(bot__msg, "owner", bot__owner, sizeof bot__owner);
            if (!bot__started && bot__me[0]) { bot__started = 1; setup(); }
        } else if (bot__eq(type, "bot.stop")) {
            on_stop();
        } else if (bot__eq(type, "bot.packet")) {
            /* A packet that came while this script was starting: the host
             * held it and hands it over now, as it would have been heard. */
            static char row[8192];
            if (bot__get(bot__msg, "row", row, sizeof row) && bot__started) bot__packet(row);
        } else if (bot__eq(type, "http.done")) {
            char v[16];
            bot__get(bot__msg, "id", v, sizeof v);
            int32_t id = 0;
            for (const char *p = v; *p >= '0' && *p <= '9'; p++) id = id * 10 + (*p - '0');
            bot__http_done(id);
        } else {
            bot__ai_answer(bot__msg, n);
        }
    }
    while (bot__started && hal_event_available()) {
        uint32_t n = hal_event_recv(bot__topic, sizeof bot__topic - 1, bot__ev, sizeof bot__ev - 1);
        if (n >= sizeof bot__ev) n = sizeof bot__ev - 1;
        bot__ev[n] = 0;
        bot__topic[sizeof bot__topic - 1] = 0;
        if (bot__eq(bot__topic, "xprs.bot")) bot__packet(bot__ev);
        else if (bot__eq(bot__topic, "xprs.message") && bot__on_post) bot__post(bot__ev);
        else if (bot__eq(bot__topic, "xprs.reaction") && bot__on_like) bot__like(bot__ev);
    }
    return 0;
}

int32_t module_tick(void)
{
    bot__turn++;
    if (bot__started) every_minute();
    return 0;
}

int32_t module_tick_interval_ms(void) { return 60000; }

void module_destroy(void) {}

#endif /* XPRS_BOT_H */
