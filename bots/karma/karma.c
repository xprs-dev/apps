/*
 * Karma -- the official XPRS network bot (XPRS.md 3.3). On XPRS she is an
 * X2 callsign you write to in the Chat; on Telegram she is @XPRSkarmabot.
 * The first thing she does is link the two: a Telegram account to the X1
 * of the same person, and back.
 *
 *   on XPRS      /link     a one-time code and the t.me link to finish it
 *                /link <code>  finish a link started on Telegram with /link
 *                /unlink, /whoami, /help (the same words as on Telegram)
 *                /map      the address of the map of stations
 *                /games    games to play with her (games.h)
 *   on Telegram  /start <code>  finish a link started on XPRS
 *                /link     a one-time code to send to Karma on XPRS
 *                /map      the map, opened inside Telegram (a Mini App)
 *                /unlink, /whoami, /help
 *
 * The map is the station page as a Telegram Mini App, at the hub's /map/
 * (portal page/xprs_tg.js): her menu button opens it, and so do the button
 * under her introduction and /map. Its address is kv "map_url", else
 * MAP_URL.
 *
 * Each side proves itself: on XPRS the core verified the signature of the
 * message (m->from), on Telegram the Bot API names the account that wrote.
 * A code is random (hal_crypto_random), used once, good for 10 minutes;
 * five wrong codes an hour per sender, then no more tries that hour.
 *
 * The Telegram door is the Bot API over the web (http_get): getUpdates as
 * a long poll, each answer starting the next one, every_minute starting it
 * again when one failed. On Telegram she answers with a banner she draws
 * herself (banner/banner.c) in the language of whoever wrote (lang/), and
 * what they may want to copy (a code, a callsign) in its caption. The token is in her kv ("telegram_token"), put
 * there on the server with `xprs-server bot kv`, never in this source.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../../sdk/bot.h"
#include "banner/banner.h"
#include "lang.h"

#define TG_USER_MAX 48
#define CODE_LEN 6
#define CODE_MINUTES 10
#define TRIES_PER_HOUR 5

static char token[128];
static char api[128] = "https://api.telegram.org";
#define MAP_URL "https://hub1.xprs.dev/map/"
static char map_url[128] = MAP_URL;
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
        case 'n': if (o + 1 < cap) out[o++] = '\n'; break;
        case 'r': case 't': if (o + 1 < cap) out[o++] = ' '; break;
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
    /* The language each Telegram account last wrote in, for what she tells
     * it later on her own (a link moved, a link removed from XPRS). */
    db_exec("CREATE TABLE IF NOT EXISTS langs(tg TEXT PRIMARY KEY, lang INTEGER)", 0);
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

/* ── her words on Telegram ────────────────────────────────────────────── */

/* The language of a Telegram language_code ("pt-br"): one of hers, else
 * English. */
static int lang_index(const char *code)
{
    for (int i = 0; i < (int)(sizeof kl_codes / sizeof kl_codes[0]); i++) {
        const char *c = kl_codes[i];
        if (code[0] == c[0] && code[1] == c[1] && (code[2] == 0 || code[2] == '-' || code[2] == '_'))
            return i;
    }
    return 0;
}

static void remember_lang(const char *tg, int lang)
{
    char p[96], n[8] = "";
    number(n, lang, sizeof n);
    p[0] = 0;
    append(p, "[\"", sizeof p); append_json(p, tg, sizeof p);
    append(p, "\",", sizeof p); append(p, n, sizeof p); append(p, "]", sizeof p);
    db_exec("INSERT OR REPLACE INTO langs(tg,lang) VALUES(?,?)", p);
}

static int lang_of(const char *tg)
{
    char p[64], rows[96], v[8];
    params1(p, sizeof p, tg);
    db_query("SELECT lang FROM langs WHERE tg=?", p, rows, sizeof rows);
    if (!json_get(rows, "lang", v, sizeof v)) return 0;
    int n = v[0] - '0';
    return n >= 0 && n < (int)(sizeof kl_codes / sizeof kl_codes[0]) ? n : 0;
}

/* One kind of banner: its words, its mood, its number on the label, and
 * whether a button under it opens the map. */
