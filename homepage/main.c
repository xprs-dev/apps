/*
 * tools.xprs.homepage — the person's own page, xprs.dev/<callsign>.
 *
 * The page itself is drawn by the station's web page (portal chat_page.html,
 * person mode) from what an archiver keeps of the person. What the person
 * decides about it is ONE signed post, read by every archiver like any other
 * (XPRS.md 18.1: the next post of the same title replaces it):
 *
 *   t:blog title:home m:sections: home, status, blog, ...
 *                       recommend: X1ABCD, X3PTZM
 *                       <the home text, Markdown>
 *
 * lines ending at U+2028 (XPRS.md 4.11). This wapp writes that post and
 * nothing else: no new wire word, no store of its own beyond a draft. It
 * links to the wapps that own the rest (Social: status and posts; Mesh: the
 * rooms this device hosts; Collections: files) instead of copying them.
 *
 * The switch for answering visitors is the station's own (`hostStation`),
 * read with hal_station_read {"get":"host"} and set with hal_xprs_set_pref.
 *
 * No clock: everything here happens because the person did something.
 */
#include "../hal/xprs_wasm_hal.h"
#include "../sdk/wapp_xprs.h"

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

/* ── The sections the page knows (portal personHtml), default order ──── */
#define NSEC 8
static const char *const k_sec[NSEC] = {
    "home", "status", "blog", "forum", "chat", "files", "following", "recommends",
};
static const char *const k_label[NSEC] = {
    "Home text", "Status", "Blog", "Forum", "Chat", "Files", "Following", "Recommends",
};
static const char *const k_what[NSEC] = {
    "The text you write here",
    "Your latest status",
    "Your posts",
    "The forum categories your devices host",
    "The chat rooms your devices host",
    "The files you share",
    "The people you follow",
    "The people and places you recommend",
};
static int g_order[NSEC];   /* indices into k_sec, in page order */
static int g_on[NSEC];      /* by index into k_sec */

/* ── State ────────────────────────────────────────────────────────────── */
static char g_me[40];        /* the wire callsign posts are signed as */
static char g_base[24];      /* bare: X1ABCD, the page's name */
static char g_link[80];      /* https://xprs.dev/x1abcd */
static char g_text[6000];    /* the home text, lines by '\n' */
static char g_rec[400];      /* "X1ABCD, X3PTZM" */
static char g_published[24]; /* ts of the home post, "" when none */
static int  g_dirty;         /* changed since it was published */
static int  g_serving = 1;

static char g_msg[16384];
static char g_buf[65536];
static char g_out[16384];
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
static void take_recommend(const char *v, const char *e) {
    g_rec[0] = 0;
    while (v < e) {
        while (v < e && (*v == ',' || *v == ' ' || *v == '\t')) v++;
        char w[24]; unsigned k = 0;
        while (v < e && *v != ',' && *v != ' ' && *v != '\t' && k + 1 < sizeof w)
            w[k++] = upper(*v++);
        w[k] = 0;
        if (!k) continue;
        if (g_rec[0]) s_cat(g_rec, ", ", sizeof g_rec);
        s_cat(g_rec, w, sizeof g_rec);
    }
}

