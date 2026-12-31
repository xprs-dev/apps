/*
 * mesh/cli.c: the network in a terminal, from near to far.
 *
 *   /mesh                          a folder for each distance that has stations
 *   /mesh/nearby                   the stations at that distance, newest first
 *   /mesh/nearby/X3ABCD            what is known of one, a line each
 *   .../X3ABCD/hears               the stations it says it hears, and so on
 *
 * Read when asked, kept two seconds (one `cd` looks at every folder on its
 * way). How near a station is, is the core's word: the bearers it is heard on.
 * What may be read of a station is the host's to decide; here it is only laid
 * out.
 */
#include "../hal/xprs_wasm_hal.h"
#include "util.h"
#include "browse.h"
#include "wapp_stations.h"
#include "../sdk/wapp_i18n.h"
#include "../sdk/wapp_cli.h"

enum { NEAR_HERE, NEAR_RADIO, NEAR_RELAYED, NEAR_INTERNET, NEAR_EARLIER, NEARS };
static const char *const NAME[NEARS] = {
    "nearby", "radio", "relayed", "internet", "earlier"
};

static const char *near_says(int g)
{
    switch (g) {
    case NEAR_HERE: return wtr("cli.near.here", "heard directly over Bluetooth or the local network");
    case NEAR_RADIO: return wtr("cli.near.radio", "heard directly over long range radio");
    case NEAR_RELAYED: return wtr("cli.near.relayed", "heard through another station");
    case NEAR_INTERNET: return wtr("cli.near.internet", "reached through the internet");
    default: return wtr("cli.near.earlier", "not heard now but announced in the last 24 hours");
    }
}

#define NODES 1024
typedef struct {
    char call[16], kind[10], how[40];
    unsigned long long at;               /* last heard, epoch */
    int near;
} node_t;
static node_t g_node[NODES];
static int g_nodes;
static unsigned long long g_read_at;

static char g_ans[49152];
static char g_row[8192];

static unsigned long long numof(const char *json, const char *key)
{
    char v[24];
    unsigned long long n = 0;
    if (!al_json(json, key, v, sizeof v)) return 0;
    for (const char *p = v; *p >= '0' && *p <= '9'; p++) n = n * 10 + (unsigned)(*p - '0');
    return n;
}

static int ask(const char *req)
{
    int n = hal_station_read(req, al_len(req), g_ans, sizeof g_ans - 1);
    g_ans[n > 0 ? n : 0] = 0;
    return n > 0;
}

static int ask_from(const char *what, int offset)
{
    char q[96];
    al_cpy(q, what, sizeof q);
    al_cat_u(q, (unsigned)offset, sizeof q);
    al_cat(q, "}", sizeof q);
    return ask(q);
}

static const node_t *node_of(const char *call)
{
    for (int i = 0; i < g_nodes; i++) if (al_eq(g_node[i].call, call)) return &g_node[i];
    return 0;
}

static void kind_of(const char *call, char *out, unsigned cap)
{
    int n = hal_xprs_kind(call, al_len(call), out, cap - 1);
    out[n > 0 ? n : 0] = 0;
}

static int has(const char *s, const char *word)
{
    for (; *s; s++) if (al_starts(s, word)) return 1;
    return 0;
}

/* From how it is heard, the core's bearers as [how] names them. */
static int near_of(const char *row, const char *how)
{
    char reach[12];
    /* On no bearer of its own: handed on by a station, or here over the web. */
    if (!how[0]) return al_json(row, "via", reach, sizeof reach) && reach[0] ? NEAR_RELAYED : NEAR_INTERNET;
    al_json(row, "reach", reach, sizeof reach);
    if (al_eq(reach, "regional")) return NEAR_RADIO;
    if (!al_eq(reach, "local")) return NEAR_INTERNET;
    return NEAR_HERE;
}

