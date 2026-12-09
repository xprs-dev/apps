/*
 * tools.xprs.collections -- folders of files that change over time
 * (docs/plan-collections.md, plan-collections-impl.md §4.2).
 *
 * What a collection IS lives in the core (hal_collections): the sealed zx
 * archive, its versions and signatures, serving it, following and keeping
 * it. This wapp is the screens:
 *
 *   Collections  own (made here), kept and followed, one list
 *   Collection   one folder level at a time, a search, follow settings
 *   File         what the collection says about a file, its companions
 *                (subtitles, a cover), and Open
 *   Follow       an id and the station that holds it
 *   New, Folder  a collection from a folder (only where the host says it
 *                can: caps.write)
 *
 * Layers: a wapp (screens only). It learns of everything by event:
 * `core.collections` ({"list":n} the list changed, {"ready":R} an answer
 * to request R) and `core.media` (a followed file's bytes moved). No clock.
 */

#include "../hal/xprs_wasm_hal.h"
#include "../sdk/wapp_ai.h"

/* ── Strings (no libc) ────────────────────────────────────────────────── */
static unsigned b_len(const char *s) { unsigned n = 0; while (s[n]) n++; return n; }
static int b_eq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static void b_cpy(char *d, const char *s, unsigned cap)
{
    unsigned i = 0;
    if (!cap) return;
    for (; s[i] && i + 1 < cap; i++) d[i] = s[i];
    d[i] = 0;
}
static void b_cat(char *d, const char *s, unsigned cap)
{
    unsigned n = b_len(d);
    if (n < cap) b_cpy(d + n, s, cap - n);
}
static int b_starts(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return 1; }

/* Append [s] to [d] as the inside of a JSON string. */
static void b_jesc(char *d, const char *s, unsigned cap)
{
    unsigned o = b_len(d);
    for (; *s && o + 7 < cap; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') { d[o++] = '\\'; d[o++] = (char)c; }
        else if (c == '\n') { d[o++] = '\\'; d[o++] = 'n'; }
        else if (c < 0x20) { /* dropped */ }
        else d[o++] = (char)c;
    }
    d[o] = 0;
}

static void b_num(char *d, unsigned v, unsigned cap)
{
    char t[12]; unsigned n = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < sizeof t);
    char r[12]; unsigned i = 0;
    while (n) r[i++] = t[--n];
    r[i] = 0;
    b_cat(d, r, cap);
}

static unsigned b_atoi(const char *s)
{
    unsigned v = 0;
    while (*s >= '0' && *s <= '9') v = v * 10 + (unsigned)(*s++ - '0');
    return v;
}

/* A size people read: 12 B, 3.4 kB, 56 MB, 1.2 GB. */
static void b_size(char *d, unsigned long long v, unsigned cap)
{
    static const char *u[] = {"B", "kB", "MB", "GB", "TB"};
    unsigned i = 0;
    unsigned long long tenths = v * 10;
    while (tenths >= 10000 && i < 4) { tenths /= 1000; i++; }
    b_num(d, (unsigned)(tenths / 10), cap);
    if (i && tenths < 1000) {
        char f[3] = {'.', (char)('0' + tenths % 10), 0};
        b_cat(d, f, cap);
    }
    b_cat(d, " ", cap);
    b_cat(d, u[i], cap);
}


/* What a file is by its name: the icon, the tile's colour and a word for
 * it, as a file manager shows kinds of file. */
struct kind { const char *icon, *tint, *label; };
static struct kind kind_of(const char *name)
{
    const char *dot = 0;
    for (const char *c = name; *c; c++) if (*c == '.') dot = c;
    char e[8] = "";
    unsigned i = 0;
    if (dot)
        for (const char *c = dot + 1; *c && i + 1 < sizeof e; c++) e[i++] = (char)((*c >= 'A' && *c <= 'Z') ? *c + 32 : *c);
    e[i] = 0;
    static const struct { const char *ext, *icon, *tint, *label; } k[] = {
        {"mp4", "movie", "red", "Video"}, {"webm", "movie", "red", "Video"}, {"mkv", "movie", "red", "Video"},
        {"mov", "movie", "red", "Video"}, {"avi", "movie", "red", "Video"}, {"m4v", "movie", "red", "Video"},
        {"jpg", "image", "purple", "Picture"}, {"jpeg", "image", "purple", "Picture"}, {"png", "image", "purple", "Picture"},
        {"webp", "image", "purple", "Picture"}, {"gif", "image", "purple", "Picture"}, {"avif", "image", "purple", "Picture"},
        {"mp3", "music_note", "orange", "Audio"}, {"flac", "music_note", "orange", "Audio"}, {"ogg", "music_note", "orange", "Audio"},
        {"opus", "music_note", "orange", "Audio"}, {"wav", "music_note", "orange", "Audio"}, {"m4a", "music_note", "orange", "Audio"},
        {"srt", "description", "teal", "Subtitles"}, {"vtt", "description", "teal", "Subtitles"}, {"ass", "description", "teal", "Subtitles"},
        {"pdf", "description", "pink", "PDF"}, {"epub", "description", "pink", "Book"},
        {"txt", "description", "blue", "Text"}, {"md", "description", "blue", "Text"}, {"nfo", "description", "blue", "Text"},
        {"zip", "insert_drive_file", "grey", "Archive"}, {"zx", "insert_drive_file", "grey", "Archive"},
        {"gz", "insert_drive_file", "grey", "Archive"}, {"7z", "insert_drive_file", "grey", "Archive"},
        {0, 0, 0, 0}};
    for (int j = 0; k[j].ext; j++)
        if (b_eq(e, k[j].ext)) return (struct kind){k[j].icon, k[j].tint, k[j].label};
    return (struct kind){"insert_drive_file", "grey", "File"};
}

/* ── JSON in ──────────────────────────────────────────────────────────── */

/* Where the object or array starting at [p] ends (just past it). */
static const char *j_end(const char *p)
{
    int depth = 0;
    for (; *p; p++) {
        if (*p == '"') { for (p++; *p && *p != '"'; p++) if (*p == '\\' && p[1]) p++; continue; }
        if (*p == '[' || *p == '{') depth++;
        else if (*p == ']' || *p == '}') { if (--depth == 0) return p + 1; }
    }
    return p;
}

/* [key] of the one object at [obj], as a string (numbers and true/false as
 * written). Bounded by the object, so a key it lacks is never read from the
 * next one. 1 when found. */
static int o_get(const char *obj, const char *key, char *out, unsigned cap)
{
    out[0] = 0;
    if (!obj || *obj != '{') return 0;
    const char *e = j_end(obj);
    const char *v = wapp_ai__get(obj, e, key);
    if (!v) return 0;
    if (*v == '"') return wapp_ai__str(v, e, out, cap);
    unsigned o = 0;
    while (v < e && *v != ',' && *v != '}' && *v != ']' && o + 1 < cap) out[o++] = *v++;
    out[o] = 0;
    return 1;
}

/* A key of a page message, or of its "fields" (where the host puts what
 * was typed on the screen). */
static int m_get(const char *msg, const char *key, char *out, unsigned cap)
{
    if (o_get(msg, key, out, cap)) return 1;
    const char *f = wapp_ai__get(msg, msg + b_len(msg), "fields");
    return f && *f == '{' && o_get(f, key, out, cap);
}

/* The elements of an array: [p] at each element in turn, 0 at the end. */
static const char *a_first(const char *arr)
{
    if (!arr || *arr != '[') return 0;
    arr++;
    while (*arr == ' ' || *arr == '\n') arr++;
    return *arr == ']' ? 0 : arr;
}
static const char *a_next(const char *p)
{
    const char *e = (*p == '{' || *p == '[') ? j_end(p) : p;
    while (*e && *e != ',' && *e != ']') e++;
    if (*e != ',') return 0;
    e++;
    while (*e == ' ' || *e == '\n') e++;
    return e;
}
static const char *o_arr(const char *obj, const char *key)
{
    if (!obj || *obj != '{') return 0;
    const char *v = wapp_ai__get(obj, j_end(obj), key);
    return v && *v == '[' ? v : 0;
}

/* ── State ────────────────────────────────────────────────────────────── */
static char g_io[65536];         /* outgoing messages (a folder of 200 rows is ~20 KB) */
static char g_msg[16384];        /* one message from the page */
static char g_ev[1024];          /* one event's data */
static char g_topic[48];
static char g_list[32768];       /* hal_collections list */
static char g_res[65536];        /* the last browse or search answer */
static char g_subs[16384];       /* what waits in an own collection */
static char g_file[8192];        /* the last describe answer */

enum { SC_LIST, SC_COLL, SC_FILE, SC_FOLLOW, SC_SEARCH, SC_MODS, SC_PEOPLE };
static int g_screen = SC_LIST;
static int g_write;              /* caps.write: this host makes collections */

static char g_id[80], g_role[12], g_holder[16], g_name[96], g_prefix[512];
static char g_fpath[512], g_fref[96];
static char g_dir[1024];         /* the folder a new collection is made from */
enum { PICK_NONE, PICK_NEW, PICK_ADD, PICK_SEND };
static int g_pick;               /* what the host's picker was opened for */
static unsigned g_seq;
static char g_wait_browse[16], g_wait_desc[16], g_wait_create[16], g_wait_add[16], g_wait_open[16];
/* The name of the collection asked for and not made yet (its row shows). */
static char g_making[96];
static char g_wait_accept[16], g_wait_appoint[16], g_wait_invite[16];
static int g_private;              /* the open collection is private (plan-collections 2e) */
static int g_moderating;          /* this profile moderates the open collection */
static int g_asked;               /* its X6 asked this profile to moderate it */
static char g_send_ref[96], g_send_name[160], g_send_size[24]; /* a file being sent */
static char g_fetching[96];      /* a followed file being fetched to open */

static void say(const char *json) { hal_msg_send(json, b_len(json)); }

/* Whether [w] appears in [s]. */
static int has_word(const char *s, const char *w)
{
    unsigned n = b_len(w);
    for (; *s; s = s + 1) if (b_starts(s, w)) return 1;
    (void)n;
    return 0;
}

