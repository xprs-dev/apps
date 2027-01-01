/*
 * radios.c -- the software radios plugged into this device: a HackRF, an
 * RTL-SDR stick.
 *
 * Each is an X4 (XPRS.md 11.7.1) that this device speaks for. The core reads
 * it, understands what it hears and hands that on; this half shows what the
 * core says of it (hal_radio_state) and sends what the person set: its frequencies,
 * who may use it, whether it only simulates (hal_radio_set). It never sees a sample or a packet.
 */
#include "../hal/xprs_wasm_hal.h"
#include "wire.h"
#include "devices.h"

static char g_state[65536];
static char g_radio[30720];      /* one radio out of it */
static char g_row[1600];         /* one line of its traffic, or one frequency */
static char g_item[400];         /* one protocol of a frequency */
static char g_out[24576];
static char g_list[2048], g_was[2048];
static char g_sel[16];           /* the radio whose page is open */
static char g_frames_was[24];
static char g_view[12];          /* the panel over its page: Traffic, Packet, Tune, Channel, Use, Setup */
static char g_under[12];         /* the panel a packet was opened from */
static char g_freq[20];          /* the frequency whose panel is open */
static long g_packet;            /* the number of the packet shown */
static int  g_have;
static char g_why[160];          /* why the core refused what was set last, or "" */

static void say(const char *m) { hal_msg_send(m, dv_len(m)); }

static int yes(const char *json, const char *key)
{
    char v[8] = "";
    dv_json(json, key, v, sizeof v);
    return dv_eq(v, "true") || dv_eq(v, "1");
}

/* Is it said at all? */
static int has(const char *json, const char *key)
{
    char v[24] = "";
    return dv_json(json, key, v, sizeof v) && v[0];
}

static long num(const char *json, const char *key)
{
    char v[24] = "";
    if (!dv_json(json, key, v, sizeof v)) return 0;
    const char *p = v;
    int neg = *p == '-';
    if (neg) p++;
    long n = 0;
    for (; *p >= '0' && *p <= '9'; p++) n = n * 10 + (*p - '0');
    return neg ? -n : n;
}

static void read_state(void)
{
    int32_t n = hal_radio_state(g_state, sizeof g_state - 1);
    g_have = n > 0;
    g_state[n > 0 ? n : 0] = 0;
}

/* The radio [call] into g_radio. */
static int find(const char *call)
{
    char c[16];
    for (const char *p = dv_json_arr(g_state, "radios"); p; ) {
        p = dv_json_next(p, g_radio, sizeof g_radio);
        if (p && dv_json(g_radio, "call", c, sizeof c) && dv_eq(c, call)) return 1;
    }
    return 0;
}

int rd_has(const char *id)
{
    read_state();
    return g_have && id[0] == 'X' && id[1] == '4' && find(id);
}

/* ── Words ────────────────────────────────────────────────────────────── */
static void row(char *d, unsigned cap, const char *id, const char *title,
                const char *sub, const char *tags, const char *icon, int dim, int *first)
{
    if (!*first) dv_cat(d, ",", cap);
    *first = 0;
    dv_cat(d, "{\"id\":\"", cap);         dv_jesc(d, id, cap);
    dv_cat(d, "\",\"title\":\"", cap);    dv_jesc(d, title, cap);
    dv_cat(d, "\",\"subtitle\":\"", cap); dv_jesc(d, sub, cap);
    dv_cat(d, "\",\"tags\":[", cap);      dv_cat(d, tags, cap);
    dv_cat(d, "],\"icon\":\"", cap);      dv_cat(d, icon, cap);
    dv_cat(d, dim ? "\",\"dim\":true}" : "\"}", cap);
}

/* A row that is a setting: [kind] "switch" is on or off, "chosen" the one of several
 * that holds. The host draws the state; no icon or word stands for it. */
static void setting(const char *kind, const char *id, const char *title, const char *sub, int on, int *first)
{
    if (!*first) dv_cat(g_out, ",", sizeof g_out);
    *first = 0;
    dv_cat(g_out, "{\"id\":\"", sizeof g_out);         dv_jesc(g_out, id, sizeof g_out);
    dv_cat(g_out, "\",\"title\":\"", sizeof g_out);    dv_jesc(g_out, title, sizeof g_out);
    dv_cat(g_out, "\",\"subtitle\":\"", sizeof g_out); dv_jesc(g_out, sub, sizeof g_out);
    dv_cat(g_out, "\",\"", sizeof g_out);              dv_cat(g_out, kind, sizeof g_out);
    dv_cat(g_out, on ? "\":true}" : "\":false}", sizeof g_out);
}

/* The frequency [freq] into g_row. */
static int find_freq(const char *freq)
{
    char f[20];
    for (const char *p = dv_json_arr(g_radio, "tuned"); p; ) {
        p = dv_json_next(p, g_row, sizeof g_row);
        f[0] = 0;
        if (p && dv_json(g_row, "freq", f, sizeof f) && dv_eq(f, freq)) return 1;
    }
    return 0;
}

/* The frequencies it listens on: "144.800, 145.825". */
static void freqs(char *out, unsigned cap)
{
    out[0] = 0;
    for (const char *p = dv_json_arr(g_radio, "tuned"); p; ) {
        char f[20] = "";
        p = dv_json_next(p, g_row, sizeof g_row);
        if (!p) break;
        dv_json(g_row, "freq", f, sizeof f);
        if (out[0]) dv_cat(out, ", ", cap);
        dv_cat(out, f, cap);
    }
}

/* Where it hears now: "Listening on 144.800 MHz", and what it goes to look at when its
 * frequencies are too far apart to be heard together. */
static void hearing(char *out, unsigned cap)
{
    char now[90] = "", others[90] = "";
    for (const char *p = dv_json_arr(g_radio, "tuned"); p; ) {
        char f[20] = "";
        p = dv_json_next(p, g_row, sizeof g_row);
        if (!p) break;
        dv_json(g_row, "freq", f, sizeof f);
        char *to = yes(g_row, "turns") && !yes(g_row, "now") ? others : now;
        if (to[0]) dv_cat(to, ", ", sizeof now);
        dv_cat(to, f, sizeof now);
    }
    if (!now[0]) { dv_cpy(now, others, sizeof now); others[0] = 0; }
    dv_cpy(out, "Listening on ", cap);
    dv_cat(out, now, cap);
    dv_cat(out, " MHz", cap);
    if (others[0]) { dv_cat(out, " now. Changes with ", cap); dv_cat(out, others, cap); dv_cat(out, " MHz", cap); }
}

