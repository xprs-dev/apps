/*
 * ci.c -- see ci.h.
 */
#include "ci.h"
#include "util.h"
#include "wapp_stations.h"
#include "wapp_xprs.h"

static int is_true(const char *row, const char *key)
{
    char v[8];
    return al_json(row, key, v, sizeof v) && al_eq(v, "true");
}

static int to_int(const char *s)
{
    int neg = 0, v = 0;
    if (*s == '-') { neg = 1; s++; }
    while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0');
    return neg ? -v : v;
}

static void cat_int(char *d, int v, unsigned cap)
{
    if (v < 0) { al_cat(d, "-", cap); v = -v; }
    al_cat_u(d, (unsigned long long)v, cap);
}

int ci_read_ask(const char *row, ci_ask_t *a)
{
    char type[16], ts[24], rssi[12];
    for (unsigned i = 0; i < sizeof *a; i++) ((char *)a)[i] = 0;
    if (!al_json(row, "type", type, sizeof type) || !al_eq(type, "command")) return 0;
    if (!pkt_get(row, "cmd", a->cmd, sizeof a->cmd) || !al_eq(a->cmd, "checkin")) return 0;
    al_json(row, "id", a->id, sizeof a->id);
    al_json(row, "from", a->from, sizeof a->from);
    al_json(row, "scope", a->scope, sizeof a->scope);
    al_json(row, "sig", a->sig, sizeof a->sig);
    al_json(row, "bearer", a->bearer, sizeof a->bearer);
    al_json(row, "via", a->via, sizeof a->via);
    if (al_json(row, "rssi", rssi, sizeof rssi)) a->rssi = to_int(rssi);
    a->in_range = is_true(row, "inRange");
    a->for_us = is_true(row, "forUs");
    if (al_json(row, "ts", ts, sizeof ts)) a->ts = al_epoch(ts);
    return 1;
}

void ci_put(char *out, unsigned cap, unsigned *air, const char *key, const char *value)
{
    if (!value || !value[0]) return;
    pkt_put(out, cap, key, value);
    *air += (*air ? 1u : 0u) + al_len(key) + 1 + al_len(value);
}

/* The packet [out] closed: its length, or -1 when it did not fit [cap]. */
static int done(char *out, unsigned cap)
{
    unsigned n = pkt_end(out, cap);
    return n ? (int)n : -1;
}

void ci_link_of(const char *bearer, char *out, unsigned cap)
{
    static const char *const ok[] = {
        "ble", "lan", "wifi", "espnow", "lora", "halow",
        "vhf", "uhf", "hf", "cb", "pmr"
    };
    out[0] = 0;
    if (al_eq(bearer, "ble5")) { al_cpy(out, "ble", cap); return; }
    for (unsigned i = 0; i < sizeof ok / sizeof ok[0]; i++)
        if (al_eq(bearer, ok[i])) { al_cpy(out, ok[i], cap); return; }
}

static int is_local_link(const char *link)
{
    return al_eq(link, "ble") || al_eq(link, "lan") ||
           al_eq(link, "wifi") || al_eq(link, "espnow");
}

int ci_direct(const char *bearer)
{
    char link[12];
    ci_link_of(bearer, link, sizeof link);
    return link[0] && is_local_link(link);
}

const char *ci_grade(const char *link, const char *route)
{
    if (route && route[0]) return "relayed";
    if (is_local_link(link)) return "local";
    return "regional";
}

int ci_decide(const ci_ask_t *a, const ci_rules_t *r,
              unsigned long long now, int checked_today)
{
    char link[12];
    /* A certificate is the station's word that THIS key asked. A signature
     * we cannot check yet (we have never heard the asker's key) gets no
     * answer: the core has gone to ask for the key, and the asker's courier
     * airs the same ask again within the minute, by when it checks. Any
     * other signature that does not check proves nobody. */
    if (al_eq(a->sig, "unverified")) return CI_WAIT;
    if (!al_eq(a->sig, "verified")) return CI_REFUSED;
    /* Heard outside its own scope's reach: over the internet, say. */
    if (!a->in_range) return CI_REFUSED;
    if (!al_eq(a->scope, "local") && !al_eq(a->scope, "regional")) return CI_REFUSED;
    if (r && r->local_only && !al_eq(a->scope, "local")) return CI_REFUSED;
    ci_link_of(a->bearer, link, sizeof link);
    if (!link[0]) return CI_REFUSED;
    if (!a->ts) return CI_STALE;
    if (now) {
        if (a->ts + CI_FRESH_S < now) return CI_STALE;
        if (a->ts > now + CI_SKEW_S) return CI_STALE;
    }
    if (checked_today) return CI_AGAIN_LATER;
    return CI_OK;
}

