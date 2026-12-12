/*
 * tools.xprs.homepage — the person's own page, xprs.dev/<callsign>, and
 * everything on it, run from one place.
 *
 * The page is drawn by the station's web page (portal chat_page.html,
 * person mode) from what an archiver keeps of the person. Each tab here
 * manages one part of it, with the verbs the parts already have:
 *
 *   Page     the address, Open my page, answering visitors (`hostStation`),
 *            which sections the page shows and in what order
 *   Text     the home text (Markdown), with its preview
 *   Status   write a status, see and withdraw yours (hal_xprs_post)
 *   Blog     write a post, see and withdraw yours (t:blog, hal_xprs_send)
 *   Forum    the forum categories this device's station hosts: make,
 *            rename, open or close to the public, remove
 *   Chat     the same for its chat rooms
 *   Files    the photo, music and file rooms it shares (`station.share`)
 *   People   who you follow, and the people and places you recommend
 *
 * The layout, the recommendations and the follow list shown are ONE signed
 * post, read by every archiver like any other (XPRS.md 18.1: the next post
 * of the same title replaces it):
 *
 *   t:blog title:home m:sections: home, status, blog, forum, ...
 *                       recommend: X1ABCD, X3PTZM
 *                       following: X1EFGH, X4PL3M
 *                       <the home text, Markdown>
 *
 * lines ending at U+2028 (XPRS.md 4.11). No new wire word. Rooms are the
 * station's own (`station.room`, `station.manage`, read back with
 * hal_station_read "offers"); `core.station` says when they changed.
 *
 * No clock: everything here happens because the person did something, or
 * the station said something changed.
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
static const char *const k_label[NSEC] = {
    "Home text", "Status", "Blog", "Forum", "Chat", "Files", "Following", "Recommends",
};
static const char *const k_icon[NSEC] = {
    "person", "campaign", "menu_book", "forum", "groups", "folder_shared", "people", "star",
};
/* The tab each section is managed on. */
static const char *const k_tab[NSEC] = {
    "Write", "Write", "Write", "Shared", "Shared", "Shared", "People", "People",
};
static int g_order[NSEC];   /* indices into k_sec, in page order */
static int g_on[NSEC];      /* by index into k_sec */

/* ── State ────────────────────────────────────────────────────────────── */
static char g_me[40];        /* the wire callsign posts are signed as */
static char g_base[24];      /* bare: X1ABCD, the page's name */
static char g_link[80];      /* https://xprs.dev/x1abcd */
static char g_x3[24];        /* how this device's station is browsed (our callsign) */
static char g_station[24];   /* its X3, the name visitors know it by */
static char g_text[6000];    /* the home text, lines by '\n' */
static char g_rec[400];      /* "X1ABCD, X3PTZM" */
static char g_follow[600];   /* "X1EFGH, X4PL3M": who is followed */
static char g_published[24]; /* ts of the home post, "" when none */
static int  g_dirty;         /* changed since it was published */
static int  g_serving = 1;

static char g_msg[16384];
static char g_buf[65536];
static char g_out[24576];
static char g_post[12288];
static char g_rooms[32768];  /* the station's offers, as read */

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
    /* The rest, its line ends as '\n' for the editor. */
    unsigned o = 0;
    while (*p == '\n' || is_ls(p)) p += *p == '\n' ? 1 : 3;
    for (; *p && o + 2 < sizeof g_text; ) {
        if (is_ls(p)) { g_text[o++] = '\n'; p += 3; continue; }
        g_text[o++] = *p++;
    }
    while (o && (g_text[o - 1] == '\n' || g_text[o - 1] == ' ')) o--;
    g_text[o] = 0;
}

/* Who this device follows by callsign, ", " between, at most 24. */
/* Who this person follows is the Status wapp's list (XPRS.md 16.2): it is
 * asked through the broker (people.following, apps/wapp-interfaces.md 5) and
 * answers with widget.response; the answer lands in g_follow (follows_got). */
static void ask_follows(void) {
    static const char q[] =
        "{\"type\":\"widget.request\",\"widget\":\"people.following\",\"req_id\":\"following\",\"args\":{}}";
    hal_msg_send(q, sizeof q - 1);
}
/* Asking starts Status's engine (a whole wasm instance on the UI isolate),
 * so the answer is kept in our store ("follows", "v:" + the list) and asked
 * again only when it is about to be used: Publish with the section on, or the
 * section switched on. A wapp open is never the cue. */
static int g_publish_wait;
static int g_fill_pending;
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
 * an answer with an error leaves the list we had. */
