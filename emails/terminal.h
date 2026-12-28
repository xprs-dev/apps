/* The Emails wapp in a terminal (apps/wapps.md 6.1): included by main.c, whose
 * mail, folders and sending it uses. The wapp's own folder is the inbox, with the
 * other folders above it; a mail is a folder too, gone into by the number in the
 * list that was shown last, or by words of its title; a mail is written line by line and goes only after a
 * yes. What is read here is shown as it was written: Markdown stays Markdown,
 * and whoever gets a mail written here sees it formatted. */

/* ── what is kept between logins ───────────────────────────────────────
 *
 * The mails themselves are read back from the archives at each login. Kept
 * here is only what was done with them, a line each: the id of a mail, and its
 * folder when that is not where it arrived ("x": deleted for good). No
 * subject, no address, no words. */

static const char MARKS[] = "marks";
static sb_t g_marks;

static void marks_load(void)
{
    uint32_t n = hal_kv_size(MARKS, sizeof MARKS - 1);
    sb_clear(&g_marks);
    if (!n) return;
    sb_reserve(&g_marks, n + 1);
    n = hal_kv_get(MARKS, sizeof MARKS - 1, g_marks.p, n);
    g_marks.n = n;
    g_marks.p[n] = 0;
    /* A line that begins with + is a folder of the person's own. */
    for (const char *l = sb_str(&g_marks); *l;) {
        size_t k = strcspn(l, "\n");
        if (*l == '+' && k > 1) {
            sb_t nm = {0}, p = {0};
            sb_putn(&nm, l + 1, k - 1);
            sb_putc(&p, '[');
            sb_jsonz(&p, sb_str(&nm));
            sb_puts(&p, ",0]");
            db_exec("INSERT OR IGNORE INTO folders (name, ts) VALUES (?, ?)", &p);
            sb_free(&nm);
            sb_free(&p);
        }
        l += k;
        if (*l) l++;
    }
}

/* What was done with the mail [id]: 0 nothing, 1 read, with its folder in
 * [folder] when it is not where it arrived. */
static int marked(const char *id, char *folder, size_t cap)
{
    size_t n = strlen(id);
    folder[0] = 0;
    if (!n || !g_marks.n) return 0;
    for (const char *l = sb_str(&g_marks); *l;) {
        size_t k = strcspn(l, "\n");
        if (k >= n && memcmp(l, id, n) == 0 && (k == n || l[n] == ' ')) {
            if (k > n + 1) {
                size_t f = k - n - 1;
                if (f >= cap) f = cap - 1;
                memcpy(folder, l + n + 1, f);
                folder[f] = 0;
            }
            return 1;
        }
        l += k;
        if (*l) l++;
    }
    return 0;
}

static void marks_save(void)
{
    sb_t rows = {0}, b = {0}, t = {0}, f = {0}, me = {0};
    db_query("SELECT name FROM folders ORDER BY name LIMIT 50", 0, &rows);
    const char *it = sb_str(&rows), *e = it + rows.n, *o;
    while ((o = next_obj(&it, e)) != 0) {
        get_s(o, e, "name", &t);
        sb_putc(&b, '+');
        sb_puts(&b, sb_str(&t));
        sb_putc(&b, '\n');
    }
    /* Only what an archive will hand over again (`gateway` is empty for what
     * was written here): a draft is not. */
    db_query("SELECT id, folder, me FROM mail WHERE gateway <> '' AND"
             " (unread = 0 OR folder <> 'inbox') ORDER BY ts DESC LIMIT 900", 0, &rows);
    it = sb_str(&rows);
    e = it + rows.n;
    while ((o = next_obj(&it, e)) != 0) {
        get_s(o, e, "id", &t);
        get_s(o, e, "folder", &f);
        get_s(o, e, "me", &me);
        sb_puts(&b, sb_str(&t));
        if (!eq(sb_str(&f), me.n ? "sent" : "inbox")) {
            sb_putc(&b, ' ');
            sb_puts(&b, sb_str(&f));
        }
        sb_putc(&b, '\n');
    }
    if (b.n) hal_kv_set(MARKS, sizeof MARKS - 1, sb_str(&b), (uint32_t)b.n);
    else hal_kv_delete(MARKS, sizeof MARKS - 1);
    sb_clear(&g_marks);
    sb_putn(&g_marks, sb_str(&b), b.n);
    sb_free(&rows);
    sb_free(&b);
    sb_free(&t);
    sb_free(&f);
    sb_free(&me);
}

/* ── printing ──────────────────────────────────────────────────────── */

/* [s] as lines, each whole however long: cli_print takes a couple of thousand
 * bytes, so a longer one is cut at a space. */
static void print_text(const char *s)
{
    for (;;) {
        size_t n = strcspn(s, "\n"), left = n;
        const char *p = s;
        do {
            size_t k = left;
            if (k > 1000) {
                k = 1000;
                while (k > 600 && p[k] != ' ') k--;
                if (p[k] != ' ') {
                    k = 1000;
                    while (k > 900 && ((unsigned char)p[k] & 0xC0) == 0x80) k--;
                }
            }
            char line[1004];
            memcpy(line, p, k);
            line[k] = 0;
            if (k && line[k - 1] == '\r') line[k - 1] = 0;
            cli_print(line);
            p += k;
            left -= k;
            if (left && *p == ' ') { p++; left--; }
        } while (left);
        s += n;
        if (!*s) return;
        s++;
    }
}

static void print_pair(const char *label, const char *value)
{
    if (!value[0]) return;
    sb_t b = {0};
    sb_puts(&b, label);
    sb_puts(&b, value);
    print_text(sb_str(&b));
    sb_free(&b);
}