typedef struct { int label, text, caption, mood, num, map; } kind_t;
#define NONE (-1)
static const kind_t K_HELLO     = {L_HELLO_LABEL, L_HELLO_TEXT, L_HELLO_CAPTION, BANNER_NEUTRAL, 1, 1};
static const kind_t K_CODE      = {L_CODE_LABEL, L_CODE_TEXT, L_CODE_CAPTION, BANNER_NEUTRAL, 2, 0};
static const kind_t K_LINKED    = {L_LINKED_LABEL, L_LINKED_TEXT, L_LINKED_CAPTION, BANNER_HAPPY, 3, 0};
static const kind_t K_WHOAMI    = {L_WHOAMI_LABEL, L_WHOAMI_TEXT, L_WHOAMI_CAPTION, BANNER_HAPPY, 4, 0};
static const kind_t K_NOTLINKED = {L_NOTLINKED_LABEL, L_NOTLINKED_TEXT, NONE, BANNER_NEUTRAL, 5, 0};
static const kind_t K_UNLINKED  = {L_UNLINKED_LABEL, L_UNLINKED_TEXT, NONE, BANNER_NEUTRAL, 6, 0};
static const kind_t K_NOTHING   = {L_NOTHING_LABEL, L_NOTHING_TEXT, NONE, BANNER_NEUTRAL, 7, 0};
static const kind_t K_BADCODE   = {L_BADCODE_LABEL, L_BADCODE_TEXT, NONE, BANNER_SAD, 8, 0};
static const kind_t K_SLOWDOWN  = {L_SLOWDOWN_LABEL, L_SLOWDOWN_TEXT, NONE, BANNER_SAD, 9, 0};
static const kind_t K_MOVED     = {L_MOVED_LABEL, L_MOVED_TEXT, NONE, BANNER_SAD, 10, 0};
static const kind_t K_DROPPED   = {L_DROPPED_LABEL, L_DROPPED_TEXT, NONE, BANNER_NEUTRAL, 11, 0};
static const kind_t K_MAP       = {L_MAP_LABEL, L_MAP_TEXT, NONE, BANNER_HAPPY, 12, 1};

/* A button that opens [url] as a Mini App, labelled [text]: a reply_markup. */
static void web_app_button(char *out, unsigned cap, const char *text, const char *url)
{
    out[0] = 0;
    append(out, "{\"inline_keyboard\":[[{\"text\":\"", cap);
    append_json(out, text, cap);
    append(out, "\",\"web_app\":{\"url\":\"", cap);
    append_json(out, url, cap);
    append(out, "\"}}]]}", cap);
}

/* [tpl] with {me}, {call} and {code} filled in. */
static void fill(char *out, unsigned cap, const char *tpl, const char *call, const char *code)
{
    out[0] = 0;
    for (const char *p = tpl; *p;) {
        const char *v = 0;
        unsigned skip = 0;
        if (starts(p, "{me}")) { v = me(); skip = 4; }
        else if (starts(p, "{call}")) { v = call; skip = 6; }
        else if (starts(p, "{code}")) { v = code; skip = 6; }
        if (v) {
            append(out, v, cap);
            p += skip;
            continue;
        }
        char one[2] = {*p++, 0};
        append(out, one, cap);
    }
}

/* [markup]: a reply_markup (JSON) to send with it, or "". */
static void tg_say_html(const char *chat, const char *html, const char *markup)
{
    if (!token[0] || !chat[0]) return;
    static char url[4000];
    url[0] = 0;
    append(url, api, sizeof url);
    append(url, "/bot", sizeof url);
    append(url, token, sizeof url);
    append(url, "/sendMessage?parse_mode=HTML&chat_id=", sizeof url);
    url_add(url, chat, sizeof url);
    append(url, "&text=", sizeof url);
    url_add(url, html, sizeof url);
    if (markup[0]) {
        append(url, "&reply_markup=", sizeof url);
        url_add(url, markup, sizeof url);
    }
    if (http_get(url, sent, 0) != 0) bot_log("telegram: no free slot to send");
}

/* Banners waiting to be drawn and sent, in order. One is drawn in a call
 * into her and the next when Telegram answered for the last, so a reply
 * that tells two people (a link that moved) never draws two in one call;
 * a call has a budget, and a banner is most of it. */
