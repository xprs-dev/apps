/*
 * firmwares -- install XPRS on a board, set up the station you just flashed
 * (XPRS.md 11.9, 11.10), keep it updated (11.8) and read how it is doing
 * (15.5).
 *
 * One list, no tabs: the boards on a USB cable, then the stations heard on
 * WiFi, Bluetooth or LoRa (waiting for an owner, yours, other people's),
 * then, with nothing on the cable, how to plug a board in. Each row is drawn
 * with how it is reached (usb, wifi, bluetooth), never a random pattern.
 * A tap opens what it is:
 *
 *   Flash     a board on the cable: its picture, one line saying what
 *             happens next, a progress bar while it works, what is known
 *             about it, and one button, Install XPRS. Advanced options hold
 *             the rest: another board, a chosen callsign, erase settings.
 *   Station   a station on the air: its firmware (and whether a newer one
 *             is published), how long it has run, how it is heard, whose it
 *             is and how it is set, as plain rows; then what can be done:
 *             Claim, Update firmware, WiFi, Settings, Callsign, Statistics,
 *             History.
 *
 * Back is the host's arrow and the phone's gesture: `screen_closed` steps
 * back one panel (WiFi -> Station -> the list), so no screen carries a Back
 * button of its own.
 *
 * A freshly flashed station has no owner, no network and no name, and says
 * so: it airs `t:request q:owner` with its key in `k:` on its local bearers.
 * This wapp hears that on `xprs.request`, tells the person holding the phone
 * that a station nearby can be set up, and then, one small screen per task:
 *
 *   Station   what it is and how it stands; Claim while nobody owns it
 *   WiFi      network and password, sealed in x: to the station's key
 *   Name      nick, time zone, its own hotspot
 *   Identity  a new key the station makes, or an nsec, sealed; or the
 *             callsign an authority issued its owner (6.4.2), same key
 *   Stats     15.5 telemetry the core already heard, the policy (11.9,
 *             anybody may ask), and the firmware's own diagnostics
 *   Answers   every answer the station gave
 *
 * And before any of that, the Flash tab: a board on a USB cable (an OTG
 * cable on the phone) gets an XPRS image from xprs.dev written to it. The
 * core identifies the chip and what it runs, says which published boards
 * fit, downloads and writes the image and verifies it (hal_flash_*); this
 * wapp picks and draws. While it still holds the cable the core also makes
 * the board the active profile's, on its console (11.9: whoever holds the
 * cable can reflash it anyway), so a board flashed here never waits for an
 * owner on the air, where anybody nearby could answer first; it joins the
 * list as yours when `core.flash` says so (on_claim).
 *
 * Every packet goes through hal_xprs_send, in its JSON form (XPRS.md 4.10:
 * the core writes and reads the wire, never this wapp), and every secret through
 * hal_encrypt: the core owns the radio, the signature and the key, and this
 * wapp never learns which bearer carried anything (docs/architecture.md).
 * Passwords arrive in `$type:"secret"` fields, which the host never stores,
 * are sealed the moment they are read, and the buffers are cleared.
 *
 * Event-driven, no clock, no transport. A command is handed to the core once;
 * the core airs it again until the station answers and says so on
 * `xprs.status.tx` when it never does. This wapp listens for answers only
 * while it has asked something, for identities only while a station is
 * changing its key, and for observations only while a policy ask is out: an
 * idle phone hands it nothing but the rare ask to be claimed.
 */
#include "../hal/xprs_wasm_hal.h"
#include "wire.h"
#include "../sdk/wapp_xprs.h"
#include "devices.h"

#define ST_MAX       32

typedef struct {
    char call[12];
    char npub[70];
    int  asking;                  /* a Refresh is out: empty tiles read "..." */
    /* What it said about itself (11.10 results, zdiag, q:policy, q:mail). */
    char nick[20], wifi[12], ip[20], ap[4], zone[8];
    char lora[12];                /* its LoRa mode (14.8); empty: no radio */
    char freq[16];                /* the channel it is on, as it reported it */
    char fw[24], uptime[16], peers[8], heap[20], reset[16];
    char health[16], slot[16], radio[48], crash[32], mail[8];
    char count[12], room[12];     /* records held, room left: an owner's ask */
    char life[16];
    int  soft;                    /* a phone or a computer, not a board: it
                                   * answered the diagnostics ask with what it
                                   * holds and none of a board's own figures */
    char pol_owner[40], pol_use[12], pol_first[40], pol_serve[40];
    char pol_room[4];             /* 13.0.2 room: yes|no, takes new people */
    char pol_pos[48], pol_acc[12]; /* where it says it is (15.1), "-" none */
    char bearer[8];
    int  rssi;
    unsigned long long heard_ms;
    int  unowned;                 /* asked to be claimed */
    int  mine;                    /* claimed by this profile */
    int  theirs;                  /* owned by somebody else */
    /* The one command in flight to it, in its JSON form, kept only to say
     * it again after a 408, under a newer stamp. */
    char pend[DV_PKT_MAX];
    char pend_id[7];
    char pend_what[8];            /* claim wifi set key zdiag zcore */
    int  pend_408, pend_final;
    char last_what[8];            /* what a late final answer was to */
    char next_x[200];             /* the second half of a long ssid+pass */
    char rekey_npub[70];          /* following a new key (11.10) */
    char want_call[12];           /* the callsign a call: asked for */
    unsigned long long last_ts;   /* the last ts: we used with it */
    int  ask_pol;                 /* a q:policy is out: observations wanted */
    int  probe;                   /* heard, not yet known to be ours: asked */
    char now[240];                /* the one line the Station screen shows */
    char board[24];               /* zb: in its zdiag answer, "sensecap-p1-pro" */
} st_t;
static int st_nrf(const st_t *s);
static int only_relayed(st_t *s, char *out, unsigned cap);
static void machine_of(const st_t *s, int have, char *out, unsigned cap);
static void machine_words(const char *m, char *out, unsigned cap);
static const char *machine_picture(const char *m);
static const char *machine_icon(const char *m);
static int route_words(char *out, unsigned cap);
static void route_rows(void);

static st_t g_st[ST_MAX];
static int  g_nst;
static int  g_sel = -1;
static int  g_sub_res, g_sub_tx, g_sub_ids, g_sub_obs;
static char g_me[16];
static char g_dev_call[16];         /* this device's own station, if it has one */
static char g_my_npub[70];

/* The last few identities heard, so a station that changed its key can be
 * followed even when its 202 k: was missed: its 200 then arrives from a
 * callsign this table names (11.10). */
static struct { char call[12]; char npub[70]; } g_ids[4];
static int g_ids_w;

/* A callsign chosen on the Flash panel (ui.callsign.pick): the key that
 * derives it, held in memory only, for the next board flashed here. Once
 * the cable has made that board ours, [g_key_for] names it, and the key is
 * sent to it sealed (give_key) as soon as the core has heard its own key. */
static char g_want_call[12], g_want_nsec[72], g_key_for[12];

static void forget_wanted(void)
{
    for (unsigned i = 0; i < sizeof g_want_nsec; i++) g_want_nsec[i] = 0;
    g_want_call[0] = 0;
    g_key_for[0] = 0;
}

#define g_ev    dv_ev
#define g_topic dv_topic
#define g_buf   dv_buf
static char g_out[8192];
/* The owner's API answers (below, "The owner's station API"), read by the
 * station figures too. */
static char g_zfor[16], g_znet[1400];
static char g_host[2048];         /* one hal_xprs_station answer */
static char g_heard[65536];       /* one hal_xprs_stations answer. A busy place
                                   * is far past 16 KB: with 71 stations heard
                                   * (bench, 2026-11-28) the answer did not
                                   * fit, and a list that does not fit found
                                   * NO station at all, yours included. */
/* Stations that said they are somebody else's, this session: not asked
 * again every time the page opens. */
static char g_notmine[8][12];
static int  g_notmine_w;

static void say(const char *json) { hal_msg_send(json, dv_len(json)); }

/* ── Who we are ───────────────────────────────────────────────────────── */
static void who_am_i(void)
{
    uint32_t n = hal_identity(g_me, sizeof g_me - 1);
    g_me[n] = 0;
    n = hal_identity_device(g_dev_call, sizeof g_dev_call - 1);
    g_dev_call[n] = 0;
    char pk[80];
    n = hal_identity_pubkey(pk, sizeof pk - 1);
    pk[n] = 0;
    if (dv_starts(pk, "npub1")) {
        dv_cpy(g_my_npub, pk, sizeof g_my_npub);
    } else if (n) {
        n = hal_npub(pk, dv_len(pk), g_my_npub, sizeof g_my_npub - 1);
        g_my_npub[n] = 0;
    }
}

/* ── The stations, kept across the engine's restarts ─────────────────── */
static int find(const char *call)
{
    for (int i = 0; i < g_nst; i++) if (dv_eq(g_st[i].call, call)) return i;
    return -1;
}

static int is_this_device(const st_t *s)
{
    return g_dev_call[0] && dv_eq(s->call, g_dev_call);
}

static int add(const char *call)
{
    int i = find(call);
    if (i >= 0) return i;
    if (g_nst >= ST_MAX) {
        /* Forget the longest-unheard one that is not ours. */
        int old = -1;
        for (int j = 0; j < g_nst; j++)
            if (!g_st[j].mine && (old < 0 || g_st[j].heard_ms < g_st[old].heard_ms)) old = j;
        if (old < 0) return -1;
        i = old;
    } else {
        i = g_nst++;
    }
    st_t *s = &g_st[i];
    for (unsigned k = 0; k < sizeof *s; k++) ((char *)s)[k] = 0;
    dv_cpy(s->call, call, sizeof s->call);
    return i;
}

static void drop(int i)
{
    if (i < 0 || i >= g_nst) return;
    if (g_sel == i) g_sel = -1;
    else if (g_sel > i) g_sel--;
    for (int j = i; j + 1 < g_nst; j++) g_st[j] = g_st[j + 1];
    g_nst--;
    for (unsigned k = 0; k < sizeof g_st[g_nst]; k++) ((char *)&g_st[g_nst])[k] = 0;
}

static void kv_put(const char *k, const char *v) { hal_kv_set(k, dv_len(k), v, dv_len(v)); }

static void save(void)
{
    char list[ST_MAX * 13] = "";
    for (int i = 0; i < g_nst; i++) {
        st_t *s = &g_st[i];
        if (!s->mine && !s->unowned && !s->theirs) continue;
        if (list[0]) dv_cat(list, ",", sizeof list);
        dv_cat(list, s->call, sizeof list);
        char k[24] = "st.", v[320] = "";
        dv_cat(k, s->call, sizeof k);
        dv_cat(v, s->npub, sizeof v);
        dv_cat(v, s->mine ? "|1|" : "|0|", sizeof v);
        dv_cat(v, s->unowned ? "1|" : "0|", sizeof v);
        dv_cat(v, s->nick, sizeof v);
        dv_cat(v, "|", sizeof v);
        dv_cat(v, s->fw, sizeof v);
        dv_cat(v, s->theirs ? "|1|" : "|0|", sizeof v);
        dv_cat(v, s->wifi, sizeof v);
        dv_cat(v, "|", sizeof v);
        dv_cat(v, s->ip, sizeof v);
        /* The policy it last stated, so the Stats screen opens with it. */
        dv_cat(v, "|", sizeof v); dv_cat(v, s->pol_owner, sizeof v);
        dv_cat(v, "|", sizeof v); dv_cat(v, s->pol_use, sizeof v);
        dv_cat(v, "|", sizeof v); dv_cat(v, s->pol_first, sizeof v);
        dv_cat(v, "|", sizeof v); dv_cat(v, s->pol_serve, sizeof v);
        kv_put(k, v);
    }
    kv_put("st.list", list);
}

/* What the station last answered to cmd:zdiag, so the Stats screen opens
 * with the last known figures and says when they are being refreshed. */
static void save_stats(const st_t *s)
{
    char k[24] = "stx.", v[220] = "";
    dv_cat(k, s->call, sizeof k);
    const char *f[] = { s->uptime, s->peers, s->heap, s->reset, s->health, s->slot, s->radio, s->crash, s->mail };
    for (unsigned i = 0; i < sizeof f / sizeof f[0]; i++) {
        if (i) dv_cat(v, "|", sizeof v);
        dv_cat(v, f[i], sizeof v);
    }
    kv_put(k, v);
}

static void load_stats(st_t *s)
{
    char k[24] = "stx.", v[220];
    dv_cat(k, s->call, sizeof k);
    uint32_t n = hal_kv_get(k, dv_len(k), v, sizeof v - 1);
    v[n] = 0;
    if (!n) return;
    char *f[9] = {0};
    f[0] = v;
    for (int j = 1, q = 0; v[q] && j < 9; q++)
        if (v[q] == '|') { v[q] = 0; f[j++] = v + q + 1; }
    char *dst[] = { s->uptime, s->peers, s->heap, s->reset, s->health, s->slot, s->radio, s->crash, s->mail };
    unsigned caps[] = { sizeof s->uptime, sizeof s->peers, sizeof s->heap, sizeof s->reset, sizeof s->health,
                        sizeof s->slot, sizeof s->radio, sizeof s->crash, sizeof s->mail };
    for (int i = 0; i < 9; i++) if (f[i]) dv_cpy(dst[i], f[i], caps[i]);
}

static void load(void)
{
    char list[ST_MAX * 13 + 1];
    uint32_t n = hal_kv_get("st.list", 7, list, sizeof list - 1);
    list[n] = 0;
    for (char *p = list; *p; ) {
        char call[12];
        unsigned c = 0;
        while (*p && *p != ',' && c < sizeof call - 1) call[c++] = *p++;
        call[c] = 0;
        if (*p == ',') p++;
        if (!call[0]) continue;
        char k[24] = "st.", v[320];
        dv_cat(k, call, sizeof k);
        n = hal_kv_get(k, dv_len(k), v, sizeof v - 1);
        v[n] = 0;
        int i = add(call);
        if (i < 0) break;
        st_t *s = &g_st[i];
        /* npub|mine|unowned|nick|fw|theirs|wifi|ip|owner|use|first|serve */
        char *f[12] = {0};
        f[0] = v;
        for (int j = 1, q = 0; v[q] && j < 12; q++)
            if (v[q] == '|') { v[q] = 0; f[j++] = v + q + 1; }
        dv_cpy(s->npub, f[0], sizeof s->npub);
        s->mine = f[1] && f[1][0] == '1';
        s->unowned = f[2] && f[2][0] == '1';
        if (f[3]) dv_cpy(s->nick, f[3], sizeof s->nick);
        if (f[4]) dv_cpy(s->fw, f[4], sizeof s->fw);
        s->theirs = f[5] && f[5][0] == '1';
        if (f[6]) dv_cpy(s->wifi, f[6], sizeof s->wifi);
        if (f[7]) dv_cpy(s->ip, f[7], sizeof s->ip);
        if (f[8]) dv_cpy(s->pol_owner, f[8], sizeof s->pol_owner);
        if (f[9]) dv_cpy(s->pol_use, f[9], sizeof s->pol_use);
        if (f[10]) dv_cpy(s->pol_first, f[10], sizeof s->pol_first);
        if (f[11]) dv_cpy(s->pol_serve, f[11], sizeof s->pol_serve);
        load_stats(s);
    }
}

/* ── What the core holds about a station (hal_xprs_station) ──────────── */
/* The phone or computer this runs on is a station too, and its profiles own
 * it (docs/architecture.md, "The device and its people"): listed as yours
 * with no claim and no ask, since nothing has to be learned over the air. */
static void this_device(void)
{
    if (!g_dev_call[0] || !g_me[0]) return;
    int i = add(g_dev_call);
    if (i < 0) return;
    st_t *s = &g_st[i];
    s->mine = 1; s->unowned = 0; s->theirs = 0; s->probe = 0;
    if (!s->pol_owner[0]) dv_cpy(s->pol_owner, g_me, sizeof s->pol_owner);
}

/* The stations the core knows to be ours by their own signed word (11.9):
 * a phone at home that named us an administrator, a board claimed from
 * another device. They are ours wherever they are, so they are listed
 * without having been heard here, which is what lets one be administered
 * from somewhere it has never been in earshot. */
static void owned_from_core(void)
{
    char list[400], call[12];
    int32_t n = hal_xprs_owned(list, sizeof list - 1);
    if (n <= 0) return;
    list[n] = 0;
    for (const char *p = dv_json_top(list); p; ) {
        p = dv_json_next_str(p, call, sizeof call);
        if (!p || !call[0]) break;
        int was = find(call);
        if (was >= 0 && g_st[was].mine) continue;
        int i = add(call);
        if (i < 0) break;
        st_t *s = &g_st[i];
        s->mine = 1; s->unowned = 0; s->theirs = 0; s->probe = 0;
    }
}

/* Fills g_host; 1 when the core has heard it this hour. */
static int host_facts(const st_t *s)
{
    int n = hal_xprs_station(s->call, dv_len(s->call), g_host, sizeof g_host - 1);
    if (n <= 0) { g_host[0] = 0; return 0; }
    g_host[n] = 0;
    return 1;
}

/* The station's key, from the core, for one we did not hear ask to be
 * claimed (owned by cable, or claimed before this phone's list was made):
 * without it nothing can be sealed to it. Call right after host_facts. */
static void key_from_core(st_t *s, int have)
{
    char k[72];
    if (s->npub[0] || !have) return;
    if (dv_json(g_host, "npub", k, sizeof k) && dv_starts(k, "npub1"))
        dv_cpy(s->npub, k, sizeof s->npub);
}

static unsigned long long host_num(const char *key)
{
    char v[24];
    if (!dv_json(g_host, key, v, sizeof v)) return 0;
    unsigned long long n = 0;
    for (const char *p = v; *p >= '0' && *p <= '9'; p++) n = n * 10 + (unsigned)(*p - '0');
    return n;
}

static void ago_words(unsigned long long ms, char *out, unsigned cap)
{
    dv_cpy(out, "", cap);
    if (ms < 60000ULL)         { dv_cat_u(out, ms / 1000, cap); dv_cat(out, " s ago", cap); }
    else if (ms < 3600000ULL)  { dv_cat_u(out, ms / 60000, cap); dv_cat(out, " min ago", cap); }
    else                       { dv_cat_u(out, ms / 3600000, cap); dv_cat(out, " h ago", cap); }
}

/* "BLE -87 dBm" or "LAN", from the core's last sighting, else what the ask
 * carried. [rssi_out], when given, gets the level alone for a tile. */
static void signal_parts(const st_t *s, int have_host, char *out, unsigned cap, int *rssi_out)
{
    char b[8] = "";
    int rssi = s->rssi;
    if (have_host) {
        dv_json(g_host, "bearer", b, sizeof b);
        char r[12];
        if (dv_json(g_host, "rssi", r, sizeof r)) {
            int neg = r[0] == '-', v = 0;
            for (const char *p = r + neg; *p >= '0' && *p <= '9'; p++) v = v * 10 + (*p - '0');
            rssi = neg ? -v : v;
        }
    }
    if (!b[0]) dv_cpy(b, s->bearer, sizeof b);
    out[0] = 0;
    for (unsigned j = 0; b[j] && j < sizeof b; j++) {
        char c[2] = { dv_up(b[j]), 0 };
        dv_cat(out, c, cap);
    }
    if (dv_eq(out, "BLE5")) dv_cpy(out, "BLE", cap);
    if (rssi_out) { *rssi_out = rssi; if (!out[0]) dv_cpy(out, "not heard", cap); return; }
    if (rssi) { dv_cat(out, " -", cap); dv_cat_u(out, (unsigned)(rssi < 0 ? -rssi : rssi), cap); dv_cat(out, " dBm", cap); }
    if (!out[0]) dv_cpy(out, "not heard", cap);
}


static void tile(const char *id, const char *label, const char *value,
                 const char *unit, const char *hint, const char *progress, int alert);

/* The Signal tile: the level as the number, the bearer and the age as the
 * hint, so a phone-width tile is not cut short. */

/* ── Screens ──────────────────────────────────────────────────────────── */
static void log_line(const char *call, const char *text)
{
    char m[400] = "{\"type\":\"ui.log.append\",\"field\":\"log\",\"line\":\"";
    if (call && call[0]) { dv_jesc(m, call, sizeof m); dv_cat(m, ": ", sizeof m); }
    dv_jesc(m, text, sizeof m);
    dv_cat(m, "\"}", sizeof m);
    say(m);
    /* And the host's log: a headless engine's lines reach /api/log, which
     * is where a setup that went wrong gets read afterwards. Only what a
     * person did or a station answered comes through here, never a packet. */
    char l[200] = "firmwares: ";
    if (call && call[0]) { dv_cat(l, call, sizeof l); dv_cat(l, ": ", sizeof l); }
    dv_cat(l, text, sizeof l);
    hal_log(1, l, dv_len(l));
}

static void field_set(const char *field, const char *value)
{
    char m[200] = "{\"type\":\"ui.field.set\",\"field\":\"";
    dv_cat(m, field, sizeof m);
    dv_cat(m, "\",\"value\":\"", sizeof m);
    dv_jesc(m, value, sizeof m);
    dv_cat(m, "\"}", sizeof m);
    say(m);
}

/* `<name>__hidden`: the host leaves the button or field off the screen. */
static void flag_hidden(const char *name, int hidden)
{
    char m[120] = "{\"type\":\"ui.field.set\",\"field\":\"";
    dv_cat(m, name, sizeof m);
    dv_cat(m, hidden ? "__hidden\",\"value\":true}" : "__hidden\",\"value\":false}", sizeof m);
    say(m);
}

/* The panel open now, so `screen_closed` (the host's back arrow, or the
 * phone's back gesture) can step back to the screen it came from instead of
 * dropping the person on the list. */
static char g_screen[16];

/* What the Flash panel was last opened as, to retitle it when the board
 * turns out to be a T-Deck rather than "Install XPRS". */
static char g_flash_shown[40];

static void screen_open(const char *name, const char *title)
{
    dv_cpy(g_screen, name, sizeof g_screen);
    dv_front(DV_ST);
    if (dv_eq(name, "Flash")) dv_cpy(g_flash_shown, title, sizeof g_flash_shown);
    char m[160] = "{\"type\":\"ui.screen.open\",\"name\":\"";
    dv_cat(m, name, sizeof m);
    dv_cat(m, "\",\"title\":\"", sizeof m);
    dv_jesc(m, title, sizeof m);
    dv_cat(m, "\"}", sizeof m);
    say(m);
}

/* One details section with one line, for a "what is happening" row. */
static void one_line(const char *field, const char *title, const char *text)
{
    char m[300] = "{\"type\":\"ui.field.set\",\"field\":\"";
    dv_cat(m, field, sizeof m);
    if (!text || !text[0]) { dv_cat(m, "\",\"value\":[]}", sizeof m); say(m); return; }
    dv_cat(m, "\",\"value\":[{\"title\":\"\",\"items\":[{\"label\":\"", sizeof m);
    dv_jesc(m, title, sizeof m);
    dv_cat(m, "\",\"value\":\"", sizeof m);
    dv_jesc(m, text, sizeof m);
    dv_cat(m, "\"}]}]}", sizeof m);
    say(m);
}

/* The latest thing about a station, on its screen and the WiFi screen. */
static void set_now(st_t *s, const char *text)
{
    dv_cpy(s->now, text, sizeof s->now);
    if (g_sel >= 0 && &g_st[g_sel] == s) {
        one_line("now", "Now", s->now);
        one_line("wifi_now", "Now", s->now);
        one_line("admins_now", "Now", s->now);
        one_line("settings_now", "Now", s->now);
        one_line("callsign_now", "Now", s->now);
    }
}

/* ── Stats tiles ──────────────────────────────────────────────────────── */
static void tiles_begin(const char *field)
{
    dv_cpy(g_out, "{\"type\":\"ui.stats.set\",\"field\":\"", sizeof g_out);
    dv_cat(g_out, field, sizeof g_out);
    dv_cat(g_out, "\",\"tiles\":[", sizeof g_out);
}

static const char *g_empty = "?";   /* what an empty tile shows */

/* The next tiles are progress cards: the whole row, the figure big, the bar
 * thick, and nothing behind them to open. */
static int g_tile_wide;

static void tile(const char *id, const char *label, const char *value,
                 const char *unit, const char *hint, const char *progress, int alert)
{
    unsigned n = dv_len(g_out);
    if (g_out[n - 1] != '[') dv_cat(g_out, ",", sizeof g_out);
    dv_cat(g_out, "{\"id\":\"", sizeof g_out);
    dv_jesc(g_out, id, sizeof g_out);
    dv_cat(g_out, "\",\"label\":\"", sizeof g_out);
    dv_jesc(g_out, label, sizeof g_out);
    dv_cat(g_out, "\",\"value\":\"", sizeof g_out);
    dv_jesc(g_out, value && value[0] ? value : g_empty, sizeof g_out);
    dv_cat(g_out, "\"", sizeof g_out);
    if (unit && unit[0]) { dv_cat(g_out, ",\"unit\":\"", sizeof g_out); dv_jesc(g_out, unit, sizeof g_out); dv_cat(g_out, "\"", sizeof g_out); }
    if (hint && hint[0]) { dv_cat(g_out, ",\"hint\":\"", sizeof g_out); dv_jesc(g_out, hint, sizeof g_out); dv_cat(g_out, "\"", sizeof g_out); }
    if (progress && progress[0]) { dv_cat(g_out, ",\"progress\":", sizeof g_out); dv_cat(g_out, progress, sizeof g_out); }
    if (alert) dv_cat(g_out, ",\"alert\":true", sizeof g_out);
    /* Every figure opens what is behind it (push_tile). */
    dv_cat(g_out, g_tile_wide ? ",\"wide\":true" : ",\"tap\":true", sizeof g_out);
    dv_cat(g_out, "}", sizeof g_out);
}

static void tiles_end(void)
{
    dv_cat(g_out, "]}", sizeof g_out);
    say(g_out);
}

/* ── Words a person reads ─────────────────────────────────────────────── */
/* The newest firmware the catalogue offers (flash_read keeps it), so a
 * station heard on the air can be told it has an update. Stations do not
 * say which board they are, so this is the newest of any board: every
 * board is published at one version, and a station behind it is behind. */
static char g_latest[24];

/* What a bearer is called on the screen. */
static const char *bearer_name(const char *b)
{
    if (dv_starts(b, "ble")) return "Bluetooth";
    if (dv_eq(b, "lan")) return "WiFi network";
    if (dv_eq(b, "wifi")) return "WiFi";
    if (dv_eq(b, "lora")) return "LoRa radio";
    if (dv_eq(b, "rns") || dv_eq(b, "reticulum")) return "Internet (Reticulum)";
    if (dv_eq(b, "espnow")) return "ESP-NOW";
    return b[0] ? b : "";
}

/* Its icon on a list row: how it is reached, never a random pattern. */
static const char *bearer_icon(const char *b)
{
    if (dv_starts(b, "ble")) return "bluetooth";
    if (dv_eq(b, "lan") || dv_eq(b, "wifi")) return "wifi";
    if (dv_eq(b, "lora")) return "cell_tower";
    return "router";
}

/* The bearer it was last heard on, from the core or from its ask. */
static void bearer_of(const st_t *s, int have, char *out, unsigned cap)
{
    out[0] = 0;
    if (have) dv_json(g_host, "bearer", out, cap);
    if (!out[0]) dv_cpy(out, s->bearer, cap);
    for (char *p = out; *p; p++) if (*p >= 'A' && *p <= 'Z') *p = (char)(*p + 32);
}

/* The firmware version it runs: what the core heard last, else what it
 * told us. */
static void fw_of(const st_t *s, int have, char *out, unsigned cap)
{
    out[0] = 0;
    if (have) dv_json(g_host, "fw", out, cap);
    if (!out[0]) dv_cpy(out, s->fw, cap);
}

static int behind(const char *fw) { return fw[0] && g_latest[0] && dv_ver_cmp(fw, g_latest) < 0; }

/* When this device installed its firmware over the cable (kv fl.<call>:
 * "<epoch>|<version>"), as "3 days ago". 0 when it did not. */
static int installed_words(const char *call, char *out, unsigned cap)
{
    char k[24] = "fl.", v[48];
    dv_cat(k, call, sizeof k);
    uint32_t n = hal_kv_get(k, dv_len(k), v, sizeof v - 1);
    v[n] = 0;
    unsigned long long at = 0;
    for (const char *p = v; *p >= '0' && *p <= '9'; p++) at = at * 10 + (unsigned)(*p - '0');
    unsigned long long now = hal_time_epoch();
    if (!at || !now || now < at) return 0;
    unsigned long long d = (now - at) / 86400ULL;
    out[0] = 0;
    if (d == 0) dv_cpy(out, "today", cap);
    else if (d == 1) dv_cpy(out, "yesterday", cap);
    else { dv_cat_u(out, d, cap); dv_cat(out, " days ago", cap); }
    dv_cat(out, ", from this device", cap);
    return 1;
}

/* ── Details: label and value rows, in titled sections ───────────────── */
static int g_det_first, g_det_rows, g_det_any;
/* The details field being written: one with no row at all is left off the
 * page (an empty one read "Nothing to show." under a station nobody owns). */
static char g_det_field[24];

static void det_begin(const char *field)
{
    dv_cpy(g_out, "{\"type\":\"ui.field.set\",\"field\":\"", sizeof g_out);
    dv_cat(g_out, field, sizeof g_out);
    dv_cat(g_out, "\",\"value\":[", sizeof g_out);
    g_det_first = 1;
    g_det_rows = 0;
    g_det_any = 0;
    dv_cpy(g_det_field, field, sizeof g_det_field);
}

static void det_section(const char *title)
{
    if (!g_det_first) dv_cat(g_out, "]},", sizeof g_out);
    g_det_first = 0;
    dv_cat(g_out, "{\"title\":\"", sizeof g_out);
    dv_jesc(g_out, title, sizeof g_out);
    dv_cat(g_out, "\",\"items\":[", sizeof g_out);
    g_det_rows = 0;
}

/* A row with nothing to say is left out rather than shown as "?". */
static void det_row(const char *label, const char *value)
{
    if (!value || !value[0]) return;
    /* Rows live in a section; without one the host draws nothing (the
     * Update screen showed no progress at all). */
    if (g_det_first) det_section("");
    g_det_any = 1;
    if (g_det_rows++) dv_cat(g_out, ",", sizeof g_out);
    dv_cat(g_out, "{\"label\":\"", sizeof g_out);
    dv_jesc(g_out, label, sizeof g_out);
    dv_cat(g_out, "\",\"value\":\"", sizeof g_out);
    dv_jesc(g_out, value, sizeof g_out);
    dv_cat(g_out, "\"}", sizeof g_out);
}

static void det_end(void)
{
    if (!g_det_first) dv_cat(g_out, "]}", sizeof g_out);
    dv_cat(g_out, "]}", sizeof g_out);
    say(g_out);
    flag_hidden(g_det_field, !g_det_any);
}

static void stats_tiles(void);
static void push_tile(const char *id);
static unsigned long long store_rows_kept(const st_t *s);
static int api_can(const char *name, const char *val);
static void pos_draw(st_t *s);
static char g_tile[12];             /* the tile whose details are open */
static void item_full(const char *id, const char *title, const char *sub,
                      const char *tags, int dim, const char *icon,
                      const char *picture, int *first);
static void tag(char *tags, unsigned cap, const char *prefix, const char *v);

/* Does the comma list [words] hold [w]? */
static int has_word(const char *words, const char *w)
{
    unsigned n = dv_len(w);
    for (const char *p = words; *p; ) {
        while (*p == ',') p++;
        const char *e = p;
        while (*e && *e != ',') e++;
        if ((unsigned)(e - p) == n && dv_starts(p, w)) return 1;
        p = e;
    }
    return 0;
}

/* What it serves: what the core heard it announce, else its policy answer. */
static void serve_of(const st_t *s, int have, char *out, unsigned cap)
{
    out[0] = 0;
    if (have) dv_json_list(g_host, "serve", out, cap);
    if (!out[0]) dv_cpy(out, s->pol_serve, cap);
}

