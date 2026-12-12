/*
 * tools.xprs.homepage — the person's own page, xprs.dev/<callsign>.
 *
 * Two tabs, and nothing another wapp already does:
 *
 *   Page   who visits the page and how often (the station's own figures,
 *          hal_station_read "visitors", told on core.visitors), its
 *          address to open or share, and whether this device answers
 *          visitors (`hostStation`)
 *   Edit   the About text, which sections the page shows, and the people
 *          recommended on it
 *
 * Statuses are written in Status, posts in Blog, rooms in Chat and Forum,
 * shared folders in Collections: the page shows what those made, and here
 * the owner only switches each section on or off.
 *
 * What the page shows is ONE signed post, read by every archiver like any
 * other (XPRS.md 18.1: the next post of the same title replaces it):
 *
 *   t:blog title:home m:sections: home, status, blog, forum, ...
 *                       recommend: X1ABCD, X3PTZM
 *                       following: X1EFGH, X4PL3M
 *                       <the About text, Markdown>
 *
 * lines ending at U+2028 (XPRS.md 4.11). No new wire word. Every change is
 * sent at once (a switch, a recommendation, Save under the text): there is
 * no draft and no separate "publish".
 *
 * No clock: everything here happens because the person did something, or
 * the station said somebody visited (subscribed only while on screen,
 * performance.md 8.34).
 */
#include "../hal/xprs_wasm_hal.h"
#include "../sdk/wapp_xprs.h"
#include "../sdk/wapp_parts.h"

/* ── Strings (no libc) ────────────────────────────────────────────────── */
static unsigned s_len(const char *s) { unsigned n = 0; while (s[n]) n++; return n; }
static void s_cpy(char *d, const char *s, unsigned cap) {
    unsigned i = 0;
    if (!cap) return;
    for (; s[i] && i + 1 < cap; i++) d[i] = s[i];
    d[i] = 0;
}
static void s_cat(char *d, const char *s, unsigned cap) {
    unsigned n = s_len(d);
    if (n < cap) s_cpy(d + n, s, cap - n);
}
static int s_eq(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}
static int s_starts(const char *s, const char *p) {
    while (*p) if (*s++ != *p++) return 0;
    return 1;
}
static char lower(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
static char upper(char c) { return (c >= 'a' && c <= 'z') ? (char)(c - 32) : c; }
static void say(const char *m) { hal_msg_send(m, s_len(m)); }
static void num(char *d, unsigned v, int width, unsigned cap) {
    char t[12]; int n = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < 11);
    while (n < width) t[n++] = '0';
    char o[12]; int k = 0;
    while (n) o[k++] = t[--n];
    o[k] = 0;
    s_cat(d, o, cap);
}
static void trim(char *s) {
    unsigned n = s_len(s), a = 0;
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\n' || s[n - 1] == '\t')) s[--n] = 0;
    while (s[a] == ' ' || s[a] == '\n' || s[a] == '\t') a++;
    if (a) { unsigned i = 0; while (s[a + i]) { s[i] = s[a + i]; i++; } s[i] = 0; }
}

/* ── The sections the page knows (portal personHtml), default order ──── */
#define NSEC 8
enum { S_HOME, S_STATUS, S_BLOG, S_FORUM, S_CHAT, S_FILES, S_FOLLOWING, S_RECOMMENDS };
static const char *const k_sec[NSEC] = {
    "home", "status", "blog", "forum", "chat", "files", "following", "recommends",
};
/* The switch for each section on the Edit tab. */
static const char *const k_field[NSEC] = {
    "on_home", "on_status", "on_blog", "on_forum", "on_chat", "on_files", "on_following", "on_recommends",
};
static int g_order[NSEC];   /* indices into k_sec, in page order */
static int g_on[NSEC];      /* by index into k_sec */

/* ── State ────────────────────────────────────────────────────────────── */
static char g_me[40];        /* the wire callsign posts are signed as */
static char g_base[24];      /* bare: X1ABCD, the page's name */
static char g_link[80];      /* https://xprs.dev/x1abcd */
static char g_text[6000];    /* the About text, lines by '\n' */
static char g_rec[400];      /* "X1ABCD, X3PTZM" */
static char g_follow[600];   /* "X1EFGH, X4PL3M": who is followed */
static int  g_serving = 1;