/* What it is doing, in one line. */
static void doing(char *out, unsigned cap)
{
    char e[80] = "";
    dv_json(g_radio, "error", e, sizeof e);
    out[0] = 0;
    if (!yes(g_radio, "plugged")) dv_cpy(out, "Not plugged in", cap);
    else if (yes(g_radio, "opening")) dv_cpy(out, "Waiting for your permission to use it", cap);
    else if (dv_eq(e, "not allowed")) dv_cpy(out, "You did not allow it. Press Start listening to be asked again", cap);
    else if (dv_eq(e, "no permission")) dv_cpy(out, "This account may not open it", cap);
    else if (e[0]) { dv_cpy(out, "Stopped: ", cap); dv_cat(out, e, cap); }
    else if (yes(g_radio, "listening")) hearing(out, cap);
    else if (yes(g_radio, "on")) dv_cpy(out, "Starting", cap);
    else dv_cpy(out, "Not listening", cap);
}

static void word_tag(char *tags, unsigned cap, const char *v);
static void answer(const char *field, const char *title, const char *text);

/* ── The one list ─────────────────────────────────────────────────────── */
static const char *sections(void)
{
    g_list[0] = 0;
    read_state();
    if (!g_have) return g_list;
    int first = 1;
    for (const char *p = dv_json_arr(g_state, "radios"); p; ) {
        p = dv_json_next(p, g_radio, sizeof g_radio);
        if (!p) break;
        char call[16] = "", name[64] = "", model[40] = "", sub[160] = "", w[100], tags[64] = "";
        dv_json(g_radio, "call", call, sizeof call);
        dv_json(g_radio, "name", name, sizeof name);
        dv_json(g_radio, "model", model, sizeof model);
        if (first) dv_cpy(g_list, "{\"title\":\"Radios on this device\",\"items\":[", sizeof g_list);
        dv_cpy(sub, call, sizeof sub);
        if (model[0] && !dv_eq(model, name)) { dv_cat(sub, " · ", sizeof sub); dv_cat(sub, model, sizeof sub); }
        doing(w, sizeof w);
        dv_cat(sub, " · ", sizeof sub);
        dv_cat(sub, w, sizeof sub);
        if (yes(g_radio, "simulated")) word_tag(tags, sizeof tags, "Simulation");
        row(g_list, sizeof g_list, call, name, sub, tags, "cell_tower", !yes(g_radio, "plugged"), &first);
    }
    /* Somebody without one has to learn from here that there is such a thing. */
    if (first && yes(g_state, "supported")) {
        dv_cpy(g_list, "{\"title\":\"Radios on this device\",\"items\":[", sizeof g_list);
        row(g_list, sizeof g_list, "_radio", "Connect a radio by USB", "An RTL-SDR stick or a HackRF. It shows up here.", "", "cell_tower", 1, &first);
    }
    if (!first) dv_cat(g_list, "]}", sizeof g_list);
    return g_list;
}

const char *rd_sections(void)
{
    dv_cpy(g_was, sections(), sizeof g_was);
    return g_list;
}

/* ── The page of one radio ────────────────────────────────────────────── */
static void set_text(const char *field, const char *suffix, const char *value)
{
    char m[260] = "{\"type\":\"ui.field.set\",\"field\":\"";
    dv_cat(m, field, sizeof m);
    dv_cat(m, suffix, sizeof m);
    dv_cat(m, "\",\"value\":\"", sizeof m);
    dv_jesc(m, value, sizeof m);
    dv_cat(m, "\"}", sizeof m);
    say(m);
}

static void set_flag(const char *field, const char *suffix, int on)
{
    char m[120] = "{\"type\":\"ui.field.set\",\"field\":\"";
    dv_cat(m, field, sizeof m);
    dv_cat(m, suffix, sizeof m);
    dv_cat(m, on ? "\",\"value\":true}" : "\",\"value\":false}", sizeof m);
    say(m);
}

static void info(const char *label, const char *value);
static void details(const char *field)
{
    dv_cpy(g_out, "{\"type\":\"ui.field.set\",\"field\":\"", sizeof g_out);
    dv_cat(g_out, field, sizeof g_out);
    dv_cat(g_out, "\",\"value\":[{\"title\":\"\",\"items\":[", sizeof g_out);
}
static void details_end(void) { dv_cat(g_out, "]}]}", sizeof g_out); say(g_out); }

/* Who may use a radio, in the words of the core (`use`) and of a person. */
static const struct { const char *id, *name, *about, *icon; } USES[] = {
    { "nobody",   "Receive only",             "Nothing is sent", "radar" },
    { "owner",    "Only me",                  "The people of this device", "person" },
    { "chosen",   "Chosen callsigns",         "You and the list below", "people" },
    { "licensed", "Everybody with a licence", "Any licensed person", "public" },
};
#define USES_N 4
static void tile(const char *id, const char *label, long value, const char *unit, const char *hint)
{
    char v[24] = "";
    if (value < 0) dv_cpy(v, "-", sizeof v);
    dv_cat_u(v, (unsigned long long)(value < 0 ? -value : value), sizeof v);
    if (g_out[dv_len(g_out) - 1] != '[') dv_cat(g_out, ",", sizeof g_out);
    dv_cat(g_out, "{\"id\":\"", sizeof g_out);        dv_cat(g_out, id, sizeof g_out);
    dv_cat(g_out, "\",\"label\":\"", sizeof g_out);   dv_cat(g_out, label, sizeof g_out);
    dv_cat(g_out, "\",\"value\":\"", sizeof g_out);   dv_cat(g_out, v, sizeof g_out);
    dv_cat(g_out, "\",\"unit\":\"", sizeof g_out);    dv_cat(g_out, unit, sizeof g_out);
    dv_cat(g_out, "\",\"hint\":\"", sizeof g_out);    dv_cat(g_out, hint, sizeof g_out);
    dv_cat(g_out, "\"}", sizeof g_out);
}

/* What became of it, in the words of the page. */
static const char *went(const char *took)
{
    if (dv_eq(took, "said")) return "Regional chat";
    if (dv_eq(took, "reported")) return "map";
    if (dv_eq(took, "taken")) return "taken in";
    if (dv_eq(took, "repeated")) return "said again";
    if (dv_eq(took, "tooSoon")) return "unchanged";
    if (dv_eq(took, "off")) return "switched off";
    if (dv_eq(took, "read")) return "private, for another pager";
    if (dv_eq(took, "toYou")) return "private, for you";
    if (dv_eq(took, "service")) return "clocks and names";
    if (dv_eq(took, "unknown")) return "unknown words";
    return "not taken in";
}

/* The clock of the day where the person is. */
static void clock_of(const char *row_json, char *out, unsigned cap)
{
    char t[24];
    out[0] = 0;
    dv_stamp(t, sizeof t, (unsigned long long)(num(row_json, "at") + (long)hal_time_utc_offset() * 60));
    if (dv_len(t) >= 19) { t[19] = 0; dv_cpy(out, t + 11, cap); }
}

static void word_tag(char *tags, unsigned cap, const char *v)
{
    if (!v[0]) return;
    dv_cat(tags, tags[0] ? ",\"" : "\"", cap);
    dv_jesc(tags, v, cap);
    dv_cat(tags, "\"", cap);
}