/* [s] in capitals, in place. */
static void upper(char *s)
{
    for (; *s; s = s + 1) if (*s >= 'a' && *s <= 'z') *s = (char)(*s - 32);
}

static void snack(const char *text)
{
    char m[320] = "{\"type\":\"ui.snack\",\"text\":\"";
    b_jesc(m, text, sizeof m);
    b_cat(m, "\"}", sizeof m);
    say(m);
}

static void field_str(const char *field, const char *value)
{
    b_cpy(g_io, "{\"type\":\"ui.field.set\",\"field\":\"", sizeof g_io);
    b_cat(g_io, field, sizeof g_io);
    b_cat(g_io, "\",\"value\":\"", sizeof g_io);
    b_jesc(g_io, value, sizeof g_io);
    b_cat(g_io, "\"}", sizeof g_io);
    say(g_io);
}

static void hidden(const char *action, int v)
{
    char m[160] = "{\"type\":\"ui.field.set\",\"field\":\"";
    b_cat(m, action, sizeof m);
    b_cat(m, v ? "__hidden\",\"value\":true}" : "__hidden\",\"value\":false}", sizeof m);
    say(m);
}

static void open_screen(const char *name, const char *title)
{
    b_cpy(g_io, "{\"type\":\"ui.screen.open\",\"name\":\"", sizeof g_io);
    b_cat(g_io, name, sizeof g_io);
    b_cat(g_io, "\",\"title\":\"", sizeof g_io);
    b_jesc(g_io, title, sizeof g_io);
    b_cat(g_io, "\"}", sizeof g_io);
    say(g_io);
}

/* The panel's one arrow: with back on, the host hands it to us (nav_back)
 * and we go up a level, or out at the top. */
static void nav(const char *title)
{
    b_cpy(g_io, "{\"type\":\"ui.nav\",\"back\":true,\"title\":\"", sizeof g_io);
    b_jesc(g_io, title, sizeof g_io);
    b_cat(g_io, "\"}", sizeof g_io);
    say(g_io);
}

/* "About" rows: a screen with a list shows the list alone, its sections
 * as tabs, so what is known about a thing is one more section of it. */
static char g_about[4096];
static unsigned g_about_n;
static char g_about_txt[2048];
static void about_begin(void) { g_about[0] = 0; g_about_n = 0; g_about_txt[0] = 0; }
static void about(const char *label, const char *value)
{
    if (!value[0]) return;
    if (g_about_txt[0]) b_cat(g_about_txt, "\n", sizeof g_about_txt);
    b_cat(g_about_txt, label, sizeof g_about_txt);
    b_cat(g_about_txt, ": ", sizeof g_about_txt);
    b_cat(g_about_txt, value, sizeof g_about_txt);
    if (g_about_n++) b_cat(g_about, ",", sizeof g_about);
    b_cat(g_about, "{\"icon\":\"info\",\"id\":\"i:", sizeof g_about);
    b_num(g_about, g_about_n, sizeof g_about);
    b_cat(g_about, "\",\"title\":\"", sizeof g_about);
    b_jesc(g_about, value, sizeof g_about);
    b_cat(g_about, "\",\"subtitle\":\"", sizeof g_about);
    b_jesc(g_about, label, sizeof g_about);
    b_cat(g_about, "\"}", sizeof g_about);
}
/* ── The core ─────────────────────────────────────────────────────────── */

/* A request answered later: [tag] gets a new request tag, the request goes
 * with it, and the answer comes as {"ready":tag} on core.collections. */
static void ask(char *tag, const char *op, const char *k1, const char *v1,
                const char *k2, const char *v2, const char *k3, const char *v3)
{
    b_cpy(tag, "r", 16);
    b_num(tag, ++g_seq, 16);
    char req[1600] = "{\"op\":\"";
    b_cat(req, op, sizeof req);
    b_cat(req, "\",\"req\":\"", sizeof req);
    b_cat(req, tag, sizeof req);
    const char *k[3] = {k1, k2, k3}, *v[3] = {v1, v2, v3};
    for (int i = 0; i < 3; i++) {
        if (!k[i]) continue;
        b_cat(req, "\",\"", sizeof req);
        b_cat(req, k[i], sizeof req);
        b_cat(req, "\":\"", sizeof req);
        b_jesc(req, v[i], sizeof req);
    }
    b_cat(req, "\"}", sizeof req);
    if (hal_collections(req, b_len(req), 0, 0) != 0) { tag[0] = 0; snack("Could not ask"); }
}

/* A queued request about the open collection: op and maybe one more key. */
static int act2(const char *op, const char *k, const char *v, const char *k2, const char *v2);
static int act(const char *op, const char *k, const char *v) { return act2(op, k, v, 0, 0); }
static int act2(const char *op, const char *k, const char *v, const char *k2, const char *v2)
{
    char req[600] = "{\"op\":\"";
    b_cat(req, op, sizeof req);
    b_cat(req, "\",\"id\":\"", sizeof req);
    b_jesc(req, g_id, sizeof req);
    b_cat(req, "\",\"holder\":\"", sizeof req);
    b_jesc(req, g_holder, sizeof req);
    b_cat(req, "\",\"prefix\":\"\",\"name\":\"", sizeof req);
    b_jesc(req, g_name, sizeof req);
    b_cat(req, "\"", sizeof req);
    if (k) {
        b_cat(req, ",\"", sizeof req);
        b_cat(req, k, sizeof req);
        b_cat(req, "\":\"", sizeof req);
        b_jesc(req, v, sizeof req);
        b_cat(req, "\"", sizeof req);
    }
    if (k2) {
        b_cat(req, ",\"", sizeof req);
        b_cat(req, k2, sizeof req);
        b_cat(req, "\":\"", sizeof req);
        b_jesc(req, v2, sizeof req);
        b_cat(req, "\"", sizeof req);
    }
    b_cat(req, "}", sizeof req);
    return hal_collections(req, b_len(req), 0, 0);
}

/* The answer to [tag] into [buf]; 1 when there is one. */
static int take(const char *tag, char *buf, unsigned cap)
{
    char req[64] = "{\"op\":\"result\",\"req\":\"";
    b_cat(req, tag, sizeof req);
    b_cat(req, "\"}", sizeof req);
    int n = hal_collections(req, b_len(req), buf, cap - 1);
    if (n <= 0) { buf[0] = 0; return 0; }
    buf[n] = 0;
    return 1;
}

static int failed(const char *buf)
{
    char e[240];
    if (!o_get(buf, "error", e, sizeof e)) return 0;
    snack(e);
    return 1;
}

static void load_list(void)
{
    static const char req[] = "{\"op\":\"list\"}";
    int n = hal_collections(req, sizeof req - 1, g_list, sizeof g_list - 1);
    if (n < 0) n = 0;
    g_list[n] = 0;
    char caps[64];
    static const char creq[] = "{\"op\":\"caps\"}";
    int c = hal_collections(creq, sizeof creq - 1, caps, sizeof caps - 1);
    caps[c > 0 ? c : 0] = 0;
    g_write = b_starts(caps, "{\"write\":true");
}

/* The row of collection [i] in the list, or 0. */
static const char *row_at(unsigned i)
{
    const char *p = a_first(g_list);
    for (unsigned k = 0; p && k < i; k++) p = a_next(p);
    return p;
}

/* ── Collections ──────────────────────────────────────────────────────── */
/* The work on a collection row [p] (making it, adding to it): its
 * subtitle into [sub], its progress as "0.35" into [bar] ("-1" while how
 * much there is is not known yet: a moving bar); 0 when none. */
static int job_of(const char *p, char *sub, unsigned sn, char *bar, unsigned bn)
{
    /* Within this row only: the rows after it in the list have jobs too. */
    const char *j = wapp_ai__get(p, j_end(p), "job");
    if (!j || *j != '{') return 0;
    char state[16] = "", phase[16] = "", kind[12] = "", done[16] = "", files[16] = "", pct[8] = "0",
         bytes[24] = "";
    char waits[12] = "";
    o_get(j, "state", state, sizeof state);
    o_get(j, "waits", waits, sizeof waits);
    if (b_eq(state, "queued") && b_eq(waits, "charger")) {
        /* Read its share on battery: goes on when the phone is plugged in. */
        o_get(j, "percent", pct, sizeof pct);
        b_cpy(sub, "Waits for the charger  \u00b7  ", sn);
        b_cat(sub, pct, sn);
        b_cat(sub, "% done", sn);
        unsigned w = b_atoi(pct);
        b_cpy(bar, "0.", bn);
        if (w < 10) b_cat(bar, "0", bn);
        b_num(bar, w > 99 ? 99 : w, bn);
        return 1;
    }
    if (b_eq(state, "queued")) {
        b_cpy(sub, "Waits for the collection before it", sn);
        b_cpy(bar, "0", bn);
        return 1;
    }
    if (!b_eq(state, "running")) return 0;
    o_get(j, "phase", phase, sizeof phase);
    o_get(j, "kind", kind, sizeof kind);
    o_get(j, "done", done, sizeof done);
    o_get(j, "files", files, sizeof files);
    o_get(j, "percent", pct, sizeof pct);
    if (b_eq(phase, "looking") || !phase[0]) {
        /* How much there is is not known yet: what was found so far. */
        o_get(j, "bytes", bytes, sizeof bytes);
        unsigned long long b = 0;
        for (const char *q = bytes; *q >= '0' && *q <= '9'; q++) b = b * 10 + (unsigned)(*q - '0');
        b_cpy(sub, "Looking at the folder  \u00b7  ", sn);
        b_cat(sub, files[0] ? files : "0", sn);
        b_cat(sub, " files", sn);
        if (b) {
            b_cat(sub, ", ", sn);
            b_size(sub, b, sn);
        }
        b_cpy(bar, "-1", bn);
        return 1;
    }
    /* Short enough for a phone in portrait: the percentage must show. */
    b_cpy(sub, pct, sn);
    b_cat(sub, "%  \u00b7  ", sn);
    b_cat(sub, done, sn);
    b_cat(sub, " of ", sn);
    b_cat(sub, files, sn);
    b_cat(sub, b_eq(kind, "create") ? " files read" : " added", sn);
    unsigned v = b_atoi(pct);
    b_cpy(bar, v >= 100 ? "1" : "0.", bn);
    if (v < 100) {
        if (v < 10) b_cat(bar, "0", bn);
        b_num(bar, v, bn);
    }
    return 1;
}