/* Who it reaches: the stations it says it hears (15.5 `hears:`), each a
 * row that opens that station here. The list on the air is cut to fit a
 * packet; `peers:` is the true count, so the title says it. */
static char g_peer[1536];
static void push_reaches(const st_t *s, int have)
{
    char list[400] = "", peers[8] = "";
    if (have) {
        dv_json_list(g_host, "hears", list, sizeof list);
        dv_json(g_host, "peers", peers, sizeof peers);
    }
    if (!peers[0]) dv_cpy(peers, s->peers, sizeof peers);
    dv_cpy(g_out, "{\"type\":\"ui.people.set\",\"field\":\"reaches\",\"sections\":[", sizeof g_out);
    if (list[0]) {
        char t[64] = "Reaches";
        if (peers[0]) {
            dv_cat(t, " ", sizeof t);
            dv_cat(t, peers, sizeof t);
            dv_cat(t, dv_eq(peers, "1") ? " station" : " stations", sizeof t);
        }
        dv_cat(g_out, "{\"title\":\"", sizeof g_out);
        dv_jesc(g_out, t, sizeof g_out);
        dv_cat(g_out, "\",\"items\":[", sizeof g_out);
        int first = 1, shown = 0;
        for (const char *p = list; *p && shown < 24; ) {
            char call[16];
            unsigned k = 0;
            while (*p == ',' || *p == ' ') p++;
            while (*p && *p != ',') { if (k < sizeof call - 1) call[k++] = *p; p++; }
            call[k] = 0;
            if (!k) continue;
            shown++;
            int j = find(call);
            const st_t *o = j >= 0 ? &g_st[j] : 0;
            /* How THIS device reaches it, when it does: a fact about here. */
            char sub[64] = "", b[12] = "", tags[96] = "";
            int n = hal_xprs_station(call, dv_len(call), g_peer, sizeof g_peer - 1);
            if (n > 0) {
                g_peer[n] = 0;
                dv_json(g_peer, "bearer", b, sizeof b);
                for (char *q = b; *q; q++) if (*q >= 'A' && *q <= 'Z') *q = (char)(*q + 32);
                dv_cpy(sub, "you hear it too, ", sizeof sub);
                dv_cat(sub, bearer_name(b), sizeof sub);
            } else dv_cpy(sub, "only through it", sizeof sub);
            if (o && o->mine) tag(tags, sizeof tags, "", "yours");
            if (o && o->nick[0]) tag(tags, sizeof tags, "", call);
            item_full(call, o && o->nick[0] ? o->nick : call, sub, tags, n <= 0,
                      b[0] ? bearer_icon(b) : "router", "", &first);
        }
        dv_cat(g_out, "]}", sizeof g_out);
    }
    dv_cat(g_out, "]}", sizeof g_out);
    say(g_out);
    /* Nothing to list is nothing on the page: the Reaches card says the
     * count, and an empty block saying so took half a phone screen. */
    flag_hidden("reaches", !list[0]);
}

/* Where it is, on the small still map, when it said so (decimal lat,lon). */
static void push_place(const st_t *s, int have)
{
    char pos[48] = "", m[200];
    if (have) dv_json(g_host, "pos", pos, sizeof pos);
    int digits = 0, commas = 0, bad = 0;
    for (const char *p = pos; *p; p++) {
        if (*p == ',') commas++;
        else if ((*p >= '0' && *p <= '9') || *p == '.' || *p == '-') digits++;
        else bad = 1;
    }
    dv_cpy(m, "{\"type\":\"ui.field.set\",\"field\":\"st_place\",\"value\":", sizeof m);
    if (bad || !digits || commas != 1 || pos[0] == ',' || pos[dv_len(pos) - 1] == ',') {
        dv_cat(m, "\"\"}", sizeof m);
    } else {
        char *c = pos;
        while (*c != ',') c++;
        *c = 0;
        dv_cat(m, "{\"lat\":", sizeof m); dv_cat(m, pos, sizeof m);
        dv_cat(m, ",\"lon\":", sizeof m); dv_cat(m, c + 1, sizeof m);
        dv_cat(m, ",\"label\":\"", sizeof m);
        dv_jesc(m, s->nick[0] ? s->nick : s->call, sizeof m);
        dv_cat(m, "\"}}", sizeof m);
    }
    say(m);
}

static char g_fwup[3072];          /* the last hal_fwup_state answer */
/* The station whose update ended, until it says it runs the new version:
 * when it announces itself after its restart (t:identity), it is asked for
 * its stats, so the page shows the update over without a press. */
static char g_fw_wait[16];

/* Once the station announces the version it was sent, the update is over
 * for its owner: "Now" says so instead of "its next announcement says what
 * it runs". Call right after host_facts. */
static void fw_settled(st_t *s, int have)
{
    char target[12] = "", sub[1024] = "", phase[16] = "", ver[24] = "", fw[24] = "";
    if (!g_fwup[0] || !dv_json(g_fwup, "target", target, sizeof target) || !dv_eq(target, s->call)) return;
    if (dv_json_obj(g_fwup, "send", sub, sizeof sub) <= 0 &&
        dv_json_obj(g_fwup, "carry", sub, sizeof sub) <= 0) return;
    dv_json(sub, "phase", phase, sizeof phase);
    dv_json(sub, "version", ver, sizeof ver);
    if (!dv_eq(phase, "done") || !ver[0]) return;
    fw_of(s, have, fw, sizeof fw);
    if (!dv_eq(fw, ver)) return;
    char line[96] = "Updated: it runs ";
    dv_cat(line, ver, sizeof line);
    dv_cat(line, " now.", sizeof line);
    if (dv_eq(g_fw_wait, s->call)) g_fw_wait[0] = 0;
    if (dv_eq(s->now, line)) return;
    dv_cpy(s->now, line, sizeof s->now);
    log_line(s->call, line);
}

/* The Station screen, top to bottom: one line of what is happening, its
 * figures as tiles (the owner's diagnostics among them), who it reaches,
 * where it is, what it does for other people, then the owner's buttons and
 * how it is set up. Opening it asked for everything (devices_tap), so there
 * is nothing to press to read it. */
static unsigned long pos_metres(const char *acc);
static int link_local(const char *a);
static int has_char(const char *s, char c);
static const char *range_words(unsigned long m);
static int api_can(const char *name, const char *val);

/* What an owner can change, as one list under the figures: each row says
 * how it is set now and opens its page. It was a row of eight buttons with
 * no values, and the values sat in a separate block further down. */
static void set_row(const char *id, const char *title, const char *sub, const char *icon, int *first)
{
    item_full(id, title, sub, "", 0, icon, "", first);
}

/* Its WiFi in a line: the network and its address from its own answer
 * (znet) when the page has it, else what its setup said. */
static void wifi_words(const st_t *s, int have, char *out, unsigned cap)
{
    int on_lan = 0;
    char lanes[64] = "";
    if (have) dv_json_list(g_host, "bearers", lanes, sizeof lanes);
    for (const char *p = lanes; *p; p++) if (dv_starts(p, "lan")) on_lan = 1;
    out[0] = 0;
    if (dv_eq(s->wifi, "joining")) dv_cpy(out, "joining...", cap);
    else if (dv_eq(s->wifi, "failed")) dv_cpy(out, "could not join", cap);
    else if (dv_eq(s->wifi, "off")) dv_cpy(out, "off", cap);
    else if (s->wifi[0] || on_lan) dv_cpy(out, "connected", cap);
    else dv_cpy(out, "not on a WiFi network", cap);
    {
        /* Which network and at what address, from its own answer
         * (znet), when the page has it: "connected" alone said
         * nothing an owner could use. */
        char n[12], zv[160], wname[48] = "", ip4[48] = "";
        const char *q = dv_eq(g_zfor, s->call) ? g_znet : "";
        while (dv_zd_next(&q, n, sizeof n, zv, sizeof zv)) {
            if (dv_eq(n, "wifi") && !wname[0]) dv_zd_part(zv, 0, wname, sizeof wname);
            else if (dv_eq(n, "ip") && !ip4[0]) {
                char a[48];
                dv_zd_part(zv, 2, a, sizeof a);
                if (a[0] && !has_char(a, ':') && !link_local(a)) dv_cpy(ip4, a, sizeof ip4);
            }
        }
        if (wname[0]) { dv_cpy(out, wname, cap); }
        if (ip4[0]) { dv_cat(out, ", ", cap); dv_cat(out, ip4, cap); }
        else if (s->ip[0]) { dv_cat(out, ", ", cap); dv_cat(out, s->ip, cap); }
    }
}

/* Its administrators by callsign, "X1WATT, X1EPZ2". */
static void admins_row(const st_t *s, int *first)
{
    char v[96] = "";
    const char *o = s->pol_owner[0] && !dv_eq(s->pol_owner, "none") ? s->pol_owner : "";
    for (; *o; o++) {
        if (*o == ',') dv_cat(v, ", ", sizeof v);
        else { char c[2] = { *o, 0 }; dv_cat(v, c, sizeof v); }
    }
    set_row("open_admins", "Administrators", v[0] ? v : "you", "people", first);
}

static void push_settings(st_t *s, int have, int soft, int nrf)
{
    dv_cpy(g_out, "{\"type\":\"ui.people.set\",\"field\":\"st_settings\",\"sections\":[", sizeof g_out);
    int rows = 0;
    if (s->mine && !nrf) {
        dv_cat(g_out, "{\"title\":\"Settings\",\"items\":[", sizeof g_out);
        int first = 1;
        char v[160];
        if (!soft) {
            wifi_words(s, have, v, sizeof v);
            set_row("open_wifi", "WiFi", v, "wifi", &first); rows++;

            v[0] = 0;
            dv_cat(v, s->nick[0] ? s->nick : "no name", sizeof v);
            if (s->zone[0]) { dv_cat(v, " · ", sizeof v); dv_cat(v, s->zone, sizeof v); }
            if (s->ap[0]) { dv_cat(v, " · hotspot ", sizeof v); dv_cat(v, s->ap, sizeof v); }
            if (s->lora[0]) {
                dv_cat(v, " · LoRa ", sizeof v);
                dv_cat(v, dv_eq(s->lora, "meshtastic") ? "XPRS+Meshtastic" : dv_eq(s->lora, "meshcore") ? "XPRS+MeshCore" : "XPRS", sizeof v);
                if (s->freq[0]) { dv_cat(v, " ", sizeof v); dv_cat(v, s->freq, sizeof v); }
            }
            set_row("open_name", "Name, time zone and LoRa", v, "settings", &first); rows++;
            admins_row(s, &first); rows++;

            if (api_can("cmd", "zbearers")) { set_row("open_radios", "Radios", "which of its radios it keeps on", "cell_tower", &first); rows++; }

            v[0] = 0;
            if (!s->pol_pos[0]) dv_cpy(v, "not known", sizeof v);
            else if (dv_eq(s->pol_pos, "-")) dv_cpy(v, "does not say where it is", sizeof v);
            else { dv_cpy(v, "says where it is, ", sizeof v); dv_cat(v, range_words(pos_metres(s->pol_acc)), sizeof v); }
            set_row("open_position", "Position", v, "place", &first); rows++;

            set_row("open_power", "Power and internet", "what keeps it going, as it announces it", "bolt", &first); rows++;

            v[0] = 0;
            dv_cpy(v, "transmits as ", sizeof v); dv_cat(v, s->call, sizeof v);
            set_row("open_identity", "Callsign and key", v, "key", &first); rows++;
        }
        if (soft) { admins_row(s, &first); rows++; }
        set_row("open_checkin", "Check-in", "whether people can check in here", "how_to_reg", &first); rows++;
        dv_cat(g_out, "]}", sizeof g_out);
    }
    dv_cat(g_out, "]}", sizeof g_out);
    say(g_out);
    flag_hidden("st_settings", !rows);
}

static void push_hub(void)
{
    if (g_sel < 0 || g_sel >= g_nst) return;
    st_t *s = &g_st[g_sel];
    int have = host_facts(s);
    char v[96], w[64], serve[48];
    fw_settled(s, have);
    int self = is_this_device(s);
    int soft = self || s->soft;
    /* An nRF52 station takes its owner's update and diagnostics asks and
     * nothing else: no WiFi, no settings, no key or owners over the air
     * (those are set with the cable). */
    int nrf = !soft && st_nrf(s);

    if (!s->now[0] && s->unowned && !s->mine)
        dv_cpy(s->now, "Waiting for an owner. Claim it to set it up.", sizeof s->now);
    one_line("now", "Now", s->now);
    flag_hidden("now", !s->now[0]);

    stats_tiles();
    have = host_facts(s);               /* stats_tiles read it; read again */
    push_reaches(s, have);
    push_place(s, have);

    /* What it does for other people (11.9, 13.0.2), as one short block. */
    serve_of(s, have, serve, sizeof serve);
    int arch = has_word(serve, "archive");
    int closed = dv_eq(s->pol_room, "no");
    det_begin("st_policy");
    det_section("For other people");
    det_row("Keeps their messages", serve[0] ? (arch ? "yes, it keeps an archive" : "no") : "");
    if (arch) det_row("New people", closed ? "not taken: full or closed" : "taken");
    if (has_word(serve, "relay")) det_row("Relays", "yes");
    det_row("May send through it",
            dv_eq(s->pol_use, "all") ? "anybody" : dv_eq(s->pol_use, "owners") ? "its owners"
          : dv_eq(s->pol_use, "listed") ? "its owners and listed people"
          : dv_eq(s->pol_use, "none") ? "nobody" : "");
    /* Whose it is, by callsign: "Somebody else" named nobody. */
    det_row("Owner", s->mine ? "You" : s->unowned ? "Nobody yet"
                   : s->theirs ? (s->pol_owner[0] && !dv_eq(s->pol_owner, "none") ? s->pol_owner : "somebody else") : "");
    if (s->mine && s->pol_owner[0] && !dv_eq(s->pol_owner, "none"))
        det_row("Administrators", s->pol_owner);
    det_end();

    /* How it is set up: its owner's business. */
    push_settings(s, have, soft, nrf);
    det_begin("info");
    if (s->mine && installed_words(s->call, v, sizeof v)) {
        det_section("Setup");
        det_row("Installed", v);
    }
    det_end();

    fw_of(s, have, w, sizeof w);
    /* Not a second Claim while the first is out: it only queued another. */
    flag_hidden("claim", !(s->unowned && !s->mine) || (s->pend_id[0] && !s->pend_final && dv_eq(s->pend_what, "claim")));
    /* A board that has not said what it runs (an nRF52 station on a pole
     * says little) is offered the roads too: the page shows what applies. */
    flag_hidden("update", !(s->mine && (behind(w) || !w[0])) || soft);
    if (s->mine && behind(w)) {
        char l[40] = "Update to ";
        dv_cat(l, g_latest, sizeof l);
        field_set("update__label", l);
    } else if (s->mine && !w[0]) {
        field_set("update__label", "Update firmware");
    }
    /* Taking new people is an archiver's switch (13.0.2): shown when it is
     * one, and the button names the change it makes. */
    flag_hidden("room_stop", !s->mine || !arch || closed);
    flag_hidden("room_take", !s->mine || !arch || !closed);
    /* Their pages open from the Settings list (push_settings). */
    flag_hidden("open_checkin", 1);
    flag_hidden("open_wifi", 1);
    flag_hidden("open_name", 1);
    flag_hidden("open_admins", 1);
    flag_hidden("open_identity", 1);
    flag_hidden("open_position", 1);
    flag_hidden("open_radios", 1);
    flag_hidden("open_power", 1);
    flag_hidden("open_answers", 1);
    flag_hidden("crash", !s->mine || !s->crash[0]);
    flag_hidden("forget", self);
    /* A tile opened over this page follows the same answers. */
    if (dv_eq(g_screen, "Detail")) push_tile(g_tile);
}

static void item_full(const char *id, const char *title, const char *sub,
                      const char *tags, int dim, const char *icon,
                      const char *picture, int *first)
{
    if (!*first) dv_cat(g_out, ",", sizeof g_out);
    *first = 0;
    dv_cat(g_out, "{\"id\":\"", sizeof g_out);
    dv_jesc(g_out, id, sizeof g_out);
    dv_cat(g_out, "\",\"title\":\"", sizeof g_out);
    dv_jesc(g_out, title, sizeof g_out);
    dv_cat(g_out, "\",\"subtitle\":\"", sizeof g_out);
    dv_jesc(g_out, sub, sizeof g_out);
    dv_cat(g_out, "\",\"tags\":[", sizeof g_out);
    dv_cat(g_out, tags, sizeof g_out);
    dv_cat(g_out, "]", sizeof g_out);
    if (icon && icon[0]) { dv_cat(g_out, ",\"icon\":\"", sizeof g_out); dv_jesc(g_out, icon, sizeof g_out); dv_cat(g_out, "\"", sizeof g_out); }
    if (picture && picture[0]) { dv_cat(g_out, ",\"picture\":\"", sizeof g_out); dv_jesc(g_out, picture, sizeof g_out); dv_cat(g_out, "\"", sizeof g_out); }
    if (dim) dv_cat(g_out, ",\"dim\":true", sizeof g_out);
    dv_cat(g_out, "}", sizeof g_out);
}


static void tag(char *tags, unsigned cap, const char *prefix, const char *v)
{
    if (!v || !v[0]) return;
    if (tags[0]) dv_cat(tags, ",", cap);
    dv_cat(tags, "\"", cap);
    dv_jesc(tags, prefix, cap);
    dv_jesc(tags, v, cap);
    dv_cat(tags, "\"", cap);
}

/* The boards on the cable, and how to plug one in, drawn by the flashing
 * half below. */
static void list_cable(int *any);
static void list_cable_help(int *any);
static int on_cable(const char *call);

/* The one list: boards on the cable first, then the stations heard on
 * WiFi, Bluetooth or LoRa, then (with no cable in) how to add a board. */
static void push_list(void) { dv_list_dirty(); }

int st_screen(void) { return g_screen[0] != 0; }

/* Our share of the one list (devices.h): part 0 is the boards on the cable
 * and the stations that are ours or could be, part 1 other people's, part 2
 * how to add a board when nothing is on the cable. */
static void health_words(const char *zh, char *out, unsigned cap);
static void thousands(unsigned long long n, char *out, unsigned cap);

const char *st_sections(int part)
{
    g_out[0] = 0;
    int any = 0;
    if (part == 2) { list_cable_help(&any); return g_out; }
    if (part == 0) list_cable(&any);
    static const char *const titles[3] = {
        "{\"title\":\"Waiting for an owner\",\"items\":[",
        "{\"title\":\"Your stations\",\"items\":[",
        "{\"title\":\"Other stations nearby\",\"items\":["
    };
    for (int pass = part == 0 ? 0 : 2; pass < (part == 0 ? 2 : 3); pass++) {
        int first = 1;
        for (int i = 0; i < g_nst; i++) {
            st_t *s = &g_st[i];
            int in = pass == 0 ? (s->unowned && !s->mine)
                   : pass == 1 ? s->mine
                   : (s->theirs && !s->mine && !s->unowned);
            if (!in) continue;
            /* A station that asked for an owner an hour ago and has not been
             * heard since is not waiting here any more: it was claimed, or it
             * left. It is kept (it comes back if it asks again), not shown. */
            if (pass == 0 && !host_facts(s) &&
                (!s->heard_ms || hal_time_ms() - s->heard_ms > 3600000ULL)) continue;
            if (first) {
                if (any) dv_cat(g_out, ",", sizeof g_out);
                dv_cat(g_out, titles[pass], sizeof g_out);
                any = 1;
            }
            int have = host_facts(s);
            unsigned long long agoms = have ? host_num("agoMs") : 0;
            char sub[200] = "", b[12], fw[24], v[24];
            /* The figures that tell one station from the next, on the row:
             * how it is heard from here, what it holds, how many it
             * reaches. Opening it is for the rest. */
            if (s->nick[0]) { dv_cat(sub, s->call, sizeof sub); dv_cat(sub, " · ", sizeof sub); }
            if (is_this_device(s)) {
                dv_cat(sub, "This device", sizeof sub);
            } else {
                char r[120], bb[12];
                int rssi = 0;
                signal_parts(s, have, r, sizeof r, &rssi);
                bearer_of(s, have, bb, sizeof bb);
                dv_cpy(r, bearer_name(bb), sizeof r);
                /* A copy another station passed on: every station on the
                 * road and the network each leg used, as the core knows
                 * it (route); else the relay and how its copy reached us. */
                char via[16];
                if (have && agoms <= 600000ULL && only_relayed(s, via, sizeof via)) {
                    if (!route_words(r, sizeof r)) {
                        dv_cpy(r, "through ", sizeof r);
                        dv_cat(r, via, sizeof r);
                        if (bb[0]) { dv_cat(r, " over ", sizeof r); dv_cat(r, bearer_name(bb), sizeof r); }
                    }
                    rssi = 0;
                }
                if (!r[0] || !have) dv_cpy(r, "not heard lately", sizeof r);
                else if (agoms > 600000ULL) { dv_cpy(r, "heard ", sizeof r); ago_words(agoms, r + 6, sizeof r - 6); }
                else if (rssi) { dv_cat(r, " -", sizeof r); dv_cat_u(r, (unsigned)(rssi < 0 ? -rssi : rssi), sizeof r); }
                dv_cat(sub, r, sizeof sub);
            }
            v[0] = 0; if (have) dv_json(g_host, "count", v, sizeof v);
            if (!v[0]) dv_cpy(v, s->count, sizeof v);
            if (v[0]) {
                unsigned long long cnt = 0;
                for (const char *q = v; *q >= '0' && *q <= '9'; q++) cnt = cnt * 10 + (unsigned)(*q - '0');
                char big[24];
                thousands(cnt, big, sizeof big);
                dv_cat(sub, " · ", sizeof sub); dv_cat(sub, big, sizeof sub); dv_cat(sub, " messages", sizeof sub);
            }
            v[0] = 0; if (have) dv_json(g_host, "mail", v, sizeof v);
            if (!v[0]) dv_cpy(v, s->mail, sizeof v);
            if (v[0] && !dv_eq(v, "0")) { dv_cat(sub, " · ", sizeof sub); dv_cat(sub, v, sizeof sub); dv_cat(sub, " mail", sizeof sub); }
            v[0] = 0; if (have) dv_json(g_host, "peers", v, sizeof v);
            if (!v[0]) dv_cpy(v, s->peers, sizeof v);
            if (v[0]) { dv_cat(sub, " · reaches ", sizeof sub); dv_cat(sub, v, sizeof sub); }
            if (pass == 0) dv_cat(sub, " · tap to claim it", sizeof sub);
            bearer_of(s, have, b, sizeof b);
            {
                char via[16];
                if (have && only_relayed(s, via, sizeof via)) dv_cpy(b, "relay", sizeof b);
            }
            fw_of(s, have, fw, sizeof fw);
            char tags[160] = "", serve[48];
            serve_of(s, have, serve, sizeof serve);
            if (on_cable(s->call)) tag(tags, sizeof tags, "", "on the cable");
            if (pass == 1 && behind(fw)) tag(tags, sizeof tags, "", "update available");
            if (pass == 1 && s->health[0]) {
                /* Its last answer said a part is down: worth seeing in the list. */
                char hw[24];
                health_words(s->health, hw, sizeof hw);
                if (!dv_eq(hw, "all up")) tag(tags, sizeof tags, "", hw);
            }
            if (pass == 1 && s->crash[0]) tag(tags, sizeof tags, "", "crashed");
            if (has_word(serve, "archive")) tag(tags, sizeof tags, "", dv_eq(s->pol_room, "no") ? "archive, full" : "archive");
            tag(tags, sizeof tags, "XPRS ", fw);
            /* What machine it is, in the title, and the board's picture
             * from the catalogue the Firmware screen shows: a callsign
             * alone says nothing to somebody seeing it the first time. */
            char mach[24], title[96];
            machine_of(s, have, mach, sizeof mach);
            dv_cpy(title, s->nick[0] ? s->nick : s->call, sizeof title);
            if (mach[0]) {
                char mw[48];
                machine_words(mach, mw, sizeof mw);
                dv_cat(title, " (", sizeof title);
                dv_cat(title, mw, sizeof title);
                dv_cat(title, ")", sizeof title);
            }
            const char *pic = machine_picture(mach);
            const char *ic = mach[0] && machine_icon(mach)[0] ? machine_icon(mach) : bearer_icon(b);
            item_full(s->call, title, sub, tags,
                      !is_this_device(s) && (!have || agoms > 600000ULL), ic, pic, &first);
        }
        if (!first) dv_cat(g_out, "]}", sizeof g_out);
    }
    return g_out;
}

/* The health word of zh:<up>/<required>: every required part up, or not. */
static void health_words(const char *zh, char *out, unsigned cap)
{
    unsigned long long up = 0, req = 0;
    const char *p = zh;
    for (; *p && *p != '/'; p++) {
        int d = (*p >= '0' && *p <= '9') ? *p - '0' : (*p >= 'a' && *p <= 'f') ? *p - 'a' + 10 : -1;
        if (d < 0) { dv_cpy(out, zh, cap); return; }
        up = up * 16 + (unsigned)d;
    }
    if (*p != '/') { dv_cpy(out, zh, cap); return; }
    for (p++; *p; p++) {
        int d = (*p >= '0' && *p <= '9') ? *p - '0' : (*p >= 'a' && *p <= 'f') ? *p - 'a' + 10 : -1;
        if (d < 0) break;
        req = req * 16 + (unsigned)d;
    }
    unsigned long long missing = req & ~up;
    int n = 0;
    for (; missing; missing >>= 1) n += (int)(missing & 1);
    if (n == 0) dv_cpy(out, "all up", cap);
    else { dv_cpy(out, "", cap); dv_cat_u(out, (unsigned)n, cap); dv_cat(out, n == 1 ? " part down" : " parts down", cap); }
}

/* Split "a/b/c" into up to four pieces. */
static int slashes(const char *v, char out[4][16])
{
    int n = 0, o = 0;
    out[0][0] = 0;
    for (const char *p = v; *p && n < 4; p++) {
        if (*p == '/') { out[n][o] = 0; n++; o = 0; if (n < 4) out[n][0] = 0; continue; }
        if (o < 15) out[n][o++] = *p;
    }
    if (n < 4) { out[n][o] = 0; n++; }
    return n;
}

/* One score card (the Bots wapp's look): its glyph in a tinted badge, the
 * card washed with its colour, the figure, and one line that says what the
 * figure means. Every card opens what is behind it (push_tile). */
/* A sparkline for the next card (a JSON array), then forgotten. */
static const char *g_spark;

static void card(const char *id, const char *label, const char *value, const char *unit,
                 const char *hint, const char *icon, const char *color, int alert)
{
    /* No figure and nothing being asked: no card. A "?" tile told nobody
     * anything and pushed the real ones down (2026-12-10). */
    if ((!value || !value[0]) && g_empty[0] == '?') { g_spark = 0; return; }
    unsigned n = dv_len(g_out);
    if (g_out[n - 1] != '[') dv_cat(g_out, ",", sizeof g_out);
    dv_cat(g_out, "{\"id\":\"", sizeof g_out);
    dv_jesc(g_out, id, sizeof g_out);
    dv_cat(g_out, "\",\"label\":\"", sizeof g_out);
    dv_jesc(g_out, label, sizeof g_out);
    dv_cat(g_out, "\",\"value\":\"", sizeof g_out);
    dv_jesc(g_out, value && value[0] ? value : g_empty, sizeof g_out);
    dv_cat(g_out, "\"", sizeof g_out);
    if (unit && unit[0]) { dv_cat(g_out, ",\"unit\":\"", sizeof g_out); dv_jesc(g_out, unit, sizeof g_out); dv_cat(g_out, "\"", sizeof g_out); }
    if (hint && hint[0]) { dv_cat(g_out, ",\"hint\":\"", sizeof g_out); dv_jesc(g_out, hint, sizeof g_out); dv_cat(g_out, "\"", sizeof g_out); }
    dv_cat(g_out, ",\"icon\":\"", sizeof g_out); dv_cat(g_out, icon, sizeof g_out);
    dv_cat(g_out, "\",\"color\":\"", sizeof g_out); dv_cat(g_out, color, sizeof g_out);
    dv_cat(g_out, "\"", sizeof g_out);
    if (alert) dv_cat(g_out, ",\"alert\":true", sizeof g_out);
    if (g_spark && g_spark[0]) { dv_cat(g_out, ",\"spark\":", sizeof g_out); dv_cat(g_out, g_spark, sizeof g_out); }
    g_spark = 0;
    dv_cat(g_out, ",\"tap\":true}", sizeof g_out);
}

/* A figure's last two days, one value an hour, kept in this wapp's own
 * storage (KV "sth.<call>": "<minute of the last sample>|v,v,v"), so a
 * station's page shows how it went and not only how it is. [out] gets the
 * JSON array, empty with fewer than two values. */
#define HIST_MAX 48
static void hist_note(const char *call, unsigned long long v, char *out, unsigned cap)
{
    char k[24] = "sth.", h[HIST_MAX * 12 + 24];
    dv_cat(k, call, sizeof k);
    uint32_t n = hal_kv_get(k, dv_len(k), h, sizeof h - 1);
    h[n] = 0;
    unsigned long long now = hal_time_ms() / 60000ULL, last = 0;
    unsigned long long vals[HIST_MAX + 1];
    int nv = 0;
    const char *p = h;
    while (*p >= '0' && *p <= '9') last = last * 10 + (unsigned)(*p++ - '0');
    if (*p == '|') {
        p++;
        while (*p && nv < HIST_MAX) {
            unsigned long long x = 0;
            while (*p >= '0' && *p <= '9') x = x * 10 + (unsigned)(*p++ - '0');
            vals[nv++] = x;
            if (*p == ',') p++; else break;
        }
    }
    if (nv && last && now - last < 60) vals[nv - 1] = v;     /* this hour's */
    else {
        if (nv == HIST_MAX) { for (int i = 1; i < nv; i++) vals[i - 1] = vals[i]; nv--; }
        vals[nv++] = v;
        last = now;
    }
    h[0] = 0;
    char t[24] = "";
    dv_cat_u(t, (unsigned)(last % 4000000000ULL), sizeof t);
    dv_cpy(h, t, sizeof h);
    dv_cat(h, "|", sizeof h);
    for (int i = 0; i < nv; i++) { if (i) dv_cat(h, ",", sizeof h); t[0] = 0; dv_cat_u(t, (unsigned)vals[i], sizeof t); dv_cat(h, t, sizeof h); }
    kv_put(k, h);
    out[0] = 0;
    if (nv < 2) return;
    dv_cpy(out, "[", cap);
    for (int i = 0; i < nv; i++) { if (i) dv_cat(out, ",", cap); t[0] = 0; dv_cat_u(t, (unsigned)vals[i], sizeof t); dv_cat(out, t, cap); }
    dv_cat(out, "]", cap);
}

/* A span as a station airs it ("26h", "38day", "5m") as a person reads
 * it ("26 h", "38 days", "5 min"), in place. */
static void span_words(char *v, unsigned cap)
{
    unsigned n = 0;
    const char *p = v;
    for (; *p >= '0' && *p <= '9'; p++) n = n * 10 + (unsigned)(*p - '0');
    if (p == v || !*p) return;
    const char *u = dv_starts(p, "day") || dv_eq(p, "d") ? (n == 1 ? " day" : " days")
                  : dv_eq(p, "h") ? " h" : dv_eq(p, "m") ? " min" : dv_eq(p, "s") ? " s"
                  : dv_eq(p, "w") ? (n == 1 ? " week" : " weeks") : 0;
    if (!u) return;
    v[0] = 0;
    dv_cat_u(v, n, cap);
    dv_cat(v, u, cap);
}

static int has_comma(const char *v) { for (; *v; v++) if (*v == ',') return 1; return 0; }