int ci_build_ask(char *out, unsigned cap, const char *me, const char *station,
                 unsigned long long now, const char *scope)
{
    char ts[24];
    unsigned air = 0;
    if (!me[0] || !station[0]) return -1;
    al_stamp(ts, sizeof ts, now);
    out[0] = 0;
    ci_put(out, cap, &air, "t", "command");
    ci_put(out, cap, &air, "f", me);
    ci_put(out, cap, &air, "d", station);
    ci_put(out, cap, &air, "ts", ts);
    ci_put(out, cap, &air, "cmd", "checkin");
    ci_put(out, cap, &air, "scope", al_eq(scope, "regional") ? "regional" : "local");
    return air > CI_WIRE_UNSIGNED ? -1 : done(out, cap);
}

/* Put key and value when they still fit signed. 1 when they went in. */
static int opt(char *out, unsigned cap, unsigned *air, const char *key, const char *value)
{
    if (!value || !value[0]) return 0;
    if (*air + 2 + al_len(key) + al_len(value) > CI_WIRE_UNSIGNED) return 0;
    ci_put(out, cap, air, key, value);
    return 1;
}

int ci_build_result(char *out, unsigned cap, const char *me, const ci_ask_t *a,
                    unsigned long long now, int code, const char *file,
                    const char *title, const char *pos)
{
    char ts[24], link[12], num[12] = "";
    unsigned air = 0;
    if (!me[0] || !a->from[0] || !a->id[0]) return -1;
    al_stamp(ts, sizeof ts, now);
    al_cat_u(num, (unsigned long long)code, sizeof num);
    out[0] = 0;
    ci_put(out, cap, &air, "t", "result");
    ci_put(out, cap, &air, "f", me);
    ci_put(out, cap, &air, "d", a->from);
    ci_put(out, cap, &air, "ts", ts);
    ci_put(out, cap, &air, "r", a->id);
    ci_put(out, cap, &air, "code", num);
    /* The answer goes back as far as the ask came, and no further. An ask
     * with a wider scope is refused, and its refusal carries none, so it can
     * reach the asker the way the ask did. */
    if (al_eq(a->scope, "local") || al_eq(a->scope, "regional"))
        ci_put(out, cap, &air, "scope", a->scope);
    if (air > CI_WIRE_UNSIGNED) return -1;
    if (code == CI_OK) {
        /* A check-in is a meeting at a PLACE: without the station's position
         * there is no certificate (ci.h). The radio and the place go first,
         * then the badge, the event, the relays and the signal while they
         * still fit signed. */
        char rssi[16] = "", ref[64];
        if (!wst_pos_ok(pos)) return -1;
        ci_link_of(a->bearer, link, sizeof link);
        ci_ref_of(file ? file : "", ref, sizeof ref);
        opt(out, cap, &air, "link", link);
        if (!opt(out, cap, &air, "pos", pos)) return -1;
        /* The relays say how close the meeting really was (ci_grade): a
         * relayed check-in that cannot say so is not certified at all. */
        if (a->via[0] && !opt(out, cap, &air, "route", a->via)) return -1;
        opt(out, cap, &air, "file", ref);
        opt(out, cap, &air, "title", title);
        if (a->rssi) { cat_int(rssi, a->rssi, sizeof rssi); al_cat(rssi, "dBm", sizeof rssi); }
        opt(out, cap, &air, "rssi", rssi);
    }
    return done(out, cap);
}