static void draw_list(void)
{
    if (!hal_ui_attached()) return;
    /* Every host makes collections: the host's own picker reaches the
     * folders a phone can share too (it asks for the access it needs). */
    hidden("new_coll", 0);
    static const char *roles[] = {"own", "kept", "followed"};
    static const char *titles[] = {"Made here", "Kept here", "Followed"};
    b_cpy(g_io, "{\"type\":\"ui.people.set\",\"field\":\"colls\",\"sections\":[", sizeof g_io);
    int sec = 0;
    for (int r = 0; r < 3; r++) {
        int any = 0;
        unsigned i = 0;
        if (r == 0 && g_wait_create[0]) {
            /* Asked to make one, not made yet: on the list at once, so
             * nobody thinks nothing happened. */
            b_cat(g_io, "{\"title\":\"Made here\",\"items\":[{\"icon\":\"folder\",\"tint\":\"blue\","
                        "\"id\":\"making\",\"title\":\"", sizeof g_io);
            b_jesc(g_io, g_making, sizeof g_io);
            b_cat(g_io, "\",\"subtitle\":\"Getting ready\",\"progress\":-1}", sizeof g_io);
            sec++;
            any = 1;
        }
        for (const char *p = a_first(g_list); p; p = a_next(p), i++) {
            char role[12], name[96], id[80], holder[16], v[12], files[12], news[12], priv[8] = "";
            o_get(p, "role", role, sizeof role);
            o_get(p, "private", priv, sizeof priv);
            if (!b_eq(role, roles[r])) continue;
            o_get(p, "name", name, sizeof name);
            o_get(p, "id", id, sizeof id);
            o_get(p, "holder", holder, sizeof holder);
            o_get(p, "version", v, sizeof v);
            o_get(p, "files", files, sizeof files);
            o_get(p, "news", news, sizeof news);
            if (!any) {
                if (sec++) b_cat(g_io, ",", sizeof g_io);
                b_cat(g_io, "{\"title\":\"", sizeof g_io);
                b_cat(g_io, titles[r], sizeof g_io);
                b_cat(g_io, "\",\"items\":[", sizeof g_io);
            } else {
                b_cat(g_io, ",", sizeof g_io);
            }
            any = 1;
            b_cat(g_io, r == 0 ? "{\"icon\":\"folder\",\"tint\":\"blue\",\"chevron\":true,\"id\":\""
                      : r == 1 ? "{\"icon\":\"folder\",\"tint\":\"green\",\"chevron\":true,\"id\":\""
                               : "{\"icon\":\"folder\",\"tint\":\"purple\",\"chevron\":true,\"id\":\"", sizeof g_io);
            b_num(g_io, i, sizeof g_io);
            b_cat(g_io, "\",\"title\":\"", sizeof g_io);
            if (name[0]) b_jesc(g_io, name, sizeof g_io);
            else if (holder[0]) { b_cat(g_io, "A collection from ", sizeof g_io); b_jesc(g_io, holder, sizeof g_io); }
            else b_cat(g_io, "A collection being made", sizeof g_io);
            b_cat(g_io, "\",\"subtitle\":\"", sizeof g_io);
            char jsub[120], jbar[8];
            int working = job_of(p, jsub, sizeof jsub, jbar, sizeof jbar);
            if (working) {
                b_jesc(g_io, jsub, sizeof g_io);
                b_cat(g_io, "\",\"progress\":", sizeof g_io);
                b_cat(g_io, jbar, sizeof g_io);
                b_cat(g_io, ",\"buttons\":[{\"icon\":\"close\",\"action\":\"j_cancel\",\"tip\":\"Stop\"}],\"detail\":\"", sizeof g_io);
            } else if (b_atoi(files)) {
                b_cat(g_io, files, sizeof g_io);
                b_cat(g_io, b_eq(files, "1") ? " file" : " files", sizeof g_io);
            }
            if (holder[0]) {
                b_cat(g_io, b_atoi(files) ? "  \u00b7  from " : "from ", sizeof g_io);
                b_cat(g_io, holder, sizeof g_io);
            }
            if (b_eq(priv, "true"))
                b_cat(g_io, (working || b_atoi(files) || holder[0]) ? "  \u00b7  private" : "private", sizeof g_io);
            b_cat(g_io, "\"", sizeof g_io);
            if (b_atoi(news)) {
                b_cat(g_io, ",\"tags\":[\"", sizeof g_io);
                b_cat(g_io, news, sizeof g_io);
                b_cat(g_io, " new\"]", sizeof g_io);
            }
            b_cat(g_io, "}", sizeof g_io);
        }
        if (any) b_cat(g_io, "]}", sizeof g_io);
    }
    b_cat(g_io, "]}", sizeof g_io);
    say(g_io);
}

/* ── Collection ───────────────────────────────────────────────────────── */
static void coll_info(void)
{
    const char *p = 0;
    for (const char *q = a_first(g_list); q; q = a_next(q)) {
        char id[80];
        o_get(q, "id", id, sizeof id);
        if (b_eq(id, g_id)) { p = q; break; }
    }
    char v[12] = "", files[12] = "", mode[12] = "", check[12] = "", news[12] = "", keeping[8] = "";
    char members[12] = "", priv[8] = "", asked_n[12] = "";
    if (p) {
        o_get(p, "private", priv, sizeof priv);
        o_get(p, "members", members, sizeof members);
        o_get(p, "askedToSee", asked_n, sizeof asked_n);
        o_get(p, "keeping", keeping, sizeof keeping);
        o_get(p, "version", v, sizeof v);
        o_get(p, "files", files, sizeof files);
        o_get(p, "mode", mode, sizeof mode);
        o_get(p, "check", check, sizeof check);
        o_get(p, "news", news, sizeof news);
    }
    about_begin();
    about("Made here", b_eq(g_role, "own") ? "its own key is on this device, which adds files and serves it" : "");
    about("Held by", g_holder);
    g_private = b_eq(priv, "true");
    char seen[120] = "";
    if (g_private && b_eq(g_role, "own")) {
        b_cpy(seen, "you and the people you share it with (", sizeof seen);
        b_cat(seen, members[0] ? members : "0", sizeof seen);
        b_cat(seen, "); nobody else can find it", sizeof seen);
        if (b_atoi(asked_n)) {
            b_cat(seen, ". Asked to see it: ", sizeof seen);
            b_cat(seen, asked_n, sizeof seen);
        }
    } else if (g_private) {
        b_cpy(seen, "the people its owner shares it with", sizeof seen);
    }
    about("Seen by", g_private ? seen : "anybody who follows it");
    about("Kept", b_eq(g_role, "kept") ? "a whole copy, served from here too"
                  : b_eq(keeping, "true") ? "a whole copy is asked for: it arrives as the holder sends it" : "");
    if (b_atoi(files)) about("Files", files);
    (void)v;
    if (b_atoi(news)) about("New since you looked", news);
    about("New files", b_eq(mode, "wifi") ? "fetched on Wi-Fi" : b_eq(mode, "any") ? "fetched on any network"
                     : mode[0] ? "only told" : "");
    about("Signatures", b_eq(check, "ok") ? "every version signed by its admin"
                     : b_eq(check, "broken") ? "a version is NOT signed by its admin: nothing fetched" : "");
    about("Let in", b_eq(check, "closed") ? "not yet: its owner has to share it with you" : "");
    int own = b_eq(g_role, "own"), local = own || b_eq(g_role, "kept");
    hidden("c_add", !own);
    hidden("c_submit", own);
    hidden("c_mods", !own || g_private);
    hidden("c_people", !own || !g_private);
    hidden("c_keep", !b_eq(g_role, "followed") || b_eq(keeping, "true"));
    hidden("c_ask", own);
    hidden("c_notify", own);
    hidden("c_wifi", own || g_private);
    hidden("c_any", own || g_private);
    hidden("c_unfollow", own);
    hidden("c_forget", !own);
    hidden("c_search", !local);
}