/* "1234567" as "1,234,567". */
static void thousands(unsigned long long v, char *out, unsigned cap)
{
    char d[24];
    int n = 0;
    do { d[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < 20);
    out[0] = 0;
    for (int i = n - 1; i >= 0; i--) {
        char c[2] = { d[i], 0 };
        dv_cat(out, c, cap);
        if (i && i % 3 == 0) dv_cat(out, ",", cap);
    }
}

/* size: (XPRS.md 13.0.2, free space: "50GB", "832KB", "1.5MB") in bytes;
 * 0 when it does not read. */
static unsigned long long size_bytes(const char *v)
{
    unsigned long long whole = 0, frac = 0, div = 1;
    const char *p = v;
    for (; *p >= '0' && *p <= '9'; p++) whole = whole * 10 + (unsigned)(*p - '0');
    if (*p == '.') for (p++; *p >= '0' && *p <= '9'; p++) if (div < 1000) { frac = frac * 10 + (unsigned)(*p - '0'); div *= 10; }
    unsigned long long m = 1;
    char u = dv_up(*p);
    if (u == 'K') m = 1024ULL; else if (u == 'M') m = 1048576ULL;
    else if (u == 'G') m = 1073741824ULL; else if (u == 'T') m = 1099511627776ULL;
    else if (u != 'B') return 0;
    return whole * m + frac * m / div;
}

/* What a message takes on a station's disk, wire and index together: the
 * basis of "room for about N more messages", said on the card's page. */
#define MSG_BYTES 400ULL

static void stats_tiles(void)
{
    if (g_sel < 0 || g_sel >= g_nst) return;
    st_t *s = &g_st[g_sel];
    int have = host_facts(s);
    int self = is_this_device(s);
    char v[64], h[96], w[4][16];
    g_empty = s->asking ? "..." : "?";

    /* What anybody may know about it (15.5), a card per question: what it
     * keeps, how much more it can keep, whom it reaches, how it is heard,
     * how long it has been running, what it runs. */
    tiles_begin("st_station");
    {   /* Keeps: the records, and the mail among them waiting for people. */
        char c[24] = "", m[24] = "";
        if (have) { dv_json(g_host, "count", c, sizeof c); dv_json(g_host, "mail", m, sizeof m); }
        if (!c[0]) dv_cpy(c, s->count, sizeof c);
        unsigned long long own = store_rows_kept(s);
        if (own) { c[0] = 0; dv_cat_u(c, (unsigned)own, sizeof c); }
        if (!m[0]) dv_cpy(m, s->mail, sizeof m);
        h[0] = 0;
        if (m[0]) { dv_cpy(h, dv_eq(m, "0") ? "no mail waiting" : m, sizeof h); if (!dv_eq(m, "0")) dv_cat(h, dv_eq(m, "1") ? " message waiting for its person" : " messages waiting for their people", sizeof h); }
        char big[24] = "";
        static char spark[HIST_MAX * 12 + 4];
        if (c[0]) {
            unsigned long long n = 0;
            for (const char *p = c; *p >= '0' && *p <= '9'; p++) n = n * 10 + (unsigned)(*p - '0');
            thousands(n, big, sizeof big);
            hist_note(s->call, n, spark, sizeof spark);
            g_spark = spark;
        }
        card("count", "Messages kept", big, "", h, "inventory_2", "#4FC3F7", 0);
    }
    {   /* Room: how many more it can keep, from the free space it states
         * (size:). A station that keeps nobody's messages has no such card,
         * and "has room" is not a figure. */
        unsigned long long free = s->room[0] ? size_bytes(s->room) : 0;
        int closed = dv_eq(s->pol_room, "no");
        if (free) {
            char n[24];
            unsigned long long more = free / MSG_BYTES;
            if (more >= 1000000ULL) {
                /* "5.4 million": a seven-digit figure tells nobody more. */
                n[0] = 0;
                dv_cat_u(n, (unsigned)(more / 1000000ULL), sizeof n);
                dv_cat(n, ".", sizeof n);
                dv_cat_u(n, (unsigned)(more % 1000000ULL / 100000ULL), sizeof n);
                dv_cat(n, "M", sizeof n);
            } else thousands(more, n, sizeof n);
            dv_cpy(h, s->room, sizeof h);
            dv_cat(h, closed ? " free; not taking new people" : " free", sizeof h);
            card("room", "Room for more", n, "", h, "archive", "#FFB74D", closed);
        } else if (closed) {
            card("room", "Room", "full", "", "not taking new people", "archive", "#FFB74D", 1);
        }
    }
    {   /* Reaches: how many it hears, and the first of them by name. */
        char p[16] = "", list[200] = "";
        if (have) { dv_json(g_host, "peers", p, sizeof p); dv_json_list(g_host, "hears", list, sizeof list); }
        if (!p[0]) dv_cpy(p, s->peers, sizeof p);
        h[0] = 0;
        if (list[0]) {
            /* It named more than it counted (a count from an older beacon):
             * the names are the newer fact. */
            unsigned named = 1, cnt = 0;
            for (const char *q = list; *q; q++) if (*q == ',') named++;
            for (const char *q = p; *q >= '0' && *q <= '9'; q++) cnt = cnt * 10 + (unsigned)(*q - '0');
            if (named > cnt) { p[0] = 0; dv_cat_u(p, named, sizeof p); }
            unsigned commas = 0, o = 0;
            for (const char *q = list; *q && o < 40; q++) {
                if (*q == ' ') continue;
                if (*q == ',') { if (++commas == 3) break; dv_cat(h, ", ", sizeof h); o += 2; continue; }
                char c2[2] = { *q, 0 }; dv_cat(h, c2, sizeof h); o++;
            }
            unsigned total = 0; for (const char *q = p; *q >= '0' && *q <= '9'; q++) total = total * 10 + (unsigned)(*q - '0');
            if (total > 3) { dv_cat(h, " and ", sizeof h); dv_cat_u(h, total - 3, sizeof h); dv_cat(h, " more", sizeof h); }
        } else if (dv_eq(p, "0")) dv_cpy(h, "hears no station now", sizeof h);
        card("peers", "Reaches", p, dv_eq(p, "1") ? "station" : "stations", h, "hub", "#BA68C8", 0);
    }
    if (self && s->mine) {
        /* This device is heard by nobody here, so it has no "Heard over":
         * its own addresses are the network figure, and open the same page. */
        char n[12], v[96], cnt[8] = "", wifi[48] = "";
        unsigned k = 0;
        const char *q = dv_eq(g_zfor, s->call) ? g_znet : "";
        while (dv_zd_next(&q, n, sizeof n, v, sizeof v)) {
            if (dv_eq(n, "ip")) k++;
            else if (dv_eq(n, "wifi")) { dv_cpy(wifi, "on ", sizeof wifi); char t[40]; dv_zd_part(v, 0, t, sizeof t); dv_cat(wifi, t, sizeof wifi); }
        }
        if (k) dv_cat_u(cnt, k, sizeof cnt);
        card("net", "Network", cnt, k == 1 ? "address" : "addresses", wifi[0] ? wifi : "tap for its addresses", "router", "#81C784", 0);
    }
    if (!self) {   /* Heard: over what, how strong, how lately, on how many lanes. */
        char b[24], lanes[64] = "";
        int rssi = 0;
        signal_parts(s, have, b, sizeof b, &rssi);
        h[0] = 0;
        if (rssi) { dv_cpy(h, "-", sizeof h); dv_cat_u(h, (unsigned)(rssi < 0 ? -rssi : rssi), sizeof h); dv_cat(h, " dBm", sizeof h); }
        if (have) { char ago[24]; ago_words(host_num("agoMs"), ago, sizeof ago); if (h[0]) dv_cat(h, ", ", sizeof h); dv_cat(h, ago, sizeof h); }
        if (have) dv_json_list(g_host, "bearers", lanes, sizeof lanes);
        if (lanes[0] && has_comma(lanes)) { dv_cat(h, h[0] ? "; lanes: " : "lanes: ", sizeof h); dv_cat(h, lanes, sizeof h); }
        card("signal", "Heard over", b, "", h, "radar", "#81C784", 0);
    }
    {   /* Running: since the last restart, and in all. */
        char up[24] = "", life[24] = "";
        if (have) { dv_json(g_host, "uptime", up, sizeof up); dv_json(g_host, "lifetime", life, sizeof life); }
        if (!up[0]) dv_cpy(up, s->uptime, sizeof up);
        if (!life[0]) dv_cpy(life, s->life, sizeof life);
        span_words(up, sizeof up);
        span_words(life, sizeof life);
        /* What it runs goes on the same card: one figure alone on a row
         * was half a screen for "0.6.0". */
        v[0] = 0; if (have) dv_json(g_host, "fw", v, sizeof v);
        if (!v[0]) dv_cpy(v, s->fw, sizeof v);
        int old = behind(v);
        h[0] = 0;
        if (v[0]) {
            dv_cpy(h, "XPRS ", sizeof h); dv_cat(h, v, sizeof h);
            if (old) { dv_cat(h, ", ", sizeof h); dv_cat(h, g_latest, sizeof h); dv_cat(h, " is out", sizeof h); }
            else if (g_latest[0]) dv_cat(h, ", the newest", sizeof h);
        }
        if (life[0]) { dv_cat(h, h[0] ? "; " : "", sizeof h); dv_cat(h, life, sizeof h); dv_cat(h, " in all", sizeof h); }
        if (s->reset[0] && !dv_eq(s->reset, "unknown")) { dv_cat(h, h[0] ? "; last restart: " : "last restart: ", sizeof h); dv_cat(h, s->reset, sizeof h); }
        card(old ? "fw" : "up", "Up for", up, "", h, "schedule", "#4DB6AC", old || dv_eq(s->reset, "panic"));
    }
    v[0] = 0; if (have) dv_json(g_host, "sig", v, sizeof v);
    if (dv_eq(v, "forged")) card("sig", "Signatures", "forged", "", "somebody is using its callsign", "error", "#EF5350", 1);
    if (s->lora[0])
        card("lora", "LoRa", dv_eq(s->lora, "meshtastic") ? "+Meshtastic" : dv_eq(s->lora, "meshcore") ? "+MeshCore" : "XPRS",
             "", s->freq[0] ? s->freq : "which network shares its channel", "cell_tower", "#7986CB", 0);
    tiles_end();

    /* The firmware's own words (cmd:zdiag, its owner only), as two cards:
     * is every part of it up and how much memory is left; and, only when
     * it carries any, its ESP-NOW traffic. Nothing for anybody else, nor
     * for a phone or a server. */
    tiles_begin("st_diag");
    int board = s->heap[0] || s->reset[0] || s->health[0] || s->radio[0] || s->crash[0];
    if (!s->mine || (!board && (s->soft || self))) {
        tiles_end();
        g_empty = "?";
        return;
    }
    {
        char hw[24] = "";
        if (s->health[0]) health_words(s->health, hw, sizeof hw);
        h[0] = 0;
        if (s->heap[0]) {
            int n = slashes(s->heap, w);
            dv_cpy(h, w[0], sizeof h); dv_cat(h, " KB memory free", sizeof h);
            if (n >= 3) { dv_cat(h, ", lowest ", sizeof h); dv_cat(h, w[2], sizeof h); dv_cat(h, " KB", sizeof h); }
        }
        card("health", "Health", hw, "", h, "monitor_heart", "#E57373", s->health[0] && !dv_eq(hw, "all up"));
    }
    if (s->radio[0]) {
        /* "rx/tx/cancel/drop done/issued/fail": shown only when it moved. */
        char zn[24] = "";
        unsigned i = 0, o = 0;
        for (; s->radio[i] && s->radio[i] != ' ' && o < sizeof zn - 1; i++) zn[o++] = s->radio[i];
        zn[o] = 0;
        int n = slashes(zn, w);
        if (n >= 4 && !(dv_eq(w[0], "0") && dv_eq(w[1], "0"))) {
            dv_cpy(h, "sent ", sizeof h); dv_cat(h, w[1], sizeof h);
            dv_cat(h, ", dropped ", sizeof h); dv_cat(h, w[3], sizeof h);
            card("radio", "ESP-NOW heard", w[0], "", h, "cell_tower", "#FFD54F", !dv_eq(w[3], "0"));
        }
    }
    if (s->crash[0]) card("crash", "Crashed in", s->crash, "", "tap for the crash report", "bug_report", "#EF5350", 1);
    tiles_end();
    g_empty = "?";
}

/* ── A tile, opened: what is behind its number ───────────────────────── */

static void row_num(const char *label, const char *key, const char *mine)
{
    char v[48] = "";
    dv_json(g_host, key, v, sizeof v);
    if (!v[0]) dv_cpy(v, mine, sizeof v);
    /* "10m" as "10 min", as on its card. */
    if (dv_eq(key, "uptime") || dv_eq(key, "lifetime")) span_words(v, sizeof v);
    det_row(label, v);
}

/* ── The owner's station API (firmware docs/station-api.md) ──────────────
 * What an owner asks a station beyond XPRS.md: cmd:znet (its addresses),
 * cmd:zstore (its disk, its limit, clearing other people's messages),
 * cmd:zrestart, cmd:zcaps (which of these it answers). Every kind of station
 * answers them the same way, a board, a phone or a server. An answer is
 * `zd:` items over one or more results (206 pages, the last 200), so they
 * are collected by the ask's id until the 200. One ask is out at a time,
 * with one more waiting behind it (the caps, then what the page needs).
 * Asked only while a page that shows the answer is open: over LoRa each
 * page of an answer is airtime. Kept for the selected station only. */
static void listen(void);
static void stamp_for(st_t *s, char *ts, unsigned cap);
static char g_api_id[8], g_api_call[16], g_api_what[8];
static char g_api_next[16], g_api_next_zd[96], g_api_next_what[8];
static char g_api_acc[1400];
static unsigned long long g_api_ms;
static char g_zstore[700], g_zcaps[240];  /* about g_zfor, with g_znet */
static char g_zbear[160];            /* cmd:zbearers: which radios are on */
static int g_rad_409;                /* it refused to cut the bearer we use */
static char g_rad_pend[96];          /* the zd: asked, to repeat with force=1 */
static void rad_draw(void);
static unsigned long long g_znet_ms, g_zstore_ms;
static int g_zcaps_asked, g_zbusy;
static unsigned long long g_zfail_ms;  /* the last ask nobody answered */
static char g_zmsg[140];             /* what it last refused or failed, said */
static char g_addr[12][64];          /* the addresses listed, by row id a<n> */
static char g_addr_url[12][96];

static void api_for(const st_t *s)
{
    if (dv_eq(g_zfor, s->call)) return;
    dv_cpy(g_zfor, s->call, sizeof g_zfor);
    /* Another station's page: what was asked of the last one no longer
     * matters, and waiting for it held this one's asks back for minutes. */
    g_api_id[0] = g_api_next[0] = 0;
    g_znet[0] = g_zstore[0] = g_zcaps[0] = g_zmsg[0] = g_zbear[0] = 0;
    g_rad_409 = 0;
    g_znet_ms = g_zstore_ms = g_zfail_ms = 0;
    g_zcaps_asked = g_zbusy = 0;
}

/* [cmd] is the command word ("zcaps", "zstore"); [zd] its zd: when it has
 * one ("clear=others"). */
static void api_send(st_t *s, const char *cmd, const char *zd, const char *what)
{
    api_for(s);
    if (g_api_id[0]) {
        /* One out at a time; the newest wish waits behind it. */
        dv_cpy(g_api_next, cmd, sizeof g_api_next);
        dv_cpy(g_api_next_zd, zd ? zd : "", sizeof g_api_next_zd);
        dv_cpy(g_api_next_what, what, sizeof g_api_next_what);
        return;
    }
    if (!g_me[0]) who_am_i();
    char ts[24], w[DV_PKT_MAX];
    stamp_for(s, ts, sizeof ts);
    const char *kv[] = { "zd", zd ? zd : "", 0 };
    if (dv_cmd(w, sizeof w, g_me, s->call, ts, cmd, kv) < 0) return;
    if (hal_xprs_send(w, dv_len(w), g_api_id, sizeof g_api_id) != 0) {
        g_api_id[0] = 0;
        dv_cpy(g_zmsg, "This phone could not send the question.", sizeof g_zmsg);
        return;
    }
    dv_cpy(g_api_call, s->call, sizeof g_api_call);
    dv_cpy(g_api_what, what, sizeof g_api_what);
    g_api_acc[0] = 0;
    g_api_ms = hal_time_ms();
    g_zmsg[0] = 0;
    g_zbusy = 0;
    listen();
}

/* What it answers, from its zcaps (an empty list: not asked, or an old
 * station that never answered, and then every button is offered and the
 * answer says what it cannot do). */
static int api_can(const char *name, const char *val)
{
    if (!g_zcaps[0]) return 1;
    const char *p = g_zcaps;
    char n[12], v[24];
    while (dv_zd_next(&p, n, sizeof n, v, sizeof v))
        if (dv_eq(n, name) && dv_eq(v, val)) return 1;
    return 0;
}

static void api_done(void)
{
    g_api_id[0] = 0;
    listen();
    if (g_api_next[0]) {
        char c[16], z[96], w[8];
        dv_cpy(c, g_api_next, sizeof c);
        dv_cpy(z, g_api_next_zd, sizeof z);
        dv_cpy(w, g_api_next_what, sizeof w);
        g_api_next[0] = 0;
        int i = find(g_api_call);
        if (i >= 0) api_send(&g_st[i], c, z, w);
    }
}

/* A result to the ask out now: [code] and its `zd:` and `m:`, off the row
 * that carried it. */
static void api_result(const char *row, const char *code, const char *m)
{
    char zd[260] = "";
    int net_done = dv_eq(code, "200") && dv_eq(g_api_what, "net");
    pkt_get(row, "zd", zd, sizeof zd);
    if (zd[0]) {
        if (g_api_acc[0]) dv_cat(g_api_acc, ",", sizeof g_api_acc);
        dv_cat(g_api_acc, zd, sizeof g_api_acc);
    }
    if (dv_eq(code, "206")) return;               /* a page: more to come */
    if (dv_eq(code, "202") && (dv_eq(g_api_what, "restart") || dv_eq(g_api_what, "repair"))) {
        /* A restart's last word: nobody is left to say 200. A repair is a
         * restart that formats its storage at boot. */
        dv_cpy(g_zmsg, dv_eq(g_api_what, "repair") ? "It is restarting to repair its storage. It will be back in a minute."
                                                   : "It is restarting. It will be back in a minute.", sizeof g_zmsg);
        /* What it said of its disk is about to be untrue; asked again a
         * minute from now, when it is back, not while it restarts. */
        if (dv_eq(g_api_what, "repair")) { g_zstore[0] = 0; g_zstore_ms = hal_time_ms(); }
        api_done();
        goto redraw;
    }
    if (dv_eq(code, "202")) { g_zbusy = 1; goto redraw; }
    if (dv_eq(code, "200")) {
        if (dv_eq(g_api_what, "net")) { dv_cpy(g_znet, g_api_acc, sizeof g_znet); g_znet_ms = hal_time_ms(); }
        else if (dv_eq(g_api_what, "store")) { dv_cpy(g_zstore, g_api_acc, sizeof g_zstore); g_zstore_ms = hal_time_ms(); }
        else if (dv_eq(g_api_what, "caps")) dv_cpy(g_zcaps, g_api_acc, sizeof g_zcaps);
        else if (dv_eq(g_api_what, "bearers")) { dv_cpy(g_zbear, g_api_acc, sizeof g_zbear); g_rad_409 = 0; }
        else if (dv_eq(g_api_what, "restart")) dv_cpy(g_zmsg, "It is restarting.", sizeof g_zmsg);
        g_zbusy = 0;
    } else if (dv_eq(code, "409") && dv_eq(g_api_what, "bearers")) {
        /* The radio this phone reaches it over: cut only when confirmed. */
        g_zbusy = 0;
        g_rad_409 = 1;
        dv_cpy(g_zmsg, "That is the radio this phone reaches it over. Turn it off anyway?", sizeof g_zmsg);
    } else {
        g_zbusy = 0;
        dv_cpy(g_zmsg, dv_eq(code, "403") ? "Refused: only its owners may ask this."
                     : dv_eq(code, "501") ? "It cannot do that." : "It said no.", sizeof g_zmsg);
        if (m && m[0]) {
            dv_cat(g_zmsg, " ", sizeof g_zmsg);
            dv_cat(g_zmsg, m, sizeof g_zmsg);
        }
    }
    api_done();
redraw:
    if (dv_eq(g_screen, "Detail") && g_sel >= 0 && dv_eq(g_st[g_sel].call, g_zfor))
        push_tile(g_tile);
    /* Its addresses are on the Station page too (the WiFi row). */
    if (net_done && dv_eq(g_screen, "Station") && g_sel >= 0 && dv_eq(g_st[g_sel].call, g_zfor))
        push_hub();
    if (dv_eq(g_screen, "Radios")) rad_draw();
}

/* The courier gave up on the ask: no answer at all is what a station whose
 * firmware predates this API says, so the page says that. */
static int api_status(const char *id, const char *state)
{
    if (!g_api_id[0] || !dv_eq(id, g_api_id)) return 0;
    if (!dv_eq(state, "unanswered") && !dv_eq(state, "unfinished")) return 1;
    g_zfail_ms = hal_time_ms();
    if (dv_eq(g_api_what, "caps")) g_zcaps[0] = 0;
    else dv_cpy(g_zmsg, "No answer. It may be out of reach, or need an update to answer this.", sizeof g_zmsg);
    g_zbusy = 0;
    api_done();
    if (dv_eq(g_screen, "Detail")) push_tile(g_tile);
    if (dv_eq(g_screen, "Radios")) rad_draw();
    return 1;
}

/* Ask for what [what] needs when its answer is missing or older than a
 * minute; the caps first, once. Only of a station that is ours. */
static void api_want(st_t *s, const char *what)
{
    if (!s->mine) return;
    api_for(s);
    /* Already out, already waiting, or it gave no answer a moment ago (the
     * page redraws on every answer; it must not ask again each time). */
    if ((g_api_id[0] && dv_eq(g_api_what, what)) ||
        (g_api_next[0] && dv_eq(g_api_next_what, what))) return;
    unsigned long long now = hal_time_ms();
    if (g_zfail_ms && now - g_zfail_ms < 300000ULL) return;
    if (!g_zcaps_asked) { g_zcaps_asked = 1; api_send(s, "zcaps", 0, "caps"); }
    if (dv_eq(what, "net") && (!g_znet_ms || now - g_znet_ms > 60000ULL))
        api_send(s, "znet", 0, "net");
    if (dv_eq(what, "store") && (!g_zstore_ms || now - g_zstore_ms > 60000ULL))
        api_send(s, "zstore", 0, "store");
}

/* ── Position, radios and power: the owner's page for a board ───────────
 * Position: cmd:set pos: acc: (15.1, 15.2), the point from this phone's own
 * shared position (hal_xprs_position, already coarsened to what the owner
 * shares) and announced no finer than chosen. Radios: cmd:zbearers, which
 * of its bearers it keeps on. Power: cmd:set source: backup: uplink: plan:
 * (13.0.4), announced on its observation. */
static unsigned long pos_metres(const char *acc)
{
    unsigned long m = 0;
    const char *p = acc;
    for (; *p >= '0' && *p <= '9'; p++) m = m * 10 + (unsigned long)(*p - '0');
    if (dv_starts(p, "km")) m *= 1000;
    return m;
}

static const char *range_words(unsigned long m)
{
    return m >= 100000 ? "about 100 km" : m >= 10000 ? "about 10 km"
         : m >= 1000 ? "about 1 km" : m >= 100 ? "about 100 m" : "about 10 m";
}

static void pos_draw(st_t *s)
{
    char line[160];
    if (!s->pol_pos[0]) dv_cpy(line, "Asking it where it says it is...", sizeof line);
    else if (dv_eq(s->pol_pos, "-")) dv_cpy(line, "It announces no position.", sizeof line);
    else {
        dv_cpy(line, "It says it is at ", sizeof line);
        dv_cat(line, s->pol_pos, sizeof line);
        if (s->pol_acc[0]) {
            dv_cat(line, ", within ", sizeof line);
            dv_cat(line, range_words(pos_metres(s->pol_acc)), sizeof line);
        }
        dv_cat(line, ".", sizeof line);
    }
    char ph[96];
    int32_t n = hal_xprs_position(ph, sizeof ph - 1);
    if (n <= 0) dv_cat(line, " This phone shares no position: turn it on in Settings > Privacy first.", sizeof line);
    one_line("pos_now", "Now", line);
}

static void rad_draw(void)
{
    static const char *const names[][2] = {
        { "ble", "Bluetooth" }, { "espnow", "ESP-NOW" }, { "wifi", "WiFi" },
        { "ap", "Own hotspot" }, { "lora", "LoRa" }, { "rns", "Reticulum" } };
    det_begin("rad_now");
    char now[160];
    if (g_api_id[0] && dv_eq(g_api_what, "bearers")) dv_cpy(now, "asking...", sizeof now);
    else if (g_zmsg[0]) dv_cpy(now, g_zmsg, sizeof now);
    else if (!g_zbear[0]) dv_cpy(now, "Not answered yet.", sizeof now);
    else now[0] = 0;
    if (now[0]) det_row("Now", now);
    for (unsigned k = 0; k < sizeof names / sizeof names[0]; k++) {
        const char *p = g_zbear;
        char n[12], v[24];
        while (dv_zd_next(&p, n, sizeof n, v, sizeof v)) {
            if (!dv_eq(n, names[k][0])) continue;
            char w[48];
            if (dv_eq(v, "on/restart")) dv_cpy(w, "on from its next start", sizeof w);
            else if (dv_eq(v, "off/restart")) dv_cpy(w, "off from its next start", sizeof w);
            else if (dv_eq(n, "lora")) {
                dv_cpy(w, dv_eq(v, "meshtastic") ? "XPRS + Meshtastic"
                        : dv_eq(v, "meshcore") ? "XPRS + MeshCore" : "XPRS", sizeof w);
            } else dv_cpy(w, v, sizeof w);
            det_row(names[k][1], w);
        }
    }
    det_end();
    flag_hidden("rad_force", !g_rad_409);
}

/* What its owner last stated about its power, kept per station on this
 * phone (the station announces it; this page shows what was set). */
static void pw_draw(st_t *s)
{
    char k[24] = "pw.", v[96];
    dv_cat(k, s->call, sizeof k);
    uint32_t n = hal_kv_get(k, dv_len(k), v, sizeof v - 1);
    v[n] = 0;
    static const char *const lab[4] = { "Energy", "When that stops", "Internet", "Data cap" };
    char *f[4] = { 0 };
    f[0] = v;
    for (int j = 1, q = 0; v[q] && j < 4; q++) if (v[q] == '|') { v[q] = 0; f[j++] = v + q + 1; }
    det_begin("pw_now");
    int any = 0;
    for (int j = 0; j < 4; j++)
        if (f[j] && f[j][0] && !dv_eq(f[j], "-")) { det_row(lab[j], f[j]); any = 1; }
    if (!any) det_row("Now", "not set");
    det_end();
}

/* "as of 3 min ago", or "asking..." while the ask is out. */
static void api_age(unsigned long long at, const char *what, char *out, unsigned cap)
{
    out[0] = 0;
    if (g_api_id[0] && dv_eq(g_api_what, what)) { dv_cpy(out, "asking...", cap); return; }
    if (!at) return;
    ago_words(hal_time_ms() - at, out, cap);
}

static int has_char(const char *s, char c)
{
    for (; s && *s; s++) if (*s == c) return 1;
    return 0;
}

static const char *net_kind_words(const char *k)
{
    if (dv_eq(k, "cable")) return "Cable";
    if (dv_eq(k, "wifi")) return "WiFi";
    if (dv_eq(k, "hotspot")) return "Its hotspot";
    if (dv_eq(k, "usb")) return "USB";
    if (dv_eq(k, "vpn")) return "VPN";
    if (dv_eq(k, "cell")) return "Mobile data";
    return "Network";
}

static const char *net_kind_icon(const char *k)
{
    /* Only names the host draws (geoui_renderer _icon). */
    if (dv_eq(k, "wifi")) return "wifi";
    if (dv_eq(k, "hotspot")) return "cell_tower";
    if (dv_eq(k, "usb")) return "usb";
    if (dv_eq(k, "vpn")) return "lock";
    if (dv_eq(k, "cell")) return "smartphone";
    return "router";
}

/* Only on its own network: IPv6 fe80::/10 or IPv4 169.254/16. */
static int link_local(const char *a)
{
    return dv_starts(a, "fe8") || dv_starts(a, "fe9") || dv_starts(a, "fea") ||
           dv_starts(a, "feb") || dv_starts(a, "FE8") || dv_starts(a, "169.254.");
}

/* The page of the station's addresses: one row per address, then its ways
 * in from outside. A row opens its web page's link to copy, scan or open. */
static void net_list(const st_t *s)
{
    char web[8] = "", n[12], v[160], a[3][64];
    const char *p = g_znet;
    while (dv_zd_next(&p, n, sizeof n, v, sizeof v))
        if (dv_eq(n, "port")) {
            dv_zd_part(v, 0, a[0], sizeof a[0]);
            if (dv_eq(a[0], "web")) dv_zd_part(v, 1, web, sizeof web);
        }
    dv_cpy(g_out, "{\"type\":\"ui.people.set\",\"field\":\"tile_list\",\"sections\":[", sizeof g_out);
    int first = 1, rows = 0, sec = 0;
    /* What a person reaches it at, first: the WiFi it is on and its IPv4
     * addresses, then IPv6, then the ways in from outside. Link-local
     * addresses and Wi-Fi Direct (p2p) reach nobody from another device and
     * buried the real address under four rows (2026-12-10). */
    for (int pass = 0; pass < 2; pass++) {
      for (int fam = 0; fam < (pass == 0 ? 3 : 1); fam++) {
        p = g_znet;
        int opened = sec && fam;
        while (dv_zd_next(&p, n, sizeof n, v, sizeof v)) {
            char title[96] = "", sub[96] = "", tags[96] = "", url[96] = "", icon[24] = "";
            if (pass == 0 && fam == 0 && dv_eq(n, "wifi")) {
                dv_zd_part(v, 0, title, sizeof title);
                if (!title[0]) continue;
                dv_cpy(sub, "the WiFi network it is on", sizeof sub);
                dv_cpy(icon, "wifi", sizeof icon);
            } else if (pass == 0 && fam > 0 && dv_eq(n, "ip")) {
                for (int k = 0; k < 3; k++) dv_zd_part(v, k + 1, a[k], sizeof a[k]);
                char kind[12];
                dv_zd_part(v, 0, kind, sizeof kind);
                if (link_local(a[1]) || dv_starts(a[0], "p2p")) continue;
                if ((fam == 1) == has_char(a[1], ':')) continue;
                dv_cpy(title, a[1], sizeof title);
                dv_cpy(sub, net_kind_words(kind), sizeof sub);
                dv_cat(sub, " (", sizeof sub); dv_cat(sub, a[0], sizeof sub); dv_cat(sub, ")", sizeof sub);
                if (a[2][0]) { dv_cat(sub, ", /", sizeof sub); dv_cat(sub, a[2], sizeof sub); }
                tag(tags, sizeof tags, "", has_char(a[1], ':') ? "IPv6" : "IPv4");
                if (web[0]) {
                    int six = has_char(a[1], ':');
                    dv_cpy(url, "http://", sizeof url);
                    if (six) dv_cat(url, "[", sizeof url);
                    dv_cat(url, a[1], sizeof url);
                    if (six) dv_cat(url, "]", sizeof url);
                    if (!dv_eq(web, "80")) { dv_cat(url, ":", sizeof url); dv_cat(url, web, sizeof url); }
                    dv_cat(url, "/", sizeof url);
                }
                dv_cpy(icon, net_kind_icon(kind), sizeof icon);
            } else if (pass == 1 && dv_eq(n, "name")) {
                dv_zd_part(v, 0, title, sizeof title);
                dv_cpy(sub, "its name on the internet", sizeof sub);
                dv_cpy(url, "https://", sizeof url); dv_cat(url, title, sizeof url); dv_cat(url, "/", sizeof url);
                dv_cpy(icon, "public", sizeof icon);
            } else if (pass == 1 && dv_eq(n, "pub")) {
                dv_zd_part(v, 0, title, sizeof title);
                char port[8];
                dv_zd_part(v, 1, port, sizeof port);
                dv_cpy(sub, "its public address", sizeof sub);
                if (port[0]) { dv_cat(sub, ", port ", sizeof sub); dv_cat(sub, port, sizeof sub); }
                dv_cpy(icon, "globe", sizeof icon);
            } else continue;
            if (rows >= 12) continue;
            if (!opened) {
                if (sec++) dv_cat(g_out, "]},", sizeof g_out);
                dv_cat(g_out, pass == 0 ? "{\"title\":\"Addresses\",\"items\":[" : "{\"title\":\"From the internet\",\"items\":[", sizeof g_out);
                opened = 1;
                first = 1;
            }
            char id[4] = "a";
            dv_cat_u(id, (unsigned)rows, sizeof id);
            dv_cpy(g_addr[rows], title, sizeof g_addr[rows]);
            dv_cpy(g_addr_url[rows], url, sizeof g_addr_url[rows]);
            rows++;
            item_full(id, title, sub, tags, 0, icon, "", &first);
        }
      }
    }
    if (sec) dv_cat(g_out, "]}", sizeof g_out);
    dv_cat(g_out, "]}", sizeof g_out);
    say(g_out);
    flag_hidden("tile_list", !rows);
    (void)s;
}

/* Its network in words, inside the Detail's rows (det_begin is open). */
static void net_rows(void)
{
    char n[12], v[160], age[32];
    const char *p;
    det_section("Its network");
    api_age(g_znet_ms, "net", age, sizeof age);
    det_row("Read", age);
    p = g_znet;
    while (dv_zd_next(&p, n, sizeof n, v, sizeof v)) {
        char t[64];
        dv_zd_part(v, 0, t, sizeof t);
        if (dv_eq(n, "wifi")) det_row("WiFi network", t);
        else if (dv_eq(n, "ap")) det_row("Its hotspot", t);
        else if (dv_eq(n, "none")) det_row("Addresses", "on no network: it is reached over its radios only");
        else if (dv_eq(n, "nat") && dv_eq(t, "cgnat"))
            det_row("From outside", "not reachable: its mobile carrier shares one address among many");
        else if (dv_eq(n, "port")) {
            char port[8], l[40] = "Port: ";
            dv_zd_part(v, 1, port, sizeof port);
            dv_cat(l, dv_eq(t, "web") ? "web page" : dv_eq(t, "rns") ? "Reticulum" : t, sizeof l);
            det_row(l, port);
        }
    }
}

/* A board's flash that says it is nearly full while what it keeps accounts
 * for little of it: the FAT lost clusters to a restart in the middle of a
 * write (firmware idx_lost_space, the same test). Only its own flash; a
 * card or a phone's disk holds other things too. */
static int store_damaged(void)
{
    char n[12], v[96], part[3][24], b[24];
    const char *p = g_zstore;
    unsigned long long total = 0, freeb = 0, kept = 0;
    int flash = 0;
    while (dv_zd_next(&p, n, sizeof n, v, sizeof v)) {
        if (dv_eq(n, "vol") && !total) {
            for (int k = 0; k < 3; k++) dv_zd_part(v, k, part[k], sizeof part[k]);
            flash = dv_eq(part[0], "flash");
            total = dv_ull(part[1]);
            freeb = dv_ull(part[2]);
        } else if (dv_eq(n, "mine") || dv_eq(n, "others") || dv_eq(n, "mail") || dv_eq(n, "followed")) {
            dv_zd_part(v, 1, b, sizeof b);
            kept += dv_ull(b);
        }
    }
    if (!flash || !total || freeb >= total / 16) return 0;
    return total - freeb > kept + total / 4;
}

/* The station's own count of what it keeps, from its cmd:zstore answer:
 * the beacon's count is a running figure that survived a format (X3SEP2
 * said 1,234 over an empty store, 2026-12-10). 0 when it has not answered. */
static unsigned long long store_rows_kept(const st_t *s)
{
    if (!dv_eq(g_zfor, s->call) || !g_zstore[0]) return 0;
    char n[12], v[96], r[24];
    const char *p = g_zstore;
    unsigned long long rows = 0;
    int any = 0;
    while (dv_zd_next(&p, n, sizeof n, v, sizeof v))
        if (dv_eq(n, "mine") || dv_eq(n, "others") || dv_eq(n, "mail") || dv_eq(n, "followed")) {
            dv_zd_part(v, 0, r, sizeof r);
            rows += dv_ull(r);
            any = 1;
        }
    return any ? rows : 0;
}

/* The disk, as one card (used of total, the bar), then where the space goes. */
static void store_card(const st_t *s)
{
    char n[12], v[96], part[3][24], w[48], hint[96];
    const char *p = g_zstore;
    unsigned long long total = 0, freeb = 0, fit = 0;
    while (dv_zd_next(&p, n, sizeof n, v, sizeof v)) {
        if (dv_eq(n, "vol") && !total) {
            for (int k = 0; k < 3; k++) dv_zd_part(v, k, part[k], sizeof part[k]);
            total = dv_ull(part[1]);
            freeb = dv_ull(part[2]);
        } else if (dv_eq(n, "fit")) fit = dv_ull(v);
    }
    tiles_begin("tile_figs");
    g_tile_wide = 1;
    if (total) {
        char used[24], tot[24], prog[8] = "0.";
        unsigned long long u = total > freeb ? total - freeb : 0;
        unsigned pm = (unsigned)(u * 1000ULL / total);
        dv_bytes_words(u, used, sizeof used);
        dv_bytes_words(total, tot, sizeof tot);
        if (pm >= 1000) dv_cpy(prog, "1", sizeof prog);
        else { if (pm < 100) dv_cat(prog, "0", sizeof prog); if (pm < 10) dv_cat(prog, "0", sizeof prog); dv_cat_u(prog, pm, sizeof prog); }
        dv_bytes_words(freeb, w, sizeof w);
        dv_cpy(hint, w, sizeof hint);
        dv_cat(hint, " free", sizeof hint);
        if (fit) {
            char f[24];
            thousands(fit, f, sizeof f);
            dv_cat(hint, ", room for about ", sizeof hint);
            dv_cat(hint, f, sizeof hint);
            dv_cat(hint, " more messages", sizeof hint);
        }
        char label[48] = "Used of ";
        dv_cat(label, tot, sizeof label);
        tile("disk", label, used, "", hint, prog, pm > 900);
    }
    tiles_end();
    g_tile_wide = 0;
    flag_hidden("tile_figs", !total);
    flag_hidden("tile_limit", !s->mine || !api_can("store", "limit"));
    flag_hidden("tile_clear", !s->mine || !api_can("store", "clear"));
    flag_hidden("tile_repair", !s->mine || !api_can("store", "repair") || !store_damaged());
}

/* A board keeps one archive under one budget (flash or SD), not a
   strangers' quota beside its owners' shelf (station-api.md 4). */
static int store_is_board(void)
{
    char n[12], v[96], vol[16] = "";
    const char *p = g_zstore;
    while (dv_zd_next(&p, n, sizeof n, v, sizeof v))
        if (dv_eq(n, "vol")) { dv_zd_part(v, 0, vol, sizeof vol); break; }
    return dv_eq(vol, "flash") || dv_eq(vol, "sd");
}

/* Its disk in words, inside the Detail's rows (det_begin is open). */
static void store_rows(void)
{
    char n[12], v[96], w[48], age[32], volname[16] = "";
    unsigned long long limit = 0;
    const char *p = g_zstore;
    while (dv_zd_next(&p, n, sizeof n, v, sizeof v)) {
        if (dv_eq(n, "vol") && !volname[0]) dv_zd_part(v, 0, volname, sizeof volname);
        else if (dv_eq(n, "limit")) limit = dv_ull(v);
    }
    det_section("Its disk");
    if (store_damaged()) det_row("Damaged", "nearly full, but what it keeps fills little of it");
    api_age(g_zstore_ms, "store", age, sizeof age);
    det_row("Read", age);
    if (volname[0]) det_row("Kept on", dv_eq(volname, "phone") ? "the phone's own storage, shared with its other apps"
                                   : dv_eq(volname, "sd") ? "its SD card" : dv_eq(volname, "flash") ? "its own flash memory"
                                   : "its data folder");
    if (limit) { dv_bytes_words(limit, w, sizeof w); det_row(store_is_board() ? "Limit for all it keeps" : "Limit for other people's messages", w); }
    det_section("What it keeps");
    static const char *const shelf[][2] = {
        { "mine", "Its owners' own" }, { "followed", "People and groups they follow" },
        { "others", "Other people's, for the network" }, { "mail", "Held for people who are away" },
    };
    for (int k = 0; k < 4; k++) {
        p = g_zstore;
        while (dv_zd_next(&p, n, sizeof n, v, sizeof v)) {
            if (!dv_eq(n, shelf[k][0])) continue;
            char rows[24], b[24], line[64];
            dv_zd_part(v, 0, rows, sizeof rows);
            dv_zd_part(v, 1, b, sizeof b);
            thousands(dv_ull(rows), line, sizeof line);
            dv_cat(line, dv_ull(rows) == 1 ? " message, " : " messages, ", sizeof line);
            dv_bytes_words(dv_ull(b), w, sizeof w);
            dv_cat(line, w, sizeof line);
            det_row(shelf[k][1], line);
        }
    }
}

/* The Detail screen for tile [id] of the selected station: every fact this
 * device holds behind that figure, where it came from, and the switch that
 * changes it when there is one. Nothing is asked here: opening the station
 * already asked, and an answer redraws this as it lands (push_hub). */
static void push_tile(const char *id)
{
    if (g_sel < 0 || g_sel >= g_nst) return;
    st_t *s = &g_st[g_sel];
    int have = host_facts(s);
    char v[160], w[4][16], serve[48];
    serve_of(s, have, serve, sizeof serve);
    int arch = has_word(serve, "archive");
    int closed = dv_eq(s->pol_room, "no");
    dv_cpy(g_tile, id, sizeof g_tile);
    /* What the station says of itself through the owner's API, for the
     * figures that have more behind them: drawn before the rows, which
     * build in the same buffer. Asked when missing or a minute old. */
    int net = dv_eq(id, "signal") || dv_eq(id, "bearers") || dv_eq(id, "net");
    int store = dv_eq(id, "room") || dv_eq(id, "count") || dv_eq(id, "mail");
    int up = dv_eq(id, "up") || dv_eq(id, "life") || dv_eq(id, "fw");
    if (net && s->mine) { api_want(s, "net"); net_list(s); }
    else flag_hidden("tile_list", 1);
    if (store && s->mine) { api_want(s, "store"); store_card(s); }
    else {
        flag_hidden("tile_figs", 1);
        flag_hidden("tile_limit", 1);
        flag_hidden("tile_clear", 1);
        flag_hidden("tile_repair", 1);
    }
    /* The room switch belongs to the room's page; every other figure's page
     * showed both its buttons, under a figure that had nothing to do with
     * them (the station page's "Up for" opened "Stop taking new people"). */
    flag_hidden("tile_room_stop", 1);
    flag_hidden("tile_room_take", 1);
    flag_hidden("tile_restart", !(up && s->mine && api_can("cmd", "zrestart")));
    flag_hidden("tile_ask", !((net || store) && s->mine));
    det_begin("tile_info");
    if (g_zmsg[0] && (net || store || up) && dv_eq(g_zfor, s->call)) {
        det_section("Its answer");
        det_row("Said", g_zmsg);
    } else if (g_zbusy && (store || up)) {
        det_section("Its answer");
        det_row("Said", "working on it...");
    }
    if (store && s->mine) store_rows();
    if (net && s->mine) net_rows();
    if (dv_eq(id, "room") && s->mine && g_zstore_ms && dv_eq(g_zfor, s->call)) {
        /* Its own answer is drawn above; of the rest only the room switch
         * says something new. */
        det_section("For other people");
        det_row("Takes new people", !arch ? "no: it keeps nobody's messages" : closed ? "no, its owner closed it" : "yes");
        flag_hidden("tile_room_stop", !arch || closed);
        flag_hidden("tile_room_take", !arch || !closed);
    } else if (dv_eq(id, "room")) {
        det_section("Disk");
        if (s->room[0] && size_bytes(s->room)) {
            char est[48];
            thousands(size_bytes(s->room) / MSG_BYTES, est, sizeof est);
            dv_cat(est, " more messages", sizeof est);
            det_row("Room for about", est);
        }
        det_row("Free for other people", s->room[0] ? s->room
                : s->mine ? (s->asking ? "asking..." : "not reported") : "only its owners are told");
        det_row("Takes new people", !arch ? "no: it keeps nobody's messages" : closed ? "no" : "yes");
        det_section("What it does for others");
        det_row("Keeps their messages", serve[0] ? (arch ? "yes, it keeps an archive" : "no") : "not said yet");
        det_row("Serves", serve[0] ? serve : "");
        row_num("Records it holds", "count", s->count);
        row_num("Mail waiting for people", "mail", s->mail);
        flag_hidden("tile_room_stop", !s->mine || !arch || closed);
        flag_hidden("tile_room_take", !s->mine || !arch || !closed);
    } else if (dv_eq(id, "count") || dv_eq(id, "mail")) {
        /* Figures only: the explanations of what a record and mail are
         * (with section numbers) were text nobody asked for (2026-12-10). */
        det_section("Messages");
        row_num("Kept", "count", s->count);
        row_num("Waiting for their people", "mail", s->mail);
        det_row("Keeps for others", serve[0] ? (arch ? "yes" : "no") : "");
        det_row("Takes new people", arch ? (closed ? "no" : "yes") : "");
    } else if (dv_eq(id, "peers")) {
        char list[400] = "";
        det_section("Reaches");
        row_num("Stations it hears", "peers", s->peers);
        if (have) dv_json_list(g_host, "hears", list, sizeof list);
        det_row("By callsign", list[0] ? list : "it has not said");
    } else if (dv_eq(id, "signal") || dv_eq(id, "bearers")) {
        char b[12] = "", lanes[64] = "", via[64] = "";
        det_section("How this device hears it");
        bearer_of(s, have, b, sizeof b);
        det_row("Last heard over", bearer_name(b));
        if (have) {
            ago_words(host_num("agoMs"), v, sizeof v);
            det_row("Last heard", v);
            dv_json(g_host, "rssi", v, sizeof v);
            if (v[0] && !dv_eq(v, "0")) { dv_cat(v, " dBm", sizeof v); det_row("Signal", v); }
            dv_json_list(g_host, "bearers", lanes, sizeof lanes);
            det_row("Every lane it came in on", lanes);
            dv_json(g_host, "hops", v, sizeof v);
            det_row("Hops", v);
            dv_json(g_host, "via", via, sizeof via);
            det_row("Through", via[0] ? via : "directly");
            if (via[0]) route_rows();
            dv_json(g_host, "packets", v, sizeof v);
            det_row("Packets heard", v);
            dv_json(g_host, "sig", v, sizeof v);
            det_row("Signatures", dv_eq(v, "forged") ? "forged: somebody is using its callsign" : v);
        } else det_row("Last heard", "not this hour");
    } else if (dv_eq(id, "up") || dv_eq(id, "life") || dv_eq(id, "fw") || dv_eq(id, "lora")) {
        det_section("Running");
        row_num("Since its last restart", "uptime", s->uptime);
        row_num("Across every restart", "lifetime", s->life);
        det_row("Last reset", dv_eq(s->reset, "unknown") ? "" : s->reset);
        {
            char m[24], mw[48];
            machine_of(s, have, m, sizeof m);
            if (m[0]) machine_words(m, mw, sizeof mw); else mw[0] = 0;
            det_row("Machine", mw[0] ? mw : "it has not said");
        }
        det_section("Firmware");
        fw_of(s, have, v, sizeof v);
        det_row("Runs", v[0] ? v : (s->soft ? "the XPRS app or server" : ""));
        det_row("Newest published", s->soft ? "" : g_latest);
        if (behind(v)) det_row("Update", s->mine ? "available: Update firmware on the station's page" : "available to its owner");
        if (installed_words(s->call, v, sizeof v)) det_row("Installed", v);
        if (s->lora[0]) {
            det_section("LoRa");
            det_row("Shares its channel with", dv_eq(s->lora, "meshtastic") ? "Meshtastic"
                  : dv_eq(s->lora, "meshcore") ? "MeshCore" : "XPRS only");
            det_row("Channel", s->freq);
        }
    } else if (dv_eq(id, "heap")) {
        det_section("Memory");
        int n = slashes(s->heap, w);
        det_row("Free now (KB)", n > 0 ? w[0] : "");
        det_row("Largest free block (KB)", n > 1 ? w[1] : "");
        det_row("Lowest since start (KB)", n > 2 ? w[2] : "");
    } else if (dv_eq(id, "health")) {
        det_section("Health");
        health_words(s->health, v, sizeof v);
        det_row("Parts", v);
        /* Its memory, not the bit masks and slot names it is worked out
         * from: those are the firmware's words, not an owner's. */
        {
            int n = slashes(s->heap, w);
            det_row("Memory free (KB)", n > 0 ? w[0] : "");
            det_row("Lowest since start (KB)", n > 2 ? w[2] : "");
        }
    } else if (dv_eq(id, "radio") || dv_eq(id, "sent")) {
        det_section("Radio (ESP-NOW)");
        det_row("Heard / sent / cancelled / dropped", s->radio);
    } else if (dv_eq(id, "crash") || dv_eq(id, "reset") || dv_eq(id, "slot")) {
        det_section("Restarts");
        det_row("Last reset", dv_eq(s->reset, "unknown") ? "" : s->reset);
        det_row("Crashed in", s->crash);
    }
    det_end();
}

/* ── What to listen to ────────────────────────────────────────────────── */
static void sub(int *held, int want, const char *topic)
{
    if (!want == !*held) return;
    dv_sub(DV_ST, topic, want);
    *held = want;
}

/* Answers only while a command is out, identities only while a station is
 * changing its key, observations only while a policy ask is out. Everything
 * else on those topics is somebody else's. */
static void listen(void)
{
    int asked = 0, keying = 0, asking = 0;
    for (int i = 0; i < g_nst; i++) {
        if (g_st[i].pend_id[0]) asked = 1;
        if (g_st[i].rekey_npub[0] ||
            (g_st[i].pend_id[0] && (dv_eq(g_st[i].pend_what, "key") ||
                                    dv_eq(g_st[i].pend_what, "call")))) keying = 1;
        if (g_st[i].ask_pol) asking = 1;
    }
    if (g_key_for[0]) keying = 1;        /* waiting to hear the new board */
    if (g_fw_wait[0]) keying = 1;        /* waiting for an updated one to restart */
    if (g_api_id[0]) asked = 1;          /* the owner's API, an ask out */
    sub(&g_sub_res, asked, "xprs.result");
    sub(&g_sub_tx, asked, "xprs.status.tx");
    sub(&g_sub_ids, keying, "xprs.identity");
    sub(&g_sub_obs, asking, "xprs.observation");
}

static void stamp_for(st_t *s, char *ts, unsigned cap)
{
    unsigned long long now = hal_time_epoch();
    if (now <= s->last_ts) now = s->last_ts + 1;
    s->last_ts = now;
    dv_stamp(ts, cap, now);
}

/* Air [pkt] (its JSON form), remember it as the command in flight to [s],
 * by the identifier the core gave it. */
static int send_cmd(st_t *s, const char *pkt, const char *what)
{
    char id[8] = "";
    int rc = hal_xprs_send(pkt, dv_len(pkt), id, sizeof id);
    if (rc != 0) {
        log_line(s->call, rc == -2 ? "Refused by this phone: not allowed to send that"
                                   : "This phone could not send that command");
        return rc;
    }
    dv_cpy(s->pend, pkt, sizeof s->pend);
    dv_cpy(s->pend_id, id, sizeof s->pend_id);
    dv_cpy(s->pend_what, what, sizeof s->pend_what);
    dv_cpy(s->last_what, what, sizeof s->last_what);
    s->pend_final = 0;
    listen();
    return 0;
}

static void done_pending(st_t *s)
{
    s->pend[0] = 0;
    s->pend_id[0] = 0;
    s->pend_what[0] = 0;
    s->pend_final = 0;
    s->pend_408 = 0;
    listen();
}

/* ── Commands to a station ────────────────────────────────────────────── */
static void do_claim(st_t *s)
{
    char ts[24], w[DV_PKT_MAX];
    stamp_for(s, ts, sizeof ts);
    if (dv_claim(w, sizeof w, g_me, s->call, ts, g_my_npub) < 0) {
        log_line(s->call, "This phone's callsign is too long to claim with");
        return;
    }
    if (send_cmd(s, w, "claim") == 0) {
        /* What was asked, what to expect and that leaving is fine: the
         * person stared at "Claiming..." for five minutes, unsure whether
         * anything had happened or whether going back would undo it. */
        char line[200] = "Asked ";
        dv_cat(line, s->call, sizeof line);
        dv_cat(line, " to make you its owner. It answers within seconds when it hears you; "
                     "if it is out of reach this phone keeps asking for five minutes. "
                     "You can leave this page: the answer shows here and in the list.", sizeof line);
        log_line(s->call, "Claiming...");
        set_now(s, line);
    }
}

/* Seal [body] to the station and air it; zero the body either way. */
static int send_sealed(st_t *s, char *body, const char *what)
{
    static char x[200];
    uint32_t n = hal_encrypt(s->npub, dv_len(s->npub), body, dv_len(body), x, sizeof x - 1);
    for (unsigned i = 0; body[i]; i++) body[i] = 0;
    if (!n) { log_line(s->call, "Could not seal it to the station's key"); return -1; }
    x[n] = 0;
    char ts[24], w[DV_PKT_MAX];
    stamp_for(s, ts, sizeof ts);
    int rc = dv_sealed(w, sizeof w, g_me, s->call, ts, x);
    for (unsigned i = 0; x[i]; i++) x[i] = 0;
    if (rc < 0) {
        log_line(s->call, "Too long to seal into one packet");
        return -1;
    }
    return send_cmd(s, w, what);
}

/* The callsign chosen for a board just flashed here: its key, sealed to the
 * station's own key, which the station takes and restarts under (11.10).
 * Waits, without a clock, until the core has heard the station say its key:
 * on_identity, the next core.flash, or the next look at the list call it. */
static void give_key(void)
{
    if (!g_key_for[0] || !g_want_nsec[0]) return;
    int i = find(g_key_for);
    if (i < 0) return;
    st_t *s = &g_st[i];
    if (!s->npub[0]) key_from_core(s, host_facts(s));
    if (!s->npub[0]) return;
    if (s->pend_id[0] && !s->pend_final) return;
    if (s->pend_id[0]) done_pending(s);
    if (!g_me[0]) who_am_i();
    char body[96], line[64] = "Giving it the callsign ";
    dv_cat(line, g_want_call, sizeof line);
    const char *kv[] = { "nsec", g_want_nsec, 0 };
    if (dv_body(body, sizeof body, kv) > 0 && send_sealed(s, body, "key") == 0) {
        log_line(s->call, line);
        set_now(s, line);
    }
    forget_wanted();
    listen();
}

static void do_wifi(st_t *s, char *ssid, char *pass)
{
    char body[128];
    const char *kv1[] = { "ssid", ssid, "pass", pass, 0 };
    int n = dv_body(body, sizeof body, kv1);
    s->next_x[0] = 0;
    if (n < 0) {
        log_line(s->call, "A network name or password cannot hold a line break");
    } else if (n <= FW_BODY_ONE_MAX) {
        if (send_sealed(s, body, "wifi") == 0) set_now(s, "Sending the network, sealed...");
    } else {
        /* Too long for one packet: the name first, then the password, and
         * the station joins when it has the second (11.10). The password's
         * body is sealed now and kept as ciphertext only. */
        const char *kv2[] = { "pass", pass, 0 };
        char b2[96];
        if (dv_body(b2, sizeof b2, kv2) < 0) { log_line(s->call, "Password too long"); }
        else {
            static char x2[200];
            uint32_t m = hal_encrypt(s->npub, dv_len(s->npub), b2, dv_len(b2), x2, sizeof x2 - 1);
            for (unsigned i = 0; b2[i]; i++) b2[i] = 0;
            x2[m] = 0;
            dv_cpy(s->next_x, x2, sizeof s->next_x);
            for (unsigned i = 0; x2[i]; i++) x2[i] = 0;
            const char *kv3[] = { "ssid", ssid, 0 };
            char b3[64];
            if (m && dv_body(b3, sizeof b3, kv3) > 0 && send_sealed(s, b3, "wifi") == 0)
                set_now(s, "Sending the network name, then the password...");
        }
        for (unsigned i = 0; body[i]; i++) body[i] = 0;
    }
    for (unsigned i = 0; pass[i]; i++) pass[i] = 0;
    for (unsigned i = 0; ssid[i]; i++) ssid[i] = 0;
}

/* The fields of one command, gathered as the person's choices are read:
 * key, value, ..., NULL, for dv_set and dv_cmd. The values are the
 * caller's buffers, which outlive the send. */
typedef struct { const char *kv[17]; int n; } kvl_t;
static void kv_add(kvl_t *l, const char *key, const char *value)
{
    if (l->n + 2 < (int)(sizeof l->kv / sizeof l->kv[0])) { l->kv[l->n++] = key; l->kv[l->n++] = value; }
    l->kv[l->n] = 0;
}

/* cmd:set with [kv]: key, value, ..., NULL. */
static void do_set(st_t *s, const char *const *kv, const char *what)
{
    char ts[24], w[DV_PKT_MAX];
    stamp_for(s, ts, sizeof ts);
    if (dv_set(w, sizeof w, g_me, s->call, ts, kv) < 0) {
        log_line(s->call, "Too much to say in one packet");
        return;
    }
    if (send_cmd(s, w, what) == 0) set_now(s, "Sending...");
}

/* Heard here only through another station, and not over Reticulum: a
 * command relayed to it is refused (11.4), so its answer may never come.
 * Names the relay into [out] then; 0 when it is heard directly. */
static int only_relayed(st_t *s, char *out, unsigned cap)
{
    out[0] = 0;
    if (!host_facts(s)) return 0;
    char hops[8] = "", via[16] = "", bearers[64] = "";
    dv_json(g_host, "hops", hops, sizeof hops);
    dv_json(g_host, "via", via, sizeof via);
    dv_json_list(g_host, "bearers", bearers, sizeof bearers);
    int rns = 0;
    for (const char *p = bearers; *p; p++) if (dv_starts(p, "rns")) rns = 1;
    if (!hops[0] || dv_eq(hops, "0") || rns) return 0;
    dv_cpy(out, via[0] ? via : "another station", cap);
    return 1;
}

/* A command word ("zdiag", "zcore", "update") and its [kv], NULL for none. */
static void do_cmd(st_t *s, const char *cmd, const char *const *kv, const char *what)
{
    char ts[24], w[DV_PKT_MAX];
    stamp_for(s, ts, sizeof ts);
    if (dv_cmd(w, sizeof w, g_me, s->call, ts, cmd, kv) >= 0 && send_cmd(s, w, what) == 0) {
        char line[200], via[16];
        /* Asking how it is doing happens at every opening: the tiles say
         * "..." while it is out, and the banner stays for what matters. */
        int quiet = dv_eq(what, "zdiag");
        dv_cpy(line, quiet ? ""
                   : dv_eq(what, "update") ? "Asking it to update..." : "Asking for its crash report...",
               sizeof line);
        if (only_relayed(s, via, sizeof via)) {
            if (quiet) dv_cpy(line, "It may not answer:", sizeof line);
            /* Say why it may not answer, rather than wait five minutes. */
            dv_cat(line, " It is heard here only through ", sizeof line);
            dv_cat(line, via, sizeof line);
            dv_cat(line, ", and a station takes its owner's commands only directly "
                         "(Bluetooth, the same WiFi) or over Reticulum.", sizeof line);
        }
        set_now(s, line);
    }
}

/* q:policy and q:mail: a t:request, answered by anybody's station as an
 * observation (11.9, 9.12.3). Not a command, so not the courier's: asked
 * once, and read from xprs.observation while the ask is out. */
static void do_ask(st_t *s)
{
    char ts[24], w[DV_PKT_MAX];
    stamp_for(s, ts, sizeof ts);
    if (dv_ask(w, sizeof w, g_me, s->call, ts, "policy") > 0) hal_xprs_send(w, dv_len(w), 0, 0);
    stamp_for(s, ts, sizeof ts);
    if (dv_ask(w, sizeof w, g_me, s->call, ts, "mail") > 0) hal_xprs_send(w, dv_len(w), 0, 0);
    s->ask_pol = 1;
    listen();
}

/* A station in earshot that is not on the list may still be ours: one
 * claimed over a cable, or before this phone kept a list. It never asks to
 * be claimed, so it is asked whose it is (q:policy, which anybody may ask)
 * when the page opens, and kept if the answer names us. Only into free
 * rows, so a probe never pushes a listed station out, and a station that
 * said it is somebody else's is not asked again this session. */
static int notmine(const char *call)
{
    for (int i = 0; i < 8; i++) if (dv_eq(g_notmine[i], call)) return 1;
    return 0;
}

static void discover(void)
{
    int n = hal_xprs_stations(g_heard, sizeof g_heard - 1);
    if (n < 0) {
        static const char m[] = "firmwares: too many stations heard to look for yours";
        hal_log(2, m, sizeof m - 1);
    }
    if (n <= 0) return;
    g_heard[n] = 0;
    /* Only the first section: in earshot now. A station heard forty
     * minutes ago, or only over Reticulum, would not hear the ask. Each row
     * is read as the object it is: it holds objects of its own (`heard`), and
     * a scan for the first closing brace stopped inside one, found no
     * `kind` and so recognised no station at all (bench, 2026-11-28). */
    if (!g_me[0]) who_am_i();
    const char *sec = dv_json_arr(g_heard, "items");
    static char row[1400];
    /* Each new station costs one ask on the air, so a look asks a dozen at
     * most; the next look asks the next ones (those that said they are
     * somebody else's are remembered and not asked again). */
    int asked = 0;
    for (const char *p = sec; p && asked < 12; ) {
        p = dv_json_next(p, row, sizeof row);
        if (!p) break;
        char call[12] = "", kind[12] = "";
        dv_json(row, "id", call, sizeof call);
        dv_json(row, "kind", kind, sizeof kind);
        int station = dv_eq(kind, "station");
        if (!station || !call[0] || notmine(call)) continue;
        int was = find(call);
        if (was >= 0) {
            /* Asked before and never answered (the ask or the answer was
             * lost): ask again, or it would hold a row unseen for good. */
            if (g_st[was].probe) do_ask(&g_st[was]);
            continue;
        }
        if (dv_starts(call, g_me) && (call[dv_len(g_me)] == 0 || call[dv_len(g_me)] == '-'))
            continue;                      /* this phone */
        int i = add(call);
        if (i < 0) break;
        st_t *st = &g_st[i];
        st->probe = 1;
        do_ask(st);
        asked++;
    }
}

/* ── What the station says ────────────────────────────────────────────── */
/* [row]: a row or delivery carrying "packet", or the packet itself. */
static void take_state(st_t *s, const char *row)
{
    char v[48];
    if (pkt_get(row, "wifi", v, sizeof v)) dv_cpy(s->wifi, v, sizeof s->wifi);
    if (pkt_get(row, "ip", v, sizeof v)) dv_cpy(s->ip, v, sizeof s->ip);
    else if (pkt_get(row, "wifi", v, sizeof v)) s->ip[0] = 0;
    if (pkt_get(row, "ap", v, sizeof v)) dv_cpy(s->ap, v, sizeof s->ap);
    if (pkt_get(row, "nick", v, sizeof v)) dv_cpy(s->nick, v, sizeof s->nick);
    /* 11.9: a result to a policy command states all four, as they are. */
    if (pkt_get(row, "owner", v, sizeof v)) dv_cpy(s->pol_owner, v, sizeof s->pol_owner);
    if (pkt_get(row, "serve", v, sizeof v)) dv_cpy(s->pol_serve, v, sizeof s->pol_serve);
    if (pkt_get(row, "room", v, sizeof v)) dv_cpy(s->pol_room, v, sizeof s->pol_room);
    if (pkt_get(row, "zone", v, sizeof v)) dv_cpy(s->zone, v, sizeof s->zone);
    if (pkt_get(row, "lora", v, sizeof v)) dv_cpy(s->lora, v, sizeof s->lora);
    if (pkt_get(row, "freq", v, sizeof v)) dv_cpy(s->freq, v, sizeof s->freq);
    if (pkt_get(row, "fw", v, sizeof v)) dv_cpy(s->fw, v, sizeof s->fw);
    if (pkt_get(row, "zb", v, sizeof v)) dv_cpy(s->board, v, sizeof s->board);
    if (pkt_get(row, "uptime", v, sizeof v)) dv_cpy(s->uptime, v, sizeof s->uptime);
    if (pkt_get(row, "peers", v, sizeof v)) dv_cpy(s->peers, v, sizeof s->peers);
    /* What a station holds, in the words of 13.0 and 15.5. A phone or a
     * server says these to its owner in answer to the diagnostics ask. */
    if (pkt_get(row, "count", v, sizeof v)) dv_cpy(s->count, v, sizeof s->count);
    if (pkt_get(row, "lifetime", v, sizeof v)) dv_cpy(s->life, v, sizeof s->life);
    if (pkt_get(row, "size", v, sizeof v)) dv_cpy(s->room, v, sizeof s->room);
    if (pkt_get(row, "mail", v, sizeof v)) dv_cpy(s->mail, v, sizeof s->mail);
    if (pkt_get(row, "zm", v, sizeof v)) { dv_cpy(s->heap, v, sizeof s->heap); s->soft = 0; }
    else if (pkt_get(row, "count", v, sizeof v) && pkt_get(row, "uptime", v, sizeof v) &&
             !pkt_get(row, "fw", v, sizeof v) && !pkt_get(row, "wifi", v, sizeof v)) s->soft = 1;
    if (pkt_get(row, "zr", v, sizeof v)) dv_cpy(s->reset, v, sizeof s->reset);
    if (pkt_get(row, "zh", v, sizeof v)) dv_cpy(s->health, v, sizeof s->health);
    if (pkt_get(row, "zp", v, sizeof v)) dv_cpy(s->slot, v, sizeof s->slot);
    if (pkt_get(row, "zn", v, sizeof v)) {
        dv_cpy(s->radio, v, sizeof s->radio);
        if (pkt_get(row, "zs", v, sizeof v)) { dv_cat(s->radio, " ", sizeof s->radio); dv_cat(s->radio, v, sizeof s->radio); }
    }
    if (pkt_get(row, "zc", v, sizeof v)) dv_cpy(s->crash, v, sizeof s->crash);
    else if (pkt_get(row, "zm", v, sizeof v)) s->crash[0] = 0;   /* a zdiag without one */
}

static void on_request(const char *row)
{
    char q[12], call[16], k[80], sig[16];
    /* Believed only when it is signed by the key it carries and the
     * callsign derives from that key (11.9): anything else is somebody
     * inviting this phone to hand a stranger its password. The core's
     * verdict first, because it is the cheapest test. */
    if (!row_get(row, "sig", sig, sizeof sig) || !dv_eq(sig, "verified")) return;
    if (!pkt_get(row, "q", q, sizeof q) || !dv_eq(q, "owner")) return;
    if (!pkt_get(row, "f", call, sizeof call)) return;
    if (!pkt_get(row, "k", k, sizeof k)) return;
    int known = find(call);
    /* A station is its key. A callsign is a few characters and anyone can
     * grind a key that derives it in a few thousand tries: a second key
     * for a callsign we already hold is somebody else, and is not believed
     * however well it signs. The key we hold was derived when we took it. */
    if (known >= 0 && g_st[known].npub[0]) {
        if (!dv_eq(g_st[known].npub, k)) return;
    } else if (!dv_call_matches(call, k)) {
        return;
    }
    int i = known >= 0 ? known : add(call);
    if (i < 0) return;
    st_t *s = &g_st[i];
    s->heard_ms = hal_time_ms();
    /* How it was heard, for the screen when it is next drawn: kept in
     * memory, written nowhere. */
    dv_json(row, "bearer", s->bearer, sizeof s->bearer);
    char r[12];
    if (dv_json(row, "rssi", r, sizeof r)) {
        int neg = r[0] == '-', v = 0;
        for (const char *p = r + neg; *p >= '0' && *p <= '9'; p++) v = v * 10 + (*p - '0');
        s->rssi = neg ? -v : v;
    }
    /* The same ask comes back every half minute until somebody answers it:
     * only the first one of a run is news, and only news costs anything. */
    int news = known < 0 || !s->unowned || s->mine || s->theirs;
    if (!news) return;
    /* Erased and asking again: what we knew of it is what it was. */
    s->nick[0] = s->wifi[0] = s->ip[0] = s->ap[0] = s->zone[0] = 0;
    s->fw[0] = s->uptime[0] = s->peers[0] = s->heap[0] = s->reset[0] = 0;
    s->health[0] = s->slot[0] = s->radio[0] = s->crash[0] = s->mail[0] = 0;
    s->pol_owner[0] = s->pol_use[0] = s->pol_first[0] = s->pol_serve[0] = 0;
    dv_cpy(s->npub, k, sizeof s->npub);
    s->unowned = 1;
    s->mine = 0;                   /* erased and asking again: not ours now */
    s->theirs = 0;
    set_now(s, "Waiting for an owner");
    save();
    push_list();
    if (g_sel == i) push_hub();
    {
        char m[300] = "{\"type\":\"notify\",\"level\":\"info\",\"title\":\"A station nearby can be set up\",\"body\":\"";
        dv_jesc(m, call, sizeof m);
        dv_cat(m, " was just flashed and is waiting for an owner. Open Firmwares to claim it.\",\"tag\":\"firmwares.unowned.", sizeof m);
        dv_jesc(m, call, sizeof m);
        dv_cat(m, "\"}", sizeof m);
        say(m);
    }
}

/* An X1 to X5 callsign: one a key made, not one an authority issued. */
static int self_generated(const char *c)
{
    return c[0] == 'X' && c[1] >= '1' && c[1] <= '5' && dv_len(c) >= 3;
}

/* The same station under another name: same key, new callsign (6.4.2). Its
 * record moves with it, so the old one does not come back as a stranger. */
static void rename_to(int i, const char *call)
{
    st_t *s = &g_st[i];
    char k[24] = "st.";
    dv_cat(k, s->call, sizeof k);
    kv_put(k, "");
    char line[80] = "Now transmitting as ";
    dv_cat(line, call, sizeof line);
    log_line(s->call, line);
    dv_cpy(s->call, call, sizeof s->call);
    set_now(s, line);
    save();
    push_list();
    if (g_sel == i) { push_hub(); screen_open("Station", s->nick[0] ? s->nick : s->call); }
}

/* Heard only while a station is changing its key or its callsign (listen()). */
static void on_identity(const char *row)
{
    char call[16], k[80], sig[16];
    row_get(row, "sig", sig, sizeof sig);
    if (!dv_eq(sig, "verified")) return;
    if (!pkt_get(row, "f", call, sizeof call) || !pkt_get(row, "k", k, sizeof k)) return;
    /* A station taking an issued callsign: it derives from no key, so the
     * only thing that says it is ours is the key it binds, the one we hold
     * (6.4.2), on a t:identity the core checked against that key. */
    for (int i = 0; i < g_nst; i++) {
        st_t *s = &g_st[i];
        if (s->pend_id[0] && dv_eq(s->pend_what, "call") && dv_eq(s->npub, k) &&
            !dv_eq(s->call, call)) {
            rename_to(i, call);
            listen();
            return;
        }
    }
    if (!dv_call_matches(call, k)) return;
    if (g_fw_wait[0] && dv_eq(call, g_fw_wait)) {
        /* Back from the restart that installed it: what does it run now? */
        int j = find(call);
        if (j >= 0 && (!g_st[j].npub[0] || dv_eq(g_st[j].npub, k))) do_cmd(&g_st[j], "zdiag", 0, "zdiag");
    }
    if (g_key_for[0] && dv_eq(call, g_key_for)) {
        int j = find(call);
        if (j >= 0 && !g_st[j].npub[0]) dv_cpy(g_st[j].npub, k, sizeof g_st[j].npub);
        give_key();
    }
    dv_cpy(g_ids[g_ids_w].call, call, sizeof g_ids[0].call);
    dv_cpy(g_ids[g_ids_w].npub, k, sizeof g_ids[0].npub);
    g_ids_w = (g_ids_w + 1) % 4;
    for (int i = 0; i < g_nst; i++) {
        st_t *s = &g_st[i];
        if (s->rekey_npub[0] && dv_eq(s->rekey_npub, k)) {
            /* The new key announcing itself: follow it (11.10). */
            char was[12];
            dv_cpy(was, s->call, sizeof was);
            dv_cpy(s->call, call, sizeof s->call);
            dv_cpy(s->npub, k, sizeof s->npub);
            s->rekey_npub[0] = 0;
            char line[80] = "Came back as ";
            dv_cat(line, call, sizeof line);
            log_line(was, line);
            set_now(s, line);
            save();
            push_list();
            if (g_sel == i) { push_hub(); screen_open("Station", s->nick[0] ? s->nick : s->call); }
            listen();
            return;
        }
    }
}

/* Heard only while a policy ask is out (listen()): the station's policy or
 * its mail count, as an observation addressed to us. */
/* Whether a policy's owner: list names this phone. By callsign, or by the
 * part of it that comes from the key: a station owned over a cable (or by
 * config.ini's [owners]) knows the key and not the prefix its holder chose,
 * so it names the owner with a derived X3 (XPRS.md 3, 11.9). A suffix match
 * is not proof, and needs none: the station checks every command against
 * the key itself, so a wrong guess costs a 403, never a station. */
static int owner_is_me(const char *owners)
{
    unsigned n = dv_len(g_me);
    if (n < 3) return 0;
    for (const char *p = owners; *p; ) {
        unsigned k = 0;
        while (p[k] && p[k] != ',') k++;
        if (k == n && dv_starts(p, g_me)) return 1;
        if (k == n && p[0] == 'X' && p[1] >= '0' && p[1] <= '9' && g_me[0] == 'X') {
            unsigned j = 2;
            while (j < n && p[j] == g_me[j]) j++;
            if (j == n) return 1;
        }
        p += k;
        if (*p == ',') p++;
    }
    return 0;
}

/* The policy keys in a station's words (an s:policy observation or a
 * cmd:set result, 11.7: what IS), kept as said. */
static void policy_from(st_t *s, const char *row)
{
    char v[48];
    if (pkt_get(row, "owner", v, sizeof v)) dv_cpy(s->pol_owner, v, sizeof s->pol_owner);
    if (pkt_get(row, "use", v, sizeof v)) dv_cpy(s->pol_use, v, sizeof s->pol_use);
    if (pkt_get(row, "first", v, sizeof v)) dv_cpy(s->pol_first, v, sizeof s->pol_first);
    if (pkt_get(row, "serve", v, sizeof v)) dv_cpy(s->pol_serve, v, sizeof s->pol_serve);
    if (pkt_get(row, "room", v, sizeof v)) dv_cpy(s->pol_room, v, sizeof s->pol_room);
    if (pkt_get(row, "pos", v, sizeof v)) {
        dv_cpy(s->pol_pos, v, sizeof s->pol_pos);
        if (dv_eq(v, "-")) s->pol_acc[0] = 0;
        else if (pkt_get(row, "acc", v, sizeof v)) dv_cpy(s->pol_acc, v, sizeof s->pol_acc);
    }
}

static void on_observation(const char *row)
{
    char from[16], v[48], sub[12];
    if (!dv_json(row, "forUs", v, sizeof v) || !dv_eq(v, "true")) return;
    if (!row_get(row, "sig", v, sizeof v) || !dv_eq(v, "verified")) return;
    if (!pkt_get(row, "f", from, sizeof from)) return;
    int i = find(from);
    if (i < 0) return;
    st_t *s = &g_st[i];
    if (!pkt_get(row, "s", sub, sizeof sub)) return;
    if (dv_eq(sub, "policy")) {
        policy_from(s, row);
        /* Who it belongs to, from its own mouth: mine, nobody's, or another's. */
        if (dv_eq(s->pol_owner, "none")) { s->unowned = 1; s->mine = 0; s->theirs = 0; }
        else if (owner_is_me(s->pol_owner)) {
            s->mine = 1; s->unowned = 0; s->theirs = 0;
        } else { s->theirs = 1; s->mine = 0; s->unowned = 0; }
        s->ask_pol = 0;
        if (s->probe) {
            /* Asked because it was heard (discover). Somebody else's is
             * listed too, under Other stations nearby: what it runs can be
             * read by anybody. It is not asked again this session. */
            s->probe = 0;
            if (s->theirs) {
                dv_cpy(g_notmine[g_notmine_w], s->call, sizeof g_notmine[0]);
                g_notmine_w = (g_notmine_w + 1) % 8;
            } else {
                log_line(s->call, s->mine ? "Found: it is yours" : "Found: it is waiting for an owner");
            }
        }
        if (s->mine) key_from_core(s, host_facts(s));
        if (!s->mine) s->asking = 0;          /* nothing more is coming */
        /* The page says who owns it (Owner row); the banner is only for
         * what is happening or what the person has to do. */
        set_now(s, s->unowned && !s->mine ? "Waiting for an owner. Claim it to set it up." : "");
        listen();
        save();
        push_list();
        if (g_sel == i) push_hub();
    } else if (dv_eq(sub, "mail")) {
        if (pkt_get(row, "mail", v, sizeof v)) dv_cpy(s->mail, v, sizeof s->mail);
        if (g_sel == i) push_hub();
    }
}

static void on_result(const char *row)
{
    char from[16], r[8], code[8], m[100], v[16];
    /* The cheap tests first: most answers on the air are somebody else's. */
    if (!dv_json(row, "forUs", v, sizeof v) || !dv_eq(v, "true")) return;
    /* An answer is believed only when it is signed by the key the station
     * is known by (XPRS.md 9.1): the core says whether it is, and anything
     * else could be anybody claiming the station said yes. */
    if (!row_get(row, "sig", v, sizeof v) || !dv_eq(v, "verified")) return;
    pkt_get(row, "f", from, sizeof from);
    if (!pkt_get(row, "r", r, sizeof r) || !pkt_get(row, "code", code, sizeof code)) return;
    pkt_get(row, "m", m, sizeof m);

    /* The owner's API: answered by the station asked, by the ask's id. */
    if (g_api_id[0] && dv_eq(r, g_api_id)) {
        if (dv_eq(from, g_api_call)) api_result(row, code, m);
        return;
    }
    int i = -1;
    for (int j = 0; j < g_nst; j++)
        if (g_st[j].pend_id[0] && dv_eq(g_st[j].pend_id, r)) { i = j; break; }
    if (i < 0) return;                        /* not something we asked */
    st_t *s = &g_st[i];
    /* A repeat of the command gets where the station stands again; an
     * answer that says nothing new is not news. */
    if (s->pend_final && dv_eq(code, "202")) return;
    if (!dv_eq(from, s->call)) {
        /* Only the station, or the station under its new key, answers: the
         * key its 202 named, or, when that was missed, one it announced and
         * the core verified, answering our key command by its r:. */
        char k2[16] = "";
        const char *nk = 0;
        if (s->rekey_npub[0]) {
            dv_call_of(s->rekey_npub, "X3", k2, sizeof k2);
            if (dv_eq(from, k2)) nk = s->rekey_npub;
        }
        static char rk[80];
        if (dv_eq(s->pend_what, "call") && pkt_get(row, "k", rk, sizeof rk) &&
            dv_eq(rk, s->npub)) {
            /* Its new callsign, under the key we already hold (6.4.2). */
            rename_to(i, from);
        } else {
            if (!nk && dv_eq(s->pend_what, "key")) {
                /* Its own key, in the answer (11.10), or one it announced. */
                if (pkt_get(row, "k", rk, sizeof rk) && dv_call_matches(from, rk)) nk = rk;
                for (int j = 0; !nk && j < 4; j++)
                    if (dv_eq(g_ids[j].call, from)) nk = g_ids[j].npub;
            }
            if (!nk) return;
            dv_cpy(s->call, from, sizeof s->call);
            dv_cpy(s->npub, nk, sizeof s->npub);
            s->rekey_npub[0] = 0;
        }
    }
    take_state(s, row);
    s->heard_ms = hal_time_ms();
    char what[8];
    dv_cpy(what, s->pend_what, sizeof what);

    if (dv_eq(code, "202")) {
        char k[80];
        if (dv_eq(what, "key") && pkt_get(row, "k", k, sizeof k)) {
            dv_cpy(s->rekey_npub, k, sizeof s->rekey_npub);
            char nc[16], line[96] = "Restarting under a new identity, ";
            dv_call_of(k, "X3", nc, sizeof nc);
            dv_cat(line, nc, sizeof line);
            dv_cat(line, "...", sizeof line);
            log_line(s->call, line);
            set_now(s, line);
        } else if (dv_eq(what, "wifi")) {
            log_line(s->call, "Joining the network...");
            set_now(s, "Joining the network...");
        } else if (dv_eq(what, "update")) {
            char line[96] = "Updating";
            if (g_latest[0]) { dv_cat(line, " to ", sizeof line); dv_cat(line, g_latest, sizeof line); }
            dv_cat(line, ". It restarts and says how it went in a few minutes.", sizeof line);
            log_line(s->call, line);
            set_now(s, line);
        } else if (dv_eq(what, "call")) {
            char line[80] = "Restarting as ";
            dv_cat(line, s->want_call[0] ? s->want_call : "its derived callsign", sizeof line);
            dv_cat(line, "...", sizeof line);
            log_line(s->call, line);
            set_now(s, line);
        } else {
            log_line(s->call, "Working on it...");
            set_now(s, "Working on it...");
        }
        s->pend_final = 1;
    } else if (dv_eq(code, "200")) {
        if (dv_eq(what, "claim")) {
            s->mine = 1;
            s->unowned = 0;
            s->theirs = 0;
            log_line(s->call, "Claimed. It is yours.");
            set_now(s, "Yours. Put it on your WiFi, or give it a name.");
        } else if (dv_eq(what, "wifi") && s->next_x[0]) {
            /* The name went; now the password. */
            char ts[24], w[DV_PKT_MAX];
            stamp_for(s, ts, sizeof ts);
            int rc = dv_sealed(w, sizeof w, g_me, s->call, ts, s->next_x);
            for (unsigned q = 0; s->next_x[q]; q++) s->next_x[q] = 0;
            done_pending(s);
            if (rc > 0) send_cmd(s, w, "wifi");
            set_now(s, "Sending the password...");
            save(); push_list(); if (g_sel == i) push_hub();
            return;
        } else if (dv_eq(what, "wifi")) {
            char line[80];
            dv_cpy(line, dv_eq(s->wifi, "off") ? "Off the WiFi" : "On the network", sizeof line);
            if (s->ip[0]) { dv_cat(line, " at ", sizeof line); dv_cat(line, s->ip, sizeof line); }
            log_line(s->call, line);
            set_now(s, line);
        } else if (dv_eq(what, "key")) {
            log_line(s->call, "New identity in use.");
            set_now(s, "New identity in use.");
        } else if (dv_eq(what, "call")) {
            char line[80] = "Transmitting as ";
            dv_cat(line, s->call, sizeof line);
            log_line(s->call, line);
            set_now(s, line);
        } else if (dv_eq(what, "update")) {
            char line[64] = "Updated: now XPRS ";
            dv_cat(line, s->fw, sizeof line);
            log_line(s->call, line);
            set_now(s, line);
        } else if (dv_eq(what, "zdiag")) {
            s->asking = 0;
            save_stats(s);
            /* The figures are the answer: no line to say they came. */
            if (dv_starts(s->now, "It may not answer:")) set_now(s, "");
        } else if (dv_eq(what, "zcore")) {
            char line[160] = "Crash: ";
            dv_cat(line, s->crash, sizeof line);
            if (m[0]) { dv_cat(line, " at ", sizeof line); dv_cat(line, m, sizeof line); }
            log_line(s->call, line);
            set_now(s, "Crash report in Answers.");
        } else {
            policy_from(s, row);
            log_line(s->call, "Saved.");
            set_now(s, "Saved.");
            if (dv_eq(g_screen, "Position")) pos_draw(s);
        }
        done_pending(s);
    } else if (dv_eq(code, "206") && dv_eq(what, "zcore")) {
        char line[160] = "Crash, more: ";
        dv_cat(line, m, sizeof line);
        log_line(s->call, line);
        return;
    } else if (dv_eq(code, "408") && !s->pend_408) {
        /* Not newer than the last command it took: say it again, later. The
         * same packet under a new ts: (the same x:, the same secret), and
         * the core signs it again. */
        s->pend_408 = 1;
        char ts[24], w[DV_PKT_MAX];
        stamp_for(s, ts, sizeof ts);
        int rc = dv_pkt_restamp(s->pend, ts, w, sizeof w);
        done_pending(s);
        if (rc > 0) send_cmd(s, w, what);
        s->pend_408 = 1;              /* a second 408 is the clock, said once */
    } else {
        char line[160] = "";
        if (dv_eq(code, "403")) {
            dv_cpy(line, "Refused: ", sizeof line);
            /* A station that refused a claim only for where it came from
             * is still nobody's: say how to claim it, and leave it listed
             * as waiting. */
            int far = dv_eq(what, "claim") && dv_starts(m, "claim it from");
            if (far) {
                char how[200] = "Refused: ";
                dv_cat(how, s->call, sizeof how);
                dv_cat(how, " only takes an owner who is next to it. Join the same WiFi as it, "
                            "or come close with Bluetooth on, and claim again.", sizeof how);
                log_line(s->call, how);
                set_now(s, how);
                done_pending(s);
                save(); push_list(); if (g_sel == i) push_hub();
                return;
            }
            if (dv_eq(what, "claim") || dv_starts(m, "not the owner")) {
                s->theirs = 1; s->unowned = 0; s->mine = 0;
            }
        }
        else if (dv_eq(code, "408")) dv_cpy(line, "Refused as old. Is this phone's clock right? ", sizeof line);
        else if (dv_eq(code, "404")) dv_cpy(line, "Its firmware cannot do that; update it first. ", sizeof line);
        else if (dv_eq(code, "429")) dv_cpy(line, "Busy, try again in a moment. ", sizeof line);
        else if (dv_eq(code, "500") && dv_eq(what, "wifi")) dv_cpy(line, "Could not join: ", sizeof line);
        else if (dv_eq(code, "500") && dv_eq(what, "update")) dv_cpy(line, "The update did not take, it went back to its old firmware: ", sizeof line);
        else { dv_cpy(line, "Refused (", sizeof line); dv_cat(line, code, sizeof line); dv_cat(line, "): ", sizeof line); }
        dv_cat(line, m, sizeof line);
        log_line(s->call, line);
        set_now(s, line);
        if (dv_eq(what, "zdiag")) s->asking = 0;
        done_pending(s);
    }
    save();
    push_list();
    if (g_sel == i) push_hub();
}

/* The core gave up on a command: nothing final came back in 11.4's
 * window, however often it was aired. */
static void on_status(const char *row)
{
    char id[8], state[16];
    if (!dv_json(row, "id", id, sizeof id) || !dv_json(row, "state", state, sizeof state)) return;
    if (api_status(id, state)) return;
    for (int i = 0; i < g_nst; i++) {
        st_t *s = &g_st[i];
        if (!s->pend_id[0] || !dv_eq(s->pend_id, id)) continue;
        const char *line;
        if (dv_eq(state, "unfinished"))
            line = "It took the command but never said how it ended. Read its stats to see where it is.";
        else if (dv_eq(state, "unanswered"))
            line = "No answer in five minutes. Is it still in range, and powered?";
        else
            return;
        log_line(s->call, line);
        set_now(s, line);
        s->asking = 0;
        done_pending(s);
        if (g_sel == i) push_hub();
        return;
    }
}

/* ── Flashing over USB ────────────────────────────────────────────────── */
/* The core owns the cable, the loader, the catalogue and the files
 * (hal_flash_*); this wapp picks, asks, and draws what `core.flash` says.
 *
 *   the list    the boards on the cable lead it. Tap one.
 *   Flash       that board. Opening it identifies the board; when one
 *               published firmware fits, it is chosen without another tap,
 *               and every published firmware is already here (prefetch), so
 *               Install XPRS is ready at once.
 *   Firmware    the catalogue with the website's pictures, the boards that
 *               fit this chip first; tapping one chooses it and goes back.
 *
 * The state is read ONCE per event into the structs below and every screen
 * is drawn from them. Drawing straight off the 8 KB JSON, one scan per
 * field, cost 60 to 200 ms per progress event on the phone, on the isolate
 * the Android session awaits on (performance.md 8.4: a wapp's cost is what
 * it does per event).
 */
typedef struct { char id[64], port[48], product[64], serial[40]; int permitted, native; } fdev_t;
typedef struct {
    char id[24], name[40], family[16], version[16], port[16], local[16], photo[200];
    unsigned mb; unsigned long long local_bytes; int flashable;
} fboard_t;
static struct {
    char phase[16], message[200], error[200], note[120], board[24], part[32];
    int busy, scanning, supported;
    /* The last cable claim (the core writes the owner on the board's
     * console right after the image, XPRS.md 11.9): which station, for
     * whom, whether it took, and its sequence number. */
    char claim_station[12], claim_owner[16];
    int claim_ok;
    unsigned claim_seq;
    unsigned part_index, part_count;
    unsigned long long done, total;
    /* the probed device */
    char pid[64], chip[16], chip_label[16], runs[40], runs_version[24], suggested[24], likely[200];
    unsigned long long flash_bytes;
    fdev_t dev[8]; int ndev;
    fboard_t brd[16]; int nbrd;
    /* What the probed board said on its console when it runs XPRS
     * (device.station): who it is, whose, and how it is set up. Never its
     * key or WiFi password. */
    char st_call[12], st_owner[16], st_name[40], st_ssid[40], st_zone[8];
    int st_answered, st_mine, st_owned, st_wifi, st_hotspot;
    /* The last settings written over the cable, numbered like the claim. */
    char setup_why[160], setup_station[12];
    int setup_ok;
    unsigned setup_seq;
} g_fs;
static char g_flash[12288];      /* the last hal_flash_state answer */
static char g_sobj[640];         /* the probed board's station, while parsing */
static int  g_sub_flash;
static char g_dev[64];           /* the device on the Device screen */
static char g_board[24];         /* the firmware chosen for it */
static char g_fetched[24];       /* the board a download was asked for, once */
static char g_obj[1536];         /* one row while parsing */

static int fields(const char *key, char *out, unsigned cap);

static unsigned long long num_of(const char *json, const char *key)
{
    char v[24] = "";
    unsigned long long n = 0;
    if (dv_json(json, key, v, sizeof v))
        for (const char *p = v; *p >= '0' && *p <= '9'; p++) n = n * 10 + (unsigned)(*p - '0');
    return n;
}

static int bool_of(const char *json, const char *key)
{
    char v[8] = "";
    dv_json(json, key, v, sizeof v);
    return dv_eq(v, "true");
}

/* One read, one parse. */
static void flash_read(void)
{
    int32_t n = hal_flash_state(g_flash, sizeof g_flash - 1);
    if (n < 0 || (unsigned)n >= sizeof g_flash) n = 0;
    g_flash[n] = 0;
    const char *j = g_flash;
    dv_json(j, "phase", g_fs.phase, sizeof g_fs.phase);
    dv_json(j, "message", g_fs.message, sizeof g_fs.message);
    dv_json(j, "error", g_fs.error, sizeof g_fs.error);
    dv_json(j, "catalogNote", g_fs.note, sizeof g_fs.note);
    dv_json(j, "board", g_fs.board, sizeof g_fs.board);
    dv_json(j, "part", g_fs.part, sizeof g_fs.part);
    g_fs.busy = bool_of(j, "busy");
    g_fs.scanning = bool_of(j, "scanning");
    /* Absent (no state yet) reads as supported: the tab says nothing rash. */
    g_fs.supported = !(dv_json(j, "supported", g_obj, 8) && dv_eq(g_obj, "false"));
    g_fs.claim_station[0] = g_fs.claim_owner[0] = 0;
    g_fs.claim_ok = 0;
    g_fs.claim_seq = 0;
    if (dv_json_obj(j, "claim", g_obj, sizeof g_obj)) {
        dv_json(g_obj, "station", g_fs.claim_station, sizeof g_fs.claim_station);
        dv_json(g_obj, "owner", g_fs.claim_owner, sizeof g_fs.claim_owner);
        g_fs.claim_ok = bool_of(g_obj, "ok");
        g_fs.claim_seq = (unsigned)num_of(g_obj, "seq");
    }
    g_fs.setup_ok = 0;
    g_fs.setup_seq = 0;
    g_fs.setup_why[0] = g_fs.setup_station[0] = 0;
    if (dv_json_obj(j, "setup", g_obj, sizeof g_obj)) {
        g_fs.setup_ok = bool_of(g_obj, "ok");
        g_fs.setup_seq = (unsigned)num_of(g_obj, "seq");
        dv_json(g_obj, "why", g_fs.setup_why, sizeof g_fs.setup_why);
        dv_json(g_obj, "station", g_fs.setup_station, sizeof g_fs.setup_station);
    }
    g_fs.part_index = (unsigned)num_of(j, "partIndex");
    g_fs.part_count = (unsigned)num_of(j, "partCount");
    g_fs.done = num_of(j, "done");
    g_fs.total = num_of(j, "total");
    g_fs.ndev = 0;
    for (const char *p = dv_json_arr(j, "devices"); (p = dv_json_next(p, g_obj, sizeof g_obj)) && g_fs.ndev < 8; ) {
        fdev_t *d = &g_fs.dev[g_fs.ndev++];
        dv_json(g_obj, "id", d->id, sizeof d->id);
        dv_json(g_obj, "port", d->port, sizeof d->port);
        dv_json(g_obj, "product", d->product, sizeof d->product);
        d->permitted = bool_of(g_obj, "permitted");
        d->native = bool_of(g_obj, "nativeUsb");
        dv_json(g_obj, "serial", d->serial, sizeof d->serial);
    }
    g_fs.nbrd = 0;
    for (const char *p = dv_json_arr(j, "boards"); (p = dv_json_next(p, g_obj, sizeof g_obj)) && g_fs.nbrd < 16; ) {
        fboard_t *b = &g_fs.brd[g_fs.nbrd++];
        dv_json(g_obj, "id", b->id, sizeof b->id);
        dv_json(g_obj, "name", b->name, sizeof b->name);
        dv_json(g_obj, "family", b->family, sizeof b->family);
        dv_json(g_obj, "version", b->version, sizeof b->version);
        dv_json(g_obj, "port", b->port, sizeof b->port);
        dv_json(g_obj, "local", b->local, sizeof b->local);
        dv_json(g_obj, "photo", b->photo, sizeof b->photo);
        b->mb = (unsigned)num_of(g_obj, "flashMb");
        b->local_bytes = num_of(g_obj, "localBytes");
        b->flashable = bool_of(g_obj, "flashable");
        if (b->flashable && dv_ver_cmp(b->version, g_latest) > 0) dv_cpy(g_latest, b->version, sizeof g_latest);
    }
    g_fs.pid[0] = g_fs.chip[0] = g_fs.chip_label[0] = g_fs.runs[0] = g_fs.runs_version[0] = 0;
    g_fs.suggested[0] = g_fs.likely[0] = 0;
    g_fs.flash_bytes = 0;
    if (dv_json_obj(j, "device", g_obj, sizeof g_obj)) {
        dv_json(g_obj, "id", g_fs.pid, sizeof g_fs.pid);
        dv_json(g_obj, "chip", g_fs.chip, sizeof g_fs.chip);
        dv_json(g_obj, "chipLabel", g_fs.chip_label, sizeof g_fs.chip_label);
        dv_json(g_obj, "runs", g_fs.runs, sizeof g_fs.runs);
        dv_json(g_obj, "runsVersion", g_fs.runs_version, sizeof g_fs.runs_version);
        dv_json(g_obj, "suggested", g_fs.suggested, sizeof g_fs.suggested);
        dv_json(g_obj, "likely", g_fs.likely, sizeof g_fs.likely);
        g_fs.flash_bytes = num_of(g_obj, "flashBytes");
    }
    g_fs.st_call[0] = g_fs.st_owner[0] = g_fs.st_name[0] = g_fs.st_ssid[0] = g_fs.st_zone[0] = 0;
    g_fs.st_answered = g_fs.st_mine = g_fs.st_owned = g_fs.st_wifi = g_fs.st_hotspot = 0;
    if (g_fs.pid[0] && dv_json_obj(g_obj, "station", g_sobj, sizeof g_sobj)) {
        dv_json(g_sobj, "station", g_fs.st_call, sizeof g_fs.st_call);
        dv_json(g_sobj, "ownerCall", g_fs.st_owner, sizeof g_fs.st_owner);
        dv_json(g_sobj, "name", g_fs.st_name, sizeof g_fs.st_name);
        dv_json(g_sobj, "ssid", g_fs.st_ssid, sizeof g_fs.st_ssid);
        dv_json(g_sobj, "zone", g_fs.st_zone, sizeof g_fs.st_zone);
        g_fs.st_answered = bool_of(g_sobj, "answered");
        g_fs.st_mine = bool_of(g_sobj, "mine");
        g_fs.st_owned = bool_of(g_sobj, "owned");
        g_fs.st_wifi = bool_of(g_sobj, "wifi");
        g_fs.st_hotspot = bool_of(g_sobj, "hotspot");
    }
}

static int phase_is(const char *what) { return dv_eq(g_fs.phase, what); }

static const fdev_t *dev_of(const char *id)
{
    for (int i = 0; i < g_fs.ndev; i++) if (dv_eq(g_fs.dev[i].id, id)) return &g_fs.dev[i];
    return 0;
}

static const fboard_t *board_of(const char *id)
{
    for (int i = 0; i < g_fs.nbrd; i++) if (dv_eq(g_fs.brd[i].id, id)) return &g_fs.brd[i];
    return 0;
}

/* ── What machine a station is ────────────────────────────────────────
 * XPRS.md 15.5: a station's own observation says it in kind:, a board by
 * its catalogue name (heltec-v3), the XPRS program by android, ios, linux,
 * windows, macos or server; the core hands it over as `machine`. A board
 * on older firmware has not said: then what its owner's zdiag or Update
 * page named, and for this device what the host runs on. "" when nothing
 * is known; nothing is guessed from a callsign. */
static void st_board(const st_t *s, char *out, unsigned cap);
static void machine_of(const st_t *s, int have, char *out, unsigned cap)
{
    out[0] = 0;
    if (have) dv_json(g_host, "machine", out, cap);
    if (!out[0]) st_board(s, out, cap);
    if (!out[0] && is_this_device(s)) {
        char pf[24];
        uint32_t n = hal_platform(pf, sizeof pf - 1);
        pf[n < sizeof pf ? n : 0] = 0;
        if (dv_eq(pf, "android")) dv_cpy(out, "android", cap);
        else if (dv_eq(pf, "linux-desktop")) dv_cpy(out, "linux", cap);
        else if (dv_eq(pf, "linux-cli")) dv_cpy(out, "server", cap);
        else if (pf[0] && !dv_eq(pf, "esp32")) dv_cpy(out, pf, cap);
    }
}

/* Its name for a person: the catalogue's for a board, plain words for
 * the program's, else the word as it came. */
static void machine_words(const char *m, char *out, unsigned cap)
{
    const fboard_t *b = board_of(m);
    if (b && b->name[0]) { dv_cpy(out, b->name, cap); return; }
    dv_cpy(out, dv_eq(m, "android") ? "Android phone"
              : dv_eq(m, "ios") ? "iPhone"
              : dv_eq(m, "linux") ? "Linux computer"
              : dv_eq(m, "windows") ? "Windows computer"
              : dv_eq(m, "macos") ? "Mac"
              : dv_eq(m, "server") ? "XPRS server"
              : m, cap);
}

/* The board's picture from the catalogue, "" for anything else. */
static const char *machine_picture(const char *m)
{
    const fboard_t *b = m[0] ? board_of(m) : 0;
    return b ? b->photo : "";
}

/* A machine with no picture gets the icon of what it is. */
static const char *machine_icon(const char *m)
{
    if (dv_eq(m, "android") || dv_eq(m, "ios")) return "smartphone";
    if (dv_eq(m, "linux") || dv_eq(m, "windows") || dv_eq(m, "macos")) return "computer";
    if (dv_eq(m, "server")) return "dns";
    return "";
}

/* The road a relayed station's newest packet took, from the core's
 * `route` in g_host: one leg per station from here outwards, each with the
 * network it used ("" when that carrier never said). */
#define ROUTE_MAX 6
static int route_read(char calls[][16], char overs[][16], char machs[][24])
{
    char leg[160];
    int k = 0;
    const char *p = dv_json_arr(g_host, "route");
    while (p && k < ROUTE_MAX && (p = dv_json_next(p, leg, sizeof leg))) {
        dv_json(leg, "call", calls[k], 16);
        dv_json(leg, "over", overs[k], 16);
        dv_json(leg, "machine", machs[k], 24);
        for (char *c = overs[k]; *c; c++) if (*c >= 'A' && *c <= 'Z') *c = (char)(*c + 32);
        k++;
    }
    return k;
}

/* "through X3PTZM over WiFi network, then LoRa radio". 0 when the core
 * gave no road (an older core), and the row says what it can. */
static int route_words(char *out, unsigned cap)
{
    char calls[ROUTE_MAX][16], overs[ROUTE_MAX][16], machs[ROUTE_MAX][24];
    int k = route_read(calls, overs, machs);
    if (k < 2) return 0;
    dv_cpy(out, "through ", cap);
    for (int i = 0; i < k - 1; i++) {
        if (i) dv_cat(out, ", ", cap);
        dv_cat(out, calls[i], cap);
        if (overs[i][0]) { dv_cat(out, " over ", cap); dv_cat(out, bearer_name(overs[i]), cap); }
    }
    dv_cat(out, ", then ", cap);
    dv_cat(out, overs[k - 1][0] ? bearer_name(overs[k - 1]) : "a network it did not say", cap);
    return 1;
}

/* The same road on the station's page, a row per leg: who, what machine,
 * over which network. */
static void route_rows(void)
{
    char calls[ROUTE_MAX][16], overs[ROUTE_MAX][16], machs[ROUTE_MAX][24];
    int k = route_read(calls, overs, machs);
    if (k < 2) return;
    det_section("The road here");
    for (int i = 0; i < k; i++) {
        char who[96], mw[48];
        who[0] = 0;
        if (i == 0) dv_cpy(who, "This device to ", sizeof who);
        else { dv_cpy(who, calls[i - 1], sizeof who); dv_cat(who, " to ", sizeof who); }
        dv_cat(who, calls[i], sizeof who);
        if (machs[i][0]) {
            machine_words(machs[i], mw, sizeof mw);
            dv_cat(who, " (", sizeof who); dv_cat(who, mw, sizeof who); dv_cat(who, ")", sizeof who);
        }
        det_row(who, overs[i][0] ? bearer_name(overs[i]) : "not said");
    }
}

static void fw_board_key(const st_t *s, char *k, unsigned cap);
/* Which board a station is: what it said (zb:), else what its owner chose
 * on the Update page. "" when neither. */
static void st_board(const st_t *s, char *out, unsigned cap)
{
    if (s->board[0]) { dv_cpy(out, s->board, cap); return; }
    char k[24];
    fw_board_key(s, k, sizeof k);
    int32_t n = hal_kv_get(k, dv_len(k), out, cap - 1);
    out[n > 0 ? n : 0] = 0;
}

static int st_nrf(const st_t *s)
{
    char b[24];
    st_board(s, b, sizeof b);
    const fboard_t *fb = b[0] ? board_of(b) : 0;
    return fb && dv_eq(fb->family, "nrf52");
}

/* ── Firmware over the air: the roads to a station ─────────────────────
 * firmware/docs/update-carriers.md. A station behind on firmware is
 * updated by one of three roads, and this page offers those that apply:
 * it fetches the image itself (an ESP32 with a network: cmd:update ver:);
 * this phone sends it over Bluetooth (a station in reach); this phone
 * sends it through one of the owner's stations, which relays it over XPRS
 * LoRa (a station on a tower; the relay stores nothing). The
 * bytes, signatures and transfer are the core's (hal_fwup_*); this half
 * chooses, asks and draws what `core.fwup` says. Stations do not announce
 * their board, so the owner names it once and it is kept per station. */
static int  g_sub_fwup;
static char g_fw_for[12];          /* the station the transfer is for */

static void fw_board_key(const st_t *s, char *k, unsigned cap)
{
    dv_cpy(k, "fwb.", cap);
    dv_cat(k, s->call, cap);
}

/* The owner's own stations that could carry it: theirs, a board, a LoRa
 * radio, not the station itself. */
static void fw_relays(const st_t *s, char *list, unsigned cap, char *first, unsigned fcap)
{
    list[0] = 0;
    first[0] = 0;
    for (int i = 0; i < g_nst; i++) {
        const st_t *c = &g_st[i];
        if (!c->mine || c->soft || !c->lora[0] || dv_eq(c->call, s->call)) continue;
        if (!first[0]) dv_cpy(first, c->call, fcap);
        if (list[0]) dv_cat(list, ", ", cap);
        dv_cat(list, c->call, cap);
    }
}

static void fw_draw(const st_t *s)
{
    char fw[24], b[24] = "", list[120], first[12], v[200];
    fw_of(s, host_facts(s), fw, sizeof fw);
    fields("fw_board", b, sizeof b);
    const fboard_t *fb = b[0] ? board_of(b) : 0;
    det_begin("fw_now");
    det_row("Runs", fw[0] ? fw : "not said yet");
    if (fb && fb->version[0]) det_row("Newest published", fb->version);
    else if (g_latest[0]) det_row("Newest published", g_latest);
    fw_relays(s, list, sizeof list, first, sizeof first);
    det_row("Your stations with LoRa", list[0] ? list : "none heard here");
    if (g_fwup[0] && dv_eq(g_fw_for, s->call)) {
        char phase[16] = "", msg[200] = "", sub[1024] = "";
        dv_json(g_fwup, "message", msg, sizeof msg);
        if (dv_json_obj(g_fwup, "carry", sub, sizeof sub) <= 0 &&
            dv_json_obj(g_fwup, "send", sub, sizeof sub) <= 0) sub[0] = 0;
        if (sub[0]) {
            dv_json(sub, "phase", phase, sizeof phase);
            dv_json(sub, "message", msg, sizeof msg);
        } else {
            dv_json(g_fwup, "phase", phase, sizeof phase);
        }
        if (msg[0]) det_row("Now", msg);
        char d[12] = "", t[12] = "", miss[12] = "", air[12] = "", bud[12] = "", end[12] = "";
        if (sub[0]) {
            dv_json(sub, "done", d, sizeof d);
            dv_json(sub, "total", t, sizeof t);
            dv_json(sub, "missing", miss, sizeof miss);
            dv_json(sub, "air", air, sizeof air);
            dv_json(sub, "budget", bud, sizeof bud);
            dv_json(sub, "end", end, sizeof end);
        }
        if (t[0] && !dv_eq(t, "0")) {
            dv_cpy(v, d, sizeof v); dv_cat(v, " of ", sizeof v); dv_cat(v, t, sizeof v);
            dv_cat(v, " pieces", sizeof v);
            if (miss[0] && !dv_eq(miss, "0")) { dv_cat(v, ", ", sizeof v); dv_cat(v, miss, sizeof v); dv_cat(v, " to send again", sizeof v); }
            det_row("Progress", v);
        }
        if (bud[0] && !dv_eq(bud, "0")) {
            dv_cpy(v, air, sizeof v); dv_cat(v, " s of the ", sizeof v); dv_cat(v, bud, sizeof v);
            dv_cat(v, " s it may spend this hour", sizeof v);
            det_row("Airtime", v);
        }
        if (end[0]) det_row("Expected end", end);
        int running = !(dv_eq(phase, "done") || dv_eq(phase, "failed") || dv_eq(phase, "cancelled") || !phase[0]);
        flag_hidden("fw_stop", !running);
        flag_hidden("fw_resume", running || !(dv_eq(phase, "failed") || dv_eq(phase, "cancelled")));
    } else {
        flag_hidden("fw_stop", 1);
        flag_hidden("fw_resume", 1);
    }
    det_end();
    flag_hidden("fw_route", !first[0]);
    /* An nRF52 station has no network to fetch an image with. */
    flag_hidden("fw_self", st_nrf(s));
}

static void on_fwup(void)
{
    int32_t n = hal_fwup_state(g_fwup, sizeof g_fwup - 1);
    g_fwup[n > 0 ? n : 0] = 0;
    char target[12] = "", msg[200] = "", sub[1024] = "", phase[16] = "";
    dv_json(g_fwup, "target", target, sizeof target);
    if (!target[0]) return;
    dv_cpy(g_fw_for, target, sizeof g_fw_for);
    int i = find(target);
    if (i < 0) return;
    st_t *s = &g_st[i];
    if (dv_json_obj(g_fwup, "carry", sub, sizeof sub) <= 0 &&
        dv_json_obj(g_fwup, "send", sub, sizeof sub) <= 0) sub[0] = 0;
    dv_json(sub[0] ? sub : g_fwup, "message", msg, sizeof msg);
    dv_json(sub[0] ? sub : g_fwup, "phase", phase, sizeof phase);
    if (msg[0]) set_now(s, msg);
    if (dv_eq(phase, "done") || dv_eq(phase, "failed")) log_line(s->call, msg);
    if (dv_eq(phase, "done") && !dv_eq(g_fw_wait, s->call)) {
        dv_cpy(g_fw_wait, s->call, sizeof g_fw_wait);
        listen();
    }
    if (g_sel == i && dv_eq(g_screen, "Update")) fw_draw(s);
}

/* Ask the core for a transfer: [via] "ble", or "route" -- this phone sends
 * the image, and the station picked in fw_relay relays it over LoRa
 * (update-carriers.md 4: the relays only forward). */
static void fw_start(st_t *s, const char *via, int resume)
{
    char b[24] = "", ch[12] = "", relay[16] = "", k[24];
    fields("fw_board", b, sizeof b);
    fields("fw_channel", ch, sizeof ch);
    fields("fw_relay", relay, sizeof relay);
    if (!s->mine) { log_line(s->call, "Only its owner can update it"); return; }
    if (!b[0]) { log_line(s->call, "Which board is it? Choose it above first."); return; }
    fw_board_key(s, k, sizeof k);
    kv_put(k, b);
    char list[120], first[12];
    fw_relays(s, list, sizeof list, first, sizeof first);
    if (dv_eq(via, "route") && !relay[0]) dv_cpy(relay, first, sizeof relay);
    if (dv_eq(via, "route") && !relay[0]) {
        log_line(s->call, "None of your stations with LoRa is heard here to relay it.");
        return;
    }
    char j[400] = "{\"target\":\"";
    dv_cat(j, s->call, sizeof j);
    dv_cat(j, "\",\"board\":\"", sizeof j);
    dv_cat(j, b, sizeof j);
    dv_cat(j, "\",\"channel\":\"", sizeof j);
    dv_cat(j, ch[0] ? ch : "stable", sizeof j);
    dv_cat(j, "\",\"via\":\"", sizeof j);
    dv_cat(j, via, sizeof j);
    for (unsigned x = 0; relay[x]; x++)
        if (relay[x] >= 'a' && relay[x] <= 'z') relay[x] = (char)(relay[x] - 32);
    /* The route is the one relay; it is a LoRa station, so it moves to the
     * transfer channel with the target. Every station's LoRa firmware updates
     * on that channel: the target is always asked to move, there is no
     * choice to make. */
    dv_cat(j, "\",\"relay\":\"", sizeof j);
    dv_cat(j, relay, sizeof j);
    dv_cat(j, "\",\"leaseVia\":\"", sizeof j);
    dv_cat(j, relay, sizeof j);
    dv_cat(j, "\",\"lease\":true,\"resume\":", sizeof j);
    dv_cat(j, resume ? "true" : "false", sizeof j);
    dv_cat(j, "}", sizeof j);
    sub(&g_sub_fwup, 1, "core.fwup");
    dv_cpy(g_fw_for, s->call, sizeof g_fw_for);
    if (hal_fwup_start(j, dv_len(j)) != 1) {
        on_fwup();
        log_line(s->call, "An update is already running: stop it first.");
        return;
    }
    char line[160];
    if (dv_eq(via, "route")) {
        dv_cpy(line, "Sending it the new firmware through ", sizeof line);
        dv_cat(line, relay, sizeof line);
        dv_cat(line, " (Bluetooth, then LoRa)...", sizeof line);
    } else {
        dv_cpy(line, "Sending it the new firmware from this phone over Bluetooth...", sizeof line);
    }
    set_now(s, line);
    log_line(s->call, line);
    fw_draw(s);
}


/* done/total as "0.41" for a tile's progress. */
static void frac_words(char *out, unsigned cap)
{
    unsigned pc = g_fs.total ? (unsigned)(g_fs.done * 100 / g_fs.total) : 0;
    if (pc > 100) pc = 100;
    dv_cpy(out, pc >= 100 ? "1" : pc < 10 ? "0.0" : "0.", cap);
    if (pc < 100) dv_cat_u(out, pc, cap);
}


/* "ESP32S3, 16 MB, v0.4.0" for a board. */
static void board_words(const fboard_t *b, char *sub, unsigned cap)
{
    dv_cpy(sub, b->family, cap);
    for (char *p = sub; *p; p++) *p = dv_up(*p);
    if (b->mb) { dv_cat(sub, ", ", cap); dv_cat_u(sub, b->mb, cap); dv_cat(sub, " MB", cap); }
    /* The newer of what the catalogue names and what is downloaded: the
     * image's own manifest is the truth when a release left the catalogue
     * behind. */
    const char *v = b->local[0] && dv_ver_cmp(b->local, b->version) > 0 ? b->local : b->version;
    if (v[0]) { dv_cat(sub, ", XPRS ", cap); dv_cat(sub, v, cap); }
}

/* The probe's facts are about g_dev. */
static int probed(void) { return g_dev[0] && dv_eq(g_fs.pid, g_dev); }

/* Is [id] among the ids the probe said fit? */
static int fits(const char *id)
{
    for (const char *p = g_fs.likely; *p; ) {
        const char *q = p;
        while (*q && *q != ' ') q++;
        /* The length test makes fw_starts an exact-word match. */
        if ((unsigned)(q - p) == dv_len(id) && dv_starts(p, id)) return 1;
        p = *q ? q + 1 : q;
    }
    return 0;
}

/* "ttyACM0" or "001/002": the part of a port a person can match to a cable. */
static const char *port_short(const char *port)
{
    return dv_starts(port, "/dev/bus/usb/") ? port + 13 : dv_starts(port, "/dev/") ? port + 5 : port;
}

/* The board a device is, as far as anyone knows: the firmware chosen for
 * it, else the probe's one clear match. */
static const fboard_t *board_for(const fdev_t *d)
{
    if (!d) return 0;
    if (dv_eq(d->id, g_dev) && g_board[0]) return board_of(g_board);
    if (dv_eq(d->id, g_fs.pid) && g_fs.suggested[0]) return board_of(g_fs.suggested);
    return 0;
}

/* Whether the probe found XPRS on it: the image's project name says so
 * (esp32c3_xprs, tdongle_xprs). */
static int runs_xprs(void)
{
    for (const char *p = g_fs.runs; *p; p++) if (dv_starts(p, "xprs")) return 1;
    return 0;
}

/* "Runs XPRS 0.5.1", "Runs other firmware", "No firmware read yet". */
static void runs_words(char *out, unsigned cap)
{
    if (!g_fs.runs[0]) { dv_cpy(out, "no XPRS on it yet", cap); return; }
    if (runs_xprs()) {
        dv_cpy(out, "XPRS", cap);
        if (g_fs.runs_version[0]) { dv_cat(out, " ", cap); dv_cat(out, g_fs.runs_version, cap); }
        return;
    }
    dv_cpy(out, "other firmware (", cap);
    dv_cat(out, g_fs.runs, cap);
    dv_cat(out, ")", cap);
}

/* What each board on the cable turned out to be, kept for the session so
 * the list can say "X3SQS6, yours, XPRS 0.6.0" without asking again: asking
 * is a probe, and a probe restarts the board. */
typedef struct {
    char id[64], call[12], board[24], fw[24], owner[16];
    int mine, owned, xprs;
} fcab_t;
static fcab_t g_cab[4];

static fcab_t *cab_of(const char *id, int make)
{
    for (int i = 0; i < 4; i++) if (g_cab[i].id[0] && dv_eq(g_cab[i].id, id)) return &g_cab[i];
    if (!make) return 0;
    for (int i = 0; i < 4; i++) if (!g_cab[i].id[0]) { dv_cpy(g_cab[i].id, id, sizeof g_cab[i].id); return &g_cab[i]; }
    fcab_t *c = &g_cab[0];
    for (int i = 0; i < 3; i++) g_cab[i] = g_cab[i + 1];
    c = &g_cab[3];
    c->call[0] = c->board[0] = c->fw[0] = c->owner[0] = 0;
    dv_cpy(c->id, id, sizeof c->id);
    return c;
}

/* What a board was, kept by its USB serial number ("cab.<serial>"), so
 * the next visit names it without restarting it to ask. A board with no
 * serial (an adapter) is only kept for the session. */
static void cab_key(const fdev_t *d, char *k, unsigned cap)
{
    k[0] = 0;
    if (!d || !d->serial[0]) return;
    dv_cpy(k, "cab.", cap);
    dv_cat(k, d->serial, cap);
}

static void cab_save(const fcab_t *c)
{
    char k[48], v[120] = "";
    cab_key(dev_of(c->id), k, sizeof k);
    if (!k[0]) return;
    dv_cat(v, c->call, sizeof v); dv_cat(v, "|", sizeof v);
    dv_cat(v, c->board, sizeof v); dv_cat(v, "|", sizeof v);
    dv_cat(v, c->fw, sizeof v); dv_cat(v, "|", sizeof v);
    dv_cat(v, c->owner, sizeof v); dv_cat(v, "|", sizeof v);
    dv_cat(v, c->xprs ? "x" : "-", sizeof v);
    dv_cat(v, c->mine ? "m" : "-", sizeof v);
    dv_cat(v, c->owned ? "o" : "-", sizeof v);
    char was[120];
    uint32_t n = hal_kv_get(k, dv_len(k), was, sizeof was - 1);
    if (n < sizeof was) { was[n] = 0; if (dv_eq(was, v)) return; }
    kv_put(k, v);
}

/* The board on [d] as an earlier visit left it, or 0. */
static fcab_t *cab_recall(const fdev_t *d)
{
    fcab_t *c = cab_of(d->id, 0);
    if (c) return c;
    char k[48], v[120];
    cab_key(d, k, sizeof k);
    if (!k[0]) return 0;
    uint32_t n = hal_kv_get(k, dv_len(k), v, sizeof v - 1);
    if (n == 0 || n >= sizeof v) return 0;
    v[n] = 0;
    char part[5][24];
    unsigned f = 0, j = 0;
    for (const char *p = v; *p && f < 5; p++) {
        if (*p == '|') { part[f][j] = 0; f++; j = 0; continue; }
        if (j < sizeof part[0] - 1) part[f][j++] = *p;
    }
    if (f < 4) return 0;
    part[f][j] = 0;
    c = cab_of(d->id, 1);
    dv_cpy(c->call, part[0], sizeof c->call);
    dv_cpy(c->board, part[1], sizeof c->board);
    dv_cpy(c->fw, part[2], sizeof c->fw);
    dv_cpy(c->owner, part[3], sizeof c->owner);
    c->xprs = part[4][0] == 'x';
    c->mine = part[4][0] && part[4][1] == 'm';
    c->owned = part[4][0] && part[4][1] && part[4][2] == 'o';
    return c;
}

/* After a probe: remember what it found. */
static void cab_learn(void)
{
    if (!g_fs.pid[0] || !g_fs.chip[0]) return;
    fcab_t *c = cab_of(g_fs.pid, 1);
    c->xprs = runs_xprs();
    dv_cpy(c->fw, c->xprs ? g_fs.runs_version : "", sizeof c->fw);
    dv_cpy(c->board, g_board[0] && dv_eq(g_dev, g_fs.pid) ? g_board : g_fs.suggested, sizeof c->board);
    if (g_fs.st_answered) {
        dv_cpy(c->call, g_fs.st_call, sizeof c->call);
        dv_cpy(c->owner, g_fs.st_owner, sizeof c->owner);
        c->mine = g_fs.st_mine;
        c->owned = g_fs.st_owned;
    } else if (!c->xprs) {
        c->call[0] = c->owner[0] = 0;
        c->mine = c->owned = 0;
    }
    cab_save(c);
}

/* A board plugged in that nobody here has seen: identify it once, on its
 * own, so the list says what is on the cable without a tap. Only while
 * the list is what is on screen (a probe is about one board and the page
 * of another must not change under the person), only a board this device
 * may open without asking (Android asks the person per device), and once a
 * session per board, so one that does not answer is not restarted again
 * and again. */
static char g_auto[4][64];
static int  g_nauto;

static int auto_identify(void)
{
    if (g_fs.busy || g_screen[0]) return 0;
    for (int i = 0; i < g_fs.ndev; i++) {
        const fdev_t *d = &g_fs.dev[i];
        /* Only an ESP32 on its own USB: a board behind a serial adapter
         * may be anybody's project (a Meshtastic node, a radio), and a
         * probe restarts it. Those are identified when tapped. */
        if (!d->permitted || !d->native) continue;
        /* Known already, unless it runs XPRS and never said who it is. */
        const fcab_t *c = cab_recall(d);
        if (c && !(c->xprs && !c->call[0])) continue;
        int tried = 0;
        for (int j = 0; j < g_nauto; j++) if (dv_eq(g_auto[j], d->id)) tried = 1;
        if (tried || g_nauto >= 4) continue;
        dv_cpy(g_auto[g_nauto++], d->id, sizeof g_auto[0]);
        return hal_flash_probe(d->id, dv_len(d->id));
    }
    return 0;
}

/* Is [call] the station on a cable here? */
static int on_cable(const char *call)
{
    if (!call || !call[0]) return 0;
    for (int i = 0; i < 4; i++)
        if (g_cab[i].id[0] && dv_eq(g_cab[i].call, call) && dev_of(g_cab[i].id)) return 1;
    return 0;
}

static void list_cable(int *any)
{
    int first = 1;
    for (int i = 0; i < g_fs.ndev; i++) {
        const fdev_t *d = &g_fs.dev[i];
        if (first) {
            if (*any) dv_cat(g_out, ",", sizeof g_out);
            dv_cat(g_out, "{\"title\":\"Connected by cable\",\"items\":[", sizeof g_out);
            *any = 1;
        }
        const fcab_t *c = cab_recall(d);
        const fboard_t *b = board_for(d);
        if (!b && c && c->board[0]) b = board_of(c->board);
        char title[64], sub[160] = "", tags[160] = "";
        /* Its name, once anybody knows it: the station first, the board
         * otherwise. */
        if (c && c->call[0]) dv_cpy(title, c->call, sizeof title);
        else if (b) dv_cpy(title, b->name, sizeof title);
        else dv_cpy(title, d->native ? "ESP32 board" : "Board on a USB adapter", sizeof title);
        if (c && c->call[0] && b) { dv_cpy(sub, b->name, sizeof sub); dv_cat(sub, " · ", sizeof sub); }
        if (!c) {
            dv_cat(sub, dv_eq(g_fs.pid, d->id) && g_fs.busy ? "Asking it what it is..." : "Tap to see what it is", sizeof sub);
        } else if (!c->xprs) {
            dv_cat(sub, "No XPRS on it yet · tap to install", sizeof sub);
        } else {
            dv_cat(sub, "XPRS ", sizeof sub);
            dv_cat(sub, c->fw[0] ? c->fw : "?", sizeof sub);
            if (c->call[0]) {
                dv_cat(sub, c->mine ? " · yours" : !c->owned ? " · nobody's yet" : " · ", sizeof sub);
                if (c->owned && !c->mine) { dv_cat(sub, c->owner[0] ? c->owner : "somebody else", sizeof sub); dv_cat(sub, "'s", sizeof sub); }
            }
        }
        if (c && c->xprs && behind(c->fw)) tag(tags, sizeof tags, "", "update available");
        tag(tags, sizeof tags, "USB ", port_short(d->port));
        if (!d->permitted) tag(tags, sizeof tags, "", "asks first");
        item_full(d->id, title, sub, tags, 0, b && b->photo[0] ? "" : "usb", b ? b->photo : "", &first);
    }
    if (!first) dv_cat(g_out, "]}", sizeof g_out);
}

/* Nothing on the cable: say once, at the bottom, how a board gets here. */
static void list_cable_help(int *any)
{
    if (g_fs.ndev) return;
    int first = 1;
    if (*any) dv_cat(g_out, ",", sizeof g_out);
    *any = 1;
    dv_cat(g_out, "{\"title\":\"Install XPRS on a new board\",\"items\":[", sizeof g_out);
    if (g_fs.supported)
        item_full("_cable", "Connect a board with a USB cable",
                  "It shows up here. On a phone, use a USB OTG adapter.", "", 0, "usb", "", &first);
    else
        item_full("_cable", "This device cannot flash over USB",
                  "Use a phone or a computer with a USB port.", "", 1, "usb", "", &first);
    dv_cat(g_out, "]}", sizeof g_out);
}

/* Advanced options shown, and settings erased on the next write. */
static int  g_adv, g_wipe;

/* The station the probe found on g_dev, when it runs XPRS and said who it
 * is on its console. */
static int known_station(void) { return probed() && runs_xprs() && g_fs.st_answered && g_fs.st_call[0]; }

/* What the board page is called: the station once it said who it is, the
 * board once the probe knows it. */
static const char *flash_title(void)
{
    if (known_station()) return g_fs.st_name[0] ? g_fs.st_name : g_fs.st_call;
    {
        const fcab_t *c = g_dev[0] ? cab_of(g_dev, 0) : 0;
        if (c && c->call[0] && !probed()) return c->call;
    }
    const fboard_t *b = g_board[0] ? board_of(g_board) : 0;
    if (!b && probed() && g_fs.suggested[0]) b = board_of(g_fs.suggested);
    return b ? b->name : "Board on the cable";
}

/* The Set it up fields hold what the board has, filled once per probe (or
 * per settings written), so what the person typed is not overwritten by
 * the next progress event. The key says which board and which answer the
 * fields were filled from. */
static char g_filled[80];

static void fill_setup(void)
{
    char k[80] = "";
    dv_cat(k, g_fs.pid, sizeof k);
    dv_cat(k, "|", sizeof k);
    dv_cat(k, g_fs.st_call, sizeof k);
    dv_cat(k, "|", sizeof k);
    dv_cat_u(k, g_fs.setup_seq, sizeof k);
    if (dv_eq(k, g_filled)) return;
    dv_cpy(g_filled, k, sizeof g_filled);
    int st = known_station();
    field_set("fl_nick", st ? g_fs.st_name : "");
    field_set("fl_ssid", st ? g_fs.st_ssid : "");
    field_set("fl_pass", "");
    field_set("fl_zone", st && g_fs.st_zone[0] ? g_fs.st_zone : "auto");
    field_set("fl_ap", st && !g_fs.st_hotspot ? "off" : "on");
}

static void push_device(void)
{
    if (!g_dev[0]) return;
    const fdev_t *d = dev_of(g_dev);
    int have = probed();
    const fboard_t *b = g_board[0] ? board_of(g_board) : 0;
    int mine = b && dv_eq(g_fs.board, g_board);
    int fetching = mine && phase_is("fetching");
    int writing = mine && (phase_is("writing") || phase_is("verifying"));
    int setting = phase_is("configuring") || phase_is("claiming");
    /* The app keeps every published image at hand and fetches them in the
     * background: that download is another board's, not this page's news. */
    const char *this_id = b ? b->id : g_fs.suggested;
    int elsewhere = g_fs.busy && phase_is("fetching") && g_fs.board[0] && !dv_eq(g_fs.board, this_id);
    int station = known_station();
    int xprs = have && runs_xprs();
    /* A finished download is what gets flashed, whatever version the
     * catalogue names: the image's own manifest is the truth, and a catalogue
     * a release left behind must not hide Install behind "Downloading". */
    int ready = b && b->local[0] && !fetching;
    int old = xprs && (behind(g_fs.runs_version) || (ready && dv_ver_cmp(g_fs.runs_version, b->local) < 0));
    int nfit = 0;
    if (have) {
        for (const char *p = g_fs.likely; *p; p++) if (*p == ' ') nfit++;
        if (g_fs.likely[0]) nfit++;
    }

    char now[240] = "";
    if (g_fs.busy && !elsewhere) dv_cpy(now, g_fs.message, sizeof now);
    else if (g_fs.error[0]) dv_cpy(now, g_fs.error, sizeof now);
    else if (phase_is("done") && g_fs.message[0]) dv_cpy(now, g_fs.message, sizeof now);
    else if (!d) dv_cpy(now, "Unplugged. Plug it back in to go on.", sizeof now);
    else if (!have && !g_board[0]) {
        const fcab_t *c = cab_of(g_dev, 0);
        if (c && c->call[0]) { dv_cpy(now, "Asking ", sizeof now); dv_cat(now, c->call, sizeof now); dv_cat(now, " how it is set up (it restarts for a moment)...", sizeof now); }
        else dv_cpy(now, "Identifying the board (it restarts for a moment)...", sizeof now);
    }
    else if (station) {
        dv_cpy(now, g_fs.st_call, sizeof now);
        if (g_fs.st_mine) dv_cat(now, " is yours", sizeof now);
        else if (!g_fs.st_owned) dv_cat(now, " belongs to nobody yet", sizeof now);
        else { dv_cat(now, " belongs to ", sizeof now); dv_cat(now, g_fs.st_owner[0] ? g_fs.st_owner : "somebody else", sizeof now); }
        if (old && ready) { dv_cat(now, ". XPRS ", sizeof now); dv_cat(now, b->local, sizeof now); dv_cat(now, " is out; it runs ", sizeof now); dv_cat(now, g_fs.runs_version, sizeof now); }
        else { dv_cat(now, " and runs XPRS ", sizeof now); dv_cat(now, g_fs.runs_version, sizeof now); }
        if (dv_eq(g_fs.chip, "nrf52"))   /* settings and claim go over the air */
            dv_cat(now, g_fs.st_mine ? ". Manage it to change its settings." : ".", sizeof now);
        else
            dv_cat(now, g_fs.st_mine ? ". Change its settings below, or manage it." : ". Make it yours to manage it.", sizeof now);
    }
    else if (!g_board[0] && !g_fs.chip[0])
        dv_cpy(now, "Could not tell what board this is. Open Advanced options and choose it by its picture.", sizeof now);
    else if (!b) dv_cpy(now, nfit > 1 ? "Several boards use this chip. Open Advanced options and choose yours by its picture."
                        : "No XPRS firmware fits this chip yet.", sizeof now);
    else if (!b->flashable) { dv_cpy(now, b->name, sizeof now); dv_cat(now, " is not installed over USB. Choose another board.", sizeof now); }
    else if (ready && !xprs) {
        dv_cpy(now, "Ready to install XPRS ", sizeof now);
        dv_cat(now, b->local, sizeof now);
        dv_cat(now, ". Set it up below first if you like, then Install. Keep the cable in until it says done.", sizeof now);
    }
    else if (ready && old) {
        dv_cpy(now, "Ready to update to XPRS ", sizeof now);
        dv_cat(now, b->local, sizeof now);
        dv_cat(now, ". Keep the cable in until it says done.", sizeof now);
    }
    else if (ready) {
        dv_cpy(now, "It runs the newest XPRS (", sizeof now);
        dv_cat(now, g_fs.runs_version, sizeof now);
        dv_cat(now, "). Change its settings below; Reinstall is under Advanced options.", sizeof now);
    }
    else { dv_cpy(now, "Downloading XPRS ", sizeof now); dv_cat(now, b->version, sizeof now); dv_cat(now, "...", sizeof now); }
    one_line("dev_now", "Now", now);

    {
        const fboard_t *pic = b ? b : (have && g_fs.suggested[0]) ? board_of(g_fs.suggested) : 0;
        field_set("fl_pic", pic ? pic->photo : "");
        flag_hidden("fl_pic", !(pic && pic->photo[0]));
    }

    /* What is being done to the board, as one card across the page: the
     * figure big, the bar thick, the step under it. Written settings have
     * no figure: the bar moves. */
    tiles_begin("dev_hub");
    g_tile_wide = 1;
    if (setting && g_fs.busy) {
        tile("progress", phase_is("claiming") ? "Making it yours" : "Setting it up", "...", "",
             g_fs.message, "-1", 0);
    } else if (fetching || writing) {
        char prog[8] = "", pc[8] = "", hint[64] = "";
        frac_words(prog, sizeof prog);
        unsigned p = g_fs.total ? (unsigned)(g_fs.done * 100 / g_fs.total) : 0;
        dv_cat_u(pc, p > 100 ? 100 : p, sizeof pc);
        if (writing) {
            dv_cpy(hint, g_fs.part, sizeof hint);
            if (g_fs.part_count) { dv_cat(hint, ", part ", sizeof hint); dv_cat_u(hint, g_fs.part_index, sizeof hint); dv_cat(hint, " of ", sizeof hint); dv_cat_u(hint, g_fs.part_count, sizeof hint); }
        } else {
            dv_cpy(hint, "XPRS ", sizeof hint); dv_cat(hint, b->version, sizeof hint);
        }
        tile("progress", fetching ? "Downloading" : phase_is("verifying") ? "Checking" : "Installing",
             pc, "%", hint, prog, 0);
    }
    tiles_end();
    g_tile_wide = 0;
    flag_hidden("dev_hub", !(fetching || writing || (setting && g_fs.busy)));

    det_begin("fl_info");
    det_section("");
    if (station) {
        det_row("Station", g_fs.st_call);
        if (g_fs.st_name[0]) det_row("Name", g_fs.st_name);
        det_row("Owner", g_fs.st_mine ? "you" : !g_fs.st_owned ? "nobody yet"
                       : g_fs.st_owner[0] ? g_fs.st_owner : "somebody else");
    }
    {
        const fboard_t *bb = b ? b : (have && g_fs.suggested[0]) ? board_of(g_fs.suggested) : 0;
        det_row("Board", bb ? bb->name : "not chosen yet");
    }
    if (have && g_fs.chip_label[0]) {
        char c[48];
        dv_cpy(c, g_fs.chip_label, sizeof c);
        if (g_fs.flash_bytes) { dv_cat(c, ", ", sizeof c); dv_cat_u(c, (unsigned)(g_fs.flash_bytes / 1048576ULL), sizeof c); dv_cat(c, " MB", sizeof c); }
        det_row("Chip", c);
        char r[64];
        runs_words(r, sizeof r);
        det_row("Runs now", r);
    } else {
        det_row("Chip", g_fs.busy && phase_is("probing") ? "asking it..." : "not identified");
    }
    if (b && b->flashable) {
        char v[64] = "XPRS ";
        dv_cat(v, ready ? b->local : b->version, sizeof v);
        dv_cat(v, ready ? ", downloaded" : fetching ? ", downloading" : "", sizeof v);
        det_row(xprs && !old ? "Newest" : "Installs", v);
    }
    /* An nRF52 board (P1-Pro, T1000-E): no WiFi, and its install keeps its
     * files whatever is asked (the bootloader's DFU writes the app only). */
    int nrf = dv_eq(g_fs.chip, "nrf52");
    if (have && g_fs.chip[0] && !nrf && (g_wipe || !xprs || old))
        det_row("Settings", g_wipe ? "erased on the next install: key, owner and WiFi" : "kept when it is installed");
    if (station && !nrf) {
        char w[64];
        if (!g_fs.st_wifi) dv_cpy(w, "off", sizeof w);
        else if (g_fs.st_ssid[0]) dv_cpy(w, g_fs.st_ssid, sizeof w);
        else dv_cpy(w, "no network set", sizeof w);
        det_row("WiFi", w);
        det_row("Hotspot", g_fs.st_hotspot ? "on" : "off");
    }
    det_row("Cable", d ? port_short(d->port) : "unplugged");
    det_end();

    /* The callsign it will have: chosen here, kept, or made by the board. */
    {
        char c[96];
        if (g_want_call[0]) { dv_cpy(c, g_want_call, sizeof c); dv_cat(c, ", given to it over the cable when you Save or Install", sizeof c); }
        else if (station && !g_wipe) { dv_cpy(c, g_fs.st_call, sizeof c); dv_cat(c, " (kept)", sizeof c); }
        else dv_cpy(c, "made by the board when it first starts", sizeof c);
        one_line("fl_callnow", "Callsign", c);
    }
    if (station || !xprs) fill_setup();

    int idle = !g_fs.busy;
    int flashable = ready && d && b->flashable;
    /* Install or Update in front when there is something to install; an
     * up-to-date station has Reinstall under Advanced instead. */
    int front = flashable && (!xprs || old || !have);
    flag_hidden("flash_write", !idle || !front);
    flag_hidden("flash_reinstall", !idle || !flashable || front);
    if (ready) {
        char l[48];
        /* A board running something newer than what is offered (a beta,
         * on a phone that follows stable) is told it goes back. */
        int newer = xprs && !old && g_fs.runs_version[0] && dv_ver_cmp(g_fs.runs_version, b->local) > 0;
        dv_cpy(l, !xprs ? "Install XPRS " : old ? "Update to " : newer ? "Go back to XPRS " : "Reinstall XPRS ", sizeof l);
        dv_cat(l, b->local, sizeof l);
        field_set(front ? "flash_write__label" : "flash_reinstall__label", l);
    }
    /* Settings go over the cable now only to a board that runs XPRS; on a
     * new one they go with the install. */
    /* Its settings and its claim go over the air on an nRF52 board: its
     * console saves one setting at a time and restarts after each, which
     * this page's console writes are not made for. */
    flag_hidden("fl_save", !idle || !d || !xprs || nrf);
    flag_hidden("fl_manage", !idle || !station || !g_fs.st_mine);
    flag_hidden("fl_claim", !idle || !d || !xprs || !g_fs.st_answered || g_fs.st_mine || nrf);
    flag_hidden("fl_setup", !have || !g_fs.chip[0] || setting || (!xprs && !flashable) || nrf);
    flag_hidden("wipe", nrf);
    flag_hidden("flash_cancel", !g_fs.busy || elsewhere);
    flag_hidden("flash_choose", g_fs.busy);
    flag_hidden("flash_identify", g_fs.busy || !d);
    flag_hidden("fl_advanced", !g_adv);
    flag_hidden("fl_callsign_clear", !g_want_call[0]);
    /* Named after the station or the board once the probe says. */
    if (dv_eq(g_screen, "Flash") && !dv_eq(g_flash_shown, flash_title())) screen_open("Flash", flash_title());
}

/* The settings typed on Set it up, as hal_flash_setup's "set": only what
 * differs from what the board has (on a new board, from its defaults), the
 * password when one was typed, and the chosen callsign's key. 0 when there
 * is nothing to write. */
static int setup_json(char *out, unsigned cap)
{
    int station = known_station();
    char nick[48] = "", ssid[48] = "", pass[72] = "", zone[12] = "", ap[8] = "";
    fields("fl_nick", nick, sizeof nick);
    fields("fl_ssid", ssid, sizeof ssid);
    fields("fl_pass", pass, sizeof pass);
    fields("fl_zone", zone, sizeof zone);
    fields("fl_ap", ap, sizeof ap);
    int n = 0;
    dv_cpy(out, "{\"set\":{", cap);
#define SET_KEY(k, v) do { if (n++) dv_cat(out, ",", cap); dv_cat(out, "\"" k "\":\"", cap); dv_jesc(out, v, cap); dv_cat(out, "\"", cap); } while (0)
    if (!dv_eq(nick, station ? g_fs.st_name : "")) SET_KEY("nick", nick);
    if (ssid[0] && (!dv_eq(ssid, station ? g_fs.st_ssid : "") || pass[0] || (station && !g_fs.st_wifi))) SET_KEY("ssid", ssid);
    if (pass[0]) SET_KEY("pass", pass);
    if (zone[0] && !dv_eq(zone, station && g_fs.st_zone[0] ? g_fs.st_zone : "auto")) SET_KEY("zone", zone);
    /* The hotspot is on unless a board says otherwise (the firmware's
     * default): only a change is written. */
    if ((dv_eq(ap, "on") || dv_eq(ap, "off")) && dv_eq(ap, "on") != (station ? g_fs.st_hotspot : 1)) SET_KEY("ap", ap);
    if (g_want_nsec[0]) SET_KEY("nsec", g_want_nsec);
#undef SET_KEY
    dv_cat(out, "}", cap);
    for (unsigned i = 0; i < sizeof pass; i++) pass[i] = 0;
    return n;
}

/* The Firmware screen: every published board with its picture, the ones
 * that fit this chip first. */
static void push_pick(void)
{
    int have = probed();
    dv_cpy(g_out, "{\"type\":\"ui.people.set\",\"field\":\"flash_pick\",\"sections\":[", sizeof g_out);
    int any = 0;
    for (int pass = 0; pass < 2; pass++) {
        int first = 1;
        for (int i = 0; i < g_fs.nbrd; i++) {
            const fboard_t *b = &g_fs.brd[i];
            int fit = have && fits(b->id);
            if ((pass == 0) != fit) continue;
            if (first) {
                if (any) dv_cat(g_out, ",", sizeof g_out);
                dv_cat(g_out, pass == 0 ? "{\"title\":\"Fits this board\",\"items\":[" : "{\"title\":\"All boards\",\"items\":[", sizeof g_out);
                any = 1;
            }
            char sub[64], tags[100] = "";
            board_words(b, sub, sizeof sub);
            if (have && dv_eq(b->id, g_fs.suggested)) tag(tags, sizeof tags, "", "best match");
            if (dv_eq(b->id, g_board)) tag(tags, sizeof tags, "", "chosen");
            if (b->local[0]) tag(tags, sizeof tags, "", "downloaded");
            if (!b->flashable) tag(tags, sizeof tags, "", "not over USB");
            if (!first) dv_cat(g_out, ",", sizeof g_out);
            first = 0;
            dv_cat(g_out, "{\"id\":\"", sizeof g_out); dv_jesc(g_out, b->id, sizeof g_out);
            dv_cat(g_out, "\",\"title\":\"", sizeof g_out); dv_jesc(g_out, b->name, sizeof g_out);
            dv_cat(g_out, "\",\"subtitle\":\"", sizeof g_out); dv_jesc(g_out, sub, sizeof g_out);
            dv_cat(g_out, "\",\"picture\":\"", sizeof g_out); dv_jesc(g_out, b->photo, sizeof g_out);
            dv_cat(g_out, "\",\"tags\":[", sizeof g_out); dv_cat(g_out, tags, sizeof g_out); dv_cat(g_out, "]", sizeof g_out);
            if (!b->flashable) dv_cat(g_out, ",\"dim\":true", sizeof g_out);
            dv_cat(g_out, "}", sizeof g_out);
        }
        if (!first) dv_cat(g_out, "]}", sizeof g_out);
    }
    dv_cat(g_out, "]}", sizeof g_out);
    say(g_out);
}

/* The list changes when the cable or what is known about it does, not on
 * every progress post (ten a second while writing): a key of what the
 * cable rows show, compared before the list is drawn again. */
static char g_cable_key[160];

static void push_flash_all(void)
{
    char k[160] = "";
    dv_cat(k, g_fs.phase, sizeof k);
    dv_cat_u(k, (unsigned)g_fs.ndev, sizeof k);
    for (int i = 0; i < g_fs.ndev; i++) dv_cat(k, port_short(g_fs.dev[i].port), sizeof k);
    dv_cat(k, g_fs.pid, sizeof k);
    dv_cat(k, g_fs.suggested, sizeof k);
    dv_cat(k, g_board, sizeof k);
    dv_cat(k, g_fs.runs_version, sizeof k);
    dv_cat(k, g_latest, sizeof k);
    dv_cat_u(k, (unsigned)g_fs.nbrd, sizeof k);
    if (!dv_eq(k, g_cable_key)) { dv_cpy(g_cable_key, k, sizeof g_cable_key); push_list(); }
    push_device();
    push_pick();
}

/* Choose [id] for g_dev and get it, once. 1 when a download was asked. */
static int choose(const char *id)
{
    dv_cpy(g_board, id, sizeof g_board);
    const fboard_t *b = board_of(id);
    if (!b) return 0;
    if (b->flashable && !(b->local[0] && dv_eq(b->local, b->version)) && !g_fs.busy && !dv_eq(g_fetched, id)) {
        /* Only once the core took it: one asked while a probe ran is asked
         * again when the core is free (on_flash). */
        if (hal_flash_fetch(g_board, dv_len(g_board))) { dv_cpy(g_fetched, id, sizeof g_fetched); return 1; }
    }
    return 0;
}

/* Keep every published firmware on this device while the page is open:
 * they are small (1 to 2 MB), and a board plugged in later flashes at once,
 * with or without a network then. One download at a time, each board asked
 * for once a session, so a failing one is not asked again in a loop. */
static char g_tried[16][24];
static int  g_ntried, g_prefetch;

static int prefetch(void)
{
    if (!g_prefetch || g_fs.busy) return 0;
    for (int i = 0; i < g_fs.nbrd; i++) {
        const fboard_t *b = &g_fs.brd[i];
        if (!b->flashable || (b->local[0] && dv_ver_cmp(b->local, b->version) >= 0)) continue;
        int seen = 0;
        for (int j = 0; j < g_ntried; j++) if (dv_eq(g_tried[j], b->id)) seen = 1;
        if (seen || g_ntried >= 16) continue;
        dv_cpy(g_tried[g_ntried++], b->id, sizeof g_tried[0]);
        if (hal_flash_fetch(b->id, dv_len(b->id))) return 1;
    }
    return 0;
}

/* A board the core just made ours over the cable (XPRS.md 11.9): on the
 * list at once, as ours. It never asks to be claimed, so without this it
 * would only turn up when discover() heard it, and a board with no WiFi yet
 * is not heard by a desktop at all. Its key comes from the core once it is
 * heard (key_from_core); the policy ask confirms what the cable set. Once
 * per claim: the core numbers them. When a callsign was chosen for it, its
 * key follows as soon as the station is heard (give_key). */
static unsigned g_claim_seen;

static void on_claim(void)
{
    if (!g_fs.claim_seq || g_fs.claim_seq == g_claim_seen) return;
    g_claim_seen = g_fs.claim_seq;
    if (!g_fs.claim_ok || !g_fs.claim_station[0]) {
        if (g_want_nsec[0]) {
            log_line("", "Not made yours over the cable, so its callsign was not set. Claim it, then choose one on its Callsign screen.");
            forget_wanted();
        }
        return;
    }
    int i = add(g_fs.claim_station);
    if (i < 0) return;
    st_t *s = &g_st[i];
    s->mine = 1; s->unowned = 0; s->theirs = 0;
    dv_cpy(s->pol_owner, g_fs.claim_owner, sizeof s->pol_owner);
    key_from_core(s, host_facts(s));
    set_now(s, "");
    log_line(s->call, "Made yours over the USB cable");
    {
        /* When this device installed it, for "Installed 3 days ago". */
        char k[24] = "fl.", v[48] = "";
        const fboard_t *b = board_of(g_fs.board);
        dv_cat(k, s->call, sizeof k);
        dv_cat_u(v, hal_time_epoch(), sizeof v);
        dv_cat(v, "|", sizeof v);
        if (b) dv_cat(v, b->local, sizeof v);
        kv_put(k, v);
        if (b && b->local[0]) dv_cpy(s->fw, b->local, sizeof s->fw);
    }
    if (g_want_nsec[0]) { dv_cpy(g_key_for, s->call, sizeof g_key_for); listen(); give_key(); }
    save();
    /* The list shows it under Your stations now, not "Tap to claim it". */
    push_list();
    if (g_sel == i) push_hub();
}

/* The core moved: after a probe with one clear match, choose and fetch it;
 * otherwise, while nothing else runs, fetch the next published firmware. */
/* Settings written over the cable came back (once per number): the board
 * restarted as [setup_station], which is a new callsign when a key was
 * given. The list follows it. */
static unsigned g_setup_seen;

static void on_setup(void)
{
    if (!g_fs.setup_seq || g_fs.setup_seq == g_setup_seen) return;
    g_setup_seen = g_fs.setup_seq;
    const char *now = g_fs.setup_station;
    fcab_t *c = g_fs.pid[0] ? cab_of(g_fs.pid, 0) : 0;
    char was[12] = "";
    if (c) dv_cpy(was, c->call, sizeof was);
    if (!g_fs.setup_ok) {
        char l[200] = "Settings over the cable: ";
        dv_cat(l, g_fs.setup_why, sizeof l);
        log_line(now, l);
    } else {
        log_line(now, "Settings written over the cable");
    }
    g_want_call[0] = 0;
    if (now[0] && was[0] && !dv_eq(was, now)) {
        int i = find(was);
        if (i >= 0) rename_to(i, now);
    }
    if (now[0] && g_fs.st_mine) {
        int i = add(now);
        if (i >= 0) {
            st_t *s = &g_st[i];
            s->mine = 1; s->unowned = 0; s->theirs = 0;
            if (g_fs.st_name[0]) dv_cpy(s->nick, g_fs.st_name, sizeof s->nick);
            save();
        }
    }
    g_filled[0] = 0;                    /* the fields show what it has now */
    push_list();
}

static void on_flash(void)
{
    flash_read();
    on_claim();
    if (!g_fs.busy && g_fs.pid[0] && g_fs.chip[0]) cab_learn();
    on_setup();
    int asked = 0;
    if (g_dev[0] && !g_board[0] && !g_fs.busy && probed() && g_fs.suggested[0]) {
        asked = choose(g_fs.suggested);
        flash_read();
    } else if (g_board[0] && !g_fs.busy && !dv_eq(g_fetched, g_board)) {
        /* Chosen while the core was busy: get it now. */
        asked = choose(g_board);
        flash_read();
    }
    if (!asked && auto_identify()) { asked = 1; flash_read(); }
    if (!asked && prefetch()) flash_read();
    give_key();
    push_flash_all();
}

/* Opening a board on the cable is asking what it is: the board goes into
 * its loader for a moment and restarts. Not while something else is
 * running, and not again for one that answered: a second tap asks again
 * only after a probe that failed. */
static void open_usb(const char *id)
{
    if (!dv_eq(id, g_dev)) { g_board[0] = 0; g_fetched[0] = 0; }
    dv_cpy(g_dev, id, sizeof g_dev);
    flash_read();
    if (!g_fs.busy && (!probed() || !g_fs.chip[0] || g_fs.error[0]))
        hal_flash_probe(g_dev, dv_len(g_dev));
    else if (!g_fs.busy && !g_board[0] && g_fs.suggested[0])
        choose(g_fs.suggested);         /* identified on an earlier visit */
    flash_read();
    push_device();
    screen_open("Flash", flash_title());
}

/* One hal_flash_setup request. It can carry a WiFi password and a key, so
 * it is zeroed as soon as the core has it, as the chosen key is. */
static char g_setup[640];

static void wipe_setup(int sent)
{
    for (unsigned i = 0; i < sizeof g_setup; i++) g_setup[i] = 0;
    /* The chosen key is the core's now; the callsign stays on the page
     * until the board comes back up under it (on_setup). */
    if (sent) for (unsigned i = 0; i < sizeof g_want_nsec; i++) g_want_nsec[i] = 0;
}

static void open_station(int i);

static void on_flash_command(const char *cmd)
{
    sub(&g_sub_flash, 1, "core.flash");
    if (dv_eq(cmd, "flash_refresh")) {
        if (!hal_flash_scan()) log_line("", "No USB here");
    } else if (dv_eq(cmd, "flash_tap")) {
        char id[70] = "";
        fields("flash_id", id, sizeof id);
        if (id[0]) open_usb(id);
        return;
    } else if (dv_eq(cmd, "flash_choose")) {
        flash_read();
        push_pick();
        screen_open("Firmware", "Choose the board");
        return;
    } else if (dv_eq(cmd, "flash_pick_tap")) {
        char id[24] = "";
        fields("flash_pick_id", id, sizeof id);
        if (!id[0]) return;
        flash_read();
        g_fetched[0] = 0;
        choose(id);
        flash_read();
        push_flash_all();
        /* Back to the board it was chosen for. */
        screen_open("Flash", flash_title());
        return;
    } else if (dv_eq(cmd, "flash_identify")) {
        if (!g_dev[0]) log_line("", "Pick a board on the cable first");
        else if (!hal_flash_probe(g_dev, dv_len(g_dev))) log_line("", "Busy, wait for it to finish");
    } else if (dv_eq(cmd, "flash_write") || dv_eq(cmd, "flash_reinstall")) {
        /* The firmware, then (over the same cable, before its first restart
         * under them) whatever was set up on the page. */
        if (!g_board[0]) log_line("", "Choose the board first");
        else if (!g_dev[0]) log_line("", "Pick a board on the cable first");
        else {
            int n = setup_json(g_setup, sizeof g_setup);
            dv_cat(g_setup, ",\"install\":\"", sizeof g_setup);
            dv_jesc(g_setup, g_board, sizeof g_setup);
            dv_cat(g_setup, g_wipe ? "\",\"wipe\":true}" : "\"}", sizeof g_setup);
            int ok = hal_flash_setup(g_dev, dv_len(g_dev), g_setup, dv_len(g_setup));
            wipe_setup(ok);
            if (!ok) log_line("", "Not now: busy, not downloaded yet, or a setting was refused");
            else {
                char l[120] = "Writing ";
                dv_cat(l, g_board, sizeof l); dv_cat(l, " to ", sizeof l); dv_cat(l, g_dev, sizeof l);
                if (g_wipe) dv_cat(l, ", settings wiped", sizeof l);
                if (n) dv_cat(l, ", then its settings", sizeof l);
                log_line("", l);
                field_set("fl_pass", "");
            }
        }
    } else if (dv_eq(cmd, "fl_save") || dv_eq(cmd, "fl_claim")) {
        /* A board that runs XPRS: its settings, and for Make it yours its
         * owner, written on its console now; it restarts with them. */
        int claim = dv_eq(cmd, "fl_claim");
        if (!g_dev[0]) log_line("", "Pick a board on the cable first");
        else {
            int n = setup_json(g_setup, sizeof g_setup);
            dv_cat(g_setup, claim ? ",\"claim\":true}" : "}", sizeof g_setup);
            if (!n && !claim) { one_line("dev_now", "Now", "Nothing changed: it already has these settings."); wipe_setup(0); return; }
            int ok = hal_flash_setup(g_dev, dv_len(g_dev), g_setup, dv_len(g_setup));
            wipe_setup(ok);
            if (!ok) log_line("", "Not now: busy, or a setting was refused");
            else field_set("fl_pass", "");
        }
    } else if (dv_eq(cmd, "fl_manage")) {
        /* The station's own page: its figures, who it reaches, and what its
         * owner changes over the air (WiFi, settings, callsign, admins). */
        if (!known_station()) return;
        int i = find(g_fs.st_call);
        if (i < 0) i = add(g_fs.st_call);
        if (i < 0) return;
        if (g_fs.st_mine) { g_st[i].mine = 1; g_st[i].unowned = 0; g_st[i].theirs = 0; }
        if (g_fs.st_name[0] && !g_st[i].nick[0]) dv_cpy(g_st[i].nick, g_fs.st_name, sizeof g_st[i].nick);
        open_station(i);
        return;
    } else if (dv_eq(cmd, "flash_cancel")) {
        hal_flash_cancel();
    } else if (dv_eq(cmd, "fl_adv")) {
        char v[8] = "";
        fields("fl_adv", v, sizeof v);
        g_adv = dv_eq(v, "true");
    } else if (dv_eq(cmd, "fl_wipe")) {
        char v[8] = "";
        fields("wipe", v, sizeof v);
        g_wipe = dv_eq(v, "true");
    } else if (dv_eq(cmd, "fl_callsign")) {
        /* The app's own search screen, on its own thread: a station's
         * callsign is X3 and the four characters its key starts with. */
        say("{\"type\":\"ui.callsign.pick\",\"field\":\"vanity\",\"prefix\":\"X3\",\"length\":4}");
        return;
    } else if (dv_eq(cmd, "fl_callsign_clear")) {
        forget_wanted();
    } else if (dv_eq(cmd, "vanity_picked")) {
        char c[16] = "", n[72] = "";
        fields("vanity_call", c, sizeof c);
        fields("vanity_nsec", n, sizeof n);
        if (dv_starts(c, "X3") && dv_starts(n, "nsec1") && dv_len(n) == 63) {
            forget_wanted();
            dv_cpy(g_want_call, c, sizeof g_want_call);
            dv_cpy(g_want_nsec, n, sizeof g_want_nsec);
            char l[96] = "Callsign ";
            dv_cat(l, c, sizeof l);
            dv_cat(l, " chosen: written to the board with Save or Install", sizeof l);
            log_line("", l);
        }
        for (unsigned i = 0; n[i]; i++) n[i] = 0;
    }
    flash_read();
    push_flash_all();
}

/* One event the shell took off the queue. The topics are shared with the
 * other half, so each handler here ignores what it did not ask for. */
void st_event(void)
{
    if (dv_eq(g_topic, "xprs.request"))           on_request(g_ev);
    else if (dv_eq(g_topic, "xprs.result"))       { if (g_sub_res) on_result(g_ev); }
    else if (dv_eq(g_topic, "xprs.status.tx"))    { if (g_sub_tx) on_status(g_ev); }
    else if (dv_eq(g_topic, "xprs.identity"))     { if (g_sub_ids) on_identity(g_ev); }
    else if (dv_eq(g_topic, "xprs.observation"))  { if (g_sub_obs) on_observation(g_ev); }
    else if (dv_eq(g_topic, "core.flash"))        on_flash();
    else if (dv_eq(g_topic, "core.fwup"))         { if (g_sub_fwup) on_fwup(); }
}

/* ── What the person does ─────────────────────────────────────────────── */
static st_t *selected(void)
{
    if (g_sel < 0 || g_sel >= g_nst) { log_line("", "Pick a station first"); return 0; }
    return &g_st[g_sel];
}

static int fields(const char *key, char *out, unsigned cap)
{
    /* The host bundles every scalar field under "fields"; the name is unique
     * enough in this wapp that the flat scan finds the right one. */
    return dv_json(g_buf, key, out, cap);
}

static void fresh_visit(void);

/* Open station [i]'s page, from the list or from the board on the cable. */
static void open_station(int i)
{
    if (i < 0 || i >= g_nst) return;
    g_sel = i;
    st_t *st = &g_st[i];
    /* Opening a station asks it who owns it (q:policy, anybody may):
     * a station claimed by somebody else since it last asked to be
     * claimed stops asking, and silence is not a fact the list can
     * read. One request, answered by an observation. */
    if (!g_me[0]) who_am_i();
    if (host_facts(st) && !st->ask_pol && !(st->pend_id[0] && !st->pend_final)) { do_ask(st); st->asking = 1; }
    /* One that is ours is also asked how it is doing: the answer is what
     * tells a board from a phone, and so what this page offers. The
     * device in the person's hand too: nothing hears a station's own
     * beacons, so its figures are only ever its answer (the core hands
     * the ask to the device itself, XprsCommandCourier.toSelf). */
    /* Its addresses are part of how it is doing: asked with the rest, not
     * left as a "?" until somebody taps the card. */
    if (st->mine) api_want(st, "net");
    if (st->mine && (!st->pend_id[0] || st->pend_final)) {
        if (st->pend_id[0]) done_pending(st);
        do_cmd(st, "zdiag", 0, "zdiag");
        st->asking = 1;
    }
    push_hub();
    screen_open("Station", st->nick[0] ? st->nick : st->call);
}

void st_command(void)
{
    char cmd[40] = "";
    if (!dv_json(g_buf, "command", cmd, sizeof cmd)) return;
    if (dv_eq(cmd, "st_settings_tap")) {
        /* A row of the Settings list is the command that opens its page. */
        char id[24];
        if (!fields("st_settings_id", id, sizeof id) || !dv_starts(id, "open_")) return;
        dv_cpy(cmd, id, sizeof cmd);
    }
    if (dv_eq(cmd, "ready") || dv_eq(cmd, "refresh")) {
        who_am_i();
        this_device();
        owned_from_core();
        if (dv_eq(cmd, "ready")) fresh_visit();
        /* Look again: ask what is on the local network to say who it is
         * now (rate-limited by the core), and read what has been heard. */
        if (dv_eq(cmd, "refresh")) hal_xprs_discover();
        discover();
        /* The page is open: look at the cable (sysfs, or the USB host
         * list) and at the catalogue when it is stale. Cheap, and no
         * network unless the catalogue is over an hour old. Then keep the
         * published firmwares here, one after the other. */
        sub(&g_sub_flash, 1, "core.flash");
        hal_flash_scan();
        flash_read();
        g_prefetch = 1;
        if (prefetch()) flash_read();
        give_key();
        g_cable_key[0] = 0;              /* draw the list whatever changed */
        push_flash_all();
        if (g_sel >= 0) push_hub();
        return;
    }
    if (dv_eq(cmd, "screen_closed")) {
        /* The back arrow or the back gesture closed a panel: step back to
         * the one it was opened from, not all the way to the list. */
        char was[16];
        dv_cpy(was, g_screen, sizeof was);
        g_screen[0] = 0;
        if ((dv_eq(was, "WiFi") || dv_eq(was, "Settings") || dv_eq(was, "Callsign") ||
             dv_eq(was, "Administrators") || dv_eq(was, "Detail") || dv_eq(was, "History") ||
             dv_eq(was, "Update")) && g_sel >= 0 && g_sel < g_nst) {
            push_hub();
            screen_open("Station", g_st[g_sel].nick[0] ? g_st[g_sel].nick : g_st[g_sel].call);
        } else if (dv_eq(was, "Firmware") && g_dev[0]) {
            push_device();
            screen_open("Flash", flash_title());
        }
        return;
    }
    if (dv_eq(cmd, "devices_tap")) {
        char id[70];
        if (!fields("devices_id", id, sizeof id)) return;
        if (dv_eq(id, "_cable")) {
            /* The help row: look at the cable again. */
            sub(&g_sub_flash, 1, "core.flash");
            if (!hal_flash_scan()) log_line("", "No USB here");
            flash_read();
            push_flash_all();
            return;
        }
        flash_read();
        if (dev_of(id)) { sub(&g_sub_flash, 1, "core.flash"); open_usb(id); return; }
        open_station(find(id));
        return;
    }
    if (dv_eq(cmd, "reaches_tap")) {
        /* A station the open one hears: open it here, the same way, so the
         * mesh is walked one station at a time. One not listed yet is
         * added and asked whose it is, like one heard by this device. */
        char id[16];
        if (!fields("reaches_id", id, sizeof id) || !id[0]) return;
        int i = find(id);
        if (i < 0) {
            if (!g_me[0]) who_am_i();
            i = add(id);
            if (i < 0) return;
            g_st[i].probe = 1;
        }
        g_sel = i;
        st_t *st = &g_st[i];
        if (!st->ask_pol && !(st->pend_id[0] && !st->pend_final)) { do_ask(st); st->asking = 1; }
        if (st->mine && (!st->pend_id[0] || st->pend_final)) {
            if (st->pend_id[0]) done_pending(st);
            do_cmd(st, "zdiag", 0, "zdiag");
        }
        push_hub();
        screen_open("Station", st->nick[0] ? st->nick : id);
        return;
    }
    if (dv_eq(cmd, "back")) { say("{\"type\":\"ui.screen.close\"}"); return; }
    if (dv_eq(cmd, "log_clear")) { say("{\"type\":\"ui.log.clear\",\"field\":\"log\"}"); return; }
    if (dv_starts(cmd, "flash_") || dv_starts(cmd, "fl_") || dv_eq(cmd, "vanity_picked")) {
        on_flash_command(cmd);
        return;
    }

    st_t *s = selected();
    if (!s) return;
    if (!g_me[0]) who_am_i();

    /* Opening a task's screen sends nothing. */
    if (dv_eq(cmd, "open_wifi")) {
        char w[160];
        wifi_words(s, host_facts(s), w, sizeof w);
        one_line("wifi_now", "Now", w);
        screen_open("WiFi", s->call);
        return;
    }
    if (dv_eq(cmd, "open_name")) {
        field_set("nick", s->nick);
        field_set("zone", s->zone[0] ? s->zone : "auto");
        field_set("hotspot", "same");
        field_set("lora", "same");
        /* A station reports lora: only when it has a radio (11.10). */
        flag_hidden("lora", !s->lora[0]);
        screen_open("Settings", s->call);
        return;
    }
    if (dv_eq(cmd, "open_admins")) {
        /* Who may administer it, as the station last said (11.9). Asked
         * again as the screen opens: another owner may have changed it. */
        field_set("owners", dv_eq(s->pol_owner, "none") ? "" : s->pol_owner);
        field_set("backups", "same");
        field_set("use", "same");
        field_set("alerts", "same");
        one_line("admins_now", "Now", s->pol_owner[0] && !dv_eq(s->pol_owner, "none")
                 ? "Each callsign above may change this station." : "Asking the station who administers it...");
        if (!s->pend_id[0] || s->pend_final) {
            if (s->pend_id[0]) done_pending(s);
            do_ask(s);
        }
        screen_open("Administrators", s->nick[0] ? s->nick : s->call);
        return;
    }
    if (dv_eq(cmd, "admins_apply")) {
        char raw[80] = "", list[48] = "", how[8] = "", serve[48] = "";
        kvl_t f = { { 0 }, 0 };
        fields("owners", raw, sizeof raw);
        fields("backups", how, sizeof how);
        /* Callsigns, however they were typed: upper case, commas between. */
        int n = 0, me_in = 0;
        for (const char *p = raw; *p; ) {
            char c[12];
            unsigned k = 0;
            while (*p == ' ' || *p == ',' || *p == ';') p++;
            while (*p && *p != ' ' && *p != ',' && *p != ';') {
                if (k < sizeof c - 1) c[k++] = dv_up(*p);
                p++;
            }
            c[k] = 0;
            if (!k) continue;
            if (c[0] != 'X' || k < 4) { log_line(s->call, "That is not a callsign"); return; }
            if (++n > 4) { log_line(s->call, "A station has at most four administrators"); return; }
            if (dv_eq(c, g_me)) me_in = 1;
            if (list[0]) dv_cat(list, ",", sizeof list);
            dv_cat(list, c, sizeof list);
        }
        if (!s->mine) { log_line(s->call, "Claim it first"); return; }
        /* 11.9: a list that no longer names the signer is a transfer. Giving
         * a station away is done on purpose, not by a typing slip. */
        if (n && !me_in) {
            log_line(s->call, "Keep your own callsign in the list, or you hand the station over");
            set_now(s, "Keep your own callsign in the list");
            return;
        }
        if (n && !dv_eq(list, s->pol_owner)) kv_add(&f, "owner", list);
        if (dv_eq(how, "on") || dv_eq(how, "off")) {
            /* serve: is the whole list (11.9), so the one word is added to
             * or taken from what the station said it serves. */
            int has = 0;
            for (const char *p = s->pol_serve; *p; ) {
                char w[16];
                unsigned k = 0;
                while (*p == ',') p++;
                while (*p && *p != ',') { if (k < sizeof w - 1) w[k++] = *p; p++; }
                w[k] = 0;
                if (!k || dv_eq(w, "none")) continue;
                if (dv_eq(w, "archive")) { has = 1; if (dv_eq(how, "off")) continue; }
                if (serve[0]) dv_cat(serve, ",", sizeof serve);
                dv_cat(serve, w, sizeof serve);
            }
            if (dv_eq(how, "on") && !has) {
                if (serve[0]) dv_cat(serve, ",", sizeof serve);
                dv_cat(serve, "archive", sizeof serve);
            }
            if (has != dv_eq(how, "on")) {
                if (!serve[0]) dv_cpy(serve, "none", sizeof serve);
                kv_add(&f, "serve", serve);
            }
        }
        char use[12] = "", al[12] = "";
        fields("use", use, sizeof use);
        fields("alerts", al, sizeof al);
        if (use[0] && !dv_eq(use, "same") && !dv_eq(use, s->pol_use)) kv_add(&f, "use", use);
        if (dv_eq(al, "owner") || dv_eq(al, "open")) kv_add(&f, "alerts", al);
        if (!f.n) log_line(s->call, "Nothing to change");
        else do_set(s, f.kv, "set");
        return;
    }
    if (dv_eq(cmd, "open_position")) {
        unsigned long m = pos_metres(s->pol_acc);
        field_set("pos_range", m >= 100000 ? "100000" : m >= 10000 || !m ? "10000"
                             : m >= 1000 ? "1000" : m >= 100 ? "100" : "10");
        /* Where it says it is comes with its policy (an s:policy answer). */
        /* A request, not a command: it does not wait behind one (a stats
         * ask still out would otherwise hold it for five minutes). */
        if (!s->pol_pos[0]) do_ask(s);
        pos_draw(s);
        screen_open("Position", s->nick[0] ? s->nick : s->call);
        return;
    }
    if (dv_eq(cmd, "pos_from_phone")) {
        char j[96], pos[48] = "", acc[16] = "", rg[12] = "";
        int32_t n = hal_xprs_position(j, sizeof j - 1);
        if (n <= 0) {
            log_line(s->call, "This phone shares no position (Settings > Privacy)");
            set_now(s, "This phone shares no position: turn it on in Settings > Privacy.");
            pos_draw(s);
            return;
        }
        j[n] = 0;
        if (!dv_json(j, "pos", pos, sizeof pos) || !pos[0]) { log_line(s->call, "No position from this phone"); return; }
        dv_json(j, "acc", acc, sizeof acc);
        fields("pos_range", rg, sizeof rg);
        unsigned long want = pos_metres(rg[0] ? rg : "10000"), have = pos_metres(acc);
        /* Never finer than this phone itself shares. */
        if (have > want) want = have;
        char num[16];
        unsigned long w = want;
        int k = 0;
        char tmp[16];
        do { tmp[k++] = (char)('0' + w % 10); w /= 10; } while (w && k < 15);
        for (int q = 0; q < k; q++) num[q] = tmp[k - 1 - q];
        num[k] = 0;
        dv_cat(num, "m", sizeof num);
        const char *kv[] = { "pos", pos, "acc", num, 0 };
        do_set(s, kv, "pos");
        return;
    }
    if (dv_eq(cmd, "pos_off")) {
        const char *kv[] = { "pos", "-", 0 };
        do_set(s, kv, "pos");
        return;
    }
    if (dv_eq(cmd, "open_radios")) {
        static const char *const r[4] = { "rad_ble", "rad_espnow", "rad_wifi", "rad_ap" };
        for (int q = 0; q < 4; q++) field_set(r[q], "same");
        g_rad_409 = 0;
        g_zmsg[0] = 0;
        api_send(s, "zbearers", 0, "bearers");
        rad_draw();
        screen_open("Radios", s->nick[0] ? s->nick : s->call);
        return;
    }
    if (dv_eq(cmd, "rad_apply") || dv_eq(cmd, "rad_force")) {
        if (dv_eq(cmd, "rad_apply")) {
            static const char *const r[4][2] = { { "rad_ble", "ble" }, { "rad_espnow", "espnow" },
                                                 { "rad_wifi", "wifi" }, { "rad_ap", "ap" } };
            g_rad_pend[0] = 0;
            int any = 0;
            for (int q = 0; q < 4; q++) {
                char v[8] = "";
                fields(r[q][0], v, sizeof v);
                if (!dv_eq(v, "on") && !dv_eq(v, "off")) continue;
                if (any++) dv_cat(g_rad_pend, ",", sizeof g_rad_pend);
                dv_cat(g_rad_pend, r[q][1], sizeof g_rad_pend);
                dv_cat(g_rad_pend, "=", sizeof g_rad_pend);
                dv_cat(g_rad_pend, v, sizeof g_rad_pend);
            }
            if (!any) { log_line(s->call, "Nothing to change"); g_rad_pend[0] = 0; return; }
        } else {
            if (!g_rad_pend[0] || !g_rad_409) return;
            dv_cat(g_rad_pend, ",force=1", sizeof g_rad_pend);
        }
        g_rad_409 = 0;
        g_zmsg[0] = 0;
        api_send(s, "zbearers", g_rad_pend, "bearers");
        rad_draw();
        return;
    }
    if (dv_eq(cmd, "open_power")) {
        static const char *const r[4] = { "pw_source", "pw_backup", "pw_uplink", "pw_plan" };
        for (int q = 0; q < 4; q++) field_set(r[q], "same");
        pw_draw(s);
        screen_open("Power", s->nick[0] ? s->nick : s->call);
        return;
    }
    if (dv_eq(cmd, "pw_apply")) {
        static const char *const r[4][2] = { { "pw_source", "source" }, { "pw_backup", "backup" },
                                             { "pw_uplink", "uplink" }, { "pw_plan", "plan" } };
        char k[24] = "pw.", old[96], val[4][16];
        kvl_t f = { { 0 }, 0 };
        dv_cat(k, s->call, sizeof k);
        uint32_t n = hal_kv_get(k, dv_len(k), old, sizeof old - 1);
        old[n] = 0;
        char *o[4] = { 0 };
        o[0] = old;
        for (int j = 1, q = 0; old[q] && j < 4; q++) if (old[q] == '|') { old[q] = 0; o[j++] = old + q + 1; }
        for (int q = 0; q < 4; q++) {
            char v[16] = "";
            fields(r[q][0], v, sizeof v);
            dv_cpy(val[q], o[q] ? o[q] : "", sizeof val[q]);
            if (!v[0] || dv_eq(v, "same")) continue;
            dv_cpy(val[q], v, sizeof val[q]);
            kv_add(&f, r[q][1], val[q]);
        }
        if (!f.n) { log_line(s->call, "Nothing to change"); return; }
        char kept[96] = "";
        for (int q = 0; q < 4; q++) { if (q) dv_cat(kept, "|", sizeof kept); dv_cat(kept, val[q], sizeof kept); }
        kv_put(k, kept);
        do_set(s, f.kv, "power");
        pw_draw(s);
        return;
    }
    if (dv_eq(cmd, "open_identity")) {
        field_set("identity", "new");
        field_set("nsec", "");
        /* The issued callsign it transmits under, when it has one. */
        int issued = !self_generated(s->call);
        field_set("call", issued ? s->call : "");
        flag_hidden("call_derived", !issued);
        screen_open("Callsign", s->call);
        return;
    }
    if (dv_eq(cmd, "st_station_tap") || dv_eq(cmd, "st_diag_tap")) {
        /* A tile is a summary: tapping it opens what is behind it. */
        char id[12] = "", title[40];
        fields(dv_eq(cmd, "st_station_tap") ? "st_station_id" : "st_diag_id", id, sizeof id);
        if (!id[0]) return;
        push_tile(id);
        dv_cpy(title, s->nick[0] ? s->nick : s->call, sizeof title);
        screen_open("Detail", title);
        return;
    }
    if (dv_eq(cmd, "open_checkin")) {
        /* The check-in point is the station's own setting (XPRS.md 11.9.1),
         * set from the Check-in wapp, which this opens on this station. */
        char m[120] = "{\"type\":\"wapp.open\",\"wapp\":\"checkin\",\"view\":\"station:";
        dv_cat(m, s->call, sizeof m);
        dv_cat(m, "\"}", sizeof m);
        say(m);
        return;
    }
    if (dv_eq(cmd, "open_answers")) { screen_open("History", s->call); return; }
    if (dv_eq(cmd, "forget")) {
        char was[12];
        dv_cpy(was, s->call, sizeof was);
        char k[24] = "st.";
        dv_cat(k, was, sizeof k);
        kv_put(k, "");
        drop(g_sel);
        g_sel = -1;
        save();
        push_list();
        say("{\"type\":\"ui.screen.close\"}");
        log_line(was, "Forgotten");
        return;
    }

    if (dv_eq(cmd, "update")) {
        if (!s->mine) { log_line(s->call, "Only its owner can update it"); return; }
        char b[24] = "", list[120], first[12], cur[16] = "";
        st_board(s, b, sizeof b);
        field_set("fw_board", b);
        fields("fw_relay", cur, sizeof cur);
        fw_relays(s, list, sizeof list, first, sizeof first);
        if (!cur[0] && first[0]) field_set("fw_relay", first);
        fw_draw(s);
        screen_open("Update", s->nick[0] ? s->nick : s->call);
        return;
    }
    if (dv_eq(cmd, "fw_ble"))    { fw_start(s, "ble", 0); return; }
    if (dv_eq(cmd, "fw_route"))  { fw_start(s, "route", 0); return; }
    if (dv_eq(cmd, "fw_resume")) {
        char via[12] = "";
        dv_json(g_fwup, "via", via, sizeof via);
        fw_start(s, dv_eq(via, "route") ? "route" : "ble", 1);
        return;
    }
    if (dv_eq(cmd, "fw_stop"))   { hal_fwup_cancel(); set_now(s, "Stopping..."); return; }
    if (dv_eq(cmd, "fw_board"))  { fw_draw(s); return; }

    /* One command at a time. Once the station has taken one (a 202) it is
     * working on its own, and a new one may go. */
    if (s->pend_id[0] && !s->pend_final) {
        /* Reading how it is doing never holds a person's own command back:
         * the ask is given up, and made again the next time the page opens. */
        if (dv_eq(s->pend_what, "zdiag")) done_pending(s);
        else { log_line(s->call, "Still waiting for its last answer"); set_now(s, "Still waiting for its answer to the last change."); return; }
    }
    if (s->pend_id[0]) done_pending(s);

    if (dv_eq(cmd, "pick_callsign")) {
        if (!s->mine) { log_line(s->call, "Claim it first"); return; }
        say("{\"type\":\"ui.callsign.pick\",\"field\":\"rekey\",\"prefix\":\"X3\",\"length\":4}");
        return;
    }
    if (dv_eq(cmd, "claim")) {
        do_claim(s);
    } else if (dv_eq(cmd, "fw_self")) {
        /* 11.8: install the newest published version. The station checks
         * the image's signature itself; a 202 now, a 200 or a 500 after it
         * restarted. */
        char fw[24];
        fw_of(s, host_facts(s), fw, sizeof fw);
        if (!s->mine) log_line(s->call, "Only its owner can update it");
        else if (!g_latest[0]) log_line(s->call, "No published firmware known yet: look again in a moment");
        else if (!behind(fw)) log_line(s->call, "It already runs the newest firmware");
        else {
            const char *kv[] = { "ver", g_latest, 0 };
            do_cmd(s, "update", kv, "update");
        }
    } else if (dv_eq(cmd, "rekey_picked")) {
        char c[16] = "", nsec[72] = "";
        fields("rekey_call", c, sizeof c);
        fields("rekey_nsec", nsec, sizeof nsec);
        if (!s->mine) log_line(s->call, "Claim it first");
        else if (!dv_starts(nsec, "nsec1") || dv_len(nsec) != 63) log_line(s->call, "That is not a key");
        else {
            char body[96], line[64] = "Giving it the callsign ";
            dv_cat(line, c, sizeof line);
            const char *kv[] = { "nsec", nsec, 0 };
            if (dv_body(body, sizeof body, kv) > 0 && send_sealed(s, body, "key") == 0) {
                log_line(s->call, line);
                set_now(s, line);
            }
        }
        for (unsigned i = 0; nsec[i]; i++) nsec[i] = 0;
    } else if (dv_eq(cmd, "wifi_apply")) {
        char ssid[40] = "", pass[72] = "";
        fields("ssid", ssid, sizeof ssid);
        fields("wifi_pass", pass, sizeof pass);
        if (!s->npub[0]) key_from_core(s, host_facts(s));
        if (!s->mine) log_line(s->call, "Claim it first");
        else if (!ssid[0]) log_line(s->call, "Which network?");
        else if (!s->npub[0])
            log_line(s->call, "Its key has not been heard yet: a station airs it every 30 minutes");
        else if (pass[0] && (dv_len(pass) < 8 || dv_len(pass) > 63))
            log_line(s->call, "A WiFi password is 8 to 63 characters");
        else if (!pass[0]) {
            /* An open network: the name, sealed, then join. */
            char body[64];
            const char *kv[] = { "ssid", ssid, "wifi", "join", 0 };
            if (dv_body(body, sizeof body, kv) > 0 && send_sealed(s, body, "wifi") == 0)
                set_now(s, "Sending an open network...");
        } else do_wifi(s, ssid, pass);
        for (unsigned i = 0; pass[i]; i++) pass[i] = 0;
        field_set("wifi_pass", "");
    } else if (dv_eq(cmd, "tile_list_tap")) {
        /* An address: its web page's link to open, copy or scan. */
        char id[8] = "";
        fields("tile_list_id", id, sizeof id);
        unsigned k = id[0] == 'a' ? (unsigned)dv_ull(id + 1) : 99;
        if (k >= 12 || !g_addr[k][0]) return;
        const char *url = g_addr_url[k];
        dv_cpy(g_out, "{\"type\":\"ui.prompt\",\"id\":\"noop\",\"title\":\"", sizeof g_out);
        dv_jesc(g_out, g_addr[k], sizeof g_out);
        dv_cat(g_out, "\",\"body\":\"", sizeof g_out);
        dv_jesc(g_out, url[0] ? (link_local(g_addr[k]) ? "Its web page, from a device on the same network."
                                                       : "Its web page at this address.")
                              : "It serves no web page here.", sizeof g_out);
        dv_cat(g_out, "\",\"copy\":\"", sizeof g_out);
        dv_jesc(g_out, url[0] ? url : g_addr[k], sizeof g_out);
        if (url[0]) {
            dv_cat(g_out, "\",\"qr\":\"", sizeof g_out); dv_jesc(g_out, url, sizeof g_out);
            dv_cat(g_out, "\",\"open\":\"", sizeof g_out); dv_jesc(g_out, url, sizeof g_out);
        }
        dv_cat(g_out, "\",\"confirm\":\"Close\"}", sizeof g_out);
        say(g_out);
    } else if (dv_eq(cmd, "tile_ask")) {
        /* Ask again now, whatever was said a moment ago. */
        g_zfail_ms = 0;
        g_znet_ms = g_zstore_ms = 0;
        g_zmsg[0] = 0;
        push_tile(g_tile);
    } else if (dv_eq(cmd, "tile_limit")) {
        if (store_is_board())
            dv_cpy(g_out, "{\"type\":\"ui.prompt\",\"id\":\"zlimit\",\"title\":\"Space for all it keeps\","
                          "\"body\":\"The most it keeps in its memory, in MB. Lowering it lets other people's "
                          "messages go first. It cannot go below what the mail it holds needs.\","
                          "\"input\":{\"hint\":\"MB, e.g. 0.5\",\"max\":8},\"confirm\":\"Set\"}", sizeof g_out);
        else
            dv_cpy(g_out, "{\"type\":\"ui.prompt\",\"id\":\"zlimit\",\"title\":\"Space for other people's messages\","
                          "\"body\":\"The most it keeps of messages it holds for the network, in MB. "
                          "Lowering it removes the oldest of them. Its owners' own messages, what they follow "
                          "and mail held for somebody are never removed.\",\"input\":{\"hint\":\"MB, e.g. 500 or 0.5\",\"max\":8},"
                          "\"confirm\":\"Set\"}", sizeof g_out);
        say(g_out);
    } else if (dv_eq(cmd, "prompt")) {
        char id[12] = "", in[16] = "", z[48] = "limit=";
        fields("prompt_id", id, sizeof id);
        if (!dv_eq(id, "zlimit")) return;
        fields("prompt_input", in, sizeof in);
        /* MB, decimals allowed: a board's whole store is under 1 MB. */
        int ok = in[0] != 0, dots = 0, nonzero = 0;
        for (const char *q = in; *q; q++) {
            if (*q == '.' || *q == ',') dots++;
            else if (*q < '0' || *q > '9') ok = 0;
            else if (*q != '0') nonzero = 1;
        }
        if (!ok || dots > 1 || !nonzero) {
            dv_cpy(g_zmsg, "The limit is a number of MB, like 500 or 0.5.", sizeof g_zmsg);
            push_tile(g_tile);
            return;
        }
        for (char *q = in; *q; q++) if (*q == ',') *q = '.';
        dv_cat(z, in, sizeof z);
        api_send(s, "zstore", z, "store");
        push_tile(g_tile);
    } else if (dv_eq(cmd, "tile_clear")) {
        api_send(s, "zstore", "clear=others", "store");
        push_tile(g_tile);
    } else if (dv_eq(cmd, "tile_repair")) {
        api_send(s, "zstore", "repair=1", "repair");
        push_tile(g_tile);
    } else if (dv_eq(cmd, "tile_restart")) {
        api_send(s, "zrestart", 0, "restart");
        push_tile(g_tile);
    } else if (dv_eq(cmd, "tile_room_stop") || dv_eq(cmd, "tile_room_take") ||
               dv_eq(cmd, "room_stop") || dv_eq(cmd, "room_take")) {
        int stop = dv_eq(cmd, "room_stop") || dv_eq(cmd, "tile_room_stop");
        /* 13.0.2: whether it takes new people. Those it already keeps for
         * stay kept; newcomers go to an archiver with room. */
        if (!s->mine) log_line(s->call, "Only its owner can change that");
        else {
            const char *kv[] = { "room", stop ? "no" : "yes", 0 };
            do_set(s, kv, "set");
        }
    } else if (dv_eq(cmd, "wifi_off")) {
        if (!s->mine) log_line(s->call, "Claim it first");
        else {
            const char *kv[] = { "wifi", "off", 0 };
            do_set(s, kv, "wifi");
        }
    } else if (dv_eq(cmd, "station_apply")) {
        char nick[24] = "", zone[12] = "", ap[8] = "", lora[16] = "";
        char freq[20] = "";
        kvl_t f = { { 0 }, 0 };
        fields("nick", nick, sizeof nick);
        fields("zone", zone, sizeof zone);
        fields("hotspot", ap, sizeof ap);
        fields("lora", lora, sizeof lora);
        fields("freq", freq, sizeof freq);
        if (nick[0]) kv_add(&f, "nick", nick);
        if (zone[0] && !dv_eq(zone, s->zone[0] ? s->zone : "auto")) kv_add(&f, "zone", zone);
        if (dv_eq(ap, "on") || dv_eq(ap, "off")) kv_add(&f, "ap", ap);
        /* 14.8: the LoRa mode, taken at once (the station retunes and
         * answers 200; it does not restart). Only a change is sent. */
        if ((dv_eq(lora, "xprs") || dv_eq(lora, "meshtastic") ||
             dv_eq(lora, "meshcore")) && !dv_eq(lora, s->lora)) kv_add(&f, "lora", lora);
        /* 14.8: the channel. Not every board is an 868 MHz board, and a
         * network's presets differ by region, so the owner may name a
         * frequency (433.900MHz, or hertz) or `preset` to take the
         * region's own back. The station answers with where it landed. */
        if (freq[0] && !dv_eq(freq, s->freq)) kv_add(&f, "freq", freq);
        /* Said under Save too: a refusal only in Answers left the button
         * looking dead (2026-12-15, a Save that changed nothing). */
        if (!s->mine) { log_line(s->call, "Claim it first"); set_now(s, "Claim it first."); }
        else if (!f.n) { log_line(s->call, "Nothing to change"); set_now(s, "Nothing to change: it already has these settings."); }
        else do_set(s, f.kv, "set");
    } else if (dv_eq(cmd, "identity_apply")) {
        char how[12] = "", nsec[72] = "";
        fields("identity", how, sizeof how);
        fields("nsec", nsec, sizeof nsec);
        if (!s->mine) log_line(s->call, "Claim it first");
        else if (dv_eq(how, "import")) {
            if (!dv_starts(nsec, "nsec1") || dv_len(nsec) != 63) {
                log_line(s->call, "That is not an nsec");
            } else {
                char body[96];
                const char *kv[] = { "nsec", nsec, 0 };
                if (dv_body(body, sizeof body, kv) > 0 && send_sealed(s, body, "key") == 0)
                    set_now(s, "Sending the key, sealed...");
            }
        } else {
            const char *kv[] = { "key", "new", 0 };
            do_set(s, kv, "key");
        }
        for (unsigned i = 0; nsec[i]; i++) nsec[i] = 0;
        field_set("nsec", "");
    } else if (dv_eq(cmd, "call_apply") || dv_eq(cmd, "call_derived")) {
        /* 6.4.2: the callsign on the owner's licence, or back to the one
         * the key derives. The station checks it the way the app's profile
         * screen does and says why when it will not take it; what is
         * refused here is only what is plainly not one. */
        char raw[24] = "", c[16] = "";
        if (dv_eq(cmd, "call_apply")) fields("call", raw, sizeof raw);
        unsigned n = 0;
        for (const char *p = raw; *p && n + 1 < sizeof c; p++) {
            if (*p == ' ') continue;
            c[n++] = (*p >= 'a' && *p <= 'z') ? (char)(*p - 'a' + 'A') : *p;
        }
        c[n] = 0;
        if (!s->mine) log_line(s->call, "Claim it first");
        else if (dv_eq(cmd, "call_apply") && !c[0]) log_line(s->call, "Which callsign?");
        else if (n > 11) log_line(s->call, "At most 11 characters on a station");
        else if (c[0] && self_generated(c))
            log_line(s->call, "X1 to X5 come from a key. Enter the callsign on your licence.");
        else if (dv_eq(c, s->call)) log_line(s->call, "It already transmits as that");
        else {
            const char *kv[] = { "call", c[0] ? c : "derived", 0 };
            dv_cpy(s->want_call, c, sizeof s->want_call);
            do_set(s, kv, "call");
        }
    } else if (dv_eq(cmd, "stats")) {
        do_ask(s);
        s->asking = 1;
        if (s->mine) do_cmd(s, "zdiag", 0, "zdiag");
        else set_now(s, "");
        push_hub();
    } else if (dv_eq(cmd, "crash")) {
        if (!s->mine) log_line(s->call, "Only its owner may read that");
        else do_cmd(s, "zcore", 0, "zcore");
    }
}

/* ── Entry points ─────────────────────────────────────────────────────── */
/* A page in front of a person. The host remembers switches between visits:
 * both start off again, so Erase never carries over to the next board and
 * Advanced options are folded away until asked for. */
static void fresh_visit(void)
{
    g_adv = 0;
    g_wipe = 0;
    say("{\"type\":\"ui.field.set\",\"field\":\"wipe\",\"value\":false}");
    say("{\"type\":\"ui.field.set\",\"field\":\"fl_adv\",\"value\":false}");
}

void st_init(void)
{
    /* The one thing an idle phone listens for: a station asking to be
     * claimed. Answers and identities are listened for while asked (listen). */
    dv_sub(DV_ST, "xprs.request", 1);
    who_am_i();
    load();
    this_device();
    owned_from_core();
    push_list();
    /* A page in front of a person: look at the cable now (sysfs, or the
     * USB host list) and at the catalogue when it is stale. The background
     * engine on an idle phone only reads what the core already knows. */
    if (hal_ui_attached()) {
        sub(&g_sub_flash, 1, "core.flash");
        hal_flash_scan();
        fresh_visit();
        /* And ask the stations in earshot whose they are. This waited for
         * a `ready` the host does not send to every page it opens, so a
         * person's own board was listed only after Look again (bench,
         * 2026-11-28). */
        discover();
        /* And keep the published firmwares here while it is open. */
        g_prefetch = 1;
    }
    flash_read();
    if (prefetch()) flash_read();
    push_flash_all();
}