static char g_msg[16384];
static char g_buf[65536];
static char g_out[24576];
static char g_post[12288];

/* ── Layout lines ─────────────────────────────────────────────────────── */
static int is_ls(const char *p) {   /* U+2028 or U+2029 */
    return (unsigned char)p[0] == 0xE2 && (unsigned char)p[1] == 0x80 &&
           ((unsigned char)p[2] == 0xA8 || (unsigned char)p[2] == 0xA9);
}
static int sec_index(const char *w) {
    for (int i = 0; i < NSEC; i++) if (s_eq(w, k_sec[i])) return i;
    return -1;
}
static void defaults(void) {
    for (int i = 0; i < NSEC; i++) { g_order[i] = i; g_on[i] = 1; }
    g_text[0] = 0;
    g_rec[0] = 0;
}

/* Words of a "key: a, b c" line into the sections, in order. */
static void take_sections(const char *v, const char *e) {
    int n = 0, seen[NSEC] = {0};
    for (int i = 0; i < NSEC; i++) g_on[i] = 0;
    while (v < e) {
        while (v < e && (*v == ',' || *v == ' ' || *v == '\t')) v++;
        char w[24]; unsigned k = 0;
        while (v < e && *v != ',' && *v != ' ' && *v != '\t' && k + 1 < sizeof w)
            w[k++] = lower(*v++);
        w[k] = 0;
        int i = k ? sec_index(w) : -1;
        if (i >= 0 && !seen[i]) { seen[i] = 1; g_on[i] = 1; g_order[n++] = i; }
    }
    /* The ones left out are hidden, kept in their default place after. */
    for (int i = 0; i < NSEC; i++) if (!seen[i]) g_order[n++] = i;
}
/* A list of callsigns, upper case, ", " between. */
static void take_calls(const char *v, const char *e, char *out, unsigned cap) {
    out[0] = 0;
    while (v < e) {
        while (v < e && (*v == ',' || *v == ' ' || *v == '\t')) v++;
        char w[24]; unsigned k = 0;
        while (v < e && *v != ',' && *v != ' ' && *v != '\t' && k + 1 < sizeof w)
            w[k++] = upper(*v++);
        w[k] = 0;
        if (!k) continue;
        if (out[0]) s_cat(out, ", ", cap);
        s_cat(out, w, cap);
    }
}

/* The post's words into the state: layout lines first, then the text. */
static void parse(const char *m) {
    defaults();
    const char *p = m;
    for (;;) {
        const char *q = p;
        while (*q == ' ' || *q == '\t') q++;
        char key = 0;
        if (s_starts(q, "sections:") || s_starts(q, "Sections:")) key = 's';
        else if (s_starts(q, "recommend:") || s_starts(q, "Recommend:")) key = 'r';
        else if (s_starts(q, "following:") || s_starts(q, "Following:")) key = 'f';
        if (!key) break;
        while (*q != ':') q++;
        q++;
        const char *e = q;
        while (*e && *e != '\n' && !is_ls(e)) e++;
        if (key == 's') take_sections(q, e);
        else if (key == 'r') take_calls(q, e, g_rec, sizeof g_rec);
        p = *e == '\n' ? e + 1 : *e ? e + 3 : e;
    }
    unsigned o = 0;
    while (*p == '\n' || is_ls(p)) p += *p == '\n' ? 1 : 3;
    for (; *p && o + 2 < sizeof g_text; ) {
        if (is_ls(p)) { g_text[o++] = '\n'; p += 3; continue; }
        g_text[o++] = *p++;
    }
    while (o && (g_text[o - 1] == '\n' || g_text[o - 1] == ' ')) o--;
    g_text[o] = 0;
}

/* Who this person follows is the Status wapp's list (XPRS.md 16.2), asked
 * through the broker (people.following, apps/wapp-interfaces.md 5). Asking
 * starts Status's engine, so the answer is kept ("follows", "v:" + list)
 * and asked again only when Following is switched on. Saving never waits
 * for it: the page goes out with the list we have, and again when a
 * different one comes back. */
