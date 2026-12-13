/*
 * tools.xprs.homepage — the person's own page, xprs.dev/<callsign>.
 *
 * One panel on the main screen; everything else is a full panel opened from
 * the menu at the top right (never more tabs):
 *
 *   Page     who visits the page and how often (the station's own figures,
 *            hal_station_read "visitors", told on core.visitors), its
 *            address to open or share, and whether this device answers
 *            visitors (`hostStation`)
 *   Posts    the posts on the page (t:blog with a title, 18.1): write one,
 *            withdraw one (r:<id> remove:blog)
 *   Chat rooms and forum
 *            the chat rooms and forum categories this device's station
 *            hosts: made and renamed with `station.room`, made public or
 *            private and removed with `station.manage`
 *   Photos, Music, Files
 *            the person's torrents shown in each (Torrents, hal_collections):
 *            Add folder makes one from a folder, its subfolders as they are
 *            on disk; a tap opens it in Torrents, which manages it. The page
 *            names them in the home post's "photos:", "music:" and
 *            "documents:" lines and browses each as its real tree
 *   Edit     (its own panel) the About text, which sections the page
 *            shows, and the people recommended on it
 *
 * Statuses are written in Status. The rooms and files are read back with
 * hal_station_read {"get":"offers"}; `core.station` says they changed.
 *
 * What the page shows is ONE signed post, read by every archiver like any
 * other (XPRS.md 18.1: the next post of the same title replaces it):
 *
 *   t:blog title:home m:sections: home, status, blog, forum, ...
 *                       recommend: X1ABCD, X3PTZM
 *                       following: X1EFGH, X4PL3M
 *                       photos: X6ABCD   music: X6EFGH   documents: X6IJKL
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
#include "../sdk/wapp_paths.h"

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
static char g_x3[24];        /* how this device's station is browsed (our callsign) */
static char g_rooms[32768];  /* the station's offers, as read */
static char g_mods[2048];    /* its moderators, as the host read says them */
/* The torrents (X6) each space of the page shows, ", " between: Photos,
 * Music, Documents (the page's spaces; the Files panel is Documents). */
#define NTOR 3
static const char *const k_tor[NTOR] = { "photos", "music", "documents" };
static const char *const k_tor_field[NTOR] = { "photos", "music", "files" };
static char g_tor[NTOR][480];
static char g_cols[32768];   /* hal_collections list, as read */
static int  g_pick_space = -1;   /* the space a folder is being picked for */
static int  g_make_space = -1;   /* ... and being made into a torrent for */
static char g_make_tag[16];
/* Our own posts drawn at once (architecture.md, "A wapp shows its own
 * action at once"): one line per post just published, "id\tts\ttitle\tline",
 * until the archive lists it; and the ids just deleted, "id,id,". Kept in
 * kv, so a post published with no bearer up still shows after a restart. */