static int follows_got(const char *msg) {
    char rid[24];
    if (!pkt__str(pkt__member(msg, "req_id"), rid, sizeof rid) || !s_eq(rid, "following")) return 0;
    const char *res = pkt__member(msg, "result");
    const char *a = res ? pkt__member(res, "calls") : 0;
    if (a) {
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
    }
    return 1;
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
    if (g_on[S_FOLLOWING]) {
        if (g_follow[0]) {
            s_cat(out, LS, cap);
            s_cat(out, "following: ", cap);
            s_cat(out, g_follow, cap);
        }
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

/* ── The draft: what the person changed and has not published ───────── */
static void draft_save(void) {
    compose(g_post, sizeof g_post);
    hal_kv_set("draft", 5, g_post, s_len(g_post));
    g_dirty = 1;
}

/* ── Reading what is published ────────────────────────────────────────── */
static int history(const char *types, int limit) {
    char q[160] = "{\"from\":\"";
    s_cat(q, g_me, sizeof q);
    s_cat(q, "\",\"types\":[\"", sizeof q);
    s_cat(q, types, sizeof q);
    s_cat(q, "\"],\"limit\":", sizeof q);
    num(q, (unsigned)limit, 1, sizeof q);
    s_cat(q, "}", sizeof q);
    int n = hal_xprs_history(q, s_len(q), g_buf, sizeof g_buf - 1);
    if (n <= 0) { g_buf[0] = 0; return 0; }
    g_buf[n] = 0;
    return n;
}
/* The rows of a JSON array, in order: each call gives the next row's start. */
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
/* Whether a row of g_buf withdrew the packet [id] (r:<id> remove:<type>). */
static int withdrawn(const char *id, const char *type) {
    for (const char *r = row_next(g_buf); r; r = row_next(json_skip(r))) {
        char rid[16], rem[16];
        if (pkt_get(r, "r", rid, sizeof rid) && s_eq(rid, id) &&
            pkt_get(r, "remove", rem, sizeof rem) && s_eq(rem, type)) return 1;
    }
    return 0;
}

/* The newest home post of mine into the state; 1 when there is one. */
static int load_published(void) {
    g_published[0] = 0;
    if (!history("blog", 80)) return 0;
    for (const char *r = row_next(g_buf); r; r = row_next(json_skip(r))) {
        if (!title_is(r, "home")) continue;
        /* A home text longer than one packet comes back as its parts:
         * the newest whole one is the page. */
        static char m[8192];
        char id[7];
        if (!wparts_whole(g_buf, r, m, sizeof m, id)) continue;
        parse(m);
        pkt_get(r, "ts", g_published, sizeof g_published);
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
/* details: begin, sections of items, end. */
static int g_items;
static void d_begin(const char *field) {
    s_cpy(g_out, "{\"type\":\"ui.field.set\",\"field\":\"", sizeof g_out);
    s_cat(g_out, field, sizeof g_out);
    s_cat(g_out, "\",\"value\":[", sizeof g_out);
    g_items = -1;
}
static void d_section(const char *title) {
    if (g_items >= 0) s_cat(g_out, "]},", sizeof g_out);
    s_cat(g_out, "{\"title\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, title);
    s_cat(g_out, "\",\"items\":[", sizeof g_out);
    g_items = 0;
}
static void d_item(const char *label, const char *value, int mono, int md) {
    if (g_items > 0) s_cat(g_out, ",", sizeof g_out);
    s_cat(g_out, "{\"label\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, label);
    s_cat(g_out, "\",\"value\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, value);
    s_cat(g_out, "\"", sizeof g_out);
    if (mono) s_cat(g_out, ",\"mono\":true", sizeof g_out);
    if (md) s_cat(g_out, ",\"md\":true", sizeof g_out);
    s_cat(g_out, "}", sizeof g_out);
    g_items++;
}
static void d_end(void) {
    if (g_items >= 0) s_cat(g_out, "]}", sizeof g_out);
    s_cat(g_out, "]}", sizeof g_out);
    say(g_out);
}

/* A list of rows ($type "people"): begin, rows, end. Each row may carry
 * small buttons; a button sends its action with <field>_id. */
static int g_rows, g_btns;
static void l_begin(const char *field) {
    s_cpy(g_out, "{\"type\":\"ui.people.set\",\"field\":\"", sizeof g_out);
    s_cat(g_out, field, sizeof g_out);
    s_cat(g_out, "\",\"sections\":[{\"title\":\"\",\"items\":[", sizeof g_out);
    g_rows = 0;
}
static void l_row(const char *id, const char *title, const char *sub, const char *icon, int dim) {
    if (g_rows++) s_cat(g_out, ",", sizeof g_out);
    s_cat(g_out, "{\"id\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, id);
    s_cat(g_out, "\",\"title\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, title);
    s_cat(g_out, "\",\"subtitle\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, sub);
    s_cat(g_out, "\",\"icon\":\"", sizeof g_out);
    s_cat(g_out, icon, sizeof g_out);
    s_cat(g_out, "\",\"tint\":\"blue\"", sizeof g_out);
    if (dim) s_cat(g_out, ",\"dim\":true", sizeof g_out);
    s_cat(g_out, ",\"buttons\":[", sizeof g_out);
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
/* An inline list draws nothing when empty, so an empty one says so. */
static void l_end_or(const char *none, const char *icon) {
    if (!g_rows) { l_row("", none, "", icon, 1); l_row_end(); }
    l_end();
}

static void snack(const char *t) {
    s_cpy(g_out, "{\"type\":\"ui.snack\",\"text\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, t);
    s_cat(g_out, "\"}", sizeof g_out);
    say(g_out);
}

/* "2026-12-11_15:20:00" as "11 Dec 2026, 15:20 UTC". */
static void when(const char *ts, char *out, unsigned cap) {
    static const char *const mon[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                         "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    out[0] = 0;
    if (s_len(ts) < 16) { s_cpy(out, ts, cap); return; }
    int m = (ts[5] - '0') * 10 + (ts[6] - '0');
    char d[3] = { ts[8] == '0' ? ts[9] : ts[8], ts[8] == '0' ? 0 : ts[9], 0 };
    s_cat(out, d, cap); s_cat(out, " ", cap);
    s_cat(out, (m >= 1 && m <= 12) ? mon[m - 1] : "?", cap); s_cat(out, " ", cap);
    char y[5] = { ts[0], ts[1], ts[2], ts[3], 0 };
    s_cat(out, y, cap); s_cat(out, ", ", cap);
    char t[6] = { ts[11], ts[12], ':', ts[14], ts[15], 0 };
    s_cat(out, t, cap); s_cat(out, " UTC", cap);
}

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

/* A post's text with its line ends as U+2028, for the wire. */
static void wire_lines(const char *in, char *out, unsigned cap) {
    unsigned o = 0;
    for (const char *p = in; *p && o + 4 < cap; p++) {
        if (*p == '\r') continue;
        if (*p == '\n') { out[o++] = '\xE2'; out[o++] = '\x80'; out[o++] = '\xA8'; }
        else out[o++] = *p;
    }
    out[o] = 0;
}
/* The first line of a text, at most [max] bytes, for a list row. */
static void first_line(const char *in, char *out, unsigned cap, unsigned max) {
    unsigned o = 0;
    for (const char *p = in; *p && !is_ls(p) && *p != '\n' && o + 4 < cap && o < max; p++)
        out[o++] = *p;
    out[o] = 0;
    if (o == max) s_cat(out, "…", cap);
}

static void rec_link(const char *call, char *out, unsigned cap) {
    s_cpy(out, "https://xprs.dev/", cap);
    unsigned n = s_len(out);
    for (unsigned i = 0; call[i] && n + 1 < cap; i++) out[n++] = lower(call[i]);
    out[n] = 0;
}

/* ── The station's rooms (offers) ─────────────────────────────────────── */
static void read_host(void) {
    static const char req[] = "{\"get\":\"host\"}";
    int n = hal_station_read(req, sizeof req - 1, g_buf, sizeof g_buf - 1);
    if (n <= 0) return;
    g_buf[n] = 0;
    const char *s = pkt__member(g_buf, "serving");
    if (s) g_serving = *s == 't';
    pkt__str(pkt__member(g_buf, "call"), g_x3, sizeof g_x3);
    pkt__str(pkt__member(g_buf, "station"), g_station, sizeof g_station);
}
static void read_rooms(void) {
    g_rooms[0] = 0;
    if (!g_x3[0]) return;
    char q[80] = "{\"get\":\"offers\",\"call\":\"";
    s_cat(q, g_x3, sizeof q);
    s_cat(q, "\"}", sizeof q);
    int n = hal_station_read(q, s_len(q), g_rooms, sizeof g_rooms - 1);
    if (n <= 0) { g_rooms[0] = 0; return; }
    g_rooms[n] = 0;
}
/* Whether kind [k] is one of the space-separated [kinds]. */
static int kind_in(const char *k, const char *kinds) {
    const char *p = kinds;
    while (*p) {
        unsigned i = 0;
        while (p[i] && p[i] != ' ' && k[i] == p[i]) i++;
        if ((!p[i] || p[i] == ' ') && !k[i]) return 1;
        while (*p && *p != ' ') p++;
        while (*p == ' ') p++;
    }
    return 0;
}
static int count_rooms(const char *kinds) {
    const char *a = pkt__member(g_rooms, "rooms");
    if (!a) return 0;
    int n = 0;
    for (const char *r = row_next(a); r; r = row_next(json_skip(r))) {
        char k[16];
        if (pkt__str(pkt__member(r, "kind"), k, sizeof k) && kind_in(k, kinds)) n++;
    }
    return n;
}
static int room_private(const char *r) {
    const char *p = pkt__member(r, "private");
    return p && *p == 't';
}

/* ── The Page tab ─────────────────────────────────────────────────────── */
static void status_line(char *st, unsigned cap) {
    if (g_dirty) s_cpy(st, "Changes not published yet: press Publish", cap);
    else if (g_published[0]) { s_cpy(st, "Published ", cap); char w[40]; when(g_published, w, sizeof w); s_cat(st, w, cap); }
    else s_cpy(st, "Not published yet", cap);
}
static void draw_page(void) {
    char st[80];
    status_line(st, sizeof st);
    d_begin("link");
    d_section("");
    d_item("Address", g_link, 1, 0);
    d_item("Page", st, 0, 0);
    if (g_station[0]) d_item("Served by", g_station, 1, 0);
    d_end();
    field_bool("visitors", g_serving);
    field_text("text_state", st);
}

/* What each section has now, for its row. */
static int g_n_status, g_n_posts;
static unsigned count_calls(const char *list) {
    unsigned n = 0;
    for (const char *p = list; *p; p++) if (*p == ',') n++;
    return list[0] ? n + 1 : 0;
}
static void section_has(int i, char *out, unsigned cap) {
    unsigned n = 0;
    out[0] = 0;
    switch (i) {
    case S_HOME: s_cpy(out, g_text[0] ? "Written" : "Nothing written yet", cap); return;
    case S_STATUS: n = (unsigned)g_n_status; num(out, n, 1, cap); s_cat(out, n == 1 ? " status" : " statuses", cap); return;
    case S_BLOG: n = (unsigned)g_n_posts; num(out, n, 1, cap); s_cat(out, n == 1 ? " post" : " posts", cap); return;
    case S_FORUM: n = (unsigned)count_rooms("forum"); num(out, n, 1, cap); s_cat(out, n == 1 ? " category" : " categories", cap); return;
    case S_CHAT: n = (unsigned)count_rooms("chat"); num(out, n, 1, cap); s_cat(out, n == 1 ? " room" : " rooms", cap); return;
    case S_FILES: n = (unsigned)count_rooms("gallery music library"); num(out, n, 1, cap); s_cat(out, n == 1 ? " shared room" : " shared rooms", cap); return;
    case S_FOLLOWING: n = count_calls(g_follow); num(out, n, 1, cap); s_cat(out, " followed", cap); return;
    case S_RECOMMENDS: n = count_calls(g_rec); num(out, n, 1, cap); s_cat(out, " recommended", cap); return;
    }
}
static void draw_sections(void) {
    l_begin("sections");
    for (int k = 0; k < NSEC; k++) {
        int i = g_order[k];
        char title[48] = "", sub[96], has[64];
        num(title, (unsigned)k + 1, 1, sizeof title);
        s_cat(title, ". ", sizeof title);
        s_cat(title, k_label[i], sizeof title);
        s_cpy(sub, g_on[i] ? "Shown · " : "Hidden · ", sizeof sub);
        section_has(i, has, sizeof has);
        s_cat(sub, has, sizeof sub);
        l_row(k_sec[i], title, sub, k_icon[i], !g_on[i]);
        if (k > 0) l_btn("arrow_upward", "sec_up", "Move up");
        if (k + 1 < NSEC) l_btn("arrow_downward", "sec_down", "Move down");
        l_btn(g_on[i] ? "visibility" : "visibility_off", "sec_toggle",
              g_on[i] ? "Hide from my page" : "Show on my page");
        l_row_end();
    }
    l_end();
}

/* ── The Text tab ─────────────────────────────────────────────────────── */
static void draw_text_preview(void) {
    d_begin("home_md");
    d_section("");
    d_item("As visitors see it", g_text[0] ? g_text : "Nothing written yet", 0, g_text[0] != 0);
    d_end();
}

/* title: is a label (XPRS.md 18.1): lowercase letters, digits and '-', as
 * the page's slugOf makes it. "Antenna notes" -> "antenna-notes". */
static void slug_of(const char *t, char *out, unsigned cap) {
    unsigned o = 0; int dash = 0;
    for (; *t && o + 1 < cap && o < 40; t++) {
        char ch = lower(*t);
        if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')) {
            if (dash && o) out[o++] = '-';
            if (o + 1 < cap) out[o++] = ch;
            dash = 0;
        } else dash = 1;
    }
    out[o] = 0;
}
/* A label read as words: dashes as spaces, the first letter capital. */
static void slug_words(const char *s, char *out, unsigned cap) {
    unsigned o = 0;
    for (; *s && o + 1 < cap; s++) out[o++] = *s == '-' ? ' ' : *s;
    out[o] = 0;
    if (out[0] >= 'a' && out[0] <= 'z') out[0] = (char)(out[0] - 32);
}
/* ── The Status and Blog tabs ─────────────────────────────────────────── */
/* Each list is read once and counts what it lists, for the Page tab's rows;
 * at most 40 are drawn. */
static void draw_statuses(void) {
    l_begin("statuses");
    g_n_status = 0;
    if (history("status", 60)) {
        int n = 0;
        for (const char *r = row_next(g_buf); r; r = row_next(json_skip(r))) {
            char rem[12], id[16], ts[24], w[40], line[140];
            static char m[2000];
            if (pkt_get(r, "remove", rem, sizeof rem)) continue;
            if (!pkt__str(pkt__member(r, "id"), id, sizeof id)) continue;
            if (withdrawn(id, "status")) continue;
            g_n_status++;
            if (n >= 40 || !pkt_get(r, "m", m, sizeof m)) continue;
            ts[0] = 0; pkt_get(r, "ts", ts, sizeof ts);
            when(ts, w, sizeof w);
            first_line(m, line, sizeof line, 120);
            l_row(id, line, w, "campaign", 0);
            l_btn("delete", "statuses_remove", "Withdraw this status");
            l_row_end();
            n++;
        }
    }
    l_end_or("No statuses yet", "campaign");
}
static void draw_posts(void) {
    l_begin("posts");
    g_n_posts = 0;
    if (history("blog", 80)) {
        int n = 0;
        for (const char *r = row_next(g_buf); r; r = row_next(json_skip(r))) {
            char rem[12], id[7], ts[24], w[40], t[120], line[140], sub[200];
            static char m[2400];
            if (pkt_get(r, "remove", rem, sizeof rem) || pkt_get(r, "d", rem, sizeof rem)) continue;
            if (!pkt_get(r, "title", t, sizeof t) || !t[0] || title_is(r, "home")) continue;
            /* A long post is its parts joined, named by the whole (7.6). */
            if (!wparts_whole(g_buf, r, m, sizeof m, id)) continue;
            if (withdrawn(id, "blog")) continue;
            g_n_posts++;
            if (n >= 40) continue;
            ts[0] = 0; pkt_get(r, "ts", ts, sizeof ts);
            when(ts, w, sizeof w);
            first_line(m, line, sizeof line, 90);
            s_cpy(sub, w, sizeof sub);
            if (line[0]) { s_cat(sub, " · ", sizeof sub); s_cat(sub, line, sizeof sub); }
            char words_t[128];
            slug_words(t, words_t, sizeof words_t);
            l_row(id, words_t, sub, "menu_book", 0);
            l_btn("delete", "posts_remove", "Withdraw this post");
            l_row_end();
            n++;
        }
    }
    l_end_or("No posts yet", "menu_book");
}

/* ── The Forum, Chat and Files tabs ───────────────────────────────────── */
static void draw_rooms(const char *field, const char *kinds, const char *icon) {
    l_begin(field);
    const char *a = pkt__member(g_rooms, "rooms");
    if (a) for (const char *r = row_next(a); r; r = row_next(json_skip(r))) {
        char k[16], call[24], name[64], about[160], sub[220], act[40];
        if (!pkt__str(pkt__member(r, "kind"), k, sizeof k) || !kind_in(k, kinds)) continue;
        if (!pkt__str(pkt__member(r, "call"), call, sizeof call)) continue;
        name[0] = about[0] = 0;
        pkt__str(pkt__member(r, "name"), name, sizeof name);
        pkt__str(pkt__member(r, "about"), about, sizeof about);
        int priv = room_private(r);
        s_cpy(sub, priv ? "Private, members only" : "Public, on your page", sizeof sub);
        /* A shared folder wears its kind: photos, music or files. */
        const char *ic = s_eq(k, "gallery") ? "photo_library" : s_eq(k, "music") ? "library_music"
                       : s_eq(k, "library") ? "folder" : icon;
        if (about[0]) { s_cat(sub, " · ", sizeof sub); s_cat(sub, about, sizeof sub); }
        l_row(call, name[0] ? name : call, sub, ic, priv);
        if (!s_eq(field, "shares")) {
            s_cpy(act, field, sizeof act); s_cat(act, "_rename", sizeof act);
            l_btn("edit", act, "Rename");
        }
        s_cpy(act, field, sizeof act); s_cat(act, priv ? "_public" : "_private", sizeof act);
        l_btn(priv ? "public" : "lock", act, priv ? "Make it public" : "Make it private");
        s_cpy(act, field, sizeof act); s_cat(act, "_remove", sizeof act);
        l_btn("delete", act, "Remove");
        l_row_end();
    }
    l_end_or(s_eq(field, "forums") ? "No categories yet" : s_eq(field, "chats") ? "No rooms yet"
             : "Nothing shared yet", icon);
}

/* ── The People tab ───────────────────────────────────────────────────── */
static void list_calls(const char *field, const char *list, const char *icon, const char *rm) {
    l_begin(field);
    const char *p = list;
    while (*p) {
        while (*p == ',' || *p == ' ') p++;
        char w[24]; unsigned k = 0;
        while (*p && *p != ',' && *p != ' ' && k + 1 < sizeof w) w[k++] = *p++;
        w[k] = 0;
        if (!k) continue;
        char l[64]; rec_link(w, l, sizeof l);
        l_row(w, w, l, icon, 0);
        if (rm) l_btn("delete", rm, "Remove from my recommendations");
        l_row_end();
    }
    l_end_or(rm ? "Nobody recommended yet" : "You follow nobody yet", icon);
}
static void draw_people(void) {
    list_calls("follows", g_follow, "person", 0);
    list_calls("recs", g_rec, "star", "recs_remove");
    field_bool("show_following", g_on[S_FOLLOWING]);
}

static void draw_all(void) {
    read_host();
    read_rooms();
    draw_statuses();
    draw_posts();
    draw_page();
    draw_sections();
    field_text("home", g_text);
    draw_text_preview();
    draw_rooms("forums", "forum", "forum");
    draw_rooms("chats", "chat", "groups");
    draw_rooms("shares", "gallery music library", "folder_shared");
    draw_people();
}

/* ── The preview: the page as visitors see it, in its order ───────────── */
static void room_names(const char *kinds, char *out, unsigned cap) {
    out[0] = 0;
    const char *a = pkt__member(g_rooms, "rooms");
    if (!a) return;
    for (const char *r = row_next(a); r; r = row_next(json_skip(r))) {
        char k[16], name[64];
        if (!pkt__str(pkt__member(r, "kind"), k, sizeof k) || !kind_in(k, kinds)) continue;
        if (room_private(r)) continue;
        if (!pkt__str(pkt__member(r, "name"), name, sizeof name)) continue;
        if (out[0]) s_cat(out, "\n", cap);
        s_cat(out, name, cap);
    }
}
static void preview(void) {
    static char status[1200], posts[1200], names[1200];
    status[0] = posts[0] = 0;
    if (history("status", 1)) {
        const char *r = row_next(g_buf);
        if (r) pkt_get(r, "m", status, sizeof status);
    }
    if (history("blog", 40)) {
        int n = 0;
        for (const char *r = row_next(g_buf); r && n < 5; r = row_next(json_skip(r))) {
            char t[120], x[12];
            if (title_is(r, "home") || pkt_get(r, "remove", x, sizeof x) || pkt_get(r, "d", x, sizeof x)) continue;
            if (!pkt_get(r, "title", t, sizeof t) || !t[0]) continue;
            if (posts[0]) s_cat(posts, "\n", sizeof posts);
            s_cat(posts, t, sizeof posts);
            n++;
        }
    }
    read_rooms();
    d_begin("preview");
    d_section(g_base);
    d_item("Address", g_link, 1, 0);
    for (int k = 0; k < NSEC; k++) {
        int i = g_order[k];
        if (!g_on[i]) continue;
        d_section(k_label[i]);
        switch (i) {
        case S_HOME: d_item("", g_text[0] ? g_text : "Nothing written yet", 0, g_text[0] != 0); break;
        case S_STATUS: d_item("Latest", status[0] ? status : "No status yet", 0, status[0] != 0); break;
        case S_BLOG: d_item("Newest posts", posts[0] ? posts : "No posts yet", 0, 0); break;
        case S_FORUM: room_names("forum", names, sizeof names); d_item("Categories", names[0] ? names : "No public category yet", 0, 0); break;
        case S_CHAT: room_names("chat", names, sizeof names); d_item("Rooms", names[0] ? names : "No public room yet", 0, 0); break;
        case S_FILES: room_names("gallery music library", names, sizeof names); d_item("Shared", names[0] ? names : "Nothing shared yet", 0, 0); break;
        case S_FOLLOWING: d_item("Follows", g_follow[0] ? g_follow : "Nobody yet", 1, 0); break;
        case S_RECOMMENDS: d_item("Recommends", g_rec[0] ? g_rec : "Nobody yet", 1, 0); break;
        }
    }
    d_end();
    say("{\"type\":\"ui.screen.open\",\"name\":\"Preview\",\"title\":\"My page, as visitors see it\"}");
}

/* ── Acting ───────────────────────────────────────────────────────────── */
static int send_wire(const char *fail) {
    unsigned n = pkt_end(g_post, sizeof g_post);
    char id[16];
    if (!n || hal_xprs_send(g_post, n, id, sizeof id) != 0) { snack(fail); return 0; }
    return 1;
}

static void publish(void) {
    static char words[8192];
    compose(words, sizeof words);
    char ts[24]; ts_now(ts, sizeof ts);
    g_post[0] = 0;
    pkt_put(g_post, sizeof g_post, "t", "blog");
    pkt_put(g_post, sizeof g_post, "f", g_me);
    pkt_put(g_post, sizeof g_post, "ts", ts);
    pkt_put(g_post, sizeof g_post, "title", "home");
    pkt_put(g_post, sizeof g_post, "m", words);
    if (!send_wire("Could not publish: the text is too long")) return;
    hal_kv_delete("draft", 5);
    g_dirty = 0;
    s_cpy(g_published, ts, sizeof g_published);
    draw_page();
    snack("Your page is published");
}

static void open_page(void) {
    s_cpy(g_out, "{\"type\":\"ui.prompt\",\"id\":\"page\",\"title\":\"My page\",\"body\":\"", sizeof g_out);
    s_cat(g_out, g_link, sizeof g_out);
    s_cat(g_out, "\",\"copy\":\"", sizeof g_out);
    s_cat(g_out, g_link, sizeof g_out);
    s_cat(g_out, "\",\"qr\":\"", sizeof g_out);
    s_cat(g_out, g_link, sizeof g_out);
    s_cat(g_out, "\",\"open\":\"", sizeof g_out);
    s_cat(g_out, g_link, sizeof g_out);
    s_cat(g_out, "\",\"confirm\":\"Done\"}", sizeof g_out);
    say(g_out);
}

static void go(const char *wapp) {
    s_cpy(g_out, "{\"type\":\"wapp.open\",\"wapp\":\"", sizeof g_out);
    s_cat(g_out, wapp, sizeof g_out);
    s_cat(g_out, "\"}", sizeof g_out);
    say(g_out);
}
static void open_tab(const char *name) {
    s_cpy(g_out, "{\"type\":\"ui.screen.open\",\"name\":\"", sizeof g_out);
    s_cat(g_out, name, sizeof g_out);
    s_cat(g_out, "\"}", sizeof g_out);
    say(g_out);
}

static void move(int i, int dir) {
    for (int k = 0; k < NSEC; k++) {
        if (g_order[k] != i) continue;
        int j = k + dir;
        if (j < 0 || j >= NSEC) return;
        g_order[k] = g_order[j];
        g_order[j] = i;
        return;
    }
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

/* The editor's text, as the page sent it with a command. */
static void take_text(void) {
    static char v[6000];
    const char *f = pkt__member(g_msg, "fields");
    if (f && pkt__str(pkt__member(f, "home"), v, sizeof v)) {
        if (!s_eq(v, g_text)) { s_cpy(g_text, v, sizeof g_text); g_dirty = 1; }
    }
}

static void post_status(void) {
    static char text[1200], json[2600];
    fld("status_text", text, sizeof text);
    trim(text);
    if (!text[0]) { snack("Write something first"); return; }
    s_cpy(json, "{\"kind\":\"status\",\"text\":\"", sizeof json);
    jesc(json, sizeof json, text);
    s_cat(json, "\"}", sizeof json);
    char id[16];
    if (hal_xprs_post(json, s_len(json), id, sizeof id) < 0) { snack("Could not post the status"); return; }
    field_text("status_text", "");
    snack("Status posted");
}
static void withdraw_status(const char *id) {
    static char json[120];
    s_cpy(json, "{\"kind\":\"status\",\"withdraw\":\"", sizeof json);
    jesc(json, sizeof json, id);
    s_cat(json, "\"}", sizeof json);
    char out[16];
    if (hal_xprs_post(json, s_len(json), out, sizeof out) < 0) { snack("Could not withdraw it"); return; }
    snack("Status withdrawn");
}

static void post_blog(void) {
    static char title[120], text[6000], words[8192];
    fld("post_title", title, sizeof title);
    fld("post_text", text, sizeof text);
    trim(title); trim(text);
    char slug[48];
    slug_of(title, slug, sizeof slug);
    if (!slug[0]) { snack("A post needs a title, in letters or digits"); return; }
    if (!text[0]) { snack("Write the post first"); return; }
    wire_lines(text, words, sizeof words);
    char ts[24]; ts_now(ts, sizeof ts);
    g_post[0] = 0;
    pkt_put(g_post, sizeof g_post, "t", "blog");
    pkt_put(g_post, sizeof g_post, "f", g_me);
    pkt_put(g_post, sizeof g_post, "ts", ts);
    pkt_put(g_post, sizeof g_post, "title", slug);
    pkt_put(g_post, sizeof g_post, "m", words);
    if (!send_wire("Could not publish: the post is too long")) return;
    field_text("post_title", "");
    field_text("post_text", "");
    snack("Post published");
}
static void withdraw_post(const char *id) {
    char ts[24]; ts_now(ts, sizeof ts);
    g_post[0] = 0;
    pkt_put(g_post, sizeof g_post, "t", "blog");
    pkt_put(g_post, sizeof g_post, "f", g_me);
    pkt_put(g_post, sizeof g_post, "ts", ts);
    pkt_put(g_post, sizeof g_post, "r", id);
    pkt_put(g_post, sizeof g_post, "remove", "blog");
    if (send_wire("Could not withdraw it")) snack("Post withdrawn");
}

/* Rooms: made and renamed with `station.room`, opened, closed and removed
 * with `station.manage`; `core.station` comes back when it is done. */
static void room_create(const char *kind) {
    char nf[24], af[24], name[64], about[160];
    s_cpy(nf, kind, sizeof nf); s_cat(nf, "_name", sizeof nf);
    s_cpy(af, kind, sizeof af); s_cat(af, "_about", sizeof af);
    fld(nf, name, sizeof name); fld(af, about, sizeof about);
    trim(name); trim(about);
    if (!name[0]) { snack("Give it a name first"); return; }
    s_cpy(g_out, "{\"type\":\"station.room\",\"action\":\"create\",\"kind\":\"", sizeof g_out);
    s_cat(g_out, kind, sizeof g_out);
    s_cat(g_out, "\",\"name\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, name);
    s_cat(g_out, "\",\"about\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, about);
    s_cat(g_out, "\",\"visibility\":\"public\"}", sizeof g_out);
    say(g_out);
    field_text(nf, "");
    field_text(af, "");
    snack(s_eq(kind, "forum") ? "Making the category…" : "Making the room…");
}
static void room_manage(const char *room, const char *action) {
    s_cpy(g_out, "{\"type\":\"station.manage\",\"room\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, room);
    s_cat(g_out, "\",\"action\":\"", sizeof g_out);
    s_cat(g_out, action, sizeof g_out);
    s_cat(g_out, "\"}", sizeof g_out);
    say(g_out);
}
static void room_name_of(const char *call, char *name, unsigned cap) {
    s_cpy(name, call, cap);
    const char *a = pkt__member(g_rooms, "rooms");
    if (a) for (const char *r = row_next(a); r; r = row_next(json_skip(r))) {
        char c[24];
        if (pkt__str(pkt__member(r, "call"), c, sizeof c) && s_eq(c, call)) {
            pkt__str(pkt__member(r, "name"), name, cap);
            return;
        }
    }
}
static void ask(const char *id, const char *title, const char *body, const char *confirm, const char *value) {
    s_cpy(g_out, "{\"type\":\"ui.prompt\",\"id\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, id);
    s_cat(g_out, "\",\"title\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, title);
    s_cat(g_out, "\",\"body\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, body);
    s_cat(g_out, "\",\"confirm\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, confirm);
    s_cat(g_out, "\",\"cancel\":\"Cancel\"", sizeof g_out);
    if (value) {
        s_cat(g_out, ",\"input\":{\"value\":\"", sizeof g_out);
        jesc(g_out, sizeof g_out, value);
        s_cat(g_out, "\"}", sizeof g_out);
    }
    s_cat(g_out, "}", sizeof g_out);
    say(g_out);
}
/* A row button of a rooms list: forums_rename, chats_private, shares_remove … */
static int room_button(const char *cmd) {
    static const char *const lists[3] = { "forums", "chats", "shares" };
    for (int l = 0; l < 3; l++) {
        unsigned n = s_len(lists[l]);
        if (!s_starts(cmd, lists[l]) || cmd[n] != '_') continue;
        const char *act = cmd + n + 1;
        char idf[24], room[24], name[64], id[48];
        s_cpy(idf, lists[l], sizeof idf); s_cat(idf, "_id", sizeof idf);
        fld(idf, room, sizeof room);
        if (!room[0]) return 1;
        room_name_of(room, name, sizeof name);
        if (s_eq(act, "rename")) {
            s_cpy(id, "rename:", sizeof id); s_cat(id, room, sizeof id);
            ask(id, "Rename", "The new name", "Rename", name);
        } else if (s_eq(act, "public") || s_eq(act, "private")) {
            room_manage(room, act);
            snack(s_eq(act, "public") ? "Now public, on your page" : "Now private, members only");
        } else if (s_eq(act, "remove")) {
            char body[160] = "";
            s_cpy(id, "remove:", sizeof id); s_cat(id, room, sizeof id);
            s_cat(body, name, sizeof body);
            s_cat(body, " is closed on your station and leaves your page.", sizeof body);
            ask(id, "Remove it?", body, "Remove", 0);
        }
        return 1;
    }
    return 0;
}
static void on_prompt(void) {
    char id[48], input[64];
    fld("prompt_id", id, sizeof id);
    fld("prompt_input", input, sizeof input);
    trim(input);
    if (s_starts(id, "rename:")) {
        if (!input[0]) return;
        s_cpy(g_out, "{\"type\":\"station.room\",\"action\":\"rename\",\"room\":\"", sizeof g_out);
        jesc(g_out, sizeof g_out, id + 7);
        s_cat(g_out, "\",\"name\":\"", sizeof g_out);
        jesc(g_out, sizeof g_out, input);
        s_cat(g_out, "\"}", sizeof g_out);
        say(g_out);
        snack("Renamed");
    } else if (s_starts(id, "remove:")) {
        room_manage(id + 7, "close");
        snack("Removed");
    }
}

static void share(const char *kind) {
    s_cpy(g_out, "{\"type\":\"station.share\",\"kind\":\"", sizeof g_out);
    s_cat(g_out, kind, sizeof g_out);
    s_cat(g_out, "\"}", sizeof g_out);
    say(g_out);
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
static void rec_add(void) {
    char v[64], add[32];
    fld("rec_new", v, sizeof v);
    trim(v);
    take_calls(v, v + s_len(v), add, sizeof add);
    field_text("rec_new", "");
    if (!add[0] || has_call(g_rec, add)) return;
    if (g_rec[0]) s_cat(g_rec, ", ", sizeof g_rec);
    s_cat(g_rec, add, sizeof g_rec);
    draft_save();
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
    draft_save();
}

/* Our own status or post is listed once the archive has filed it: the
 * wapp listens to core.archive only from saying something until that copy
 * is filed (architecture.md: a subscription is a cost the whole phone pays
 * for as long as it is held), never while it is merely open. */
static const char k_filed[] = "core.archive";
static int g_await_filed;
static void await_filed(void) {
    if (!g_await_filed) hal_event_subscribe(k_filed, sizeof k_filed - 1);
    g_await_filed = 1;
}
static void filed_done(void) {
    if (g_await_filed) hal_event_unsubscribe(k_filed, sizeof k_filed - 1);
    g_await_filed = 0;
}

static void on_command(const char *cmd) {
    char id[48];
    /* The page is up: draw what init found (fields it kept are older). */
    take_text();
    if (s_eq(cmd, "publish")) {
        if (g_on[S_FOLLOWING]) { g_publish_wait = 1; ask_follows(); return; }
        publish(); draw_sections(); return;
    }
    if (s_eq(cmd, "preview")) { if (g_dirty) draft_save(); preview(); return; }
    if (s_eq(cmd, "open_page")) { open_page(); return; }
    if (s_eq(cmd, "visitors_apply")) {
        int on = fld_bool("visitors", !g_serving);
        const char *kv = on ? "hostStation=1" : "hostStation=0";
        if (hal_xprs_set_pref(kv, s_len(kv)) == 0) g_serving = on;
        draw_page();
        snack(g_serving ? "Visitors are answered" : "Visitors are not answered");
        return;
    }
    /* Page: a section's row opens its tab; its buttons move or hide it. */
    if (s_eq(cmd, "sections_tap") || s_eq(cmd, "sec_up") || s_eq(cmd, "sec_down") ||
        s_eq(cmd, "sec_toggle")) {
        int i = sec_index(fld("sections_id", id, sizeof id));
        if (i < 0) return;
        if (s_eq(cmd, "sections_tap")) { open_tab(k_tab[i]); return; }
        if (s_eq(cmd, "sec_toggle")) g_on[i] = !g_on[i];
        else move(i, s_eq(cmd, "sec_up") ? -1 : 1);
        draft_save();
        draw_sections();
        draw_page();
        if (i == S_FOLLOWING) field_bool("show_following", g_on[S_FOLLOWING]);
        return;
    }
    /* Text: typing stopped, keep what was written until it is published. */
    if (s_eq(cmd, "draft_save")) {
        if (g_dirty) { draft_save(); draw_page(); }
        draw_text_preview();
        return;
    }
    /* Status and Blog. */
    if (s_eq(cmd, "status_post")) { await_filed(); post_status(); draw_statuses(); draw_sections(); return; }
    if (s_eq(cmd, "statuses_remove")) {
        fld("statuses_id", id, sizeof id);
        if (id[0]) { await_filed(); withdraw_status(id); draw_statuses(); draw_sections(); }
        return;
    }
    if (s_eq(cmd, "post_publish")) { await_filed(); post_blog(); draw_posts(); draw_sections(); return; }
    if (s_eq(cmd, "posts_remove")) {
        fld("posts_id", id, sizeof id);
        if (id[0]) { await_filed(); withdraw_post(id); draw_posts(); draw_sections(); }
        return;
    }
    /* Forum, Chat, Files. */
    if (s_eq(cmd, "forum_create")) { room_create("forum"); return; }
    if (s_eq(cmd, "chat_create")) { room_create("chat"); return; }
    if (room_button(cmd)) return;
    if (s_eq(cmd, "prompt")) { on_prompt(); return; }
    if (s_eq(cmd, "share_photos")) { share("gallery"); return; }
    if (s_eq(cmd, "share_music")) { share("music"); return; }
    if (s_eq(cmd, "share_files")) { share("library"); return; }
    /* People. */
    if (s_eq(cmd, "rec_add")) { rec_add(); draw_people(); draw_sections(); draw_page(); return; }
    if (s_eq(cmd, "recs_remove")) {
        fld("recs_id", id, sizeof id);
        if (id[0]) { rec_remove(id); draw_people(); draw_sections(); draw_page(); }
        return;
    }
    if (s_eq(cmd, "show_following_apply")) {
        g_on[S_FOLLOWING] = fld_bool("show_following", !g_on[S_FOLLOWING]);
        if (g_on[S_FOLLOWING]) ask_follows();
        draft_save();
        draw_sections();
        draw_page();
        return;
    }
    if (s_eq(cmd, "go_social")) { if (g_dirty) draft_save(); go("social"); return; }
    if (s_eq(cmd, "go_files")) { if (g_dirty) draft_save(); go("collections"); return; }
    if (g_dirty) draft_save();
}

/* ── Module ───────────────────────────────────────────────────────────── */
void module_init(void) {
    unsigned n = hal_identity(g_me, sizeof g_me - 1);
    g_me[n] = 0;
    unsigned k = 0;
    for (; g_me[k] && g_me[k] != '-' && k + 1 < sizeof g_base; k++) g_base[k] = upper(g_me[k]);
    g_base[k] = 0;
    rec_link(g_base, g_link, sizeof g_link);
    static const char t1[] = "core.station";
    hal_event_subscribe(t1, sizeof t1 - 1);

    defaults();
    int published = load_published();
    int d = (int)hal_kv_get("draft", 5, g_msg, sizeof g_msg - 1);
    if (d > 0) {
        g_msg[d] = 0;
        parse(g_msg);
        g_dirty = 1;
    } else if (!published) {
        g_dirty = 0;
    }
    follows_load();
    if (!follows_known()) ask_follows();
    /* Drawn by the first event, which the host sends once the page's first
     * frame is up (init holds that frame back). */
    g_fill_pending = hal_ui_attached();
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
            if (follows_got(g_msg)) {
                if (g_publish_wait) { g_publish_wait = 0; publish(); }
                draw_people(); draw_sections(); draw_page();
            }
            continue;
        }
        if (pkt__str(pkt__member(g_msg, "command"), v, sizeof v)) on_command(v);
    }
    /* The station's rooms changed (made, renamed, closed, shared). */
    int rooms = 0, filed = 0;
    for (int guard = 0; guard < 32 && hal_event_available() != 0; guard++) {
        static char topic[48], data[512];
        for (unsigned i = 0; i < sizeof topic; i++) topic[i] = 0;
        if (hal_event_recv(topic, sizeof topic - 1, data, sizeof data - 1) == 0) break;
        if (s_eq(topic, "core.station")) rooms = 1;
        if (s_eq(topic, "core.archive")) filed = 1;
    }
    if (filed && g_await_filed) {
        filed_done();
        draw_statuses(); draw_posts(); draw_sections();
    }
    if (rooms) {
        read_host();
        read_rooms();
        draw_rooms("forums", "forum", "forum");
        draw_rooms("chats", "chat", "groups");
        draw_rooms("shares", "gallery music library", "folder_shared");
        draw_sections();
        draw_page();
    }
}