/* The lines of the traffic, newest first, [most] at most, into g_out: of the protocol
 * [only], or of all of them when it is "". */
static int lines(const char *only, int most)
{
    int first = 1, n = 0;
    for (const char *p = dv_json_arr(g_radio, "traffic"); p && n < most; ) {
        p = dv_json_next(p, g_row, sizeof g_row);
        if (!p) break;
        if (only[0]) {
            char k[12] = "";
            dv_json(g_row, "kind", k, sizeof k);
            if (!dv_eq(k, only)) continue;
        }
        n++;
        char from[24] = "", kind[12] = "", took[16] = "", words[300] = "", thr[24] = "", dir[6] = "", id[16] = "";
        char sub[360] = "", tags[160] = "", at[24], title[48];
        dv_json(g_row, "n", id, sizeof id);
        dv_json(g_row, "from", from, sizeof from);
        dv_json(g_row, "kind", kind, sizeof kind);
        dv_json(g_row, "took", took, sizeof took);
        dv_json(g_row, "words", words, sizeof words);
        dv_json(g_row, "through", thr, sizeof thr);
        dv_json(g_row, "dir", dir, sizeof dir);
        int out = dv_eq(dir, "out");
        clock_of(g_row, at, sizeof at);
        char fr[24] = "";
        dv_json(g_row, "freq", fr, sizeof fr);
        dv_cpy(sub, at, sizeof sub);
        dv_cat(sub, " · ", sizeof sub);
        if (fr[0]) { dv_cat(sub, fr, sizeof sub); dv_cat(sub, " MHz · ", sizeof sub); }
        dv_cat(sub, words, sizeof sub);
        word_tag(tags, sizeof tags, out ? "Sent" : "Received");
        word_tag(tags, sizeof tags, kind);
        if (!out) word_tag(tags, sizeof tags, went(took));
        if (thr[0]) { char t[40] = "through "; dv_cat(t, thr, sizeof t); word_tag(tags, sizeof tags, t); }
        dv_cpy(title, from[0] ? from : "Not understood", sizeof title);
        row(g_out, sizeof g_out, id, title, sub, tags, out ? "arrow_upward" : "arrow_downward", 0, &first);
    }
    return n;
}

/* What was heard and what was sent into [field]: [most] lines; [split] adds a section
 * for each protocol, which the page shows one at a time. */
static void draw_traffic(const char *field, int most, int split)
{
    dv_cpy(g_out, "{\"type\":\"ui.people.set\",\"field\":\"", sizeof g_out);
    dv_cat(g_out, field, sizeof g_out);
    dv_cat(g_out, split ? "\",\"sections\":[{\"title\":\"All\",\"items\":[" : "\",\"sections\":[{\"title\":\"Traffic\",\"items\":[", sizeof g_out);
    int first = lines("", most) == 0;
    if (first) row(g_out, sizeof g_out, "none", "Nothing yet",
                   yes(g_radio, "listening") ? "What is heard shows up here."
                   : yes(g_radio, "plugged") ? "Start listening first."
                                             : "Plug it in to listen with it.",
                   "", "radar", 1, &first);
    for (const char *p = split ? dv_json_arr(g_radio, "protocols") : 0; p; ) {
        char name[24] = "";
        p = dv_json_next(p, g_item, sizeof g_item);
        if (!p) break;
        if (!num(g_item, "heard")) continue;
        dv_json(g_item, "name", name, sizeof name);
        dv_cat(g_out, "]},{\"title\":\"", sizeof g_out);
        dv_jesc(g_out, name, sizeof g_out);
        dv_cat(g_out, "\",\"items\":[", sizeof g_out);
        lines(name, most);
    }
    dv_cat(g_out, "]}]}", sizeof g_out);
    say(g_out);
}

static void info(const char *label, const char *value)
{
    if (!value[0]) return;
    if (g_out[dv_len(g_out) - 1] != '[') dv_cat(g_out, ",", sizeof g_out);
    dv_cat(g_out, "{\"label\":\"", sizeof g_out);    dv_jesc(g_out, label, sizeof g_out);
    dv_cat(g_out, "\",\"value\":\"", sizeof g_out);  dv_jesc(g_out, value, sizeof g_out);
    dv_cat(g_out, "\"}", sizeof g_out);
}

/* One packet whole: the words, and the packet as it was on the air. */
static void draw_packet(void)
{
    dv_cpy(g_out, "{\"type\":\"ui.field.set\",\"field\":\"rd_packet\",\"value\":[{\"title\":\"\",\"items\":[", sizeof g_out);
    int found = 0;
    for (const char *p = dv_json_arr(g_radio, "traffic"); p; ) {
        p = dv_json_next(p, g_row, sizeof g_row);
        if (!p || num(g_row, "n") != g_packet) continue;
        char v[700] = "", d[6] = "";
        found = 1;
        dv_json(g_row, "dir", d, sizeof d);
        int out = dv_eq(d, "out");
        dv_json(g_row, "from", v, sizeof v);               info("From", v);
        v[0] = 0; dv_json(g_row, "words", v, sizeof v);    info("Words", v);
        clock_of(g_row, v, sizeof v);                      info(out ? "Sent at" : "Received at", v);
        v[0] = 0; dv_json(g_row, "freq", v, sizeof v);
        if (v[0]) { dv_cat(v, " MHz", sizeof v);           info("Frequency", v); }
        if (yes(g_row, "simulated"))                        info("Radio", "Simulated");
        v[0] = 0; dv_json(g_row, "kind", v, sizeof v);     info("Protocol", v);
        v[0] = 0; dv_json(g_row, "carrier", v, sizeof v);  info("Carried by", v);
        v[0] = 0; dv_json(g_row, "through", v, sizeof v);  info("Repeated by", v);
        if (!out) {
            char t[16] = "";
            dv_json(g_row, "took", t, sizeof t);           info("What became of it", went(t));
            char f[20] = "";
            long level = num(g_row, "level"), floor = -120;
            dv_json(g_row, "freq", f, sizeof f);
            /* The row is needed below: what is known of the frequency is read apart. */
            for (const char *q = dv_json_arr(g_radio, "tuned"); q; ) {
                static char t2[1600];
                char is[20] = "";
                q = dv_json_next(q, t2, sizeof t2);
                if (q && dv_json(t2, "freq", is, sizeof is) && dv_eq(is, f)) floor = num(t2, "floor");
            }
            long db = level - floor;
            if (db > 0 && floor > -120) {
                v[0] = 0; dv_cat_u(v, (unsigned long long)db, sizeof v);
                dv_cat(v, " dB above the noise", sizeof v); info("Signal", v);
            }
        }
        v[0] = 0; dv_json(g_row, "raw", v, sizeof v);      info("On the air", v);
        break;
    }
    if (!found) info("Now", "This packet is no longer kept");
    dv_cat(g_out, "]}]}", sizeof g_out);
    say(g_out);
}