#define QUEUED 8
typedef struct {
    char chat[32]; char label[96]; char text[600]; char caption[1100]; char markup[300]; int mood;
} banner_job;
static banner_job queue[QUEUED];
static int q_head, q_count, q_busy;

static void words_of(const banner_job *b, char *out, unsigned cap)
{
    out[0] = 0;
    append(out, b->text, cap);
    if (b->caption[0]) { append(out, "\n\n", cap); append(out, b->caption, cap); }
}

static void pump(void);
static void warm(void);

static void photo_sent(int status, const char *body, int len, void *ctx)
{
    (void)body; (void)len; (void)ctx;
    banner_job *b = &queue[q_head];
    if (status != 200) {
        /* Not taken: the same words, as a message. */
        char l[64] = "telegram: sendPhoto answered ";
        number(l, status, sizeof l);
        bot_log(l);
        static char words[1800];
        words_of(b, words, sizeof words);
        tg_say_html(b->chat, words, b->markup);
    }
    q_head = (q_head + 1) % QUEUED;
    q_count--;
    q_busy = 0;
    pump();
    warm();
}

static void part(uint8_t *b, int *n, int cap, const char *s)
{
    int k = (int)len_of(s);
    if (*n + k > cap) return;
    memcpy(b + *n, s, (size_t)k);
    *n += k;
}

static void mp_field(uint8_t *b, int *n, int cap, const char *name, const char *value)
{
    part(b, n, cap, "--karma-banner\r\nContent-Disposition: form-data; name=\"");
    part(b, n, cap, name);
    part(b, n, cap, "\"\r\n\r\n");
    part(b, n, cap, value);
    part(b, n, cap, "\r\n");
}

/* A call into her has a budget, and a banner is most of it (about 130M of
 * 200M instructions; decoding a blank card is about 75M). So a call does at
 * most one heavy step: decode one blank, or draw one banner. What is left
 * waits for her next call: Telegram answering the upload, or the long poll
 * (at most 15 s), or the minute. */
static uint32_t heavy_turn = 0xFFFFFFFFu;
static int heavy_free(void) { return heavy_turn != bot_turn(); }
static void heavy_take(void) { heavy_turn = bot_turn(); }

/* Decode the next blank card ahead, when this call has nothing heavier. */
static void warm(void)
{
    if (!token[0] || !heavy_free()) return;
    for (int m = 0; m < 3; m++) {
        if (!banner_ready(m)) { heavy_take(); banner_prepare(m); return; }
    }
}

/* Draw and send the banner at the head of the queue, unless one is out or
 * this call already did its heavy step. */
static void pump(void)
{
    while (q_count > 0 && !q_busy && heavy_free()) {
        banner_job *b = &queue[q_head];
        heavy_take();
        if (!banner_ready(b->mood) && banner_prepare(b->mood) == 0) return; /* drawn next call */
        uint8_t *jpg = 0, *body = 0;
        int jn = 0, n = 0, cap = 0;
        if (banner_jpeg(b->mood, b->label, b->text, &jpg, &jn) == 0) {
            cap = jn + 4096;
            body = malloc((size_t)cap);
        }
        if (body) {
            mp_field(body, &n, cap, "chat_id", b->chat);
            if (b->caption[0]) {
                mp_field(body, &n, cap, "caption", b->caption);
                mp_field(body, &n, cap, "parse_mode", "HTML");
            }
            if (b->markup[0]) mp_field(body, &n, cap, "reply_markup", b->markup);
            part(body, &n, cap, "--karma-banner\r\nContent-Disposition: form-data; name=\"photo\"; "
                                "filename=\"karma.jpg\"\r\nContent-Type: image/jpeg\r\n\r\n");
            memcpy(body + n, jpg, (size_t)jn);
            n += jn;
            part(body, &n, cap, "\r\n--karma-banner--\r\n");
            static char url[400];
            url[0] = 0;
            append(url, api, sizeof url);
            append(url, "/bot", sizeof url);
            append(url, token, sizeof url);
            append(url, "/sendPhoto", sizeof url);
            if (http_post(url, "Content-Type: multipart/form-data; boundary=karma-banner", body, n,
                          photo_sent, 0) == 0) {
                q_busy = 1;
            }
        }
        free(jpg);
        free(body);
        if (q_busy) return;
        /* No picture this time: the words, and on to the next. */
        bot_log("telegram: no banner, said in words");
        static char words[1800];
        words_of(b, words, sizeof words);
        tg_say_html(b->chat, words, b->markup);
        q_head = (q_head + 1) % QUEUED;
        q_count--;
    }
}