/* Draws the last browse or search answer: folders, then files. */
static int g_found;              /* g_res is a search's answer */
static void draw_items(void)
{
    if (!hal_ui_attached()) return;
    b_cpy(g_io, "{\"type\":\"ui.people.set\",\"field\":\"c_items\",\"sections\":[", sizeof g_io);
    int sec = 0;
    /* Files people sent to an own collection, at its top (§2b.3). */
    g_subs[0] = 0;
    if ((b_eq(g_role, "own") || g_moderating) && !g_prefix[0] && !g_found) {
        char req[160] = "{\"op\":\"submissions\",\"id\":\"";
        b_cat(req, g_id, sizeof req);
        b_cat(req, "\"}", sizeof req);
        int n = hal_collections(req, b_len(req), g_subs, sizeof g_subs - 1);
        g_subs[n > 0 ? n : 0] = 0;
    }
    {
        const char *me = 0;
        for (const char *q = a_first(g_list); q; q = a_next(q)) {
            char qid[80];
            o_get(q, "id", qid, sizeof qid);
            if (b_eq(qid, g_id)) { me = q; break; }
        }
        char jsub[120], jbar[8];
        if (me && !g_prefix[0] && !g_found && job_of(me, jsub, sizeof jsub, jbar, sizeof jbar)) {
            b_cat(g_io, "{\"title\":\"Working on it\",\"items\":[{\"icon\":\"hourglass_empty\",\"tint\":\"teal\",\"id\":\"job\","
                        "\"title\":\"The files stay where they are\",\"subtitle\":\"", sizeof g_io);
            b_jesc(g_io, jsub, sizeof g_io);
            b_cat(g_io, "\",\"progress\":", sizeof g_io);
            b_cat(g_io, jbar, sizeof g_io);
            b_cat(g_io, ",\"buttons\":[{\"icon\":\"close\",\"action\":\"c_cancel\",\"tip\":\"Stop\"}]}]}", sizeof g_io);
            sec++;
        }
    }
    if (g_asked && !g_prefix[0] && !g_found) {
        if (sec) b_cat(g_io, ",", sizeof g_io);
        b_cat(g_io, "{\"title\":\"Asked of you\",\"items\":[{\"icon\":\"groups\",\"tint\":\"teal\",\"id\":\"ask\","
                    "\"title\":\"Moderate this collection\",\"subtitle\":\"See what people send to it, and add it or refuse it\","
                    "\"buttons\":[{\"icon\":\"check\",\"action\":\"o_yes\",\"tip\":\"Accept\"},"
                    "{\"icon\":\"close\",\"action\":\"o_no\",\"tip\":\"Decline\"}]}]}", sizeof g_io);
        sec++;
    }
    if (a_first(g_subs)) {
        if (sec) b_cat(g_io, ",", sizeof g_io);
        b_cat(g_io, "{\"title\":\"Sent to you\",\"items\":[", sizeof g_io);
        int first = 1;
        for (const char *p = a_first(g_subs); p; p = a_next(p)) {
            char sub[24], from[24], nm[160], m[300];
            o_get(p, "sub", sub, sizeof sub);
            o_get(p, "from", from, sizeof from);
            o_get(p, "name", nm, sizeof nm);
            o_get(p, "m", m, sizeof m);
            for (char *c = nm; *c; c++) if (*c == '_') *c = ' ';
            if (b_len(g_io) + 900 > sizeof g_io) break;
            if (!first) b_cat(g_io, ",", sizeof g_io);
            first = 0;
            struct kind k = kind_of(nm);
            b_cat(g_io, "{\"icon\":\"", sizeof g_io);
            b_cat(g_io, k.icon, sizeof g_io);
            b_cat(g_io, "\",\"tint\":\"", sizeof g_io);
            b_cat(g_io, k.tint, sizeof g_io);
            b_cat(g_io, "\",\"id\":\"s:", sizeof g_io);
            b_jesc(g_io, sub, sizeof g_io);
            b_cat(g_io, "\",\"title\":\"", sizeof g_io);
            b_jesc(g_io, nm, sizeof g_io);
            b_cat(g_io, "\",\"subtitle\":\"from ", sizeof g_io);
            b_jesc(g_io, from, sizeof g_io);
            if (m[0]) { b_cat(g_io, "  \u00b7  ", sizeof g_io); b_jesc(g_io, m, sizeof g_io); }
            b_cat(g_io, "\",\"buttons\":[{\"icon\":\"check\",\"action\":\"s_accept\",\"tip\":\"Add it\"},"
                        "{\"icon\":\"close\",\"action\":\"s_refuse\",\"tip\":\"Refuse\"}]}", sizeof g_io);
        }
        b_cat(g_io, "]}", sizeof g_io);
        sec++;
    }
    const char *folders = o_arr(g_res, "folders");
    if (a_first(folders)) {
        if (sec) b_cat(g_io, ",", sizeof g_io);
        b_cat(g_io, "{\"title\":\"Folders\",\"items\":[", sizeof g_io);
        int first = 1;
        for (const char *p = a_first(folders); p; p = a_next(p)) {
            /* Never cut a message short: the host drops one that does not
             * parse, and the folder stays on "Opening". */
            if (b_len(g_io) > sizeof g_io - 2048) break;
            char name[200], n[12];
            o_get(p, "name", name, sizeof name);
            o_get(p, "files", n, sizeof n);
            if (!first) b_cat(g_io, ",", sizeof g_io);
            first = 0;
            b_cat(g_io, "{\"icon\":\"folder\",\"tint\":\"amber\",\"chevron\":true,\"id\":\"d:", sizeof g_io);
            b_jesc(g_io, name, sizeof g_io);
            b_cat(g_io, "\",\"title\":\"", sizeof g_io);
            b_jesc(g_io, name, sizeof g_io);
            b_cat(g_io, "\",\"subtitle\":\"", sizeof g_io);
            b_cat(g_io, n, sizeof g_io);
            b_cat(g_io, b_eq(n, "1") ? " file\"}" : " files\"}", sizeof g_io);
        }
        b_cat(g_io, "]}", sizeof g_io);
        sec++;
    }
    const char *files = o_arr(g_res, "files");
    if (a_first(files)) {
        if (sec) b_cat(g_io, ",", sizeof g_io);
        b_cat(g_io, g_found ? "{\"title\":\"Found\",\"items\":[" : "{\"title\":\"Files\",\"items\":[", sizeof g_io);
        sec++;
        unsigned i = 0;
        for (const char *p = a_first(files); p; p = a_next(p), i++) {
            char name[200], title[200], size[24], path[512];
            o_get(p, "name", name, sizeof name);
            o_get(p, "title", title, sizeof title);
            o_get(p, "size", size, sizeof size);
            o_get(p, "path", path, sizeof path);
            if (b_len(g_io) + 1200 > sizeof g_io) break;
            if (i) b_cat(g_io, ",", sizeof g_io);
            struct kind k = kind_of(name);
            b_cat(g_io, "{\"icon\":\"", sizeof g_io);
            b_cat(g_io, k.icon, sizeof g_io);
            b_cat(g_io, "\",\"tint\":\"", sizeof g_io);
            b_cat(g_io, k.tint, sizeof g_io);
            b_cat(g_io, "\",\"id\":\"f:", sizeof g_io);
            b_num(g_io, i, sizeof g_io);
            b_cat(g_io, "\",\"title\":\"", sizeof g_io);
            b_jesc(g_io, title[0] ? title : name, sizeof g_io);
            b_cat(g_io, "\",\"subtitle\":\"", sizeof g_io);
            b_cat(g_io, k.label, sizeof g_io);
            b_cat(g_io, "  \u00b7  ", sizeof g_io);
            b_size(g_io, (unsigned long long)b_atoi(size), sizeof g_io);
            if (title[0]) {   /* a title stands in for the name: the name beside it */
                b_cat(g_io, "  \u00b7  ", sizeof g_io);
                b_jesc(g_io, name, sizeof g_io);
            }
            if (!b_starts(path, g_prefix) || b_len(path) - b_len(g_prefix) != b_len(name)) {
                /* found elsewhere: the folder it is in */
                char dir[512];
                b_cpy(dir, path, sizeof dir);
                char *sl = 0;
                for (char *c = dir; *c; c++) if (*c == '/') sl = c;
                if (sl) {
                    *sl = 0;
                    b_cat(g_io, "  \u00b7  in ", sizeof g_io);
                    b_jesc(g_io, dir, sizeof g_io);
                }
            }
            b_cat(g_io, "\"}", sizeof g_io);
        }
        b_cat(g_io, "]}", sizeof g_io);
    }
    (void)sec;
    b_cat(g_io, "]}", sizeof g_io);
    say(g_io);
}

static void browse(void)
{
    g_found = 0;
    g_res[0] = 0;
    /* Until the folder is answered it is opening, not empty: "Nothing here
     * yet" for the seconds a big catalog takes read as a lost collection. */
    say("{\"type\":\"ui.people.set\",\"field\":\"c_items\",\"sections\":[{\"items\":["
        "{\"icon\":\"hourglass_empty\",\"tint\":\"amber\",\"id\":\"opening\","
        "\"title\":\"Opening\",\"progress\":-1}]}]}");
    ask(g_wait_browse, "browse", "id", g_id, "prefix", g_prefix, 0, 0);
}

static void draw_items(void);
static void coll_info(void);

/* The collection's name, or who holds it while its name is not known. */
static const char *coll_title_top(void)
{
    static char t[120];
    if (g_name[0]) return g_name;
    b_cpy(t, "A collection from ", sizeof t);
    b_cat(t, g_holder[0] ? g_holder : "here", sizeof t);
    return t;
}

static const char *coll_title(void)
{
    static char t[200];
    unsigned n = b_len(g_prefix);
    if (!n) {
        if (g_name[0]) return g_name;
        b_cpy(t, "A collection from ", sizeof t);
        b_cat(t, g_holder[0] ? g_holder : "here", sizeof t);
        return t;
    }
    b_cpy(t, g_prefix, sizeof t);
    n = b_len(t);
    if (n && t[n - 1] == '/') t[--n] = 0;
    const char *last = t;
    for (const char *c = t; *c; c++) if (*c == '/') last = c + 1;
    return last;
}

/* Back to the collection's screen, as it was (screens do not stack: the
 * one under is opened again). */
static void reopen_coll(void)
{
    g_screen = SC_COLL;
    open_screen("Collection", coll_title());
    nav(coll_title());
    coll_info();
    draw_items();
}

/* The host's file and folder picker; its answer comes as fs.picked. */
static void pick(int why, const char *mode, const char *title)
{
    g_pick = why;
    b_cpy(g_io, "{\"type\":\"fs.pick\",\"mode\":\"", sizeof g_io);
    b_cat(g_io, mode, sizeof g_io);
    b_cat(g_io, "\",\"title\":\"", sizeof g_io);
    b_jesc(g_io, title, sizeof g_io);
    b_cat(g_io, "\"}", sizeof g_io);
    say(g_io);
}

/* A folder was picked for a new collection: its name, the folder's own
 * name already written in, and one button. */
static void ask_name(const char *suggest)
{
    b_cpy(g_io, "{\"type\":\"ui.prompt\",\"id\":\"n_name\",\"title\":\"Name the collection\","
                "\"body\":\"Made from ", sizeof g_io);
    b_jesc(g_io, g_dir, sizeof g_io);
    b_cat(g_io, "\",\"input\":{\"hint\":\"Name\",\"max\":90,\"value\":\"", sizeof g_io);
    b_jesc(g_io, suggest, sizeof g_io);
    b_cat(g_io, "\"},\"confirm\":\"Create\"}", sizeof g_io);
    say(g_io);
}