static void people(const char *field, const char *title)
{
    dv_cpy(g_out, "{\"type\":\"ui.people.set\",\"field\":\"", sizeof g_out);
    dv_cat(g_out, field, sizeof g_out);
    dv_cat(g_out, "\",\"sections\":[{\"title\":\"", sizeof g_out);
    dv_cat(g_out, title, sizeof g_out);
    dv_cat(g_out, "\",\"items\":[", sizeof g_out);
}

/* "APRS in Europe · 12 messages an hour · 90% of the time". */
static void how_much(char *out, unsigned cap)
{
    if (has(g_row, "hourly")) {
        long n = num(g_row, "hourly");
        if (out[0]) dv_cat(out, " · ", cap);
        if (n > 0) {
            dv_cat_u(out, (unsigned long long)n, cap);
            dv_cat(out, n == 1 ? " message an hour" : " messages an hour", cap);
        } else dv_cat(out, "quiet", cap);
    }
    if (has(g_row, "share")) {
        if (out[0]) dv_cat(out, " · ", cap);
        dv_cat_u(out, (unsigned long long)num(g_row, "share"), cap);
        dv_cat(out, "% of the time", cap);
    }
}

/* Did what the page says of where it listens change? */
static int tune_moved(void)
{
    static char was[400];
    char now[400] = "";
    for (const char *p = dv_json_arr(g_radio, "tuned"); p; ) {
        p = dv_json_next(p, g_row, sizeof g_row);
        if (!p) break;
        dv_cat(now, yes(g_row, "now") ? "n" : "-", sizeof now);
        dv_cat(now, yes(g_row, "busy") ? "b" : "-", sizeof now);
        how_much(now, sizeof now);
    }
    if (dv_eq(now, was)) return 0;
    dv_cpy(was, now, sizeof was);
    return 1;
}

/* The frequencies, what is let in, and where people are usually heard. The
 * lists are the core's: a protocol it learns shows up by itself. */
static void draw_tune(void)
{
    int first = 1, turns = 0, busy = 0, known = 0, all = 0;
    char where[90] = "";
    people("rd_channels", "Listening on");
    char still[60] = "";
    dv_json(g_radio, "silent", still, sizeof still);
    for (const char *p = dv_json_arr(g_radio, "tuned"); p; ) {
        p = dv_json_next(p, g_row, sizeof g_row);
        if (!p) break;
        char f[20] = "", name[140] = "", title[32], tags[160] = "";
        dv_json(g_row, "freq", f, sizeof f);
        dv_json(g_row, "name", name, sizeof name);
        dv_cpy(title, f, sizeof title);
        dv_cat(title, " MHz", sizeof title);
        if (yes(g_row, "sky")) word_tag(tags, sizeof tags, "Satellite");
        if (yes(g_row, "first") && !still[0]) word_tag(tags, sizeof tags, "Sends here");
        all++;
        if (yes(g_row, "turns")) {
            turns = 1;
            if (yes(g_row, "now")) word_tag(tags, sizeof tags, "Listening now");
            if (has(g_row, "busy")) known = 1;
            if (yes(g_row, "busy")) {
                if (busy++) dv_cat(where, ", ", sizeof where);
                dv_cat(where, f, sizeof where);
            }
            how_much(name, sizeof name);
        }
        row(g_out, sizeof g_out, f, title, name, tags, "cell_tower", 0, &first);
        g_out[dv_len(g_out) - 1] = 0;
        dv_cat(g_out, ",\"chevron\":true}", sizeof g_out);
    }
    dv_cat(g_out, "]}]}", sizeof g_out);
    say(g_out);
    details("rd_turns");
    if (turns) {
        char w[260] = "";
        if (busy) {
            dv_cat(w, "Mostly on ", sizeof w);
            dv_cat(w, where, sizeof w);
            dv_cat(w, " MHz, where most is said.", sizeof w);
            if (busy < all) dv_cat(w, " The others are checked for one minute every ten minutes.", sizeof w);
        } else if (known) dv_cat(w, "Nothing heard yet. The radio listens for one minute on each in turn.", sizeof w);
        else dv_cat(w, "The radio stays where most is said, and checks the others.", sizeof w);
        info("Too far apart to be heard together", w);
    }
    details_end();

    people("rd_switches", "What to show");
    first = 1;
    for (const char *p = dv_json_arr(g_radio, "switches"); p; ) {
        p = dv_json_next(p, g_row, sizeof g_row);
        if (!p) break;
        char id[24] = "", name[80] = "", about[120] = "";
        dv_json(g_row, "id", id, sizeof id);
        dv_json(g_row, "name", name, sizeof name);
        dv_json(g_row, "about", about, sizeof about);
        setting("switch", id, name, about, yes(g_row, "on"), &first);
    }
    dv_cat(g_out, "]}]}", sizeof g_out);
    say(g_out);

    people("rd_places", "Presets");
    first = 1;
    for (const char *p = dv_json_arr(g_state, "places"); p; ) {
        static char place[200];
        p = dv_json_next(p, place, sizeof place);
        if (!p) break;
        char fr[20] = "", name[80] = "", title[32];
        dv_json(place, "freq", fr, sizeof fr);
        dv_json(place, "name", name, sizeof name);
        dv_cpy(title, fr, sizeof title);
        dv_cat(title, " MHz", sizeof title);
        if (find_freq(fr)) continue;         /* it has that one */
        char tags[60] = "";
        if (yes(place, "sky")) word_tag(tags, sizeof tags, "Satellite");
        row(g_out, sizeof g_out, fr, title, name, tags, "cell_tower", 0, &first);
        /* What a tap does stands on the row. */
        g_out[dv_len(g_out) - 1] = 0;
        dv_cat(g_out, ",\"action\":\"rd_places_tap\",\"actionLabel\":\"Add\"}", sizeof g_out);
    }
    dv_cat(g_out, "]}]}", sizeof g_out);
    say(g_out);
}

/* "14:32", with the day in front when it is not today. */
static void when(long at, char *out, unsigned cap)
{
    static const char *const DAYS[] = { "Thu", "Fri", "Sat", "Sun", "Mon", "Tue", "Wed" };
    long off = (long)hal_time_utc_offset() * 60, t = at + off;
    long today = ((long)hal_time_epoch() + off) / 86400, day = t / 86400;
    out[0] = 0;
    if (day != today) {
        dv_cat(out, day == today + 1 ? "tomorrow" : day == today - 1 ? "yesterday" : DAYS[day % 7], cap);
        dv_cat(out, " ", cap);
    }
    unsigned n = dv_len(out);
    if (n + 6 > cap) return;
    int h = (int)(t % 86400 / 3600), m = (int)(t % 3600 / 60);
    out[n] = (char)('0' + h / 10);
    out[n + 1] = (char)('0' + h % 10);
    out[n + 2] = ':';
    out[n + 3] = (char)('0' + m / 10);
    out[n + 4] = (char)('0' + m % 10);
    out[n + 5] = 0;
}