/* Everybody present, then who announced themselves today; newest first. */
static void read_nodes(void)
{
    unsigned long long now = hal_time_epoch();
    if (g_read_at && now < g_read_at + 2) return;
    g_read_at = now;
    g_nodes = 0;
    for (int off = 0, rows = 60; rows == 60 && g_nodes < NODES; off += 60) {
        rows = 0;
        if (!ask_from("{\"get\":\"list\",\"scope\":\"all\",\"offset\":", off)) break;
        const char *p = al_json_arr(g_ans, "rows");
        while ((p = al_json_next(p, g_row, sizeof g_row)) != 0) {
            rows++;
            if (g_nodes >= NODES) continue;
            node_t *n = &g_node[g_nodes];
            if (!al_json(g_row, "call", n->call, sizeof n->call) || !n->call[0]) continue;
            if (node_of(n->call)) continue;
            unsigned long long age = numof(g_row, "age_s");
            n->at = now > age ? now - age : now;
            al_json(g_row, "kind", n->kind, sizeof n->kind);
            n->how[0] = 0;
            cat_bearers(n->how, g_row, sizeof n->how);
            n->near = near_of(g_row, n->how);
            g_nodes++;
        }
    }
    for (int off = 0, rows = 200; rows == 200 && g_nodes < NODES; off += 200) {
        rows = 0;
        if (!ask_from("{\"get\":\"active\",\"offset\":", off)) break;
        const char *p = al_json_arr(g_ans, "rows");
        while ((p = al_json_next(p, g_row, sizeof g_row)) != 0) {
            rows++;
            if (g_nodes >= NODES) continue;
            node_t *n = &g_node[g_nodes];
            if (!al_json(g_row, "call", n->call, sizeof n->call) || !n->call[0]) continue;
            if (node_of(n->call)) continue;
            n->at = numof(g_row, "ts");
            n->how[0] = 0;
            n->near = NEAR_EARLIER;
            kind_of(n->call, n->kind, sizeof n->kind);
            g_nodes++;
        }
    }
    for (int i = 1; i < g_nodes; i++) {
        static node_t x;
        int j = i;
        x = g_node[i];
        for (; j > 0 && g_node[j - 1].at < x.at; j--) g_node[j] = g_node[j - 1];
        g_node[j] = x;
    }
}

static const char *kind_word(const char *k)
{
    if (al_eq(k, "user")) return wtr("cli.kind.person", "person");
    if (al_eq(k, "device")) return wtr("cli.kind.device", "device");
    if (al_eq(k, "bot")) return wtr("cli.kind.bot", "bot");
    /* Somebody a gateway heard on Meshtastic, MeshCore, APRS... */
    if (al_starts(k, "foreign")) return wtr("cli.kind.other", "on another network");
    return wtr("cli.kind.station", "station");
}

static void upper(char *d, const char *s, unsigned cap)
{
    unsigned i = 0;
    for (; s[i] && s[i] != ' ' && i + 1 < cap; i++) d[i] = al_up(s[i]);
    d[i] = 0;
}

/* ---- the folders ---- */

static void how_many(char *out, unsigned cap, int n)
{
    out[0] = 0;
    al_cat_u(out, (unsigned)n, cap);
    al_cat(out, " ", cap);
    al_cat(out, n == 1 ? wtr("cli.one_station", "station") : wtr("cli.stations", "stations"), cap);
}

/* [place]: with the folder it is in, as `cd` takes it. */
static void add_node(const node_t *n, int place)
{
    char name[48] = "", info[96], ago[32];
    if (place) { al_cpy(name, NAME[n->near], sizeof name); al_cat(name, "/", sizeof name); }
    al_cat(name, n->call, sizeof name);
    al_cpy(info, n->how, sizeof info);
    if (info[0]) al_cat(info, "  ", sizeof info);
    wst_ago(ago, sizeof ago, n->at, hal_time_epoch());
    al_cat(info, ago, sizeof info);
    cli_ls_add(name, 1, kind_word(n->kind), n->call, info);
}

static void ls_top(void)
{
    cli_ls_begin();
    for (int g = 0; g < NEARS; g++) {
        char many[40];
        int n = 0;
        for (int i = 0; i < g_nodes; i++) n += g_node[i].near == g;
        if (!n && g != NEAR_HERE) continue;   /* who is near is always asked */
        how_many(many, sizeof many, n);
        cli_ls_add(NAME[g], 1, many, "", near_says(g));
    }
    cli_ls_end();
}

