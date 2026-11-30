/*
 * One panel for each figure on a bot's page (included by main.c, after the
 * figures themselves). A tap on a card (l_cards_tap) opens what it counts:
 *
 *   msg     Received   messages by day, the busiest, the latest with words
 *   out     Answers    answers by day, how many messages were answered, the
 *                      latest answers
 *   people  Writers    everybody who wrote: how often, last and first seen;
 *                      a tap shows that person's messages
 *   speed   Speed      how long runs take, the slowest, starts and builds
 *   errors  Errors     every recent error with when, and how often it was
 *                      switched off for them
 *
 * All of it is what the host counted (hal_bots "usage", BotRunner's
 * BotUsage.view): a script cannot change it. An older host leaves the newer
 * keys out; the panels then show what there is.
 */

static char g_panel[8];        /* the panel open (a card's id), or "" */

/* One {…} element of an array at [p], copied whole into [out]. */
static void obj_at(const char *p, char *out, unsigned cap)
{
    const char *e = p;
    int depth = 0;
    for (; *e; e++) {
        if (*e == '"') { for (e++; *e && *e != '"'; e++) if (*e == '\\' && e[1]) e++; continue; }
        if (*e == '{') depth++;
        else if (*e == '}' && --depth == 0) { e++; break; }
    }
    unsigned k = (unsigned)(e - p) < cap - 1 ? (unsigned)(e - p) : cap - 1;
    for (unsigned i = 0; i < k; i++) out[i] = p[i];
    out[k] = 0;
}

/* The numbers in the array under [key], [n] of them (0 where missing). */
static void ints_of(const char *json, const char *key, unsigned *out, unsigned n)
{
    unsigned i = 0;
    for (unsigned k = 0; k < n; k++) out[k] = 0;
    for (const char *p = arr_first(json, key); p && i < n; p = arr_next(p), i++)
        for (const char *q = p; *q >= '0' && *q <= '9'; q++) out[i] = out[i] * 10 + (unsigned)(*q - '0');
}

