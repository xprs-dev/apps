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
static char g_view[12];          /* the panel over its page: Traffic, Packet, Tune, Channel, Sky, Use, Setup */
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

/* What it is doing, in one line. */
static void doing(char *out, unsigned cap)
{
    char e[80] = "", f[80];
    dv_json(g_radio, "error", e, sizeof e);
    f[0] = 0;
    dv_json(g_radio, "hears", f, sizeof f);      /* fewer while a satellite passes */
    if (!f[0]) freqs(f, sizeof f);
    out[0] = 0;
    if (!yes(g_radio, "plugged")) dv_cpy(out, "Not plugged in", cap);
    else if (dv_eq(e, "no permission")) dv_cpy(out, "This account may not open it", cap);
    else if (e[0]) { dv_cpy(out, "Stopped: ", cap); dv_cat(out, e, cap); }
    else if (yes(g_radio, "listening")) { dv_cpy(out, "Listening on ", cap); dv_cat(out, f, cap); dv_cat(out, " MHz", cap); }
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
static const char *use_name(void)
{
    char u[12] = "";
    dv_json(g_radio, "use", u, sizeof u);
    for (int k = 0; k < USES_N; k++) if (dv_eq(u, USES[k].id)) return USES[k].name;
    return USES[0].name;
}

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

/* What was heard and what was sent, newest first: [most] lines into [field]. */
static void draw_traffic(const char *field, int most)
{
    dv_cpy(g_out, "{\"type\":\"ui.people.set\",\"field\":\"", sizeof g_out);
    dv_cat(g_out, field, sizeof g_out);
    dv_cat(g_out, "\",\"sections\":[{\"title\":\"Traffic\",\"items\":[", sizeof g_out);
    int first = 1, n = 0;
    for (const char *p = dv_json_arr(g_radio, "traffic"); p && n < most; n++) {
        p = dv_json_next(p, g_row, sizeof g_row);
        if (!p) break;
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
    if (first) row(g_out, sizeof g_out, "none", "Nothing yet",
                   yes(g_radio, "listening") ? "What is heard shows up here."
                   : yes(g_radio, "plugged") ? "Start listening first."
                                             : "Plug it in to listen with it.",
                   "", "radar", 1, &first);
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

/* The protocols of the frequency in g_row that are on, a label each. */
static void protocol_tags(char *tags, unsigned cap)
{
    int any = 0;
    for (const char *p = dv_json_arr(g_row, "protocols"); p; ) {
        char name[24] = "";
        p = dv_json_next(p, g_item, sizeof g_item);
        if (!p || !yes(g_item, "on")) continue;
        dv_json(g_item, "name", name, sizeof name);
        word_tag(tags, cap, name);
        any = 1;
    }
    if (!any) word_tag(tags, cap, "No protocol");
}

/* The frequencies, what is let in, and where people are usually heard. The
 * lists are the core's: a protocol it learns shows up by itself. */
static void draw_tune(void)
{
    int first = 1, turns = 0;
    people("rd_channels", "Listens on");
    for (const char *p = dv_json_arr(g_radio, "tuned"); p; ) {
        p = dv_json_next(p, g_row, sizeof g_row);
        if (!p) break;
        char f[20] = "", name[80] = "", title[32], tags[160] = "";
        dv_json(g_row, "freq", f, sizeof f);
        dv_json(g_row, "name", name, sizeof name);
        dv_cpy(title, f, sizeof title);
        dv_cat(title, " MHz", sizeof title);
        if (yes(g_row, "first")) word_tag(tags, sizeof tags, "Main");
        protocol_tags(tags, sizeof tags);
        if (yes(g_row, "turns")) turns = 1;
        row(g_out, sizeof g_out, f, title, name, tags, "cell_tower", 0, &first);
    }
    dv_cat(g_out, "]}]}", sizeof g_out);
    say(g_out);
    details("rd_turns");
    if (turns) info("One after the other",
                    "These are too far apart to be heard together. The radio changes every five seconds, so some messages are missed.");
    details_end();

    people("rd_switches", "What it lets in");
    first = 1;
    for (const char *p = dv_json_arr(g_radio, "switches"); p; ) {
        p = dv_json_next(p, g_row, sizeof g_row);
        if (!p) break;
        char id[24] = "", name[80] = "", about[120] = "", proto[24] = "", tags[60] = "";
        dv_json(g_row, "id", id, sizeof id);
        dv_json(g_row, "name", name, sizeof name);
        dv_json(g_row, "about", about, sizeof about);
        dv_json(g_row, "protocol", proto, sizeof proto);
        int on = yes(g_row, "on");
        word_tag(tags, sizeof tags, on ? "On" : "Off");
        word_tag(tags, sizeof tags, proto);
        row(g_out, sizeof g_out, id, name, about, tags, on ? "check_circle" : "block", !on, &first);
    }
    dv_cat(g_out, "]}]}", sizeof g_out);
    say(g_out);

    people("rd_places", "Usual frequencies");
    first = 1;
    for (const char *p = dv_json_arr(g_state, "places"); p; ) {
        static char place[200];
        p = dv_json_next(p, place, sizeof place);
        if (!p) break;
        char fr[20] = "", name[80] = "", title[32], tags[20] = "";
        dv_json(place, "freq", fr, sizeof fr);
        dv_json(place, "name", name, sizeof name);
        dv_cpy(title, fr, sizeof title);
        dv_cat(title, " MHz", sizeof title);
        if (find_freq(fr)) word_tag(tags, sizeof tags, "On");
        row(g_out, sizeof g_out, fr, title, name, tags, tags[0] ? "check_circle" : "cell_tower", 0, &first);
    }
    dv_cat(g_out, "]}]}", sizeof g_out);
    say(g_out);
}

/* One frequency: what is listened for there, each a switch. */
static void draw_channel(void)
{
    char v[80] = "";
    if (!find_freq(g_freq)) return;
    details("rd_channel");
    dv_json(g_row, "name", v, sizeof v);
    info("Usual for", v);
    long db = num(g_row, "level") - num(g_row, "floor");
    if (yes(g_radio, "listening") && num(g_row, "level") > -120) {
        v[0] = 0; dv_cat_u(v, (unsigned long long)(db < 0 ? 0 : db), sizeof v);
        dv_cat(v, " dB above the noise", sizeof v);
        info("Signal", v);
    }
    v[0] = 0; dv_cat_u(v, (unsigned long long)num(g_row, "frames"), sizeof v);
    dv_cat(v, num(g_row, "frames") == 1 ? " packet" : " packets", sizeof v);
    info("Received", v);
    v[0] = 0; dv_json(g_radio, "silent", v, sizeof v);
    if (v[0]) { char no[100] = "Nothing: "; dv_cat(no, v, sizeof no); info("Sending", no); }
    else info("Sending", yes(g_row, "first") ? "What you say goes out here" : "Only answers to people heard here");
    details_end();
    set_flag("rd_first", "__hidden", yes(g_row, "first"));
    {
        char all[80];
        freqs(all, sizeof all);              /* reads into g_row */
        int more = 0;
        for (const char *p = all; *p; p++) if (*p == ',') more = 1;
        set_flag("rd_drop", "__hidden", !more);
        find_freq(g_freq);
    }

    people("rd_protocols", "Protocols it listens for");
    int first = 1;
    for (const char *p = dv_json_arr(g_row, "protocols"); p; ) {
        p = dv_json_next(p, g_item, sizeof g_item);
        if (!p) break;
        char id[16] = "", name[24] = "", about[120] = "", carrier[40] = "", tags[80] = "";
        dv_json(g_item, "id", id, sizeof id);
        dv_json(g_item, "name", name, sizeof name);
        dv_json(g_item, "about", about, sizeof about);
        dv_json(g_item, "carrier", carrier, sizeof carrier);
        int on = yes(g_item, "on");
        word_tag(tags, sizeof tags, on ? "On" : "Off");
        word_tag(tags, sizeof tags, carrier);
        row(g_out, sizeof g_out, id, name, about, tags, on ? "check_circle" : "block", !on, &first);
    }
    dv_cat(g_out, "]}]}", sizeof g_out);
    say(g_out);
}

/* ── Satellites ───────────────────────────────────────────────────────── */
static char g_sky[2400];         /* one satellite of the radio */

/* "14:32", with the day in front when it is not today. */
static void when(long at, char *out, unsigned cap)
{
    static const char *DAYS[] = { "Thu", "Fri", "Sat", "Sun", "Mon", "Tue", "Wed" };
    long off = (long)hal_time_utc_offset() * 60, t = at + off;
    long today = ((long)hal_time_epoch() + off) / 86400, day = t / 86400;
    unsigned n;
    out[0] = 0;
    if (day != today) {
        dv_cat(out, day == today + 1 ? "Tomorrow" : day == today - 1 ? "Yesterday" : DAYS[((day % 7) + 7) % 7], cap);
        dv_cat(out, " ", cap);
    }
    n = dv_len(out);
    if (n + 6 > cap) return;
    int h = (int)(t % 86400 / 3600), m = (int)(t % 3600 / 60);
    out[n] = (char)('0' + h / 10);
    out[n + 1] = (char)('0' + h % 10);
    out[n + 2] = ':';
    out[n + 3] = (char)('0' + m / 10);
    out[n + 4] = (char)('0' + m % 10);
    out[n + 5] = 0;
}

static void packets(char *out, long n, unsigned cap)
{
    dv_cat_u(out, (unsigned long long)n, cap);
    dv_cat(out, n == 1 ? " packet" : " packets", cap);
}

/* "34 degrees up, in the south-west, until 14:43". Empty when it is not there. */
static void overhead(char *out, unsigned cap)
{
    char w[16] = "", t[24];
    out[0] = 0;
    if (!num(g_sky, "until")) return;
    dv_json(g_sky, "towards", w, sizeof w);
    when(num(g_sky, "until"), t, sizeof t);
    long up = num(g_sky, "up");
    if (up > 0) {
        dv_cat_u(out, (unsigned long long)up, cap);
        dv_cat(out, " degrees up in the ", cap);
    } else dv_cat(out, "Rising in the ", cap);
    dv_cat(out, w, cap);
    dv_cat(out, ", until ", cap);
    dv_cat(out, t, cap);
}

static void draw_sky(void)
{
    int first = 1, any = 0;
    char place[60] = "";
    dv_json(g_radio, "place", place, sizeof place);
    people("rd_sky", "Listen when it passes");
    for (const char *p = dv_json_arr(g_radio, "sky"); p; ) {
        p = dv_json_next(p, g_sky, sizeof g_sky);
        if (!p) break;
        char id[16] = "", name[40] = "", about[120] = "";
        dv_json(g_sky, "id", id, sizeof id);
        dv_json(g_sky, "title", name, sizeof name);
        dv_json(g_sky, "info", about, sizeof about);
        int on = yes(g_sky, "follow");
        any |= on;
        row(g_out, sizeof g_out, id, name, about, on ? "\"On\"" : "\"Off\"", on ? "check_circle" : "public", !on, &first);
    }
    dv_cat(g_out, "]}]}", sizeof g_out);
    say(g_out);

    details("rd_sky_now");
    for (const char *p = any ? dv_json_arr(g_radio, "sky") : 0; p; ) {
        p = dv_json_next(p, g_sky, sizeof g_sky);
        if (!p) break;
        if (!yes(g_sky, "follow")) continue;
        char v[160] = "";
        long age = num(g_sky, "age");
        overhead(v, sizeof v);
        if (v[0]) {
            info("Overhead now", v);
            v[0] = 0; packets(v, num(g_sky, "got"), sizeof v);
            info("Heard so far", v);
        }
        if (!place[0]) info("Place", "Write below where the antenna is. Without it nobody can say when a satellite passes.");
        else if (age < 0) info("Orbit", "Not known yet. It is read over the internet, and kept.");
        else if (age > 7) {
            v[0] = 0; dv_cat_u(v, (unsigned long long)age, sizeof v);
            dv_cat(v, " days old. The times may be some minutes off until this device has internet again.", sizeof v);
            info("Orbit", v);
        }
        if (num(g_sky, "last")) {
            char t[24];
            when(num(g_sky, "last"), t, sizeof t);
            v[0] = 0; packets(v, num(g_sky, "brought"), sizeof v);
            dv_cat(v, ", ended ", sizeof v); dv_cat(v, t, sizeof v);
            info("Last pass", v);
        }
    }
    details_end();

    people("rd_sky_at", "Its frequency");
    first = 1;
    for (const char *p = dv_json_arr(g_radio, "sky"); p; ) {
        p = dv_json_next(p, g_sky, sizeof g_sky);
        if (!p) break;
        if (!yes(g_sky, "follow")) continue;
        char id[16] = "", at[20] = "";
        dv_json(g_sky, "id", id, sizeof id);
        dv_json(g_sky, "at", at, sizeof at);
        for (const char *q = dv_json_arr(g_sky, "choices"); q; ) {
            char f[20] = "", rid[40], title[32], tags[40] = "";
            q = dv_json_next(q, g_item, sizeof g_item);
            if (!q) break;
            dv_json(g_item, "freq", f, sizeof f);
            dv_cpy(rid, id, sizeof rid); dv_cat(rid, " ", sizeof rid); dv_cat(rid, f, sizeof rid);
            dv_cpy(title, f, sizeof title); dv_cat(title, " MHz", sizeof title);
            int is = dv_eq(f, at);
            if (is) word_tag(tags, sizeof tags, "Set now");
            if (yes(g_item, "usual")) word_tag(tags, sizeof tags, "Usual");
            char waits[80] = "", about[120];
            dv_json(g_item, "waits", waits, sizeof waits);
            dv_cpy(about, waits[0] ? "Not heard while it passes: " : "Your other frequencies are heard at the same time", sizeof about);
            dv_cat(about, waits, sizeof about);
            row(g_out, sizeof g_out, rid, title, about, tags, is ? "check_circle" : "cell_tower", 0, &first);
        }
    }
    dv_cat(g_out, "]}]}", sizeof g_out);
    say(g_out);
    set_flag("rd_sky_at", "__hidden", !any);

    details("rd_passes");
    int none = 1;
    for (const char *p = any ? dv_json_arr(g_radio, "sky") : 0; p; ) {
        p = dv_json_next(p, g_sky, sizeof g_sky);
        if (!p) break;
        for (const char *q = dv_json_arr(g_sky, "passes"); q; ) {
            char a[24], b[24], v[140] = "Until ", f[16] = "", t[16] = "";
            q = dv_json_next(q, g_item, sizeof g_item);
            if (!q) break;
            when(num(g_item, "start"), a, sizeof a);
            when(num(g_item, "end"), b, sizeof b);
            dv_cat(v, b + (dv_len(b) - 5), sizeof v); dv_cat(v, ", ", sizeof v);
            dv_json(g_item, "from", f, sizeof f);
            dv_json(g_item, "to", t, sizeof t);
            dv_cat_u(v, (unsigned long long)num(g_item, "top"), sizeof v);
            dv_cat(v, " degrees at its highest, ", sizeof v);
            dv_cat(v, f, sizeof v); dv_cat(v, " to ", sizeof v); dv_cat(v, t, sizeof v);
            info(a, v);
            none = 0;
        }
    }
    if (any && none && place[0]) info("Next passes", "None known yet");
    details_end();
}

/* While something is overhead its height moves; the rest stands still. */
static int sky_moved(void)
{
    static char was[160];
    char is[160] = "";
    for (const char *p = dv_json_arr(g_radio, "sky"); p; ) {
        char v[24] = "";
        p = dv_json_next(p, g_sky, sizeof g_sky);
        if (!p) break;
        static const char *const KEYS[] = { "up", "got", "until", "age", "last", "start" };
        for (unsigned k = 0; k < sizeof KEYS / sizeof KEYS[0]; k++) {
            v[0] = 0;
            dv_json(g_sky, KEYS[k], v, sizeof v);
            dv_cat(is, v, sizeof is);
            dv_cat(is, " ", sizeof is);
        }
    }
    int moved = !dv_eq(is, was);
    dv_cpy(was, is, sizeof was);
    return moved;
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
        int is = dv_eq(u, USES[k].id);
        row(g_out, sizeof g_out, USES[k].id, USES[k].name, USES[k].about, is ? "\"Set now\"" : "",
            is ? "check_circle" : USES[k].icon, 0, &first);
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
    for (const char *p = dv_json_arr(g_radio, "sky"); p; ) {
        char v[120], t[60] = "";
        p = dv_json_next(p, g_sky, sizeof g_sky);
        if (!p) break;
        overhead(v, sizeof v);
        dv_json(g_sky, "title", t, sizeof t);
        if (v[0]) info(t, v);
    }
    info("Who may use it", use_name());
    if (yes(g_radio, "simulated")) info("Simulation", "Packets go to other simulated radios, not to the antenna");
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
        draw_traffic("rd_traffic", 6);
        if (dv_eq(g_view, "Traffic")) draw_traffic("rd_all", 30);
    }
    if (all && dv_eq(g_view, "Tune")) draw_tune();
    if (all && dv_eq(g_view, "Channel")) draw_channel();
    if (dv_eq(g_view, "Sky") && (sky_moved() || all)) draw_sky();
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
    if (dv_eq(view, "Tune")) { set_text("rd_freq", "", ""); answer("rd_tuned", "", ""); }
    if (dv_eq(view, "Sky")) {
        char v[60] = "", from[12] = "";
        dv_json(g_radio, "place", v, sizeof v);
        dv_json(g_radio, "placed", from, sizeof from);
        set_text("rd_place", "", dv_eq(from, "radio") ? v : "");
        answer("rd_placed", dv_eq(from, "device") ? "Place of this device" : "", dv_eq(from, "device") ? v : "");
    }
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
    if (dv_eq(cmd, "rd_open_sky"))   { open_panel("Sky", "Satellites"); return 1; }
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
    if (dv_eq(cmd, "rd_sky_tap") || dv_eq(cmd, "rd_sky_at_tap")) {
        /* A satellite is switched, or one of its frequencies chosen: "iss 145.825". */
        int choose = dv_eq(cmd, "rd_sky_at_tap");
        char id[40] = "", at[20] = "", more[120] = ",\"sky\":\"";
        dv_json(dv_buf, choose ? "rd_sky_at_id" : "rd_sky_id", id, sizeof id);
        for (unsigned k = 0; choose && id[k]; k++)
            if (id[k] == ' ') { id[k] = 0; dv_cpy(at, id + k + 1, sizeof at); break; }
        read_state();
        if (!find(g_sel)) return 1;
        for (const char *p = dv_json_arr(g_radio, "sky"); p; ) {
            char is[16] = "";
            p = dv_json_next(p, g_sky, sizeof g_sky);
            if (!p) break;
            dv_json(g_sky, "id", is, sizeof is);
            if (!dv_eq(is, id)) continue;
            if (!choose && !yes(g_sky, "follow")) dv_json(g_sky, "at", at, sizeof at);
            dv_jesc(more, id, sizeof more);
            dv_cat(more, "\",\"at\":\"", sizeof more);
            dv_jesc(more, at, sizeof more);
            dv_cat(more, "\"", sizeof more);
            send_set(more);
            draw(1);
            break;
        }
        return 1;
    }
    if (dv_eq(cmd, "rd_place_set")) {
        char v[60] = "", more[120] = ",\"place\":\"";
        dv_json(dv_buf, "rd_place", v, sizeof v);
        dv_jesc(more, v, sizeof more);
        dv_cat(more, "\"", sizeof more);
        send_set(more);
        answer("rd_placed", g_why[0] ? "Not saved" : "Saved", g_why[0] ? g_why : v[0] ? v : "The place of this device is used");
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
        send_set(more);
        /* Refused: what was typed stays, to be corrected. */
        if (typed && !g_why[0]) set_text("rd_freq", "", "");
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