static void ls_near(int g)
{
    cli_ls_begin();
    for (int i = 0; i < g_nodes; i++) if (g_node[i].near == g) add_node(&g_node[i], 0);
    cli_ls_end();
}

/* What the host holds of [call], into g_row. */
static int facts(const char *call)
{
    int n = hal_xprs_station(call, al_len(call), g_row, sizeof g_row - 1);
    g_row[n > 0 ? n : 0] = 0;
    return n > 0;
}

/* The name [call] gave itself and when it announced it; 0 when it never did. */
static unsigned long long named(const char *call, char *nick, unsigned cap)
{
    char q[64] = "{\"q\":\"", one[512], c[16];
    al_jesc(q, call, sizeof q);
    al_cat(q, "\",\"limit\":20}", sizeof q);
    nick[0] = 0;
    int n = hal_xprs_names(q, al_len(q), g_ans, sizeof g_ans - 1);
    g_ans[n > 0 ? n : 0] = 0;
    const char *p = g_ans;
    if (*p == '[') p++;
    while (n > 0 && (p = al_json_next(p, one, sizeof one)) != 0) {
        if (!al_json(one, "call", c, sizeof c) || !al_eq(c, call)) continue;
        al_json(one, "nick", nick, cap);
        return numof(one, "ts");
    }
    return 0;
}

static void line(const char *name, const char *what)
{
    if (what[0]) cli_ls_add(name, 0, "", "", what);
}

static void fact(const char *key, const char *name)
{
    char v[160];
    if (al_json(g_row, key, v, sizeof v)) line(name, v);
}

/* A place as it was given, without the digits its owner hides. */
static void place(char *out, unsigned cap)
{
    char pos[64];
    unsigned o = 0, m = (unsigned)numof(g_row, "acc");
    out[0] = 0;
    if (!al_json(g_row, "pos", pos, sizeof pos)) return;
    for (const char *p = pos; *p && o + 2 < cap; p++) {
        if (*p == ',') out[o++] = ' ';
        else if ((*p >= '0' && *p <= '9') || *p == '.' || *p == '-') out[o++] = *p;
    }
    out[o] = 0;
    if (!o || !m) return;
    al_cat(out, "  ", cap);
    al_cat(out, wtr("cli.within", "within"), cap);
    al_cat(out, " ", cap);
    al_cat_u(out, m < 1000 ? m : m / 1000, cap);
    al_cat(out, m < 1000 ? " m" : " km", cap);
}

/* Hop by hop, as far as anybody said: "LAN to X3AAAA then LoRa to X3BBBB". */
static void ways(const char *call)
{
    static char way[2048], hop[256], out[500];
    char q[64] = "{\"get\":\"ways\",\"call\":\"", to[16], b[16];
    int k = 0;
    al_cat(q, call, sizeof q);
    al_cat(q, "\"}", sizeof q);
    if (!ask(q)) return;
    const char *p = al_json_arr(g_ans, "routes");
    while (k < 3 && (p = al_json_next(p, way, sizeof way)) != 0) {
        char label[24] = "route";
        const char *h = al_json_arr(way, "hops");
        int n = 0, unnamed = 0;
        char first[16] = "";
        out[0] = 0;
        while ((h = al_json_next(h, hop, sizeof hop)) != 0) {
            al_json(hop, "to", to, sizeof to);
            al_json(hop, "bearer", b, sizeof b);
            if (!n) al_cpy(first, b, sizeof first);
            unnamed |= al_eq(to, "?");
            if (n++) { al_cat(out, " ", sizeof out); al_cat(out, wtr("cli.then", "then"), sizeof out); al_cat(out, " ", sizeof out); }
            al_cat(out, b[0] ? bearer_name(b) : wtr("cli.unknown_way", "in an unknown way"), sizeof out);
            al_cat(out, " ", sizeof out);
            al_cat(out, wtr("cli.to", "to"), sizeof out);
            al_cat(out, " ", sizeof out);
            al_cat(out, to, sizeof out);
        }
        if (n < 2) continue;             /* direct: "over" said it */
        if (unnamed) {                   /* counted, and nobody said who */
            al_cpy(out, bearer_name(first), sizeof out);
            al_cat(out, "  ", sizeof out);
            al_cat_u(out, (unsigned)n, sizeof out);
            al_cat(out, " ", sizeof out);
            al_cat(out, wtr("cli.steps", "steps"), sizeof out);
        }
        if (++k > 1) { al_cat(label, "-", sizeof label); al_cat_u(label, (unsigned)k, sizeof label); }
        line(label, out);
    }
}