/* A day (days since 1970, UTC) as "Sun 29 Nov" (Hinnant's civil_from_days). */
static void day_name(char *out, unsigned cap, unsigned day)
{
    static const char *wd[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    static const char *mo[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                               "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    unsigned z = day + 719468, doe = z % 146097;
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153, d = doy - (153 * mp + 2) / 5 + 1;
    unsigned m = mp < 10 ? mp + 3 : mp - 9;
    b_cpy(out, wd[(day + 4) % 7], cap);
    b_cat(out, " ", cap);
    b_num(out, d, cap);
    b_cat(out, " ", cap);
    b_cat(out, mo[m - 1], cap);
}

static unsigned today_day(void) { return (unsigned)(hal_time_epoch() / 86400); }

/* "Today", "Yesterday" or "Sun 29 Nov", for [k] days back. */
static void days_back(char *out, unsigned cap, unsigned k)
{
    if (k == 0) b_cpy(out, "Today", cap);
    else if (k == 1) b_cpy(out, "Yesterday", cap);
    else day_name(out, cap, today_day() - k);
}

static void stats_begin(const char *field)
{
    b_cpy(g_io, "{\"type\":\"ui.stats.set\",\"field\":\"", sizeof g_io);
    b_cat(g_io, field, sizeof g_io);
    b_cat(g_io, "\",\"tiles\":[", sizeof g_io);
}

static void stats_end(void)
{
    b_cat(g_io, "]}", sizeof g_io);
    say(g_io);
}

/* A tile with a bar: [part] of [whole] (no bar when the whole is 0). */
static void bar_tile(int *first, const char *id, const char *label, unsigned value,
                     const char *hint, unsigned part, unsigned whole, const char *color)
{
    char v[16] = "";
    b_num(v, value, sizeof v);
    card_s(first, id, label, v, "", hint, "", color, 0, 0, 0, 0);
    if (!whole) return;
    unsigned pm = part >= whole ? 1000 : (unsigned)((unsigned long long)part * 1000 / whole);
    g_io[b_len(g_io) - 1] = 0; /* reopen the tile */
    b_cat(g_io, ",\"progress\":", sizeof g_io);
    if (pm >= 1000) b_cat(g_io, "1", sizeof g_io);
    else {
        char f[8] = "0.";
        if (pm < 100) b_cat(f, "0", sizeof f);
        if (pm < 10) b_cat(f, "0", sizeof f);
        b_num(f, pm, sizeof f);
        b_cat(g_io, f, sizeof g_io);
    }
    b_cat(g_io, "}", sizeof g_io);
}

/* "12%" of a part. */
static void percent(char *out, unsigned cap, unsigned part, unsigned whole)
{
    out[0] = 0;
    b_num(out, whole ? (unsigned)((unsigned long long)part * 100 / whole) : 0, cap);
    b_cat(out, "%", cap);
}

/* Eight days, today first, each with its share of the busiest as a bar. */
static void draw_days(const char *field, const char *week_key, unsigned today_n, const char *color)
{
    unsigned w[7], max = today_n;
    ints_of(g_usage, week_key, w, 7);
    for (int i = 0; i < 7; i++) if (w[i] > max) max = w[i];
    stats_begin(field);
    int first = 1;
    for (unsigned k = 0; k < 8; k++) {
        unsigned n = k == 0 ? today_n : w[7 - k];
        char id[8] = "d", label[24];
        b_num(id, k, sizeof id);
        days_back(label, sizeof label, k);
        bar_tile(&first, id, label, n, "", n, max, color);
    }
    stats_end();
}

/* A details item whose words are shown as written (code, errors). */
static void detail_mono(const char *label, const char *value)
{
    detail(label, value);
    unsigned n = b_len(g_io);
    if (n && g_io[n - 1] == '}') {
        g_io[n - 1] = 0;
        b_cat(g_io, ",\"mono\":true}", sizeof g_io);
    }
}

/* The latest rows under [key] ({ts, <who_key>, text}): "<prefix>X1ANA0 - 3 min ago". */
static void draw_latest(const char *field, const char *key, const char *who_key, const char *prefix)
{
    details_begin(field, "Latest");
    for (const char *p = arr_first(g_usage, key); p; p = arr_next(p)) {
        static char one[700];
        obj_at(p, one, sizeof one);
        char who[16] = "", text[300] = "", a[24], label[64];
        j_get(one, who_key, who, sizeof who);
        j_get(one, "text", text, sizeof text);
        ago(a, sizeof a, num_of(one, "ts"));
        b_cpy(label, prefix, sizeof label);
        b_cat(label, who[0] ? who : "?", sizeof label);
        b_cat(label, " - ", sizeof label);
        b_cat(label, a, sizeof label);
        detail(label, text[0] ? text : "(no words)");
    }
    details_end(field);
}

static void panel_received(void)
{
    unsigned today = num_of(g_usage, "inToday"), w[7], sum = today, best = today, best_k = 0;
    ints_of(g_usage, "week", w, 7);
    for (unsigned k = 1; k < 8; k++) {
        sum += w[7 - k];
        if (w[7 - k] > best) { best = w[7 - k]; best_k = k; }
    }
    char h[48], d[24], v[16] = "";
    int first = 1;
    stats_begin("r_cards");
    b_num(v, today, sizeof v);
    card_s(&first, "today", "Today", v, "", "the last 8 days", "chat", "#4FC3F7", w, today, 0, 1);
    all_time(h, sizeof h, sum / 8, " a day on average");
    card(&first, "week", "Last 8 days", sum, "", h, "bar_chart", "#4FC3F7", 0, 0, 0);
    days_back(d, sizeof d, best_k);
    card(&first, "best", "Busiest day", best, "", best ? d : "none yet", "bolt", "#4FC3F7", 0, 0, 0);
    card(&first, "all", "All time", num_of(g_usage, "in"), "", "", "history", "#4FC3F7", 0, 0, 0);
    stats_end();
    draw_days("r_days", "week", today, "#4FC3F7");
    draw_latest("r_recent", "recent", "from", "");
}

static void panel_answers(void)
{
    unsigned today = num_of(g_usage, "outToday"), in = num_of(g_usage, "in"), out = num_of(g_usage, "out");
    unsigned w[7];
    ints_of(g_usage, "weekOut", w, 7);
    char v[16] = "", h[48] = "", a[24] = "never";
    if (out) b_cpy(a, "-", sizeof a);
    int first = 1;
    stats_begin("a_cards");
    b_num(v, today, sizeof v);
    card_s(&first, "today", "Today", v, "", "the last 8 days", "send", "#81C784", w, today, 0, 1);
    card(&first, "all", "All time", out, "", "", "history", "#81C784", 0, 0, 0);
    percent(v, sizeof v, out > in ? in : out, in);
    b_num(h, out > in ? in : out, sizeof h);
    b_cat(h, " answers to ", sizeof h);
    b_num(h, in, sizeof h);
    b_cat(h, " messages", sizeof h);
    card_s(&first, "rate", "Answered", in ? v : "-", "", h, "check", "#81C784", 0, 0, 0, 0);
    const char *p = arr_first(g_usage, "answers");
    if (p) {
        static char one[700];
        obj_at(p, one, sizeof one);
        ago(a, sizeof a, num_of(one, "ts"));
    }
    card_s(&first, "last", "Last answer", a, "", "", "timer", "#81C784", 0, 0, 0, 0);
    stats_end();
    draw_days("a_days", "weekOut", today, "#81C784");
    draw_latest("a_recent", "answers", "to", "to ");
}

static void panel_writers(void)
{
    unsigned start = today_day() * 86400, fresh = 0, top_n = 0;
    char top[16] = "";
    static char one[200];
    for (const char *p = arr_first(g_usage, "who"); p; p = arr_next(p)) {
        obj_at(p, one, sizeof one);
        if (num_of(one, "f") >= start) fresh++; /* 0: wrote before writers were kept */
        if (num_of(one, "n") > top_n) { top_n = num_of(one, "n"); j_get(one, "c", top, sizeof top); }
    }
    char h[48] = "";
    int first = 1;
    stats_begin("w_cards");
    card(&first, "today", "Today", count_of("peopleTodayN", "peopleToday"), "", "wrote today", "people", "#BA68C8", 0, 0, 0);
    card(&first, "all", "All time", count_of("peopleN", "people"), "", "ever wrote", "history", "#BA68C8", 0, 0, 0);
    card(&first, "new", "New today", fresh, "", "wrote for the first time", "person_add", "#BA68C8", 0, 0, 0);
    if (top_n) {
        b_num(h, top_n, sizeof h);
        b_cat(h, top_n == 1 ? " message" : " messages", sizeof h);
    }
    card_s(&first, "top", "Writes the most", top_n ? top : "-", "", h, "star", "#BA68C8", 0, 0, 0, 0);
    stats_end();

    b_cpy(g_io, "{\"type\":\"ui.people.set\",\"field\":\"w_list\",\"sections\":[", sizeof g_io);
    if (arr_first(g_usage, "who")) {
        b_cat(g_io, "{\"title\":\"Most recent first\",\"items\":[", sizeof g_io);
        int i = 0;
        for (const char *p = arr_first(g_usage, "who"); p; p = arr_next(p), i++) {
            char c[16] = "", sub[96] = "", a[24], d[24];
            obj_at(p, one, sizeof one);
            j_get(one, "c", c, sizeof c);
            unsigned n = num_of(one, "n"), f = num_of(one, "f"), l = num_of(one, "l");
            if (n) {
                b_num(sub, n, sizeof sub);
                b_cat(sub, n == 1 ? " message - " : " messages - ", sizeof sub);
                ago(a, sizeof a, l);
                b_cat(sub, a, sizeof sub);
            }
            if (f) {
                day_name(d, sizeof d, f / 86400);
                b_cat(sub, " - since ", sizeof sub);
                b_cat(sub, d, sizeof sub);
            } else {
                b_cat(sub, n ? " - since earlier" : "wrote earlier", sizeof sub);
            }
            if (i) b_cat(g_io, ",", sizeof g_io);
            b_cat(g_io, "{\"id\":\"", sizeof g_io);
            b_jesc(g_io, c, sizeof g_io);
            b_cat(g_io, "\",\"title\":\"", sizeof g_io);
            b_jesc(g_io, c, sizeof g_io);
            b_cat(g_io, "\",\"subtitle\":\"", sizeof g_io);
            b_jesc(g_io, sub, sizeof g_io);
            b_cat(g_io, "\"", sizeof g_io);
            if (f >= start) b_cat(g_io, ",\"tags\":[\"new\"]", sizeof g_io);
            else if (l >= start) b_cat(g_io, ",\"tags\":[\"today\"]", sizeof g_io);
            b_cat(g_io, "}", sizeof g_io);
        }
        b_cat(g_io, "]}", sizeof g_io);
    }
    b_cat(g_io, "]}", sizeof g_io);
    say(g_io);
}

static void panel_speed(void)
{
    unsigned calls = num_of(g_usage, "calls"), ms = num_of(g_usage, "ms");
    unsigned worst = num_of(g_usage, "worstMs"), worst_at = num_of(g_usage, "worstAt");
    char h[96] = "", v[16] = "";
    int first = 1;
    stats_begin("p_cards");
    b_num(h, calls, sizeof h);
    b_cat(h, " runs, ", sizeof h);
    b_num(h, ms, sizeof h);
    b_cat(h, " ms in all", sizeof h);
    card(&first, "avg", "On average", calls ? ms / calls : 0, "ms a run", h, "timer", "#4DB6AC", 0, 0, 0);
    h[0] = 0;
    if (worst_at) ago(h, sizeof h, worst_at);
    card(&first, "worst", "Slowest run", worst, "ms", h, "bolt", "#4DB6AC", 0, 0, 0);
    h[0] = 0;
    if (num_of(g_usage, "startedAt")) {
        b_cpy(h, "last ", sizeof h);
        ago(v, sizeof v, num_of(g_usage, "startedAt"));
        b_cat(h, v, sizeof h);
    }
    card(&first, "starts", "Starts", num_of(g_usage, "starts"), "", h, "play", "#4DB6AC", 0, 0, 0);
    j_get(g_usage, "lastBuild", h, sizeof h);
    if (num_of(g_usage, "builtAt")) {
        b_cat(h, h[0] ? ", " : "", sizeof h);
        ago(v, sizeof v, num_of(g_usage, "builtAt"));
        b_cat(h, v, sizeof h);
    }
    card(&first, "builds", "Builds", num_of(g_usage, "builds"), "", h, "code", "#4DB6AC", 0, 0, 0);
    stats_end();

    static const char *labels[] = {"Under 10 ms", "10 to 50 ms", "50 to 200 ms", "200 ms to 1 s", "1 s or more"};
    unsigned runs[5], all = 0;
    ints_of(g_usage, "runs", runs, 5);
    for (int i = 0; i < 5; i++) all += runs[i];
    stats_begin("p_runs");
    first = 1;
    if (all) {
        for (int i = 0; i < 5; i++) {
            char id[4] = "b";
            b_num(id, (unsigned)i, sizeof id);
            /* Timed since the runner kept durations: say of how many. */
            percent(h, sizeof h, runs[i], all);
            b_cat(h, " of ", sizeof h);
            b_num(h, all, sizeof h);
            b_cat(h, all == 1 ? " run timed" : " runs timed", sizeof h);
            bar_tile(&first, id, labels[i], runs[i], h, runs[i], all, i < 3 ? "#4DB6AC" : "#FFB74D");
        }
    }
    stats_end();
}

static void panel_errors(void)
{
    unsigned errors = num_of(g_usage, "errors");
    char a[24] = "never";
    if (errors) b_cpy(a, "-", sizeof a);
    const char *p = arr_first(g_usage, "errorLog");
    static char one[800];
    if (p) {
        obj_at(p, one, sizeof one);
        ago(a, sizeof a, num_of(one, "ts"));
    }
    int first = 1;
    stats_begin("x_cards");
    card(&first, "all", "All time", errors, "", "", "error", "#EF5350", 0, 0, errors > 0);
    card(&first, "today", "Today", num_of(g_usage, "errorsToday"), "", "", "schedule", "#EF5350", 0, 0,
         num_of(g_usage, "errorsToday") > 0);
    card(&first, "stops", "Switched off", num_of(g_usage, "stops"), "",
         "after 3 errors within a minute", "block", "#EF5350", 0, 0, 0);
    card_s(&first, "last", "Last error", errors ? a : "never", "", "", "timer", "#EF5350", 0, 0, 0, 0);
    stats_end();

    details_begin("x_list", "Latest");
    int any = 0;
    for (p = arr_first(g_usage, "errorLog"); p; p = arr_next(p)) {
        char text[400] = "";
        obj_at(p, one, sizeof one);
        j_get(one, "text", text, sizeof text);
        ago(a, sizeof a, num_of(one, "ts"));
        detail_mono(a, text);
        any = 1;
    }
    /* A host that kept only the last one. */
    if (!any && errors) {
        char last[320] = "";
        j_get(g_usage, "lastError", last, sizeof last);
        detail_mono("Last", last);
    }
    details_end("x_list");
}

static const struct { const char *id, *screen, *title; void (*draw)(void); } g_panels[] = {
    {"msg", "Received", ": messages", panel_received},
    {"out", "Answers", ": answers", panel_answers},
    {"people", "Writers", ": who wrote", panel_writers},
    {"speed", "Speed", ": script time", panel_speed},
    {"errors", "Errors", ": errors", panel_errors},
};

static int panel_of(const char *id)
{
    for (unsigned i = 0; i < sizeof g_panels / sizeof g_panels[0]; i++)
        if (b_eq(g_panels[i].id, id)) return (int)i;
    return -1;
}

/* The open panel, drawn again from fresh figures. */
static void panel_draw(const char *call)
{
    int i = panel_of(g_panel);
    if (i < 0 || !usage_load(call)) return;
    g_panels[i].draw();
}

static void panel_open(const char *call, const char *id)
{
    int i = panel_of(id);
    if (i < 0) return;
    b_cpy(g_panel, id, sizeof g_panel);
    g_screen = SC_PANEL;
    open_screen(g_panels[i].screen, name_of(call), g_panels[i].title);
    panel_draw(call);
}