/* What was learned of the satellite on the frequency in g_row, by listening: it
 * stands in the row of the switch, so that nothing on the page moves with it. */
static void measured(char *v, unsigned cap)
{
    char s[12] = "", t[24];
    long n = num(g_row, "passes"), next = num(g_row, "next");
    v[0] = 0;
    if (!yes(g_row, "sky")) { dv_cpy(v, "Switch on if a satellite uses this frequency", cap); return; }
    dv_json(g_row, "shift", s, sizeof s);
    if (yes(g_row, "passing")) {
        dv_cpy(v, "Passing now, heard ", cap);
        dv_cat(v, s, cap);
        dv_cat(v, " kHz beside its frequency", cap);
    } else if (!n) dv_cpy(v, "No pass heard yet", cap);
    else {
        dv_cpy(v, "Last pass ", cap);
        when(num(g_row, "last"), t, sizeof t);
        dv_cat(v, t, cap);
        dv_cat(v, ", ", cap);
        dv_cat_u(v, (unsigned long long)num(g_row, "lasts"), cap);
        dv_cat(v, num(g_row, "lasts") == 1 ? " minute long" : " minutes long", cap);
        if (next) {
            when(next, t, sizeof t);
            dv_cat(v, ". Next about ", cap);
            dv_cat(v, t, cap);
        }
    }
}

/* Did anything change on the frequency whose page is open? The level alone moves
 * all the time and says nothing. */
static int channel_moved(void)
{
    static const char *const KEYS[] = { "frames", "sky", "shift", "passing", "passes", "last", "next" };
    static char was[120];
    char is[120], v[24];
    if (!find_freq(g_freq)) return 0;
    dv_cpy(is, g_freq, sizeof is);
    for (unsigned k = 0; k < sizeof KEYS / sizeof KEYS[0]; k++) {
        v[0] = 0;
        dv_json(g_row, KEYS[k], v, sizeof v);
        dv_cat(is, " ", sizeof is);
        dv_cat(is, v, sizeof is);
    }
    int moved = !dv_eq(is, was);
    dv_cpy(was, is, sizeof was);
    return moved;
}

/* The pagers of the person here, where the radio listens for pagers. */
static void draw_pagers(int show)
{
    set_flag("rd_pagers", "__hidden", !show);
    set_flag("rd_pager", "__hidden", !show);
    set_flag("rd_pager_add", "__hidden", !show);
    if (!show) return;
    people("rd_pagers", "Your pagers");
    int first = 1;
    for (const char *p = dv_json_arr(g_radio, "pagers"); p; ) {
        char n[12] = "", whose[24] = "";
        p = dv_json_next(p, g_item, sizeof g_item);
        if (!p) break;
        dv_json(g_item, "number", n, sizeof n);
        dv_json(g_item, "whose", whose, sizeof whose);
        if (!first) dv_cat(g_out, ",", sizeof g_out);
        first = 0;
        dv_cat(g_out, "{\"id\":\"", sizeof g_out);      dv_jesc(g_out, n, sizeof g_out);
        dv_cat(g_out, "\",\"title\":\"", sizeof g_out); dv_jesc(g_out, n, sizeof g_out);
        dv_cat(g_out, "\",\"subtitle\":\"Private messages to ", sizeof g_out); dv_jesc(g_out, whose, sizeof g_out);
        dv_cat(g_out, "\",\"icon\":\"person\",\"buttons\":[{\"icon\":\"remove\",\"action\":\"rd_pager_drop\",\"tip\":\"Remove\"}]}", sizeof g_out);
    }
    if (first) row(g_out, sizeof g_out, "none", "No pager yet", "Add its number. What is sent to it arrives in your chat, for you alone.", "", "person", 1, &first);
    dv_cat(g_out, "]}]}", sizeof g_out);
    say(g_out);
}

/* One frequency: what is listened for there, each a switch. */
static void draw_channel(void)
{
    char v[80] = "";
    if (!find_freq(g_freq)) return;
    details("rd_channel");
    dv_cat_u(v, (unsigned long long)num(g_row, "frames"), sizeof v);
    dv_cat(v, num(g_row, "frames") == 1 ? " packet" : " packets", sizeof v);
    info("Received", v);
    v[0] = 0; dv_json(g_radio, "silent", v, sizeof v);
    details_end();
    /* Where it sends is a question only for a radio that can. */
    set_flag("rd_first", "__hidden", v[0] || yes(g_row, "first"));
    {
        char all[80];
        freqs(all, sizeof all);              /* reads into g_row */
        int more = 0;
        for (const char *p = all; *p; p++) if (*p == ',') more = 1;
        set_flag("rd_drop", "__hidden", !more);
        find_freq(g_freq);
    }

    int first = 1;
    char sat[160];
    measured(sat, sizeof sat);
    people("rd_kind", "");
    setting("switch", "sky", "Satellite tracking", sat, yes(g_row, "sky"), &first);
    dv_cat(g_out, "]}]}", sizeof g_out);
    say(g_out);

    int paged = 0;
    people("rd_protocols", "Protocols");
    first = 1;
    for (const char *p = dv_json_arr(g_row, "protocols"); p; ) {
        p = dv_json_next(p, g_item, sizeof g_item);
        if (!p) break;
        char id[16] = "", name[24] = "", about[120] = "";
        dv_json(g_item, "id", id, sizeof id);
        dv_json(g_item, "name", name, sizeof name);
        dv_json(g_item, "about", about, sizeof about);
        setting("switch", id, name, about, yes(g_item, "on"), &first);
        if (dv_eq(id, "pagers") && yes(g_item, "on")) paged = 1;
    }
    dv_cat(g_out, "]}]}", sizeof g_out);
    say(g_out);
    draw_pagers(paged);
}