/* The post's words into the state: layout lines first, then the text. */
static void parse(const char *m) {
    defaults();
    const char *p = m;
    for (;;) {
        const char *q = p;
        while (*q == ' ' || *q == '\t') q++;
        const char *key = 0;
        if (s_starts(q, "sections:") || s_starts(q, "Sections:")) key = "s";
        else if (s_starts(q, "recommend:") || s_starts(q, "Recommend:")) key = "r";
        if (!key) break;
        while (*q != ':') q++;
        q++;
        const char *e = q;
        while (*e && *e != '\n' && !is_ls(e)) e++;
        if (key[0] == 's') take_sections(q, e); else take_recommend(q, e);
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
/* The rows of g_buf, newest first: each call gives the next row's start. */
static const char *row_next(const char *p) {
    p = pkt__ws(p);
    if (*p == '[' || *p == ',') p = pkt__ws(p + 1);
    return *p == '{' ? p : 0;
}
static int title_is_home(const char *row) {
    char t[16];
    if (!pkt_get(row, "title", t, sizeof t)) return 0;
    return lower(t[0]) == 'h' && lower(t[1]) == 'o' && lower(t[2]) == 'm' &&
           lower(t[3]) == 'e' && !t[4];
}

/* The newest home post of mine into the state; 1 when there is one. */
static int load_published(void) {
    g_published[0] = 0;
    if (!history("blog", 60)) return 0;
    for (const char *r = row_next(g_buf); r; r = row_next(json_skip(r))) {
        if (!title_is_home(r)) continue;
        static char m[8192];
        pkt_get(r, "m", m, sizeof m);
        parse(m);
        pkt_get(r, "ts", g_published, sizeof g_published);
        return 1;
    }
    return 0;
}

/* ── Drawing ──────────────────────────────────────────────────────────── */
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

/* "2026-12-11_15:20:00" as "2026-12-11 15:20". */
static void when(const char *ts, char *out, unsigned cap) {
    s_cpy(out, ts, cap);
    if (s_len(out) >= 16) { out[10] = ' '; out[16] = 0; }
}

static void draw_page(void) {
    char st[64];
    d_begin("link");
    d_section("");
    d_item("Address", g_link, 1, 0);
    if (g_dirty) s_cpy(st, "Changes not published", sizeof st);
    else if (g_published[0]) {
        s_cpy(st, "Published ", sizeof st);
        char w[24]; when(g_published, w, sizeof w);
        s_cat(st, w, sizeof st);
        s_cat(st, " UTC", sizeof st);
    } else s_cpy(st, "Not published yet", sizeof st);
    d_item("Home text", st, 0, 0);
    d_end();
    field_bool("visitors", g_serving);
}

/* The sections as tiles in page order; the selected one is highlighted,
 * and the buttons under them act on it. Wide, one a row: a two-column stats
 * grid inside a group drew a blank page on the desktop (2026-12-11). */
static int g_sel;   /* index into k_sec */
static void draw_sections(void) {
    s_cpy(g_out, "{\"type\":\"ui.stats.set\",\"field\":\"sections\",\"tiles\":[", sizeof g_out);
    for (int k = 0; k < NSEC; k++) {
        int i = g_order[k];
        if (k) s_cat(g_out, ",", sizeof g_out);
        s_cat(g_out, "{\"id\":\"", sizeof g_out);
        s_cat(g_out, k_sec[i], sizeof g_out);
        s_cat(g_out, "\",\"label\":\"", sizeof g_out);
        num(g_out, (unsigned)k + 1, 1, sizeof g_out);
        s_cat(g_out, ". ", sizeof g_out);
        s_cat(g_out, k_label[i], sizeof g_out);
        s_cat(g_out, "\",\"value\":\"", sizeof g_out);
        s_cat(g_out, g_on[i] ? "Shown" : "Hidden", sizeof g_out);
        s_cat(g_out, "\",\"hint\":\"", sizeof g_out);
        s_cat(g_out, k_what[i], sizeof g_out);
        s_cat(g_out, "\",\"wide\":true,\"tap\":true,\"icon\":\"", sizeof g_out);
        s_cat(g_out, g_on[i] ? "visibility" : "toggle_off", sizeof g_out);
        s_cat(g_out, "\"", sizeof g_out);
        if (i == g_sel) s_cat(g_out, ",\"color\":\"#4F9CF9\"", sizeof g_out);
        s_cat(g_out, "}", sizeof g_out);
    }
    s_cat(g_out, "]}", sizeof g_out);
    say(g_out);
}

/* Each recommended callsign with the link a visitor follows. */
static void rec_link(const char *call, char *out, unsigned cap) {
    s_cpy(out, "https://xprs.dev/", cap);
    unsigned n = s_len(out);
    for (unsigned i = 0; call[i] && n + 1 < cap; i++) out[n++] = lower(call[i]);
    out[n] = 0;
}
static void draw_recs(void) {
    d_begin("rec_list");
    const char *p = g_rec;
    int any = 0;
    while (*p) {
        while (*p == ',' || *p == ' ') p++;
        char w[24]; unsigned k = 0;
        while (*p && *p != ',' && *p != ' ' && k + 1 < sizeof w) w[k++] = *p++;
        w[k] = 0;
        if (!k) continue;
        if (!any) d_section("");
        any = 1;
        char l[64]; rec_link(w, l, sizeof l);
        d_item(w, l, 1, 0);
    }
    d_end();
}

static void draw(void) {
    draw_page();
    field_text("home", g_text);
    field_text("recommend", g_rec);
    draw_sections();
    draw_recs();
}

/* ── The preview: the sections in the page's order, with what each shows */
static void preview(void) {
    static char status[1200], posts[1200];
    status[0] = posts[0] = 0;
    if (history("status", 1)) {
        const char *r = row_next(g_buf);
        if (r) pkt_get(r, "m", status, sizeof status);
    }
    if (history("blog", 30)) {
        int n = 0;
        for (const char *r = row_next(g_buf); r && n < 3; r = row_next(json_skip(r))) {
            if (title_is_home(r)) continue;
            char t[120];
            if (!pkt_get(r, "title", t, sizeof t) || !t[0]) continue;
            if (posts[0]) s_cat(posts, "\n", sizeof posts);
            s_cat(posts, t, sizeof posts);
            n++;
        }
    }
    d_begin("preview");
    d_section(g_base);
    d_item("Address", g_link, 1, 0);
    for (int k = 0; k < NSEC; k++) {
        int i = g_order[k];
        if (!g_on[i]) continue;
        d_section(k_label[i]);
        if (i == 0) d_item("Home text", g_text[0] ? g_text : "—", 0, g_text[0] != 0);
        else if (i == 1) d_item("Latest", status[0] ? status : "—", 0, status[0] != 0);
        else if (i == 2) d_item("Newest posts", posts[0] ? posts : "—", 0, 0);
        else if (i == 7) d_item("Callsigns", g_rec[0] ? g_rec : "—", 1, 0);
        else d_item("Shows", k_what[i], 0, 0);
    }
    d_end();
    say("{\"type\":\"ui.screen.open\",\"name\":\"Preview\",\"title\":\"Preview\"}");
}

/* ── Acting ───────────────────────────────────────────────────────────── */
static void snack(const char *t) {
    s_cpy(g_out, "{\"type\":\"ui.snack\",\"text\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, t);
    s_cat(g_out, "\"}", sizeof g_out);
    say(g_out);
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
    unsigned n = pkt_end(g_post, sizeof g_post);
    char id[16];
    if (!n || hal_xprs_send(g_post, n, id, sizeof id) != 0) {
        snack("Could not publish: the text is too long");
        return;
    }
    hal_kv_delete("draft", 5);
    g_dirty = 0;
    s_cpy(g_published, ts, sizeof g_published);
    draw_page();
    snack("Published");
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

static void move(const char *name, int dir) {
    int i = sec_index(name);
    if (i < 0) return;
    for (int k = 0; k < NSEC; k++) {
        if (g_order[k] != i) continue;
        int j = k + dir;
        if (j < 0 || j >= NSEC) return;
        g_order[k] = g_order[j];
        g_order[j] = i;
        return;
    }
}

/* The editor's fields, as the page sent them with a command. */
static void take_fields(void) {
    const char *f = pkt__member(g_msg, "fields");
    if (!f) return;
    static char v[6000];
    if (pkt__str(pkt__member(f, "home"), v, sizeof v)) {
        if (!s_eq(v, g_text)) { s_cpy(g_text, v, sizeof g_text); g_dirty = 1; }
    }
    if (pkt__str(pkt__member(f, "recommend"), v, sizeof v)) {
        char before[sizeof g_rec]; s_cpy(before, g_rec, sizeof before);
        take_recommend(v, v + s_len(v));
        if (!s_eq(before, g_rec)) g_dirty = 1;
    }
}

static void read_host(void) {
    static const char req[] = "{\"get\":\"host\"}";
    int n = hal_station_read(req, sizeof req - 1, g_buf, sizeof g_buf - 1);
    if (n <= 0) return;
    g_buf[n] = 0;
    const char *s = pkt__member(g_buf, "serving");
    if (s) g_serving = *s == 't';
}

static void on_command(const char *cmd) {
    /* The page is up: draw what init found (fields it kept are older). */
    if (s_eq(cmd, "ready")) { draw(); return; }
    take_fields();
    if (s_eq(cmd, "publish")) { publish(); draw(); return; }
    if (s_eq(cmd, "preview")) { if (g_dirty) draft_save(); preview(); return; }
    if (s_eq(cmd, "open_page")) { open_page(); return; }
    if (s_eq(cmd, "visitors_apply")) {
        const char *f = pkt__member(g_msg, "fields");
        const char *v = f ? pkt__member(f, "visitors") : 0;
        int on = v ? *v == 't' : !g_serving;
        const char *kv = on ? "hostStation=1" : "hostStation=0";
        if (hal_xprs_set_pref(kv, s_len(kv)) == 0) g_serving = on;
        draw_page();
        snack(g_serving ? "Visitors are answered" : "Visitors are not answered");
        return;
    }
    if (s_eq(cmd, "sections_tap")) {
        const char *f = pkt__member(g_msg, "fields");
        char id[24];
        if (f && pkt__str(pkt__member(f, "sections_id"), id, sizeof id)) {
            int i = sec_index(id);
            if (i >= 0) g_sel = i;
        }
        draw_sections();
        return;
    }
    if (s_eq(cmd, "sec_toggle") || s_eq(cmd, "sec_up") || s_eq(cmd, "sec_down")) {
        if (s_eq(cmd, "sec_toggle")) g_on[g_sel] = !g_on[g_sel];
        else move(k_sec[g_sel], s_eq(cmd, "sec_up") ? -1 : 1);
        draft_save();
        draw_sections();
        draw_page();
        return;
    }
    /* Typing stopped: what was written is kept until it is published. */
    if (s_eq(cmd, "draft_save")) { if (g_dirty) { draft_save(); draw_page(); } return; }
    if (s_eq(cmd, "recommend_apply")) { draft_save(); draw_recs(); draw_page(); return; }
    if (s_eq(cmd, "go_social")) { if (g_dirty) draft_save(); go("social"); return; }
    if (s_eq(cmd, "go_rooms")) { if (g_dirty) draft_save(); go("mesh"); return; }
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
    read_host();
    draw();
}

void module_tick(void) {}
void module_destroy(void) {}
uint32_t module_tick_interval_ms(void) { return 0; }

void module_handle_event(void) {
    while (hal_msg_available() != 0) {
        uint32_t n = hal_msg_recv(g_msg, sizeof g_msg - 1);
        if (n == 0) break;
        g_msg[n] = 0;
        char v[48];
        if (pkt__str(pkt__member(g_msg, "command"), v, sizeof v)) on_command(v);
    }
}