int ci_read_cert(const char *pkt, ci_cert_t *c)
{
    char t[12], code[8], ts[24];
    for (unsigned i = 0; i < sizeof *c; i++) ((char *)c)[i] = 0;
    if (!pkt_get(pkt, "t", t, sizeof t) || !al_eq(t, "result")) return 0;
    pkt_get(pkt, "f", c->station, sizeof c->station);
    pkt_get(pkt, "d", c->to, sizeof c->to);
    pkt_get(pkt, "r", c->r, sizeof c->r);
    if (pkt_get(pkt, "code", code, sizeof code)) c->code = to_int(code);
    pkt_get(pkt, "scope", c->scope, sizeof c->scope);
    pkt_get(pkt, "link", c->link, sizeof c->link);
    pkt_get(pkt, "rssi", c->rssi, sizeof c->rssi);
    pkt_get(pkt, "route", c->route, sizeof c->route);
    pkt_get(pkt, "pos", c->pos, sizeof c->pos);
    pkt_get(pkt, "title", c->title, sizeof c->title);
    pkt_get(pkt, "file", c->file, sizeof c->file);
    if (pkt_get(pkt, "ts", ts, sizeof ts)) c->ts = al_epoch(ts);
    return 1;
}

unsigned long long ci_day(unsigned long long epoch, int offset_min)
{
    long long t = (long long)epoch + (long long)offset_min * 60;
    if (t < 0) t = 0;
    return (unsigned long long)t / 86400ULL;
}

void ci_label(char *out, unsigned cap, const char *text)
{
    unsigned o = 0;
    int dash = 0;
    for (const char *p = text; p && *p && o + 1 < cap; p++) {
        char c = *p;
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            out[o++] = c;
            dash = 0;
        } else if ((c == ' ' || c == '-' || c == '_') && o && !dash) {
            out[o++] = '-';
            dash = 1;
        }
    }
    while (o && out[o - 1] == '-') o--;
    out[o] = 0;
}

void ci_ref_of(const char *token, char *out, unsigned cap)
{
    out[0] = 0;
    if (!token) return;
    if (al_starts(token, "file:")) token += 5;
    int dot = 0;
    for (const char *p = token; *p; p++) {
        if (*p == ' ') return;
        if (*p == '.') dot = 1;
    }
    if (!dot || al_len(token) + 1 > cap) return;
    al_cpy(out, token, cap);
}

/* An event; [type], when set, is one more label on its tag: (a check-in
 * point's kind of place). */
static int build_event(char *out, unsigned cap, const char *me,
                       unsigned long long now, const char *pos, const char *title,
                       unsigned long long since, unsigned long long until,
                       const char *file, const char *m, const char *type)
{
    char ts[24], s[24], u[24], label[32], ref[64], tag[48] = "checkin";
    unsigned air = 0;
    ci_label(label, sizeof label, title);
    if (!me[0] || !label[0] || until <= since) return -1;
    ci_ref_of(file ? file : "", ref, sizeof ref);
    al_stamp(ts, sizeof ts, now);
    al_stamp(s, sizeof s, since);
    al_stamp(u, sizeof u, until);
    if (type && ci_place(type)) { al_cat(tag, ",", sizeof tag); al_cat(tag, type, sizeof tag); }
    out[0] = 0;
    ci_put(out, cap, &air, "t", "event");
    ci_put(out, cap, &air, "f", me);
    ci_put(out, cap, &air, "ts", ts);
    ci_put(out, cap, &air, "title", label);
    ci_put(out, cap, &air, "tag", tag);
    /* An event that starts when it is announced says so by its ts:. */
    if (since != now) opt(out, cap, &air, "since", s);
    ci_put(out, cap, &air, "until", u);
    if (air > CI_WIRE_UNSIGNED) return -1;
    opt(out, cap, &air, "file", ref);
    opt(out, cap, &air, "pos", pos);
    /* m: is whole: when it makes the packet too long the core airs it as
     * parts (6.6) and every receiver rejoins them. */
    if (m && m[0]) {
        ci_put(out, cap, &air, "m", m);
        if (air > CI_EVENT_MAX) return -1;
    }
    return done(out, cap);
}

int ci_build_event(char *out, unsigned cap, const char *me,
                   unsigned long long now, const char *pos, const char *title,
                   unsigned long long since, unsigned long long until,
                   const char *file, const char *m)
{
    return build_event(out, cap, me, now, pos, title, since, until, file, m, 0);
}