static void ask_follows(void) {
    static const char q[] =
        "{\"type\":\"widget.request\",\"widget\":\"people.following\",\"req_id\":\"following\",\"args\":{}}";
    hal_msg_send(q, sizeof q - 1);
}
static void follows_load(void) {
    static char v[sizeof g_follow + 4];
    int n = (int)hal_kv_get("follows", 7, v, sizeof v - 1);
    if (n < 2 || v[0] != 'v' || v[1] != ':') return;
    v[n] = 0;
    s_cpy(g_follow, v + 2, sizeof g_follow);
}
static int follows_known(void) {
    char v[4];
    return hal_kv_get("follows", 7, v, sizeof v) >= 2;
}
static void follows_save(void) {
    static char v[sizeof g_follow + 4];
    s_cpy(v, "v:", sizeof v);
    s_cat(v, g_follow, sizeof v);
    hal_kv_set("follows", 7, v, s_len(v));
}
/* {"type":"widget.response","req_id":"following","result":{"calls":[...]}};
 * 1 when the list changed. An answer with an error keeps the list we had. */
static int follows_got(const char *msg) {
    char rid[24];
    static char was[sizeof g_follow];
    if (!pkt__str(pkt__member(msg, "req_id"), rid, sizeof rid) || !s_eq(rid, "following")) return 0;
    const char *res = pkt__member(msg, "result");
    const char *a = res ? pkt__member(res, "calls") : 0;
    if (!a) return 0;
    s_cpy(was, g_follow, sizeof was);
    g_follow[0] = 0;
    a = pkt__ws(a);
    if (*a == '[') a++;
    for (int k = 0; k < 40; k++) {
        a = pkt__ws(a);
        if (*a == ',') a = pkt__ws(a + 1);
        if (*a != '"') break;
        char w[24];
        if (!pkt__str(a, w, sizeof w)) break;
        if (w[0]) {
            if (g_follow[0]) s_cat(g_follow, ", ", sizeof g_follow);
            s_cat(g_follow, w, sizeof g_follow);
        }
        a = json_skip(a);
    }
    follows_save();
    return !s_eq(was, g_follow);
}

/* The state as the post's words, lines by U+2028. */
static void compose(char *out, unsigned cap) {
    static const char LS[] = "\xE2\x80\xA8";
    out[0] = 0;
    s_cat(out, "sections: ", cap);
    int first = 1;
    for (int k = 0; k < NSEC; k++) {
        int i = g_order[k];
        if (!g_on[i]) continue;
        if (!first) s_cat(out, ", ", cap);
        s_cat(out, k_sec[i], cap);
        first = 0;
    }
    if (g_rec[0]) {
        s_cat(out, LS, cap);
        s_cat(out, "recommend: ", cap);
        s_cat(out, g_rec, cap);
    }
    if (g_on[S_FOLLOWING] && g_follow[0]) {
        s_cat(out, LS, cap);
        s_cat(out, "following: ", cap);
        s_cat(out, g_follow, cap);
    }
    if (g_text[0]) {
        s_cat(out, LS, cap);
        unsigned o = s_len(out);
        for (const char *p = g_text; *p && o + 4 < cap; p++) {
            if (*p == '\r') continue;
            if (*p == '\n') { out[o++] = LS[0]; out[o++] = LS[1]; out[o++] = LS[2]; }
            else out[o++] = *p;
        }
        out[o] = 0;
    }
}

/* ── Reading what is published ────────────────────────────────────────── */
static const char *row_next(const char *p) {
    p = pkt__ws(p);
    if (*p == '[' || *p == ',') p = pkt__ws(p + 1);
    return *p == '{' ? p : 0;
}
static int title_is(const char *row, const char *want) {
    char t[16];
    if (!pkt_get(row, "title", t, sizeof t)) return 0;
    unsigned i = 0;
    for (; want[i]; i++) if (lower(t[i]) != want[i]) return 0;
    return !t[i];
}
/* The newest home post of mine into the state; 1 when there is one. */
static int load_published(void) {
    char q[160] = "{\"from\":\"";
    s_cat(q, g_me, sizeof q);
    s_cat(q, "\",\"types\":[\"blog\"],\"limit\":80}", sizeof q);
    int n = hal_xprs_history(q, s_len(q), g_buf, sizeof g_buf - 1);
    if (n <= 0) return 0;
    g_buf[n] = 0;
    for (const char *r = row_next(g_buf); r; r = row_next(json_skip(r))) {
        if (!title_is(r, "home")) continue;
        /* A text longer than one packet comes back as its parts: the
         * newest whole one is the page. */
        static char m[8192];
        char id[7];
        if (!wparts_whole(g_buf, r, m, sizeof m, id)) continue;
        parse(m);
        return 1;
    }
    return 0;
}