static void on_picked(void)
{
    char path[1024], name[96], dir[8];
    int why = g_pick;
    g_pick = PICK_NONE;
    if (!m_get(g_msg, "path", path, sizeof path) || !path[0]) return;
    if (why == PICK_NEW) {
        m_get(g_msg, "dir", dir, sizeof dir);
        if (!b_eq(dir, "true")) { snack("Choose a folder: its files make the collection"); return; }
        b_cpy(g_dir, path, sizeof g_dir);
        if (!m_get(g_msg, "name", name, sizeof name)) name[0] = 0;
        ask_name(name);
    } else if (why == PICK_SEND && g_screen == SC_COLL) {
        uint32_t n = hal_media_put_file(path, b_len(path), g_send_ref, sizeof g_send_ref - 1);
        if (!n) { snack("Could not read that file"); return; }
        g_send_ref[n] = 0;
        char meta[600];
        uint32_t mn = hal_media_meta(g_send_ref, b_len(g_send_ref), meta, sizeof meta - 1);
        meta[mn < sizeof meta ? mn : 0] = 0;
        if (!o_get(meta, "size", g_send_size, sizeof g_send_size)) b_cpy(g_send_size, "0", sizeof g_send_size);
        if (!m_get(g_msg, "name", g_send_name, sizeof g_send_name)) b_cpy(g_send_name, "file", sizeof g_send_name);
        b_cpy(g_io, "{\"type\":\"ui.prompt\",\"id\":\"s_note\",\"title\":\"Send to ", sizeof g_io);
        b_jesc(g_io, g_name[0] ? g_name : "this collection", sizeof g_io);
        b_cat(g_io, "\",\"body\":\"", sizeof g_io);
        b_jesc(g_io, g_send_name, sizeof g_io);
        b_cat(g_io, " goes to whoever looks after it, who adds it or not. It is sent from this device: keep it on until then.\","
                    "\"input\":{\"hint\":\"What it is, and where it goes\",\"max\":150},\"confirm\":\"Send\"}", sizeof g_io);
        say(g_io);
    } else if (why == PICK_ADD && g_screen == SC_COLL) {
        char at[512];
        b_cpy(at, g_prefix, sizeof at);
        unsigned n = b_len(at);
        if (n && at[n - 1] == '/') at[n - 1] = 0;
        ask(g_wait_add, "add", "id", g_id, "from", path, "at", at);
        snack("Adding: the files stay where they are. The collection shows how far it got.");
    }
}

static void make_it(const char *who);
static void draw_people(void);

/* The answer of the name prompt. */
static void on_prompt(void)
{
    char id[16], name[96];
    if (!m_get(g_msg, "prompt_id", id, sizeof id)) return;
    if (b_eq(id, "c_forget")) {
        char v[8] = "";
        m_get(g_msg, "prompt_value", v, sizeof v);
        act("forget", 0, 0);
        say("{\"type\":\"ui.screen.close\"}");
        g_screen = SC_LIST;
        load_list();
        draw_list();
        return;
    }
    if (b_eq(id, "n_who")) {
        char who[16] = "";
        m_get(g_msg, "prompt_value", who, sizeof who);
        if (who[0]) make_it(who);
        else g_making[0] = 0;
        return;
    }
    if (b_eq(id, "p_who")) {
        char who[40];
        if (!m_get(g_msg, "prompt_input", who, sizeof who) || !who[0]) return;
        upper(who);
        ask(g_wait_invite, "invite", "id", g_id, "who", who, 0, 0);
        return;
    }
    if (b_eq(id, "m_who")) {
        char who[40];
        if (!m_get(g_msg, "prompt_input", who, sizeof who) || !who[0]) return;
        for (char *c = who; *c; c++) if (*c >= 'a' && *c <= 'z') *c -= 32;
        ask(g_wait_appoint, "appoint", "id", g_id, "who", who, 0, 0);
        return;
    }
    if (b_eq(id, "s_note")) {
        char note[200], at[512];
        if (!m_get(g_msg, "prompt_input", note, sizeof note)) note[0] = 0;
        b_cpy(at, g_prefix, sizeof at);
        b_cpy(g_io, "{\"op\":\"submit\",\"id\":\"", sizeof g_io);
        b_jesc(g_io, g_id, sizeof g_io);
        b_cat(g_io, "\",\"ref\":\"", sizeof g_io);
        b_jesc(g_io, g_send_ref, sizeof g_io);
        b_cat(g_io, "\",\"size\":\"", sizeof g_io);
        b_jesc(g_io, g_send_size, sizeof g_io);
        b_cat(g_io, "\",\"name\":\"", sizeof g_io);
        b_jesc(g_io, g_send_name, sizeof g_io);
        b_cat(g_io, "\",\"at\":\"", sizeof g_io);
        b_jesc(g_io, at, sizeof g_io);
        b_cat(g_io, "\",\"note\":\"", sizeof g_io);
        b_jesc(g_io, note, sizeof g_io);
        b_cat(g_io, "\"}", sizeof g_io);
        snack(hal_collections(g_io, b_len(g_io), 0, 0) == 0 ? "Sent. Whoever looks after it decides."
                                                            : "Could not send it");
        return;
    }
    if (!b_eq(id, "n_name")) return;
    if (!m_get(g_msg, "prompt_input", name, sizeof name)) name[0] = 0;
    if (!name[0]) {   /* left empty: the folder's name */
        const char *slash = g_dir;
        for (const char *q = g_dir; *q; q++) if (*q == '/' && q[1]) slash = q + 1;
        b_cpy(name, slash, sizeof name);
    }
    if (!g_dir[0]) return;
    b_cpy(g_making, name, sizeof g_making);
    /* Who sees it, asked before anything is made: a private one is never
     * announced, not even once. */
    b_cpy(g_io, "{\"type\":\"ui.prompt\",\"id\":\"n_who\",\"title\":\"Who sees ", sizeof g_io);
    b_jesc(g_io, name, sizeof g_io);
    b_cat(g_io, "?\",\"body\":\"Private: only the people you share it with see it, or that it exists. "
                "Everyone: anybody can find it and follow it. Either way only you change it.\","
                "\"chips\":[{\"label\":\"Only people I share it with\",\"value\":\"private\"},"
                "{\"label\":\"Everyone\",\"value\":\"public\"}]}", sizeof g_io);
    say(g_io);
}

/* The answer of "who sees it": the collection is made now. */
static void make_it(const char *who)
{
    if (!g_dir[0] || !g_making[0]) return;
    ask(g_wait_create, "create", "name", g_making, "folder", g_dir, "private",
        b_eq(who, "private") ? "true" : "false");
    snack(b_eq(who, "private") ? "Making it, private: share it from its People. Each file stays where it is."
                               : "Making it: each file is read once and stays where it is. The list shows how far it got.");
    if (g_screen == SC_LIST) draw_list();
}

static void draw_mods(void)
{
    char req[160] = "{\"op\":\"moderators\",\"id\":\"";
    b_cat(req, g_id, sizeof req);
    b_cat(req, "\"}", sizeof req);
    char list[2048];
    int n = hal_collections(req, b_len(req), list, sizeof list - 1);
    list[n > 0 ? n : 0] = 0;
    b_cpy(g_io, "{\"type\":\"ui.people.set\",\"field\":\"m_list\",\"sections\":[{\"title\":\"Moderators\",\"items\":[", sizeof g_io);
    int first = 1;
    for (const char *p = a_first(list); p; p = a_next(p)) {
        char call[24], asked[8] = "";
        o_get(p, "call", call, sizeof call);
        o_get(p, "asked", asked, sizeof asked);
        if (!call[0]) continue;
        if (!first) b_cat(g_io, ",", sizeof g_io);
        first = 0;
        b_cat(g_io, "{\"id\":\"", sizeof g_io);
        b_cat(g_io, call, sizeof g_io);
        b_cat(g_io, "\",\"call\":\"", sizeof g_io);
        b_cat(g_io, call, sizeof g_io);
        b_cat(g_io, "\",\"title\":\"", sizeof g_io);
        b_cat(g_io, call, sizeof g_io);
        b_cat(g_io, b_eq(asked, "true") ? "\",\"subtitle\":\"asked, not answered yet\",\"dim\":true,"
                                         : "\",\"subtitle\":\"adds or refuses what people send\",", sizeof g_io);
        b_cat(g_io, "\"buttons\":[{\"icon\":\"close\",\"action\":\"m_remove\",\"tip\":\"No longer a moderator\"}]}", sizeof g_io);
    }
    b_cat(g_io, "]}]}", sizeof g_io);
    say(g_io);
}

/* Who an own private collection is shared with, and who asked to see it. */
static void draw_people(void)
{
    char req[160] = "{\"op\":\"members\",\"id\":\"";
    b_cat(req, g_id, sizeof req);
    b_cat(req, "\"}", sizeof req);
    char got[4096];
    int n = hal_collections(req, b_len(req), got, sizeof got - 1);
    got[n > 0 ? n : 0] = 0;
    b_cpy(g_io, "{\"type\":\"ui.people.set\",\"field\":\"p_list\",\"sections\":[", sizeof g_io);
    int sec = 0;
    static const char *keys[] = {"asked", "members"};
    static const char *titles[] = {"Asked to see it", "Shared with"};
    for (int k = 0; k < 2; k = k + 1) {
        const char *arr = o_arr(got, keys[k]);
        if (!a_first(arr)) continue;
        if (sec) b_cat(g_io, ",", sizeof g_io);
        sec = 1;
        b_cat(g_io, "{\"title\":\"", sizeof g_io);
        b_cat(g_io, titles[k], sizeof g_io);
        b_cat(g_io, "\",\"items\":[", sizeof g_io);
        int first = 1;
        for (const char *p = a_first(arr); p; p = a_next(p)) {
            char call[24];
            o_get(p, "call", call, sizeof call);
            if (!call[0]) continue;
            if (!first) b_cat(g_io, ",", sizeof g_io);
            first = 0;
            b_cat(g_io, "{\"id\":\"", sizeof g_io);
            b_cat(g_io, call, sizeof g_io);
            b_cat(g_io, "\",\"call\":\"", sizeof g_io);
            b_cat(g_io, call, sizeof g_io);
            b_cat(g_io, "\",\"title\":\"", sizeof g_io);
            b_cat(g_io, call, sizeof g_io);
            b_cat(g_io, k == 0 ? "\",\"subtitle\":\"tried to open it; not let in\",\"buttons\":["
                                 "{\"icon\":\"check\",\"action\":\"p_letin\",\"tip\":\"Share it with them\"},"
                                 "{\"icon\":\"close\",\"action\":\"p_remove\",\"tip\":\"Forget the ask\"}]}"
                               : "\",\"subtitle\":\"sees it and its files\",\"buttons\":["
                                 "{\"icon\":\"close\",\"action\":\"p_remove\",\"tip\":\"No longer shared with them\"}]}",
                  sizeof g_io);
        }
        b_cat(g_io, "]}", sizeof g_io);
    }
    b_cat(g_io, "]}", sizeof g_io);
    say(g_io);
}