int ci_build_point(char *out, unsigned cap, const char *me,
                   unsigned long long now, const char *pos, unsigned long long until,
                   const char *file, const char *m, const char *type)
{
    return build_event(out, cap, me, now, pos, CI_POINT_TITLE, now, until, file, m, type);
}

/* ── kinds of place ───────────────────────────────────────────────────── */
const ci_place_t ci_places[] = {
    { "home", "Home", "home" },
    { "work", "Work", "work" },
    { "office", "Office", "business" },
    { "school", "School", "school" },
    { "library", "Library", "local_library" },
    { "coffee", "Coffee", "local_cafe" },
    { "restaurant", "Restaurant", "restaurant" },
    { "bar", "Bar", "local_bar" },
    { "bakery", "Bakery", "bakery_dining" },
    { "market", "Market", "storefront" },
    { "shop", "Shop", "shopping_bag" },
    { "mall", "Mall", "local_mall" },
    { "pharmacy", "Pharmacy", "local_pharmacy" },
    { "hospital", "Hospital", "local_hospital" },
    { "gym", "Gym", "fitness_center" },
    { "pool", "Pool", "pool" },
    { "sports", "Sports ground", "sports_soccer" },
    { "stadium", "Stadium", "stadium" },
    { "park", "Park", "park" },
    { "garden", "Garden", "yard" },
    { "beach", "Beach", "beach_access" },
    { "campsite", "Campsite", "cabin" },
    { "forest", "Forest", "forest" },
    { "farm", "Farm", "agriculture" },
    { "hotel", "Hotel", "hotel" },
    { "museum", "Museum", "museum" },
    { "gallery", "Gallery", "palette" },
    { "theater", "Theater", "theater_comedy" },
    { "cinema", "Cinema", "movie" },
    { "concert", "Concert hall", "music_note" },
    { "church", "Place of worship", "church" },
    { "townhall", "Town hall", "account_balance" },
    { "post-office", "Post office", "local_post_office" },
    { "police", "Police", "local_police" },
    { "fire-station", "Fire station", "local_fire_department" },
    { "train", "Train", "train" },
    { "metro", "Metro", "subway" },
    { "tram", "Tram", "tram" },
    { "bus", "Bus", "directions_bus" },
    { "car", "Car", "directions_car" },
    { "boat", "Boat", "directions_boat" },
    { "ferry", "Ferry", "directions_ferry" },
    { "plane", "Plane", "flight" },
    { "airport", "Airport", "local_airport" },
    { "harbour", "Harbour", "anchor" },
    { "bike", "Bike", "directions_bike" },
    { "parking", "Parking", "local_parking" },
    { "fuel", "Fuel station", "local_gas_station" },
    { "club", "Club", "groups" },
    { "radio-club", "Radio club", "radio" },
    { "repeater", "Repeater", "cell_tower" },
    { "workshop", "Workshop", "handyman" },
    { "festival", "Festival", "festival" },
    { "other", "Other", "place" }
};
const unsigned ci_places_n = sizeof ci_places / sizeof ci_places[0];

const ci_place_t *ci_place(const char *id)
{
    if (!id || !id[0]) return 0;
    for (unsigned i = 0; i < ci_places_n; i++) if (al_eq(ci_places[i].id, id)) return &ci_places[i];
    return 0;
}

void ci_point_type(const char *pkt, char *out, unsigned cap)
{
    char v[96];
    out[0] = 0;
    if (!pkt_get(pkt, "tag", v, sizeof v)) return;
    const char *p = v;
    while (*p) {
        char w[32];
        unsigned k = 0;
        while (*p == ',') p++;
        while (*p && *p != ',' && k + 1 < sizeof w) w[k++] = *p++;
        w[k] = 0;
        while (*p && *p != ',') p++;
        if (!al_eq(w, "checkin") && ci_place(w)) { al_cpy(out, w, cap); return; }
    }
}

/* ── time in range ────────────────────────────────────────────────────── */
int ci_visit_step(unsigned long long *start, unsigned long long *last,
                  unsigned long long heard_at, unsigned long long now,
                  unsigned long long gap)
{
    if (*start) {
        if (heard_at > *last && heard_at - *last <= gap) { *last = heard_at; return CI_V_EXTEND; }
        if (now > *last && now - *last > gap) return CI_V_CLOSE;
        return CI_V_NONE;
    }
    if (heard_at && heard_at <= now && now - heard_at <= gap) {
        *start = *last = heard_at;
        return CI_V_OPEN;
    }
    return CI_V_NONE;
}