/* Answer [chat] in [lang] with the banner of [kind]: the picture, and its
 * caption below with what is worth copying. */
static void tg_banner(const char *chat, int lang, const kind_t *kind, const char *call,
                      const char *code)
{
    if (!token[0] || !chat[0]) return;
    const char *const *t = kl_text[lang];
    banner_job one;
    banner_job *b = q_count < QUEUED ? &queue[(q_head + q_count) % QUEUED] : &one;
    char num[8] = "";
    number(num, kind->num, sizeof num);
    b->label[0] = 0;
    append(b->label, "[ ", sizeof b->label);
    if (kind->num < 10) append(b->label, "0", sizeof b->label);
    append(b->label, num, sizeof b->label);
    append(b->label, " ] ", sizeof b->label);
    append(b->label, t[kind->label], sizeof b->label);
    fill(b->text, sizeof b->text, t[kind->text], call, code);
    if (kind->caption != NONE) fill(b->caption, sizeof b->caption, t[kind->caption], call, code);
    else b->caption[0] = 0;
    bot__cpy(b->chat, chat, sizeof b->chat);
    b->mood = kind->mood;
    if (kind->map) web_app_button(b->markup, sizeof b->markup, t[L_MAP_BUTTON], map_url);
    else b->markup[0] = 0;
    if (b == &one) {
        /* A full queue: the words at once. */
        static char words[1800];
        words_of(b, words, sizeof words);
        tg_say_html(chat, words, b->markup);
        return;
    }
    q_count++;
    pump();
}

/* On XPRS she is a general helper: nothing here is about one network. */
static const char *help_x =
    "Hi, I am Karma! I look after things here on the XPRS network, and I keep "
    "learning new tricks. If you are on other networks too, send /link and I "
    "will connect them to your callsign. Send /whoami any time to see what is "
    "connected, or /unlink to undo it. Send /map for the map of stations "
    "around the world, or /games to play a game with me. Just write to me "
    "whenever you need something.";

/* The core is told that account [tg] said it is [x1]: with the statement of
 * the person that is the whole link, and only then do they speak as one. */
static void link_said(const char *tg, const char *x1)
{
    char addr[40] = "TG";
    append(addr, tg, sizeof addr);
    group_person("telegram", addr, x1);
}

/* Those linked before she could say so: a few a minute after a start, once
 * the groups she runs are known. */
static char links_from[32];
static int links_done;
static void links_minute(void)
{
    if (links_done || minute < 1) return;
    char p[96], rows[200], tg[32], x1[16];
    for (int n = 0; n < 10; n++) {
        params1(p, sizeof p, links_from);
        db_query("SELECT tg, x1 FROM links WHERE tg>? ORDER BY tg LIMIT 1", p, rows, sizeof rows);
        tg[0] = x1[0] = 0;
        json_get(rows, "tg", tg, sizeof tg);
        json_get(rows, "x1", x1, sizeof x1);
        if (!tg[0]) {
            links_done = 1;
            return;
        }
        bot__cpy(links_from, tg, sizeof links_from);
        if (x1[0]) link_said(tg, x1);
    }
}

