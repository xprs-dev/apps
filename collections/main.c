/*
 * tools.xprs.collections, shown as Torrents -- folders of files that change
 * over time (docs/plan-collections.md, plan-collections-impl.md §4.2). The
 * id stays: it names the wapp's data; people see Torrents.
 *
 * What a torrent IS lives in the core (hal_collections): the sealed zx
 * archive, its versions and signatures, serving it, following and keeping
 * it, what its folders hold and weigh, what it cost. This wapp is the
 * screens:
 *
 *   Torrents     own (shared from here), kept and followed, one list
 *   Torrent      one folder level at a time (what it holds and weighs, its
 *                link), a search, follow settings
 *   Details      what is known about the torrent, its link, its look
 *   Look         its icon and colour on this device
 *   File         what the torrent says about a file, its companions
 *                (subtitles, a cover), Open, its link
 *   Edit         what its owner says of a file (title, description, tags)
 *   Follow       a link, or an id and the station that holds it
 *   Statistics   what is shared, sent and received
 *
 * In a terminal it is a folder with commands instead (terminal.h).
 *
 * An address is X6 and its whole key, then a place in it (core
 * collection_ref.dart): no website is part of it. Follow reads it here.
 *
 * Layers: a wapp (screens only). It learns of everything by event:
 * `core.collections` ({"list":n} the list changed, {"ready":R} an answer
 * to request R, {"stats":true} the counters moved) and `core.media` (a
 * followed file's bytes moved). No clock.
 */

#include "../hal/xprs_wasm_hal.h"
#include "../sdk/wapp_paths.h"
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

static unsigned long long b_atoll(const char *s)
{
    unsigned long long v = 0;
    while (*s >= '0' && *s <= '9') v = v * 10 + (unsigned)(*s++ - '0');
    return v;
}

static void b_num64(char *d, unsigned long long v, unsigned cap)
{
    char t[24]; unsigned n = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < sizeof t);
    char r[24]; unsigned i = 0;
    while (n) r[i++] = t[--n];
    r[i] = 0;
    b_cat(d, r, cap);
}