static void open_coll(unsigned i)
{
    const char *p = row_at(i);
    if (!p) return;
    o_get(p, "id", g_id, sizeof g_id);
    o_get(p, "role", g_role, sizeof g_role);
    o_get(p, "holder", g_holder, sizeof g_holder);
    o_get(p, "name", g_name, sizeof g_name);
    char mod[8] = "";
    o_get(p, "moderating", mod, sizeof mod);
    g_moderating = b_eq(mod, "true");
    char asked[8] = "";
    o_get(p, "asked", asked, sizeof asked);
    g_asked = b_eq(asked, "true");
    char priv[8] = "";
    o_get(p, "private", priv, sizeof priv);
    g_private = b_eq(priv, "true");
    if (!g_id[0]) { snack("Not ready yet"); return; }
    g_prefix[0] = 0;
    g_screen = SC_COLL;
    open_screen("Collection", coll_title());
    nav(coll_title());
    field_str("c_q", "");
    coll_info();
    browse();
    /* Looking at a followed collection is a reason to ask its holder. */
    if (!b_eq(g_role, "own")) act("ask", 0, 0);
}

/* ── File ─────────────────────────────────────────────────────────────── */
static void draw_file(void)
{
    const char *f = wapp_ai__get(g_file, g_file + b_len(g_file), "file");
    char name[200] = "", title[200] = "", desc[600] = "", size[24] = "", sz[24] = "";
    if (f && *f == '{') {
        o_get(f, "name", name, sizeof name);
        o_get(f, "title", title, sizeof title);
        o_get(f, "description", desc, sizeof desc);
        o_get(f, "size", size, sizeof size);
        o_get(f, "ref", g_fref, sizeof g_fref);
    }
    b_size(sz, (unsigned long long)b_atoi(size), sizeof sz);
    if (!name[0]) {
        const char *sl = g_fpath;
        for (const char *c = g_fpath; *c; c++) if (*c == '/') sl = c + 1;
        b_cpy(name, sl, sizeof name);
    }
    struct kind k = kind_of(name);
    /* The file itself, with what opens it. */
    b_cpy(g_io, "{\"type\":\"ui.people.set\",\"field\":\"f_comp\",\"sections\":[{\"title\":\"\",\"items\":[{\"id\":\"self\",\"icon\":\"", sizeof g_io);
    b_cat(g_io, k.icon, sizeof g_io);
    b_cat(g_io, "\",\"tint\":\"", sizeof g_io);
    b_cat(g_io, k.tint, sizeof g_io);
    b_cat(g_io, "\",\"title\":\"", sizeof g_io);
    b_jesc(g_io, title[0] ? title : name, sizeof g_io);
    b_cat(g_io, "\",\"subtitle\":\"", sizeof g_io);
    if (title[0]) { b_jesc(g_io, name, sizeof g_io); b_cat(g_io, "  \u00b7  ", sizeof g_io); }
    b_cat(g_io, k.label, sizeof g_io);
    if (sz[0]) { b_cat(g_io, "  \u00b7  ", sizeof g_io); b_cat(g_io, sz, sizeof g_io); }
    b_cat(g_io, "\",\"action\":\"f_open\",\"actionLabel\":\"Open\",\"actionStyle\":\"filled\"}]}", sizeof g_io);
    /* Where it is and what it says. */
    char where[512];
    b_cpy(where, g_fpath, sizeof where);
    {
        char *sl = 0;
        for (char *c = where; *c; c++) if (*c == '/') sl = c;
        if (sl) *sl = 0; else where[0] = 0;
    }
    b_cat(g_io, ",{\"title\":\"About\",\"items\":[{\"id\":\"where\",\"icon\":\"folder\",\"tint\":\"amber\",\"title\":\"", sizeof g_io);
    b_jesc(g_io, g_name[0] ? g_name : "Collection", sizeof g_io);
    if (where[0]) { b_cat(g_io, " / ", sizeof g_io); b_jesc(g_io, where, sizeof g_io); }
    b_cat(g_io, "\",\"subtitle\":\"Where it is\"}", sizeof g_io);
    if (desc[0]) {
        b_cat(g_io, ",{\"id\":\"desc\",\"icon\":\"info\",\"tint\":\"grey\",\"title\":\"", sizeof g_io);
        b_jesc(g_io, desc, sizeof g_io);
        b_cat(g_io, "\",\"subtitle\":\"Description\"}", sizeof g_io);
    }
    b_cat(g_io, "]}", sizeof g_io);
    g_about_n = 1;   /* a section came before the companions */
    const char *cs = o_arr(g_file, "companions");
    if (a_first(cs)) {
        if (g_about_n) b_cat(g_io, ",", sizeof g_io);
        b_cat(g_io, "{\"title\":\"Goes with it\",\"items\":[", sizeof g_io);
        unsigned i = 0;
        for (const char *p = a_first(cs); p; p = a_next(p), i++) {
            char n[200], s[24], s2[24] = "";
            o_get(p, "name", n, sizeof n);
            o_get(p, "size", s, sizeof s);
            b_size(s2, (unsigned long long)b_atoi(s), sizeof s2);
            if (i) b_cat(g_io, ",", sizeof g_io);
            struct kind k = kind_of(n);
            b_cat(g_io, "{\"icon\":\"", sizeof g_io);
            b_cat(g_io, k.icon, sizeof g_io);
            b_cat(g_io, "\",\"tint\":\"", sizeof g_io);
            b_cat(g_io, k.tint, sizeof g_io);
            b_cat(g_io, "\",\"id\":\"c:", sizeof g_io);
            b_num(g_io, i, sizeof g_io);
            b_cat(g_io, "\",\"title\":\"", sizeof g_io);
            b_jesc(g_io, n, sizeof g_io);
            b_cat(g_io, "\",\"subtitle\":\"", sizeof g_io);
            b_cat(g_io, k.label, sizeof g_io);
            b_cat(g_io, "  \u00b7  ", sizeof g_io);
            b_cat(g_io, s2, sizeof g_io);
            b_cat(g_io, "\"}", sizeof g_io);
        }
        b_cat(g_io, "]}", sizeof g_io);
    }
    b_cat(g_io, "]}", sizeof g_io);
    say(g_io);
}

static void open_file(const char *path, const char *ref, const char *size)
{
    b_cpy(g_fpath, path, sizeof g_fpath);
    b_cpy(g_fref, ref, sizeof g_fref);
    g_screen = SC_FILE;
    char *slash = 0;
    for (char *c = g_fpath; *c; c++) if (*c == '/') slash = c;
    open_screen("File", slash ? slash + 1 : g_fpath);
    nav(slash ? slash + 1 : g_fpath);
    /* What the collection says about it, where the collection is here; a
     * followed file is known by its line in the news. */
    b_cpy(g_file, "{\"file\":{\"name\":\"", sizeof g_file);
    b_jesc(g_file, slash ? slash + 1 : g_fpath, sizeof g_file);
    b_cat(g_file, "\",\"ref\":\"", sizeof g_file);
    b_jesc(g_file, ref, sizeof g_file);
    b_cat(g_file, "\",\"size\":\"", sizeof g_file);
    b_jesc(g_file, size, sizeof g_file);
    b_cat(g_file, "\"},\"companions\":[]}", sizeof g_file);
    draw_file();
    if (!b_eq(g_role, "followed")) ask(g_wait_desc, "describe", "id", g_id, "path", g_fpath, 0, 0);
}

/* Open: from the archive here, or fetched from the holder by its hash. */
static void open_now(const char *path, const char *ref)
{
    if (!b_eq(g_role, "followed")) {
        ask(g_wait_open, "open", "id", g_id, "path", path, 0, 0);
        snack("Opening");
        return;
    }
    if (g_private) {
        /* A private collection's files come through its door alone, and
         * only into a kept copy (not on the open media lanes). */
        snack("Keep a copy first (menu): its files open from there");
        return;
    }
    char tok[100] = "file:";
    b_cat(tok, ref, sizeof tok);
    hal_media_add_source(tok, b_len(tok), "callsign", 8, g_holder, b_len(g_holder));
    b_cpy(g_fetching, tok, sizeof g_fetching);
    hal_media_fetch(tok, b_len(tok));
    snack("Fetching it from the holder");
}

static void media_moved(void)
{
    if (!g_fetching[0]) return;
    char st[512];
    uint32_t n = hal_media_state(g_fetching, b_len(g_fetching), st, sizeof st - 1);
    st[n < sizeof st ? n : sizeof st - 1] = 0;
    char state[16];
    o_get(st, "state", state, sizeof state);
    if (b_eq(state, "ready")) {
        hal_media_open(g_fetching, b_len(g_fetching));
        g_fetching[0] = 0;
    } else if (b_eq(state, "failed")) {
        snack("The holder did not send it. Try again when it is in reach.");
        g_fetching[0] = 0;
    }
}