/* Link Telegram account [tg] (@[tguser]) to [x1], telling both sides. */
static void make_link(const char *tg, const char *tguser, const char *x1)
{
    char otg[32], ou[TG_USER_MAX], ox[16];
    /* The X1 had another Telegram account: that one is told it is gone. */
    if (link_of("x1", x1, otg, sizeof otg, ou, sizeof ou, ox, sizeof ox) && !same(otg, tg)) {
        tg_banner(otg, lang_of(otg), &K_MOVED, "", "");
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
    link_said(tg, x1);
    tg_banner(tg, lang_of(tg), &K_LINKED, x1, "");
    /* Said unsealed, so it names no account: whoami answers in private. */
    send_to(x1, "All set, your account is now connected to this callsign. Write whoami if you want to check.");
    char l[96] = "linked ";
    append(l, x1, sizeof l);
    bot_log(l);
}

/* Games, and the context a conversation is in (games.h). */
#include "games.h"

static int bridge_tg_topics(const char *reply, const char *tg, const char *text);
static int bridge_tg_sync(const char *reply, const char *tg, const char *text);

static void on_telegram(const char *chat, const char *tg, const char *tguser, const char *text,
                        int lang)
{
    remember_lang(tg, lang);
    char cmd[300];
    lower_trim(cmd, sizeof cmd, text);
    char who[40] = "t";
    append(who, tg, sizeof who);
    talk_t t = {chat, lang, 0};
    /* The topics of a group she bridges, from somebody in it (bridge.h). */
    if (starts(cmd, "/ztopics")) {
        bridge_tg_topics(chat, tg, text);
        return;
    }
    if (starts(cmd, "/zsync")) {
        bridge_tg_sync(chat, tg, text);
        return;
    }
    if (games_take(who, &t, cmd)) return;
    char ttg[32], tu[TG_USER_MAX], tx[16];
    if (starts(cmd, "/start") && cmd[6] == ' ') {
        char who[32], unused[TG_USER_MAX];
        const char *code = text;
        while (*code && *code != ' ') code++;
        while (*code == ' ') code++;
        if (too_many_tries(tg)) {
            tg_banner(chat, lang, &K_SLOWDOWN, "", "");
        } else if (take_code(code, "x", who, sizeof who, unused, sizeof unused)) {
            make_link(tg, tguser, who);
        } else {
            tg_banner(chat, lang, &K_BADCODE, "", "");
        }
    } else if (same(cmd, "/link") || starts(cmd, "/link@")) {
        char code[CODE_LEN + 1];
        new_code(code);
        keep_code(code, "t", tg, tguser);
        tg_banner(chat, lang, &K_CODE, "", code);
    } else if (same(cmd, "/map") || starts(cmd, "/map@")) {
        tg_banner(chat, lang, &K_MAP, "", "");
    } else if (same(cmd, "/whoami") || starts(cmd, "/whoami@")) {
        if (link_of("tg", tg, ttg, sizeof ttg, tu, sizeof tu, tx, sizeof tx)) {
            tg_banner(chat, lang, &K_WHOAMI, tx, "");
        } else {
            tg_banner(chat, lang, &K_NOTLINKED, "", "");
        }
    } else if (same(cmd, "/unlink") || starts(cmd, "/unlink@")) {
        if (link_of("tg", tg, ttg, sizeof ttg, tu, sizeof tu, tx, sizeof tx)) {
            char p[160];
            params1(p, sizeof p, tg);
            db_exec("DELETE FROM links WHERE tg=?", p);
            tg_banner(chat, lang, &K_UNLINKED, "", "");
            send_to(tx, "Just so you know, the connection with your other account was removed.");
        } else {
            tg_banner(chat, lang, &K_NOTHING, "", "");
        }
    } else {
        tg_banner(chat, lang, &K_HELLO, "", "");
    }
}

/* Telegram groups and their XPRS groups (bridge.h). */
#include "bridge.h"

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
            char type[16], chat_id[32], tg[32], user[TG_USER_MAX], bot[8], text[1200], lc[16];
            j_text(chat ? j_get(chat, "type") : 0, type, sizeof type);
            j_text(chat ? j_get(chat, "id") : 0, chat_id, sizeof chat_id);
            j_text(from ? j_get(from, "id") : 0, tg, sizeof tg);
            j_text(from ? j_get(from, "username") : 0, user, sizeof user);
            j_text(from ? j_get(from, "is_bot") : 0, bot, sizeof bot);
            j_text(from ? j_get(from, "language_code") : 0, lc, sizeof lc);
            j_text(j_get(m, "text"), text, sizeof text);
            /* Private chats with people are hers; groups go over the bridge. */
            if (same(type, "private") && tg[0] && !same(bot, "true") && text[0]) {
                on_telegram(chat_id, tg, user, text, lang_index(lc));
            } else if (same(type, "group") || same(type, "supergroup")) {
                bridge_from_tg(m);
            }
        }
        /* A tap on a button under her message: its data is a line, as
         * if typed (games.h). Answered at once, or the button spins. */
        const char *cq = j_get(u, "callback_query");
        if (cq) {
            const char *from = j_get(cq, "from"), *cm = j_get(cq, "message");
            const char *chat = cm ? j_get(cm, "chat") : 0;
            char qid[64], type[16], chat_id[32], tg[32], user[TG_USER_MAX], data[80], lc[16];
            j_text(j_get(cq, "id"), qid, sizeof qid);
            j_text(j_get(cq, "data"), data, sizeof data);
            j_text(chat ? j_get(chat, "type") : 0, type, sizeof type);
            j_text(chat ? j_get(chat, "id") : 0, chat_id, sizeof chat_id);
            j_text(from ? j_get(from, "id") : 0, tg, sizeof tg);
            j_text(from ? j_get(from, "username") : 0, user, sizeof user);
            j_text(from ? j_get(from, "language_code") : 0, lc, sizeof lc);
            static char url[400];
            url[0] = 0;
            append(url, api, sizeof url);
            append(url, "/bot", sizeof url);
            append(url, token, sizeof url);
            append(url, "/answerCallbackQuery?callback_query_id=", sizeof url);
            url_add(url, qid, sizeof url);
            http_get(url, sent, 0);
            if (same(type, "private") && tg[0] && data[0]) on_telegram(chat_id, tg, user, data, lang_index(lc));
        }
        const char *cm = j_get(u, "my_chat_member");
        if (cm) bridge_member(cm);
        const char *mr = j_get(u, "message_reaction");
        if (mr) bridge_reacted(mr);
        if (*p != ',') break;
        p++;
    }
    if (last >= 0) {
        char off[24] = "";
        number(off, last + 1, sizeof off);
        kv_set("telegram_offset", off);
    }
    pump();
    warm();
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
    append(url, "/getUpdates?timeout=15&limit=5&allowed_updates=%5B%22message%22%2C%22my_chat_member%22%2C%22callback_query%22%2C%22message_reaction%22%5D", sizeof url);
    if (kv_get("telegram_offset", off, sizeof off) > 0) {
        append(url, "&offset=", sizeof url);
        append(url, off, sizeof url);
    }
    if (http_get(url, polled, 0) == 0) polling = 1;
}