/* ── Drawing helpers ──────────────────────────────────────────────────── */
static void field_text(const char *field, const char *v) {
    s_cpy(g_out, "{\"type\":\"ui.field.set\",\"field\":\"", sizeof g_out);
    s_cat(g_out, field, sizeof g_out);
    s_cat(g_out, "\",\"value\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, v);
    s_cat(g_out, "\"}", sizeof g_out);
    say(g_out);
}
static void field_bool(const char *field, int v) {
    s_cpy(g_out, "{\"type\":\"ui.field.set\",\"field\":\"", sizeof g_out);
    s_cat(g_out, field, sizeof g_out);
    s_cat(g_out, v ? "\",\"value\":true}" : "\",\"value\":false}", sizeof g_out);
    say(g_out);
}
static void snack(const char *t) {
    s_cpy(g_out, "{\"type\":\"ui.snack\",\"text\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, t);
    s_cat(g_out, "\"}", sizeof g_out);
    say(g_out);
}

/* A list of rows ($type "people"): begin, rows, end. */
static int g_rows, g_btns;
static void l_begin(const char *field, const char *title) {
    s_cpy(g_out, "{\"type\":\"ui.people.set\",\"field\":\"", sizeof g_out);
    s_cat(g_out, field, sizeof g_out);
    s_cat(g_out, "\",\"sections\":[{\"title\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, title);
    s_cat(g_out, "\",\"items\":[", sizeof g_out);
    g_rows = 0;
}
static void l_row(const char *id, const char *title, const char *sub, const char *icon) {
    if (g_rows++) s_cat(g_out, ",", sizeof g_out);
    s_cat(g_out, "{\"id\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, id);
    s_cat(g_out, "\",\"title\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, title);
    s_cat(g_out, "\",\"subtitle\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, sub);
    s_cat(g_out, "\",\"icon\":\"", sizeof g_out);
    s_cat(g_out, icon, sizeof g_out);
    s_cat(g_out, "\",\"tint\":\"blue\",\"buttons\":[", sizeof g_out);
    g_btns = 0;
}
static void l_btn(const char *icon, const char *action, const char *tip) {
    if (g_btns++) s_cat(g_out, ",", sizeof g_out);
    s_cat(g_out, "{\"icon\":\"", sizeof g_out);
    s_cat(g_out, icon, sizeof g_out);
    s_cat(g_out, "\",\"action\":\"", sizeof g_out);
    s_cat(g_out, action, sizeof g_out);
    s_cat(g_out, "\",\"tip\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, tip);
    s_cat(g_out, "\"}", sizeof g_out);
}
static void l_row_end(void) { s_cat(g_out, "]}", sizeof g_out); }
static void l_end(void) { s_cat(g_out, "]}]}", sizeof g_out); say(g_out); }

static void link_of(const char *call, char *out, unsigned cap) {
    s_cpy(out, "https://xprs.dev/", cap);
    unsigned n = s_len(out);
    for (unsigned i = 0; call[i] && n + 1 < cap; i++) out[n++] = lower(call[i]);
    out[n] = 0;
}

/* "just now", "5 min ago", "3 h ago", "2 days ago" */
static void ago(unsigned long long then, char *out, unsigned cap) {
    unsigned long long now = hal_time_epoch();
    unsigned long long d = now > then ? now - then : 0;
    out[0] = 0;
    if (d < 60) { s_cpy(out, "just now", cap); return; }
    if (d < 3600) { num(out, (unsigned)(d / 60), 1, cap); s_cat(out, " min ago", cap); return; }
    if (d < 86400) { num(out, (unsigned)(d / 3600), 1, cap); s_cat(out, " h ago", cap); return; }
    unsigned days = (unsigned)(d / 86400);
    num(out, days, 1, cap);
    s_cat(out, days == 1 ? " day ago" : " days ago", cap);
}

/* ── The Page tab: who visits ─────────────────────────────────────────── */
static void read_host(void) {
    static const char req[] = "{\"get\":\"host\"}";
    int n = hal_station_read(req, sizeof req - 1, g_buf, sizeof g_buf - 1);
    if (n <= 0) return;
    g_buf[n] = 0;
    const char *s = pkt__member(g_buf, "serving");
    if (s) g_serving = *s == 't';
}
static unsigned num_at(const char *json, const char *key) {
    const char *v = pkt__member(json, key);
    unsigned n = 0;
    if (v) for (v = pkt__ws(v); *v >= '0' && *v <= '9'; v++) n = n * 10 + (unsigned)(*v - '0');
    return n;
}
static unsigned long long num64_at(const char *json, const char *key) {
    const char *v = pkt__member(json, key);
    unsigned long long n = 0;
    if (v) for (v = pkt__ws(v); *v >= '0' && *v <= '9'; v++) n = n * 10 + (unsigned)(*v - '0');
    return n;
}
static void tile(int *first, const char *id, const char *label, const char *value,
                 const char *hint, const char *icon, const char *color, int wide, int tap) {
    if (!*first) s_cat(g_out, ",", sizeof g_out);
    *first = 0;
    s_cat(g_out, "{\"id\":\"", sizeof g_out); s_cat(g_out, id, sizeof g_out);
    s_cat(g_out, "\",\"label\":\"", sizeof g_out); jesc(g_out, sizeof g_out, label);
    s_cat(g_out, "\",\"value\":\"", sizeof g_out); jesc(g_out, sizeof g_out, value);
    s_cat(g_out, "\",\"hint\":\"", sizeof g_out); jesc(g_out, sizeof g_out, hint);
    s_cat(g_out, "\",\"icon\":\"", sizeof g_out); s_cat(g_out, icon, sizeof g_out);
    s_cat(g_out, "\",\"color\":\"", sizeof g_out); s_cat(g_out, color, sizeof g_out);
    s_cat(g_out, "\"", sizeof g_out);
    if (wide) s_cat(g_out, ",\"wide\":true", sizeof g_out);
    if (tap) s_cat(g_out, ",\"tap\":true", sizeof g_out);
    s_cat(g_out, "}", sizeof g_out);
}
static void draw_visitors(void) {
    static char v[24576];
    static const char req[] = "{\"get\":\"visitors\"}";
    int n = hal_station_read(req, sizeof req - 1, v, sizeof v - 1);
    v[n > 0 ? n : 0] = 0;
    unsigned today = num_at(v, "today"), week = num_at(v, "week"), total = num_at(v, "total");
    unsigned people = num_at(v, "people");
    char val[24], hint[96], addr[64];

    s_cpy(g_out, "{\"type\":\"ui.stats.set\",\"field\":\"stats\",\"tiles\":[", sizeof g_out);
    int first = 1;
    /* Visits, with the last fourteen days drawn under the number. */
    val[0] = 0; num(val, today, 1, sizeof val);
    hint[0] = 0; num(hint, week, 1, sizeof hint); s_cat(hint, " in the last 7 days", sizeof hint);
    tile(&first, "visits", "Visits today", val, hint, "insights", "#4FC3F7", 1, 0);
    {
        const char *d = pkt__member(v, "days");
        g_out[s_len(g_out) - 1] = 0;   /* reopen the tile for its line */
        s_cat(g_out, ",\"spark\":[", sizeof g_out);
        int k = 0;
        if (d) {
            d = pkt__ws(d);
            if (*d == '[') d++;
            for (; k < 14; k++) {
                d = pkt__ws(d);
                if (*d == ',') d = pkt__ws(d + 1);
                if (*d < '0' || *d > '9') break;
                unsigned x = 0;
                while (*d >= '0' && *d <= '9') x = x * 10 + (unsigned)(*d++ - '0');
                if (k) s_cat(g_out, ",", sizeof g_out);
                num(g_out, x, 1, sizeof g_out);
            }
        }
        if (!k) s_cat(g_out, "0,0", sizeof g_out);
        s_cat(g_out, "]}", sizeof g_out);
    }
    val[0] = 0; num(val, people, 1, sizeof val);
    tile(&first, "people", "People", val, "who said who they are", "people", "#81C784", 0, 0);
    val[0] = 0; num(val, total, 1, sizeof val);
    tile(&first, "total", "All visits", val, "since counting began", "bar_chart", "#FFB74D", 0, 0);
    s_cpy(addr, "xprs.dev/", sizeof addr);
    for (unsigned i = 0, o = s_len(addr); g_base[i] && o + 1 < sizeof addr; i++) { addr[o++] = lower(g_base[i]); addr[o] = 0; }
    tile(&first, "page", "Your page", addr,
         g_serving ? "Open, copy or show its QR code" : "This phone is not answering visitors",
         "public", "#BA68C8", 1, 1);
    s_cat(g_out, "]}", sizeof g_out);
    say(g_out);

    /* Who: the most recent first, by the name the owner knows them by. */
    l_begin("who", "Who visited");
    const char *a = pkt__member(v, "who");
    if (a) for (const char *r = row_next(a); r; r = row_next(json_skip(r))) {
        char call[24], name[64], sub[96], when[32];
        if (!pkt__str(pkt__member(r, "call"), call, sizeof call)) continue;
        name[0] = 0;
        pkt__str(pkt__member(r, "name"), name, sizeof name);
        unsigned visits = num_at(r, "visits");
        sub[0] = 0;
        if (name[0]) { s_cat(sub, call, sizeof sub); s_cat(sub, " · ", sizeof sub); }
        num(sub, visits, 1, sizeof sub);
        s_cat(sub, visits == 1 ? " visit · " : " visits · ", sizeof sub);
        ago(num64_at(r, "last"), when, sizeof when);
        s_cat(sub, when, sizeof sub);
        l_row(call, name[0] ? name : call, sub, "person");
        l_row_end();
    }
    /* Visits by people who did not sign in: one row, so the list never
     * says "no visitors" under a count that has some. */
    unsigned named = num_at(v, "named");
    if (total > named) {
        char sub[96] = "";
        num(sub, total - named, 1, sizeof sub);
        s_cat(sub, total - named == 1 ? " visit by somebody who did not sign in"
                                      : " visits by people who did not sign in", sizeof sub);
        l_row("", "Without a name", sub, "visibility_off");
        l_row_end();
    }
    /* Nobody yet: no section, so the list says what will be here. */
    if (!g_rows) { say("{\"type\":\"ui.people.set\",\"field\":\"who\",\"sections\":[]}"); return; }
    l_end();
}

/* ── The Edit tab ─────────────────────────────────────────────────────── */
static void draw_recs(void) {
    l_begin("recs", "");
    const char *p = g_rec;
    while (*p) {
        while (*p == ',' || *p == ' ') p++;
        char w[24]; unsigned k = 0;
        while (*p && *p != ',' && *p != ' ' && k + 1 < sizeof w) w[k++] = *p++;
        w[k] = 0;
        if (!k) continue;
        char l[64]; link_of(w, l, sizeof l);
        l_row(w, w, l, "star");
        l_btn("delete", "recs_remove", "Remove");
        l_row_end();
    }
    if (!g_rows) { l_row("", "Nobody recommended yet", "Add a callsign above", "star"); l_row_end(); }
    l_end();
}
static void draw_edit(void) {
    field_text("home", g_text);
    for (int i = 0; i < NSEC; i++) field_bool(k_field[i], g_on[i]);
    draw_recs();
}
static void draw_all(void) {
    read_host();
    field_bool("visitors", g_serving);
    draw_visitors();
    draw_edit();
}

/* ── Acting ───────────────────────────────────────────────────────────── */
/* Unix seconds as XPRS.md 4.8's "YYYY-MM-DD_hh:mm:ss", UTC (civil from days). */
static void ts_now(char *out, unsigned cap) {
    unsigned long long t = hal_time_epoch();
    unsigned long long days = t / 86400ULL;
    unsigned sec = (unsigned)(t % 86400ULL);
    long long z = (long long)days + 719468;
    long long era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long long y = (long long)yoe + era * 400;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    unsigned d = doy - (153 * mp + 2) / 5 + 1;
    unsigned m = mp < 10 ? mp + 3 : mp - 9;
    if (m <= 2) y++;
    out[0] = 0;
    num(out, (unsigned)y, 4, cap); s_cat(out, "-", cap);
    num(out, m, 2, cap); s_cat(out, "-", cap);
    num(out, d, 2, cap); s_cat(out, "_", cap);
    num(out, sec / 3600, 2, cap); s_cat(out, ":", cap);
    num(out, sec / 60 % 60, 2, cap); s_cat(out, ":", cap);
    num(out, sec % 60, 2, cap);
}

/* Sends the page as it is now; 1 when it went out. */
static int save_page(void) {
    static char words[8192];
    compose(words, sizeof words);
    char ts[24]; ts_now(ts, sizeof ts);
    g_post[0] = 0;
    pkt_put(g_post, sizeof g_post, "t", "blog");
    pkt_put(g_post, sizeof g_post, "f", g_me);
    pkt_put(g_post, sizeof g_post, "ts", ts);
    pkt_put(g_post, sizeof g_post, "title", "home");
    pkt_put(g_post, sizeof g_post, "m", words);
    unsigned n = pkt_end(g_post, sizeof g_post);
    char id[16];
    if (!n || hal_xprs_send(g_post, n, id, sizeof id) != 0) {
        snack("Could not save: the text is too long");
        return 0;
    }
    return 1;
}

static void open_link(const char *title, const char *link) {
    s_cpy(g_out, "{\"type\":\"ui.prompt\",\"id\":\"page\",\"title\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, title);
    s_cat(g_out, "\",\"body\":\"", sizeof g_out);
    s_cat(g_out, link, sizeof g_out);
    s_cat(g_out, "\",\"copy\":\"", sizeof g_out);
    s_cat(g_out, link, sizeof g_out);
    s_cat(g_out, "\",\"qr\":\"", sizeof g_out);
    s_cat(g_out, link, sizeof g_out);
    s_cat(g_out, "\",\"open\":\"", sizeof g_out);
    s_cat(g_out, link, sizeof g_out);
    s_cat(g_out, "\",\"confirm\":\"Done\"}", sizeof g_out);
    say(g_out);
}

/* A field the page sent with the command, as text; "" when absent. */
static const char *fld(const char *name, char *v, unsigned cap) {
    v[0] = 0;
    const char *f = pkt__member(g_msg, "fields");
    if (f) pkt__str(pkt__member(f, name), v, cap);
    return v;
}
static int fld_bool(const char *name, int dflt) {
    const char *f = pkt__member(g_msg, "fields");
    const char *v = f ? pkt__member(f, name) : 0;
    return v ? *v == 't' : dflt;
}

static int has_call(const char *list, const char *call) {
    const char *p = list;
    while (*p) {
        while (*p == ',' || *p == ' ') p++;
        unsigned k = 0;
        while (p[k] && p[k] != ',' && p[k] == call[k]) k++;
        if (!call[k] && (!p[k] || p[k] == ',')) return 1;
        while (*p && *p != ',') p++;
    }
    return 0;
}
/* A callsign: X, a digit 1-6, then 2 to 5 letters or digits. */
static int callsign_ok(const char *c) {
    unsigned n = s_len(c);
    if (n < 4 || n > 7 || c[0] != 'X' || c[1] < '1' || c[1] > '6') return 0;
    for (unsigned i = 2; i < n; i++)
        if (!((c[i] >= 'A' && c[i] <= 'Z') || (c[i] >= '0' && c[i] <= '9'))) return 0;
    return 1;
}
static void rec_add(void) {
    char v[64], add[32];
    fld("rec_new", v, sizeof v);
    trim(v);
    take_calls(v, v + s_len(v), add, sizeof add);
    field_text("rec_new", "");
    if (!add[0]) return;
    if (!callsign_ok(add)) { snack("That is not a callsign, like X1ABCD"); return; }
    if (has_call(g_rec, add)) { snack("Already recommended"); return; }
    if (g_rec[0]) s_cat(g_rec, ", ", sizeof g_rec);
    s_cat(g_rec, add, sizeof g_rec);
    if (save_page()) snack("Added to your page");
}
static void rec_remove(const char *call) {
    char keep[sizeof g_rec] = "";
    const char *p = g_rec;
    while (*p) {
        while (*p == ',' || *p == ' ') p++;
        char w[24]; unsigned k = 0;
        while (*p && *p != ',' && *p != ' ' && k + 1 < sizeof w) w[k++] = *p++;
        w[k] = 0;
        if (!k || s_eq(w, call)) continue;
        if (keep[0]) s_cat(keep, ", ", sizeof keep);
        s_cat(keep, w, sizeof keep);
    }
    s_cpy(g_rec, keep, sizeof g_rec);
    if (save_page()) snack("Removed from your page");
}

static void on_command(const char *cmd) {
    char id[48];
    if (s_eq(cmd, "stats_tap")) {
        fld("stats_id", id, sizeof id);
        if (s_eq(id, "page")) open_link("Your page", g_link);
        return;
    }
    if (s_eq(cmd, "open_page")) { open_link("Your page", g_link); return; }
    if (s_eq(cmd, "who_tap")) {
        char l[64];
        fld("who_id", id, sizeof id);
        if (!id[0]) return;
        link_of(id, l, sizeof l);
        open_link(id, l);
        return;
    }
    if (s_eq(cmd, "visitors_apply")) {
        int on = fld_bool("visitors", !g_serving);
        const char *kv = on ? "hostStation=1" : "hostStation=0";
        if (hal_xprs_set_pref(kv, s_len(kv)) == 0) g_serving = on;
        field_bool("visitors", g_serving);
        draw_visitors();
        snack(g_serving ? "This phone answers your visitors" : "This phone no longer answers visitors");
        return;
    }
    if (s_eq(cmd, "save_text")) {
        static char v[6000];
        fld("home", v, sizeof v);
        trim(v);
        s_cpy(g_text, v, sizeof g_text);
        if (save_page()) snack("Saved. Visitors see it now");
        return;
    }
    /* A section switched: on_<section>_apply. */
    if (s_starts(cmd, "on_")) {
        for (int i = 0; i < NSEC; i++) {
            unsigned n = s_len(k_field[i]);
            if (!s_starts(cmd, k_field[i]) || !s_eq(cmd + n, "_apply")) continue;
            g_on[i] = fld_bool(k_field[i], !g_on[i]);
            if (i == S_FOLLOWING && g_on[i]) ask_follows();
            if (save_page()) snack(g_on[i] ? "Shown on your page" : "Hidden from your page");
            else field_bool(k_field[i], g_on[i] = !g_on[i]);
            return;
        }
        return;
    }
    if (s_eq(cmd, "rec_add")) { rec_add(); draw_recs(); return; }
    if (s_eq(cmd, "recs_remove")) {
        fld("recs_id", id, sizeof id);
        if (id[0]) { rec_remove(id); draw_recs(); }
        return;
    }
}

/* ── Module ───────────────────────────────────────────────────────────── */
static int g_fill_pending;
static const char k_visits[] = "core.visitors";

void module_init(void) {
    unsigned n = hal_identity(g_me, sizeof g_me - 1);
    g_me[n] = 0;
    unsigned k = 0;
    for (; g_me[k] && g_me[k] != '-' && k + 1 < sizeof g_base; k++) g_base[k] = upper(g_me[k]);
    g_base[k] = 0;
    link_of(g_base, g_link, sizeof g_link);
    defaults();
    load_published();
    follows_load();
    if (g_on[S_FOLLOWING] && !follows_known()) ask_follows();
    /* A screen only: a headless engine never draws (performance.md 8.34). */
    g_fill_pending = hal_ui_attached();
    if (g_fill_pending) hal_event_subscribe(k_visits, sizeof k_visits - 1);
}

void module_tick(void) {}
void module_destroy(void) {}
uint32_t module_tick_interval_ms(void) { return 0; }

void module_handle_event(void) {
    if (g_fill_pending) { g_fill_pending = 0; draw_all(); }
    while (hal_msg_available() != 0) {
        uint32_t n = hal_msg_recv(g_msg, sizeof g_msg - 1);
        if (n == 0) break;
        g_msg[n] = 0;
        char v[48];
        if (pkt__str(pkt__member(g_msg, "type"), v, sizeof v) && s_eq(v, "widget.response")) {
            /* A different follow list: the page shows the new one. */
            if (follows_got(g_msg) && g_on[S_FOLLOWING]) save_page();
            continue;
        }
        if (pkt__str(pkt__member(g_msg, "command"), v, sizeof v)) on_command(v);
    }
    int visited = 0;
    for (int guard = 0; guard < 32 && hal_event_available() != 0; guard++) {
        static char topic[48], data[256];
        for (unsigned i = 0; i < sizeof topic; i++) topic[i] = 0;
        if (hal_event_recv(topic, sizeof topic - 1, data, sizeof data - 1) == 0) break;
        if (s_eq(topic, k_visits)) visited = 1;
    }
    if (visited) draw_visitors();
}