/* The list ["a","b"] under [key] of the facts, one word after another from
 * [*p] (0 to begin). */
static int next_of(const char *key, const char **p, char *out, unsigned cap)
{
    const char *s = *p;
    unsigned o = 0;
    out[0] = 0;
    if (!s) s = al_json_arr(g_row, key);
    if (!s) return 0;
    while (*s && *s != '"' && *s != ']') s++;
    if (*s != '"') return 0;
    for (s++; *s && *s != '"'; s++) if (o + 1 < cap) out[o++] = *s;
    out[o] = 0;
    *p = *s ? s + 1 : s;
    return 1;
}

static void ls_node(const char *call)
{
    char v[160], c[24], kind[12];
    const char *p = 0;
    const node_t *n = node_of(call);
    unsigned long long said = named(call, v, sizeof v);
    const int now = n && n->near != NEAR_EARLIER;
    int count = 0;
    kind_of(call, kind, sizeof kind);
    cli_ls_begin();
    line("name", v);
    line("kind", kind_word(kind));
    if (n || said) {
        wst_ago(v, sizeof v, n ? n->at : said, hal_time_epoch());
        line(now ? "heard" : "announced", v);
    }
    if (n) line("distance", near_says(n->near));
    if (n) line("over", n->how);
    if (now) ways(call);
    if (facts(call)) {
        place(v, sizeof v);
        line("place", v);
        fact("machine", "machine");
        fact("fw", "version");
        fact("uptime", "running");
        v[0] = 0;
        while (next_of("serve", &p, c, sizeof c)) { if (v[0]) al_cat(v, "  ", sizeof v); al_cat(v, c, sizeof v); }
        line("serves", v);
        fact("count", "messages");
        fact("packets", "packets");
        fact("npub", "key");
        for (p = 0; next_of("hears", &p, c, sizeof c);) count++;
    }
    if (count) {
        how_many(v, sizeof v, count);
        al_cat(v, "  ", sizeof v);
        al_cat(v, wtr("cli.hears", "the stations it hears"), sizeof v);
        cli_ls_add("hears", 1, "", "", v);
    }
    cli_ls_end();
}

static void ls_hears(const char *call)
{
    char c[24], kind[12];
    const char *p = 0;
    if (!facts(call) || !next_of("hears", &p, c, sizeof c)) { cli_ls_none(); return; }
    cli_ls_begin();
    do {
        const node_t *n = node_of(c);
        if (n) { add_node(n, 0); continue; }
        kind_of(c, kind, sizeof kind);
        cli_ls_add(c, 1, kind_word(kind), c, "");
    } while (next_of("hears", &p, c, sizeof c));
    cli_ls_end();
}

/* Is there anything to say of [call]? [by]: the station whose `hears` it is
 * in, or "". */
static int known(const char *call, const char *by)
{
    char v[80];
    const char *p = 0;
    if (by[0]) {
        if (facts(by)) while (next_of("hears", &p, v, sizeof v)) if (al_eq(v, call)) return 1;
        return 0;
    }
    return node_of(call) || named(call, v, sizeof v);
}

/* nearby/X3AAAA/hears/X3BBBB: step by step, so a folder nobody was shown
 * does not exist. */