static void set_answered(int status, const char *body, int len, void *ctx)
{
    (void)body; (void)len;
    if (status == 200) return;
    char l[96] = "telegram: ";
    append(l, (const char *)ctx, sizeof l);
    append(l, " answered ", sizeof l);
    number(l, status, sizeof l);
    bot_log(l);
}

/* Once a start: her menu button opens the map, and her commands are listed
 * where Telegram offers them. Both are hers for every chat. */
static void tg_set_up(void)
{
    if (!token[0]) return;
    static char url[900], json[500];
    url[0] = 0;
    append(url, api, sizeof url);
    append(url, "/bot", sizeof url);
    append(url, token, sizeof url);
    append(url, "/setChatMenuButton?menu_button=", sizeof url);
    json[0] = 0;
    append(json, "{\"type\":\"web_app\",\"text\":\"", sizeof json);
    append_json(json, kl_text[0][L_MAP_MENU], sizeof json);
    append(json, "\",\"web_app\":{\"url\":\"", sizeof json);
    append_json(json, map_url, sizeof json);
    append(json, "\"}}", sizeof json);
    url_add(url, json, sizeof url);
    http_get(url, set_answered, (void *)"setChatMenuButton");
    url[0] = 0;
    append(url, api, sizeof url);
    append(url, "/bot", sizeof url);
    append(url, token, sizeof url);
    append(url, "/setMyCommands?commands=", sizeof url);
    url_add(url, "[{\"command\":\"map\",\"description\":\"The map of XPRS stations\"},"
                 "{\"command\":\"link\",\"description\":\"Link your XPRS callsign\"},"
                 "{\"command\":\"whoami\",\"description\":\"See your link\"},"
                 "{\"command\":\"unlink\",\"description\":\"Remove your link\"},"
                 "{\"command\":\"games\",\"description\":\"Play a game with me\"}]", sizeof url);
    http_get(url, set_answered, (void *)"setMyCommands");
}

/* ── the XPRS door ────────────────────────────────────────────────────── */