static char g_fresh[2048];
static char g_gone[256];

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
    for (int i = 0; i < NTOR; i++) g_tor[i][0] = 0;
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
        else if (s_starts(q, "photos:")) key = '0';
        else if (s_starts(q, "music:")) key = '1';
        else if (s_starts(q, "documents:")) key = '2';
        if (!key) break;
        while (*q != ':') q++;
        q++;
        const char *e = q;
        while (*e && *e != '\n' && !is_ls(e)) e++;
        if (key == 's') take_sections(q, e);
        else if (key == 'r') take_calls(q, e, g_rec, sizeof g_rec);
        else if (key >= '0' && key <= '2') take_calls(q, e, g_tor[key - '0'], sizeof g_tor[0]);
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
    for (int i = 0; i < NTOR; i++) {
        if (!g_tor[i][0]) continue;
        s_cat(out, LS, cap);
        s_cat(out, k_tor[i], cap);
        s_cat(out, ": ", cap);
        s_cat(out, g_tor[i], cap);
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

/* A list of rows ($type "people"): begin, rows, end. g_chev: the rows open
 * something (a chevron at their end). */
static int g_rows, g_btns, g_chev;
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
    s_cat(g_out, g_chev ? "\",\"tint\":\"blue\",\"chevron\":true,\"buttons\":["
                        : "\",\"tint\":\"blue\",\"buttons\":[", sizeof g_out);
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
    pkt__str(pkt__member(g_buf, "call"), g_x3, sizeof g_x3);
    /* Who moderates the station's rooms, for the Forum panel. */
    g_mods[0] = 0;
    const char *m = pkt__member(g_buf, "moderators");
    if (m) {
        const char *e = json_skip(m);
        unsigned len = (unsigned)(e - m);
        if (len < sizeof g_mods) { for (unsigned i = 0; i < len; i++) g_mods[i] = m[i]; g_mods[len] = 0; }
    }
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
/* ── The Posts panel ──────────────────────────────────────────────────── */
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
/* Whether a row of g_buf withdrew the packet [id] (r:<id> remove:<type>). */
static int withdrawn(const char *id, const char *type) {
    for (const char *r = row_next(g_buf); r; r = row_next(json_skip(r))) {
        char rid[16], rem[16];
        if (pkt_get(r, "r", rid, sizeof rid) && s_eq(rid, id) &&
            pkt_get(r, "remove", rem, sizeof rem) && s_eq(rem, type)) return 1;
    }
    return 0;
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
/* A title as the wire's one word: lower case, letters and digits, dashes. */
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
/* A title read as words: dashes as spaces, the first letter capital. */
static void slug_words(const char *s, char *out, unsigned cap) {
    unsigned o = 0;
    for (; *s && o + 1 < cap; s++) out[o++] = *s == '-' ? ' ' : *s;
    out[o] = 0;
    if (out[0] >= 'a' && out[0] <= 'z') out[0] = (char)(out[0] - 32);
}
/* Whether [id] is in a "a,b," list. */
static int in_ids(const char *list, const char *id) {
    unsigned n = s_len(id);
    for (const char *p = list; *p; ) {
        unsigned k = 0;
        while (p[k] && p[k] != ',') k++;
        if (k == n && n) {
            unsigned i = 0;
            while (i < n && p[i] == id[i]) i++;
            if (i == n) return 1;
        }
        p += k;
        if (*p) p++;
    }
    return 0;
}
/* Field [k] (0-3) of a fresh line into out. */
static void fresh_field(const char *line, int k, char *out, unsigned cap) {
    while (k-- > 0) {
        while (*line && *line != '\t' && *line != '\n') line++;
        if (*line == '\t') line++;
    }
    unsigned o = 0;
    while (*line && *line != '\t' && *line != '\n' && o + 1 < cap) out[o++] = *line++;
    out[o] = 0;
}
static void fresh_save(void) {
    hal_kv_set("fresh", 5, g_fresh, s_len(g_fresh));
    hal_kv_set("gone", 4, g_gone, s_len(g_gone));
}
/* Drop the fresh line of [id] (listed by the archive now, or deleted). */
static void fresh_drop(const char *id) {
    static char keep[sizeof g_fresh];
    keep[0] = 0;
    for (const char *p = g_fresh; *p; ) {
        const char *e = p;
        while (*e && *e != '\n') e++;
        char fid[16];
        fresh_field(p, 0, fid, sizeof fid);
        if (!s_eq(fid, id)) {
            unsigned n = s_len(keep), k = (unsigned)(e - p);
            if (n + k + 2 < sizeof keep) {
                for (unsigned i = 0; i < k; i++) keep[n + i] = p[i];
                keep[n + k] = '\n';
                keep[n + k + 1] = 0;
            }
        }
        p = *e ? e + 1 : e;
    }
    s_cpy(g_fresh, keep, sizeof g_fresh);
}
/* Whether the history just read (g_buf) lists the packet [id]. */
static int listed_id(int listed, const char *id) {
    if (!listed) return 0;
    for (const char *r = row_next(g_buf); r; r = row_next(json_skip(r))) {
        char rid[16];
        if (pkt__str(pkt__member(r, "id"), rid, sizeof rid) && s_eq(rid, id)) return 1;
    }
    return 0;
}
/* ── The blog: the list, a post, writing ─────────────────────────────── */
/* What is open: 0 the list, 1 a post, 2 writing. */
static int g_view;
static char g_read_id[16], g_read_slug[48];
/* The post being edited ("" a new one): its id and its name on the wire. */
static char g_edit_id[16], g_edit_slug[48];
/* The post just published, whole, until the archive lists it. */
static char g_last_id[16], g_last_slug[48], g_last_ts[24];
static char g_last_m[6144];

/* The wire's separators back to newlines (4.11 "Lines"): U+2029 an empty
 * line, U+2028 a line break. What the editor and the reader take. */
static void wire_unlines(const char *in, char *out, unsigned cap) {
    unsigned o = 0;
    for (const char *p = in; *p && o + 3 < cap; ) {
        if (is_ls(p)) {
            int para = (unsigned char)p[2] == 0xA9;
            out[o++] = '\n';
            if (para) out[o++] = '\n';
            p += 3;
            continue;
        }
        out[o++] = *p++;
    }
    out[o] = 0;
}
/* A post's own title, its first line `# Title` (18.1: a title in other
 * words than the slug is a heading on the first line); the text after it. */
static const char *split_title(const char *md, char *title, unsigned cap) {
    title[0] = 0;
    if (md[0] != '#' || md[1] != ' ') return md;
    const char *p = md + 2;
    unsigned o = 0;
    while (*p && *p != '\n' && o + 1 < cap) title[o++] = *p++;
    title[o] = 0;
    while (*p && *p != '\n') p++;
    while (*p == '\n') p++;
    return p;
}
/* The words of a text without its marks, at most [max] bytes, for a row. */
static void excerpt(const char *md, char *out, unsigned cap, unsigned max) {
    unsigned o = 0;
    int sp = 0;
    const char *p = md;
    while (*p && o + 4 < cap && (o < max || ((unsigned char)*p & 0xC0) == 0x80)) {
        if (p == md || p[-1] == '\n') {          /* a line's block marks */
            while (*p == '#') p++;
            if (*p == '>') p++;
            if ((*p == '-' || *p == '*' || *p == '+') && p[1] == ' ') p++;
            const char *d = p;
            while (*d >= '0' && *d <= '9') d++;
            if (d > p && *d == '.' && d[1] == ' ') p = d + 1;
            if (p[0] == '-' && p[1] == '-' && p[2] == '-') { while (*p && *p != '\n') p++; continue; }
        }
        if (*p == '!' && p[1] == '[') {           /* a picture */
            const char *e = p;
            while (*e && *e != ')' && *e != '\n') e++;
            p = *e == ')' ? e + 1 : e;
            continue;
        }
        if (*p == ']' && p[1] == '(') {           /* a link's address */
            while (*p && *p != ')' && *p != '\n') p++;
            if (*p == ')') p++;
            continue;
        }
        if (*p == '*' || *p == '_' || *p == '`' || *p == '~' || *p == '[') { p++; continue; }
        if (*p == '\n' || *p == ' ' || *p == '\t') {
            if (o && !sp) { out[o++] = ' '; sp = 1; }
            p++;
            continue;
        }
        out[o++] = *p++;
        sp = 0;
    }
    while (o && out[o - 1] == ' ') o--;
    out[o] = 0;
    if (*p && o >= max) s_cat(out, "…", cap);
}
static unsigned count_words(const char *t) {
    unsigned n = 0;
    int in = 0;
    for (; *t; t++) {
        int w = !(*t == ' ' || *t == '\n' || *t == '\t' || *t == '#' || *t == '-' || *t == '>');
        if (w && !in) n++;
        in = w;
    }
    return n;
}
/* Our own copy of what we published, kept until the post is withdrawn or
 * replaced: a post the archive does not list (yet) still opens and edits.
 * kv "p:<id>" = name, tab, time, tab, text. */
static void own_key(const char *id, char *k) { s_cpy(k, "p:", 16); s_cat(k, id, 16); }
static void own_keep(const char *id, const char *slug, const char *ts, const char *md) {
    static char v[6400];
    char k[16];
    own_key(id, k);
    s_cpy(v, slug, sizeof v); s_cat(v, "\t", sizeof v);
    s_cat(v, ts, sizeof v); s_cat(v, "\t", sizeof v);
    s_cat(v, md, sizeof v);
    hal_kv_set(k, s_len(k), v, s_len(v));
}
static void own_drop(const char *id) {
    char k[16];
    own_key(id, k);
    hal_kv_delete(k, s_len(k));
}
static int own_get(const char *id, char *md, unsigned cap, char *slug, char *ts) {
    static char v[6400];
    char k[16];
    own_key(id, k);
    int n = (int)hal_kv_get(k, s_len(k), v, sizeof v - 1);
    if (n <= 0) return 0;
    v[n] = 0;
    fresh_field(v, 0, slug, 48);
    fresh_field(v, 1, ts, 24);
    const char *p = v;
    for (int t = 0; t < 2 && *p; p++) if (*p == '\t') t++;
    s_cpy(md, p, cap);
    return 1;
}
/* A published post by its id: its text with newlines, its name, its time. */
static int find_post(const char *id, char *md, unsigned cap, char *slug, char *ts) {
    static char m[6144];
    if (g_last_id[0] && s_eq(g_last_id, id)) {
        s_cpy(md, g_last_m, cap);
        s_cpy(slug, g_last_slug, 48);
        s_cpy(ts, g_last_ts, 24);
        return 1;
    }
    if (history("blog", 80)) {
        for (const char *r = row_next(g_buf); r; r = row_next(json_skip(r))) {
            char rid[7];
            if (!wparts_whole(g_buf, r, m, sizeof m, rid) || !s_eq(rid, id)) continue;
            slug[0] = 0; pkt_get(r, "title", slug, 48);
            ts[0] = 0; pkt_get(r, "ts", ts, 24);
            wire_unlines(m, md, cap);
            return 1;
        }
    }
    return own_get(id, md, cap, slug, ts);
}
static void draw_posts(void) {
    g_chev = 1;
    l_begin("posts", "");
    int listed = history("blog", 80);
    /* What was just published and the archive does not list yet, first;
     * a line the archive lists now, or that was deleted, is let go. A post
     * edited under the same name is listed once, newest (18.1). */
    static char ids[512], seen[2048];
    ids[0] = 0;
    seen[0] = 0;
    for (const char *p = g_fresh; *p; ) {
        const char *e = p;
        while (*e && *e != '\n') e++;
        char id[16], ts[24], t[160], line[160], w[40], sub[220], slug[48];
        fresh_field(p, 0, id, sizeof id);
        fresh_field(p, 1, ts, sizeof ts);
        fresh_field(p, 2, t, sizeof t);
        fresh_field(p, 3, line, sizeof line);
        slug_of(t, slug, sizeof slug);
        if (listed_id(listed, id) || in_ids(g_gone, id)) {
            s_cat(ids, id, sizeof ids);
            s_cat(ids, ",", sizeof ids);
        } else if (id[0] && !in_ids(seen, slug)) {
            s_cat(seen, slug, sizeof seen);
            s_cat(seen, ",", sizeof seen);
            when(ts, w, sizeof w);
            s_cpy(sub, w, sizeof sub);
            if (line[0]) { s_cat(sub, " · ", sizeof sub); s_cat(sub, line, sizeof sub); }
            l_row(id, t, sub, "article");
            l_row_end();
        }
        p = *e ? e + 1 : e;
    }
    if (ids[0]) {
        for (const char *p = ids; *p; ) {
            char id[16];
            unsigned k = 0;
            while (*p && *p != ',' && k + 1 < sizeof id) id[k++] = *p++;
            id[k] = 0;
            if (*p) p++;
            fresh_drop(id);
        }
        fresh_save();
    }
    if (listed) {
        int n = 0;
        for (const char *r = row_next(g_buf); r && n < 40; r = row_next(json_skip(r))) {
            char rem[12], id[7], ts[24], w[40], t[48], line[160], sub[220], title[160];
            static char m[6144], md[6144];
            if (pkt_get(r, "remove", rem, sizeof rem) || pkt_get(r, "d", rem, sizeof rem)) continue;
            if (!pkt_get(r, "title", t, sizeof t) || !t[0] || title_is(r, "home")) continue;
            /* A long post is its parts joined, named by the whole (7.6). */
            if (!wparts_whole(g_buf, r, m, sizeof m, id)) continue;
            if (withdrawn(id, "blog") || in_ids(g_gone, id) || in_ids(seen, t)) continue;
            s_cat(seen, t, sizeof seen);
            s_cat(seen, ",", sizeof seen);
            ts[0] = 0; pkt_get(r, "ts", ts, sizeof ts);
            when(ts, w, sizeof w);
            wire_unlines(m, md, sizeof md);
            const char *body = split_title(md, title, sizeof title);
            if (!title[0]) slug_words(t, title, sizeof title);
            excerpt(body, line, sizeof line, 110);
            s_cpy(sub, w, sizeof sub);
            if (line[0]) { s_cat(sub, " · ", sizeof sub); s_cat(sub, line, sizeof sub); }
            l_row(id, title, sub, "article");
            l_row_end();
            n++;
        }
    }
    l_end();
    g_chev = 0;
}

/* ── The rooms and files panels: this device's station's rooms ──────────── */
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
static int room_private(const char *r) {
    const char *p = pkt__member(r, "private");
    return p && *p == 't';
}
/* A row's "⋯" menu: after l_row, instead of buttons. */
static void l_menu(const char *label, const char *value) {
    if (g_btns++ == 0) s_cat(g_out, "],\"menu\":[", sizeof g_out);
    else s_cat(g_out, ",", sizeof g_out);
    s_cat(g_out, "{\"label\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, label);
    s_cat(g_out, "\",\"value\":\"", sizeof g_out);
    s_cat(g_out, value, sizeof g_out);
    s_cat(g_out, "\"}", sizeof g_out);
}
/* The first room of [kind], its callsign into [call] (or ""), and whether
 * it is private. */
static int room_of(const char *kind, char *call, unsigned cap) {
    call[0] = 0;
    const char *a = pkt__member(g_rooms, "rooms");
    if (a) for (const char *r = row_next(a); r; r = row_next(json_skip(r))) {
        char k[16];
        if (!pkt__str(pkt__member(r, "kind"), k, sizeof k) || !s_eq(k, kind)) continue;
        if (!pkt__str(pkt__member(r, "call"), call, cap)) continue;
        return room_private(r);
    }
    return 0;
}
/* Chat: one room, "Chat", on or off. */
static void draw_chat(void) {
    char call[24];
    room_of("chat", call, sizeof call);
    field_bool("chat_on", call[0] && g_on[S_CHAT]);
}
/* Forum: its categories, each renamed, made private or removed from "⋯". */
static void draw_forums(void) {
    l_begin("forums", "");
    const char *a = pkt__member(g_rooms, "rooms");
    if (a) for (const char *r = row_next(a); r; r = row_next(json_skip(r))) {
        char k[16], call[24], name[64];
        if (!pkt__str(pkt__member(r, "kind"), k, sizeof k) || !s_eq(k, "forum")) continue;
        if (!pkt__str(pkt__member(r, "call"), call, sizeof call)) continue;
        name[0] = 0;
        pkt__str(pkt__member(r, "name"), name, sizeof name);
        int priv = room_private(r);
        l_row(call, name[0] ? name : call, priv ? "Members only" : "Everyone", "topic");
        l_menu("Rename", "forums_rename");
        l_menu(priv ? "Open to everyone" : "Members only", priv ? "forums_public" : "forums_private");
        l_menu("Remove", "forums_remove");
        l_row_end();
    }
    l_end();
}
/* The station's moderators: they moderate the forum and the chat. */
static void draw_mods(void) {
    l_begin("mods", "");
    if (g_mods[0]) for (const char *r = row_next(g_mods); r; r = row_next(json_skip(r))) {
        char call[24], st[12];
        if (!pkt__str(pkt__member(r, "call"), call, sizeof call) || s_eq(call, g_base)) continue;
        st[0] = 0;
        pkt__str(pkt__member(r, "state"), st, sizeof st);
        l_row(call, call, s_eq(st, "invited") ? "Invited, not accepted yet" : "Moderator", "shield_person");
        l_menu("Remove", "mods_remove");
        l_row_end();
    }
    l_end();
}
/* ── Photos, Music, Files: torrents (apps/collections, hal_collections) ── */
static void cols_load(void) {
    static const char req[] = "{\"op\":\"list\"}";
    int n = hal_collections(req, sizeof req - 1, g_cols, sizeof g_cols - 1);
    g_cols[n > 0 ? n : 0] = 0;
}
/* The list row of torrent [x6], or 0. */
static const char *col_of(const char *x6) {
    for (const char *r = row_next(g_cols); r; r = row_next(json_skip(r))) {
        char id[24];
        if (pkt__str(pkt__member(r, "id"), id, sizeof id) && s_eq(id, x6)) return r;
    }
    return 0;
}
/* "34 files · Members only", as Torrents says them. */
static void col_sub(const char *r, char *sub, unsigned cap) {
    char c[12] = "";
    unsigned n = num_at(r, "files");
    num(c, n, 1, sizeof c);
    s_cpy(sub, c, cap);
    s_cat(sub, n == 1 ? " file" : " files", cap);
    const char *p = pkt__member(r, "private");
    s_cat(sub, p && *p == 't' ? " · Members only" : " · Everyone", cap);
    const char *j = pkt__member(r, "job");
    if (j && *j == '{') s_cat(sub, " · Preparing", cap);
}
/* ", "-list helpers for the X6s of a space. */
static int in_list(const char *list, const char *w) {
    const char *p = list;
    unsigned n = s_len(w);
    while (*p) {
        while (*p == ',' || *p == ' ') p++;
        unsigned k = 0;
        while (p[k] && p[k] != ',' && p[k] != ' ') k++;
        if (k == n) { unsigned i = 0; while (i < n && p[i] == w[i]) i++; if (i == n) return 1; }
        p += k;
    }
    return 0;
}
static void list_add(char *list, unsigned cap, const char *w) {
    if (in_list(list, w)) return;
    if (list[0]) s_cat(list, ", ", cap);
    s_cat(list, w, cap);
}
static void list_drop(char *list, unsigned cap, const char *w) {
    static char out[480];
    out[0] = 0;
    const char *p = list;
    while (*p) {
        while (*p == ',' || *p == ' ') p++;
        char t[24]; unsigned k = 0;
        while (*p && *p != ',' && *p != ' ') { if (k + 1 < sizeof t) t[k++] = *p; p++; }
        t[k] = 0;
        if (k && !s_eq(t, w)) { if (out[0]) s_cat(out, ", ", sizeof out); s_cat(out, t, sizeof out); }
    }
    s_cpy(list, out, cap);
}
/* Space [i] as one list (a people screen shows one list): "On your page",
 * its torrents; "Your other torrents", the person's own ones not in it. */
static void draw_tors(int i, const char *icon) {
    const char *f = k_tor_field[i];
    s_cpy(g_out, "{\"type\":\"ui.people.set\",\"field\":\"", sizeof g_out);
    s_cat(g_out, f, sizeof g_out);
    s_cat(g_out, "\",\"sections\":[", sizeof g_out);
    int secs = 0;
    char act[24];
    g_rows = 0;
    const char *p = g_tor[i];
    while (*p) {
        while (*p == ',' || *p == ' ') p++;
        char x6[24]; unsigned k = 0;
        while (*p && *p != ',' && *p != ' ') { if (k + 1 < sizeof x6) x6[k++] = *p; p++; }
        x6[k] = 0;
        if (!k) continue;
        if (!g_rows) { s_cat(g_out, "{\"title\":\"On your page\",\"items\":[", sizeof g_out); secs++; }
        const char *r = col_of(x6);
        char name[96] = "", sub[96];
        if (r) { pkt__str(pkt__member(r, "name"), name, sizeof name); col_sub(r, sub, sizeof sub); }
        else s_cpy(sub, "Not on this device", sizeof sub);
        g_chev = r != 0;
        l_row(x6, name[0] ? name : x6, sub, icon);
        if (r) { s_cpy(act, f, sizeof act); s_cat(act, "_open", sizeof act); l_menu("Open in Torrents", act); }
        s_cpy(act, f, sizeof act); s_cat(act, "_drop", sizeof act);
        l_menu("Remove from page", act);
        l_row_end();
    }
    g_chev = 0;
    if (g_rows) s_cat(g_out, "]}", sizeof g_out);
    g_rows = 0;
    for (const char *r = row_next(g_cols); r; r = row_next(json_skip(r))) {
        char role[12], id[24], name[96], sub[96];
        if (!pkt__str(pkt__member(r, "role"), role, sizeof role) || !s_eq(role, "own")) continue;
        if (!pkt__str(pkt__member(r, "id"), id, sizeof id) || !id[0] || in_list(g_tor[i], id)) continue;
        if (!g_rows) {
            if (secs++) s_cat(g_out, ",", sizeof g_out);
            s_cat(g_out, "{\"title\":\"Your other torrents\",\"items\":[", sizeof g_out);
        }
        name[0] = 0;
        pkt__str(pkt__member(r, "name"), name, sizeof name);
        col_sub(r, sub, sizeof sub);
        l_row(id, name[0] ? name : id, sub, "hub");
        s_cpy(act, f, sizeof act); s_cat(act, "_show", sizeof act);
        l_menu("Show on page", act);
        l_row_end();
    }
    if (g_rows) s_cat(g_out, "]}", sizeof g_out);
    s_cat(g_out, "]}", sizeof g_out);
    say(g_out);
}
static void draw_all_tors(void) {
    cols_load();
    draw_tors(0, "photo_library");
    draw_tors(1, "library_music");
    draw_tors(2, "folder");
}
static void draw_station(void) {
    read_host();
    read_rooms();
    draw_chat();
    draw_forums();
    draw_mods();
}

static void draw_all(void) {
    read_host();
    field_bool("visitors", g_serving);
    draw_visitors();
    draw_posts();
    draw_station();
    draw_all_tors();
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

/* ── Writing ──────────────────────────────────────────────────────────── */
static int send_post(const char *fail, char *id, unsigned cap) {
    unsigned n = pkt_end(g_post, sizeof g_post);
    char tmp[16];
    if (!id) { id = tmp; cap = sizeof tmp; }
    id[0] = 0;
    if (!n || hal_xprs_send(g_post, n, id, cap) != 0) { snack(fail); return 0; }
    return 1;
}
/* A post's text for the wire (4.11 "Lines"): an empty line is U+2029, a
 * line break U+2028, and the spaces around either are dropped. */
static void wire_lines(const char *in, char *out, unsigned cap) {
    unsigned o = 0;
    const char *p = in;
    while (*p && o + 4 < cap) {
        if (*p == '\r') { p++; continue; }
        if (*p == '\n') {
            int n = 0;
            while (*p == '\n' || *p == '\r' || *p == ' ' || *p == '\t') { if (*p == '\n') n++; p++; }
            while (o && (out[o - 1] == ' ' || out[o - 1] == '\t')) o--;
            if (!*p) break;
            out[o++] = '\xE2'; out[o++] = '\x80'; out[o++] = n > 1 ? '\xA9' : '\xA8';
            continue;
        }
        out[o++] = *p++;
    }
    out[o] = 0;
}
/* Takes a post off the page (r:<id> remove:blog), and off our list now. */
static int withdraw(const char *id) {
    char ts[24]; ts_now(ts, sizeof ts);
    g_post[0] = 0;
    pkt_put(g_post, sizeof g_post, "t", "blog");
    pkt_put(g_post, sizeof g_post, "f", g_me);
    pkt_put(g_post, sizeof g_post, "ts", ts);
    pkt_put(g_post, sizeof g_post, "r", id);
    pkt_put(g_post, sizeof g_post, "remove", "blog");
    if (!send_post("Could not delete it", 0, 0)) return 0;
    if (!in_ids(g_gone, id)) {
        if (s_len(g_gone) + s_len(id) + 2 > sizeof g_gone) g_gone[0] = 0;
        s_cat(g_gone, id, sizeof g_gone);
        s_cat(g_gone, ",", sizeof g_gone);
    }
    fresh_drop(id);
    fresh_save();
    own_drop(id);
    return 1;
}
/* Hidden from our list (an edit replaced it), with nothing sent. */
static void hide_post(const char *id) {
    if (!id[0] || in_ids(g_gone, id)) return;
    if (s_len(g_gone) + s_len(id) + 2 > sizeof g_gone) g_gone[0] = 0;
    s_cat(g_gone, id, sizeof g_gone);
    s_cat(g_gone, ",", sizeof g_gone);
    fresh_drop(id);
    fresh_save();
    own_drop(id);
}

/* Every version of a post goes when it is deleted: an edit under the same
 * name replaced the older text (18.1), and withdrawing only the newest
 * would let the older one stand again for whoever still holds it. */
static void withdraw_versions(const char *slug, const char *id) {
    static char ids[256];
    ids[0] = 0;
    if (history("blog", 80)) {
        for (const char *r = row_next(g_buf); r; r = row_next(json_skip(r))) {
            char t[48], rem[12], rid[7];
            static char m[6144];
            if (pkt_get(r, "remove", rem, sizeof rem)) continue;
            if (!pkt_get(r, "title", t, sizeof t) || !s_eq(t, slug)) continue;
            if (!wparts_whole(g_buf, r, m, sizeof m, rid) || s_eq(rid, id)) continue;
            /* Only hidden from our list (an edit replaced it) is still on the
             * page for others; already withdrawn is not. */
            if (in_ids(ids, rid) || withdrawn(rid, "blog") || s_len(ids) + 8 > sizeof ids) continue;
            s_cat(ids, rid, sizeof ids);
            s_cat(ids, ",", sizeof ids);
        }
    }
    /* history() refills g_buf, so the ids are gathered first. */
    for (const char *p = ids; *p; ) {
        char one[8];
        unsigned k = 0;
        while (*p && *p != ',' && k + 1 < sizeof one) one[k++] = *p++;
        one[k] = 0;
        if (*p) p++;
        withdraw(one);
    }
}

static void screen_open(const char *name, const char *title) {
    s_cpy(g_out, "{\"type\":\"ui.screen.open\",\"name\":\"", sizeof g_out);
    s_cat(g_out, name, sizeof g_out);
    s_cat(g_out, "\",\"title\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, title);
    s_cat(g_out, "\"}", sizeof g_out);
    say(g_out);
}
/* The panel's back arrow comes to us as nav_back instead of closing it. */
static void nav_back_here(const char *title) {
    s_cpy(g_out, "{\"type\":\"ui.nav\",\"back\":true,\"title\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, title);
    s_cat(g_out, "\"}", sizeof g_out);
    say(g_out);
}
static void to_list(void) {
    g_view = 0;
    draw_posts();
    screen_open("Posts", "Posts");
}
static void open_read(const char *id) {
    static char md[6144];
    char slug[48], ts[24], title[160], w[40], meta[96];
    if (!find_post(id, md, sizeof md, slug, ts)) { snack("That post is not here any more"); return; }
    const char *body = split_title(md, title, sizeof title);
    if (!title[0]) slug_words(slug, title, sizeof title);
    when(ts, w, sizeof w);
    unsigned words = count_words(body);
    s_cpy(meta, w, sizeof meta);
    s_cat(meta, " · ", sizeof meta);
    num(meta, words, 1, sizeof meta);
    s_cat(meta, words == 1 ? " word" : " words", sizeof meta);
    field_text("read_title", title);
    field_text("read_meta", meta);
    field_text("read_body", body);
    s_cpy(g_read_id, id, sizeof g_read_id);
    s_cpy(g_read_slug, slug, sizeof g_read_slug);
    g_view = 1;
    screen_open("Post", "Post");
    nav_back_here("Post");
}

/* The draft, kept as typing pauses: edit id, name, title, text (tabs
 * between; the text last, it holds newlines). One draft, for whichever post
 * was being written. */
static char g_draft[8192];
static void draft_save(void) {
    static char title[200], text[6000];
    fld("post_title", title, sizeof title);
    fld("post_text", text, sizeof text);
    for (char *c = title; *c; c++) if (*c == '\t' || *c == '\n') *c = ' ';
    s_cpy(g_draft, g_edit_id, sizeof g_draft);
    s_cat(g_draft, "\t", sizeof g_draft);
    s_cat(g_draft, g_edit_slug, sizeof g_draft);
    s_cat(g_draft, "\t", sizeof g_draft);
    s_cat(g_draft, title, sizeof g_draft);
    s_cat(g_draft, "\t", sizeof g_draft);
    s_cat(g_draft, text, sizeof g_draft);
    hal_kv_set("draft", 5, g_draft, s_len(g_draft));
}
static void draft_clear(void) {
    g_draft[0] = 0;
    hal_kv_set("draft", 5, g_draft, 0);
}
/* The draft kept for the post [edit_id] ("" a new one); 1 when there is one. */
static int draft_for(const char *edit_id, char *title, unsigned tcap, char *text, unsigned xcap) {
    int n = (int)hal_kv_get("draft", 5, g_draft, sizeof g_draft - 1);
    g_draft[n > 0 ? n : 0] = 0;
    if (!g_draft[0]) return 0;
    char id[16];
    fresh_field(g_draft, 0, id, sizeof id);
    if (!s_eq(id, edit_id)) return 0;
    fresh_field(g_draft, 2, title, tcap);
    const char *p = g_draft;
    for (int k = 0; k < 3 && *p; p++) if (*p == '\t') k++;
    s_cpy(text, p, xcap);
    return title[0] || text[0];
}
static void open_write(const char *title, const char *text, const char *nav) {
    field_text("post_title", title);
    field_text("post_text", text);
    g_view = 2;
    screen_open("Write", nav);
    nav_back_here(nav);
}
static void new_post(void) {
    static char title[200], text[6000];
    g_edit_id[0] = 0;
    g_edit_slug[0] = 0;
    int had = draft_for("", title, sizeof title, text, sizeof text);
    if (!had) { title[0] = 0; text[0] = 0; }
    open_write(title, text, "New post");
}
static void edit_post(void) {
    static char title[200], text[6000], md[6144];
    s_cpy(g_edit_id, g_read_id, sizeof g_edit_id);
    s_cpy(g_edit_slug, g_read_slug, sizeof g_edit_slug);
    if (draft_for(g_edit_id, title, sizeof title, text, sizeof text)) {
        open_write(title, text, "Edit post");
        return;
    }
    char slug[48], ts[24];
    if (!find_post(g_edit_id, md, sizeof md, slug, ts)) { snack("That post is not here any more"); return; }
    const char *body = split_title(md, title, sizeof title);
    if (!title[0]) slug_words(slug, title, sizeof title);
    open_write(title, body, "Edit post");
}
static void post_publish(void) {
    static char title[200], text[6000], md[6400], words[8192];
    fld("post_title", title, sizeof title);
    fld("post_text", text, sizeof text);
    trim(title); trim(text);
    char slug[48];
    slug_of(title, slug, sizeof slug);
    if (!slug[0]) { snack("Give the post a title"); return; }
    if (s_eq(slug, "home")) { snack("That title is taken by your About text"); return; }
    if (!text[0]) { snack("Write the post first"); return; }
    /* The title travels as the first line, so it reads in its own words;
     * the slug names the post, and an edit under the same slug replaces
     * the old text (18.1). */
    s_cpy(md, "# ", sizeof md);
    s_cat(md, title, sizeof md);
    s_cat(md, "\n\n", sizeof md);
    s_cat(md, text, sizeof md);
    wire_lines(md, words, sizeof words);
    char ts[24]; ts_now(ts, sizeof ts);
    g_post[0] = 0;
    pkt_put(g_post, sizeof g_post, "t", "blog");
    pkt_put(g_post, sizeof g_post, "f", g_me);
    pkt_put(g_post, sizeof g_post, "ts", ts);
    pkt_put(g_post, sizeof g_post, "title", slug);
    pkt_put(g_post, sizeof g_post, "m", words);
    char id[16];
    if (!send_post("Could not publish: the post is too long", id, sizeof id)) return;
    int edited = g_edit_id[0] != 0;
    /* The same name replaces whatever was published under it (18.1): an
     * older post of that title leaves the list too. */
    {
        static char old[512];
        old[0] = 0;
        for (const char *p = g_fresh; *p; ) {
            const char *e = p;
            while (*e && *e != '\n') e++;
            char fid[16], ft[160], fs[48];
            fresh_field(p, 0, fid, sizeof fid);
            fresh_field(p, 2, ft, sizeof ft);
            slug_of(ft, fs, sizeof fs);
            if (fid[0] && s_eq(fs, slug) && !s_eq(fid, g_edit_id) && s_len(old) + 8 < sizeof old) {
                s_cat(old, fid, sizeof old);
                s_cat(old, ",", sizeof old);
            }
            p = *e ? e + 1 : e;
        }
        for (const char *p = old; *p; ) {
            char one[16];
            unsigned k = 0;
            while (*p && *p != ',' && k + 1 < sizeof one) one[k++] = *p++;
            one[k] = 0;
            if (*p) p++;
            hide_post(one);
        }
    }
    if (edited) {
        /* Renamed: the old name is taken off the page; the same name is
         * replaced by the new text and only hidden from our list. */
        if (!s_eq(slug, g_edit_slug)) withdraw(g_edit_id);
        else hide_post(g_edit_id);
    }
    if (id[0]) {
        /* Drawn now, newest first, until the archive lists it (the oldest
         * line goes when the list is full). */
        char line[400], first[120];
        excerpt(text, first, sizeof first, 110);
        for (char *c = first; *c; c++) if (*c == '\t') *c = ' ';
        for (char *c = title; *c; c++) if (*c == '\t') *c = ' ';
        s_cpy(line, id, sizeof line); s_cat(line, "\t", sizeof line);
        s_cat(line, ts, sizeof line); s_cat(line, "\t", sizeof line);
        s_cat(line, title, sizeof line); s_cat(line, "\t", sizeof line);
        s_cat(line, first, sizeof line); s_cat(line, "\n", sizeof line);
        while (g_fresh[0] && s_len(g_fresh) + s_len(line) + 1 > sizeof g_fresh) {
            char *e = g_fresh + s_len(g_fresh) - 1;
            *e = 0;
            while (e > g_fresh && e[-1] != '\n') *--e = 0;
        }
        static char was[sizeof g_fresh];
        s_cpy(was, g_fresh, sizeof was);
        s_cpy(g_fresh, line, sizeof g_fresh);
        s_cat(g_fresh, was, sizeof g_fresh);
        fresh_save();
        s_cpy(g_last_id, id, sizeof g_last_id);
        s_cpy(g_last_slug, slug, sizeof g_last_slug);
        s_cpy(g_last_ts, ts, sizeof g_last_ts);
        s_cpy(g_last_m, md, sizeof g_last_m);
        own_keep(id, slug, ts, md);
    }
    draft_clear();
    g_edit_id[0] = 0;
    g_edit_slug[0] = 0;
    field_text("post_title", "");
    field_text("post_text", "");
    draw_posts();
    if (id[0]) open_read(id); else to_list();
    snack(edited ? "Post updated" : "Published on your page");
}

/* Our own post is listed once the archive has filed it: core.archive is
 * listened to only from publishing until that copy is filed (a
 * subscription is a cost the whole phone pays while it is held). */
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

/* ── Rooms and files ──────────────────────────────────────────────────── */
static void room_create(const char *kind, const char *name) {
    s_cpy(g_out, "{\"type\":\"station.room\",\"action\":\"create\",\"kind\":\"", sizeof g_out);
    s_cat(g_out, kind, sizeof g_out);
    s_cat(g_out, "\",\"name\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, name);
    s_cat(g_out, "\",\"visibility\":\"public\"}", sizeof g_out);
    say(g_out);
}
static void forum_add(void) {
    char name[64];
    fld("forum_name", name, sizeof name);
    trim(name);
    if (!name[0]) { snack("Type the category's name first"); return; }
    room_create("forum", name);
    field_text("forum_name", "");
    snack("Category added");
}
static void moderator(const char *action, const char *who) {
    s_cpy(g_out, "{\"type\":\"station.manage\",\"action\":\"", sizeof g_out);
    s_cat(g_out, action, sizeof g_out);
    s_cat(g_out, "\",\"member\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, who);
    s_cat(g_out, "\"}", sizeof g_out);
    say(g_out);
}
static void mod_add(void) {
    char c[24];
    fld("mod_call", c, sizeof c);
    trim(c);
    for (unsigned i = 0; c[i]; i++) c[i] = upper(c[i]);
    if (!callsign_ok(c)) { snack("Type a callsign, like X1ABCD"); return; }
    if (s_eq(c, g_base)) { snack("You moderate already"); return; }
    moderator("appoint", c);
    field_text("mod_call", "");
    snack("Invited. They become a moderator when they accept");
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
/* Add folder in space [i]: the host's picker (fs.pick, real paths on
 * Android too), then the folder becomes a torrent (op create). */
static void tor_pick(int i) {
    g_pick_space = i;
    say("{\"type\":\"fs.pick\",\"mode\":\"folder\",\"title\":\"Choose a folder\"}");
}
static void tor_picked(void) {
    char path[1024], name[96];
    int i = g_pick_space;
    g_pick_space = -1;
    if (i < 0 || !pkt__str(pkt__member(g_msg, "path"), path, sizeof path) || !path[0]) return;
    /* "dir" is a JSON true or false. */
    const char *dir = pkt__member(g_msg, "dir");
    if (!dir || *pkt__ws(dir) != 't') { snack("Choose a folder"); return; }
    if (wpath_whole_storage(path)) { snack("Choose a folder, not the whole storage"); return; }
    name[0] = 0;
    pkt__str(pkt__member(g_msg, "name"), name, sizeof name);
    if (!name[0]) {
        unsigned n = s_len(path), a = n;
        while (a && path[a - 1] != '/') a--;
        s_cpy(name, path + a, sizeof name);
    }
    static unsigned seq;
    s_cpy(g_make_tag, "h", sizeof g_make_tag);
    num(g_make_tag, ++seq, 1, sizeof g_make_tag);
    s_cpy(g_out, "{\"op\":\"create\",\"req\":\"", sizeof g_out);
    s_cat(g_out, g_make_tag, sizeof g_out);
    s_cat(g_out, "\",\"name\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, name);
    s_cat(g_out, "\",\"folder\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, path);
    s_cat(g_out, "\"}", sizeof g_out);
    if (hal_collections(g_out, s_len(g_out), 0, 0) != 0) { snack("Could not share the folder"); return; }
    g_make_space = i;
    snack("Sharing the folder");
}
/* The torrent was made: on the page at once, in its space. */
static void tor_made(void) {
    static char res[512];
    char req[64] = "{\"op\":\"result\",\"req\":\"";
    s_cat(req, g_make_tag, sizeof req);
    s_cat(req, "\"}", sizeof req);
    int n = hal_collections(req, s_len(req), res, sizeof res - 1);
    int i = g_make_space;
    g_make_space = -1;
    g_make_tag[0] = 0;
    if (n <= 0 || i < 0) return;
    res[n] = 0;
    char id[24] = "", err[160] = "";
    if (pkt__str(pkt__member(res, "error"), err, sizeof err) && err[0]) { snack(err); return; }
    if (!pkt__str(pkt__member(res, "id"), id, sizeof id) || !id[0]) return;
    list_add(g_tor[i], sizeof g_tor[0], id);
    g_on[S_FILES] = 1;
    field_bool(k_field[S_FILES], 1);
    if (save_page()) snack("On your page");
}
static void tor_open(const char *x6) {
    s_cpy(g_out, "{\"type\":\"wapp.open\",\"wapp\":\"collections\",\"view\":\"", sizeof g_out);
    jesc(g_out, sizeof g_out, x6);
    s_cat(g_out, "\"}", sizeof g_out);
    say(g_out);
}
/* photos_add, photos_tap, photos_open, photos_drop, photos_show, ...: 1 when taken. */
static int tor_command(const char *cmd) {
    for (int i = 0; i < NTOR; i++) {
        const char *f = k_tor_field[i];
        unsigned n = s_len(f);
        if (!s_starts(cmd, f) || cmd[n] != '_') continue;
        const char *act = cmd + n + 1;
        char idf[24], x6[24];
        if (s_eq(act, "add")) { tor_pick(i); return 1; }
        s_cpy(idf, f, sizeof idf);
        s_cat(idf, "_id", sizeof idf);
        fld(idf, x6, sizeof x6);
        if (!x6[0]) return 1;
        /* A tap on a row on the page opens it; on one of the others, it
         * puts it on the page. */
        if (s_eq(act, "tap") && !in_list(g_tor[i], x6)) act = "show";
        if (s_eq(act, "tap") || s_eq(act, "open")) {
            cols_load();
            if (col_of(x6)) tor_open(x6); else snack("This torrent is not on this device");
        } else if (s_eq(act, "drop")) {
            list_drop(g_tor[i], sizeof g_tor[0], x6);
            if (save_page()) snack("Removed from your page. The torrent and its files stay");
            draw_all_tors();
        } else if (s_eq(act, "show")) {
            list_add(g_tor[i], sizeof g_tor[0], x6);
            g_on[S_FILES] = 1;
            field_bool(k_field[S_FILES], 1);
            if (save_page()) snack("On your page");
            draw_all_tors();
        }
        return 1;
    }
    return 0;
}
/* A row button of a rooms list: chats_rename, forums_private, shares_remove … */
static int room_button(const char *cmd) {
    static const char *const lists[2] = { "forums", "mods" };
    for (int l = 0; l < 2; l++) {
        unsigned n = s_len(lists[l]);
        if (!s_starts(cmd, lists[l]) || cmd[n] != '_') continue;
        const char *act = cmd + n + 1;
        if (l == 1) {
            char who[24];
            fld("mods_id", who, sizeof who);
            if (who[0] && s_eq(act, "remove")) { moderator("dismiss", who); snack("No longer a moderator"); }
            return 1;
        }
        char idf[24], room[24], name[64], id[48], body[200];
        s_cpy(idf, lists[l], sizeof idf); s_cat(idf, "_id", sizeof idf);
        fld(idf, room, sizeof room);
        if (!room[0]) return 1;
        room_name_of(room, name, sizeof name);
        if (s_eq(act, "rename")) {
            s_cpy(id, "rename:", sizeof id); s_cat(id, room, sizeof id);
            ask(id, "Rename", "The new name", "Rename", name);
        } else if (s_eq(act, "public") || s_eq(act, "private")) {
            room_manage(room, act);
            snack(s_eq(act, "public") ? "Public: shown on your page" : "Private: members only");
        } else if (s_eq(act, "remove")) {
            s_cpy(id, "remove:", sizeof id); s_cat(id, room, sizeof id);
            s_cpy(body, "The category ", sizeof body);
            s_cat(body, name, sizeof body);
            s_cat(body, " and its topics leave your page.", sizeof body);
            ask(id, "Remove the category?", body, "Remove", 0);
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

static void on_command(const char *cmd) {
    char id[48];
    /* The blog: the list (Posts), a post (Post), writing (Write). */
    if (s_eq(cmd, "post_new")) { new_post(); return; }
    if (s_eq(cmd, "posts_tap")) {
        fld("posts_id", id, sizeof id);
        if (id[0]) open_read(id);
        return;
    }
    if (s_eq(cmd, "read_edit")) { edit_post(); return; }
    if (s_eq(cmd, "read_delete")) {
        await_filed();
        if (withdraw(g_read_id)) {
            withdraw_versions(g_read_slug, g_read_id);
            snack("Post deleted");
        }
        to_list();
        return;
    }
    if (s_eq(cmd, "post_publish")) { await_filed(); post_publish(); return; }
    if (s_eq(cmd, "draft_save")) { if (g_view == 2) draft_save(); return; }
    if (s_eq(cmd, "write_discard")) {
        draft_clear();
        field_text("post_title", "");
        field_text("post_text", "");
        if (g_edit_id[0]) open_read(g_edit_id); else to_list();
        return;
    }
    if (s_eq(cmd, "nav_back")) {
        if (g_view == 2) {
            draft_save();
            if (g_edit_id[0]) { open_read(g_edit_id); return; }
        }
        to_list();
        return;
    }
    if (s_eq(cmd, "chat_on_apply")) {
        int on = fld_bool("chat_on", 0);
        char call[24];
        room_of("chat", call, sizeof call);
        if (on && !call[0]) room_create("chat", "Chat");
        g_on[S_CHAT] = on;
        field_bool(k_field[S_CHAT], on);
        if (save_page()) snack(on ? "Chat is on your page" : "Chat is off your page");
        return;
    }
    if (s_eq(cmd, "forum_create")) { forum_add(); return; }
    if (s_eq(cmd, "mod_add")) { mod_add(); return; }
    if (tor_command(cmd)) return;
    if (room_button(cmd)) return;
    if (s_eq(cmd, "prompt")) { on_prompt(); return; }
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
    int k1 = (int)hal_kv_get("fresh", 5, g_fresh, sizeof g_fresh - 1);
    g_fresh[k1 > 0 ? k1 : 0] = 0;
    int k2 = (int)hal_kv_get("gone", 4, g_gone, sizeof g_gone - 1);
    g_gone[k2 > 0 ? k2 : 0] = 0;
    load_published();
    follows_load();
    if (g_on[S_FOLLOWING] && !follows_known()) ask_follows();
    /* A screen only: a headless engine never draws (performance.md 8.34). */
    g_fill_pending = hal_ui_attached();
    if (g_fill_pending) {
        static const char k_station[] = "core.station";
        static const char k_cols[] = "core.collections";
        hal_event_subscribe(k_visits, sizeof k_visits - 1);
        hal_event_subscribe(k_station, sizeof k_station - 1);
        hal_event_subscribe(k_cols, sizeof k_cols - 1);
    }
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
        char v[48] = "";
        if (pkt__str(pkt__member(g_msg, "type"), v, sizeof v) && s_eq(v, "widget.response")) {
            /* A different follow list: the page shows the new one. */
            if (follows_got(g_msg) && g_on[S_FOLLOWING]) save_page();
            continue;
        }
        if (s_eq(v, "fs.picked")) { tor_picked(); continue; }
        if (pkt__str(pkt__member(g_msg, "command"), v, sizeof v)) on_command(v);
    }
    int visited = 0, rooms = 0, filed = 0, cols = 0, made = 0;
    for (int guard = 0; guard < 32 && hal_event_available() != 0; guard++) {
        static char topic[48], data[256];
        for (unsigned i = 0; i < sizeof topic; i++) topic[i] = 0;
        if (hal_event_recv(topic, sizeof topic - 1, data, sizeof data - 1) == 0) break;
        if (s_eq(topic, k_visits)) visited = 1;
        if (s_eq(topic, "core.station")) rooms = 1;
        if (s_eq(topic, k_filed)) filed = 1;
        if (s_eq(topic, "core.collections")) {
            char tag[16];
            cols = 1;
            if (g_make_tag[0] && pkt__str(pkt__member(data, "ready"), tag, sizeof tag) && s_eq(tag, g_make_tag)) made = 1;
        }
    }
    if (visited) draw_visitors();
    if (rooms) draw_station();
    if (made) tor_made();
    if (cols || made) draw_all_tors();
    if (filed && g_await_filed) { filed_done(); draw_posts(); }
}