/* ── Answers ──────────────────────────────────────────────────────────── */
static void on_ready(const char *tag)
{
    if (g_wait_browse[0] && b_eq(tag, g_wait_browse)) {
        g_wait_browse[0] = 0;
        if (take(tag, g_res, sizeof g_res) && !failed(g_res) && g_screen == SC_COLL) draw_items();
    } else if (g_wait_desc[0] && b_eq(tag, g_wait_desc)) {
        g_wait_desc[0] = 0;
        if (take(tag, g_file, sizeof g_file) && !failed(g_file) && g_screen == SC_FILE) draw_file();
    } else if (g_wait_create[0] && b_eq(tag, g_wait_create)) {
        char r[400];
        g_wait_create[0] = 0;
        if (take(tag, r, sizeof r) && !failed(r)) {
            char card[8] = "";
            o_get(r, "card", card, sizeof card);
            (void)card;
            snack("Made. Its files are being listed: the list shows how far it got.");
            load_list();
        }
        if (g_screen == SC_LIST) draw_list();
    } else if (g_wait_add[0] && b_eq(tag, g_wait_add)) {
        char r[200];
        g_wait_add[0] = 0;
        if (take(tag, r, sizeof r) && !failed(r)) {
            char q[8] = "";
            o_get(r, "queued", q, sizeof q);
            snack(b_eq(q, "true") ? "Waits for the collection before it: the list shows when it starts"
                                  : "Adding: its files are listed as they are read");
            load_list();
            if (g_screen == SC_COLL) draw_items();
        }
    } else if (g_wait_accept[0] && b_eq(tag, g_wait_accept)) {
        char r[600], at[512];
        g_wait_accept[0] = 0;
        if (take(tag, r, sizeof r) && !failed(r)) {
            o_get(r, "path", at, sizeof at);
            char sent[8] = "";
            o_get(r, "sent", sent, sizeof sent);
            b_cpy(g_io, b_eq(sent, "true") ? "Accepted; the collection adds it: " : "Added: ", sizeof g_io);
            b_cat(g_io, at, sizeof g_io);
            snack(g_io);
            if (g_screen == SC_COLL) browse();
        }
    } else if (g_wait_appoint[0] && b_eq(tag, g_wait_appoint)) {
        char r[400];
        g_wait_appoint[0] = 0;
        if (take(tag, r, sizeof r) && !failed(r)) {
            snack("Asked: they moderate once they accept");
            if (g_screen == SC_MODS) draw_mods();
        }
    } else if (g_wait_invite[0] && b_eq(tag, g_wait_invite)) {
        char r[400];
        g_wait_invite[0] = 0;
        if (take(tag, r, sizeof r) && !failed(r))
            snack("Shared: a private message with the line to follow it is on its way to them");
        load_list();
        if (g_screen == SC_PEOPLE) draw_people();
    } else if (g_wait_open[0] && b_eq(tag, g_wait_open)) {
        char r[200];
        g_wait_open[0] = 0;
        if (take(tag, r, sizeof r) && !failed(r) && !b_starts(r, "{\"opened\":true"))
            snack("Nothing on this device opens that kind of file");
    }
}

static void drain_events(void)
{
    while (hal_event_available()) {
        uint32_t n = hal_event_recv(g_topic, sizeof g_topic - 1, g_ev, sizeof g_ev - 1);
        if (n >= sizeof g_ev) n = sizeof g_ev - 1;
        g_ev[n] = 0;
        g_topic[sizeof g_topic - 1] = 0;
        if (b_starts(g_topic, "core.media")) {
            media_moved();
        } else if (b_starts(g_topic, "core.collections")) {
            char tag[16];
            char pid[80], state[16] = "";
            if (o_get(g_ev, "ready", tag, sizeof tag)) {
                on_ready(tag);
            } else if (o_get(g_ev, "progress", pid, sizeof pid)) {
                o_get(g_ev, "state", state, sizeof state);
                load_list();
                if (g_screen == SC_LIST) draw_list();
                else if (g_screen == SC_COLL && b_eq(pid, g_id)) {
                    coll_info();
                    if (!b_eq(state, "running") && !g_wait_browse[0]) browse();
                    else draw_items();
                }
                if (b_eq(state, "done")) snack("Done: every file is listed, and stays where it is");
                else if (b_eq(state, "failed")) snack("It stopped: try adding the folder again");
            } else {
                load_list();
                if (g_screen == SC_LIST) draw_list();
                else if (g_screen == SC_COLL) { coll_info(); if (!g_wait_browse[0]) browse(); }
            }
        }
    }
}

/* A collection as people pass it on: "Field days \u00b7 <id> at <holder>"
 * (what Share writes), or only "<id> at <holder>"; the id with or without
 * its ".zx". The id is the long run of base64url letters; what comes before
 * it is the name, the word after "at" the holder. Writes the id (with
 * ".zx"), the name ('' when none) and, when [holder] is given, the holder.
 * 0: no id in it. */