void setup(void)
{
    db_setup();
    bridge_setup();
    games_setup();
    kv_get("telegram_token", token, sizeof token);
    char a[128];
    if (kv_get("telegram_api", a, sizeof a) > 0) bot__cpy(api, a, sizeof api);
    if (kv_get("map_url", a, sizeof a) > 0) bot__cpy(map_url, a, sizeof map_url);
    bot_log(token[0] ? "Karma: up, Telegram door open" : "Karma: up, no Telegram token");
    tg_set_up();
    warm();
    poll_telegram();
}

void on_message(msg_t *m)
{
    char x1[16], cmd[300];
    bare_call(x1, sizeof x1, m->from);
    lower_trim(cmd, sizeof cmd, m->text);
    char tg[32], tu[TG_USER_MAX], tx[16];
    /* "/link <code>" finishes a link started on Telegram; a code pasted on
     * its own works too. */
    const char *code_in = starts(cmd, "/link ") ? j_ws(cmd + 6) : cmd;
    char who[24] = "x";
    append(who, x1, sizeof who);
    talk_t t = {"", 0, m};
    if (bridge_command(m, cmd, x1)) {
        /* a bridged group (bridge.h) */
    } else if (games_take(who, &t, cmd)) {
        /* a game, or the list of them (games.h) */
    } else if (same(cmd, "/map")) {
        char t[300] = "Here is the map of stations around the world: ";
        append(t, map_url, sizeof t);
        reply(m, t);
    } else if (same(cmd, "/link")) {
        char code[CODE_LEN + 1], t[300] = "Here you go: open https://t.me/XPRSkarmabot?start=";
        new_code(code);
        keep_code(code, "x", x1, "");
        append(t, code, sizeof t);
        append(t, " and tap Start. The link works for the next 10 minutes.", sizeof t);
        reply(m, t);
    } else if (same(cmd, "/whoami")) {
        if (link_of("x1", x1, tg, sizeof tg, tu, sizeof tu, tx, sizeof tx)) {
            char t[160] = "Your callsign is connected to ";
            append(t, tu[0] ? "@" : "number ", sizeof t);
            append(t, tu[0] ? tu : tg, sizeof t);
            append(t, " on Telegram.", sizeof t);
            reply(m, t);
        } else {
            reply(m, "Nothing is connected to your callsign yet. Send /link whenever you want to set it up.");
        }
    } else if (same(cmd, "/unlink")) {
        if (link_of("x1", x1, tg, sizeof tg, tu, sizeof tu, tx, sizeof tx)) {
            char p[160];
            params1(p, sizeof p, x1);
            db_exec("DELETE FROM links WHERE x1=?", p);
            reply(m, "Done, I removed the connection.");
            tg_banner(tg, lang_of(tg), &K_DROPPED, "", "");
        } else {
            reply(m, "There is nothing connected to remove.");
        }
    } else if (len_of(code_in) == CODE_LEN) {
        char who[32], tguser[TG_USER_MAX];
        if (too_many_tries(x1)) {
            reply(m, "That is a few too many wrong codes. Give it an hour and try again.");
        } else if (take_code(code_in, "t", who, sizeof who, tguser, sizeof tguser)) {
            make_link(who, tguser, x1);
            reply(m, "All set, you are connected! Send /whoami if you want to check.");
        } else {
            reply(m, "Hmm, I do not recognise that code. It may have expired, so ask for a fresh one and try again.");
        }
    } else {
        reply(m, help_x);
    }
}

void on_command(cmd_t *c)
{
    if (bridge_offer(c) || bridge_sync(c)) return;
    result(c, 404, "I prefer a chat: just write to me, or send /help."); }

void every_minute(void)
{
    minute++;
    char p[64], m[24] = "";
    number(m, minute - CODE_MINUTES, sizeof m);
    p[0] = 0;
    append(p, "[", sizeof p); append(p, m, sizeof p); append(p, "]", sizeof p);
    db_exec("DELETE FROM codes WHERE made < ?", p);
    if (minute % 60 == 0) db_exec("DELETE FROM tries", 0);
    ctx_expire();
    bridge_minute();
    links_minute();
    pump();
    warm();
    poll_telegram();
}

void on_stop(void) { }
