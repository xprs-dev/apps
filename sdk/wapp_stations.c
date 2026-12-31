/*
 * wapp_stations.c -- see wapp_stations.h.
 *
 * Lifted from Check-in 0.6 ("Stations everywhere", ci_pos_square) the second
 * time a wapp needed it (Mesh's map), with what the portal's map has besides:
 * service tags, stations with no place, the heard ones, search and filters.
 */
#include "../hal/xprs_wasm_hal.h"
#include "util.h"
#include "wapp_stations.h"
#include "wapp_i18n.h"
#include "wapp_xprs.h"

/* ── pure helpers ─────────────────────────────────────────────────────── */

/* One decimal number with at most [maxint] integer digits; its value into
 * [v] times 1e7 (truncated past seven decimals). */
static int dec7(const char **pp, long *v, int maxint)
{
    const char *p = *pp;
    int neg = 0, nint = 0, nfrac = 0;
    long iv = 0, fv = 0;
    if (*p == '-') { neg = 1; p++; }
    while (*p >= '0' && *p <= '9') { if (++nint > maxint) return 0; iv = iv * 10 + (*p++ - '0'); }
    if (!nint) return 0;
    if (*p == '.') {
        p++;
        while (*p >= '0' && *p <= '9') {
            if (nfrac < 7) { fv = fv * 10 + (*p - '0'); nfrac++; }
            p++;
        }
        if (!nfrac) return 0;
    }
    while (nfrac < 7) { fv *= 10; nfrac++; }
    *v = (iv * 10000000L + fv) * (neg ? -1 : 1);
    *pp = p;
    return 1;
}

int wst_pos_parse(const char *pos, long *lat7, long *lon7)
{
    const char *p = pos;
    long la, lo;
    if (!p || !*p || !dec7(&p, &la, 2) || *p != ',') return 0;
    p++;
    if (!dec7(&p, &lo, 3) || *p) return 0;
    if (la < -900000000L || la > 900000000L || lo < -1800000000L || lo > 1800000000L) return 0;
    if (lat7) *lat7 = la;
    if (lon7) *lon7 = lo;
    return 1;
}

int wst_pos_ok(const char *pos) { return wst_pos_parse(pos, 0, 0); }

/* cos(x) for |x| <= pi/2 (a latitude), by its series: no libm in a wapp. */
static double cos_lat(double x)
{
    double x2 = x * x;
    return 1 - x2 / 2 + x2 * x2 / 24 - x2 * x2 * x2 / 720 + x2 * x2 * x2 * x2 / 40320;
}

long wst_dist_m(const char *a, const char *b)
{
    long la1, lo1, la2, lo2;
    if (!wst_pos_parse(a, &la1, &lo1) || !wst_pos_parse(b, &la2, &lo2)) return -1;
    const double rad = 3.14159265358979 / 180.0 / 1e7;
    double dlat = (double)(la2 - la1) * rad;
    long dl = lo2 - lo1;
    if (dl > 1800000000L) dl -= 3600000000L;
    if (dl < -1800000000L) dl += 3600000000L;
    double dlon = (double)dl * rad * cos_lat((double)(la1 + la2) / 2 * rad);
    double d2 = dlat * dlat + dlon * dlon, r = d2;
    if (d2 <= 0) return 0;
    for (int i = 0; i < 30; i++) r = (r + d2 / r) / 2;   /* sqrt, Newton */
    return (long)(r * 6371000.0 + 0.5);
}

void wst_dist_text(long m, char *out, unsigned cap)
{
    out[0] = 0;
    if (m < 0) return;
    if (m < 1000) {
        al_cat_u(out, (unsigned long long)((m + 5) / 10 * 10), cap);
        al_cat(out, " m", cap);
    } else if (m < 10000) {
        long d = (m + 50) / 100;
        al_cat_u(out, (unsigned long long)(d / 10), cap);
        al_cat(out, ".", cap);
        al_cat_u(out, (unsigned long long)(d % 10), cap);
        al_cat(out, " km", cap);
    } else {
        al_cat_u(out, (unsigned long long)((m + 500) / 1000), cap);
        al_cat(out, " km", cap);
    }
}

/* Degrees times 1e7 as text with four decimals (eleven metres). */
static void deg4(char *d, unsigned cap, long v)
{
    if (v < 0) { al_cat(d, "-", cap); v = -v; }
    al_cat_u(d, (unsigned long long)(v / 10000000L), cap);
    al_cat(d, ".", cap);
    long f = (v % 10000000L) / 1000L;
    char t[5] = { (char)('0' + f / 1000), (char)('0' + f / 100 % 10),
                  (char)('0' + f / 10 % 10), (char)('0' + f % 10), 0 };
    al_cat(d, t, cap);
}

int wst_pos_norm(const char *in, char *out, unsigned cap)
{
    long la, lo;
    out[0] = 0;
    if (!wst_pos_parse(in, &la, &lo)) return 0;
    deg4(out, cap, la);
    al_cat(out, ",", cap);
    deg4(out, cap, lo);
    return 1;
}

/* One coordinate of a pos: value with its redaction bars (U+2588, UTF-8
 * E2 96 88) dropped: the readable digits into [shown], and whether any bar
 * was there. 0 when a byte other than a digit, '-', '.' or a bar appears. */
static int unbar(const char *s, unsigned n, char *shown, unsigned cap, int *barred)
{
    unsigned k = 0;
    *barred = 0;
    for (unsigned i = 0; i < n; i++) {
        if ((unsigned char)s[i] == 0xE2 && i + 2 < n &&
            (unsigned char)s[i + 1] == 0x96 && (unsigned char)s[i + 2] == 0x88) {
            *barred = 1;
            i += 2;
            continue;
        }
        char c = s[i];
        if (!((c >= '0' && c <= '9') || c == '-' || c == '.')) return 0;
        if (k + 1 >= cap) return 0;
        shown[k++] = c;
    }
    shown[k] = 0;
    return k > 0;
}

/* The middle of the square [shown] names when its last digits are hidden,
 * times 1e7: 38 is anywhere from 38 to 39, so 38.5; -9 is -9.5. [half7]
 * gets the square's half-width. Unchanged when nothing was hidden. */
static int coord(const char *s, unsigned n, int maxint, long *v7, long *half7)
{
    char shown[24];
    int barred;
    if (!unbar(s, n, shown, sizeof shown, &barred)) return 0;
    const char *p = shown;
    if (!dec7(&p, v7, maxint) || *p) return 0;
    if (!barred) return 1;
    int dec = 0;
    for (const char *q = shown; *q; q++) if (*q == '.') { dec = (int)al_len(q + 1); break; }
    long unit = 10000000L;
    for (int i = 0; i < dec && unit > 1; i++) unit /= 10;
    long h = unit / 2;
    *v7 += shown[0] == '-' ? -h : h;
    if (h > *half7) *half7 = h;
    return 1;
}

int wst_pos_square(const char *pos, char *mid, unsigned cap, long *half_m)
{
    mid[0] = 0;
    *half_m = 0;
    if (!pos) return 0;
    const char *comma = pos;
    while (*comma && *comma != ',') comma++;
    if (*comma != ',') return 0;
    long la, lo, h7 = 0;
    if (!coord(pos, (unsigned)(comma - pos), 2, &la, &h7) ||
        !coord(comma + 1, al_len(comma + 1), 3, &lo, &h7)) return 0;
    if (la < -900000000L || la > 900000000L || lo < -1800000000L || lo > 1800000000L) return 0;
    deg4(mid, cap, la);
    al_cat(mid, ",", cap);
    deg4(mid, cap, lo);
    /* A degree of latitude is 111.32 km. */
    *half_m = (long)((long long)h7 * 111320LL / 10000000LL);
    return 1;
}