/* Who may use it, and for "Chosen callsigns" the list of them. */
static void draw_use(void)
{
    char u[12] = "", op[16] = "";
    dv_json(g_radio, "use", u, sizeof u);
    dv_json(g_radio, "operator", op, sizeof op);
    people("rd_use", "Who may send with this radio");
    int first = 1;
    for (int k = 0; k < USES_N; k++) {
        setting("chosen", USES[k].id, USES[k].name, USES[k].about, dv_eq(u, USES[k].id), &first);
    }
    dv_cat(g_out, "]}]}", sizeof g_out);
    say(g_out);

    details("rd_operator");
    char by[90] = "";
    dv_cpy(by, op, sizeof by);
    dv_cat(by, ". Everything it sends goes out under this callsign.", sizeof by);
    if (!dv_eq(u, "nobody"))
        info("Operator", op[0] ? by : "Nothing is sent yet: your profile has no licensed callsign. Whoever transmits needs one.");
    details_end();

    int chosen = dv_eq(u, "chosen");
    set_flag("rd_allowed", "__hidden", !chosen);
    set_flag("rd_allow", "__hidden", !chosen);
    set_flag("rd_allow_add", "__hidden", !chosen);
    if (!chosen) return;
    people("rd_allowed", "Chosen callsigns");
    first = 1;
    char all[1100] = "";
    dv_json_list(g_radio, "allowed", all, sizeof all);
    for (const char *p = all; *p; ) {
        char c[24];
        unsigned n = 0;
        while (*p && *p != ',') { if (*p != ' ' && n < sizeof c - 1) c[n++] = *p; p++; }
        c[n] = 0;
        if (*p) p++;
        if (!n) continue;
        if (!first) dv_cat(g_out, ",", sizeof g_out);
        first = 0;
        dv_cat(g_out, "{\"id\":\"", sizeof g_out);       dv_jesc(g_out, c, sizeof g_out);
        dv_cat(g_out, "\",\"title\":\"", sizeof g_out);  dv_jesc(g_out, c, sizeof g_out);
        dv_cat(g_out, "\",\"icon\":\"person\",\"buttons\":[{\"icon\":\"remove\",\"action\":\"rd_disallow\",\"tip\":\"Remove\"}]}", sizeof g_out);
    }
    if (first) row(g_out, sizeof g_out, "none", "Nobody yet", "Write a callsign below and add it.", "", "person", 1, &first);
    dv_cat(g_out, "]}]}", sizeof g_out);
    say(g_out);
}

/* The protocols, each a switch, with what was heard of it: this is where somebody
 * says what they want to listen to. The core finds the frequency. */
static void draw_listen(void)
{
    people("rd_listen", "Listen for");
    int first = 1;
    for (const char *p = dv_json_arr(g_radio, "protocols"); p; ) {
        p = dv_json_next(p, g_item, sizeof g_item);
        if (!p) break;
        char id[16] = "", name[24] = "", sub[200] = "", f[60] = "", at[24];
        dv_json(g_item, "id", id, sizeof id);
        dv_json(g_item, "name", name, sizeof name);
        int on = yes(g_item, "on");
        long heard = num(g_item, "heard");
        if (on) {
            dv_json(g_item, "freqs", f, sizeof f);
            dv_cpy(sub, f, sizeof sub);
            dv_cat(sub, " MHz · ", sizeof sub);
            if (heard) {
                dv_cat_u(sub, (unsigned long long)heard, sizeof sub);
                dv_cat(sub, " received, last at ", sizeof sub);
                char t[24];
                dv_stamp(t, sizeof t, (unsigned long long)(num(g_item, "last") + (long)hal_time_utc_offset() * 60));
                at[0] = 0;
                if (dv_len(t) >= 16) { t[16] = 0; dv_cpy(at, t + 11, sizeof at); }
                dv_cat(sub, at, sizeof sub);
            } else dv_cat(sub, "nothing received yet", sizeof sub);
        } else {
            dv_json(g_item, "about", sub, sizeof sub);
            dv_json(g_item, "usual", f, sizeof f);
            dv_cat(sub, " · ", sizeof sub);
            dv_cat(sub, f, sizeof sub);
            dv_cat(sub, " MHz", sizeof sub);
        }
        setting("switch", id, name, sub, on, &first);
    }
    dv_cat(g_out, "]}]}", sizeof g_out);
    say(g_out);
}

static void draw(int all)
{
    if (!g_sel[0] || !hal_ui_attached()) return;
    read_state();
    if (!g_have || !find(g_sel)) { details("rd_now"); info("Now", "This radio is gone"); details_end(); return; }
    char w[200], e[80] = "", seen[24] = "";
    doing(w, sizeof w);
    dv_json(g_radio, "error", e, sizeof e);
    if (dv_eq(e, "no permission"))
        dv_cat(w, ". The system keeps it for other accounts.", sizeof w);
    details("rd_now");
    info("Now", w);
    if (yes(g_radio, "simulated")) info("Simulation", "It hears other simulated radios, and no antenna");
    details_end();
    int on = yes(g_radio, "on"), listening = yes(g_radio, "listening");
    int here = yes(g_radio, "plugged");
    set_flag("rd_start", "__hidden", !here || (on && !e[0]));
    set_flag("rd_stop", "__hidden", !here || !on || e[0]);
    set_flag("rd_forget", "__hidden", here);

    dv_cpy(g_out, "{\"type\":\"ui.stats.set\",\"field\":\"rd_stats\",\"tiles\":[", sizeof g_out);
    if (listening) {
        /* The strongest of its frequencies. */
        long best = -1;
        for (const char *p = dv_json_arr(g_radio, "tuned"); p; ) {
            p = dv_json_next(p, g_row, sizeof g_row);
            if (!p || num(g_row, "level") <= -120) continue;
            long db = num(g_row, "level") - num(g_row, "floor");
            if (db > best) best = db;
        }
        if (best >= 0) tile("rd1", "Signal", best, "dB", "above the noise");
    }
    tile("rd2", "Received", num(g_radio, "frames"), "", "packets");
    char still[60] = "";
    dv_json(g_radio, "silent", still, sizeof still);
    tile("rd3", "Sent", num(g_radio, "sent"), "", still[0] ? still : "packets");
    dv_cat(g_out, "]}", sizeof g_out);
    say(g_out);

    /* The traffic is drawn again when there is some, not at every level. */
    dv_cat_u(seen, (unsigned long long)(num(g_radio, "frames") + num(g_radio, "sent")), sizeof seen);
    if (all || !dv_eq(seen, g_frames_was)) {
        dv_cpy(g_frames_was, seen, sizeof g_frames_was);
        draw_listen();
        draw_traffic("rd_traffic", 8, 0);
        if (dv_eq(g_view, "Traffic")) draw_traffic("rd_all", 36, 1);
    }
    if (dv_eq(g_view, "Tune") && (tune_moved() || all)) draw_tune();
    if (dv_eq(g_view, "Channel") && (channel_moved() || all)) draw_channel();
    if (all && dv_eq(g_view, "Use")) draw_use();
    if (all && dv_eq(g_view, "Packet")) draw_packet();
}

/* What a person types in is filled in as its panel opens, and left alone. */
static void fill(void)
{
    char v[64] = "";
    dv_json(g_radio, "nick", v, sizeof v);
    set_text("rd_name", "", v);
    set_flag("rd_sim", "", yes(g_radio, "simulated"));
    set_flag("rd_sim", "__hidden", !yes(g_radio, "antenna"));
    long g = num(g_radio, "gain");
    set_text("rd_gain", "", g <= 30 ? "20" : g <= 50 ? "40" : g <= 70 ? "60" : g <= 90 ? "80" : "100");
}