static int is_call(char c) { return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'); }

/* The collection's X6 in [line] (an X6 and 2 to 5 letters or digits, a word
 * of its own), the name before it, the holder after "at". 0: none. */
static int shared_line(const char *line, char *id, unsigned idn, char *name, unsigned nn,
                       char *holder, unsigned hn)
{
    const char *at = 0;
    unsigned n = 0;
    for (const char *p = line; *p; p++) {
        if (p[0] != 'X' || p[1] != '6' || (p > line && is_call(p[-1]))) continue;
        unsigned k = 2;
        while (is_call(p[k])) k++;
        if (k >= 4 && k <= 7) { at = p; n = k; break; }
    }
    if (!at || n + 1 > idn) return 0;
    for (unsigned i = 0; i < n; i++) id[i] = at[i];
    id[n] = 0;
    /* the name: before the X6, without a separator ( \u00b7 - : ( ) */
    unsigned k = (unsigned)(at - line);
    while (k && (line[k - 1] == ' ' || line[k - 1] == '-' || line[k - 1] == ':' || line[k - 1] == '('
                 || (unsigned char)line[k - 1] == 0xB7 || (unsigned char)line[k - 1] == 0xC2)) k--;
    unsigned s0 = 0;
    while (s0 < k && line[s0] == ' ') s0++;
    unsigned m = 0;
    for (unsigned i = s0; i < k && m + 1 < nn; i++) name[m++] = line[i];
    name[m] = 0;
    if (holder) {
        const char *q = at + n;
        while (*q == ' ' || *q == ')') q++;
        if (q[0] == 'a' && q[1] == 't' && q[2] == ' ') q += 3;
        while (*q == ' ') q++;
        unsigned j = 0;
        while (is_call(q[j]) && j + 1 < hn) { holder[j] = q[j]; j++; }
        holder[j] = 0;
    }
    return 1;
}

/* ── Commands from the page ───────────────────────────────────────────── */
static void on_command(void)
{
    char cmd[32];
    if (!m_get(g_msg, "command", cmd, sizeof cmd)) return;
    if (b_eq(cmd, "ready") || b_eq(cmd, "refresh")) {
        load_list();
        if (g_screen == SC_LIST) draw_list();
        return;
    }
    if (g_screen == SC_MODS) {
        if (b_eq(cmd, "m_add")) {
            say("{\"type\":\"ui.prompt\",\"id\":\"m_who\",\"title\":\"Add a moderator\","
                "\"body\":\"They see what people send to this collection, and add it or refuse it. "
                "Their callsign; they must have said something this device heard.\","
                "\"input\":{\"hint\":\"X1...\",\"max\":20},\"confirm\":\"Add\"}");
            return;
        }
        if (b_eq(cmd, "m_remove")) {
            char who[40];
            if (m_get(g_msg, "m_list_id", who, sizeof who) && who[0]) {
                act("dismiss", "who", who);
                snack("No longer a moderator");
                draw_mods();
            }
            return;
        }
    }
    if (g_screen == SC_PEOPLE) {
        if (b_eq(cmd, "p_add")) {
            say("{\"type\":\"ui.prompt\",\"id\":\"p_who\",\"title\":\"Share with somebody\","
                "\"body\":\"Their callsign. They get a private message with the line to follow it, "
                "and only they can open it with that line. You can take them out again at any time.\","
                "\"input\":{\"hint\":\"X1...\",\"max\":20},\"confirm\":\"Share\"}");
            return;
        }
        if (b_eq(cmd, "p_letin") || b_eq(cmd, "p_remove")) {
            char who[40];
            if (m_get(g_msg, "p_list_id", who, sizeof who) && who[0]) {
                if (b_eq(cmd, "p_letin")) {
                    ask(g_wait_invite, "invite", "id", g_id, "who", who, 0, 0);
                } else {
                    act("uninvite", "who", who);
                    snack("No longer shared with them: they cannot open it any more");
                    load_list();
                    draw_people();
                }
            }
            return;
        }
    }
    if (b_eq(cmd, "nav_back")) {
        if (g_screen == SC_FILE || g_screen == SC_SEARCH || g_screen == SC_MODS || g_screen == SC_PEOPLE) {
            reopen_coll();
            return;
        }
        if (g_screen == SC_COLL && g_found) { g_found = 0; browse(); return; }
        if (g_screen == SC_COLL && g_prefix[0]) {
            unsigned n = b_len(g_prefix);
            g_prefix[--n] = 0;
            while (n && g_prefix[n - 1] != '/') g_prefix[--n] = 0;
            nav(coll_title());
            browse();
            return;
        }
        say("{\"type\":\"ui.screen.close\"}");
        g_screen = SC_LIST;
        load_list();
        draw_list();
        return;
    }
    if (b_eq(cmd, "screen_closed") || b_eq(cmd, "back")) {
        int was = g_screen;
        if (was == SC_FILE || was == SC_SEARCH) { reopen_coll(); return; }
        if (b_eq(cmd, "back")) say("{\"type\":\"ui.screen.close\"}");
        g_screen = SC_LIST;
        load_list();
        draw_list();
        return;
    }
    if (b_eq(cmd, "j_cancel")) {
        char i[12], cid[80];
        if (!m_get(g_msg, "colls_id", i, sizeof i)) return;
        const char *p = row_at(b_atoi(i));
        if (!p || !o_get(p, "id", cid, sizeof cid)) return;
        b_cpy(g_io, "{\"op\":\"cancel\",\"id\":\"", sizeof g_io);
        b_jesc(g_io, cid, sizeof g_io);
        b_cat(g_io, "\"}", sizeof g_io);
        hal_collections(g_io, b_len(g_io), 0, 0);
        snack("Stopping: what is listed stays listed");
        return;
    }
    if (b_eq(cmd, "colls_tap")) {
        char id[12];
        if (m_get(g_msg, "colls_id", id, sizeof id)) open_coll(b_atoi(id));
        return;
    }
    if (b_eq(cmd, "new_coll")) {
        pick(PICK_NEW, "folder", "Choose the folder to share");
        return;
    }
    if (b_eq(cmd, "follow_open")) {
        g_screen = SC_FOLLOW;
        open_screen("Follow", "Follow a collection");
        field_str("fo_id", "");
        field_str("fo_holder", "");
        field_str("fo_mode", "notify");
        return;
    }
    if (b_eq(cmd, "fo_go")) {
        char line[300], id[80], holder[16], mode[12], name[96];
        m_get(g_msg, "fo_id", line, sizeof line);
        m_get(g_msg, "fo_holder", holder, sizeof holder);
        m_get(g_msg, "fo_mode", mode, sizeof mode);
        if (!shared_line(line, id, sizeof id, name, sizeof name, holder[0] ? 0 : holder, sizeof holder)) {
            snack("Paste the collection as it was shared with you");
            return;
        }
        if (!holder[0]) { snack("Which station holds it?"); return; }
        for (const char *r = a_first(g_list); r; r = a_next(r)) {
            char rid[80], role[12];
            o_get(r, "id", rid, sizeof rid);
            o_get(r, "role", role, sizeof role);
            if (b_eq(rid, id) && !b_eq(role, "followed")) {
                snack(b_eq(role, "own") ? "That one is yours: it is under Made here" : "A copy of it is kept here already");
                return;
            }
        }
        b_cpy(g_id, id, sizeof g_id);
        b_cpy(g_holder, holder, sizeof g_holder);
        b_cpy(g_name, name, sizeof g_name);
        int priv = has_word(line, "(private)");
        if (act2("follow", "mode", priv ? "notify" : (mode[0] ? mode : "notify"),
                 "private", priv ? "true" : "false") != 0) { snack("Could not follow"); return; }
        snack(priv ? "Following. Its owner's device is asked now; it opens for you if they shared it with you."
                   : "Following. Its holder is asked now.");
        say("{\"type\":\"ui.screen.close\"}");
        g_screen = SC_LIST;
        return;
    }
    if (b_eq(cmd, "c_find")) {
        char q[200];
        m_get(g_msg, "c_q", q, sizeof q);
        g_res[0] = 0;
        reopen_coll();
        if (!q[0]) { browse(); return; }
        g_found = 1;
        ask(g_wait_browse, "search", "id", g_id, "q", q, 0, 0);
        return;
    }
    if (g_screen == SC_COLL || g_screen == SC_FILE) {
        if (b_eq(cmd, "c_items_tap")) {
            char id[220];
            if (!m_get(g_msg, "c_items_id", id, sizeof id)) return;
            if (b_starts(id, "d:")) {
                b_cat(g_prefix, id + 2, sizeof g_prefix);
                b_cat(g_prefix, "/", sizeof g_prefix);
                nav(coll_title());
                coll_info();
                browse();
            } else if (b_starts(id, "f:")) {
                const char *p = a_first(o_arr(g_res, "files"));
                for (unsigned i = b_atoi(id + 2); p && i; i--) p = a_next(p);
                if (!p) return;
                char path[512], ref[96], size[24] = "";
                o_get(p, "path", path, sizeof path);
                o_get(p, "ref", ref, sizeof ref);
                o_get(p, "size", size, sizeof size);
                open_file(path, ref, size);
            }
            return;
        }
        if (b_eq(cmd, "c_about")) {
            coll_info();
            b_cpy(g_io, "{\"type\":\"ui.prompt\",\"id\":\"noop\",\"title\":\"", sizeof g_io);
            b_jesc(g_io, coll_title_top(), sizeof g_io);
            b_cat(g_io, "\",\"body\":\"", sizeof g_io);
            b_jesc(g_io, g_about_txt, sizeof g_io);
            b_cat(g_io, "\",\"cancel\":\"Close\"}", sizeof g_io);
            say(g_io);
            return;
        }
        if (b_eq(cmd, "c_search")) {
            g_screen = SC_SEARCH;
            open_screen("Search", "Search");
            nav(g_name[0] ? g_name : "Search");
            return;
        }
        if (b_eq(cmd, "c_add")) { pick(PICK_ADD, "both", "Add a file or a folder"); return; }
        if (b_eq(cmd, "c_cancel")) {
            act("cancel", 0, 0);
            snack("Stopping: what is listed stays listed");
            return;
        }
        if (b_eq(cmd, "o_yes") || b_eq(cmd, "o_no")) {
            int yes = b_eq(cmd, "o_yes");
            act("answer", "yes", yes ? "true" : "false");
            g_asked = 0;
            g_moderating = yes;
            snack(yes ? "You moderate it now: what people send shows here" : "Declined");
            draw_items();
            return;
        }
        if (b_eq(cmd, "c_people")) {
            g_screen = SC_PEOPLE;
            open_screen("People", g_name[0] ? g_name : "People");
            nav("People");
            draw_people();
            return;
        }
        if (b_eq(cmd, "c_mods")) {
            g_screen = SC_MODS;
            open_screen("Moderators", g_name[0] ? g_name : "Moderators");
            nav("Moderators");
            draw_mods();
            return;
        }
        if (b_eq(cmd, "c_submit")) { pick(PICK_SEND, "file", "Choose the file to send"); return; }
        if (b_eq(cmd, "s_accept") || b_eq(cmd, "s_refuse")) {
            char id[40];
            if (!m_get(g_msg, "c_items_id", id, sizeof id) || !b_starts(id, "s:")) return;
            if (b_eq(cmd, "s_accept")) {
                ask(g_wait_accept, "accept", "id", g_id, "sub", id + 2, 0, 0);
                snack("Fetching it from whoever sent it");
            } else {
                act("refuse", "sub", id + 2);
                snack("Refused");
                browse();
            }
            return;
        }
        if (b_eq(cmd, "c_keep")) {
            if (act("keep", 0, 0) == 0) snack("Keeping a whole copy: each new version is fetched and checked");
            return;
        }
        if (b_eq(cmd, "c_ask")) { act("ask", 0, 0); snack("Asked its holder"); return; }
        if (b_eq(cmd, "c_notify")) { act("mode", "mode", "notify"); snack("New files: only told"); return; }
        if (b_eq(cmd, "c_wifi")) { act("mode", "mode", "wifi"); snack("New files: fetched on Wi-Fi"); return; }
        if (b_eq(cmd, "c_any")) { act("mode", "mode", "any"); snack("New files: fetched on any network"); return; }
        if (b_eq(cmd, "c_share")) {
            char who[16], t[200];
            b_cpy(who, g_holder, sizeof who);
            if (!who[0]) {
                uint32_t n = hal_identity(who, sizeof who - 1);
                who[n < sizeof who ? n : 0] = 0;
            }
            t[0] = 0;
            if (g_name[0]) { b_cpy(t, g_name, sizeof t); b_cat(t, " \u00b7 ", sizeof t); }
            b_cat(t, g_id, sizeof t);
            b_cat(t, " at ", sizeof t);
            b_cat(t, who, sizeof t);
            if (g_private) b_cat(t, " (private)", sizeof t);
            b_cpy(g_io, "{\"type\":\"ui.prompt\",\"id\":\"noop\",\"title\":\"Share ", sizeof g_io);
            b_jesc(g_io, coll_title_top(), sizeof g_io);
            b_cat(g_io, g_private ? "\",\"body\":\"Private: whoever gets this line can open it only once its owner "
                                    "shares it with them (People).\\n\\n"
                                  : "\",\"body\":\"Whoever gets this line follows it with Follow a collection.\\n\\n",
                  sizeof g_io);
            b_jesc(g_io, t, sizeof g_io);
            b_cat(g_io, "\",\"copy\":\"", sizeof g_io);
            b_jesc(g_io, t, sizeof g_io);
            b_cat(g_io, "\",\"cancel\":\"Close\"}", sizeof g_io);
            say(g_io);
            return;
        }
        if (b_eq(cmd, "c_forget")) {
            b_cpy(g_io, "{\"type\":\"ui.prompt\",\"id\":\"c_forget\",\"title\":\"Remove ", sizeof g_io);
            b_jesc(g_io, coll_title_top(), sizeof g_io);
            b_cat(g_io, "?\",\"body\":\"It leaves this list and is no longer served from here, so people "
                        "following it stop getting news. Its file stays on this device.\","
                        "\"confirm\":\"Remove\"}", sizeof g_io);
            say(g_io);
            return;
        }
        if (b_eq(cmd, "c_unfollow")) {
            act(b_eq(cmd, "c_forget") ? "forget" : "unfollow", 0, 0);
            say("{\"type\":\"ui.screen.close\"}");
            g_screen = SC_LIST;
            load_list();
            draw_list();
            return;
        }
        if (b_eq(cmd, "f_open")) { open_now(g_fpath, g_fref); return; }
        if (b_eq(cmd, "f_comp_tap")) {
            char id[16];
            if (!m_get(g_msg, "f_comp_id", id, sizeof id) || !b_starts(id, "c:")) return;
            const char *p = a_first(o_arr(g_file, "companions"));
            for (unsigned i = b_atoi(id + 2); p && i; i--) p = a_next(p);
            if (!p) return;
            char path[512], ref[96];
            o_get(p, "path", path, sizeof path);
            o_get(p, "ref", ref, sizeof ref);
            open_now(path, ref);
            return;
        }
    }
}

/* ── Entry points ─────────────────────────────────────────────────────── */
int32_t module_init(void)
{
    static const char t1[] = "core.collections";
    static const char t2[] = "core.media";
    hal_event_subscribe(t1, sizeof t1 - 1);
    hal_event_subscribe(t2, sizeof t2 - 1);
    load_list();
    draw_list();
    return 0;
}

int32_t module_tick(void)
{
    drain_events();
    return 0;
}

int32_t module_handle_event(void)
{
    drain_events();
    for (int guard = 0; guard < 16; guard++) {
        uint32_t n = hal_msg_recv(g_msg, sizeof g_msg - 1);
        if (n == 0) break;
        if (n >= sizeof g_msg) n = sizeof g_msg - 1;
        g_msg[n] = 0;
        char type[24];
        if (m_get(g_msg, "type", type, sizeof type) && b_eq(type, "fs.picked")) { on_picked(); continue; }
        char cmd[16];
        if (m_get(g_msg, "command", cmd, sizeof cmd) && b_eq(cmd, "prompt")) { on_prompt(); continue; }
        on_command();
    }
    return 0;
}

/* No clock: the core says when anything changed. */
int32_t module_tick_interval_ms(void) { return 0; }

void module_destroy(void) {}