static void span_part(char *out, unsigned cap, unsigned long long v, const char *unit)
{
    if (!v) return;
    if (out[0]) al_cat(out, " ", cap);
    al_cat_u(out, v, cap);
    al_cat(out, unit, cap);
}

void ci_span(char *out, unsigned cap, unsigned long long s)
{
    static const unsigned long long M = 60, H = 3600, D = 86400, W = 7 * 86400, MO = 30 * 86400, Y = 365 * 86400;
    out[0] = 0;
    if (s < M) { al_cpy(out, s ? "under a minute" : "0 min", cap); return; }
    if (s < H) { span_part(out, cap, s / M, " min"); return; }
    if (s < D) { span_part(out, cap, s / H, " h"); span_part(out, cap, s % H / M, " min"); return; }
    if (s < W) { span_part(out, cap, s / D, " d"); span_part(out, cap, s % D / H, " h"); return; }
    if (s < MO) { span_part(out, cap, s / W, " wk"); span_part(out, cap, s % W / D, " d"); return; }
    if (s < Y) {
        span_part(out, cap, s / MO, " mo");
        /* What is left: weeks, or days when it is less than one. */
        if (s % MO >= W) span_part(out, cap, s % MO / W, " wk");
        else span_part(out, cap, s % MO / D, " d");
        return;
    }
    span_part(out, cap, s / Y, " y");
    span_part(out, cap, s % Y / MO, " mo");
}

int ci_build_badge(char *out, unsigned cap, const char *me,
                   unsigned long long now, const char *ref,
                   unsigned long long size)
{
    char ts[24], r[64], sz[24] = "";
    unsigned air = 0;
    ci_ref_of(ref, r, sizeof r);
    if (!me[0] || !r[0]) return -1;
    al_stamp(ts, sizeof ts, now);
    if (size) { al_cat_u(sz, size, sizeof sz); al_cat(sz, "B", sizeof sz); }
    out[0] = 0;
    ci_put(out, cap, &air, "t", "file");
    ci_put(out, cap, &air, "f", me);
    ci_put(out, cap, &air, "ts", ts);
    ci_put(out, cap, &air, "file", r);
    ci_put(out, cap, &air, "size", sz);
    ci_put(out, cap, &air, "m", "Check-in badge");
    return air > CI_WIRE_UNSIGNED ? -1 : done(out, cap);
}

static const struct { unsigned days; const char *name; } k_levels[] = {
    { 1, "Newcomer" }, { 3, "Visitor" }, { 7, "Regular" },
};
#define CI_NLEVELS (sizeof k_levels / sizeof k_levels[0])

const char *ci_level(unsigned days, unsigned *next, const char **next_name)
{
    unsigned i = 0;
    while (i + 1 < CI_NLEVELS && days >= k_levels[i + 1].days) i++;
    if (next) *next = i + 1 < CI_NLEVELS ? k_levels[i + 1].days : 0;
    if (next_name) *next_name = i + 1 < CI_NLEVELS ? k_levels[i + 1].name : "";
    return days ? k_levels[i].name : "";
}

unsigned ci_goal(unsigned streak)
{
    static const unsigned goals[] = { 3, 7, 14, 30, 60, 100, 365 };
    for (unsigned i = 0; i < sizeof goals / sizeof goals[0]; i++)
        if (streak < goals[i]) return goals[i];
    return (streak / 100 + 1) * 100;
}

unsigned ci_streak(const unsigned long long *days, int n, unsigned long long today, unsigned *best)
{
    unsigned cur = 0, run = 0, top = 0;
    for (int i = 0; i < n; i++) {
        run = i && days[i] + 1 == days[i - 1] ? run + 1 : 1;
        if (run > top) top = run;
        /* The current run: it starts today or yesterday and is unbroken. */
        if (run == (unsigned)i + 1 && (days[0] == today || days[0] + 1 == today)) cur = run;
    }
    if (best) *best = top;
    return cur;
}