static void open_screen(const char *name, const char *title)
{
    char m[200] = "{\"type\":\"ui.screen.open\",\"name\":\"";
    dv_cat(m, name, sizeof m);
    dv_cat(m, "\",\"title\":\"", sizeof m);
    dv_jesc(m, title, sizeof m);
    dv_cat(m, "\"}", sizeof m);
    dv_front(DV_RD);
    say(m);
}

static void open_page(void)
{
    char t[90] = "";
    read_state();
    find(g_sel);
    dv_json(g_radio, "name", t, sizeof t);
    dv_cat(t, " · ", sizeof t);
    dv_cat(t, g_sel, sizeof t);
    g_view[0] = 0;
    open_screen("Radio", t);
    draw(1);
}

static void open_panel(const char *view, const char *title)
{
    char name[24] = "Radio";
    dv_cat(name, view, sizeof name);
    dv_cpy(g_view, view, sizeof g_view);
    open_screen(name, title);
    read_state();
    find(g_sel);
    if (dv_eq(view, "Setup")) fill();
    if (dv_eq(view, "Tune")) { set_text("rd_freq", "", ""); set_flag("rd_new_sky", "", 0); answer("rd_tuned", "", ""); }
    if (dv_eq(view, "Channel")) { set_text("rd_pager", "", ""); answer("rd_pager_why", "", ""); }
    if (dv_eq(view, "Use"))  { set_text("rd_allow", "", ""); answer("rd_allowed_why", "", ""); }
    draw(1);
}

void rd_open(const char *id)
{
    if (!rd_has(id)) return;
    dv_cpy(g_sel, id, sizeof g_sel);
    open_page();
}

int rd_screen(void) { return g_sel[0] != 0; }

/* ── What the shell hands over ────────────────────────────────────────── */
static void open_channel(const char *freq)
{
    char t[32];
    dv_cpy(g_freq, freq, sizeof g_freq);
    dv_cpy(t, freq, sizeof t);
    dv_cat(t, " MHz", sizeof t);
    open_panel("Channel", t);
}

static void send_set(const char *more)
{
    char m[400] = "{\"radio\":\"", why[160] = "";
    dv_cat(m, g_sel, sizeof m);
    dv_cat(m, "\"", sizeof m);
    dv_cat(m, more, sizeof m);
    dv_cat(m, "}", sizeof m);
    int32_t n = hal_radio_set(m, dv_len(m), why, sizeof why - 1);
    why[n > 0 ? n : 0] = 0;
    dv_cpy(g_why, why, sizeof g_why);
}

/* What came of it, below the button that was pressed. */
static void answer(const char *field, const char *title, const char *text)
{
    char m[420] = "{\"type\":\"ui.field.set\",\"field\":\"";
    dv_cat(m, field, sizeof m);
    if (!text[0]) { dv_cat(m, "\",\"value\":[]}", sizeof m); say(m); return; }
    dv_cat(m, "\",\"value\":[{\"title\":\"\",\"items\":[{\"label\":\"", sizeof m);
    dv_jesc(m, title, sizeof m);
    dv_cat(m, "\",\"value\":\"", sizeof m);
    dv_jesc(m, text, sizeof m);
    dv_cat(m, "\"}]}]}", sizeof m);
    say(m);
}