/* A date people read, "9 Dec 2026", from milliseconds since 1970 (UTC). */
static void b_date(char *out, long long ms, unsigned cap)
{
    static const char *mon[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    out[0] = 0;
    if (ms <= 0) return;
    long long z = ms / 86400000LL + 719468;
    long long era = z / 146097;
    long long doe = z - era * 146097;
    long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    long long mp = (5 * doy + 2) / 153;
    int d = (int)(doy - (153 * mp + 2) / 5 + 1);
    int m = (int)(mp < 10 ? mp + 3 : mp - 9);
    long long y = yoe + era * 400 + (m <= 2);
    char n[24] = "";
    b_num64(n, d, sizeof n);
    b_cpy(out, n, cap);
    b_cat(out, " ", cap);
    b_cat(out, mon[m - 1], cap);
    b_cat(out, " ", cap);
    n[0] = 0;
    b_num64(n, y, sizeof n);
    b_cat(out, n, cap);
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

static int is_media(struct kind k) { return b_eq(k.label, "Video") || b_eq(k.label, "Audio"); }

/* "12 files", "1 file". */
static void b_files(char *d, const char *n, unsigned cap)
{
    b_cat(d, n[0] ? n : "0", cap);
    b_cat(d, b_eq(n, "1") ? " file" : " files", cap);
}

/* ── How a torrent looks ──────────────────────────────────────────────── */
/* A torrent is not a folder: it wears a glyph of its own (a swarm by
 * default), coloured by what it is to this device, and its owner or reader
 * may choose another (kept on this device, kv "look:<id>" = "icon tint"). */
static const char *LOOK_ICONS[][2] = {
    {"hub", "Swarm"}, {"download", "Download"}, {"movie", "Films"}, {"library_music", "Music"},
    {"photo_library", "Pictures"}, {"description", "Documents"}, {"local_library", "Books"},
    {"school", "Lessons"}, {"map", "Maps"}, {"apps", "Apps"}, {"code", "Code"},
    {"radio", "Radio"}, {"forest", "Nature"}, {"flight", "Travel"}, {"palette", "Art"},
    {"festival", "Events"}, {"archive", "Archive"}, {"star", "Favourite"}, {0, 0}};
static const char *LOOK_TINTS[][2] = {
    {"teal", "Teal"}, {"blue", "Blue"}, {"green", "Green"}, {"purple", "Purple"}, {"pink", "Pink"},
    {"red", "Red"}, {"orange", "Orange"}, {"amber", "Amber"}, {"grey", "Grey"}, {0, 0}};
static const char *LOOK_HEX[] = {"#39C5CF", "#539BF5", "#57AB5A", "#B083F0", "#E275AD",
                                 "#E5534B", "#F0883E", "#DAAA3F", "#909DAB"};
static const char *tint_hex(const char *tint)
{
    for (int i = 0; LOOK_TINTS[i][0]; i++) if (b_eq(LOOK_TINTS[i][0], tint)) return LOOK_HEX[i];
    return LOOK_HEX[0];
}

static void look_of(const char *id, const char *role, char *icon, unsigned ic, char *tint, unsigned tc)
{
    b_cpy(icon, "hub", ic);
    b_cpy(tint, b_eq(role, "own") ? "teal" : b_eq(role, "kept") ? "green" : "purple", tc);
    if (!id || !id[0]) return;
    char key[100] = "look:";
    b_cat(key, id, sizeof key);
    char v[64];
    uint32_t n = hal_kv_get(key, b_len(key), v, sizeof v - 1);
    if (!n || n >= sizeof v) return;
    v[n] = 0;
    char *sp = 0;
    for (char *c = v; *c; c = c + 1) if (*c == ' ') { sp = c; break; }
    if (!sp) return;
    *sp = 0;
    if (v[0]) b_cpy(icon, v, ic);
    if (sp[1]) b_cpy(tint, sp + 1, tc);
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
static char g_done_msg[64];   /* what a finished job says (a refresh: its counts) */
static char g_msg[16384];        /* one message from the page */
static char g_ev[1024];          /* one event's data */
static char g_topic[48];
static char g_list[32768];       /* hal_collections list */
static char g_res[65536];        /* the last browse or search answer */
static char g_subs[16384];       /* what waits in an own collection */
static char g_file[8192];        /* the last describe answer */

enum { SC_LIST, SC_FIND, SC_COLL, SC_FILE, SC_FOLLOW, SC_SEARCH, SC_MODS, SC_PEOPLE, SC_DETAILS, SC_LOOK,
       SC_EDIT, SC_STATS, SC_COPIES, SC_SHARING };
static int g_screen = SC_LIST;
static int g_write;              /* caps.write: this host makes collections */

static char g_id[80], g_role[12], g_holder[16], g_name[96], g_prefix[512];
static char g_fpath[512], g_fref[96];
static char g_dir[1024];         /* the folder a new collection is made from */
enum { PICK_NONE, PICK_NEW, PICK_ADD, PICK_SEND };
static int g_pick;               /* what the host's picker was opened for */
static unsigned g_seq;
static char g_wait_copies[16], g_wait_keep[16], g_drop_dev[16];
static int g_alone;              /* the open torrent is followed privately */
static char g_wait_browse[16], g_wait_desc[16], g_wait_create[16], g_wait_add[16], g_wait_open[16];
/* The name of the collection asked for and not made yet (its row shows). */
static char g_making[96];
static char g_wait_accept[16], g_wait_appoint[16], g_wait_invite[16], g_wait_priv[16];
static char g_invite_who[80];     /* who the last Share with somebody named */
/* The folder People was opened in ("Photos/Saturday/"), "" at the top: what
 * an invitation can be limited to. */
static char g_share_under[512];
static int g_private;              /* the open collection is private (plan-collections 2e) */
static int g_moderating;          /* this profile moderates the open collection */
static int g_asked;               /* its X6 asked this profile to moderate it */
static char g_send_ref[96], g_send_name[160], g_send_size[24]; /* a file being sent */
static char g_wait_dl[16];       /* downloads being added */
static char g_wait_level[16];    /* the open folder, read again under it */
static char g_link[800];          /* the link being shared */
static char g_link_what[200];     /* what it is a link to, by name */
static char g_link_path[512];     /* its place in the torrent */
static int g_link_version;        /* a file: this version only, not as it changes */
static char g_wait_meta[16];
/* What each level opened holds: [0] the torrent, then one per folder. */
static char g_lvl_files[24][12], g_lvl_bytes[24][24];
static unsigned g_depth;
static char g_look_icon[32], g_look_tint[16];   /* the open torrent's look */
static char g_left_text[3000];    /* names its folders hold that it does not accept */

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
static void lower(char *s)
{
    for (; *s; s = s + 1) if (*s >= 'A' && *s <= 'Z') *s = (char)(*s + 32);
}

/* Written as an npub, in any case. */
static int is_npub(const char *s)
{
    const char *w = "npub1";
    for (int i = 0; w[i]; i = i + 1) {
        char c = s[i];
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        if (c != w[i]) return 0;
    }
    return 1;
}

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

/* What is known about the open torrent, as rows (icon, the value, what it
 * is): its Details screen. */
static char g_about[4096];
static unsigned g_about_n;
#define ABOUT_MAX 20
static char g_about_val[ABOUT_MAX][200], g_about_lab[ABOUT_MAX][80];
static void about_begin(void) { g_about[0] = 0; g_about_n = 0; }
static void about(const char *icon, const char *label, const char *value)
{
    if (!value[0]) return;
    if (b_len(g_about) + b_len(value) + 200 > sizeof g_about) return;
    if (g_about_n < ABOUT_MAX) {
        b_cpy(g_about_val[g_about_n], value, sizeof g_about_val[0]);
        b_cpy(g_about_lab[g_about_n], label, sizeof g_about_lab[0]);
    }
    if (g_about_n++) b_cat(g_about, ",", sizeof g_about);
    b_cat(g_about, "{\"icon\":\"", sizeof g_about);
    b_cat(g_about, icon, sizeof g_about);
    b_cat(g_about, "\",\"tint\":\"grey\",\"id\":\"i:", sizeof g_about);
    b_num(g_about, g_about_n, sizeof g_about);
    b_cat(g_about, "\",\"title\":\"", sizeof g_about);
    b_jesc(g_about, value, sizeof g_about);
    b_cat(g_about, "\",\"subtitle\":\"", sizeof g_about);
    b_jesc(g_about, label, sizeof g_about);
    b_cat(g_about, "\"}", sizeof g_about);
}

/* A row cut to one line, read whole: [title] over [body], with Copy. */
static void show_text(const char *title, const char *body, const char *copy)
{
    b_cpy(g_io, "{\"type\":\"ui.prompt\",\"id\":\"noop\",\"title\":\"", sizeof g_io);
    b_jesc(g_io, title, sizeof g_io);
    b_cat(g_io, "\",\"body\":\"", sizeof g_io);
    b_jesc(g_io, body, sizeof g_io);
    b_cat(g_io, "\",\"copy\":\"", sizeof g_io);
    b_jesc(g_io, copy, sizeof g_io);
    b_cat(g_io, "\",\"cancel\":\"Close\"}", sizeof g_io);
    say(g_io);
}

/* ── References ───────────────────────────────────────────────────────── */
/* A torrent is passed on as an @mention of its X6 (XPRS.md 7.5.2, 10.11),
 * which every chat draws and an XPRS app opens: @X6M9Q8 the torrent,
 * @X6M9Q8/FIELD-DAY/PHOTOS a folder, @X6M9Q8/PHOTOS/IMG-1-JPG a file as it
 * changes, @X6M9Q8-1F3A9C04B2E7 one version of a file. The core writes and
 * reads them (collection_ref.dart), so the rules for '-', '_', spaces and
 * accents live in one place. Never a website address. */

static char g_wait_ref[16];
static int g_follow_alone;            /* the follow being made is a private one */
static char g_ref_whole[72];       /* the whole address given, for the follow */

static void ask_kv(char *tag, const char *op, const char *const *kv, int n);

/* Offers the reference to [path] in the open torrent ('' the whole of it,
 * a folder ending in '/', else a file): asked of the core, then copied,
 * shown as a code to scan, or sent in a private message (l_share). */
static void share_link(const char *what, const char *path)
{
    if (what != g_link_what) b_cpy(g_link_what, what, sizeof g_link_what);
    if (path != g_link_path) {
        b_cpy(g_link_path, path, sizeof g_link_path);
        g_link_version = 0;
    }
    const char *kv[] = {"id", g_id, "path", g_link_path, "version", g_link_version ? "1" : "0"};
    ask_kv(g_wait_ref, "reference", kv, 3);
}

/* The core's reference came: the prompt. [exact] 0: another folder side
 * by side reads the same ("Field day", "field_day"), and it may open that. */
static void share_prompt(const char *link, int exact)
{
    b_cpy(g_link, link, sizeof g_link);
    b_cpy(g_io, "{\"type\":\"ui.prompt\",\"id\":\"l_share\",\"title\":\"Share ", sizeof g_io);
    b_jesc(g_io, g_link_what, sizeof g_io);
    b_cat(g_io, g_private ? "\",\"body\":\"Only people with access can open it.\\n\\n"
                          : "\",\"body\":\"Send it in a message, or paste it in Torrents on the other device.\\n\\n",
          sizeof g_io);
    unsigned lp = b_len(g_link_path);
    int file = lp && g_link_path[lp - 1] != '/';
    if (file)
        b_cat(g_io, g_link_version ? "Opens this version only.\\n\\n"
                                   : "Opens the latest version.\\n\\n",
              sizeof g_io);
    if (!exact)
        b_cat(g_io, "Another file has the same content and may open instead.\\n\\n", sizeof g_io);
    b_jesc(g_io, g_link, sizeof g_io);
    b_cat(g_io, "\",\"copy\":\"", sizeof g_io);
    b_jesc(g_io, g_link, sizeof g_io);
    b_cat(g_io, "\",\"qr\":\"", sizeof g_io);
    b_jesc(g_io, g_link, sizeof g_io);
    if (file)
        b_cat(g_io, g_link_version ? "\",\"chips\":[{\"label\":\"Latest version\",\"value\":\"live\"}]"
                                   : "\",\"chips\":[{\"label\":\"This version only\",\"value\":\"pin\"}]",
              sizeof g_io);
    else
        b_cat(g_io, "\"", sizeof g_io);
    b_cat(g_io, ",\"confirm\":\"Send\",\"cancel\":\"Close\"}", sizeof g_io);
    say(g_io);
}

/* The address sent to [who] in a private message (hal_xprs_post). */
static void send_link(const char *who)
{
    char j[1400] = "{\"to\":\"";
    b_jesc(j, who, sizeof j);
    b_cat(j, "\",\"text\":\"", sizeof j);
    if (g_link_what[0]) {
        b_cat(j, "\\\"", sizeof j);
        b_jesc(j, g_link_what, sizeof j);
        b_cat(j, "\\\" ", sizeof j);
    }
    /* With the @ of a mention: tapped in any chat, it opens (10.11). */
    b_cat(j, "@", sizeof j);
    b_jesc(j, g_link, sizeof j);
    /* Sealed for them (1), held until their key is here rather than sent
     * plain (2): a private torrent's link is nobody else's business. */
    b_cat(j, "\",\"want\":3}", sizeof j);
    char id[16];
    int32_t r = hal_xprs_post(j, b_len(j), id, sizeof id);
    char t[120] = "";
    if (r >= 1 && r <= 3) { b_cpy(t, "Sent to ", sizeof t); b_cat(t, who, sizeof t); }
    else if (r == 4) { b_cpy(t, "Goes to ", sizeof t); b_cat(t, who, sizeof t); b_cat(t, " when their key is available", sizeof t); }
    snack(t[0] ? t : r == -1 ? "Not sent: no key for this person yet"
                    : r == -3 ? "Not sent: their network does not accept encrypted messages"
                              : "Send failed");
}

/* ── The core ─────────────────────────────────────────────────────────── */

/* A request answered later: [tag] gets a new request tag, the request goes
 * with it ([n] keys and values in [kv]), and the answer comes as
 * {"ready":tag} on core.collections. */
static void ask_kv(char *tag, const char *op, const char *const *kv, int n)
{
    b_cpy(tag, "r", 16);
    b_num(tag, ++g_seq, 16);
    char req[3200] = "{\"op\":\"";
    b_cat(req, op, sizeof req);
    b_cat(req, "\",\"req\":\"", sizeof req);
    b_cat(req, tag, sizeof req);
    for (int i = 0; i < n; i++) {
        b_cat(req, "\",\"", sizeof req);
        b_cat(req, kv[2 * i], sizeof req);
        b_cat(req, "\":\"", sizeof req);
        b_jesc(req, kv[2 * i + 1], sizeof req);
    }
    b_cat(req, "\"}", sizeof req);
    if (hal_collections(req, b_len(req), 0, 0) != 0) { tag[0] = 0; snack("Request failed"); }
}

static void ask(char *tag, const char *op, const char *k1, const char *v1,
                const char *k2, const char *v2, const char *k3, const char *v3)
{
    const char *kv[6] = {k1, v1, k2, v2, k3, v3};
    int n = k3 ? 3 : k2 ? 2 : k1 ? 1 : 0;
    ask_kv(tag, op, kv, n);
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
        b_cpy(sub, "Paused until charging  \u00b7  ", sn);
        b_cat(sub, pct, sn);
        b_cat(sub, "% done", sn);
        unsigned w = b_atoi(pct);
        b_cpy(bar, "0.", bn);
        if (w < 10) b_cat(bar, "0", bn);
        b_num(bar, w > 99 ? 99 : w, bn);
        return 1;
    }
    if (b_eq(state, "queued")) {
        b_cpy(sub, "Queued", sn);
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
        b_cpy(sub, "Scanning folder  \u00b7  ", sn);
        b_cat(sub, files[0] ? files : "0", sn);
        b_cat(sub, " files", sn);
        if (b) {
            b_cat(sub, ", ", sn);
            b_size(sub, b, sn);
        }
        b_cpy(bar, "-1", bn);
        return 1;
    }
    if (b_eq(phase, "previews")) {
        char th[16] = "";
        o_get(j, "thumbs", th, sizeof th);
        b_cpy(sub, "Creating thumbnails  \u00b7  ", sn);
        b_cat(sub, th[0] ? th : "0", sn);
        b_cpy(bar, "-1", bn);
        return 1;
    }
    /* Short enough for a phone in portrait: the percentage must show. */
    b_cpy(sub, pct, sn);
    b_cat(sub, "%  \u00b7  ", sn);
    b_cat(sub, done, sn);
    b_cat(sub, " of ", sn);
    b_cat(sub, files, sn);
    b_cat(sub, b_eq(kind, "create") ? " files indexed" : " added", sn);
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
    /* Every host makes torrents: the host's own picker reaches the folders
     * a phone can share too (it asks for the access it needs). */
    hidden("new_coll", 0);
    static const char *roles[] = {"own", "kept", "followed"};
    static const char *titles[] = {"My torrents", "Kept copies", "Following"};
    b_cpy(g_io, "{\"type\":\"ui.people.set\",\"field\":\"colls\",\"sections\":[", sizeof g_io);
    int sec = 0;
    for (int r = 0; r < 3; r++) {
        int any = 0;
        unsigned i = 0;
        if (r == 0 && g_wait_create[0]) {
            /* Asked to make one, not made yet: on the list at once, so
             * nobody thinks nothing happened. */
            b_cat(g_io, "{\"title\":\"My torrents\",\"items\":[{\"icon\":\"hub\",\"tint\":\"teal\","
                        "\"id\":\"making\",\"title\":\"", sizeof g_io);
            b_jesc(g_io, g_making, sizeof g_io);
            b_cat(g_io, "\",\"subtitle\":\"Preparing\",\"progress\":-1}", sizeof g_io);
            sec++;
            any = 1;
        }
        for (const char *p = a_first(g_list); p; p = a_next(p), i++) {
            char role[12], name[96], id[80], holder[16], files[12], news[12], priv[8] = "", bytes[24] = "";
            o_get(p, "role", role, sizeof role);
            if (!b_eq(role, roles[r])) continue;
            if (b_len(g_io) + 1600 > sizeof g_io) break;
            o_get(p, "private", priv, sizeof priv);
            o_get(p, "name", name, sizeof name);
            o_get(p, "id", id, sizeof id);
            o_get(p, "holder", holder, sizeof holder);
            o_get(p, "files", files, sizeof files);
            o_get(p, "bytes", bytes, sizeof bytes);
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
            char icon[32], tint[16];
            look_of(id, role, icon, sizeof icon, tint, sizeof tint);
            b_cat(g_io, "{\"icon\":\"", sizeof g_io);
            b_cat(g_io, icon, sizeof g_io);
            b_cat(g_io, "\",\"tint\":\"", sizeof g_io);
            b_cat(g_io, tint, sizeof g_io);
            b_cat(g_io, "\",\"chevron\":true,\"id\":\"", sizeof g_io);
            b_num(g_io, i, sizeof g_io);
            b_cat(g_io, "\",\"title\":\"", sizeof g_io);
            if (name[0]) b_jesc(g_io, name, sizeof g_io);
            else if (holder[0]) { b_cat(g_io, "A torrent from ", sizeof g_io); b_jesc(g_io, holder, sizeof g_io); }
            else if (!b_eq(role, "own")) { b_cat(g_io, "@", sizeof g_io); b_jesc(g_io, id, sizeof g_io); }
            else b_cat(g_io, "Being created", sizeof g_io);
            b_cat(g_io, "\",\"subtitle\":\"", sizeof g_io);
            /* Who holds it and who sees it, after what it holds. */
            char tail[80] = "";
            if (holder[0]) { b_cat(tail, "from ", sizeof tail); b_cat(tail, holder, sizeof tail); }
            if (b_eq(priv, "true")) b_cat(tail, tail[0] ? "  \u00b7  private" : "private", sizeof tail);
            char jsub[120], jbar[8];
            if (job_of(p, jsub, sizeof jsub, jbar, sizeof jbar)) {
                b_jesc(g_io, jsub, sizeof g_io);
                b_cat(g_io, "\",\"progress\":", sizeof g_io);
                b_cat(g_io, jbar, sizeof g_io);
                b_cat(g_io, ",\"buttons\":[{\"icon\":\"close\",\"action\":\"j_cancel\",\"tip\":\"Stop\"}],\"detail\":\"", sizeof g_io);
                b_jesc(g_io, tail, sizeof g_io);
            } else {
                char sub[200] = "";
                if (b_atoi(files)) {
                    b_files(sub, files, sizeof sub);
                    if (bytes[0]) { b_cat(sub, "  \u00b7  ", sizeof sub); b_size(sub, b_atoll(bytes), sizeof sub); }
                }
                if (tail[0]) { if (sub[0]) b_cat(sub, "  \u00b7  ", sizeof sub); b_cat(sub, tail, sizeof sub); }
                b_jesc(g_io, sub, sizeof g_io);
            }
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
/* The open torrent's row in the list, or 0. */
static const char *open_row(void)
{
    for (const char *q = a_first(g_list); q; q = a_next(q)) {
        char id[80];
        o_get(q, "id", id, sizeof id);
        if (b_eq(id, g_id)) return q;
    }
    return 0;
}

static const char *coll_title(void);
static int g_closed;               /* the holder has not let this person in */
static void coll_info(void)
{
    const char *p = open_row();
    char v[24] = "", files[12] = "", bytes[24] = "", mode[12] = "", check[12] = "", news[12] = "",
         alone[8] = "", hosted[24] = "", kept_for[20] = "", keeping[8] = "";
    char members[12] = "", priv[8] = "", asked_n[12] = "";
    if (p) {
        /* Opened by an address, its name comes with the list. */
        char nm[96] = "";
        if (o_get(p, "name", nm, sizeof nm) && nm[0] && !b_eq(nm, g_name)) {
            b_cpy(g_name, nm, sizeof g_name);
            if (g_screen == SC_COLL) nav(coll_title());
        }
        o_get(p, "private", priv, sizeof priv);
        o_get(p, "members", members, sizeof members);
        o_get(p, "askedToSee", asked_n, sizeof asked_n);
        o_get(p, "keeping", keeping, sizeof keeping);
        o_get(p, "changed", v, sizeof v);
        o_get(p, "files", files, sizeof files);
        o_get(p, "bytes", bytes, sizeof bytes);
        o_get(p, "mode", mode, sizeof mode);
        o_get(p, "alone", alone, sizeof alone);
        o_get(p, "hosted", hosted, sizeof hosted);
        o_get(p, "keptFor", kept_for, sizeof kept_for);
        o_get(p, "check", check, sizeof check);
        o_get(p, "news", news, sizeof news);
        /* The top level holds what the torrent does. */
        b_cpy(g_lvl_files[0], files, sizeof g_lvl_files[0]);
        b_cpy(g_lvl_bytes[0], bytes, sizeof g_lvl_bytes[0]);
    }
    look_of(g_id, g_role, g_look_icon, sizeof g_look_icon, g_look_tint, sizeof g_look_tint);
    g_private = b_eq(priv, "true");
    g_alone = b_eq(alone, "true");
    g_closed = b_eq(check, "closed");
    int own = b_eq(g_role, "own"), local = own || b_eq(g_role, "kept");
    about_begin();
    char holds[80] = "";
    if (b_atoi(files)) b_files(holds, files, sizeof holds);
    about("description", "Files", holds);
    char size[40] = "";
    if (bytes[0]) b_size(size, b_atoll(bytes), sizeof size);
    about("inventory_2", "Size", size);
    char ver[40] = "", day[24];
    b_date(day, b_atoll(v), sizeof day);
    if (day[0]) { b_cpy(ver, "Updated ", sizeof ver); b_cat(ver, day, sizeof ver); }
    about("history", "Version", ver);
    about("smartphone", "Owner", own ? "This device" : "");
    about("cell_tower", "Held by", own ? "" : g_holder);
    char seen[160] = "";
    if (g_private && own) {
        b_cpy(seen, "Private  \u00b7  you and ", sizeof seen);
        b_cat(seen, members[0] ? members : "0", sizeof seen);
        b_cat(seen, " people with access", sizeof seen);
        if (b_atoi(asked_n)) {
            b_cat(seen, "  \u00b7  pending requests: ", sizeof seen);
            b_cat(seen, asked_n, sizeof seen);
        }
    } else if (g_private) {
        b_cpy(seen, "Private", sizeof seen);
    } else {
        b_cpy(seen, "Public", sizeof seen);
    }
    about(g_private ? "lock" : "public",
          "Visibility", seen);
    about("download", "Kept", b_eq(g_role, "kept") ? "Full copy on this device"
                     : b_eq(keeping, "true") ? "Full copy downloading" : "");
    char shares[80] = "";
    if (kept_for[0]) {
        b_cpy(shares, "Full copy kept for ", sizeof shares);
        b_cat(shares, kept_for, sizeof shares);
    } else if (g_alone) {
        b_cpy(shares, "Followed privately: nothing is shared", sizeof shares);
    } else if (b_atoll(hosted) > 0) {
        b_size(shares, b_atoll(hosted), sizeof shares);
        b_cat(shares, " kept here for others", sizeof shares);
    }
    about(g_alone ? "visibility_off" : "cloud_upload", "Sharing", shares);
    about("notifications", "New files", b_atoi(news) ? news : "");
    about("tune", "Downloads", b_eq(mode, "wifi") ? "Wi-Fi only" : b_eq(mode, "any") ? "Any network"
                     : mode[0] ? "Notify only" : "");
    about("check_circle", "Signatures", b_eq(check, "ok") ? "Verified"
                     : b_eq(check, "broken") ? "Invalid signature: downloads stopped"
                     : b_eq(check, "disputed") ? "Two owners use this short name. Ask for the full address" : "");
    about("lock", "Access", b_eq(check, "closed") ? "Waiting for the owner to grant access" : "");
    about("hub", "Torrent ID", g_id);
    /* Names in its folders a torrent does not accept (letters, digits,
     * spaces and a few signs; collection_names.dart): left out. A row of
     * its own: a tap shows which and why. */
    char left[12] = "";
    if (p && own) o_get(p, "left", left, sizeof left);
    g_left_text[0] = 0;
    if (b_atoi(left) && b_len(g_about) + 300 < sizeof g_about) {
        for (const char *q = a_first(o_arr(p, "leftSome")); q; q = a_next(q)) {
            if (*q != '"') continue;
            /* The string element, read as the value of a one-key object. */
            const char *e = q + 1;
            while (*e && *e != '"') e += (*e == '\\' && e[1]) ? 2 : 1;
            char wrap[700] = "{\"s\":", one[600];
            unsigned n = (unsigned)(e - q) + 1;
            if (n + 8 > sizeof wrap) continue;
            unsigned w = b_len(wrap);
            for (unsigned i = 0; i < n; i++) wrap[w + i] = q[i];
            wrap[w + n] = '}';
            wrap[w + n + 1] = 0;
            if (o_get(wrap, "s", one, sizeof one) && b_len(g_left_text) + b_len(one) + 8 < sizeof g_left_text) {
                b_cat(g_left_text, "\u2022 ", sizeof g_left_text);
                b_cat(g_left_text, one, sizeof g_left_text);
                b_cat(g_left_text, "\n", sizeof g_left_text);
            }
        }
        if (g_about_n++) b_cat(g_about, ",", sizeof g_about);
        b_cat(g_about, "{\"icon\":\"block\",\"tint\":\"orange\",\"id\":\"left\",\"title\":\"", sizeof g_about);
        b_cat(g_about, left, sizeof g_about);
        b_cat(g_about, b_atoi(left) == 1 ? " file skipped" : " files skipped", sizeof g_about);
        b_cat(g_about, "\",\"subtitle\":\"Unsupported names. Tap for the list\",\"chevron\":true}", sizeof g_about);
    }
    hidden("c_add", !own);
    hidden("c_rescan", !own);
    hidden("c_who", !own);
    hidden("c_submit", own);
    hidden("c_mods", !own || g_private);
    hidden("c_people", !own || !g_private);
    hidden("c_keep", !b_eq(g_role, "followed") || b_eq(keeping, "true"));
    hidden("c_ask", own);
    hidden("c_notify", own);
    hidden("c_wifi", own || g_private);
    hidden("c_any", own || g_private);
    hidden("c_unfollow", own);
    hidden("c_alone", own || g_private || g_alone || kept_for[0]);
    hidden("c_unalone", own || g_private || !g_alone);
    hidden("c_copies", g_private);
    hidden("c_forget", !own);
    hidden("c_search", !local && !b_atoi(files));
}

#define SRC_MAX 12
static char g_src[SRC_MAX][600];    /* the folders the Details list, by row */
static unsigned g_src_n;
static void folder_text(char *out, const char *under, unsigned cap);

/* The open torrent's Details: what it is, then its link and its look. */
static void draw_details(void)
{
    coll_info();
    b_cpy(g_io, "{\"type\":\"ui.people.set\",\"field\":\"d_list\",\"sections\":[{\"title\":\"\",\"items\":[", sizeof g_io);
    b_cat(g_io, "{\"id\":\"head\",\"icon\":\"", sizeof g_io);
    b_cat(g_io, g_look_icon, sizeof g_io);
    b_cat(g_io, "\",\"tint\":\"", sizeof g_io);
    b_cat(g_io, g_look_tint, sizeof g_io);
    b_cat(g_io, "\",\"title\":\"", sizeof g_io);
    b_jesc(g_io, g_name[0] ? g_name : "A torrent", sizeof g_io);
    b_cat(g_io, "\",\"subtitle\":\"", sizeof g_io);
    b_cat(g_io, b_eq(g_role, "own") ? "My torrent" : b_eq(g_role, "kept") ? "Kept copy" : "Following", sizeof g_io);
    if (g_private) b_cat(g_io, "  \u00b7  private", sizeof g_io);
    b_cat(g_io, "\"}]},{\"title\":\"About\",\"items\":[", sizeof g_io);
    b_cat(g_io, g_about, sizeof g_io);
    if (b_eq(g_role, "own")) {
        b_cat(g_io, "]},{\"title\":\"Visibility\",\"items\":[{\"id\":\"who\",\"icon\":\"", sizeof g_io);
        b_cat(g_io, g_private ? "lock" : "public", sizeof g_io);
        b_cat(g_io, "\",\"tint\":\"", sizeof g_io);
        b_cat(g_io, g_private ? "orange" : "green", sizeof g_io);
        b_cat(g_io, g_private ? "\",\"title\":\"Private\",\"subtitle\":\"Only people and groups with access\""
                              : "\",\"title\":\"Public\",\"subtitle\":\"Anyone can find and open it\"", sizeof g_io);
        b_cat(g_io, ",\"chevron\":true}", sizeof g_io);
        /* Where its files come from on this device: what Add files and a
         * new torrent named, and what Refresh looks at again. */
        char req[160] = "{\"op\":\"sources\",\"id\":\"";
        b_jesc(req, g_id, sizeof req);
        b_cat(req, "\"}", sizeof req);
        static char src[4096];
        int n = hal_collections(req, b_len(req), src, sizeof src - 1);
        src[n > 0 ? n : 0] = 0;
        const char *q = a_first(src);
        if (q) {
            b_cat(g_io, "]},{\"title\":\"Source folders\",\"items\":[", sizeof g_io);
            unsigned i = 0;
            for (; q && b_len(g_io) + 1400 < sizeof g_io; q = a_next(q), i = i + 1) {
                char disk[600] = "", at[512] = "", f[520];
                o_get(q, "disk", disk, sizeof disk);
                o_get(q, "at", at, sizeof at);
                if (i) b_cat(g_io, ",", sizeof g_io);
                b_cat(g_io, "{\"id\":\"src:", sizeof g_io);
                b_num(g_io, i, sizeof g_io);
                b_cat(g_io, "\",\"icon\":\"folder\",\"tint\":\"grey\",\"title\":\"", sizeof g_io);
                b_jesc(g_io, disk, sizeof g_io);
                b_cat(g_io, "\",\"subtitle\":\"", sizeof g_io);
                if (at[0]) {
                    folder_text(f, at, sizeof f);
                    b_cat(g_io, "Added to ", sizeof g_io);
                    b_jesc(g_io, f, sizeof g_io);
                } else {
                    b_cat(g_io, "Added to the top level", sizeof g_io);
                }
                b_cat(g_io, "\"}", sizeof g_io);
                if (i < SRC_MAX) b_cpy(g_src[i], disk, sizeof g_src[0]);
            }
            g_src_n = i;
        }
    }
    char link[40] = "@";
    b_cat(link, g_id, sizeof link);
    upper(link);
    b_cat(g_io, "]},{\"title\":\"Reference\",\"items\":[{\"id\":\"lnk\",\"icon\":\"link\",\"tint\":\"blue\",\"title\":\"", sizeof g_io);
    b_jesc(g_io, link, sizeof g_io);
    b_cat(g_io, "\",\"subtitle\":\"", sizeof g_io);
    b_cat(g_io, g_private ? "For people with access" : "Anyone with the address can open it", sizeof g_io);
    b_cat(g_io, "\",\"buttons\":[{\"icon\":\"share\",\"action\":\"c_link\",\"tip\":\"Share\"}]}", sizeof g_io);
    if (!g_private)
        b_cat(g_io, ",{\"id\":\"copies\",\"icon\":\"devices\",\"tint\":\"green\",\"title\":\"Copies\","
                    "\"subtitle\":\"The devices that have it\",\"chevron\":true}", sizeof g_io);
    b_cat(g_io, "]},"
                "{\"title\":\"On this device\",\"items\":[{\"id\":\"look\",\"icon\":\"", sizeof g_io);
    b_cat(g_io, g_look_icon, sizeof g_io);
    b_cat(g_io, "\",\"tint\":\"", sizeof g_io);
    b_cat(g_io, g_look_tint, sizeof g_io);
    b_cat(g_io, "\",\"title\":\"Icon and colour\",\"subtitle\":\"Shown in your list\",\"chevron\":true}]}]}", sizeof g_io);
    say(g_io);
}

/* One row of a list: id, icon, colour, title and what is under it. */
static void row(int *n, const char *id, const char *icon, const char *tint, const char *title,
                const char *under, const char *more)
{
    if ((*n)++) b_cat(g_io, ",", sizeof g_io);
    b_cat(g_io, "{\"id\":\"", sizeof g_io);
    b_jesc(g_io, id, sizeof g_io);
    b_cat(g_io, "\",\"icon\":\"", sizeof g_io);
    b_cat(g_io, icon, sizeof g_io);
    b_cat(g_io, "\",\"tint\":\"", sizeof g_io);
    b_cat(g_io, tint, sizeof g_io);
    b_cat(g_io, "\",\"title\":\"", sizeof g_io);
    b_jesc(g_io, title, sizeof g_io);
    b_cat(g_io, "\",\"subtitle\":\"", sizeof g_io);
    b_jesc(g_io, under, sizeof g_io);
    b_cat(g_io, "\"", sizeof g_io);
    b_cat(g_io, more, sizeof g_io);
    b_cat(g_io, "}", sizeof g_io);
}

/* The copies of the open torrent: this device, then every device known to
 * have it, whole or how much of it. */
static char g_copies[8192];
static void draw_copies(void)
{
    int n = 0, whole_n = 0;
    char of[12] = "", w[8] = "", f[12] = "", under[160];
    o_get(g_copies, "of", of, sizeof of);
    const char *h = wapp_ai__get(g_copies, g_copies + b_len(g_copies), "here");
    if (h) { o_get(h, "whole", w, sizeof w); o_get(h, "files", f, sizeof f); }
    int own = b_eq(g_role, "own");
    b_cpy(g_io, "{\"type\":\"ui.people.set\",\"field\":\"k_list\",\"sections\":[{\"title\":\"This device\",\"items\":[", sizeof g_io);
    if (own || b_eq(w, "true")) { b_cpy(under, "Full copy", sizeof under); whole_n = 1; }
    else if (g_alone) b_cpy(under, "Followed privately: not shared", sizeof under);
    else { b_cpy(under, f[0] ? f : "0", sizeof under); b_cat(under, " of ", sizeof under); b_cat(under, of[0] ? of : "?", sizeof under); b_cat(under, " files", sizeof under); }
    row(&n, "here", "smartphone", "blue", "This device", under, "");
    b_cat(g_io, "]},{\"title\":\"Other devices\",\"items\":[", sizeof g_io);
    n = 0;
    for (const char *q = a_first(o_arr(g_copies, "rows")); q && b_len(g_io) + 700 < sizeof g_io; q = a_next(q)) {
        char call[16] = "", away[8] = "", answer[8] = "";
        w[0] = 0; f[0] = 0;
        o_get(q, "call", call, sizeof call);
        o_get(q, "whole", w, sizeof w);
        o_get(q, "files", f, sizeof f);
        o_get(q, "away", away, sizeof away);
        o_get(q, "answer", answer, sizeof answer);
        const char *tint = "grey";
        if (b_eq(w, "true")) { b_cpy(under, "Full copy", sizeof under); tint = "green"; whole_n = whole_n + 1; }
        else if (f[0] && !b_eq(f, "0")) {
            b_cpy(under, f, sizeof under); b_cat(under, " of ", sizeof under);
            b_cat(under, of[0] ? of : "?", sizeof under); b_cat(under, " files", sizeof under);
            tint = "blue";
        }
        else if (b_eq(answer, "403")) b_cpy(under, "Its owner has not allowed you to keep torrents there", sizeof under);
        else if (b_eq(answer, "429")) b_cpy(under, "Not enough space for you there", sizeof under);
        else if (b_eq(answer, "202")) b_cpy(under, "Accepted. It is downloading", sizeof under);
        else if (b_eq(answer, "0")) b_cpy(under, "Asked. Waiting for its answer", sizeof under);
        else b_cpy(under, b_eq(away, "true") ? "Not reachable now" : "Nothing of it yet", sizeof under);
        int asked = answer[0] && !b_eq(answer, "403") && !b_eq(answer, "429");
        row(&n, call, "dns", tint, call, under,
            asked ? ",\"buttons\":[{\"icon\":\"close\",\"action\":\"k_drop\",\"tip\":\"Stop keeping it there\"}]" : "");
    }
    if (g_wait_copies[0]) {
        /* What is known already stands; the devices are still being asked. */
        row(&n, "none", "hourglass_empty", "amber", "Looking for copies", "The devices that have it are asked",
            ",\"progress\":-1");
        b_cat(g_io, "]}]}", sizeof g_io);
        say(g_io);
        return;
    }
    if (!n) row(&n, "none", "info", "grey", own ? "No other device has it yet" : "No other device was found",
                "Everyone who follows it shares part of it", "");
    b_cat(g_io, "]},{\"title\":\"\",\"items\":[", sizeof g_io);
    n = 0;
    char t[60] = "";
    b_num(t, (unsigned)whole_n, sizeof t);
    b_cat(t, whole_n == 1 ? " full copy" : " full copies", sizeof t);
    row(&n, "sum", whole_n > 1 ? "check_circle" : "warning", whole_n > 1 ? "green" : "orange", t,
        whole_n > 1 ? "It stays available when one device is gone" : "If that device is lost, so is the torrent", "");
    b_cat(g_io, "]}]}", sizeof g_io);
    say(g_io);
}

static void open_copies(void)
{
    g_screen = SC_COPIES;
    open_screen("Copies", "Copies");
    hidden("k_add", !b_eq(g_role, "own"));
    g_copies[0] = 0;
    ask(g_wait_copies, "copies", "id", g_id, 0, 0, 0, 0);
    draw_copies();
}

/* What this device gives to others, and whose torrents it keeps whole. */
static char g_sharing[8192];
static void draw_sharing(const char *k, const char *v, const char *k2, const char *v2)
{
    char req[200] = "{\"op\":\"sharing\"", mb[12] = "", used[24] = "", on[8] = "", under[160], b[40];
    if (k) { b_cat(req, ",\"", sizeof req); b_cat(req, k, sizeof req); b_cat(req, "\":\"", sizeof req); b_jesc(req, v, sizeof req); b_cat(req, "\"", sizeof req); }
    if (k2) { b_cat(req, ",\"", sizeof req); b_cat(req, k2, sizeof req); b_cat(req, "\":\"", sizeof req); b_jesc(req, v2, sizeof req); b_cat(req, "\"", sizeof req); }
    b_cat(req, "}", sizeof req);
    int got = hal_collections(req, b_len(req), g_sharing, sizeof g_sharing - 1);
    g_sharing[got > 0 ? got : 0] = 0;
    o_get(g_sharing, "mb", mb, sizeof mb);
    o_get(g_sharing, "used", used, sizeof used);
    o_get(g_sharing, "on", on, sizeof on);
    int yes = !b_eq(on, "false"), n = 0;
    b_cpy(g_io, "{\"type\":\"ui.people.set\",\"field\":\"h_list\",\"sections\":[{\"title\":\"What you follow\",\"items\":[", sizeof g_io);
    row(&n, "on", yes ? "toggle_on" : "toggle_off", yes ? "green" : "grey", "Share what you follow",
        yes ? "On Wi-Fi, others can get it from this device" : "Off", "");
    b[0] = 0;
    b_size(b, (long long)b_atoi(mb) * 1000000, sizeof b);
    b_cpy(under, "Space for files of torrents you follow. Used now: ", sizeof under);
    char u[40]; b_size(u, b_atoll(used), sizeof u);
    b_cat(under, u, sizeof under);
    row(&n, "mb", "storage", "blue", b, under, ",\"chevron\":true");
    b_cat(g_io, "]},{\"title\":\"People who can keep torrents here\",\"items\":[", sizeof g_io);
    n = 0;
    for (const char *q = a_first(o_arr(g_sharing, "allowed")); q && b_len(g_io) + 600 < sizeof g_io; q = a_next(q)) {
        char call[20] = "", bytes[24] = "";
        o_get(q, "call", call, sizeof call);
        o_get(q, "bytes", bytes, sizeof bytes);
        b[0] = 0;
        b_size(b, b_atoll(bytes), sizeof b);
        b_cpy(under, "Up to ", sizeof under); b_cat(under, b, sizeof under);
        row(&n, call, "person", "blue", call, under, ",\"buttons\":[{\"icon\":\"close\",\"action\":\"h_remove\",\"tip\":\"Remove\"}]");
    }
    if (!n) row(&n, "nobody", "info", "grey", "Nobody", "Add a person to keep full copies of their torrents on this device", "");
    n = 0;
    for (const char *q = a_first(o_arr(g_sharing, "kept")); q && b_len(g_io) + 600 < sizeof g_io; q = a_next(q)) {
        char name[100] = "", who[20] = "", bytes[24] = "";
        if (!n) b_cat(g_io, "]},{\"title\":\"Kept for others\",\"items\":[", sizeof g_io);
        o_get(q, "name", name, sizeof name);
        o_get(q, "for", who, sizeof who);
        o_get(q, "bytes", bytes, sizeof bytes);
        b[0] = 0;
        b_size(b, b_atoll(bytes), sizeof b);
        b_cpy(under, "For ", sizeof under); b_cat(under, who, sizeof under);
        b_cat(under, "  \u00b7  ", sizeof under); b_cat(under, b, sizeof under);
        row(&n, "kept", "folder", "green", name[0] ? name : "A torrent", under, "");
    }
    b_cat(g_io, "]}]}", sizeof g_io);
    say(g_io);
}

/* Icon and colour of the open torrent, on this device. */
static void draw_look(void)
{
    look_of(g_id, g_role, g_look_icon, sizeof g_look_icon, g_look_tint, sizeof g_look_tint);
    b_cpy(g_io, "{\"type\":\"ui.people.set\",\"field\":\"lk_list\",\"sections\":[{\"title\":\"Icon\",\"items\":[", sizeof g_io);
    for (int i = 0; LOOK_ICONS[i][0]; i++) {
        if (i) b_cat(g_io, ",", sizeof g_io);
        b_cat(g_io, "{\"id\":\"i:", sizeof g_io);
        b_cat(g_io, LOOK_ICONS[i][0], sizeof g_io);
        b_cat(g_io, "\",\"icon\":\"", sizeof g_io);
        b_cat(g_io, LOOK_ICONS[i][0], sizeof g_io);
        b_cat(g_io, "\",\"tint\":\"", sizeof g_io);
        b_cat(g_io, g_look_tint, sizeof g_io);
        b_cat(g_io, "\",\"title\":\"", sizeof g_io);
        b_cat(g_io, LOOK_ICONS[i][1], sizeof g_io);
        b_cat(g_io, b_eq(LOOK_ICONS[i][0], g_look_icon) ? "\",\"tags\":[\"chosen\"]}" : "\"}", sizeof g_io);
    }
    b_cat(g_io, ",{\"id\":\"reset\",\"icon\":\"restart_alt\",\"tint\":\"grey\",\"title\":\"Reset\"}", sizeof g_io);
    b_cat(g_io, "]},{\"title\":\"Colour\",\"items\":[", sizeof g_io);
    for (int i = 0; LOOK_TINTS[i][0]; i++) {
        if (i) b_cat(g_io, ",", sizeof g_io);
        b_cat(g_io, "{\"id\":\"t:", sizeof g_io);
        b_cat(g_io, LOOK_TINTS[i][0], sizeof g_io);
        b_cat(g_io, "\",\"icon\":\"", sizeof g_io);
        b_cat(g_io, g_look_icon, sizeof g_io);
        b_cat(g_io, "\",\"tint\":\"", sizeof g_io);
        b_cat(g_io, LOOK_TINTS[i][0], sizeof g_io);
        b_cat(g_io, "\",\"title\":\"", sizeof g_io);
        b_cat(g_io, LOOK_TINTS[i][1], sizeof g_io);
        b_cat(g_io, b_eq(LOOK_TINTS[i][0], g_look_tint) ? "\",\"tags\":[\"chosen\"]}" : "\"}", sizeof g_io);
    }
    b_cat(g_io, ",{\"id\":\"reset\",\"icon\":\"restart_alt\",\"tint\":\"grey\",\"title\":\"Reset\"}]}]}", sizeof g_io);
    say(g_io);
}

/* The open torrent's look set to [icon] or [tint] (0 keeps the other). */
static void set_look(const char *icon, const char *tint)
{
    char key[100] = "look:", v[64] = "";
    b_cat(key, g_id, sizeof key);
    b_cpy(v, icon ? icon : g_look_icon, sizeof v);
    b_cat(v, " ", sizeof v);
    b_cat(v, tint ? tint : g_look_tint, sizeof v);
    hal_kv_set(key, b_len(key), v, b_len(v));
}

static const char *coll_title(void);

/* Draws the last browse or search answer: folders, then files. */
static int g_found;              /* g_res is a search's answer */
/* How far the download [dl] of a file is ({"state","percent","speed",
 * "from"}), as people read it into [sub] and as a bar into [bar] ("" when
 * nothing moves); 0 when it is not being downloaded and was not. */
static int dl_text(const char *dl, char *sub, unsigned sn, char *bar, unsigned bn)
{
    char st[16] = "", pct[8] = "", sp[16] = "", from[8] = "", dir[8] = "";
    sub[0] = 0;
    bar[0] = 0;
    if (!dl || *dl != '{') return 0;
    o_get(dl, "state", st, sizeof st);
    o_get(dl, "percent", pct, sizeof pct);
    o_get(dl, "speed", sp, sizeof sp);
    o_get(dl, "from", from, sizeof from);
    o_get(dl, "direct", dir, sizeof dir);
    if (b_eq(st, "done")) { b_cpy(sub, "On this device", sn); return 1; }
    if (b_eq(st, "failed")) { b_cpy(sub, "Storage error", sn); return 1; }
    if (b_eq(st, "checking")) {
        b_cpy(sub, "Verifying", sn);
        b_cpy(bar, "-1", bn);
        return 1;
    }
    unsigned v = b_atoi(pct);
    if (b_eq(st, "loading")) {
        b_cpy(sub, pct, sn);
        b_cat(sub, "%", sn);
        if (b_atoll(sp)) { b_cat(sub, "  \u00b7  ", sn); b_size(sub, b_atoll(sp), sn); b_cat(sub, "/s", sn); }
        if (b_atoi(from)) {
            b_cat(sub, "  \u00b7  ", sn);
            b_cat(sub, from, sn);
            b_cat(sub, b_atoi(from) == 1 ? " source" : " sources", sn);
            if (b_atoi(dir)) {
                b_cat(sub, ", ", sn);
                b_cat(sub, dir, sn);
                b_cat(sub, " direct", sn);
            }
        }
    } else {
        /* Whoever has it said something: it is being woken, its owner is asked,
         * or it is not reached. The core says it in words. */
        char words[64] = "";
        if (b_eq(st, "finding")) o_get(dl, "words", words, sizeof words);
        if (words[0] >= 'a' && words[0] <= 'z') words[0] = (char)(words[0] - 32);
        b_cpy(sub, b_eq(st, "paused") ? "Paused" : !b_eq(st, "finding") ? "Queued"
                   : words[0] ? words : "Finding sources", sn);
        if (v) { b_cat(sub, "  \u00b7  ", sn); b_cat(sub, pct, sn); b_cat(sub, "%", sn); }
    }
    b_cpy(bar, v >= 100 ? "1" : "0.", bn);
    if (v < 100) {
        if (v < 10) b_cat(bar, "0", bn);
        b_num(bar, v, bn);
    }
    return 1;
}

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
            b_cat(g_io, "{\"title\":\"In progress\",\"items\":[{\"icon\":\"hourglass_empty\",\"tint\":\"teal\",\"id\":\"job\","
                        "\"title\":\"Indexing\",\"subtitle\":\"", sizeof g_io);
            b_jesc(g_io, jsub, sizeof g_io);
            b_cat(g_io, "\",\"progress\":", sizeof g_io);
            b_cat(g_io, jbar, sizeof g_io);
            b_cat(g_io, ",\"buttons\":[{\"icon\":\"close\",\"action\":\"c_cancel\",\"tip\":\"Stop\"}]}]}", sizeof g_io);
            sec++;
        }
    }
    if (g_asked && !g_prefix[0] && !g_found) {
        if (sec) b_cat(g_io, ",", sizeof g_io);
        b_cat(g_io, "{\"title\":\"Invitations\",\"items\":[{\"icon\":\"groups\",\"tint\":\"teal\",\"id\":\"ask\","
                    "\"title\":\"Moderate this torrent\",\"subtitle\":\"Review and approve submitted files\","
                    "\"buttons\":[{\"icon\":\"check\",\"action\":\"o_yes\",\"tip\":\"Accept\"},"
                    "{\"icon\":\"close\",\"action\":\"o_no\",\"tip\":\"Decline\"}]}]}", sizeof g_io);
        sec++;
    }
    if (a_first(g_subs)) {
        if (sec) b_cat(g_io, ",", sizeof g_io);
        b_cat(g_io, "{\"title\":\"Submissions\",\"items\":[", sizeof g_io);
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
            /* Accepted: its file is on its way, and it leaves the list when it
             * is in the torrent. */
            char taking[8] = "", pc[8] = "";
            o_get(p, "taking", taking, sizeof taking);
            o_get(p, "percent", pc, sizeof pc);
            if (b_eq(taking, "true")) {
                if (!pc[0]) b_cpy(pc, "0", sizeof pc);
                b_cat(g_io, "  \u00b7  accepted, downloading ", sizeof g_io);
                b_cat(g_io, pc, sizeof g_io);
                b_cat(g_io, "%\",\"progress\":", sizeof g_io);
                b_cat(g_io, pc, sizeof g_io);
                b_cat(g_io, ",\"buttons\":[{\"icon\":\"close\",\"action\":\"s_refuse\",\"tip\":\"Cancel\"}]}", sizeof g_io);
                continue;
            }
            b_cat(g_io, "\",\"buttons\":[{\"icon\":\"check\",\"action\":\"s_accept\",\"tip\":\"Accept\"},"
                        "{\"icon\":\"close\",\"action\":\"s_refuse\",\"tip\":\"Refuse\"}]}", sizeof g_io);
        }
        b_cat(g_io, "]}", sizeof g_io);
        sec++;
    }
    /* The level opened: what it holds and weighs, with its link (and, at
     * the top, the torrent's details). */
    if (!g_found) {
        const char *lf = g_lvl_files[g_depth], *lb = g_lvl_bytes[g_depth];
        char sub[200] = "";
        if (b_atoi(lf)) b_files(sub, lf, sizeof sub);
        if (lb[0] && b_atoll(lb)) { if (sub[0]) b_cat(sub, "  \u00b7  ", sizeof sub); b_size(sub, b_atoll(lb), sizeof sub); }
        if (!g_depth && !b_eq(g_role, "own") && g_holder[0]) {
            if (sub[0]) b_cat(sub, "  \u00b7  ", sizeof sub);
            b_cat(sub, "from ", sizeof sub);
            b_cat(sub, g_holder, sizeof sub);
        }
        if (!g_depth && g_private) b_cat(sub, sub[0] ? "  \u00b7  private" : "private", sizeof sub);
        if (sec) b_cat(g_io, ",", sizeof g_io);
        b_cat(g_io, "{\"title\":\"\",\"items\":[{\"id\":\"here\",\"icon\":\"", sizeof g_io);
        b_cat(g_io, g_depth ? "folder" : g_look_icon, sizeof g_io);
        b_cat(g_io, "\",\"tint\":\"", sizeof g_io);
        b_cat(g_io, g_depth ? "amber" : g_look_tint, sizeof g_io);
        b_cat(g_io, "\",\"title\":\"", sizeof g_io);
        b_jesc(g_io, coll_title(), sizeof g_io);
        b_cat(g_io, "\",\"subtitle\":\"", sizeof g_io);
        b_jesc(g_io, sub, sizeof g_io);
        b_cat(g_io, "\",\"buttons\":[{\"icon\":\"link\",\"action\":\"c_link\",\"tip\":\"Copy link\"}", sizeof g_io);
        if (!b_eq(g_role, "own") && !g_private && b_atoi(lf))
            b_cat(g_io, g_depth ? ",{\"icon\":\"download\",\"action\":\"c_get\",\"tip\":\"Download folder\"}"
                                : ",{\"icon\":\"download\",\"action\":\"c_get\",\"tip\":\"Download all\"}", sizeof g_io);
        if (!g_depth) b_cat(g_io, ",{\"icon\":\"info\",\"action\":\"c_about\",\"tip\":\"Details\"}", sizeof g_io);
        b_cat(g_io, "]}]}", sizeof g_io);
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
            char name[200], n[12], w[24] = "";
            o_get(p, "name", name, sizeof name);
            o_get(p, "files", n, sizeof n);
            o_get(p, "bytes", w, sizeof w);
            if (!first) b_cat(g_io, ",", sizeof g_io);
            first = 0;
            b_cat(g_io, "{\"icon\":\"folder\",\"tint\":\"amber\",\"chevron\":true,\"id\":\"d:", sizeof g_io);
            b_jesc(g_io, name, sizeof g_io);
            b_cat(g_io, "\",\"title\":\"", sizeof g_io);
            b_jesc(g_io, name, sizeof g_io);
            b_cat(g_io, "\",\"subtitle\":\"", sizeof g_io);
            b_files(g_io, n, sizeof g_io);
            if (w[0]) { b_cat(g_io, "  \u00b7  ", sizeof g_io); b_size(g_io, b_atoll(w), sizeof g_io); }
            if (o_get(p, "refused", w, sizeof w)) b_cat(g_io, "  \u00b7  unsupported name", sizeof g_io);
            b_cat(g_io, "\"}", sizeof g_io);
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
            char name[200], title[200], size[24], path[512], thumb[600] = "";
            o_get(p, "thumb", thumb, sizeof thumb);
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
            if (thumb[0]) {   /* the picture's thumbnail, from the torrent's catalog */
                b_cat(g_io, "\",\"picture\":\"", sizeof g_io);
                b_jesc(g_io, thumb, sizeof g_io);
            }
            b_cat(g_io, "\",\"id\":\"f:", sizeof g_io);
            b_num(g_io, i, sizeof g_io);
            b_cat(g_io, "\",\"title\":\"", sizeof g_io);
            b_jesc(g_io, title[0] ? title : name, sizeof g_io);
            b_cat(g_io, "\",\"subtitle\":\"", sizeof g_io);
            b_cat(g_io, k.label, sizeof g_io);
            b_cat(g_io, "  \u00b7  ", sizeof g_io);
            b_size(g_io, (unsigned long long)b_atoi(size), sizeof g_io);
            {
                char why[8];
                if (o_get(p, "refused", why, sizeof why)) b_cat(g_io, "  \u00b7  unsupported name", sizeof g_io);
            }
            char dsub[96], dbar[8];
            if (dl_text(wapp_ai__get(p, j_end(p), "dl"), dsub, sizeof dsub, dbar, sizeof dbar)) {
                b_cat(g_io, "  \u00b7  ", sizeof g_io);
                b_cat(g_io, dsub, sizeof g_io);
            }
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
            b_cat(g_io, "\"", sizeof g_io);
            if (dbar[0]) { b_cat(g_io, ",\"progress\":", sizeof g_io); b_cat(g_io, dbar, sizeof g_io); }
            b_cat(g_io, "}", sizeof g_io);
        }
        b_cat(g_io, "]}", sizeof g_io);
    }
    /* Nothing under the summary: say why, not a blank screen. */
    if (!a_first(folders) && !a_first(files)) {
        int waiting = !g_found && !g_depth && !b_eq(g_role, "own") && !b_atoi(g_lvl_files[0]);
        if (sec) b_cat(g_io, ",", sizeof g_io);
        b_cat(g_io, "{\"title\":\"\",\"items\":[{\"id\":\"none\",\"icon\":\"", sizeof g_io);
        b_cat(g_io, waiting ? "hourglass_empty\",\"tint\":\"purple\",\"title\":\"Waiting for the holder\",\"subtitle\":\""
                    : g_found ? "search\",\"tint\":\"grey\",\"title\":\"Nothing found\",\"subtitle\":\""
                              : "folder\",\"tint\":\"grey\",\"title\":\"Empty\",\"subtitle\":\"",
              sizeof g_io);
        if (waiting) {
            if (g_holder[0]) {
                b_cat(g_io, "Files appear when ", sizeof g_io);
                b_jesc(g_io, g_holder, sizeof g_io);
                b_cat(g_io, " answers", sizeof g_io);
                if (g_closed) b_cat(g_io, ". If the torrent is private, the owner sees your request", sizeof g_io);
            } else {
                b_cat(g_io, "Locating", sizeof g_io);
            }
        } else if (g_found) {
            b_cat(g_io, "No results", sizeof g_io);
        } else {
            b_cat(g_io, "Empty folder", sizeof g_io);
        }
        b_cat(g_io, waiting ? "\",\"buttons\":[{\"icon\":\"refresh\",\"action\":\"c_ask\",\"tip\":\"Check for updates\"}]}]}"
                            : "\"}]}", sizeof g_io);
        sec++;
    }
    (void)sec;
    b_cat(g_io, "]}", sizeof g_io);
    say(g_io);
}