static void ls(const char *path)
{
    char part[24], call[24] = "", by[24] = "";
    int at = 0, near = -1;
    for (const char *p = path; *p; at++) {
        unsigned o = 0;
        for (; *p && *p != '/'; p++) if (o + 1 < sizeof part) part[o++] = *p;
        part[o] = 0;
        if (*p) p++;
        if (at == 0) {
            for (int g = 0; g < NEARS; g++) if (al_eq(part, NAME[g])) near = g;
            if (near < 0) { cli_ls_none(); return; }
        } else if (at % 2) {
            upper(call, part, sizeof call);
            if (!known(call, by)) { cli_ls_none(); return; }
        } else {
            if (!al_eq(part, "hears")) { cli_ls_none(); return; }
            al_cpy(by, call, sizeof by);
        }
    }
    if (at == 0) ls_top();
    else if (at == 1) ls_near(near);
    else if (at % 2) ls_hears(call);
    else ls_node(call);
}

/* ---- the commands ---- */

/* Everybody whose callsign or name has [q] in it: here now, then those known
 * by an announcement of any age. */
#define HITS 60
static void find(const char *q)
{
    char up[40], req[160] = "{\"q\":\"", one[512], call[16];
    static char hit[HITS][16];
    int hits = 0;
    upper(up, q, sizeof up);
    al_jesc(req, q, sizeof req - 20);
    al_cat(req, "\",\"limit\":60}", sizeof req);
    cli_ls_begin();
    for (int i = 0; i < g_nodes && hits < HITS; i++)
        if (has(g_node[i].call, up)) { al_cpy(hit[hits++], g_node[i].call, 16); add_node(&g_node[i], 1); }
    int n = hal_xprs_names(req, al_len(req), g_ans, sizeof g_ans - 1);
    g_ans[n > 0 ? n : 0] = 0;
    const char *p = g_ans;
    if (*p == '[') p++;
    while (n > 0 && hits < HITS && (p = al_json_next(p, one, sizeof one)) != 0) {
        char name[48] = "earlier/", kind[12], info[64], ago[32];
        int had = 0;
        if (!al_json(one, "call", call, sizeof call) || !call[0]) continue;
        kind_of(call, kind, sizeof kind);
        if (al_eq(kind, "closed") || al_eq(kind, "open")) continue;   /* a group is no station */
        for (int i = 0; i < hits; i++) had |= al_eq(hit[i], call);
        if (had) continue;
        al_cpy(hit[hits++], call, 16);
        const node_t *k = node_of(call);
        if (k) { add_node(k, 1); continue; }
        al_cat(name, call, sizeof name);
        wst_ago(ago, sizeof ago, numof(one, "ts"), hal_time_epoch());
        al_cpy(info, wtr("cli.announced", "announced"), sizeof info);
        al_cat(info, " ", sizeof info);
        al_cat(info, ago, sizeof info);
        cli_ls_add(name, 1, kind_word(kind), call, info);
    }
    if (hits) cli_ls_end();
    else cli_print(wtr("cli.nothing", "No station matches."));
}

static void tab(const cli_t *c)
{
    char up[40];
    int n = 0;
    upper(up, c->args, sizeof up);
    cli_tab_begin();
    if (cli__eq(c->name, "node"))
        for (int i = 0; i < g_nodes && n < 80; i++)
            if (al_starts(g_node[i].call, up)) { cli_tab_add(g_node[i].call, g_node[i].call, ""); n++; }
    cli_tab_end();
}

int mesh_cli(const char *msg)
{
    static cli_t c;
    if (!cli_read(msg, &c)) return 0;
    read_nodes();
    if (c.tab) tab(&c);
    else if (c.ls) ls(c.args);
    else if (cli__eq(c.name, "node")) {
        char call[24];
        upper(call, c.args, sizeof call);
        if (!call[0]) cli_print(wtr("cli.node_what", "Please add a callsign. Example: node CALLSIGN"));
        else if (known(call, "") || facts(call)) ls_node(call);
        else cli_print(wtr("cli.nobody", "This station is not known here. Type find with a part of its callsign or name."));
    }
    else if (cli__eq(c.name, "find")) {
        if (c.args[0]) find(c.args);
        else cli_print(wtr("cli.find_what", "Please add a callsign or a name. Example: find hill"));
    }
    return 1;
}