int rd_command(const char *cmd)
{
    if (dv_eq(cmd, "ready") || dv_eq(cmd, "refresh")) {
        hal_radio_scan();
        return 0;                 /* the other halves want it too */
    }
    if (dv_eq(cmd, "screen_closed") || dv_eq(cmd, "back")) {
        if (!g_sel[0]) return 0;
        /* A panel goes back to where it was opened from, the page to the list. */
        if (dv_eq(g_view, "Packet") && dv_eq(g_under, "Traffic")) open_panel("Traffic", "All traffic");
        else if (dv_eq(g_view, "Channel")) open_panel("Tune", "Frequencies");
        else if (g_view[0]) open_page();
        else g_sel[0] = 0;
        return 1;
    }
    if (!g_sel[0]) return 0;
    if (dv_eq(cmd, "rd_start")) { send_set(",\"on\":true"); draw(1); return 1; }
    if (dv_eq(cmd, "rd_stop"))  { send_set(",\"on\":false"); draw(1); return 1; }
    if (dv_eq(cmd, "rd_open_all"))   { open_panel("Traffic", "All traffic"); return 1; }
    if (dv_eq(cmd, "rd_open_tune"))  { open_panel("Tune", "Frequencies"); return 1; }
    if (dv_eq(cmd, "rd_open_use"))   { open_panel("Use", "Who may use it"); return 1; }
    if (dv_eq(cmd, "rd_use_tap")) {
        char id[16] = "", more[40] = ",\"use\":\"";
        dv_json(dv_buf, "rd_use_id", id, sizeof id);
        dv_jesc(more, id, sizeof more);
        dv_cat(more, "\"", sizeof more);
        send_set(more);
        answer("rd_allowed_why", "", "");
        draw(1);
        return 1;
    }
    if (dv_eq(cmd, "rd_allow_add") || dv_eq(cmd, "rd_disallow")) {
        int add = dv_eq(cmd, "rd_allow_add");
        char c[40] = "", more[80] = ",\"";
        dv_json(dv_buf, add ? "rd_allow" : "rd_allowed_id", c, sizeof c);
        dv_cat(more, add ? "allow\":\"" : "disallow\":\"", sizeof more);
        dv_jesc(more, c, sizeof more);
        dv_cat(more, "\"", sizeof more);
        send_set(more);
        answer("rd_allowed_why", "Not added", g_why);
        if (add && !g_why[0]) set_text("rd_allow", "", "");
        draw(1);
        return 1;
    }
    if (dv_eq(cmd, "rd_pager_add") || dv_eq(cmd, "rd_pager_drop")) {
        int add = dv_eq(cmd, "rd_pager_add");
        char n[20] = "", more[60] = ",\"";
        dv_json(dv_buf, add ? "rd_pager" : "rd_pagers_id", n, sizeof n);
        dv_cat(more, add ? "pager\":\"" : "noPager\":\"", sizeof more);
        dv_jesc(more, n, sizeof more);
        dv_cat(more, "\"", sizeof more);
        send_set(more);
        answer("rd_pager_why", "Not added", g_why);
        if (add && !g_why[0]) set_text("rd_pager", "", "");
        draw(1);
        return 1;
    }
    if (dv_eq(cmd, "rd_first") || dv_eq(cmd, "rd_drop")) {
        char more[60] = ",\"";
        int drop = dv_eq(cmd, "rd_drop");
        dv_cat(more, drop ? "remove\":\"" : "first\":\"", sizeof more);
        dv_jesc(more, g_freq, sizeof more);
        dv_cat(more, "\"", sizeof more);
        send_set(more);
        if (drop && !g_why[0]) open_panel("Tune", "Frequencies");
        else draw(1);
        return 1;
    }
    if (dv_eq(cmd, "rd_channels_tap")) {
        char id[20] = "";
        dv_json(dv_buf, "rd_channels_id", id, sizeof id);
        if (id[0] >= '0' && id[0] <= '9') open_channel(id);
        return 1;
    }
    if (dv_eq(cmd, "rd_open_setup")) { open_panel("Setup", "Settings"); return 1; }
    if (dv_eq(cmd, "rd_traffic_tap") || dv_eq(cmd, "rd_all_tap")) {
        char id[16] = "";
        dv_json(dv_buf, dv_eq(cmd, "rd_all_tap") ? "rd_all_id" : "rd_traffic_id", id, sizeof id);
        if (id[0] < '0' || id[0] > '9') return 1;
        g_packet = 0;
        for (const char *q = id; *q >= '0' && *q <= '9'; q++) g_packet = g_packet * 10 + (*q - '0');
        dv_cpy(g_under, g_view, sizeof g_under);
        open_panel("Packet", "Packet");
        return 1;
    }
    if (dv_eq(cmd, "rd_listen_tap")) {
        char id[16] = "", more[90] = ",\"protocol\":\"";
        dv_json(dv_buf, "rd_listen_id", id, sizeof id);
        read_state();
        if (!find(g_sel)) return 1;
        for (const char *p = dv_json_arr(g_radio, "protocols"); p; ) {
            char is[16] = "";
            p = dv_json_next(p, g_item, sizeof g_item);
            if (!p) break;
            dv_json(g_item, "id", is, sizeof is);
            if (!dv_eq(is, id)) continue;
            dv_jesc(more, id, sizeof more);
            dv_cat(more, yes(g_item, "on") ? "\",\"listen\":false" : "\",\"listen\":true", sizeof more);
            send_set(more);
            answer("rd_listen_why", "Not added", g_why);
            draw(1);
            break;
        }
        return 1;
    }
    if (dv_eq(cmd, "rd_protocols_tap")) {
        char id[16] = "", more[120] = ",\"freq\":\"";
        dv_json(dv_buf, "rd_protocols_id", id, sizeof id);
        read_state();
        if (!find(g_sel) || !find_freq(g_freq)) return 1;
        for (const char *p = dv_json_arr(g_row, "protocols"); p; ) {
            char is[16] = "";
            p = dv_json_next(p, g_item, sizeof g_item);
            if (!p) break;
            dv_json(g_item, "id", is, sizeof is);
            if (!dv_eq(is, id)) continue;
            dv_jesc(more, g_freq, sizeof more);
            dv_cat(more, "\",\"protocol\":\"", sizeof more);
            dv_jesc(more, id, sizeof more);
            dv_cat(more, yes(g_item, "on") ? "\",\"listen\":false" : "\",\"listen\":true", sizeof more);
            send_set(more);
            draw(1);
            break;
        }
        return 1;
    }
    if (dv_eq(cmd, "rd_kind_tap")) {
        char more[90] = ",\"freq\":\"";
        read_state();
        if (!find(g_sel) || !find_freq(g_freq)) return 1;
        dv_jesc(more, g_freq, sizeof more);
        dv_cat(more, yes(g_row, "sky") ? "\",\"sky\":false" : "\",\"sky\":true", sizeof more);
        send_set(more);
        draw(1);
        return 1;
    }
    if (dv_eq(cmd, "rd_switches_tap")) {
        char id[24] = "", more[60] = ",\"";
        dv_json(dv_buf, "rd_switches_id", id, sizeof id);
        read_state();
        if (!find(g_sel)) return 1;
        for (const char *p = dv_json_arr(g_radio, "switches"); p; ) {
            char is[24] = "";
            p = dv_json_next(p, g_row, sizeof g_row);
            if (!p) break;
            dv_json(g_row, "id", is, sizeof is);
            if (!dv_eq(is, id)) continue;
            dv_jesc(more, id, sizeof more);
            dv_cat(more, yes(g_row, "on") ? "\":false" : "\":true", sizeof more);
            send_set(more);
            draw(1);
            break;
        }
        return 1;
    }
    if (dv_eq(cmd, "rd_forget")) {
        send_set(",\"forget\":true");
        read_state();
        if (!find(g_sel)) { g_sel[0] = 0; say("{\"type\":\"ui.screen.close\"}"); }
        return 1;
    }
    if (dv_eq(cmd, "rd_places_tap") || dv_eq(cmd, "rd_tune")) {
        int typed = dv_eq(cmd, "rd_tune");
        char v[32] = "", more[80] = ",\"add\":\"";
        dv_json(dv_buf, typed ? "rd_freq" : "rd_places_id", v, sizeof v);
        read_state();
        /* One it has already: a tap shows it. */
        if (!typed && find(g_sel) && find_freq(v)) { open_channel(v); return 1; }
        dv_jesc(more, v, sizeof more);
        dv_cat(more, "\"", sizeof more);
        if (typed) {
            dv_cat(more, yes(dv_buf, "rd_new_sky") ? ",\"sky\":true" : ",\"sky\":false", sizeof more);
        }
        send_set(more);
        /* Refused: what was typed stays, to be corrected. */
        if (typed && !g_why[0]) { set_text("rd_freq", "", ""); set_flag("rd_new_sky", "", 0); }
        answer("rd_tuned", "Not added", g_why);
        draw(1);
        return 1;
    }
    if (dv_eq(cmd, "rd_save")) {
        char v[64], more[300] = ",\"nick\":\"";
        v[0] = 0; dv_json(dv_buf, "rd_name", v, sizeof v);
        dv_jesc(more, v, sizeof more);
        dv_cat(more, "\",\"gain\":", sizeof more);
        v[0] = 0; dv_json(dv_buf, "rd_gain", v, sizeof v);
        dv_cat(more, v[0] >= '1' && v[0] <= '9' ? v : "60", sizeof more);
        read_state();
        if (find(g_sel) && yes(g_radio, "antenna"))
            dv_cat(more, yes(dv_buf, "rd_sim") ? ",\"simulate\":true" : ",\"simulate\":false", sizeof more);
        send_set(more);
        read_state();
        if (find(g_sel)) open_page();
        return 1;
    }
    return 0;
}

void rd_event(void)
{
    if (!dv_eq(dv_topic, "core.radio")) return;
    if (g_sel[0]) { draw(0); return; }
    /* The level moves every two seconds; the list says none of it. */
    if (!dv_eq(sections(), g_was)) dv_list_dirty();
}

/* A headless engine has no list to draw and is not woken for one. */
void rd_init(void)
{
    g_sel[0] = g_view[0] = g_was[0] = 0;
    if (hal_ui_attached()) dv_sub(DV_RD, "core.radio", 1);
}