/* What the archives found: torrents, then files, each opened by its link. */
static char g_wait_find[16], g_wait_like[16];
static void draw_found(void)
{
    b_cpy(g_io, "{\"type\":\"ui.people.set\",\"field\":\"ff_list\",\"sections\":[{\"items\":[", sizeof g_io);
    unsigned i = 0;
    for (const char *p = a_first(o_arr(g_res, "rows")); p && b_len(g_io) + 900 < sizeof g_io; p = a_next(p), i++) {
        char name[200] = "", path[600] = "", files[16] = "", bytes[24] = "", size[24] = "", x6[12] = "";
        o_get(p, "name", name, sizeof name);
        o_get(p, "path", path, sizeof path);
        o_get(p, "files", files, sizeof files);
        o_get(p, "bytes", bytes, sizeof bytes);
        o_get(p, "size", size, sizeof size);
        o_get(p, "x6", x6, sizeof x6);
        const char *file = path;
        for (const char *c = path; *c; c++) if (*c == '/') file = c + 1;
        struct kind k = kind_of(file);
        char sub[260] = "";
        if (path[0]) {
            b_size(sub, b_atoll(size), sizeof sub);
            b_cat(sub, "  ·  ", sizeof sub);
            b_cat(sub, name, sizeof sub);
        } else {
            /* Known by its name alone: its archives were not reached. */
            if (b_atoi(files)) {
                b_files(sub, files, sizeof sub);
                b_cat(sub, "  ·  ", sizeof sub);
                b_size(sub, b_atoll(bytes), sizeof sub);
                b_cat(sub, "  ·  ", sizeof sub);
            }
            b_cat(sub, x6, sizeof sub);
        }
        if (i) b_cat(g_io, ",", sizeof g_io);
        b_cat(g_io, "{\"icon\":\"", sizeof g_io);
        b_cat(g_io, path[0] ? k.icon : "hub", sizeof g_io);
        b_cat(g_io, "\",\"tint\":\"", sizeof g_io);
        b_cat(g_io, path[0] ? k.tint : "teal", sizeof g_io);
        b_cat(g_io, "\",\"id\":\"", sizeof g_io);
        b_num(g_io, i, sizeof g_io);
        b_cat(g_io, "\",\"title\":\"", sizeof g_io);
        b_jesc(g_io, path[0] ? file : name, sizeof g_io);
        b_cat(g_io, "\",\"subtitle\":\"", sizeof g_io);
        b_jesc(g_io, sub, sizeof g_io);
        b_cat(g_io, "\",\"chevron\":true}", sizeof g_io);
    }
    if (g_wait_find[0]) {
        if (i) b_cat(g_io, ",", sizeof g_io);
        b_cat(g_io, "{\"icon\":\"hourglass_empty\",\"tint\":\"amber\",\"id\":\"none\","
                    "\"title\":\"Searching\",\"progress\":-1}", sizeof g_io);
    } else if (!i && g_res[0]) {
        char n[8] = "";
        o_get(g_res, "answered", n, sizeof n);
        b_cat(g_io, b_atoi(n) ? "{\"icon\":\"search\",\"tint\":\"grey\",\"id\":\"none\",\"title\":\"Nothing found\"}"
                              : "{\"icon\":\"cloud_off\",\"tint\":\"grey\",\"id\":\"none\",\"title\":\"No archive answered\","
                                "\"subtitle\":\"Check the connection and try again\"}", sizeof g_io);
        i = 1;
    }
    /* A search that did not reach every archive says so. */
    const char *s = g_wait_find[0] ? 0 : a_first(o_arr(g_res, "silent"));
    char n[8] = "";
    o_get(g_res, "answered", n, sizeof n);
    if (s && b_atoi(n)) {
        unsigned away = 0;
        for (; s; s = a_next(s)) away = away + 1;
        if (i) b_cat(g_io, ",", sizeof g_io);
        b_cat(g_io, "{\"icon\":\"cloud_off\",\"tint\":\"grey\",\"id\":\"none\",\"title\":\"", sizeof g_io);
        b_num(g_io, away, sizeof g_io);
        b_cat(g_io, away == 1 ? " archive did not answer" : " archives did not answer", sizeof g_io);
        b_cat(g_io, "\",\"subtitle\":\"There may be more. Search again later\"}", sizeof g_io);
    }
    b_cat(g_io, "]}]}", sizeof g_io);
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

/* Before its name is known: who holds it, or its X6 while the archivers
 * are asked where it is (a link names only the X6); "here" is only for
 * one of this device's own. */
static const char *holderless_title(char *t, unsigned n)
{
    if (g_holder[0]) { b_cpy(t, "A torrent from ", n); b_cat(t, g_holder, n); }
    else if (!b_eq(g_role, "own") && g_id[0]) { b_cpy(t, "@", n); b_cat(t, g_id, n); }
    else b_cpy(t, "My torrent", n);
    return t;
}

/* The torrent's name, or who holds it while its name is not known. */
static const char *coll_title_top(void)
{
    static char t[120];
    if (g_name[0]) return g_name;
    return holderless_title(t, sizeof t);
}

static const char *coll_title(void)
{
    static char t[200];
    unsigned n = b_len(g_prefix);
    if (!n) {
        if (g_name[0]) return g_name;
        return holderless_title(t, sizeof t);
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
    open_screen("Torrent", coll_title());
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
    b_cpy(g_io, "{\"type\":\"ui.prompt\",\"id\":\"n_name\",\"title\":\"New torrent\","
                "\"body\":\"Made from ", sizeof g_io);
    b_jesc(g_io, g_dir, sizeof g_io);
    b_cat(g_io, "\",\"input\":{\"hint\":\"Name\",\"max\":90,\"value\":\"", sizeof g_io);
    b_jesc(g_io, suggest, sizeof g_io);
    b_cat(g_io, "\"},\"confirm\":\"Create\"}", sizeof g_io);
    say(g_io);
}

/* A picked folder that is a whole storage: the file system's top, a
 * phone's own storage, or a person's home. Never shared by one tap: what
 * is in it is everything, private files too. (A memory card is not this:
 * a card of photos is a fair torrent.) */
static void on_picked(void)
{
    char path[1024], name[96], dir[8];
    int why = g_pick;
    g_pick = PICK_NONE;
    if (!m_get(g_msg, "path", path, sizeof path) || !path[0]) return;
    if (why == PICK_NEW) {
        m_get(g_msg, "dir", dir, sizeof dir);
        if (!b_eq(dir, "true")) { snack("Choose a folder"); return; }
        if (wpath_whole_storage(path)) {
            snack("Choose a folder, not the whole storage");
            return;
        }
        b_cpy(g_dir, path, sizeof g_dir);
        if (!m_get(g_msg, "name", name, sizeof name)) name[0] = 0;
        ask_name(name);
    } else if (why == PICK_SEND && g_screen == SC_COLL) {
        uint32_t n = hal_media_put_file(path, b_len(path), g_send_ref, sizeof g_send_ref - 1);
        if (!n) { snack("Cannot read the file"); return; }
        g_send_ref[n] = 0;
        char meta[600];
        uint32_t mn = hal_media_meta(g_send_ref, b_len(g_send_ref), meta, sizeof meta - 1);
        meta[mn < sizeof meta ? mn : 0] = 0;
        if (!o_get(meta, "size", g_send_size, sizeof g_send_size)) b_cpy(g_send_size, "0", sizeof g_send_size);
        if (!m_get(g_msg, "name", g_send_name, sizeof g_send_name)) b_cpy(g_send_name, "file", sizeof g_send_name);
        b_cpy(g_io, "{\"type\":\"ui.prompt\",\"id\":\"s_note\",\"title\":\"Send to ", sizeof g_io);
        b_jesc(g_io, g_name[0] ? g_name : "this torrent", sizeof g_io);
        b_cat(g_io, "\",\"body\":\"", sizeof g_io);
        b_jesc(g_io, g_send_name, sizeof g_io);
        b_cat(g_io, " is sent to the moderators for approval.\","
                    "\"input\":{\"hint\":\"Note (optional)\",\"max\":150},\"confirm\":\"Send\"}", sizeof g_io);
        say(g_io);
    } else if (why == PICK_ADD && g_screen == SC_COLL) {
        if (wpath_whole_storage(path)) {
            snack("Choose a folder, not the whole storage");
            return;
        }
        char at[512];
        b_cpy(at, g_prefix, sizeof at);
        unsigned n = b_len(at);
        if (n && at[n - 1] == '/') at[n - 1] = 0;
        ask(g_wait_add, "add", "id", g_id, "from", path, "at", at);
        snack("Adding files");
    }
}

static void make_it(const char *who);
static void draw_people(void);
static const char *folder_chosen(void);
static void folder_toggle(void);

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
    if (b_eq(id, "l_share")) {
        char v[8] = "";
        m_get(g_msg, "prompt_value", v, sizeof v);
        if (b_eq(v, "pin") || b_eq(v, "live")) {
            /* The other kind of reference to the same file: asked again. */
            g_link_version = b_eq(v, "pin");
            share_link(g_link_what, g_link_path);
            return;
        }
        b_cpy(g_io, "{\"type\":\"ui.prompt\",\"id\":\"l_to\",\"title\":\"Send address\","
                    "\"body\":\"Sent as an encrypted private message. Recipient callsign:\","
                    "\"input\":{\"hint\":\"X1...\",\"max\":20},\"confirm\":\"Send\"}", sizeof g_io);
        say(g_io);
        return;
    }
    if (b_eq(id, "l_to")) {
        char who[40];
        if (!m_get(g_msg, "prompt_input", who, sizeof who) || !who[0]) return;
        upper(who);
        send_link(who);
        return;
    }
    if (b_eq(id, "k_dev")) {
        char who[20];
        if (!m_get(g_msg, "prompt_input", who, sizeof who) || !who[0]) return;
        upper(who);
        ask(g_wait_keep, "keep_on", "id", g_id, "device", who, 0, 0);
        return;
    }
    if (b_eq(id, "k_off")) {
        ask(g_wait_keep, "keep_on", "id", g_id, "device", g_drop_dev, "on", "false");
        return;
    }
    if (b_eq(id, "h_mb")) {
        char gb[12], mb[16] = "";
        if (!m_get(g_msg, "prompt_input", gb, sizeof gb) || !gb[0]) return;
        b_num(mb, b_atoi(gb) * 1000, sizeof mb);
        draw_sharing("mb", mb, 0, 0);
        return;
    }
    if (b_eq(id, "h_who")) {
        char line[40], who[20] = "";
        if (!m_get(g_msg, "prompt_input", line, sizeof line) || !line[0]) return;
        /* CALLSIGN and how many GB; ten when no number is given. */
        unsigned i = 0;
        for (; line[i] && line[i] != ' ' && i + 1 < sizeof who; i++) who[i] = line[i];
        who[i] = 0;
        upper(who);
        while (line[i] == ' ') i++;
        if (!who[0]) return;
        draw_sharing("call", who, "gb", line[i] ? line + i : "10");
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
        char who[80];
        if (!m_get(g_msg, "prompt_input", who, sizeof who) || !who[0]) return;
        /* An npub stays as bech32 writes it (lower case); a callsign is
         * upper case. The core checks either and says what is wrong. */
        if (is_npub(who)) lower(who);
        else upper(who);
        b_cpy(g_invite_who, who, sizeof g_invite_who);
        ask(g_wait_invite, "invite", "id", g_id, "who", who, "under", folder_chosen());
        return;
    }
    if (b_eq(id, "c_who")) {
        char v[12] = "";
        m_get(g_msg, "prompt_value", v, sizeof v);
        if (!v[0] || b_eq(v, g_private ? "private" : "public")) return;
        ask(g_wait_priv, "privacy", "id", g_id, "private", b_eq(v, "private") ? "true" : "false", 0, 0);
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
        snack(hal_collections(g_io, b_len(g_io), 0, 0) == 0 ? "Submitted for approval"
                                                            : "Send failed");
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
    b_cpy(g_io, "{\"type\":\"ui.prompt\",\"id\":\"n_who\",\"title\":\"Visibility of ", sizeof g_io);
    b_jesc(g_io, name, sizeof g_io);
    b_cat(g_io, "\",\"body\":\"Private: only people and groups you add can find and open it. Public: anyone can find and open it.\","
                "\"chips\":[{\"label\":\"Private\",\"value\":\"private\"},"
                "{\"label\":\"Public\",\"value\":\"public\"}]}", sizeof g_io);
    say(g_io);
}

/* The answer of "who sees it": the collection is made now. */
static void make_it(const char *who)
{
    if (!g_dir[0] || !g_making[0]) return;
    ask(g_wait_create, "create", "name", g_making, "folder", g_dir, "private",
        b_eq(who, "private") ? "true" : "false");
    snack(b_eq(who, "private") ? "Creating private torrent"
                               : "Creating torrent");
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
        b_cat(g_io, b_eq(asked, "true") ? "\",\"subtitle\":\"Invitation pending\",\"dim\":true,"
                                         : "\",\"subtitle\":\"Moderator\",", sizeof g_io);
        b_cat(g_io, "\"buttons\":[{\"icon\":\"close\",\"action\":\"m_remove\",\"tip\":\"Remove\"}]}", sizeof g_io);
    }
    b_cat(g_io, "]}]}", sizeof g_io);
    say(g_io);
}

/* Who an own private collection is shared with, and who asked to see it. */
/* The prompt's choice between all of it and the folder People was opened
 * in, appended to g_io; nothing at the top. */
/* A folder as people read it: "Photos/Saturday/" -> "Photos / Saturday". */
static void folder_text(char *out, const char *under, unsigned cap)
{
    out[0] = 0;
    for (const char *c = under; *c; c = c + 1) {
        char one[2] = {*c, 0};
        if (*c == '/') { if (c[1]) b_cat(out, " / ", cap); }
        else b_cat(out, one, cap);
    }
}

static void folder_toggle(void)
{
    if (!g_share_under[0]) return;
    char f[520];
    folder_text(f, g_share_under, sizeof f);
    b_cat(g_io, ",\"toggle\":{\"label\":\"Only the folder ", sizeof g_io);
    b_jesc(g_io, f, sizeof g_io);
    b_cat(g_io, ", with what is in it\",\"default\":true}", sizeof g_io);
}

/* The folder an answered prompt limits the sharing to, "" for all of it. */
static const char *folder_chosen(void)
{
    char on[8] = "";
    m_get(g_msg, "prompt_toggle", on, sizeof on);
    return g_share_under[0] && b_eq(on, "true") ? g_share_under : "";
}

static void draw_people(void)
{
    char req[160] = "{\"op\":\"members\",\"id\":\"";
    b_cat(req, g_id, sizeof req);
    b_cat(req, "\"}", sizeof req);
    static char got[8192];
    int n = hal_collections(req, b_len(req), got, sizeof got - 1);
    got[n > 0 ? n : 0] = 0;
    b_cpy(g_io, "{\"type\":\"ui.people.set\",\"field\":\"p_list\",\"sections\":[", sizeof g_io);
    int sec = 0;
    static const char *keys[] = {"asked", "members"};
    static const char *titles[] = {"Access requests", "People with access"};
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
            char call[24] = "", under[512] = "";
            o_get(p, "under", under, sizeof under);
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
            b_cat(g_io, k == 0 ? "\",\"subtitle\":\"Requested access\",\"buttons\":["
                                 "{\"icon\":\"check\",\"action\":\"p_letin\",\"tip\":\"Grant access\"},"
                                 "{\"icon\":\"close\",\"action\":\"p_remove\",\"tip\":\"Dismiss\"}]}"
                               : "", sizeof g_io);
            if (k == 1) {
                b_cat(g_io, "\",\"subtitle\":\"", sizeof g_io);
                if (under[0]) {
                    char f[520];
                    folder_text(f, under, sizeof f);
                    b_cat(g_io, "Folder ", sizeof g_io);
                    b_jesc(g_io, f, sizeof g_io);
                    b_cat(g_io, " only", sizeof g_io);
                } else {
                    b_cat(g_io, b_starts(call, "X5") ? "Group  \u00b7  all members have access"
                                                     : "Full access", sizeof g_io);
                }
                b_cat(g_io, "\",\"buttons\":["
                            "{\"icon\":\"close\",\"action\":\"p_remove\",\"tip\":\"Remove access\"}]}",
                      sizeof g_io);
            }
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
    if (!g_id[0]) { snack("Not ready"); return; }
    g_prefix[0] = 0;
    g_depth = 0;
    g_lvl_files[0][0] = g_lvl_bytes[0][0] = 0;
    g_screen = SC_COLL;
    open_screen("Torrent", coll_title());
    nav(coll_title());
    field_str("c_q", "");
    coll_info();
    browse();
    /* Looking at a followed collection is a reason to ask its holder; at an
     * own one, to look at its folders again (the core decides whether it is
     * due: not within minutes of the last look, not a whole card by itself). */
    if (!b_eq(g_role, "own")) act("ask", 0, 0);
    else act("rescan", 0, 0);
}

/* ── File ─────────────────────────────────────────────────────────────── */
/* One "Details" row of a file: [value] with what it is under it. */
static void file_row(const char *id, const char *icon, const char *label, const char *value)
{
    if (!value[0]) return;
    b_cat(g_io, ",{\"id\":\"", sizeof g_io);
    b_cat(g_io, id, sizeof g_io);
    b_cat(g_io, "\",\"icon\":\"", sizeof g_io);
    b_cat(g_io, icon, sizeof g_io);
    b_cat(g_io, "\",\"tint\":\"grey\",\"title\":\"", sizeof g_io);
    b_jesc(g_io, value, sizeof g_io);
    b_cat(g_io, "\",\"subtitle\":\"", sizeof g_io);
    b_jesc(g_io, label, sizeof g_io);
    b_cat(g_io, "\"}", sizeof g_io);
}

/* The file's tags, comma-separated, into [out]. */
static void file_tags(const char *f, char *out, unsigned cap)
{
    out[0] = 0;
    for (const char *t = a_first(o_arr(f, "tags")); t; t = a_next(t)) {
        char one[80];
        if (*t != '"' || !wapp_ai__str(t, t + b_len(t), one, sizeof one) || !one[0]) continue;
        if (out[0]) b_cat(out, ", ", cap);
        b_cat(out, one, cap);
    }
}

static void draw_file(void)
{
    const char *f = wapp_ai__get(g_file, g_file + b_len(g_file), "file");
    char name[200] = "", title[200] = "", desc[600] = "", size[24] = "", sz[40] = "", tags[300] = "";
    if (f && *f == '{') {
        o_get(f, "name", name, sizeof name);
        o_get(f, "title", title, sizeof title);
        o_get(f, "description", desc, sizeof desc);
        o_get(f, "size", size, sizeof size);
        o_get(f, "ref", g_fref, sizeof g_fref);
        file_tags(f, tags, sizeof tags);
    }
    b_size(sz, b_atoll(size), sizeof sz);
    if (!name[0]) {
        const char *sl = g_fpath;
        for (const char *c = g_fpath; *c; c++) if (*c == '/') sl = c + 1;
        b_cpy(name, sl, sizeof name);
    }
    int own = b_eq(g_role, "own");
    hidden("f_edit", !own);
    struct kind k = kind_of(name);
    hidden("f_similar", !b_eq(k.icon, "image"));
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
    {
        /* Not here yet: fetched first, from everybody who has it. */
        const char *dl = wapp_ai__get(g_file, g_file + b_len(g_file), "dl");
        char dsub[96] = "", dbar[8] = "", st[16] = "";
        const char *label = "Open";
        if (!own && !g_private) {
            label = "Download";
            if (dl_text(dl, dsub, sizeof dsub, dbar, sizeof dbar)) {
                o_get(dl, "state", st, sizeof st);
                label = b_eq(st, "done") ? "Open" : b_eq(st, "paused") || b_eq(st, "failed") ? "Resume" : "Pause";
                b_cat(g_io, "  \u00b7  ", sizeof g_io);
                b_cat(g_io, dsub, sizeof g_io);
            }
        }
        b_cat(g_io, "\"", sizeof g_io);
        if (dbar[0]) { b_cat(g_io, ",\"progress\":", sizeof g_io); b_cat(g_io, dbar, sizeof g_io); }
        b_cat(g_io, ",\"action\":\"f_open\",\"actionLabel\":\"", sizeof g_io);
        b_cat(g_io, label, sizeof g_io);
        b_cat(g_io, "\",\"actionStyle\":\"filled\"}", sizeof g_io);
        /* A film or a song does not have to be here whole to be played. */
        if (!own && !g_private && !b_eq(st, "done") && is_media(k))
            b_cat(g_io, ",{\"id\":\"play\",\"icon\":\"play\",\"tint\":\"green\",\"title\":\"Play now\","
                        "\"subtitle\":\"The rest downloads while it plays\","
                        "\"action\":\"f_play\",\"actionLabel\":\"Play\",\"actionStyle\":\"filled\"}", sizeof g_io);
        b_cat(g_io, "]}", sizeof g_io);
    }
    /* What it is: where, how big, what its owner says of it, its name on
     * the network. */
    char where[600];
    b_cpy(where, g_name[0] ? g_name : "Torrent", sizeof where);
    {
        char dir[512];
        b_cpy(dir, g_fpath, sizeof dir);
        char *sl = 0;
        for (char *c = dir; *c; c++) if (*c == '/') sl = c;
        if (sl) { *sl = 0; b_cat(where, " / ", sizeof where); b_cat(where, dir, sizeof where); }
    }
    char bytes[40] = "";
    if (size[0]) { b_num64(bytes, b_atoll(size), sizeof bytes); b_cat(bytes, " bytes", sizeof bytes); }
    b_cat(g_io, ",{\"title\":\"Details\",\"items\":[{\"id\":\"where\",\"icon\":\"folder\",\"tint\":\"amber\",\"title\":\"", sizeof g_io);
    b_jesc(g_io, where, sizeof g_io);
    b_cat(g_io, "\",\"subtitle\":\"Location\"}", sizeof g_io);
    file_row("size", "inventory_2", bytes[0] ? bytes : "Size", sz);
    file_row("kind", k.icon, "Kind", k.label);
    {
        char fv[12] = "", fvt[24] = "";
        const char *f = wapp_ai__get(g_file, g_file + b_len(g_file), "file");
        if (f && *f == '{') o_get(f, "version", fv, sizeof fv);
        if (b_atoi(fv) > 1) { b_cpy(fvt, "Version ", sizeof fvt); b_cat(fvt, fv, sizeof fvt); }
        file_row("version", "history", "Modified", fvt);
    }
    file_row("title", "label", "Title", title);
    file_row("desc", "description", "Description", desc);
    file_row("tags", "tag", "Tags", tags);
    file_row("ref", "key", "SHA-256 (tap to copy)", g_fref);
    if (own && !title[0] && !desc[0] && !tags[0]) {
        b_cat(g_io, ",{\"id\":\"edit\",\"icon\":\"edit\",\"tint\":\"blue\",\"title\":\"Edit details\","
                    "\"subtitle\":\"Title, description and tags\",\"chevron\":true}", sizeof g_io);
    }
    b_cat(g_io, "]}", sizeof g_io);
    const char *cs = o_arr(g_file, "companions");
    if (a_first(cs)) {
        b_cat(g_io, ",{\"title\":\"Related files\",\"items\":[", sizeof g_io);
        unsigned i = 0;
        for (const char *p = a_first(cs); p; p = a_next(p), i++) {
            char n[200], s[24], s2[24] = "";
            o_get(p, "name", n, sizeof n);
            o_get(p, "size", s, sizeof s);
            b_size(s2, b_atoll(s), sizeof s2);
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

/* What the owner says of the open file, to change it. */
static void open_edit(void)
{
    const char *f = wapp_ai__get(g_file, g_file + b_len(g_file), "file");
    char title[200] = "", desc[600] = "", tags[300] = "";
    if (f && *f == '{') {
        o_get(f, "title", title, sizeof title);
        o_get(f, "description", desc, sizeof desc);
        file_tags(f, tags, sizeof tags);
    }
    g_screen = SC_EDIT;
    open_screen("Edit", "Edit details");
    nav("Edit details");
    field_str("e_title", title);
    field_str("e_desc", desc);
    field_str("e_tags", tags);
}

/* ── Statistics ───────────────────────────────────────────────────────── */
static char g_stats[8192];

/* One score card: [value] as a size or a number, with a sparkline of the
 * last days from [days] under [key] when given. */
static void tile(int *first, const char *id, const char *label, const char *value, const char *unit,
                 const char *hint, const char *icon, const char *color, const char *days, const char *key)
{
    if (!*first) b_cat(g_io, ",", sizeof g_io);
    *first = 0;
    b_cat(g_io, "{\"id\":\"", sizeof g_io);
    b_cat(g_io, id, sizeof g_io);
    b_cat(g_io, "\",\"label\":\"", sizeof g_io);
    b_jesc(g_io, label, sizeof g_io);
    b_cat(g_io, "\",\"value\":\"", sizeof g_io);
    b_jesc(g_io, value, sizeof g_io);
    b_cat(g_io, "\"", sizeof g_io);
    if (unit[0]) { b_cat(g_io, ",\"unit\":\"", sizeof g_io); b_jesc(g_io, unit, sizeof g_io); b_cat(g_io, "\"", sizeof g_io); }
    if (hint[0]) { b_cat(g_io, ",\"hint\":\"", sizeof g_io); b_jesc(g_io, hint, sizeof g_io); b_cat(g_io, "\"", sizeof g_io); }
    b_cat(g_io, ",\"icon\":\"", sizeof g_io);
    b_cat(g_io, icon, sizeof g_io);
    b_cat(g_io, "\",\"color\":\"", sizeof g_io);
    b_cat(g_io, color, sizeof g_io);
    b_cat(g_io, "\"", sizeof g_io);
    if (days && key) {
        b_cat(g_io, ",\"wide\":true,\"spark\":[", sizeof g_io);
        int k = 0;
        for (const char *d = a_first(days); d; d = a_next(d)) {
            char v[24];
            o_get(d, key, v, sizeof v);
            if (k++) b_cat(g_io, ",", sizeof g_io);
            b_num64(g_io, b_atoll(v), sizeof g_io);
        }
        b_cat(g_io, "]", sizeof g_io);
    }
    b_cat(g_io, "}", sizeof g_io);
}

/* A size split for a card: "3.4" and "GB". */
static void size_parts(unsigned long long v, char *num, unsigned nc, char *unit, unsigned uc)
{
    char t[32] = "";
    b_size(t, v, sizeof t);
    num[0] = unit[0] = 0;
    char *sp = 0;
    for (char *c = t; *c; c = c + 1) if (*c == ' ') { sp = c; break; }
    if (sp) { *sp = 0; b_cpy(unit, sp + 1, uc); }
    b_cpy(num, t, nc);
}

static void draw_stats(void)
{
    if (!hal_ui_attached()) return;
    static const char req[] = "{\"op\":\"stats\"}";
    int n = hal_collections(req, sizeof req - 1, g_stats, sizeof g_stats - 1);
    g_stats[n > 0 ? n : 0] = 0;
    char files[16] = "", bytes[24] = "", sent[24] = "", recv[24] = "", reads[16] = "", refused[16] = "",
         own[8] = "", kept[8] = "", followed[8] = "", priv[8] = "", members[12] = "", news[12] = "",
         partial[8] = "";
    o_get(g_stats, "files", files, sizeof files);
    o_get(g_stats, "bytes", bytes, sizeof bytes);
    o_get(g_stats, "bytesPartial", partial, sizeof partial);
    o_get(g_stats, "sent", sent, sizeof sent);
    o_get(g_stats, "received", recv, sizeof recv);
    o_get(g_stats, "reads", reads, sizeof reads);
    o_get(g_stats, "refused", refused, sizeof refused);
    o_get(g_stats, "own", own, sizeof own);
    o_get(g_stats, "kept", kept, sizeof kept);
    o_get(g_stats, "followed", followed, sizeof followed);
    o_get(g_stats, "private", priv, sizeof priv);
    o_get(g_stats, "members", members, sizeof members);
    o_get(g_stats, "news", news, sizeof news);
    const char *days = o_arr(g_stats, "days");
    char num[16], unit[8], hint[120];
    int first = 1;
    b_cpy(g_io, "{\"type\":\"ui.stats.set\",\"field\":\"st_tiles\",\"tiles\":[", sizeof g_io);
    unsigned shared = b_atoi(own) + b_atoi(kept);
    b_cpy(hint, "in ", sizeof hint);
    b_num(hint, shared, sizeof hint);
    b_cat(hint, shared == 1 ? " torrent made or kept here" : " torrents made or kept here", sizeof hint);
    tile(&first, "files", "Files shared", files[0] ? files : "0", "", hint, "hub", "#39C5CF", 0, 0);
    size_parts(b_atoll(bytes), num, sizeof num, unit, sizeof unit);
    tile(&first, "size", "Size shared", num, unit, b_eq(partial, "true") ? "calculating" : "total",
         "inventory_2", "#539BF5", 0, 0);
    size_parts(b_atoll(sent), num, sizeof num, unit, sizeof unit);
    b_cpy(hint, "served  \u00b7  ", sizeof hint);
    b_cat(hint, reads[0] ? reads : "0", sizeof hint);
    b_cat(hint, b_eq(reads, "1") ? " read answered  \u00b7  last 14 days" : " reads answered  \u00b7  last 14 days", sizeof hint);
    tile(&first, "sent", "Sent", num, unit, hint, "upload", "#57AB5A", days, "sent");
    size_parts(b_atoll(recv), num, sizeof num, unit, sizeof unit);
    tile(&first, "received", "Received", num, unit, "last 14 days",
         "download", "#B083F0", days, "received");
    b_cpy(hint, b_atoi(news) ? "" : "up to date", sizeof hint);
    if (b_atoi(news)) { b_cat(hint, news, sizeof hint); b_cat(hint, " new files", sizeof hint); }
    tile(&first, "followed", "Followed", followed[0] ? followed : "0", "", hint, "follows", "#F0883E", 0, 0);
    b_cpy(hint, "people, in ", sizeof hint);
    b_cat(hint, priv[0] ? priv : "0", sizeof hint);
    b_cat(hint, b_eq(priv, "1") ? " private torrent" : " private torrents", sizeof hint);
    tile(&first, "members", "Shared with", members[0] ? members : "0", "", hint, "lock", "#E275AD", 0, 0);
    tile(&first, "refused", "Turned away", refused[0] ? refused : "0", "", "access requests refused",
         "block", "#909DAB", 0, 0);
    /* What each torrent made or kept here holds, by its share of the whole:
     * a wide card each, with a bar, that opens it. */
    unsigned long long total = b_atoll(bytes);
    unsigned i = 0;
    for (const char *p = a_first(g_list); p; p = a_next(p), i++) {
        char role[12], name[96], id[80], f[12], b[24] = "";
        o_get(p, "role", role, sizeof role);
        if (b_eq(role, "followed")) continue;
        if (b_len(g_io) + 900 > sizeof g_io) break;
        o_get(p, "name", name, sizeof name);
        o_get(p, "id", id, sizeof id);
        o_get(p, "files", f, sizeof f);
        o_get(p, "bytes", b, sizeof b);
        char icon[32], tint[16], tid[16] = "c:";
        look_of(id, role, icon, sizeof icon, tint, sizeof tint);
        b_num(tid, i, sizeof tid);
        unsigned long long per = total && b[0] ? b_atoll(b) * 100 / total : 0;
        hint[0] = 0;
        b_files(hint, f, sizeof hint);
        if (total && b[0]) {
            b_cat(hint, "  \u00b7  ", sizeof hint);
            b_num(hint, (unsigned)(per > 100 ? 100 : per), sizeof hint);
            b_cat(hint, "% of shared data", sizeof hint);
        }
        if (b_eq(role, "kept")) b_cat(hint, "  \u00b7  kept", sizeof hint);
        size_parts(b_atoll(b), num, sizeof num, unit, sizeof unit);
        tile(&first, tid, name[0] ? name : "A torrent", b[0] ? num : "\u2014", b[0] ? unit : "", hint,
             icon, tint_hex(tint), 0, 0);
        /* tile() closed it: reopen for the card's bar and its tap. */
        g_io[b_len(g_io) - 1] = 0;
        b_cat(g_io, ",\"wide\":true,\"tap\":true,\"progress\":", sizeof g_io);
        if (per >= 100) b_cat(g_io, "1", sizeof g_io);
        else {
            b_cat(g_io, per < 10 ? "0.0" : "0.", sizeof g_io);
            b_num(g_io, (unsigned)per, sizeof g_io);
        }
        b_cat(g_io, "}", sizeof g_io);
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
    ask(g_wait_desc, "describe", "id", g_id, "path", g_fpath, 0, 0);
}

/* Screens that open from the torrent's. */
static void open_details(void)
{
    g_screen = SC_DETAILS;
    open_screen("Details", g_name[0] ? g_name : "Details");
    nav("Details");
    draw_details();
}

static void open_look(void)
{
    g_screen = SC_LOOK;
    open_screen("Look", "Icon and colour");
    nav("Icon and colour");
    draw_look();
}

static void open_stats(void)
{
    g_screen = SC_STATS;
    open_screen("Statistics", "Statistics");
    nav("Statistics");
    load_list();
    draw_stats();
}

/* The file open again, as it was (back from Edit). */
static void reopen_file(void)
{
    g_screen = SC_FILE;
    char *slash = 0;
    for (char *c = g_fpath; *c; c++) if (*c == '/') slash = c;
    open_screen("File", slash ? slash + 1 : g_fpath);
    nav(slash ? slash + 1 : g_fpath);
    draw_file();
}

/* A download of the open torrent: [op] on the file with hash [sha]. */
static void dl_act(const char *op, const char *sha) { act(op, "sha", sha); }

/* The button of the file's screen: open what is on this device; fetch,
 * pause or resume what is not. */
static void open_now(const char *path)
{
    const char *dl = wapp_ai__get(g_file, g_file + b_len(g_file), "dl");
    char st[16] = "", sha[72] = "";
    if (dl && *dl == '{') {
        o_get(dl, "state", st, sizeof st);
        o_get(dl, "sha", sha, sizeof sha);
    }
    if (b_eq(g_role, "own") || g_private || b_eq(st, "done")) {
        ask(g_wait_open, "open", "id", g_id, "path", path, 0, 0);
        snack("Opening");
        return;
    }
    if (!st[0]) {
        const char *kv[6] = {"id", g_id, "path", path, "now", "true"};
        ask_kv(g_wait_dl, "download", kv, 3);
        return;
    }
    dl_act(b_eq(st, "paused") || b_eq(st, "failed") ? "download_resume" : "download_pause", sha);
}

/* The open screen again, with where its downloads are now. One answer at a
 * time: what moves meanwhile is in the next one. */
static void redraw_dl(void)
{
    if (g_screen == SC_FILE) {
        if (!g_wait_desc[0]) ask(g_wait_desc, "describe", "id", g_id, "path", g_fpath, 0, 0);
    } else if (g_screen == SC_COLL && !g_found && !g_wait_level[0]) {
        ask(g_wait_level, "browse", "id", g_id, "prefix", g_prefix, 0, 0);
    }
}

/* A reference being opened (see go_ref). */
static char g_go_id[16], g_go_rest[240], g_go_wait[16], g_go_path[512];
static int g_go_active, g_go_pending, g_go_partial;
static void go_step(void);
static void go_pending(void);
static void enter_folder(const char *name);

/* ── Answers ──────────────────────────────────────────────────────────── */
static void on_ready(const char *tag)
{
    if (g_wait_browse[0] && b_eq(tag, g_wait_browse)) {
        g_wait_browse[0] = 0;
        if (take(tag, g_res, sizeof g_res) && !failed(g_res) && g_screen == SC_COLL) {
            draw_items();
            go_step();
        }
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
            snack("Torrent created. Indexing files");
            load_list();
            /* Shown at once: on the list it is the last of many. */
            char made[80] = "";
            o_get(r, "id", made, sizeof made);
            unsigned i = 0;
            for (const char *q = a_first(g_list); g_screen == SC_LIST && made[0] && q; q = a_next(q), i++) {
                char rid[80];
                o_get(q, "id", rid, sizeof rid);
                if (b_eq(rid, made)) { open_coll(i); break; }
            }
        }
        if (g_screen == SC_LIST) draw_list();
    } else if (g_wait_add[0] && b_eq(tag, g_wait_add)) {
        char r[200];
        g_wait_add[0] = 0;
        if (take(tag, r, sizeof r) && !failed(r)) {
            char q[8] = "";
            o_get(r, "queued", q, sizeof q);
            snack(b_eq(q, "true") ? "Queued"
                                  : "Adding files");
            load_list();
            if (g_screen == SC_COLL) draw_items();
        }
    } else if (g_wait_accept[0] && b_eq(tag, g_wait_accept)) {
        char r[600], at[512];
        g_wait_accept[0] = 0;
        if (take(tag, r, sizeof r) && !failed(r)) {
            o_get(r, "path", at, sizeof at);
            char already[8] = "";
            o_get(r, "already", already, sizeof already);
            b_cpy(g_io, b_eq(already, "true") ? "In the torrent already: " : "Accepted: ", sizeof g_io);
            b_cat(g_io, at, sizeof g_io);
            snack(g_io);
            if (g_screen == SC_COLL) browse();
        }
    } else if (g_wait_appoint[0] && b_eq(tag, g_wait_appoint)) {
        char r[400];
        g_wait_appoint[0] = 0;
        if (take(tag, r, sizeof r) && !failed(r)) {
            snack("Invitation sent");
            if (g_screen == SC_MODS) draw_mods();
        }
    } else if (g_wait_invite[0] && b_eq(tag, g_wait_invite)) {
        char r[400];
        g_wait_invite[0] = 0;
        if (take(tag, r, sizeof r) && !failed(r))
            snack(b_starts(g_invite_who, "X5") ? "Access granted to the group"
                                               : "Access granted. A link was sent to them");
        load_list();
        if (g_screen == SC_PEOPLE) draw_people();
    } else if (g_wait_priv[0] && b_eq(tag, g_wait_priv)) {
        char r[400];
        g_wait_priv[0] = 0;
        if (take(tag, r, sizeof r) && !failed(r)) {
            load_list();
            coll_info();
            snack(g_private ? "Visibility: private"
                            : "Visibility: public");
            if (g_screen == SC_DETAILS) draw_details();
        }
    } else if (g_wait_copies[0] && b_eq(tag, g_wait_copies)) {
        g_wait_copies[0] = 0;
        if (take(tag, g_copies, sizeof g_copies) && !failed(g_copies) && g_screen == SC_COPIES) draw_copies();
    } else if (g_wait_keep[0] && b_eq(tag, g_wait_keep)) {
        char r[400];
        g_wait_keep[0] = 0;
        if (take(tag, r, sizeof r) && !failed(r)) {
            snack("The device was asked");
            if (g_screen == SC_COPIES) { ask(g_wait_copies, "copies", "id", g_id, 0, 0, 0, 0); draw_copies(); }
        }
    } else if (g_wait_meta[0] && b_eq(tag, g_wait_meta)) {
        char r[2048];
        g_wait_meta[0] = 0;
        if (take(tag, r, sizeof r) && !failed(r)) {
            snack("Saved");
            reopen_file();
            ask(g_wait_desc, "describe", "id", g_id, "path", g_fpath, 0, 0);
        }
    } else if (g_wait_ref[0] && b_eq(tag, g_wait_ref)) {
        char r[1600], ref[790] = "";
        g_wait_ref[0] = 0;
        if (take(tag, r, sizeof r) && !failed(r) && o_get(r, "address", ref, sizeof ref) && ref[0]) {
            char ex[8] = "";
            o_get(r, "exact", ex, sizeof ex);
            share_prompt(ref, !b_eq(ex, "false"));
        }
        else snack("Could not create the address");
    } else if (g_go_wait[0] && b_eq(tag, g_go_wait)) {
        /* Where the reference leads, as the core reads it: a file, or a
         * folder walked to by its real names. */
        int version = g_go_rest[0] == '-';
        g_go_wait[0] = 0;
        g_go_rest[0] = 0;
        if (take(tag, g_file, sizeof g_file) && !failed(g_file)) {
            const char *f = wapp_ai__get(g_file, g_file + b_len(g_file), "file");
            char whole[8] = "";
            o_get(g_file, "whole", whole, sizeof whole);
            g_go_partial = !b_eq(whole, "true");
            char gen[16] = "";
            o_get(g_file, "generation", gen, sizeof gen);
            if (gen[0] && f && *f == '{') {
                /* An earlier content, kept in the archive's history: opened
                 * as that version had it. */
                char path[512] = "";
                o_get(f, "path", path, sizeof path);
                g_go_active = 0;
                ask(g_wait_open, "open", "id", g_id, "path", path, "generation", gen);
                snack("Opening the linked version");
            } else if (f && *f == '{') {
                char path[512] = "", ref[96] = "", size[24] = "";
                o_get(f, "path", path, sizeof path);
                o_get(f, "ref", ref, sizeof ref);
                o_get(f, "size", size, sizeof size);
                g_go_active = 0;
                if (path[0]) open_file(path, ref, size);
            } else {
                o_get(g_file, "path", g_go_path, sizeof g_go_path);
                go_step();
            }
        } else {
            g_go_active = 0;
            snack(version ? "This version is no longer available"
                          : "File not found");
        }
    } else if (g_wait_level[0] && b_eq(tag, g_wait_level)) {
        /* Only what is drawn changes: the person stays where they are. */
        g_wait_level[0] = 0;
        if (take(tag, g_res, sizeof g_res) && g_screen == SC_COLL) {
            draw_items();
            go_step(); /* except an address that waited for the list */
        }
    } else if (g_wait_dl[0] && b_eq(tag, g_wait_dl)) {
        char r[1200], n[12] = "";
        g_wait_dl[0] = 0;
        if (take(tag, r, sizeof r) && !failed(r)) {
            o_get(r, "files", n, sizeof n);
            char t[60] = "Downloading ";
            b_files(t, n, sizeof t);
            snack(t);
            redraw_dl();
        }
    } else if (g_wait_like[0] && b_eq(tag, g_wait_like)) {
        char r[200], q[40];
        g_wait_like[0] = 0;
        if (take(tag, r, sizeof r) && !failed(r) && o_get(r, "q", q, sizeof q)) {
            say("{\"type\":\"ui.screen.close\"}");
            g_screen = SC_FIND;
            g_res[0] = 0;
            open_screen("Find torrents", "Similar pictures");
            nav("Similar pictures");
            field_str("ff_q", "");
            ask(g_wait_find, "find", "q", q, 0, 0, 0, 0);
            draw_found();
        }
    } else if (g_wait_find[0] && b_eq(tag, g_wait_find)) {
        g_wait_find[0] = 0;
        if (g_screen == SC_FIND) {
            if (!take(tag, g_res, sizeof g_res) || failed(g_res)) g_res[0] = 0;
            draw_found();
        }
    } else if (g_wait_open[0] && b_eq(tag, g_wait_open)) {
        char r[200];
        g_wait_open[0] = 0;
        if (take(tag, r, sizeof r) && !failed(r) && !b_starts(r, "{\"opened\":true"))
            snack("No app to open this file type");
    }
}

static int g_term;                /* this is a terminal: terminal.h has the screen */
static void t_event(void);

static void drain_events(void)
{
    while (hal_event_available()) {
        uint32_t n = hal_event_recv(g_topic, sizeof g_topic - 1, g_ev, sizeof g_ev - 1);
        if (n >= sizeof g_ev) n = sizeof g_ev - 1;
        g_ev[n] = 0;
        g_topic[sizeof g_topic - 1] = 0;
        if (g_term) { t_event(); continue; }
        if (b_starts(g_topic, "core.collections")) {
            char tag[16];
            char pid[80], state[16] = "";
            if (o_get(g_ev, "found", tag, sizeof tag)) {
                /* The first archives answered: shown while others are asked. */
                if (g_screen == SC_FIND && b_eq(tag, g_wait_find) && take(tag, g_res, sizeof g_res)) draw_found();
            } else if (o_get(g_ev, "ready", tag, sizeof tag)) {
                on_ready(tag);
            } else if (o_get(g_ev, "copies", pid, sizeof pid)) {
                /* A device answered whether it keeps the open torrent. */
                if (g_screen == SC_COPIES && b_eq(pid, g_id) && !g_wait_copies[0])
                    ask(g_wait_copies, "copies", "id", g_id, 0, 0, 0, 0);
            } else if (o_get(g_ev, "progress", pid, sizeof pid)) {
                o_get(g_ev, "state", state, sizeof state);
                load_list();
                if (g_screen == SC_LIST) draw_list();
                else if (g_screen == SC_STATS) draw_stats();
                else if (g_screen == SC_COLL && b_eq(pid, g_id)) {
                    coll_info();
                    if (!b_eq(state, "running") && !g_wait_browse[0]) browse();
                    else draw_items();
                }
                if (b_eq(state, "done")) {
                    /* A refresh says what it changed. */
                    char kind[12] = "", add[16] = "", rem[16] = "";
                    o_get(g_ev, "kind", kind, sizeof kind);
                    o_get(g_ev, "added", add, sizeof add);
                    o_get(g_ev, "removed", rem, sizeof rem);
                    g_done_msg[0] = 0;
                    if (b_eq(kind, "rescan")) {
                        b_cpy(g_done_msg, "Refreshed: ", sizeof g_done_msg);
                        b_cat(g_done_msg, add[0] ? add : "0", sizeof g_done_msg);
                        b_cat(g_done_msg, " new, ", sizeof g_done_msg);
                        b_cat(g_done_msg, rem[0] ? rem : "0", sizeof g_done_msg);
                        b_cat(g_done_msg, " removed", sizeof g_done_msg);
                    }
                    /* What its folders held that a torrent does not accept. */
                    char left[12] = "";
                    for (const char *q = a_first(g_list); q; q = a_next(q)) {
                        char qid[80];
                        o_get(q, "id", qid, sizeof qid);
                        if (b_eq(qid, pid)) { o_get(q, "left", left, sizeof left); break; }
                    }
                    if (b_atoi(left)) {
                        char t[160] = "Done. ";
                        b_cat(t, left, sizeof t);
                        b_cat(t, b_atoi(left) == 1 ? " file was" : " files were", sizeof t);
                        b_cat(t, " skipped (unsupported names). See Details", sizeof t);
                        snack(t);
                    } else {
                        snack(g_done_msg[0] ? g_done_msg : "Done");
                    }
                }
                else if (b_eq(state, "failed")) snack("Stopped. Try again");
            } else if (o_get(g_ev, "download", pid, sizeof pid)) {
                /* A file being fetched moved. */
                o_get(g_ev, "id", pid, sizeof pid);
                if (b_eq(pid, g_id)) redraw_dl();
            } else if (b_starts(g_ev, "{\"stats\"")) {
                /* Only the counters moved: nothing but them is drawn. */
                if (g_screen == SC_STATS) draw_stats();
            } else {
                load_list();
                go_pending();
                if (g_screen == SC_LIST) draw_list();
                else if (g_screen == SC_STATS) draw_stats();
                else if (g_screen == SC_DETAILS) draw_details();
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

/* What the address in [line] names, read by the core (op read): X6 and the
 * whole key, or the short name (@X6ABCD...). Its X6 into [id], what follows it
 * into [rest], the station in `at=` into [holder] (left as it is when none),
 * the whole address into g_ref_whole ('' when only the short name was given).
 * 0: none; -1: another torrent goes by the same short name here. */
static int link_line(const char *line, char *id, unsigned idn, char *rest, unsigned rn,
                     char *holder, unsigned hn)
{
    char req[1100] = "{\"op\":\"read\",\"ref\":\"", got[700], here[12] = "";
    b_jesc(req, line, sizeof req - 4);
    b_cat(req, "\"}", sizeof req);
    int n = hal_collections(req, b_len(req), got, sizeof got - 1);
    if (n <= 0) return 0;
    got[n] = 0;
    g_ref_whole[0] = 0;
    rest[0] = 0;
    if (!o_get(got, "x6", id, idn)) return 0;
    o_get(got, "whole", g_ref_whole, sizeof g_ref_whole);
    o_get(got, "place", rest, rn);
    o_get(got, "here", here, sizeof here);
    for (const char *p = line; *p; p = p + 1) {
        if ((*p == '#' || *p == '&' || *p == '?') && b_starts(p + 1, "at=")) {
            const char *q = p + 4;
            unsigned j = 0;
            while (j + 1 < hn && ((q[j] >= 'a' && q[j] <= 'z') || is_call(q[j]))) { holder[j] = q[j]; j++; }
            holder[j] = 0;
            upper(holder);
        }
    }
    return b_eq(here, "other") ? -1 : 1;
}

static void same_name(void)
{
    say("{\"type\":\"ui.prompt\",\"id\":\"noop\",\"title\":\"Another torrent has this name\","
        "\"body\":\"A different torrent with the same short name is already on this device. "
        "Stop following it first to open this link.\",\"cancel\":\"Close\"}");
}

/* ── Opening a reference ───────────────────────────────────────────────── */
/* Where a reference leads, walked a level at a time as each folder's
 * answer comes (no clock): g_go_rest is what is left of it. A followed
 * torrent whose catalog has not come yet waits for the core's word that it
 * changed, and goes on from there. */

/* One step towards where the reference leads, in the folder just
 * answered: first the core's reading of it (op resolve), then the real
 * folder names one level at a time (g_go_path, from the top). */
static void go_step(void)
{
    if (!g_go_active || g_screen != SC_COLL || g_found) return;
    if (g_go_rest[0]) {
        /* Not read yet. A followed torrent whose catalog has not come waits
         * for the core's word that it changed (this runs again then). */
        int empty = !a_first(o_arr(g_res, "folders")) && !a_first(o_arr(g_res, "files"));
        if (empty && !b_eq(g_role, "own")) return;
        if (g_go_wait[0]) return;
        char ref[260] = "@";
        b_cat(ref, g_id, sizeof ref);
        b_cat(ref, g_go_rest, sizeof ref);
        const char *kv[] = {"id", g_id, "ref", ref};
        ask_kv(g_go_wait, "resolve", kv, 2);
        return;
    }
    /* Walking the real path: the next name under the level shown. */
    unsigned lp = b_len(g_prefix);
    if (!b_starts(g_go_path, g_prefix) || b_len(g_go_path) <= lp) {
        g_go_active = 0;
        if (g_go_partial) snack("Partially available");
        return;
    }
    char name[200];
    unsigned k = 0;
    for (const char *c = g_go_path + lp; *c && *c != '/' && k + 1 < sizeof name; c = c + 1) name[k++] = *c;
    name[k] = 0;
    enter_folder(name);
}

/* Opens what a reference names: the torrent if it is on this list, then
 * the folder or file in it. One not here is followed from [holder] (who
 * wrote it), or the Follow screen asks which station holds it. */
static void go_ref(const char *id, const char *rest, const char *holder)
{
    load_list();
    unsigned i = 0;
    for (const char *r = a_first(g_list); r; r = a_next(r), i++) {
        char rid[80];
        o_get(r, "id", rid, sizeof rid);
        if (!b_eq(rid, id)) continue;
        b_cpy(g_go_rest, rest, sizeof g_go_rest);
        g_go_path[0] = 0;
        g_go_active = rest[0] != 0;
        g_go_pending = 0;
        open_coll(i);
        return;
    }
    /* No holder named: the core asks the archivers where the X6 is. */
    b_cpy(g_id, id, sizeof g_id);
    b_cpy(g_holder, holder, sizeof g_holder);
    g_name[0] = 0;
    /* A reference does not say whether it is private: the holder's door
     * settles it (the core asks there first). */
    if (g_ref_whole[0]) {
        const char *kv[] = {"id", g_id, "holder", g_holder, "whole", g_ref_whole,
                            "mode", "notify", "private", "unsure",
                            "alone", g_follow_alone ? "true" : "false"};
        char tag[16];
        ask_kv(tag, "follow", kv, 6);
        g_follow_alone = 0;
        if (!tag[0]) return;
    } else if (act2("follow", "mode", "notify", "private", "unsure") != 0) { snack("Could not follow"); return; }
    b_cpy(g_go_id, id, sizeof g_go_id);
    b_cpy(g_go_rest, rest, sizeof g_go_rest);
    g_go_pending = 1;
    snack(holder[0] ? "Following"
                    : "Following. Locating the torrent");
}

/* Opens what the link [code] leads to; [holder]: who is known to have it. */
static void open_link(const char *code, char *holder)
{
    char id[80], rest[260] = "";
    int read = link_line(code, id, sizeof id, rest, sizeof rest, holder, 16);
    if (read < 0) same_name();
    else if (read) go_ref(id, rest, holder);
}

/* The list changed: a torrent followed from a reference is on it now. */
static void go_pending(void)
{
    if (!g_go_pending) return;
    unsigned i = 0;
    for (const char *r = a_first(g_list); r; r = a_next(r), i++) {
        char rid[80];
        o_get(r, "id", rid, sizeof rid);
        if (!b_eq(rid, g_go_id)) continue;
        g_go_pending = 0;
        g_go_path[0] = 0;
        g_go_active = g_go_rest[0] != 0;
        open_coll(i);
        return;
    }
}

/* Opens folder [name] of the level shown: what it holds, from its row in
 * the answer (its own row says it once it is open). */
static void enter_folder(const char *name)
{
    if (g_depth + 1 < sizeof g_lvl_files / sizeof g_lvl_files[0]) {
        g_depth++;
        g_lvl_files[g_depth][0] = g_lvl_bytes[g_depth][0] = 0;
        for (const char *q = a_first(o_arr(g_res, "folders")); q; q = a_next(q)) {
            char fn[200];
            o_get(q, "name", fn, sizeof fn);
            if (!b_eq(fn, name)) continue;
            o_get(q, "files", g_lvl_files[g_depth], sizeof g_lvl_files[0]);
            o_get(q, "bytes", g_lvl_bytes[g_depth], sizeof g_lvl_bytes[0]);
            break;
        }
    }
    b_cat(g_prefix, name, sizeof g_prefix);
    b_cat(g_prefix, "/", sizeof g_prefix);
    nav(coll_title());
    coll_info();
    browse();
}

/* Who sees the open torrent, asked of its owner: the same two answers as
 * when it was made, the present one first. */
static void ask_who(void)
{
    b_cpy(g_io, "{\"type\":\"ui.prompt\",\"id\":\"c_who\",\"title\":\"Visibility of ", sizeof g_io);
    b_jesc(g_io, coll_title_top(), sizeof g_io);
    b_cat(g_io, g_private
                    ? "\",\"body\":\"Currently private. Public: anyone can find and open it. The access list is kept and applies again if you make it private.\","
                      "\"chips\":[{\"label\":\"Private\",\"value\":\"private\"},"
                      "{\"label\":\"Public\",\"value\":\"public\"}]}"
                    : "\",\"body\":\"Currently public. Private: only people and groups with access can find and open it. Files already downloaded by others stay with them.\","
                      "\"chips\":[{\"label\":\"Public\",\"value\":\"public\"},"
                      "{\"label\":\"Private\",\"value\":\"private\"}]}",
          sizeof g_io);
    say(g_io);
}

/* ── Commands from the page ───────────────────────────────────────────── */
static void on_command(void)
{
    char cmd[32];
    if (!m_get(g_msg, "command", cmd, sizeof cmd)) return;
    if (b_eq(cmd, "apply_url")) {
        /* A link this wapp claims (manifest provides.links): a reference
         * tapped in a chat, xprs://in/x6abcd-rest?at=x1abcd. */
        char code[600], holder[16] = "";
        if (m_get(g_msg, "code", code, sizeof code)) open_link(code, holder);
        return;
    }
    if (b_eq(cmd, "ready") || b_eq(cmd, "refresh")) {
        load_list();
        if (g_screen == SC_LIST) draw_list();
        return;
    }
    if (g_screen == SC_MODS) {
        if (b_eq(cmd, "m_add")) {
            say("{\"type\":\"ui.prompt\",\"id\":\"m_who\",\"title\":\"Add a moderator\","
                "\"body\":\"Moderators review and approve submitted files. Enter their callsign.\","
                "\"input\":{\"hint\":\"X1...\",\"max\":20},\"confirm\":\"Add\"}");
            return;
        }
        if (b_eq(cmd, "m_remove")) {
            char who[40];
            if (m_get(g_msg, "m_list_id", who, sizeof who) && who[0]) {
                act("dismiss", "who", who);
                snack("Moderator removed");
                draw_mods();
            }
            return;
        }
    }
    if (g_screen == SC_PEOPLE) {
        if (b_eq(cmd, "p_add")) {
            b_cpy(g_io, "{\"type\":\"ui.prompt\",\"id\":\"p_who\",\"title\":\"Add people\","
                        "\"body\":\"Enter a callsign, npub or group (X5). They receive the address by private message.\","
                        "\"input\":{\"hint\":\"X1..., npub1... or X5...\",\"max\":70}", sizeof g_io);
            folder_toggle();
            b_cat(g_io, ",\"confirm\":\"Share\"}", sizeof g_io);
            say(g_io);
            return;
        }
        if (b_eq(cmd, "p_letin") || b_eq(cmd, "p_remove")) {
            char who[40];
            if (m_get(g_msg, "p_list_id", who, sizeof who) && who[0]) {
                if (b_eq(cmd, "p_letin")) {
                    ask(g_wait_invite, "invite", "id", g_id, "who", who, 0, 0);
                } else {
                    act("uninvite", "who", who);
                    snack("Access removed");
                    load_list();
                    draw_people();
                }
            }
            return;
        }
    }
    if (g_screen == SC_COPIES) {
        if (b_eq(cmd, "k_add")) {
            say("{\"type\":\"ui.prompt\",\"id\":\"k_dev\",\"title\":\"Keep on another device\","
                "\"body\":\"The device downloads a full copy by itself. Its owner must have allowed you first.\","
                "\"input\":{\"hint\":\"Callsign of the device, X3...\",\"max\":12},\"confirm\":\"Ask\"}");
            return;
        }
        if (b_eq(cmd, "k_drop")) {
            if (!m_get(g_msg, "k_list_id", g_drop_dev, sizeof g_drop_dev) || !g_drop_dev[0]) return;
            say("{\"type\":\"ui.prompt\",\"id\":\"k_off\",\"title\":\"Stop keeping it there?\","
                "\"body\":\"The device deletes its copy.\",\"confirm\":\"Stop\"}");
            return;
        }
    }
    if (g_screen == SC_SHARING) {
        char hid[20] = "";
        if (b_eq(cmd, "h_add")) {
            say("{\"type\":\"ui.prompt\",\"id\":\"h_who\",\"title\":\"Allow a person\","
                "\"body\":\"They can ask this device to keep full copies of their torrents, up to the size you give. "
                "You can read the files it keeps.\","
                "\"input\":{\"hint\":\"Callsign and GB, for example X1ABCD 100\",\"max\":30},\"confirm\":\"Allow\"}");
            return;
        }
        if (b_eq(cmd, "h_remove")) {
            if (m_get(g_msg, "h_list_id", hid, sizeof hid) && hid[0]) draw_sharing("call", hid, "gb", "0");
            return;
        }
        if (b_eq(cmd, "h_list_tap")) {
            m_get(g_msg, "h_list_id", hid, sizeof hid);
            if (b_eq(hid, "on")) {
                char on[8] = "";
                o_get(g_sharing, "on", on, sizeof on);
                draw_sharing("on", b_eq(on, "false") ? "true" : "false", 0, 0);
            } else if (b_eq(hid, "mb")) {
                say("{\"type\":\"ui.prompt\",\"id\":\"h_mb\",\"title\":\"Space for others\","
                    "\"body\":\"How many GB this device gives to files of the torrents you follow. 0 gives none.\","
                    "\"input\":{\"hint\":\"GB\",\"max\":6},\"confirm\":\"Save\"}");
            }
            return;
        }
    }
    if (b_eq(cmd, "share_open")) {
        g_screen = SC_SHARING;
        open_screen("Sharing", "Sharing");
        draw_sharing(0, 0, 0, 0);
        return;
    }
    if (b_eq(cmd, "nav_back")) {
        if (g_screen == SC_COPIES) { reopen_coll(); return; }
        if (g_screen == SC_FILE || g_screen == SC_SEARCH || g_screen == SC_MODS || g_screen == SC_PEOPLE ||
            g_screen == SC_DETAILS) {
            reopen_coll();
            return;
        }
        if (g_screen == SC_LOOK) { open_details(); return; }
        if (g_screen == SC_EDIT) { reopen_file(); return; }
        if (g_screen == SC_COLL && g_found) { g_found = 0; browse(); return; }
        if (g_screen == SC_COLL && g_prefix[0]) {
            unsigned n = b_len(g_prefix);
            g_prefix[--n] = 0;
            while (n && g_prefix[n - 1] != '/') g_prefix[--n] = 0;
            if (g_depth) g_depth--;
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
        if (was == SC_FILE || was == SC_SEARCH || was == SC_DETAILS) { reopen_coll(); return; }
        if (was == SC_LOOK) { open_details(); return; }
        if (was == SC_EDIT) { reopen_file(); return; }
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
        snack("Stopping");
        return;
    }
    if (b_eq(cmd, "colls_tap")) {
        char id[12];
        if (m_get(g_msg, "colls_id", id, sizeof id)) open_coll(b_atoi(id));
        return;
    }
    if (b_eq(cmd, "new_coll")) {
        pick(PICK_NEW, "folder", "Choose a folder");
        return;
    }
    if (b_eq(cmd, "stats_open")) { open_stats(); return; }
    if (b_eq(cmd, "find_open")) {
        g_screen = SC_FIND;
        g_res[0] = 0;
        open_screen("Find torrents", "Find torrents");
        nav("Find torrents");
        draw_found();
        return;
    }
    if (b_eq(cmd, "ff_go")) {
        char q[104];
        m_get(g_msg, "ff_q", q, sizeof q);
        if (b_len(q) < 2) { snack("Enter at least two letters"); return; }
        g_res[0] = 0;
        ask(g_wait_find, "find", "q", q, 0, 0, 0, 0);
        draw_found();
        return;
    }
    /* What the picture on screen looks like is worked out by the core, then
     * looked for as words are. */
    if (b_eq(cmd, "f_similar")) {
        ask(g_wait_like, "likeness", "id", g_id, "path", g_fpath, 0, 0);
        return;
    }
    if (b_eq(cmd, "ff_list_tap")) {
        char id[12], link[600], holder[16] = "";
        if (!m_get(g_msg, "ff_list_id", id, sizeof id) || id[0] < '0' || id[0] > '9') return;
        const char *p = a_first(o_arr(g_res, "rows"));
        for (unsigned i = b_atoi(id); p && i; i--) p = a_next(p);
        if (!p || !o_get(p, "address", link, sizeof link)) return;
        say("{\"type\":\"ui.screen.close\"}");
        g_screen = SC_LIST;
        open_link(link, holder);
        if (g_screen == SC_LIST) draw_list();
        return;
    }
    if (b_eq(cmd, "st_tiles_tap")) {
        char id[16];
        if (m_get(g_msg, "st_tiles_id", id, sizeof id) && b_starts(id, "c:")) open_coll(b_atoi(id + 2));
        return;
    }
    if (b_eq(cmd, "follow_open")) {
        g_screen = SC_FOLLOW;
        open_screen("Follow", "Follow a torrent");
        field_str("fo_id", "");
        field_str("fo_holder", "");
        field_str("fo_mode", "notify");
        return;
    }
    if (b_eq(cmd, "fo_go")) {
        char line[300], id[80], holder[16], mode[12], name[96], rest[240] = "";
        m_get(g_msg, "fo_id", line, sizeof line);
        m_get(g_msg, "fo_holder", holder, sizeof holder);
        m_get(g_msg, "fo_mode", mode, sizeof mode);
        char alone[8] = "";
        m_get(g_msg, "fo_alone", alone, sizeof alone);
        g_follow_alone = b_eq(alone, "true") || b_eq(alone, "1");
        name[0] = 0;
        upper(holder);
        int read = link_line(line, id, sizeof id, rest, sizeof rest, holder, sizeof holder);
        if (read < 0) { same_name(); return; }
        if (read) {
            /* A reference: opened if it is here, else followed from the
             * station given and opened where it points once it comes. */
            say("{\"type\":\"ui.screen.close\"}");
            g_screen = SC_LIST;
            go_ref(id, rest, holder);
            if (g_screen == SC_LIST) draw_list();
            return;
        }
        if (
            !shared_line(line, id, sizeof id, name, sizeof name, holder[0] ? 0 : holder, sizeof holder)) {
            snack("Paste the torrent address");
            return;
        }
        /* An X6 needs no holder: the archivers are asked where it is. */
        if (!holder[0] && !(id[0] == 'X' && id[1] == '6')) { snack("Enter the holding station"); return; }
        for (const char *r = a_first(g_list); r; r = a_next(r)) {
            char rid[80], role[12];
            o_get(r, "id", rid, sizeof rid);
            o_get(r, "role", role, sizeof role);
            if (b_eq(rid, id) && !b_eq(role, "followed")) {
                snack(b_eq(role, "own") ? "This is your torrent" : "Already kept on this device");
                return;
            }
        }
        b_cpy(g_id, id, sizeof g_id);
        b_cpy(g_holder, holder, sizeof g_holder);
        b_cpy(g_name, name, sizeof g_name);
        int priv = has_word(line, "(private)");
        if (act2("follow", "mode", priv ? "notify" : (mode[0] ? mode : "notify"),
                 "private", priv ? "true" : "false") != 0) { snack("Could not follow"); return; }
        if (g_follow_alone) act("alone", "on", "true");
        g_follow_alone = 0;
        snack(priv ? "Following. Access depends on the owner"
                   : "Following");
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
    if (g_screen == SC_COLL || g_screen == SC_FILE || g_screen == SC_DETAILS || g_screen == SC_LOOK ||
        g_screen == SC_EDIT) {
        if (b_eq(cmd, "c_link") || b_eq(cmd, "f_link")) {
            if (g_screen == SC_FILE || g_screen == SC_EDIT) {
                const char *f = wapp_ai__get(g_file, g_file + b_len(g_file), "file");
                char t[200] = "";
                if (f && *f == '{' && !o_get(f, "title", t, sizeof t)) o_get(f, "name", t, sizeof t);
                if (!t[0]) {
                    const char *sl = g_fpath;
                    for (const char *c = g_fpath; *c; c++) if (*c == '/') sl = c + 1;
                    b_cpy(t, sl, sizeof t);
                }
                share_link(t, g_fpath);
            } else if (g_screen == SC_COLL && !g_found) {
                share_link(coll_title(), g_prefix);
            } else {
                share_link(coll_title_top(), "");
            }
            return;
        }
        if (b_eq(cmd, "c_look")) { open_look(); return; }
        if (b_eq(cmd, "d_list_tap")) {
            char id[16];
            if (!m_get(g_msg, "d_list_id", id, sizeof id)) return;
            if (b_eq(id, "lnk")) share_link(coll_title_top(), "");
            else if (b_eq(id, "look")) open_look();
            else if (b_eq(id, "copies")) open_copies();
            else if (b_eq(id, "who")) ask_who();
            else if (b_starts(id, "src:")) {
                unsigned n = b_atoi(id + 4);
                if (n < g_src_n && n < SRC_MAX)
                    show_text("A folder on this device",
                              g_src[n], g_src[n]);
            }
            else if (b_eq(id, "left")) {
                char body[3400] = "Names may contain letters, digits and spaces; files also . - _ ( ), folders also - and _. "
                                  "Rename these items and refresh to include them.\n\n";
                b_cat(body, g_left_text, sizeof body);
                show_text("Skipped files", body, g_left_text);
            }
            else if (b_starts(id, "i:")) {
                unsigned n = b_atoi(id + 2);
                if (n < 1 || n > ABOUT_MAX || n > g_about_n) return;
                /* "Seen by: it can be found…" reads as the title "Seen by"
                 * over the value, then the rest of the label. */
                char title[80], body[400];
                b_cpy(title, g_about_lab[n - 1], sizeof title);
                b_cpy(body, g_about_val[n - 1], sizeof body);
                char *colon = 0;
                for (char *c = title; *c; c++) if (*c == ':') { colon = c; break; }
                if (colon) {
                    *colon = 0;
                    const char *rest = colon + 1;
                    while (*rest == ' ') rest++;
                    b_cat(body, "\n\n", sizeof body);
                    char up[2] = {*rest >= 'a' && *rest <= 'z' ? (char)(*rest - 32) : *rest, 0};
                    if (*rest) { b_cat(body, up, sizeof body); b_cat(body, rest + 1, sizeof body); }
                } else if (b_len(title) > 40) {
                    /* A long label is the explanation itself. */
                    b_cat(body, "\n\n", sizeof body);
                    b_cat(body, title, sizeof body);
                    b_cpy(title, g_about_val[n - 1], sizeof title);
                }
                show_text(title, body, g_about_val[n - 1]);
            }
            return;
        }
        if (b_eq(cmd, "lk_list_tap")) {
            char id[40];
            if (!m_get(g_msg, "lk_list_id", id, sizeof id)) return;
            char key[100] = "look:";
            b_cat(key, g_id, sizeof key);
            if (b_starts(id, "i:")) set_look(id + 2, 0);
            else if (b_starts(id, "t:")) set_look(0, id + 2);
            else if (b_eq(id, "reset")) hal_kv_delete(key, b_len(key));
            draw_look();
            return;
        }
        if (b_eq(cmd, "f_edit")) { if (b_eq(g_role, "own")) open_edit(); return; }
        if (b_eq(cmd, "e_save")) {
            char title[200] = "", desc[600] = "", tags[300] = "";
            m_get(g_msg, "e_title", title, sizeof title);
            m_get(g_msg, "e_desc", desc, sizeof desc);
            m_get(g_msg, "e_tags", tags, sizeof tags);
            const char *kv[] = {"id", g_id, "path", g_fpath, "title", title, "description", desc, "tags", tags};
            ask_kv(g_wait_meta, "describe_as", kv, 5);
            snack("Saving");
            return;
        }
        if (b_eq(cmd, "c_items_tap")) {
            char id[220];
            if (!m_get(g_msg, "c_items_id", id, sizeof id)) return;
            if (b_starts(id, "d:")) {
                g_go_active = 0;
                enter_folder(id + 2);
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
        if (b_eq(cmd, "c_about")) { open_details(); return; }
        if (b_eq(cmd, "c_who")) { if (b_eq(g_role, "own")) ask_who(); return; }
        if (b_eq(cmd, "c_rescan")) {
            if (!b_eq(g_role, "own")) return;
            if (act2("rescan", "asked", "true", 0, 0) == 0)
                snack("Refreshing");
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
            snack("Stopping");
            return;
        }
        if (b_eq(cmd, "o_yes") || b_eq(cmd, "o_no")) {
            int yes = b_eq(cmd, "o_yes");
            act("answer", "yes", yes ? "true" : "false");
            g_asked = 0;
            g_moderating = yes;
            snack(yes ? "You are now a moderator" : "Declined");
            draw_items();
            return;
        }
        if (b_eq(cmd, "c_people")) {
            b_cpy(g_share_under, g_prefix, sizeof g_share_under);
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
        if (b_eq(cmd, "c_submit")) { pick(PICK_SEND, "file", "Choose a file"); return; }
        if (b_eq(cmd, "s_accept") || b_eq(cmd, "s_refuse")) {
            char id[40];
            if (!m_get(g_msg, "c_items_id", id, sizeof id) || !b_starts(id, "s:")) return;
            if (b_eq(cmd, "s_accept")) {
                ask(g_wait_accept, "accept", "id", g_id, "sub", id + 2, 0, 0);
            } else {
                act("refuse", "sub", id + 2);
                snack("Refused");
                browse();
            }
            return;
        }
        if (b_eq(cmd, "c_get")) {
            ask(g_wait_dl, "download", "id", g_id, "path", g_prefix, 0, 0);
            return;
        }
        if (b_eq(cmd, "c_keep")) {
            if (act("keep", 0, 0) == 0) snack("Keeping a full copy");
            return;
        }
        if (b_eq(cmd, "c_ask")) { act("ask", 0, 0); snack("Checking for updates"); return; }
        if (b_eq(cmd, "c_notify")) { act("mode", "mode", "notify"); snack("Downloads: notify only"); return; }
        if (b_eq(cmd, "c_wifi")) { act("mode", "mode", "wifi"); snack("Downloads: Wi-Fi only"); return; }
        if (b_eq(cmd, "c_any")) { act("mode", "mode", "any"); snack("Downloads: any network"); return; }
        if (b_eq(cmd, "c_copies")) { open_copies(); return; }
        if (b_eq(cmd, "c_alone") || b_eq(cmd, "c_unalone")) {
            int on = b_eq(cmd, "c_alone");
            act("alone", "on", on ? "true" : "false");
            snack(on ? "Followed privately. Nothing of it is shared" : "Followed publicly. This device shares it too");
            return;
        }
        if (b_eq(cmd, "c_forget")) {
            b_cpy(g_io, "{\"type\":\"ui.prompt\",\"id\":\"c_forget\",\"title\":\"Remove ", sizeof g_io);
            b_jesc(g_io, coll_title_top(), sizeof g_io);
            b_cat(g_io, "?\",\"body\":\"It will no longer be shared from this device. Your files are not deleted.\","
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
        if (b_eq(cmd, "f_open")) { open_now(g_fpath); return; }
        if (b_eq(cmd, "f_play")) {
            ask(g_wait_open, "play", "id", g_id, "path", g_fpath, 0, 0);
            snack("Opening");
            return;
        }
        if (b_eq(cmd, "f_comp_tap")) {
            char id[16];
            if (!m_get(g_msg, "f_comp_id", id, sizeof id)) return;
            if (b_eq(id, "edit")) { if (b_eq(g_role, "own")) open_edit(); return; }
            if (b_eq(id, "title") || b_eq(id, "desc") || b_eq(id, "tags")) {
                const char *f = wapp_ai__get(g_file, g_file + b_len(g_file), "file");
                char v[600] = "";
                if (f && *f == '{') {
                    if (b_eq(id, "tags")) file_tags(f, v, sizeof v);
                    else o_get(f, b_eq(id, "title") ? "title" : "description", v, sizeof v);
                }
                if (v[0]) show_text(b_eq(id, "title") ? "Title" : b_eq(id, "desc") ? "Description" : "Tags", v, v);
                return;
            }
            if (b_eq(id, "ref") || b_eq(id, "where")) {
                /* Its name on the network, to copy (or its place). */
                b_cpy(g_io, b_eq(id, "ref") ? "{\"type\":\"ui.prompt\",\"id\":\"noop\",\"title\":\"Fingerprint\","
                                              "\"body\":\"SHA-256 of the file content.\\n\\n"
                                            : "{\"type\":\"ui.prompt\",\"id\":\"noop\",\"title\":\"Where it is\",\"body\":\"",
                      sizeof g_io);
                b_jesc(g_io, b_eq(id, "ref") ? g_fref : g_fpath, sizeof g_io);
                b_cat(g_io, "\",\"copy\":\"", sizeof g_io);
                b_jesc(g_io, b_eq(id, "ref") ? g_fref : g_fpath, sizeof g_io);
                b_cat(g_io, "\",\"cancel\":\"Close\"}", sizeof g_io);
                say(g_io);
                return;
            }
            if (!b_starts(id, "c:")) return;
            const char *p = a_first(o_arr(g_file, "companions"));
            for (unsigned i = b_atoi(id + 2); p && i; i--) p = a_next(p);
            if (!p) return;
            char path[512], ref[96], size[24];
            o_get(p, "path", path, sizeof path);
            o_get(p, "ref", ref, sizeof ref);
            o_get(p, "size", size, sizeof size);
            open_file(path, ref, size);
            return;
        }
    }
}

/* Sent here by another wapp on one of its own torrents (Homepage's Photos,
 * Music and Files): `view.open` with the torrent's id opens it. */
static void open_view(void)
{
    char v[80];
    if (!m_get(g_msg, "view", v, sizeof v) || !v[0]) return;
    load_list();
    unsigned i = 0;
    for (const char *p = a_first(g_list); p; p = a_next(p), i++) {
        char id[80];
        if (o_get(p, "id", id, sizeof id) && b_eq(id, v)) { open_coll(i); return; }
    }
    draw_list();
}

#include "terminal.h"

/* ── Entry points ─────────────────────────────────────────────────────── */
int32_t module_init(void)
{
    static const char t1[] = "core.collections";
    hal_event_subscribe(t1, sizeof t1 - 1);
    g_term = hal_ui_attached() == 2;
    if (g_term) return 0;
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
        if (g_term) { t_message(); continue; }
        char type[24] = "";
        if (m_get(g_msg, "type", type, sizeof type) && b_eq(type, "fs.picked")) { on_picked(); continue; }
        if (b_eq(type, "view.open")) { open_view(); continue; }
        char cmd[16];
        if (m_get(g_msg, "command", cmd, sizeof cmd) && b_eq(cmd, "prompt")) { on_prompt(); continue; }
        on_command();
    }
    return 0;
}

/* No clock: the core says when anything changed. */
int32_t module_tick_interval_ms(void) { return 0; }

void module_destroy(void) {}