/* When a mail came, in six columns: 14:05 today, 27 Dec, and 2025 in another year. */
static void when_short(char *o, size_t cap, long long ts)
{
    static const char MONTHS[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    cli_moment m = cli_moment_of((unsigned long long)ts);
    cli_moment now = cli_moment_of((unsigned long long)hal_time_epoch());
    int mon = (m.day[5] - '0') * 10 + m.day[6] - '0';
    o[0] = 0;
    if (cap < 8) return;
    if (eq(m.day, now.day)) { memcpy(o, m.time, 5); o[5] = 0; }
    else if (strncmp(m.day, now.day, 4) != 0 || mon < 1 || mon > 12) { memcpy(o, m.day, 4); o[4] = 0; }
    else {
        o[0] = m.day[8] == '0' ? ' ' : m.day[8];
        o[1] = m.day[9];
        o[2] = ' ';
        memcpy(o + 3, MONTHS + (mon - 1) * 3, 3);
        o[6] = 0;
    }
}

static int g_cols = 80, g_colors;  /* the terminal, as the last command said it */

/* [text] in [width] columns of a line, cut or filled, in the colour [ink]. */
static void cell(sb_t *b, sb_t *inks, const char *text, int width, int right, const char *ink)
{
    int n = 0, more = 0, i = 0;
    for (const char *p = text; *p; p++) if (((unsigned char)*p & 0xC0) != 0x80) n++;
    if (n > width) { more = width > 12; n = width; }
    for (int k = n; right && k < width; k++) { sb_putc(b, ' '); sb_puts(inks, "00"); }
    int keep = more ? n - 3 : n;
    for (const char *p = text; *p; p++) {
        int begins = ((unsigned char)*p & 0xC0) != 0x80;
        if (begins && i == keep) break;
        if (begins) { i++; sb_puts(inks, ink); }
        sb_putc(b, (unsigned char)*p < 32 ? ' ' : *p);
    }
    for (int k = 0; more && k < 3; k++) { sb_putc(b, '.'); sb_puts(inks, ink); }
    for (int k = n; !right && k < width; k++) { sb_putc(b, ' '); sb_puts(inks, "00"); }
}
static void print_cells(sb_t *b, sb_t *inks)
{
    while (b->n && b->p[b->n - 1] == ' ') { b->p[--b->n] = 0; inks->n -= 2; inks->p[inks->n] = 0; }
    if (g_colors) cli_print_ink(sb_str(b), sb_str(inks));
    else cli_print(sb_str(b));
    sb_free(b);
    sb_free(inks);
}

/* The title of a mail, or its first words, and whether it did not go. */
static void title_of(sb_t *b, const char *o, const char *e)
{
    sb_t t = {0}, why = {0}, f = {0};
    get_s(o, e, "why", &why);
    get_s(o, e, "folder", &f);
    if (why.n && eq(sb_str(&f), "outbox")) sb_puts(b, "(not sent) ");
    get_s(o, e, "subject", &t);
    if (t.n) {
        sb_puts(b, sb_str(&t));
    } else {
        sb_t w = {0};
        get_s(o, e, "body", &t);
        first_words(&w, sb_str(&t), 60);
        sb_puts(b, w.n ? sb_str(&w) : "(no title)");
        sb_free(&w);
    }
    sb_free(&t);
    sb_free(&why);
    sb_free(&f);
}
/* Who it came from, or whom it goes to. */
static void other_of(sb_t *b, const char *o, const char *e)
{
    sb_t t = {0};
    int ours = is_ours(o, e);
    get_s(o, e, "name", &t);
    if (ours || !t.n) get_s(o, e, "peer", &t);
    if (ours) sb_puts(b, "to ");
    sb_puts(b, t.n ? sb_str(&t) : "nobody yet");
    sb_free(&t);
}

/* One mail on one line:  * 2  Meeting on Friday     Tom Berg     27 Dec */
static void mail_row(int number, const char *o, const char *e)
{
    sb_t b = {0}, inks = {0}, t = {0};
    char no[12], when[8];
    int fresh = get_n(o, e, "unread") != 0;
    int room = g_cols - 1 - 6 - 8, who = room / 3;
    if (who < 8) who = 8;
    if (who > 26) who = 26;
    int title = room - who - 2;
    if (title < 8) title = 8;
    put_num(&t, number);
    cpy(no, sb_str(&t), sizeof no);
    cell(&b, &inks, fresh ? "*" : " ", 1, 0, "0a");
    cell(&b, &inks, no, 3, 1, "0b");
    cell(&b, &inks, "", 2, 0, "00");
    sb_clear(&t);
    title_of(&t, o, e);
    cell(&b, &inks, sb_str(&t), title, 0, fresh ? "0f" : "00");
    cell(&b, &inks, "", 2, 0, "00");
    sb_clear(&t);
    other_of(&t, o, e);
    cell(&b, &inks, sb_str(&t), who, 0, "f8");
    cell(&b, &inks, "", 2, 0, "00");
    when_short(when, sizeof when, get_n(o, e, "ts"));
    cell(&b, &inks, when, 6, 1, "0e");
    print_cells(&b, &inks);
    sb_free(&t);
}

#define MAIL_COLUMNS "id, folder, me, peer, subject, substr(body, 1, 200) AS body, ts, unread, name, why"

/* ── folders ───────────────────────────────────────────────────────── */

static int same_name(const char *a, const char *b) { return has_prefix(a, b) && !a[strlen(b)]; }

/* The folder a person calls [name], as it is kept; "" for none. */
static void folder_called(const char *name, char *out, size_t cap)
{
    out[0] = 0;
    for (unsigned i = 0; i < sizeof FIXED / sizeof FIXED[0]; i++)
        if (same_name(name, FIXED[i])) { cpy(out, FIXED[i], cap); return; }
    sb_t rows = {0}, t = {0};
    db_query("SELECT name FROM folders ORDER BY name LIMIT 50", 0, &rows);
    const char *it = sb_str(&rows), *e = it + rows.n, *o;
    while (!out[0] && (o = next_obj(&it, e)) != 0) {
        char low[40];
        get_s(o, e, "name", &t);
        cpy(low, sb_str(&t), sizeof low);
        for (char *p = low; *p; p++) if (*p >= 'A' && *p <= 'Z') *p = (char)(*p + 32);
        if (!t.n || !same_name(name, low) || t.n + 3 > cap) continue;
        cpy(out, "f:", cap);
        strncat(out, sb_str(&t), cap - 3);
    }
    sb_free(&rows);
    sb_free(&t);
}

/* ── the list that was shown ───────────────────────────────────────────
 *
 * A number means the mail it stood before on the screen, also when others came
 * since: only a list that is shown again counts anew. 1 is the newest. */

enum { LIST_MAX = 100, LIST_SHOWN = 20 };
typedef struct { char dir[44]; char ids[LIST_MAX][24]; int n; } list_t;
static list_t g_list, g_aside;
static char g_open[24];           /* the mail they are in, as in a folder */

static void one_param(sb_t *p, const char *v)
{
    sb_clear(p);
    sb_putc(p, '[');
    sb_jsonz(p, v);
    sb_putc(p, ']');
}
static void list_take(list_t *l, const sb_t *rows)
{
    sb_t t = {0};
    const char *it = sb_str(rows), *e = it + rows->n, *o;
    l->n = 0;
    while (l->n < LIST_MAX && (o = next_obj(&it, e)) != 0)
        if (get_s(o, e, "id", &t) && t.n) cpy(l->ids[l->n++], sb_str(&t), sizeof l->ids[0]);
    sb_free(&t);
}
static void folder_rows(const char *dir, sb_t *rows)
{
    sb_t p = {0};
    one_param(&p, dir);
    db_query("SELECT " MAIL_COLUMNS " FROM mail WHERE folder = ? ORDER BY ts DESC, id LIMIT 100", &p, rows);
    sb_free(&p);
}
/* The list of [dir]: the one on the screen, or what one would show now. */
static list_t *list_of(const char *dir)
{
    if (g_list.n && eq(g_list.dir, dir)) return &g_list;
    sb_t rows = {0};
    folder_rows(dir, &rows);
    list_take(&g_aside, &rows);
    cpy(g_aside.dir, dir, sizeof g_aside.dir);
    sb_free(&rows);
    return &g_aside;
}
static int number_in(const list_t *l, const char *id)
{
    for (int i = 0; i < l->n; i++) if (eq(l->ids[i], id)) return i + 1;
    return 0;
}

static char lower(char ch) { return ch >= 'A' && ch <= 'Z' ? (char)(ch + 32) : ch; }
static int has_words(const char *s, const char *words)
{
    if (!*words) return 0;
    for (; *s; s++) {
        size_t k = 0;
        while (words[k] && lower(s[k]) == lower(words[k])) k++;
        if (!words[k]) return 1;
    }
    return 0;
}
static int is_number(const char *s)
{
    if (!*s) return 0;
    for (; *s; s++) if (*s < '0' || *s > '9') return 0;
    return 1;
}
/* The number in [l] of what a person calls [name]: that number, or words of the
 * title or of the sender, the newest that fits. 0 when none does. */
static int number_of(const list_t *l, const char *name)
{
    if (is_number(name)) { int n = atoi(name); return n >= 1 && n <= l->n ? n : 0; }
    sb_t t = {0};
    int found = 0;
    static const char *const COLS[] = {"subject", "name", "peer"};
    for (int col = 0; col < 3 && !found; col++)
        for (int i = 0; i < l->n && !found; i++) {
            column(l->ids[i], COLS[col], &t);
            if (has_words(sb_str(&t), name)) found = i + 1;
        }
    sb_free(&t);
    return found;
}

/* [path] in the wapp's folder: the folder it is in, and in [item] what is behind
 * it, "" for the folder itself. The wapp's own folder is the inbox. */
static void path_of(const char *path, char *dir, size_t cap, const char **item)
{
    char first[64], f[44];
    size_t k = strcspn(path, "/");
    *item = path;
    cpy(dir, "inbox", cap);
    if (!k || k >= sizeof first) return;
    memcpy(first, path, k);
    first[k] = 0;
    folder_called(first, f, sizeof f);
    if (!f[0]) return;
    cpy(dir, f, cap);
    *item = path + k + (path[k] == '/');
}
/* The way there: nothing for the inbox, the name of any other folder. */
static const char *way_to(const char *dir)
{
    return eq(dir, "inbox") ? "" : strncmp(dir, "f:", 2) == 0 ? dir + 2 : dir;
}
/* The person is taken to the mail [number] of the list, or (0) to the list. */
static void take_to(int number)
{
    sb_t m = {0}, w = {0};
    sb_puts(&w, way_to(g_list.dir));
    if (number) { if (w.n) sb_putc(&w, '/'); put_num(&w, number); }
    sb_puts(&m, "{\"type\":\"cli.cd\",\"path\":");
    sb_jsonz(&m, sb_str(&w));
    sb_putc(&m, '}');
    hal_msg_send(sb_str(&m), (uint32_t)m.n);
    sb_free(&m);
    sb_free(&w);
}

/* ── the folders above the inbox ───────────────────────────────────── */

typedef void (*each_folder)(const char *name, long long all, long long unread);
static void folders_do(each_folder each)
{
    sb_t all = {0}, unread = {0}, own = {0}, t = {0}, id = {0};
    db_query("SELECT folder, COUNT(*) AS n FROM mail GROUP BY folder", 0, &all);
    db_query("SELECT folder, COUNT(*) AS n FROM mail WHERE unread = 1 GROUP BY folder", 0, &unread);
    db_query("SELECT name FROM folders ORDER BY name LIMIT 50", 0, &own);
    for (unsigned i = 0; i < sizeof FIXED / sizeof FIXED[0]; i++)
        if (!eq(FIXED[i], "inbox")) each(FIXED[i], unread_in(&all, FIXED[i]), unread_in(&unread, FIXED[i]));
    const char *it = sb_str(&own), *e = it + own.n, *o;
    while ((o = next_obj(&it, e)) != 0) {
        get_s(o, e, "name", &t);
        sb_clear(&id);
        sb_puts(&id, "f:");
        sb_puts(&id, sb_str(&t));
        each(sb_str(&t), unread_in(&all, sb_str(&id)), unread_in(&unread, sb_str(&id)));
    }
    sb_free(&all);
    sb_free(&unread);
    sb_free(&own);
    sb_free(&t);
    sb_free(&id);
}
static void count_text(sb_t *b, long long n, long long u)
{
    put_num(b, n);
    sb_puts(b, n == 1 ? " message" : " messages");
    if (u) { sb_puts(b, ", "); put_num(b, u); sb_puts(b, " unread"); }
}
static void folder_as_row(const char *name, long long n, long long u)
{
    sb_t b = {0};
    count_text(&b, n, u);
    cli_ls_row(name, 1, "folder", "", sb_str(&b), 0);
    sb_free(&b);
}
static void folder_drawn(const char *name, long long n, long long u)
{
    sb_t b = {0}, inks = {0}, t = {0};
    sb_puts(&t, name);
    sb_putc(&t, '/');
    cell(&b, &inks, "", 6, 0, "00");
    cell(&b, &inks, sb_str(&t), 14, 0, "0c");
    sb_clear(&t);
    count_text(&t, n, u);
    cell(&b, &inks, "", 2, 0, "00");
    cell(&b, &inks, sb_str(&t), g_cols > 40 ? g_cols - 23 : 17, 0, "f8");
    print_cells(&b, &inks);
    sb_free(&t);
}

/* What `cd`, Tab and `ls` of another folder ask: which names are there. */
static void do_ls(const char *path)
{
    char dir[44];
    const char *item;
    path_of(path, dir, sizeof dir, &item);
    const list_t *l = list_of(dir);
    if (item[0]) {
        if (!number_of(l, item)) { cli_ls_none(); return; }
        cli_ls_begin();
        cli_ls_end();
        return;
    }
    cli_ls_begin();
    if (!path[0]) folders_do(folder_as_row);
    sb_t rows = {0}, info = {0}, nm = {0};
    folder_rows(dir, &rows);
    /* The newest last, where the eye is. */
    const char *at[LIST_MAX];
    int n = 0;
    const char *it = sb_str(&rows), *e = it + rows.n, *o;
    while (n < LIST_MAX && (o = next_obj(&it, e)) != 0) at[n++] = o;
    while (n-- > 0) {
        char when[8];
        get_s(at[n], e, "id", &info);
        int number = number_in(l, sb_str(&info));
        if (!number) continue;
        sb_clear(&nm);
        put_num(&nm, number);
        sb_clear(&info);
        title_of(&info, at[n], e);
        sb_puts(&info, "  ");
        other_of(&info, at[n], e);
        sb_puts(&info, "  ");
        when_short(when, sizeof when, get_n(at[n], e, "ts"));
        sb_puts(&info, when);
        int fresh = get_n(at[n], e, "unread") != 0;
        cli_ls_row(sb_str(&nm), 1, fresh ? "new" : "read", "", sb_str(&info), fresh);
    }
    cli_ls_end();
    sb_free(&rows);
    sb_free(&info);
    sb_free(&nm);
}

/* The mails in [rows] (the newest first) become the list, the newest at the bottom. */
static void show_rows(const sb_t *rows, int most)
{
    const char *at[LIST_MAX];
    int n = 0;
    const char *it = sb_str(rows), *e = it + rows->n, *o;
    list_take(&g_list, rows);
    while (n < g_list.n && (o = next_obj(&it, e)) != 0) at[n++] = o;
    if (n > most) {
        sb_t b = {0};
        put_num(&b, n - most);
        sb_puts(&b, n - most == 1 ? " older message. Type ls -" : " older messages. Type ls -");
        put_num(&b, n);
        sb_puts(&b, " to see all.");
        cli_print(sb_str(&b));
        sb_free(&b);
    }
    for (int i = n < most ? n : most; i-- > 0;) mail_row(i + 1, at[i], e);
}

static void do_read(const char *id);
static int g_most;                /* `ls -50` */

/* They went to [path], or typed ls there. */
static void do_open(const char *path)
{
    char dir[44];
    const char *item;
    path_of(path, dir, sizeof dir, &item);
    if (item[0]) {
        list_t *l = list_of(dir);
        int n = number_of(l, item);
        if (!n) { cli_print("This message is not here any more."); return; }
        if (l != &g_list) g_list = *l;
        cpy(g_open, g_list.ids[n - 1], sizeof g_open);
        do_read(g_open);
        return;
    }
    g_open[0] = 0;
    if (eq(dir, "inbox")) {
        check_mail();
        folders_do(folder_drawn);
        cli_print("");
    }
    sb_t rows = {0};
    folder_rows(dir, &rows);
    cpy(g_list.dir, dir, sizeof g_list.dir);
    show_rows(&rows, g_most > 0 ? g_most : LIST_SHOWN);
    cli_print(!g_list.n ? "There are no messages here." : "Type cd and a number to open a message.");
    sb_free(&rows);
}

/* ── which mail ────────────────────────────────────────────────────── */

/* The mail [args] begins with, by its number in the list, and what follows in
 * [rest]; without a number the one they are in. 0 when there is none, and it was
 * said. */
static int which(const char *args, char *id, size_t cap, const char **rest)
{
    char no[12];
    size_t k = strcspn(args, " ");
    id[0] = 0;
    *rest = args;
    if (k && k < sizeof no) {
        memcpy(no, args, k);
        no[k] = 0;
        if (is_number(no)) {
            int n = number_of(&g_list, no);
            if (!n) { cli_print("There is no message with this number. Type ls to see the list."); return 0; }
            cpy(id, g_list.ids[n - 1], cap);
            *rest = args + k;
            while (**rest == ' ') (*rest)++;
            return 1;
        }
    }
    if (g_open[0]) { cpy(id, g_open, cap); return 1; }
    int n = args[0] ? number_of(&g_list, args) : 0;
    if (n) { cpy(id, g_list.ids[n - 1], cap); *rest = ""; return 1; }
    cli_print("Which message? Type its number in the list, or open it first with cd and the number.");
    return 0;
}

/* ── reading ───────────────────────────────────────────────────────── */

static char g_showing[24];        /* the mail to print once it is here */

static void print_attachments(const sb_t *atts)
{
    sb_t nm = {0}, b = {0};
    const char *ai = sb_str(atts), *ae = ai + atts->n, *a;
    int n = 0;
    while ((a = next_obj(&ai, ae)) != 0) {
        if (!n++) cli_print("Attachments:");
        get_s(a, ae, "name", &nm);
        sb_clear(&b);
        sb_puts(&b, "  ");
        put_num(&b, n);
        sb_puts(&b, "  ");
        sb_puts(&b, nm.n ? sb_str(&nm) : "file");
        sb_puts(&b, "  ");
        size_text(&b, get_n(a, ae, "size"));
        print_text(sb_str(&b));
    }
    if (n) cli_print("attachment 1 shows a text file. Other files open in the XPRS app.");
    sb_free(&nm);
    sb_free(&b);
}

static void print_mail(const char *id)
{
    sb_t p = {0}, rows = {0}, t = {0}, b = {0};
    one_param(&p, id);
    db_query("SELECT * FROM mail WHERE id = ?", &p, &rows);
    const char *it = sb_str(&rows), *e = it + rows.n, *o = next_obj(&it, e);
    if (o) {
        int ours = is_ours(o, e);
        char when[8];
        cli_print("");
        get_s(o, e, "subject", &t);
        print_text(t.n ? sb_str(&t) : "(no title)");
        sb_puts(&b, ours ? "To " : "From ");
        get_s(o, e, "name", &t);
        int named = !ours && t.n;
        if (named) { sb_puts(&b, sb_str(&t)); sb_puts(&b, " <"); }
        get_s(o, e, "peer", &t);
        sb_puts(&b, sb_str(&t));
        if (named) sb_putc(&b, '>');
        long long ts = get_n(o, e, "ts");
        cli_moment m = cli_moment_of((unsigned long long)ts);
        sb_puts(&b, ", ");
        when_short(when, sizeof when, ts);
        if (strlen(when) == 4) sb_puts(&b, m.day);    /* another year: the whole day */
        else if (when[2] == ':') sb_puts(&b, "today");
        else sb_puts(&b, when[0] == ' ' ? when + 1 : when);
        sb_putc(&b, ' ');
        sb_putn(&b, m.time, 5);
        print_text(sb_str(&b));
        cli_print("");
        get_s(o, e, "body", &t);
        print_text(t.n ? sb_str(&t) : "(no text)");
        cli_print("");
        get_s(o, e, "atts", &t);
        print_attachments(&t);
        get_s(o, e, "why", &t);
        print_pair("Not sent: ", sb_str(&t));
        get_s(o, e, "folder", &t);
        cli_print(eq(sb_str(&t), "drafts") || eq(sb_str(&t), "outbox")
            ? "Type send to send it, delete to remove it, or cd .. to go back."
            : ours ? "Type forward to pass it on, next for the next one, or cd .. to go back."
                   : "Type reply to answer, next for the next one, or cd .. to go back.");
    }
    sb_free(&p);
    sb_free(&rows);
    sb_free(&t);
    sb_free(&b);
}

/* What the prompt calls the place: the title, not the number. */
static void say_place(const char *id)
{
    sb_t t = {0}, m = {0};
    column(id, "subject", &t);
    sb_puts(&m, "{\"type\":\"cli.at\",\"text\":");
    sb_jsonz(&m, t.n ? sb_str(&t) : "(no title)");
    sb_putc(&m, '}');
    hal_msg_send(sb_str(&m), (uint32_t)m.n);
    sb_free(&t);
    sb_free(&m);
}

static void do_read(const char *id)
{
    say_place(id);
    cpy(g_sel, id, sizeof g_sel);
    set_one("UPDATE mail SET unread = 0 WHERE id = ?", id);
    marks_save();
    sb_t whole = {0}, file = {0};
    column(id, "whole", &whole);
    column(id, "file", &file);
    if (atoi(sb_str(&whole)) || !file.n) {
        print_mail(id);
    } else {
        cpy(g_showing, id, sizeof g_showing);
        download();
        if (g_showing[0]) cli_print("The message is on its way and appears here in a moment.");
    }
    sb_free(&whole);
    sb_free(&file);
}

/* core.email moved: what was waited for is printed. */
static void terminal_event(void)
{
    if (g_showing[0]) {
        sb_t whole = {0}, file = {0};
        column(g_showing, "whole", &whole);
        column(g_showing, "file", &file);
        if (atoi(sb_str(&whole))) {
            char id[24];
            cpy(id, g_showing, sizeof id);
            g_showing[0] = 0;
            print_mail(id);
        } else if (eq(g_failed, sb_str(&file))) {
            g_showing[0] = 0;
            cli_print("The message could not be fetched. The e-mail server may be out of reach. Please try again later.");
        }
        sb_free(&whole);
        sb_free(&file);
    }
    if (g_att_file[0]) {
        sb_t st = {0}, s = {0};
        ask_state("attachment_state", g_att_file, &st);
        const char *o = sb_str(&st), *e = o + st.n;
        get_s(o, e, "state", &s);
        if (eq(sb_str(&s), "ready")) {
            g_att_file[0] = 0;
            get_s(o, e, "text", &s);
            cli_print("");
            print_text(sb_str(&s));
            cli_print("");
        } else if (eq(sb_str(&s), "failed")) {
            g_att_file[0] = 0;
            get_s(o, e, "why", &s);
            cli_print(eq(sb_str(&s), "not text") || eq(sb_str(&s), "too large")
                ? "This file cannot be shown in a terminal. Open the message in the XPRS app to see it."
                : "The file could not be fetched. Please try again later.");
        }
        sb_free(&st);
        sb_free(&s);
    }
}

static void do_attachment(const char *args)
{
    if (!g_open[0]) { cli_print("Please open a message first, with cd and its number."); return; }
    sb_t atts = {0}, af = {0};
    column(g_open, "atts", &atts);
    int want = args[0] ? atoi(args) : 1, i = 0;
    const char *ai = sb_str(&atts), *ae = ai + atts.n, *a = 0;
    while (i < want && (a = next_obj(&ai, ae)) != 0) i++;
    if (want < 1 || !a) {
        cli_print("This message has no such attachment.");
    } else if (get_s(a, ae, "file", &af) && af.n) {
        cpy(g_att_file, sb_str(&af), sizeof g_att_file);
        ask_attachment(a, ae, 1);
        terminal_event();
        if (g_att_file[0]) cli_print("The file is on its way and appears here in a moment.");
    }
    sb_free(&atts);
    sb_free(&af);
}

/* ── writing ───────────────────────────────────────────────────────── */

enum { W_NONE, W_SUBJECT, W_BODY, W_CONFIRM };
static int g_step;
static char g_to[128], g_subject[400];
static sb_t g_body;

static const char KEPT[] = "It is kept in drafts.";

/* Left in the middle (Ctrl-C, or another command): what was written stays in
 * Drafts. */
static void settle(void)
{
    if (!g_step) return;
    g_step = W_NONE;
    if (g_body.n || g_subject[0]) {
        char id[24];
        if (g_outbox_id[0]) cpy(id, g_outbox_id, sizeof id);
        else own_id(id, sizeof id);
        keep_out(id, "drafts", g_to, g_subject, sb_str(&g_body));
    }
    g_outbox_id[0] = 0;
    g_parent[0] = 0;
    sb_clear(&g_body);
}

static void body_begins(void)
{
    g_step = W_BODY;
    cli_print("Write your message. Markdown is fine. A line with only a dot ends it.");
    cli_next_line("| ", "write", KEPT);
}

static void confirm(void)
{
    sb_t b = {0};
    g_step = W_CONFIRM;
    while (g_body.n && g_body.p[g_body.n - 1] == '\n') g_body.p[--g_body.n] = 0;
    cli_print("");
    print_pair("To:      ", g_to);
    print_pair("Subject: ", g_subject[0] ? g_subject : "(no subject)");
    if (g_parent[0] == 'r') sb_puts(&b, "The message you answer is added below your text.");
    if (g_parent[0] == 'f') sb_puts(&b, "The forwarded message is added below your text.");
    if (b.n) print_text(sb_str(&b));
    sb_free(&b);
    cli_next_key("yn", "write", "Send it now? y or n: ", KEPT);
}

static void begin(const char *to, const char *subject)
{
    cpy(g_to, to, sizeof g_to);
    cpy(g_subject, subject, sizeof g_subject);
    sb_clear(&g_body);
    print_pair("To:      ", g_to);
    if (subject[0]) {
        print_pair("Subject: ", g_subject);
        body_begins();
    } else {
        g_step = W_SUBJECT;
        cli_next_line("Subject: ", "write", "Nothing was sent.");
    }
}

/* [args] is what was asked for: the subject, a line, the yes. */
static void go_on(const char *args)
{
    if (g_step == W_SUBJECT) {
        if (strlen(args) >= sizeof g_subject) {
            cli_print("The subject is too long. Please make it shorter.");
            cli_next_line("Subject: ", "write", "Nothing was sent.");
            return;
        }
        cpy(g_subject, args, sizeof g_subject);
        body_begins();
        return;
    }
    if (g_step == W_BODY) {
        if (eq(args, ".")) {
            if (!g_body.n && !g_subject[0] && g_parent[0] != 'f') {
                g_step = W_NONE;
                cli_print("There is nothing to send.");
                return;
            }
            confirm();
            return;
        }
        if (g_body.n + strlen(args) + 2 > BODY_MAX) {
            cli_print("The message is as long as it can be (64 KB). The last line was left out.");
            confirm();
            return;
        }
        sb_puts(&g_body, args);
        sb_putc(&g_body, '\n');
        cli_next_line("| ", "write", KEPT);
        return;
    }
    if (!eq(args, "y")) {
        settle();
        cli_print("Not sent. It is kept in drafts. To send it later type cd /emails/drafts, open it and type send.");
        return;
    }
    g_step = W_NONE;
    int r = post_mail(g_to, g_subject, sb_str(&g_body), 1);
    if (r > 0) cli_print("Sending. You are told here when it is out.");
    else if (r < 0) cli_print("Not sent. It is kept in the outbox. To try again type cd /emails/outbox, open it and type send.");
    sb_clear(&g_body);
    g_outbox_id[0] = 0;
    g_parent[0] = 0;
}

/* The address [s] is, as it is sent to (lower case), in [to]; 0 when it is
 * none. A callsign alone is somebody at our own domain. */
static int address_of(const char *s, char *to, size_t cap)
{
    size_t n = strcspn(s, " ");
    const char *more = s + n;
    while (*more == ' ') more++;
    if (*more || n >= cap) return 0;
    memcpy(to, s, n);
    to[n] = 0;
    for (char *p = to; *p; p++) if (*p >= 'A' && *p <= 'Z') *p = (char)(*p + 32);
    if (to[0] == 'x' && !strchr(to, '@') && n >= 4) {
        sb_t st = {0}, d = {0};
        bridge_state(&st);
        get_s(sb_str(&st), sb_str(&st) + st.n, "domain", &d);
        if (d.n && n + d.n + 2 < cap) { strcat(to, "@"); strcat(to, sb_str(&d)); }
        sb_free(&st);
        sb_free(&d);
    }
    return looks_like_address(to);
}

static void do_write(const char *args)
{
    char to[128];
    if (!address_of(args, to, sizeof to)) {
        cli_print("To whom? Example: write name@example.org");
        return;
    }
    g_parent[0] = 0;
    g_outbox_id[0] = 0;
    begin(to, "");
}

static void do_reply(const char *id)
{
    sb_t to = {0}, subj = {0}, re = {0};
    cpy(g_sel, id, sizeof g_sel);
    column(id, "answer", &to);
    if (!to.n) column(id, "peer", &to);
    column(id, "subject", &subj);
    if (!has_prefix(sb_str(&subj), "re:")) sb_puts(&re, "Re: ");
    sb_puts(&re, sb_str(&subj));
    g_outbox_id[0] = 0;
    parent_is('r');
    if (looks_like_address(sb_str(&to))) begin(sb_str(&to), sb_str(&re));
    else cli_print("This message has no address to answer to.");
    sb_free(&to);
    sb_free(&subj);
    sb_free(&re);
}

static void do_forward(const char *id, const char *rest)
{
    char to[128];
    sb_t subj = {0}, fw = {0}, whole = {0}, atts = {0};
    column(id, "whole", &whole);
    if (!address_of(rest, to, sizeof to)) {
        cli_print("To whom? Example: forward name@example.org");
    } else if (!atoi(sb_str(&whole))) {
        cli_print("Please open the message first. Then it is here to be passed on.");
    } else {
        cpy(g_sel, id, sizeof g_sel);
        column(id, "subject", &subj);
        if (!has_prefix(sb_str(&subj), "fwd:") && !has_prefix(sb_str(&subj), "fw:"))
            sb_puts(&fw, "Fwd: ");
        sb_puts(&fw, sb_str(&subj));
        g_outbox_id[0] = 0;
        parent_is('f');
        column(id, "atts", &atts);
        if (strchr(sb_str(&atts), '{')) cli_print("The attachments are not forwarded.");
        begin(to, sb_str(&fw));
    }
    sb_free(&subj);
    sb_free(&fw);
    sb_free(&whole);
    sb_free(&atts);
}

/* A draft, or one that did not go: shown again, and sent after a yes. */
static void do_send(const char *id)
{
    sb_t f = {0}, st = {0}, t = {0};
    column(id, "folder", &f);
    column(id, "state", &st);
    if (eq(sb_str(&st), "sending")) {
        cli_print("This message is on its way already.");
    } else if (!eq(sb_str(&f), "drafts") && !eq(sb_str(&f), "outbox")) {
        cli_print("Only a message in drafts or in the outbox can be sent. forward passes another one on.");
    } else {
        column(id, "peer", &t);
        cpy(g_to, sb_str(&t), sizeof g_to);
        column(id, "subject", &t);
        cpy(g_subject, sb_str(&t), sizeof g_subject);
        column(id, "body", &t);
        sb_clear(&g_body);
        sb_puts(&g_body, sb_str(&t));
        column(id, "parent", &t);
        cpy(g_parent, sb_str(&t), sizeof g_parent);
        cpy(g_outbox_id, id, sizeof g_outbox_id);
        cli_print("");
        print_text(sb_str(&g_body));
        confirm();
    }
    sb_free(&f);
    sb_free(&st);
    sb_free(&t);
}

/* ── the rest ──────────────────────────────────────────────────────── */

/* The mail [id] is not here any more: whoever was in it is back in the list. */
static void left_it(const char *id)
{
    if (!eq(g_open, id)) return;
    g_open[0] = 0;
    take_to(0);
}

static void put_in(const char *id, const char *folder)
{
    sb_t b = {0};
    move_to(id, folder);
    marks_save();
    sb_puts(&b, "Moved to ");
    sb_puts(&b, folder_title(folder));
    sb_putc(&b, '.');
    cli_print(sb_str(&b));
    sb_free(&b);
    left_it(id);
}

static void do_delete(const char *id)
{
    sb_t f = {0}, gw = {0};
    column(id, "folder", &f);
    column(id, "gateway", &gw);
    if (!eq(sb_str(&f), "trash")) {
        put_in(id, "trash");
    } else {
        /* The archive keeps its copy and hands it over at the next login: it is
         * remembered as deleted, and not shown again. */
        if (gw.n) move_to(id, "x");
        else set_one("DELETE FROM mail WHERE id = ?", id);
        marks_save();
        cli_print("Deleted.");
        left_it(id);
    }
    if (eq(g_sel, id)) g_sel[0] = 0;
    sb_free(&f);
    sb_free(&gw);
}

static void do_find(const char *text)
{
    if (!text[0]) { cli_print("Search for what? Example: find invoice"); return; }
    sb_t p = {0}, like = {0}, rows = {0};
    sb_putc(&like, '%');
    sb_puts(&like, text);
    sb_putc(&like, '%');
    sb_putc(&p, '[');
    for (int i = 0; i < 4; i++) {
        if (i) sb_putc(&p, ',');
        sb_jsonz(&p, sb_str(&like));
    }
    sb_putc(&p, ']');
    db_query("SELECT " MAIL_COLUMNS " FROM mail WHERE folder <> 'x' AND"
             " (peer LIKE ? OR name LIKE ? OR subject LIKE ? OR body LIKE ?)"
             " ORDER BY ts DESC, id LIMIT 50", &p, &rows);
    if (rows.n > 2) {
        if (!g_list.dir[0]) cpy(g_list.dir, "inbox", sizeof g_list.dir);
        show_rows(&rows, 50);
        cli_print("Type cd and a number to open a message.");
    } else cli_print("No message matches. The text of a message is searched once it was read.");
    sb_free(&p);
    sb_free(&like);
    sb_free(&rows);
}

static void do_folder(const char *args)
{
    char name[40], id[44];
    int gone = has_prefix(args, "remove ");
    if (gone) args += 7;
    while (*args == ' ') args++;
    cpy(name, args, 25);
    if (!name[0] || strchr(name, '/')) {
        cli_print("folder Invoices makes a folder. folder remove Invoices deletes it.");
        return;
    }
    folder_called(name, id, sizeof id);
    if (gone) {
        if (strncmp(id, "f:", 2) != 0) { cli_print("There is no folder of yours with that name."); return; }
        delete_folder(id);
        marks_save();
        return;
    }
    if (id[0]) { cli_print("That folder exists already."); return; }
    sb_t p = {0};
    sb_putc(&p, '[');
    sb_jsonz(&p, name);
    sb_putc(&p, ',');
    put_num(&p, (long long)hal_time_epoch());
    sb_putc(&p, ']');
    db_exec("INSERT OR IGNORE INTO folders (name, ts) VALUES (?, ?)", &p);
    sb_free(&p);
    marks_save();
    cli_print("Folder created. In a message type move and its name to put it there.");
}

static void do_address(void)
{
    sb_t st = {0}, t = {0};
    bridge_state(&st);
    const char *o = sb_str(&st), *e = o + st.n;
    get_s(o, e, "address", &t);
    print_pair("Your address:  ", sb_str(&t));
    get_s(o, e, "gateway", &t);
    print_pair("E-mail server: ", sb_str(&t));
    if (!get_b(o, e, "may_send"))
        cli_print("Sending is not possible at the moment: this station does not know the e-mail server yet.");
    sb_free(&st);
    sb_free(&t);
}

/* ── Tab ───────────────────────────────────────────────────────────── */

static void tab_mails(const char *typed)
{
    sb_t nm = {0}, info = {0}, p = {0}, rows = {0};
    for (int i = 0; i < g_list.n && i < LIST_SHOWN; i++) {
        sb_clear(&nm);
        sb_clear(&info);
        put_num(&nm, i + 1);
        if (!cli__pre(sb_str(&nm), typed)) continue;
        one_param(&p, g_list.ids[i]);
        db_query("SELECT " MAIL_COLUMNS " FROM mail WHERE id = ?", &p, &rows);
        const char *it = sb_str(&rows), *e = it + rows.n, *o = next_obj(&it, e);
        if (o) title_of(&info, o, e);
        cli_tab_add(sb_str(&nm), "", sb_str(&info));
    }
    sb_free(&nm);
    sb_free(&info);
    sb_free(&p);
    sb_free(&rows);
}

static void tab_one(const char *before, const char *value, const char *typed)
{
    if (!cli__pre(value, typed)) return;
    sb_t v = {0};
    sb_puts(&v, before);
    sb_puts(&v, value);
    cli_tab_add(sb_str(&v), "", "");
    sb_free(&v);
}

/* The values of the column [key] in [rows], as ways to go on. */
static void tab_rows(const char *before, const char *typed, const sb_t *rows, const char *key)
{
    sb_t t = {0};
    const char *it = sb_str(rows), *e = it + rows->n, *o;
    while ((o = next_obj(&it, e)) != 0)
        if (get_s(o, e, key, &t) && t.n) tab_one(before, sb_str(&t), typed);
    sb_free(&t);
}

static void do_tab(const char *name, const char *args)
{
    /* Behind the number of a mail, or in a mail, where none is needed. */
    size_t k = 0;
    while (args[k] >= '0' && args[k] <= '9') k++;
    const char *rest = k && args[k] == ' ' ? args + k + 1 : args;
    int after = rest > args || (g_open[0] && !k);
    sb_t lead = {0}, rows = {0};
    cli_tab_begin();
    if (after) sb_putn(&lead, args, (size_t)(rest - args));
    if (g_step) {
        /* A line of a mail is not completed. */
    } else if (eq(name, "write") || (eq(name, "forward") && after)) {
        db_query("SELECT DISTINCT peer FROM (SELECT peer FROM mail ORDER BY ts DESC LIMIT 200)", 0, &rows);
        tab_rows(sb_str(&lead), after ? rest : args, &rows, "peer");
    } else if (eq(name, "move") && after) {
        tab_one(sb_str(&lead), "inbox", rest);
        tab_one(sb_str(&lead), "spam", rest);
        tab_one(sb_str(&lead), "trash", rest);
        db_query("SELECT name FROM folders ORDER BY name LIMIT 50", 0, &rows);
        tab_rows(sb_str(&lead), rest, &rows, "name");
    } else if (eq(name, "send") || eq(name, "read") || eq(name, "reply") || eq(name, "forward") || eq(name, "move") ||
               eq(name, "delete") || eq(name, "spam") || eq(name, "unread")) {
        tab_mails(args);
    }
    cli_tab_end();
    sb_free(&lead);
    sb_free(&rows);
}

/* ── the commands ──────────────────────────────────────────────────── */

/* The next mail not read, oldest first. */
static void read_next(void)
{
    sb_t rows = {0}, t = {0};
    db_query("SELECT id FROM mail WHERE folder = 'inbox' AND unread = 1 ORDER BY ts LIMIT 1", 0, &rows);
    const char *it = sb_str(&rows), *e = it + rows.n, *o = next_obj(&it, e);
    if (o && get_s(o, e, "id", &t) && t.n) {
        char id[24];
        cpy(id, sb_str(&t), sizeof id);
        int n = eq(g_list.dir, "inbox") ? number_in(&g_list, id) : 0;
        if (!n) {
            folder_rows("inbox", &rows);
            list_take(&g_list, &rows);
            cpy(g_list.dir, "inbox", sizeof g_list.dir);
            n = number_in(&g_list, id);
        }
        if (n) take_to(n);
    } else cli_print("Everything is read.");
    sb_free(&rows);
    sb_free(&t);
}
/* To the mail beside the one they are in: [by] 1 is one number higher, older. */
static void go_beside(int by)
{
    int n = number_in(&g_list, g_open);
    if (!g_open[0] || !n) { cli_print("Please open a message first, with cd and its number."); return; }
    n += by;
    if (n < 1) cli_print("This is the newest message of the list.");
    else if (n > g_list.n) cli_print("This is the oldest message of the list.");
    else take_to(n);
}

static void run_command(const char *name, const char *args)
{
    char id[24];
    const char *rest = "";
    if (eq(name, "write")) do_write(args);
    else if (eq(name, "read")) {
        if (!args[0]) read_next();
        else {
            int n = number_of(&g_list, args);
            if (n) take_to(n);
            else cli_print("There is no such message. Type ls to see the list.");
        }
    } else if (eq(name, "next")) go_beside(1);
    else if (eq(name, "previous")) go_beside(-1);
    else if (eq(name, "reply")) {
        if (which(args, id, sizeof id, &rest)) do_reply(id);
    } else if (eq(name, "forward")) {
        if (which(args, id, sizeof id, &rest)) do_forward(id, rest);
    } else if (eq(name, "send")) {
        if (which(args, id, sizeof id, &rest)) do_send(id);
    } else if (eq(name, "attachment")) do_attachment(args);
    else if (eq(name, "delete")) {
        if (which(args, id, sizeof id, &rest)) do_delete(id);
    } else if (eq(name, "spam")) {
        if (which(args, id, sizeof id, &rest)) put_in(id, "spam");
    } else if (eq(name, "unread")) {
        if (which(args, id, sizeof id, &rest)) {
            set_one("UPDATE mail SET unread = 1 WHERE id = ?", id);
            marks_save();
            cli_print("Marked as unread.");
        }
    } else if (eq(name, "move")) {
        if (which(args, id, sizeof id, &rest)) {
            char folder[40];
            folder_called(rest, folder, sizeof folder);
            if (!folder[0] || eq(folder, "drafts") || eq(folder, "outbox") || eq(folder, "sent"))
                cli_print("Where to? Example: move spam. folder and a name makes a new folder.");
            else put_in(id, folder);
        }
    } else if (eq(name, "find")) do_find(args);
    else if (eq(name, "folder")) do_folder(args);
    else if (eq(name, "check")) {
        check_mail();
        cli_print("Asking for new messages. They appear in the inbox.");
    } else if (eq(name, "address")) do_address();
}

/* A message of the terminal (sdk/wapp_cli.h); 0 when it is none. */
static int terminal_command(const char *cmd)
{
    if (strncmp(cmd, "cli.", 4) != 0) return 0;
    const char *e = g_msg + strlen(g_msg);
    sb_t name = {0}, line = {0}, next = {0};
    get_s(g_msg, e, "cli", &name);
    get_s(g_msg, e, "args", &line);
    get_s(g_msg, e, "next", &next);
    sb_t size = {0};
    if (get_s(g_msg, e, "cols", &size) && atoi(sb_str(&size)) >= 20) g_cols = atoi(sb_str(&size));
    if (get_s(g_msg, e, "colors", &size)) g_colors = atoi(sb_str(&size)) > 0;
    g_most = get_s(g_msg, e, "most", &size) ? atoi(sb_str(&size)) : 0;
    sb_free(&size);
    const char *args = sb_str(&line);
    if (eq(cmd, "cli.tab")) do_tab(sb_str(&name), args);
    else if (eq(cmd, "cli.ls")) { settle(); do_ls(args); }
    else if (eq(cmd, "cli.open")) { settle(); do_open(args); }
    else if (next.n && g_step) go_on(args);
    else {
        settle();
        while (*args == ' ') args++;
        run_command(sb_str(&name), args);
    }
    sb_free(&name);
    sb_free(&line);
    sb_free(&next);
    return 1;
}