int wst_xprs_call(const char *call)
{
    if (!call || call[0] != 'X' || call[1] < '1' || call[1] > '5') return 0;
    int n = 0;
    const char *p = call + 2;
    for (; *p && *p != '-'; p++, n++)
        if (!((*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9'))) return 0;
    return n >= 2 && n <= 6;
}

void wst_base_call(char *out, unsigned cap, const char *call)
{
    unsigned k = 0;
    while (call[k] && call[k] != '-' && k + 1 < cap) { out[k] = call[k]; k++; }
    out[k] = 0;
}

void wst_who(char *out, unsigned cap, const char *nick, const char *call)
{
    out[0] = 0;
    /* A name that is the callsign itself says nothing more. */
    if (!nick || !nick[0] || al_eq(nick, call)) { al_cpy(out, call, cap); return; }
    al_cpy(out, nick, cap);
    al_cat(out, " (", cap);
    al_cat(out, call, cap);
    al_cat(out, ")", cap);
}

void wst_ago(char *out, unsigned cap, unsigned long long ts, unsigned long long now)
{
    unsigned long long s = now > ts ? now - ts : 0;
    out[0] = 0;
    if (s < 120) { wtr_ago(out, cap, WTR_AGO_NOW, 0); return; }
    if (s < 7200) wtr_ago(out, cap, WTR_AGO_MIN, s / 60);
    else if (s < 172800) wtr_ago(out, cap, WTR_AGO_H, s / 3600);
    else wtr_ago(out, cap, WTR_AGO_D, s / 86400);
}

/* The portal's MAP_TAG_NAMES, plus how a station is heard. */
static const char *const TAG_NAMES[][2] = {
    {"serve:archive", "Archives"}, {"serve:relay", "Relays"}, {"serve:internet", "Internet"},
    {"serve:aprs", "APRS"}, {"serve:files", "Files"}, {"serve:meshtastic", "Meshtastic"},
    {"source:solar", "Solar"}, {"source:battery", "Battery"}, {"source:mains", "Mains power"},
    {"reach:local", "Nearby"}, {"reach:regional", "Regional"}, {"reach:global", "Global"},
    {"placed", "On the map"}, {"key", "Can be messaged"},
};

void wst_tag_name(const char *tag, char *out, unsigned cap)
{
    for (unsigned i = 0; i < sizeof TAG_NAMES / sizeof TAG_NAMES[0]; i++)
        if (al_eq(tag, TAG_NAMES[i][0])) { al_cpy(out, TAG_NAMES[i][1], cap); return; }
    const char *v = tag;
    for (const char *p = tag; *p; p++) if (*p == ':') { v = p + 1; break; }
    al_cpy(out, v, cap);
    if (out[0] >= 'a' && out[0] <= 'z') out[0] = (char)(out[0] - 32);
}

/* ── the database ─────────────────────────────────────────────────────── */
static int32_t g_db = -1;
static wst_opts_t g_o;
static char g_me[16];
static char g_par[1024];
static char g_one[4096];          /* one small answer */
static char g_obj[2048];          /* one row of an answer */

static unsigned long long now_s(void) { return hal_time_epoch(); }

static void p_begin(void) { al_cpy(g_par, "[", sizeof g_par); }
static void p_sep(void) { if (al_len(g_par) > 1) al_cat(g_par, ",", sizeof g_par); }
static void p_str(const char *s)
{
    p_sep();
    al_cat(g_par, "\"", sizeof g_par);
    al_jesc(g_par, s, sizeof g_par);
    al_cat(g_par, "\"", sizeof g_par);
}
static void p_int(unsigned long long v) { p_sep(); al_cat_u(g_par, v, sizeof g_par); }
static void p_end(void) { al_cat(g_par, "]", sizeof g_par); }

/* Statements sent to the store so far: what a test counts (a pass over a
 * thousand stations that changed nothing must cost none per station). */
static unsigned long g_calls;
unsigned long wst_db_calls(void) { return g_calls; }

static int exec_(const char *sql, int params)
{
    if (g_db < 0) return -1;
    g_calls++;
    return hal_db_exec(g_db, sql, al_len(sql), params ? g_par : 0, params ? al_len(g_par) : 0);
}

static int query_(const char *sql, int params, char *out, unsigned cap)
{
    if (g_db < 0) { out[0] = 0; return 0; }
    g_calls++;
    int32_t n = hal_db_query(g_db, sql, al_len(sql), params ? g_par : 0, params ? al_len(g_par) : 0,
                             out, cap - 1);
    if (n <= 0) { out[0] = 0; return n < 0 ? n : 0; }
    out[n] = 0;
    return n;
}

/* The first element of a JSON array answer. */
static const char *rows_of(const char *a)
{
    while (*a && *a != '[') a++;
    return *a == '[' ? a + 1 : a;
}

static unsigned long long u_of(const char *s)
{
    unsigned long long v = 0;
    for (; *s >= '0' && *s <= '9'; s++) v = v * 10 + (unsigned)(*s - '0');
    return v;
}

static unsigned long long json_u(const char *row, const char *key)
{
    char v[24];
    return al_json(row, key, v, sizeof v) ? u_of(v) : 0;
}

static int one_int(const char *sql, int params)
{
    if (query_(sql, params, g_one, sizeof g_one) <= 0) return 0;
    if (!al_json_next(rows_of(g_one), g_obj, sizeof g_obj)) return 0;
    return (int)json_u(g_obj, "n");
}

static void kv_put_u(const char *k, unsigned long long v)
{
    char t[24] = "";
    al_cat_u(t, v, sizeof t);
    hal_kv_set(k, al_len(k), t, al_len(t));
}

static unsigned long long kv_u(const char *k)
{
    char v[24];
    uint32_t n = hal_kv_get(k, al_len(k), v, sizeof v - 1);
    v[n < sizeof v ? n : 0] = 0;
    return u_of(v);
}

static void say(const char *m) { hal_msg_send(m, al_len(m)); }

/* Recent enough to be on the map. */
static unsigned long long recent_floor(void)
{
    /* The core's list is the day: every row it names counts, with no clock
     * of our own on top (a row at the edge of the 24 h fell out between the
     * core's answer and the drawing, and All was two short of the core). */
    if (g_o.active_from_core) return 1;
    unsigned long long n = now_s(), r = g_o.recent_s ? g_o.recent_s : 7ULL * 86400ULL;
    return n > r ? n - r : 0;
}

/* Kept at all: newer than forget_s (0 when every station is kept). */
static unsigned long long forget_floor(void)
{
    unsigned long long n = now_s();
    return g_o.forget_s && n > g_o.forget_s ? n - g_o.forget_s : 0;
}

/* Shown in the list and its counts: recent ones only when the wapp asked. */
static unsigned long long list_floor(void) { return g_o.list_recent ? recent_floor() : 0; }

/* Heard now: a reach is a word about the last quarter of an hour. */
#define WST_HEARD_S 900ULL
static unsigned long long heard_floor(void)
{
    unsigned long long n = now_s();
    return n > WST_HEARD_S ? n - WST_HEARD_S : 0;
}

static void memo_clear(void);
static void nets_load(void);
static int g_batch, g_batch_open;

void wst_init(int32_t db, const wst_opts_t *o)
{
    g_db = db;
    if (o) g_o = *o;
    if (!g_o.color) g_o.color = "#ffa86a";   /* the portal's accent */
    /* Check-in 0.6 made this table with its first six columns; what the
     * list and the filters need came after, added once to a store that has
     * the old shape (rows written before an ADD COLUMN read as empty). */
    memo_clear();
    g_batch = g_batch_open = 0;
    /* A table already in today's shape answers this one read, and nothing
     * else is run: the checks below were four statements at every start,
     * the last of them a rewrite of every row (Mesh on a phone took over a
     * second to open, app/docs/performance.md 8.52). */
    int rule_set = 0;
    {
        char rule[8] = "";
        hal_kv_get("pl_rule", 7, rule, sizeof rule - 1);
        rule_set = al_eq(rule, g_o.active_from_core ? "core" : "seen");
    }
    nets_load();
    if (rule_set && query_("SELECT net FROM places LIMIT 1", 0, g_one, sizeof g_one) >= 0) return;
    exec_("CREATE TABLE IF NOT EXISTS places (call TEXT PRIMARY KEY, nick TEXT,"
          " pos TEXT, half INTEGER, pts INTEGER, seen INTEGER)", 0);
    if (query_("SELECT last FROM places LIMIT 1", 0, g_one, sizeof g_one) < 0) {
        exec_("ALTER TABLE places ADD COLUMN serve TEXT", 0);
        exec_("ALTER TABLE places ADD COLUMN src TEXT", 0);
        exec_("ALTER TABLE places ADD COLUMN sts INTEGER", 0);
        exec_("ALTER TABLE places ADD COLUMN key TEXT", 0);
        exec_("ALTER TABLE places ADD COLUMN kts INTEGER", 0);
        exec_("ALTER TABLE places ADD COLUMN reach TEXT", 0);
        exec_("ALTER TABLE places ADD COLUMN hts INTEGER", 0);
        exec_("ALTER TABLE places ADD COLUMN last INTEGER", 0);
        exec_("UPDATE places SET serve = '', src = '', sts = 0, key = '', kts = 0,"
              " reach = '', hts = 0, last = seen", 0);
    }
    /* The core's activity time (wst_active_sync). */
    if (query_("SELECT act FROM places LIMIT 1", 0, g_one, sizeof g_one) < 0) {
        exec_("ALTER TABLE places ADD COLUMN act INTEGER", 0);
        exec_("UPDATE places SET act = 0", 0);
    }
    /* The network a station is on, as the core says it (wst_active_sync):
     * empty for XPRS, else its word ("meshtastic", "aprs"). */
    if (query_("SELECT net FROM places LIMIT 1", 0, g_one, sizeof g_one) < 0) {
        exec_("ALTER TABLE places ADD COLUMN net TEXT", 0);
        exec_("UPDATE places SET net = ''", 0);
    }
    /* "Last heard" by the rule in force, for rows written under another. */
    if (g_o.active_from_core) exec_("UPDATE places SET last = act", 0);
    hal_kv_set("pl_rule", 7, g_o.active_from_core ? "core" : "seen", 4);
}

void wst_me(const char *call) { wst_base_call(g_me, sizeof g_me, call ? call : ""); }

void wst_follow(void)
{
    hal_xprs_follow_kind("identity", 8, 1);
    hal_xprs_follow_kind("service", 7, 1);
}

/* ── one station into the copy ────────────────────────────────────────── */
typedef struct {
    char nick[48], pos[40], serve[96], src[24], key[80], reach[12], net[16];
    long half;
    unsigned long long pts, seen, sts, kts, hts, act;
    int had;
} st_row_t;

/* ── what the table holds, kept in memory ─────────────────────────────────
 *
 * Every pass over who is heard and who is active asked the table for each
 * station's row to learn that nothing had changed: a statement per station,
 * a few hundred to a few thousand a pass, every few seconds while the page
 * is open (4,861 statements and 1.5 s in a minute on a phone, the thread
 * that draws held 200 to 800 ms at each). The four values those passes
 * compare are kept here by callsign, sorted: read once in pages when first
 * needed, and kept in step by every read and write of a row. A pass that
 * changes nothing sends no statement. A callsign or a reach too long for a
 * line, or more stations than lines, goes the old way. */
#define WST_MEMO_MAX 5600
typedef struct {
    char call[16], reach[10], had, net;   /* net: on another network */
    unsigned at;                 /* its place, as one number; 0: not looked at yet */
    unsigned long long act, hts;
} memo_t;
static memo_t g_memo[WST_MEMO_MAX];
static int g_memon, g_memo_seeded, g_memo_whole;
static int g_batch, g_batch_open;

static void memo_clear(void) { g_memon = 0; g_memo_seeded = 0; g_memo_whole = 0; }

static int memo_cmp(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return (unsigned char)*a - (unsigned char)*b;
}

/* Where [call] is (found 1) or belongs (found 0). */
static int memo_at(const char *call, int *found)
{
    int lo = 0, hi = g_memon - 1;
    *found = 0;
    while (lo <= hi) {
        int mid = (lo + hi) / 2, c = memo_cmp(g_memo[mid].call, call);
        if (!c) { *found = 1; return mid; }
        if (c < 0) lo = mid + 1; else hi = mid - 1;
    }
    return lo;
}

static unsigned place_of(const char *pos)
{
    unsigned h = 5381;
    for (const char *q = pos; *q; q += 1) h = h * 33 + (unsigned char)*q;
    return h ? h : 1;
}

static void memo_put(const char *call, const st_row_t *r)
{
    if (!g_memo_seeded) return;
    int found, i = memo_at(call, &found);
    if (al_len(call) >= sizeof g_memo[0].call || al_len(r->reach) >= sizeof g_memo[0].reach) {
        /* Does not fit a line: not kept, and no old line of it either. */
        if (found) {
            for (int k = i; k + 1 < g_memon; k++) g_memo[k] = g_memo[k + 1];
            g_memon--;
        }
        if (r->had) g_memo_whole = 0;
        return;
    }
    if (!found) {
        if (g_memon >= WST_MEMO_MAX) { if (r->had) g_memo_whole = 0; return; }
        for (int k = g_memon; k > i; k--) g_memo[k] = g_memo[k - 1];
        g_memon++;
        al_cpy(g_memo[i].call, call, sizeof g_memo[i].call);
    }
    al_cpy(g_memo[i].reach, r->reach, sizeof g_memo[i].reach);
    g_memo[i].had = (char)(r->had ? 1 : 0);
    g_memo[i].net = (char)(r->net[0] ? 1 : 0);
    g_memo[i].act = r->act;
    g_memo[i].hts = r->hts;
    g_memo[i].at = place_of(r->pos);
}

/* The whole table's four values, a page of 200 by callsign at a time. */
static void memo_seed(void)
{
    static char rows[24576];
    char after[16] = "";
    if (g_memo_seeded) return;
    g_memon = 0;
    g_memo_seeded = 1;
    g_memo_whole = 1;
    for (;;) {
        p_begin(); p_str(after); p_end();
        if (query_("SELECT call, reach, act, hts, net FROM places WHERE call > ? ORDER BY call LIMIT 200",
                   1, rows, sizeof rows) <= 0) break;
        const char *p = rows_of(rows);
        int got = 0;
        while (p && (p = al_json_next(p, g_obj, sizeof g_obj)) != 0) {
            st_row_t r;
            char call[16];
            got++;
            if (!al_json(g_obj, "call", call, sizeof call) || !call[0]) continue;
            for (unsigned i = 0; i < sizeof r; i++) ((char *)&r)[i] = 0;
            r.had = 1;
            al_json(g_obj, "reach", r.reach, sizeof r.reach);
            al_json(g_obj, "net", r.net, sizeof r.net);
            r.act = json_u(g_obj, "act");
            r.hts = json_u(g_obj, "hts");
            al_cpy(after, call, sizeof after);
            memo_put(call, &r);
        }
        if (got < 200) break;
    }
}

/* The line of [call], or 0 when the table has to be asked. */
static const memo_t *memo_of(const char *call)
{
    memo_seed();
    if (al_len(call) >= sizeof g_memo[0].call) return 0;
    int found, i = memo_at(call, &found);
    return found ? &g_memo[i] : 0;
}

/* Writes between wst_batch(1) and wst_batch(0) are one commit; nothing is
 * sent when nothing was written. */
void wst_batch(int on)
{
    if (on) { g_batch = 1; return; }
    if (g_batch_open) exec_("COMMIT", 0);
    g_batch = g_batch_open = 0;
}

static void row_read(const char *call, st_row_t *r)
{
    for (unsigned i = 0; i < sizeof *r; i++) ((char *)r)[i] = 0;
    p_begin(); p_str(call); p_end();
    if (query_("SELECT nick, pos, half, pts, seen, serve, src, sts, key, kts, reach, hts, act, net"
               " FROM places WHERE call = ?", 1, g_one, sizeof g_one) <= 0) return;
    if (!al_json_next(rows_of(g_one), g_obj, sizeof g_obj)) { memo_put(call, r); return; }
    r->had = 1;
    al_json(g_obj, "nick", r->nick, sizeof r->nick);
    al_json(g_obj, "pos", r->pos, sizeof r->pos);
    al_json(g_obj, "serve", r->serve, sizeof r->serve);
    al_json(g_obj, "src", r->src, sizeof r->src);
    al_json(g_obj, "key", r->key, sizeof r->key);
    al_json(g_obj, "reach", r->reach, sizeof r->reach);
    al_json(g_obj, "net", r->net, sizeof r->net);
    r->half = (long)json_u(g_obj, "half");
    r->pts = json_u(g_obj, "pts");
    r->seen = json_u(g_obj, "seen");
    r->sts = json_u(g_obj, "sts");
    r->kts = json_u(g_obj, "kts");
    r->hts = json_u(g_obj, "hts");
    r->act = json_u(g_obj, "act");
    memo_put(call, r);
}

static void row_write(const char *call, const st_row_t *r)
{
    /* What an announcement says of itself is not proof it was heard: with
     * active_from_core the core's word (act) alone makes a station recent,
     * so the list, its counts and the pills are the core's one population
     * (the core counts whoever is online now in it too). */
    unsigned long long last = g_o.active_from_core ? r->act
                            : r->seen > r->hts ? r->seen : r->hts;
    if (g_batch && !g_batch_open) { exec_("BEGIN", 0); g_batch_open = 1; }
    {
        st_row_t w = *r;
        w.had = 1;
        memo_put(call, &w);
    }
    p_begin(); p_str(call); p_str(r->nick); p_str(r->pos); p_int((unsigned long long)r->half);
    p_int(r->pts); p_int(r->seen); p_str(r->serve); p_str(r->src); p_int(r->sts);
    p_str(r->key); p_int(r->kts); p_str(r->reach); p_int(r->hts); p_int(r->act); p_int(last);
    p_str(r->net); p_end();
    exec_("INSERT OR REPLACE INTO places (call, nick, pos, half, pts, seen, serve, src, sts,"
          " key, kts, reach, hts, act, last, net) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)", 1);
}

static int same(const st_row_t *a, const st_row_t *b)
{
    return al_eq(a->nick, b->nick) && al_eq(a->pos, b->pos) && a->half == b->half &&
           a->pts == b->pts && a->seen == b->seen && al_eq(a->serve, b->serve) &&
           al_eq(a->src, b->src) && a->sts == b->sts && al_eq(a->key, b->key) &&
           a->kts == b->kts && al_eq(a->reach, b->reach) && a->hts == b->hts &&
           a->act == b->act && al_eq(a->net, b->net);
}

static unsigned long long g_top;   /* the newest row's ts seen by a walk */

/* A row's own key (not its packet's): "sig" is the row's verdict
 * (verified|forged|..), the packet's "sig" the signature itself. */
static int row_key(const char *row, const char *key, char *out, unsigned cap)
{
    return pkt__str(pkt__member(row, key), out, cap);
}

int wst_take(const char *row)
{
    char type[12], f[16], call[16], ts[24], pos[80], nick[48], sig[12], mid[40] = "";
    /* The packet as the core parsed it (row "packet", XPRS.md 4.10). */
    if (!pkt_get(row, "t", type, sizeof type) || !type[0]) return 0;
    if (row_key(row, "sig", sig, sizeof sig) && al_eq(sig, "forged")) return 0;
    int is_id = al_eq(type, "identity"), is_svc = al_eq(type, "service");
    if (!is_id && !is_svc) return 0;
    /* Addressed to one station (d:), not announced: not what it is. */
    {
        char d[16];
        if (pkt_get(row, "d", d, sizeof d) && d[0] && !al_eq(d, "-")) return 0;
    }
    pkt_get(row, "f", f, sizeof f);
    wst_base_call(call, sizeof call, f);
    if (!wst_xprs_call(call) || (g_me[0] && al_eq(call, g_me))) return 0;
    pkt_get(row, "ts", ts, sizeof ts);
    unsigned long long t = al_epoch(ts);
    if (!t) return 0;
    if (t > g_top) g_top = t;
    if (t < forget_floor()) return 0;

    int has_pos = pkt_get(row, "pos", pos, sizeof pos) && pos[0];
    long half = 0;
    if (has_pos && !al_eq(pos, "-") && !wst_pos_square(pos, mid, sizeof mid, &half)) has_pos = 0;
    if (has_pos && al_eq(pos, "-")) mid[0] = 0;

    st_row_t o, r;
    row_read(call, &o);
    /* A station never placed is not kept, unless the wapp lists those too. */
    if (!o.had && !g_o.keep_unplaced && (!has_pos || !mid[0])) return 0;
    r = o;
    if (has_pos && t >= o.pts) { al_cpy(r.pos, mid, sizeof r.pos); r.half = half; r.pts = t; }
    if (is_id) {
        int has_nick = pkt_get(row, "nick", nick, sizeof nick) && nick[0] && !al_eq(nick, "-");
        if (has_nick && (t >= o.seen || !o.nick[0])) al_cpy(r.nick, nick, sizeof r.nick);
        /* Its key, from an identity whose signature was checked: who can be
         * messaged (sealed to it). */
        char k[80];
        if (al_eq(sig, "verified") && pkt_get(row, "k", k, sizeof k) && k[0] && t >= o.kts) {
            al_cpy(r.key, k, sizeof r.key);
            r.kts = t;
        }
    }
    if (is_svc && t >= o.sts) {
        char sv[90], src[24];
        r.serve[0] = 0;
        if (pkt_get(row, "serve", sv, sizeof sv) && sv[0] && !al_eq(sv, "-")) {
            al_cpy(r.serve, ",", sizeof r.serve);
            al_cat(r.serve, sv, sizeof r.serve);
            al_cat(r.serve, ",", sizeof r.serve);
        }
        r.src[0] = 0;
        if (pkt_get(row, "source", src, sizeof src) && !al_eq(src, "-")) al_cpy(r.src, src, sizeof r.src);
        r.sts = t;
    }
    if (t > r.seen) r.seen = t;
    if (o.had && same(&o, &r)) return 0;
    row_write(call, &r);
    return 1;
}

/* Where a station heard now says it is, told by the core with the list of
 * them: an observation (XPRS.md 15.1) carries a place too, and none of those
 * is in the archive this table is read from. */
int wst_placed(const char *call_, const char *pos, unsigned long long ts)
{
    char call[16], mid[40] = "";
    long half = 0;
    wst_base_call(call, sizeof call, call_);
    if (!pos || !pos[0] || !call[0] || (g_me[0] && al_eq(call, g_me))) return 0;
    if (!wst_pos_square(pos, mid, sizeof mid, &half) || !mid[0]) return 0;
    {
        const memo_t *m = memo_of(call);
        if (m && m->had && m->at == place_of(mid)) return 0;
    }
    st_row_t o, r;
    row_read(call, &o);
    /* Told every minute: written when it moved, or was never placed. */
    if (o.had && al_eq(o.pos, mid)) return 0;
    /* A licensed callsign is listed on the core's word (wst_active_sync), not
     * on its shape: once it is there, it has its place. */
    if (!o.had && !wst_xprs_call(call)) return -1;
    if (o.had && ts < o.pts) return 0;
    r = o;
    al_cpy(r.pos, mid, sizeof r.pos);
    r.half = half;
    r.pts = ts;
    if (ts > r.seen) r.seen = ts;
    row_write(call, &r);
    return 1;
}

void wst_heard(const char *call_, const char *reach, unsigned long long ts)
{
    char call[16];
    wst_base_call(call, sizeof call, call_);
    if (!wst_xprs_call(call) || (g_me[0] && al_eq(call, g_me))) return;
    /* As the table has it already: nothing to ask and nothing to write. */
    {
        const memo_t *m = memo_of(call);
        if (m && m->had && al_eq(m->reach, reach ? reach : "") && ts <= m->hts) return;
    }
    st_row_t o, r;
    row_read(call, &o);
    r = o;
    al_cpy(r.reach, reach ? reach : "", sizeof r.reach);
    if (ts > r.hts) r.hts = ts;
    if (o.had && same(&o, &r)) return;
    row_write(call, &r);
}

void wst_named(const char *call_, const char *nick, unsigned long long ts)
{
    char call[16];
    wst_base_call(call, sizeof call, call_);
    if (!wst_xprs_call(call) || (g_me[0] && al_eq(call, g_me))) return;
    st_row_t o, r;
    row_read(call, &o);
    r = o;
    if (nick && nick[0] && !al_eq(nick, "-") && !o.nick[0]) al_cpy(r.nick, nick, sizeof r.nick);
    if (ts > r.seen) r.seen = ts;
    if (o.had && same(&o, &r)) return;
    row_write(call, &r);
}

/* ── the walk of the archive ──────────────────────────────────────────── */
/* Newest first, a few pages per step, down to a floor. A walk catches up
 * from an hour before the newest held; that is what "Updated" (pl_at)
 * stamps. Every few hours a deep walk follows it down to the oldest kept
 * (one an archiver replayed late may be older than the newest held). The
 * deep walk saves where it is after every page (pl_deep) and goes on from
 * there: closing the wapp, or a catch-up due in between, only pauses it,
 * so a long archive is read once over as many visits as it takes instead
 * of from the top on every open. The first walk of all is a deep one. */
#define W_PAGE       100
#ifndef W_STEP_PAGES
#define W_STEP_PAGES 2
#endif
#define W_EVERY_S    120ULL
#define W_FULL_S     (6ULL * 3600ULL)
#define W_MARGIN_S   3600ULL

static char g_page[65536];
static struct {
    int on, deep, first, changed, limit;
    unsigned long long until, floor;
} g_w;

int wst_busy(void) { return g_w.on; }
unsigned long long wst_updated(void) { return kv_u("pl_at"); }

void wst_begin(int now_)
{
    if (g_w.on) return;
    unsigned long long n = now_s(), at = kv_u("pl_at"), cur = kv_u("pl_cur");
    if (!now_ && at && n < at + W_EVERY_S) return;
    g_w.on = 1;
    g_top = cur;
    g_w.changed = 0;
    g_w.limit = W_PAGE;
    g_w.first = !cur;
    g_w.deep = g_w.first;
    /* The first walk goes on from where it stopped, as a deep one does. */
    g_w.until = g_w.first ? kv_u("pl_deep") : 0;
    g_w.floor = g_w.first || cur < W_MARGIN_S ? 0 : cur - W_MARGIN_S;
    if (g_w.floor < forget_floor()) g_w.floor = forget_floor();
}

/* A deep walk due: one paused, or none for a few hours. */
static int deep_due(void)
{
    return kv_u("pl_deep") || now_s() >= kv_u("pl_full") + W_FULL_S;
}

/* After a catch-up: the deep walk, from where it stopped (0: the newest). */
static void deep_begin(void)
{
    g_w.on = 1;
    g_w.deep = 1;
    g_w.first = 0;
    g_w.changed = 0;
    g_w.limit = W_PAGE;
    g_w.until = kv_u("pl_deep");
    g_w.floor = forget_floor();
}

static void walk_done(void)
{
    int deep = g_w.deep, first = g_w.first;
    g_w.on = 0;
    g_w.deep = g_w.first = 0;
    unsigned long long n = now_s();
    kv_put_u("pl_cur", g_top);
    if (deep) {
        kv_put_u("pl_full", n);
        kv_put_u("pl_deep", 0);
    }
    if (!deep || first) kv_put_u("pl_at", n);
    if (forget_floor()) {
        /* Not recent, and nothing said of it inside the window either: a
         * row just read from the archive (last 0 until the core's word,
         * with active_from_core) is not forgotten before it is told. */
        p_begin(); p_int(forget_floor()); p_int(forget_floor()); p_end();
        exec_("DELETE FROM places WHERE last < ? AND seen < ?", 1);
        memo_clear();
    }
    if (g_o.done) g_o.done(g_w.changed);
    if (!deep && deep_due()) deep_begin();
}

void wst_step(void)
{
    for (int pg = 0; g_w.on && pg < W_STEP_PAGES; pg++) {
        /* Public words only ("to":[""]): a directed t:service (a claim to
         * the names keeper, d:X3KEEP) says nothing of what a station
         * serves, and being the newest it would wipe its serve:archive. */
        char q[240] = "{\"types\":[\"identity\",\"service\"],\"to\":[\"\"],\"limit\":", st[24];
        al_cat_u(q, (unsigned long long)g_w.limit, sizeof q);
        if (g_w.floor) {
            al_stamp(st, sizeof st, g_w.floor);
            al_cat(q, ",\"since\":\"", sizeof q); al_cat(q, st, sizeof q); al_cat(q, "\"", sizeof q);
        }
        if (g_w.until) {
            al_stamp(st, sizeof st, g_w.until);
            al_cat(q, ",\"until\":\"", sizeof q); al_cat(q, st, sizeof q); al_cat(q, "\"", sizeof q);
        }
        al_cat(q, "}", sizeof q);
        int32_t n = hal_xprs_history(q, al_len(q), g_page, sizeof g_page - 1);
        if (n < 0 && g_w.limit > 10) { g_w.limit /= 2; continue; }   /* rows too long: smaller pages */
        if (n <= 0) { walk_done(); return; }
        g_page[n] = 0;
        const char *p = rows_of(g_page);
        static char obj[2048];
        int rows = 0;
        unsigned long long oldest = 0;
        exec_("BEGIN", 0);
        while ((p = al_json_next(p, obj, sizeof obj)) != 0) {
            char ts[24];
            rows++;
            if (pkt_get(obj, "ts", ts, sizeof ts)) {
                unsigned long long t = al_epoch(ts);
                if (t && (!oldest || t < oldest)) oldest = t;
            }
            if (wst_take(obj)) g_w.changed = 1;
        }
        exec_("COMMIT", 0);
        if (rows < g_w.limit || !oldest || (g_w.floor && oldest <= g_w.floor)) { walk_done(); return; }
        /* The next page ends where this one did; a second full of one
         * second's rows steps past it rather than reading it again. */
        g_w.until = oldest == g_w.until ? oldest - 1 : oldest;
        if (g_w.deep) {
            kv_put_u("pl_deep", g_w.until);
            /* A catch-up due: pause here (pl_deep), catch up, then go on. */
            if (!g_w.first && now_s() >= kv_u("pl_at") + W_EVERY_S) {
                g_w.on = g_w.deep = 0;
                if (g_o.done && g_w.changed) g_o.done(1);
                wst_begin(1);
                return;
            }
        }
    }
}

/* ── the map ──────────────────────────────────────────────────────────── */
#define DRAW_MAX 1500
static char g_draw[196608];

static void marker(const char *id, const char *pos, const char *label, const char *detail,
                   const char *actions, const char *kind, const char *tags, int filled,
                   unsigned long long heard)
{
    char lat[24], lon[24], m[1400];
    unsigned i = 0, k = 0;
    while (pos[i] && pos[i] != ',' && k + 1 < sizeof lat) lat[k++] = pos[i++];
    lat[k] = 0;
    if (pos[i] != ',') return;
    al_cpy(lon, pos + i + 1, sizeof lon);
    al_cpy(m, "{\"type\":\"ui.map.marker\",\"id\":\"", sizeof m);
    al_jesc(m, id, sizeof m);
    al_cat(m, "\",\"lat\":", sizeof m);
    al_cat(m, lat, sizeof m);
    al_cat(m, ",\"lon\":", sizeof m);
    al_cat(m, lon, sizeof m);
    al_cat(m, ",\"label\":\"", sizeof m);
    al_jesc(m, label, sizeof m);
    al_cat(m, "\",\"color\":\"", sizeof m);
    al_cat(m, g_o.color, sizeof m);
    al_cat(m, "\",\"detail\":\"", sizeof m);
    al_jesc(m, detail, sizeof m);
    al_cat(m, "\"", sizeof m);
    if (kind && kind[0]) { al_cat(m, ",\"kind\":\"", sizeof m); al_cat(m, kind, sizeof m); al_cat(m, "\"", sizeof m); }
    if (tags && tags[0]) { al_cat(m, ",\"tags\":", sizeof m); al_cat(m, tags, sizeof m); }
    if (filled) al_cat(m, ",\"filled\":true", sizeof m);
    /* When it was last heard: the popup says how long ago, and the map
     * breathes a ring out of one heard in the last minutes. */
    if (heard) { al_cat(m, ",\"heard\":", sizeof m); al_cat_u(m, heard, sizeof m); }
    /* A station's popup is about the station, not a coordinate to copy. */
    if (g_o.actions) al_cat(m, ",\"coords\":false", sizeof m);
    if (actions && actions[0]) { al_cat(m, ",\"actions\":", sizeof m); al_cat(m, actions, sizeof m); }
    al_cat(m, "}", sizeof m);
    say(m);
}

static void where_of(const wst_filter_t *f, char *w, unsigned cap);

/* What a station is on the map, as the portal's filter has it: an archiver
 * (it keeps messages: serve:archive) whatever else it is, a person (an X1
 * callsign), or another station. */
/* The archivers that keep this phone's messages (hal_xprs_archivers),
 * ",X3AAA,X3BBB,". */
static char g_mine[400] = ",";
void wst_mine(const char *json)
{
    al_cpy(g_mine, ",", sizeof g_mine);
    const char *p = json;
    while (p && *p && *p != '[') p++;
    while (p && *p && *p != ']') {
        if (*p == '"') {
            char c[16];
            unsigned k = 0;
            p++;
            while (*p && *p != '"' && k + 1 < sizeof c) c[k++] = *p++;
            c[k] = 0;
            if (k) { al_cat(g_mine, c, sizeof g_mine); al_cat(g_mine, ",", sizeof g_mine); }
        }
        if (*p) p++;
    }
}
int wst_is_mine(const char *call)
{
    char k[20] = ",";
    al_cat(k, call, sizeof k);
    al_cat(k, ",", sizeof k);
    for (const char *s = g_mine; *s; s++) if (al_starts(s, k)) return 1;
    return 0;
}

static const char *kind_of(const char *call, const char *serve, const char *net)
{
    /* Somebody of another network is a person there, as far as a map says. */
    if (net[0]) return "person";
    for (const char *s = serve; *s; s++)
        if (al_starts(s, ",archive,")) return "archive";
    return al_starts(call, "X1") ? "person" : "station";
}

void wst_draw_f(const wst_filter_t *f)
{
    /* Every station that says where it is, one marker each, the freshest
     * DRAW_MAX: the host groups the near ones and fans out the ones on one
     * spot. The list's search and chips apply (not its area). */
    char sql[1100] = "SELECT call, nick, pos, half, last, key, serve, src, net FROM places", w[600];
    wst_filter_t g;
    if (f) { g = *f; g.area[0] = 0; }
    where_of(f ? &g : 0, w, sizeof w);
    p_int(recent_floor());
    p_end();
    al_cat(sql, w, sizeof sql);
    al_cat(sql, " AND pos != '' AND last >= ? ORDER BY last DESC LIMIT 1500", sizeof sql);
    if (query_(sql, 1, g_draw, sizeof g_draw) <= 0) return;
    const char *p = rows_of(g_draw);
    while ((p = al_json_next(p, g_obj, sizeof g_obj)) != 0) {
        char call[16] = "", nick[48] = "", pos[40] = "", key[80] = "", serve[96] = "", tags[160] = "";
        al_json(g_obj, "call", call, sizeof call);
        al_json(g_obj, "nick", nick, sizeof nick);
        al_json(g_obj, "pos", pos, sizeof pos);
        al_json(g_obj, "key", key, sizeof key);
        al_json(g_obj, "serve", serve, sizeof serve);
        long half = (long)json_u(g_obj, "half");
        unsigned long long seen = json_u(g_obj, "last");
        if ((g_o.skip && g_o.skip(call)) || !wst_pos_ok(pos)) continue;
        char net[16] = "";
        al_json(g_obj, "net", net, sizeof net);
        const char *kind = kind_of(call, serve, net);
        /* The popup: its name; what it serves and runs on as tags; how
         * near the point is and how fresh. */
        char id[24] = "pl:", detail[400] = "", sq[24], acts[300] = "", tj[300] = "";
        al_cat(id, call, sizeof id);
        if (nick[0]) al_cpy(detail, nick, sizeof detail);
        int mine = al_eq(kind, "archive") && wst_is_mine(call);
        wst_row_tags(g_obj, tags, sizeof tags);
        {
            /* "Archivers · Relays · Solar" as ["Archiver","Relay","Solar"]. */
            al_cpy(tj, "[", sizeof tj);
            if (mine) al_cat(tj, "\"Keeps your messages\"", sizeof tj);
            const char *t = tags;
            while (*t) {
                char w[40];
                unsigned k = 0;
                while (*t == ' ' || (unsigned char)*t == 0xC2 || (unsigned char)*t == 0xB7) t++;
                while (*t && !(t[0] == ' ' && (unsigned char)t[1] == 0xC2) && k + 1 < sizeof w) w[k++] = *t++;
                w[k] = 0;
                if (!k) continue;
                if (al_eq(w, "Archives")) al_cpy(w, "Archive", sizeof w);
                else if (al_eq(w, "Relays")) al_cpy(w, "Relay", sizeof w);
                if (al_len(tj) > 1) al_cat(tj, ",", sizeof tj);
                al_cat(tj, "\"", sizeof tj);
                al_jesc(tj, w, sizeof tj);
                al_cat(tj, "\"", sizeof tj);
            }
            al_cat(tj, "]", sizeof tj);
            if (al_len(tj) == 2) tj[0] = 0;
        }
        /* How long ago it was heard is the popup's own line ("heard"). */
        if (half) {
            if (detail[0]) al_cat(detail, "\n", sizeof detail);
            wst_dist_text(half * 2, sq, sizeof sq);
            al_cat(detail, "Within ", sizeof detail);
            al_cat(detail, sq, sizeof detail);
        }
        /* What it offers: Visit (its page, as its visitor: rooms, groups,
         * files), Message when it published a key to seal to, and for an
         * archiver that does not yet keep this phone's messages, the offer
         * to make it. */
        if (g_o.actions) {
            al_cpy(acts, "[{\"id\":\"visit\",\"label\":\"Visit\"}", sizeof acts);
            if (key[0]) al_cat(acts, ",{\"id\":\"message\",\"label\":\"Message\"}", sizeof acts);
            if (al_eq(kind, "archive") && !mine)
                al_cat(acts, ",{\"id\":\"keep\",\"label\":\"Keep my messages here\"}", sizeof acts);
            al_cat(acts, "]", sizeof acts);
        }
        marker(id, pos, call, detail, acts, kind, tj, mine, seen);
        if (g_o.placed) g_o.placed(pos);
    }
}

void wst_draw(void) { wst_draw_f(0); }

int wst_count_placed(void)
{
    p_begin(); p_str(g_me); p_int(recent_floor()); p_end();
    return one_int("SELECT COUNT(*) AS n FROM places WHERE pos != '' AND call != ? AND last >= ?", 1);
}

/* "2026-11-25 14:05", in the device's zone. */
static void when(char *out, unsigned cap, unsigned long long epoch)
{
    char s[24];
    long long t = (long long)epoch + (long long)hal_time_utc_offset() * 60;
    al_stamp(s, sizeof s, t < 0 ? 0 : (unsigned long long)t);
    s[10] = ' ';
    s[16] = 0;
    al_cpy(out, s, cap);
}

/* ── the core's word on who is active ─────────────────────────────────── */
static int g_online_now = -1, g_active_day = -1;
int wst_online_now(void) { return g_online_now; }
int wst_active_day(void) { return g_active_day; }

/* The networks of the last answer of the core, as it names them: its word,
 * the name people read, and whether somebody heard there is in reach (a
 * network on the air) or only listed (reached through an account). Kept
 * between starts, so the pills are right before the first answer. */
#define WST_NETS 12
static struct { char id[16], name[24]; int reach; } g_net[WST_NETS];
static int g_nnet;

static void nets_take(const char *arr)
{
    static char o[160];
    const char *p = arr;
    g_nnet = 0;
    while (p && (p = al_json_next(p, o, sizeof o)) != 0 && g_nnet < WST_NETS) {
        char id[16], reach[8] = "";
        if (!al_json(o, "id", id, sizeof id) || !id[0] || al_eq(id, "xprs")) continue;
        al_cpy(g_net[g_nnet].id, id, sizeof g_net[0].id);
        if (!al_json(o, "name", g_net[g_nnet].name, sizeof g_net[0].name) || !g_net[g_nnet].name[0])
            al_cpy(g_net[g_nnet].name, id, sizeof g_net[0].name);
        al_json(o, "reach", reach, sizeof reach);
        g_net[g_nnet++].reach = al_eq(reach, "true");
    }
}

static void nets_load(void)
{
    static char v[1024];
    int n = hal_kv_get("pl_nets", 7, v, sizeof v - 1);
    g_nnet = 0;
    if (n <= 0) return;
    v[n] = 0;
    nets_take(v + 1);
}

/* The "nets" array of an answer: taken, and kept when it changed. */
static void nets_of_answer(const char *in)
{
    static char was[1024], now_[1024];
    const char *a = al_json_arr(in, "nets");
    if (!a) return;
    /* From its opening bracket to its closing one. */
    const char *b = a;
    int depth = 1;
    unsigned k = 0;
    now_[k++] = '[';
    for (; *b && depth && k + 1 < sizeof now_; b++) {
        if (*b == '[') depth++;
        else if (*b == ']') depth--;
        now_[k++] = *b;
    }
    now_[k] = 0;
    nets_take(now_ + 1);
    int n = hal_kv_get("pl_nets", 7, was, sizeof was - 1);
    was[n > 0 ? n : 0] = 0;
    if (!al_eq(was, now_)) hal_kv_set("pl_nets", 7, now_, k);
}

const char *wst_net_name(const char *net)
{
    for (int i = 0; i < g_nnet; i++) if (al_eq(g_net[i].id, net)) return g_net[i].name;
    return net;
}

int wst_net_in_reach(const char *net)
{
    if (!net[0]) return 1;
    for (int i = 0; i < g_nnet; i++) if (al_eq(g_net[i].id, net)) return g_net[i].reach;
    return 1;
}

/* The callsigns of the last whole answer, sorted, to let go of the rows it
 * no longer names (a row is the core's word only while the core says it). */
#define WST_ANS_MAX 5000
static char g_ans[WST_ANS_MAX][16];
static int g_ansn;

static int ans_cmp(const char *a, const char *b)
{
    const unsigned char *x = (const unsigned char *)a, *y = (const unsigned char *)b;
    while (*x && *x == *y) { x++; y++; }
    return (int)*x - (int)*y;
}

/* Shell sort of g_ans (no libc here): a few thousand callsigns a minute. */
static void ans_sort(void)
{
    static char t[16];
    for (int gap = g_ansn / 2; gap > 0; gap /= 2)
        for (int i = gap; i < g_ansn; i++) {
            al_cpy(t, g_ans[i], sizeof t);
            int j = i;
            for (; j >= gap && ans_cmp(g_ans[j - gap], t) > 0; j -= gap)
                al_cpy(g_ans[j], g_ans[j - gap], sizeof g_ans[0]);
            al_cpy(g_ans[j], t, sizeof g_ans[0]);
        }
}

static int ans_has(const char *call)
{
    int lo = 0, hi = g_ansn - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2, c = ans_cmp(g_ans[mid], call);
        if (!c) return 1;
        if (c < 0) lo = mid + 1; else hi = mid - 1;
    }
    return 0;
}

/* Rows marked active that the core's answer no longer names: no longer
 * active here either. Somebody heard online a minute ago with nothing in the
 * archive drops out of the core's day when they go quiet; a row kept their
 * minute for a day, and Mesh counted more than the launcher. */
static int let_go_of_the_rest(void)
{
    static char rows[8192];
    static char stale[64][16];
    int ns = 0, changed = 0;
    ans_sort();
    memo_seed();
    /* From the lines in memory when they are the whole table. */
    for (int i = 0; g_memo_whole && i < g_memon && ns < 64; i++)
        if (g_memo[i].had && g_memo[i].act && !ans_has(g_memo[i].call))
            al_cpy(stale[ns++], g_memo[i].call, sizeof stale[0]);
    for (unsigned long long off = 0; !g_memo_whole && ns < 64; off += 50) {
        p_begin(); p_int(off); p_end();
        if (query_("SELECT call FROM places WHERE act > 0 ORDER BY call LIMIT 50 OFFSET ?",
                   1, rows, sizeof rows) <= 0) break;
        const char *p = rows_of(rows);
        int got = 0;
        while (p && (p = al_json_next(p, g_obj, sizeof g_obj)) != 0 && ns < 64) {
            char call[16];
            got++;
            if (!al_json(g_obj, "call", call, sizeof call)) continue;
            if (!ans_has(call))
                al_cpy(stale[ns++], call, sizeof stale[0]);
        }
        if (got < 50) break;
    }
    for (int i = 0; i < ns; i++) {
        st_row_t r;
        row_read(stale[i], &r);
        if (!r.had || !r.act) continue;
        r.act = 0;
        row_write(stale[i], &r);
        changed = 1;
    }
    return changed;
}

int wst_active_sync(void)
{
    static char req[96], in[24576];
    int changed = 0, whole = 0;
    g_ansn = 0;
    wst_batch(1);
    for (int off = 0; off < 5000; off += 200) {
        al_cpy(req, "{\"get\":\"active\",\"offset\":", sizeof req);
        al_cat_u(req, (unsigned long long)off, sizeof req);
        al_cat(req, "}", sizeof req);
        int n = hal_station_read(req, al_len(req), in, sizeof in - 1);
        if (n <= 0) break;
        in[n] = 0;
        if (!off) {
            char d[16];
            if (!al_json(in, "day", d, sizeof d)) break;   /* not an answer */
            g_online_now = (int)json_u(in, "online");
            /* How many a message can get to; an older core says the day. */
            g_active_day = (int)json_u(in, al_json(in, "reach", d, sizeof d) ? "reach" : "day");
            nets_of_answer(in);
        }
        const char *p = al_json_arr(in, "rows");
        int rows = 0;
        while (p && (p = al_json_next(p, g_obj, sizeof g_obj)) != 0) {
            char call[64];
            rows++;
            if (!al_json(g_obj, "call", call, sizeof call) || !call[0]) continue;
            /* A callsign or a node of another network; an address longer
             * than those (an e-mail address) is nobody a map lists. */
            if (al_len(call) > 15) continue;
            if (g_ansn < WST_ANS_MAX) al_cpy(g_ans[g_ansn++], call, sizeof g_ans[0]);
            /* The core decided who counts (any callsign, licensed ones
             * too, never a group or another network's node): taken as
             * said, so the list and its counts are its numbers exactly. */
            if (g_me[0] && al_eq(call, g_me)) continue;
            unsigned long long ts = json_u(g_obj, "ts");
            /* The network it is on: empty for XPRS, as the table keeps it. */
            char net[16] = "";
            al_json(g_obj, "net", net, sizeof net);
            if (al_eq(net, "xprs")) net[0] = 0;
            /* As the table has it already (to the minute, as below). */
            {
                const memo_t *m = memo_of(call);
                if (m && !m->had && !g_o.keep_unplaced) continue;
                if (m && m->had && m->act == ts / 60 * 60 && (m->net != 0) == (net[0] != 0)) continue;
            }
            st_row_t o, r;
            row_read(call, &o);
            /* Somebody the archive has no announcement of yet is listed
             * too when the wapp lists the unplaced. */
            if (!o.had && !g_o.keep_unplaced) continue;
            r = o;
            /* To the minute, like the heard time: a row is not rewritten
             * for every few seconds. The core's time as it says it, also
             * when it went back (online a minute ago, its last packet now). */
            ts = ts / 60 * 60;
            r.act = ts;
            al_cpy(r.net, net, sizeof r.net);
            if (o.had && same(&o, &r)) continue;
            row_write(call, &r);
            changed = 1;
        }
        if (rows < 200) { whole = 1; break; }
    }
    if (whole && let_go_of_the_rest()) changed = 1;
    wst_batch(0);
    return changed;
}

void wst_status(void)
{
    char n[16] = "", m[300], up[48];
    /* The core's numbers are the tabs' counts themselves: nothing more
     * over the map or in the title bar. */
    if (g_o.active_from_core) {
        say("{\"type\":\"ui.map.status\",\"items\":[]}");
        return;
    }
    al_cat_u(n, (unsigned long long)wst_count_placed(), sizeof n);
    unsigned long long at = kv_u("pl_at");
    if (at) { char w[24]; al_cpy(up, "Updated ", sizeof up); when(w, sizeof w, at); al_cat(up, w, sizeof up); }
    else al_cpy(up, "Looking for stations...", sizeof up);
    al_cpy(m, "{\"type\":\"ui.map.status\",\"items\":[{\"id\":\"pl_n\",\"label\":\"", sizeof m);
    al_cat(m, n, sizeof m);
    al_cat(m, al_eq(n, "1") ? " station" : " stations", sizeof m);
    al_cat(m, "\",\"on\":false},{\"id\":\"pl_at\",\"label\":\"", sizeof m);
    al_jesc(m, up, sizeof m);
    al_cat(m, "\",\"on\":false}]}", sizeof m);
    say(m);
}

/* ── the list ─────────────────────────────────────────────────────────── */
int wst_filter_has(const wst_filter_t *f, const char *tag)
{
    for (int i = 0; i < f->ntags; i++) if (al_eq(f->tags[i], tag)) return 1;
    return 0;
}

int wst_filter_tag(wst_filter_t *f, const char *tag)
{
    for (int i = 0; i < f->ntags; i++)
        if (al_eq(f->tags[i], tag)) {
            for (int j = i; j + 1 < f->ntags; j++) al_cpy(f->tags[j], f->tags[j + 1], sizeof f->tags[j]);
            f->ntags--;
            return 0;
        }
    if (!tag[0] || f->ntags >= (int)(sizeof f->tags / sizeof f->tags[0])) return 0;
    al_cpy(f->tags[f->ntags++], tag, sizeof f->tags[0]);
    return 1;
}

/* WHERE for [f], its parameters into g_par (begun, not ended). */
static void where_of(const wst_filter_t *f, char *w, unsigned cap)
{
    al_cpy(w, " WHERE call != ?", cap);
    p_begin(); p_str(g_me);
    if (f && f->q[0]) {
        char like[48] = "%", lo[40];
        unsigned i = 0;
        for (; f->q[i] && i + 1 < sizeof lo; i++)
            lo[i] = (f->q[i] >= 'A' && f->q[i] <= 'Z') ? (char)(f->q[i] + 32) : f->q[i];
        lo[i] = 0;
        al_cat(like, lo, sizeof like);
        al_cat(like, "%", sizeof like);
        al_cat(w, " AND (lower(call) LIKE ? OR lower(nick) LIKE ?)", cap);
        p_str(like); p_str(like);
    }
    if (list_floor() && !(f && f->q[0])) { al_cat(w, " AND last >= ?", cap); p_int(list_floor()); }
    if (f && f->area[0]) { al_cat(w, " AND pos = ?", cap); p_str(f->area); }
    /* What they are. On XPRS: people (X1), archives, bots (X2) and the
     * other stations; then a network each for whoever a gateway brought in
     * ("net:meshtastic"). All is everybody a message can get to: a network
     * reached through an account (Telegram) is under its own pill only. */
    if (f && al_eq(f->kind, "archive")) al_cat(w, " AND net = '' AND serve LIKE '%,archive,%'", cap);
    else if (f && al_eq(f->kind, "people"))
        al_cat(w, " AND net = '' AND call LIKE 'X1%' AND serve NOT LIKE '%,archive,%'", cap);
    else if (f && al_eq(f->kind, "bots"))
        al_cat(w, " AND net = '' AND call LIKE 'X2%' AND serve NOT LIKE '%,archive,%'", cap);
    else if (f && al_eq(f->kind, "other"))
        al_cat(w, " AND net = '' AND call NOT LIKE 'X1%' AND call NOT LIKE 'X2%'"
                  " AND serve NOT LIKE '%,archive,%'", cap);
    else if (f && al_starts(f->kind, "net:")) { al_cat(w, " AND net = ?", cap); p_str(f->kind + 4); }
    else if (!(f && f->q[0]))
        for (int i = 0; i < g_nnet; i++)
            if (!g_net[i].reach) { al_cat(w, " AND net != ?", cap); p_str(g_net[i].id); }
    for (int i = 0; f && i < f->ntags; i++) {
        const char *t = f->tags[i];
        if (al_eq(t, "placed")) al_cat(w, " AND pos != ''", cap);
        else if (al_eq(t, "key")) al_cat(w, " AND key != ''", cap);
        else if (al_starts(t, "serve:")) {
            char v[40] = "%,";
            al_cat(v, t + 6, sizeof v);
            al_cat(v, ",%", sizeof v);
            al_cat(w, " AND serve LIKE ?", cap);
            p_str(v);
        } else if (al_eq(t, "kind:people")) {
            al_cat(w, " AND call LIKE 'X1%' AND serve NOT LIKE '%,archive,%'", cap);
        } else if (al_eq(t, "kind:other")) {
            al_cat(w, " AND call NOT LIKE 'X1%' AND serve NOT LIKE '%,archive,%'", cap);
        } else if (al_starts(t, "source:")) { al_cat(w, " AND src = ?", cap); p_str(t + 7); }
        else if (al_starts(t, "reach:")) {
            al_cat(w, " AND reach = ? AND hts >= ?", cap);
            p_str(t + 6); p_int(heard_floor());
        }
    }
}

int wst_list(const wst_filter_t *f, int offset, int limit, char *out, unsigned cap)
{
    char sql[900] = "SELECT call, nick, pos, half, last, serve, src, key, reach, hts, net FROM places", w[600];
    where_of(f, w, sizeof w);
    p_int((unsigned long long)(limit > 0 ? limit : 50));
    p_int((unsigned long long)(offset > 0 ? offset : 0));
    p_end();
    al_cat(sql, w, sizeof sql);
    al_cat(sql, " ORDER BY last DESC, call LIMIT ? OFFSET ?", sizeof sql);
    int n = query_(sql, 1, out, cap);
    return n > 0 ? n : 0;
}

int wst_count(const wst_filter_t *f)
{
    char sql[800] = "SELECT COUNT(*) AS n FROM places", w[600];
    where_of(f, w, sizeof w);
    p_end();
    al_cat(sql, w, sizeof sql);
    return one_int(sql, 1);
}

int wst_total(void)
{
    /* Everybody a message can get to: All, with no search or tag. */
    wst_filter_t all = {0};
    return wst_count(&all);
}

int wst_kept(void)
{
    p_begin(); p_str(g_me); p_end();
    return one_int("SELECT COUNT(*) AS n FROM places WHERE call != ?", 1);
}

int wst_row(const char *call, char *out, unsigned cap)
{
    char c[16];
    wst_base_call(c, sizeof c, call);
    p_begin(); p_str(c); p_end();
    int n = query_("SELECT call, nick, pos, half, last, serve, src, key, reach, hts, net FROM places"
                   " WHERE call = ?", 1, g_one, sizeof g_one);
    if (n <= 0 || !al_json_next(rows_of(g_one), out, cap)) { out[0] = 0; return 0; }
    return (int)al_len(out);
}

/* Tags with their counts. */
#define MAX_CHIPS 32
static struct { char id[28]; int n; } g_chip[MAX_CHIPS];
static int g_nchip;

static void chip_add(const char *id, int n)
{
    if (n <= 0 || !id[0]) return;
    /* Archivers are the filter over the map (wst_kinds), not a chip. */
    if (al_eq(id, "serve:archive")) return;
    for (int i = 0; i < g_nchip; i++) if (al_eq(g_chip[i].id, id)) { g_chip[i].n += n; return; }
    if (g_nchip >= MAX_CHIPS) return;
    al_cpy(g_chip[g_nchip].id, id, sizeof g_chip[0].id);
    g_chip[g_nchip++].n = n;
}

/* serve is ",archive,relay,": each word counts once per station. */
static void chips_of_group(const char *sql, const char *col, const char *prefix, int split)
{
    if (query_(sql, 1, g_draw, sizeof g_draw) <= 0) return;
    const char *p = rows_of(g_draw);
    while ((p = al_json_next(p, g_obj, sizeof g_obj)) != 0) {
        char v[96], id[40];
        int n = (int)json_u(g_obj, "n");
        if (!al_json(g_obj, col, v, sizeof v) || !v[0]) continue;
        if (!split) { al_cpy(id, prefix, sizeof id); al_cat(id, v, sizeof id); chip_add(id, n); continue; }
        const char *s = v;
        while (*s) {
            char word[28];
            unsigned k = 0;
            while (*s == ',') s++;
            while (*s && *s != ',' && k + 1 < sizeof word) word[k++] = *s++;
            word[k] = 0;
            if (!k) continue;
            al_cpy(id, prefix, sizeof id);
            al_cat(id, word, sizeof id);
            chip_add(id, n);
        }
    }
}

static void kind_pill(const wst_filter_t *f, const char *kind, const char *label, int always,
                      int *n, char *out, unsigned cap)
{
    wst_filter_t g = {0};
    if (f) { g = *f; g.area[0] = 0; }
    al_cpy(g.kind, kind, sizeof g.kind);
    int on = f ? al_eq(f->kind, kind) : !kind[0];
    int count = wst_count(&g);
    /* A kind nobody is of is not offered, unless it is the one chosen. */
    if (!count && !always && !on) return;
    if ((*n)++) al_cat(out, ",", cap);
    al_cat(out, "{\"id\":\"", cap);
    al_cat(out, kind[0] ? kind : "all", cap);
    al_cat(out, "\",\"label\":\"", cap);
    al_jesc(out, label, cap);
    al_cat(out, "\",\"count\":", cap);
    al_cat_u(out, (unsigned long long)count, cap);
    al_cat(out, on ? ",\"on\":true}" : ",\"on\":false}", cap);
}

int wst_kinds(const wst_filter_t *f, char *out, unsigned cap)
{
    int n = 0;
    al_cpy(out, "[", cap);
    kind_pill(f, "", "All", 1, &n, out, cap);
    kind_pill(f, "people", "People", 1, &n, out, cap);
    kind_pill(f, "archive", "Archives", 1, &n, out, cap);
    kind_pill(f, "other", "Stations", 1, &n, out, cap);
    kind_pill(f, "bots", "Bots", 0, &n, out, cap);
    /* Whoever the gateways brought in, a pill for each network on the air
     * that the core names, in its order (most first) and under its name. A
     * network behind an account (Telegram, e-mail) has none: the owner wants
     * XPRS and the networks its radios reach (2026-12-31). */
    for (int i = 0; i < g_nnet; i++) {
        char k[24] = "net:";
        if (!g_net[i].reach) continue;
        al_cat(k, g_net[i].id, sizeof k);
        kind_pill(f, k, g_net[i].name, 0, &n, out, cap);
    }
    al_cat(out, "]", cap);
    return (int)al_len(out);
}

int wst_chips(const wst_filter_t *f, char *out, unsigned cap)
{
    g_nchip = 0;
    p_begin(); p_str(g_me); p_int(heard_floor()); p_int(list_floor()); p_end();
    chips_of_group("SELECT reach, COUNT(*) AS n FROM places WHERE call != ? AND reach != ''"
                   " AND hts >= ? AND last >= ? GROUP BY reach", "reach", "reach:", 0);
    p_begin(); p_str(g_me); p_int(list_floor()); p_end();
    chips_of_group("SELECT serve, COUNT(*) AS n FROM places WHERE call != ? AND serve != ''"
                   " AND last >= ? GROUP BY serve", "serve", "serve:", 1);
    p_begin(); p_str(g_me); p_int(list_floor()); p_end();
    chips_of_group("SELECT src, COUNT(*) AS n FROM places WHERE call != ? AND src != ''"
                   " AND last >= ? GROUP BY src", "src", "source:", 0);
    p_begin(); p_str(g_me); p_int(list_floor()); p_end();
    chip_add("placed", one_int("SELECT COUNT(*) AS n FROM places WHERE call != ? AND pos != '' AND last >= ?", 1));
    p_begin(); p_str(g_me); p_int(list_floor()); p_end();
    chip_add("key", one_int("SELECT COUNT(*) AS n FROM places WHERE call != ? AND key != '' AND last >= ?", 1));
    /* A chip that is on stays shown, even at none. */
    for (int i = 0; f && i < f->ntags; i++) {
        int found = 0;
        for (int j = 0; j < g_nchip; j++) if (al_eq(g_chip[j].id, f->tags[i])) found = 1;
        if (!found && g_nchip < MAX_CHIPS) { al_cpy(g_chip[g_nchip].id, f->tags[i], sizeof g_chip[0].id); g_chip[g_nchip++].n = 0; }
    }
    /* Most first (the portal's order); how a station is heard leads. */
    for (int i = 1; i < g_nchip; i++)
        for (int j = i; j > 0; j--) {
            int ra = al_starts(g_chip[j].id, "reach:"), rb = al_starts(g_chip[j - 1].id, "reach:");
            if (ra > rb || (ra == rb && g_chip[j].n > g_chip[j - 1].n)) {
                char t[28];
                int n = g_chip[j].n;
                al_cpy(t, g_chip[j].id, sizeof t);
                al_cpy(g_chip[j].id, g_chip[j - 1].id, sizeof t);
                g_chip[j].n = g_chip[j - 1].n;
                al_cpy(g_chip[j - 1].id, t, sizeof t);
                g_chip[j - 1].n = n;
            } else break;
        }
    al_cpy(out, "[", cap);
    for (int i = 0; i < g_nchip; i++) {
        char label[40];
        wst_tag_name(g_chip[i].id, label, sizeof label);
        if (i) al_cat(out, ",", cap);
        al_cat(out, "{\"id\":\"", cap);
        al_jesc(out, g_chip[i].id, cap);
        al_cat(out, "\",\"label\":\"", cap);
        al_jesc(out, label, cap);
        al_cat(out, "\",\"count\":", cap);
        al_cat_u(out, (unsigned long long)g_chip[i].n, cap);
        al_cat(out, f && wst_filter_has(f, g_chip[i].id) ? ",\"on\":true}" : ",\"on\":false}", cap);
    }
    al_cat(out, "]", cap);
    return (int)al_len(out);
}

void wst_row_tags(const char *row, char *out, unsigned cap)
{
    char sv[96], src[24], t[40], name[40];
    out[0] = 0;
    if (al_json(row, "serve", sv, sizeof sv)) {
        const char *s = sv;
        while (*s) {
            char word[28];
            unsigned k = 0;
            while (*s == ',') s++;
            while (*s && *s != ',' && k + 1 < sizeof word) word[k++] = *s++;
            word[k] = 0;
            if (!k) continue;
            al_cpy(t, "serve:", sizeof t);
            al_cat(t, word, sizeof t);
            wst_tag_name(t, name, sizeof name);
            if (out[0]) al_cat(out, " \xC2\xB7 ", cap);
            al_cat(out, name, cap);
        }
    }
    if (al_json(row, "src", src, sizeof src) && src[0]) {
        al_cpy(t, "source:", sizeof t);
        al_cat(t, src, sizeof t);
        wst_tag_name(t, name, sizeof name);
        if (out[0]) al_cat(out, " \xC2\xB7 ", cap);
        al_cat(out, name, cap);
    }
}
