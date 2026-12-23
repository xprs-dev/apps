/*
 * bridge.h -- Karma as the bridge between a Telegram group and an XPRS
 * closed group (XPRS.md 9.11.5, 10.1). Included by karma.c after its
 * Telegram door; her private chats (on_telegram) do not pass here.
 *
 *   One X5 per Telegram group, the same everywhere: she asks which group
 *   already states the Telegram group's address (the oldest founding) and
 *   founds one, stating it, only when none does.
 *   Telegram to XPRS: each message goes into the X5 as the words of the
 *   sender's Telegram callsign (TG<user id>), unsigned, carried by her; the
 *   sender's name goes with it once a day. A sender who linked an X1 with
 *   her is let into the X5, so the same person can write there from XPRS.
 *   XPRS to Telegram: a post in the X5 is said in the Telegram group as
 *   "X1ABCD: words". What she carried in never goes back.
 *
 * Telegram tells a bot about a group's messages when it is an admin there
 * (or when privacy mode is off). She does not change privacy mode.
 */

static void bridge_post(post_t *p);
static void bridge_like(like_t *l);
static void bridge_offered_setup(void);
static void icon_next(void);

static void bridge_setup(void)
{
    db_exec("CREATE TABLE IF NOT EXISTS bridges(chat TEXT PRIMARY KEY, x5 TEXT, title TEXT)", 0);
    db_exec("CREATE TABLE IF NOT EXISTS named(tg TEXT PRIMARY KEY, day INTEGER)", 0);
    db_exec("CREATE TABLE IF NOT EXISTS joined(x5 TEXT, x1 TEXT, PRIMARY KEY(x5, x1))", 0);
    /* The groups she was removed from: their X5 kept, no longer stated. */
    db_exec("CREATE TABLE IF NOT EXISTS gone(chat TEXT PRIMARY KEY)", 0);
    /* A topic of a Telegram group is a folder of its X5 (10.2). */
    db_exec("CREATE TABLE IF NOT EXISTS topics(chat TEXT, thread TEXT, folder TEXT, PRIMARY KEY(chat, thread))", 0);
    /* What she said on Telegram from XPRS: which XPRS message each was,
     * so a reply to it there answers that message. */
    db_exec("CREATE TABLE IF NOT EXISTS posted(chat TEXT, msg TEXT, pid TEXT, PRIMARY KEY(chat, msg))", 0);
    /* Posts Telegram did not take yet (bridge_say). */
    db_exec("CREATE TABLE IF NOT EXISTS unsent(pid TEXT PRIMARY KEY, grp TEXT, frm TEXT, words TEXT, r TEXT, tries INTEGER)", 0);
    bridge_offered_setup();
    /* Messages a member said XPRS lacks, until Telegram says that member is
     * in the group; then the numbers she fetches (bridge_sync). */
    db_exec("CREATE TABLE IF NOT EXISTS wanted(chat TEXT, msg TEXT, thread TEXT, tg TEXT, PRIMARY KEY(chat, msg))", 0);
    db_exec("CREATE TABLE IF NOT EXISTS fetch(chat TEXT, msg TEXT, thread TEXT, PRIMARY KEY(chat, msg))", 0);
    /* The name each topic folder was given, to follow a rename on Telegram. */
    db_exec("CREATE TABLE IF NOT EXISTS topic_names(chat TEXT, thread TEXT, name TEXT, PRIMARY KEY(chat, thread))", 0);
    /* How Telegram draws each topic, "<colour>,<custom emoji id>", and
     * whether its folder wears it yet; topic 1 is the group's own photo. */
    db_exec("CREATE TABLE IF NOT EXISTS topic_icons(chat TEXT, thread TEXT, icon TEXT, done INTEGER, tries INTEGER, PRIMARY KEY(chat, thread))", 0);
    /* Who wrote a queued message, as the station owner said it: for an
     * author who hides their account in forwards (bridge_owner_sync). */
    db_exec("CREATE TABLE IF NOT EXISTS authors(chat TEXT, msg TEXT, tg TEXT, PRIMARY KEY(chat, msg))", 0);
    /* The photo of every group she carries, looked at once a start. */
    db_exec("INSERT OR REPLACE INTO topic_icons(chat, thread, icon, done, tries) SELECT chat, '1', 'photo', 0, 0 FROM bridges", 0);
    /* Who likes which message, on Telegram and on XPRS, and whether her own
     * reaction stands there for those who have none of theirs. */
    db_exec("CREATE TABLE IF NOT EXISTS likes_tg(chat TEXT, msg TEXT, tg TEXT, carried INTEGER, PRIMARY KEY(chat, msg, tg))", 0);
    db_exec("CREATE TABLE IF NOT EXISTS likes_x(chat TEXT, msg TEXT, x1 TEXT, PRIMARY KEY(chat, msg, x1))", 0);
    db_exec("CREATE TABLE IF NOT EXISTS likes_hers(chat TEXT, msg TEXT, want INTEGER, has INTEGER, tries INTEGER, PRIMARY KEY(chat, msg))", 0);
    bridge_groups(bridge_post);
    watch_likes(bridge_like);
}

/* A group chat's XPRS address: "-100<id>" (a supergroup) is TG<id>H,
 * "-<id>" (a basic group) TG<id>G. 0 for anything else. */
static int bridge_addr(const char *chat, const char *type, char *out, unsigned cap)
{
    out[0] = 0;
    if (chat[0] != '-') return 0;
    const char *id = chat + 1;
    char kind = 'G';
    if (same(type, "supergroup")) {
        if (!starts(id, "100")) return 0;
        id += 3;
        kind = 'H';
    } else if (!same(type, "group")) {
        return 0;
    }
    if (!*id || len_of(id) + 4 > cap) return 0;
    bot__cpy(out, "TG", cap);
    append(out, id, cap);
    unsigned n = len_of(out);
    out[n] = kind;
    out[n + 1] = 0;
    return 1;
}

static int bridge_of(const char *col, const char *value, char *out, unsigned cap)
{
    char p[96], rows[256];
    params1(p, sizeof p, value);
    if (same(col, "chat")) db_query("SELECT x5 AS v FROM bridges WHERE chat=?", p, rows, sizeof rows);
    else db_query("SELECT chat AS v FROM bridges WHERE x5=?", p, rows, sizeof rows);
    json_get(rows, "v", out, cap);
    return out[0] != 0;
}

/* 1 when she was removed from Telegram group [chat]. */
static int bridge_gone(const char *chat)
{
    char p[96], rows[128], v[32] = "";
    params1(p, sizeof p, chat);
    db_query("SELECT chat AS v FROM gone WHERE chat=?", p, rows, sizeof rows);
    json_get(rows, "v", v, sizeof v);
    return v[0] != 0;
}

/* The X5 of a Telegram group: the one known, the one some group already
 * states, or a new one she founds and states. 1 when there is one. */
static int bridge_open(const char *chat, const char *type, const char *title, char *x5, unsigned cap)
{
    if (bridge_of("chat", chat, x5, cap)) return 1;
    char addr[40];
    if (!bridge_addr(chat, type, addr, sizeof addr)) return 0;
    if (!group_stating("telegram", addr, x5, cap)) {
        if (!group_found(title[0] ? title : addr, x5, cap)) return 0;
        if (!group_state(x5, "telegram", addr)) return 0;
    }
    char p[300];
    p[0] = 0;
    append(p, "[\"", sizeof p); append_json(p, chat, sizeof p);
    append(p, "\",\"", sizeof p); append_json(p, x5, sizeof p);
    append(p, "\",\"", sizeof p); append_json(p, title, sizeof p);
    append(p, "\"]", sizeof p);
    db_exec("INSERT OR REPLACE INTO bridges(chat, x5, title) VALUES(?,?,?)", p);
    params1(p, sizeof p, chat);
    db_exec("INSERT OR REPLACE INTO topic_icons(chat, thread, icon, done, tries) VALUES(?,'1','photo',0,0)", p);
    char l[96] = "bridge: ";
    append(l, addr, sizeof l);
    append(l, " is ", sizeof l);
    append(l, x5, sizeof l);
    bot_log(l);
    return 1;
}

/* Once a day per sender: the name they go by on Telegram. */
static void bridge_name(const char *tgcall, const char *name)
{
    char p[96], rows[128], day[24] = "";
    params1(p, sizeof p, tgcall);
    db_query("SELECT day FROM named WHERE tg=?", p, rows, sizeof rows);
    json_get(rows, "day", day, sizeof day);
    long d = 0;
    for (const char *c = day; *c >= '0' && *c <= '9'; c++) d = d * 10 + (*c - '0');
    if (day[0] && minute - d < 24 * 60) return;
    if (!carry_name(tgcall, name)) return;
    char now[24] = "";
    number(now, minute, sizeof now);
    params2(p, sizeof p, tgcall, now);
    db_exec("INSERT OR REPLACE INTO named(tg, day) VALUES(?,?)", p);
}

/* [x1] let into [x5] and every folder she made in it for a topic. */
/* A person let into the group. Its topic folders keep their messages with
 * the archivers the group chose, so a member reads them there: nobody is
 * added folder by folder. */
static int bridge_add(const char *x5, const char *x1)
{
    return group_add(x5, x1);
}

/* A sender with a linked X1 is let into the group, once. */
static void bridge_join(const char *x5, const char *tg)
{
    char t[32], tu[TG_USER_MAX], x1[16], p[96], rows[128], have[16];
    if (!link_of("tg", tg, t, sizeof t, tu, sizeof tu, x1, sizeof x1) || !x1[0]) return;
    params2(p, sizeof p, x5, x1);
    db_query("SELECT x1 FROM joined WHERE x5=? AND x1=?", p, rows, sizeof rows);
    json_get(rows, "x1", have, sizeof have);
    if (have[0] || !bridge_add(x5, x1)) return;
    db_exec("INSERT OR REPLACE INTO joined(x5, x1) VALUES(?,?)", p);
}

static void bridge_topic_remember(const char *chat, const char *thread, const char *name)
{
    char q[400];
    q[0] = 0;
    append(q, "[\"", sizeof q); append_json(q, chat, sizeof q);
    append(q, "\",\"", sizeof q); append_json(q, thread, sizeof q);
    append(q, "\",\"", sizeof q); append_json(q, name, sizeof q); append(q, "\"]", sizeof q);
    db_exec("INSERT OR REPLACE INTO topic_names(chat, thread, name) VALUES(?,?,?)", q);
}

/* ── The pictures of folders: the icons Telegram draws ────────────────── */
/* Topic [thread] of [chat] wears [icon], "<colour>,<custom emoji id>" (0
 * for none). [now]: said as it is now (an edit, a member's app); otherwise
 * what the topic was MADE with, which every message in it carries for good
 * and which stands only while nothing newer is known. */
static void icon_seen(const char *chat, const char *thread, const char *icon, int now)
{
    char p[128], rows[160], had[64] = "", q[256];
    if (!thread[0] || !icon[0]) return;
    params2(p, sizeof p, chat, thread);
    db_query("SELECT icon FROM topic_icons WHERE chat=? AND thread=?", p, rows, sizeof rows);
    json_get(rows, "icon", had, sizeof had);
    if (had[0] && (!now || same(had, icon))) return;
    q[0] = 0;
    append(q, "[\"", sizeof q); append_json(q, chat, sizeof q);
    append(q, "\",\"", sizeof q); append_json(q, thread, sizeof q);
    append(q, "\",\"", sizeof q); append_json(q, icon, sizeof q); append(q, "\"]", sizeof q);
    db_exec("INSERT OR REPLACE INTO topic_icons(chat, thread, icon, done, tries) VALUES(?,?,?,0,0)", q);
    icon_next();
}

/* Its folder's picture is made again: a drawn one carries the name's first
 * letter. */
static void icon_again(const char *chat, const char *thread)
{
    char p[128];
    params2(p, sizeof p, chat, thread);
    db_exec("UPDATE topic_icons SET done=0, tries=0 WHERE chat=? AND thread=?", p);
}

/* The icon in [made], a forum_topic_created. */
static void icon_made(const char *chat, const char *thread, const char *made, int now)
{
    char color[16] = "", emoji[32] = "", icon[64] = "";
    j_text(j_get(made, "icon_color"), color, sizeof color);
    j_text(j_get(made, "icon_custom_emoji_id"), emoji, sizeof emoji);
    if (!color[0] && !emoji[0]) return;
    append(icon, color[0] ? color : "7322096", sizeof icon);
    append(icon, ",", sizeof icon);
    append(icon, emoji[0] ? emoji : "0", sizeof icon);
    icon_seen(chat, thread, icon, now);
}

/* One picture at a time: which, and the custom emoji on its way. */
static int icon_busy, icon_waited;
static struct { char chat[32]; char thread[24]; char icon[64]; char folder[16]; } icon_at;

static int icon_ask(const char *path, const char *arg, http_done_t done)
{
    static char url[700];
    url[0] = 0;
    append(url, api, sizeof url);
    append(url, "/bot", sizeof url);
    append(url, token, sizeof url);
    append(url, path, sizeof url);
    url_add(url, arg, sizeof url);
    return http_get(url, done, 0) == 0;
}

/* [ok]: its folder wears it. Otherwise it is tried again in a minute, five
 * times, then left as it is until it changes or she starts again. */
static void icon_done(int ok)
{
    char p[128];
    params2(p, sizeof p, icon_at.chat, icon_at.thread);
    if (ok) db_exec("UPDATE topic_icons SET done=1 WHERE chat=? AND thread=?", p);
    else db_exec("UPDATE topic_icons SET tries=tries+1 WHERE chat=? AND thread=?", p);
    char l[96] = "bridge: picture of ";
    append(l, icon_at.folder, sizeof l);
    append(l, ok ? " set" : " not set, tried again later", sizeof l);
    bot_log(l);
    icon_busy = 0;
    if (ok) icon_next();
}

/* Drawn as Telegram draws a topic with no emoji. */
static void icon_draw(void)
{
    char color[16] = "", p[128], rows[400], name[200] = "";
    for (unsigned i = 0; icon_at.icon[i] >= '0' && icon_at.icon[i] <= '9' && i + 1 < sizeof color; i++) {
        color[i] = icon_at.icon[i];
        color[i + 1] = 0;
    }
    params2(p, sizeof p, icon_at.chat, icon_at.thread);
    db_query("SELECT name FROM topic_names WHERE chat=? AND thread=?", p, rows, sizeof rows);
    json_get(rows, "name", name, sizeof name);
    icon_done(group_drawn(icon_at.folder, color[0] ? color : "7322096", name));
}

static void icon_bytes(int status, const char *body, int len, void *ctx)
{
    (void)ctx;
    /* A full buffer is a file cut short. */
    icon_done(status == 200 && len > 0 && len < BOT_BODY_MAX - 1 &&
              group_picture(icon_at.folder, body, len));
}

static void icon_file(int status, const char *body, int len, void *ctx)
{
    (void)len; (void)ctx;
    char path[200] = "", tail[400] = "";
    const char *r = status == 200 ? j_get(body, "result") : 0;
    j_text(r ? j_get(r, "file_path") : 0, path, sizeof path);
    static char url[700];
    if (!path[0]) { icon_done(0); return; }
    url[0] = 0;
    append(url, api, sizeof url);
    append(url, "/file/bot", sizeof url);
    append(url, token, sizeof url);
    append(url, "/", sizeof url);
    append(tail, path, sizeof tail);
    append(url, tail, sizeof url);
    if (http_get(url, icon_bytes, 0) != 0) icon_done(0);
}

/* getCustomEmojiStickers: a still picture of it, its thumbnail when it
 * moves. */
static void icon_sticker(int status, const char *body, int len, void *ctx)
{
    (void)len; (void)ctx;
    char id[160] = "", moves[8] = "", film[8] = "";
    if (status != 200) { icon_done(0); return; }
    const char *r = j_get(body, "result");
    while (r && (*r == '[' || *r == ' ')) r++;
    if (r && *r == '{') {
        const char *th = j_get(r, "thumbnail");
        if (!th) th = j_get(r, "thumb");
        j_text(th ? j_get(th, "file_id") : 0, id, sizeof id);
        j_text(j_get(r, "is_animated"), moves, sizeof moves);
        j_text(j_get(r, "is_video"), film, sizeof film);
        if (!id[0] && !same(moves, "true") && !same(film, "true"))
            j_text(j_get(r, "file_id"), id, sizeof id);
    }
    if (!id[0]) { icon_draw(); return; }
    if (!icon_ask("/getFile?file_id=", id, icon_file)) icon_done(0);
}

/* getChat: the group's own photo, the small one. */
static void icon_chat(int status, const char *body, int len, void *ctx)
{
    (void)len; (void)ctx;
    char id[160] = "";
    if (status != 200) { icon_done(0); return; }
    const char *r = j_get(body, "result");
    const char *ph = r ? j_get(r, "photo") : 0;
    j_text(ph ? j_get(ph, "small_file_id") : 0, id, sizeof id);
    if (!id[0]) { icon_done(group_drawn(icon_at.folder, "", "")); return; }
    if (!icon_ask("/getFile?file_id=", id, icon_file)) icon_done(0);
}

/* The next folder whose picture is not the topic's icon yet, begun. */
static void icon_step(void)
{
    char rows[300], p[128];
    icon_at.chat[0] = icon_at.thread[0] = icon_at.icon[0] = icon_at.folder[0] = 0;
    db_query("SELECT i.chat AS chat, i.thread AS thread, i.icon AS icon FROM topic_icons i "
             "WHERE i.done=0 AND i.tries<5 AND NOT EXISTS (SELECT 1 FROM gone g WHERE g.chat=i.chat) "
             "AND (i.thread='1' OR EXISTS (SELECT 1 FROM topics t WHERE t.chat=i.chat AND t.thread=i.thread)) "
             "ORDER BY i.tries LIMIT 1", 0, rows, sizeof rows);
    json_get(rows, "chat", icon_at.chat, sizeof icon_at.chat);
    json_get(rows, "thread", icon_at.thread, sizeof icon_at.thread);
    json_get(rows, "icon", icon_at.icon, sizeof icon_at.icon);
    if (!icon_at.chat[0]) return;
    icon_busy = 1;
    icon_waited = 0;
    if (same(icon_at.thread, "1")) {
        if (!bridge_of("chat", icon_at.chat, icon_at.folder, sizeof icon_at.folder) ||
            !icon_ask("/getChat?chat_id=", icon_at.chat, icon_chat)) icon_done(0);
        return;
    }
    params2(p, sizeof p, icon_at.chat, icon_at.thread);
    db_query("SELECT folder FROM topics WHERE chat=? AND thread=?", p, rows, sizeof rows);
    json_get(rows, "folder", icon_at.folder, sizeof icon_at.folder);
    const char *emoji = icon_at.icon;
    while (*emoji && *emoji != ',') emoji++;
    if (*emoji == ',') emoji++;
    if (!emoji[0] || same(emoji, "0")) { icon_draw(); return; }
    char ids[64] = "[\"";
    append(ids, emoji, sizeof ids);
    append(ids, "\"]", sizeof ids);
    if (!icon_ask("/getCustomEmojiStickers?custom_emoji_ids=", ids, icon_sticker)) icon_done(0);
}

/* A few drawn ones at once, or one whose image Telegram is asked for; the
 * rest follow it, or wait for the minute. A loop, never one inside the
 * other: a group can have a hundred topics. */
static void icon_next(void)
{
    static int in;
    if (in || !token[0]) return;
    in = 1;
    for (int i = 0; i < 5 && !icon_busy; i++) {
        icon_step();
        if (!icon_at.chat[0]) break;
    }
    in = 0;
}

/* Topic [thread] of [chat] is called [name] on Telegram now: its folder
 * [folder] is renamed when it was called something else. */
static void bridge_topic_named(const char *chat, const char *thread, const char *name,
                               const char *folder)
{
    if (!name || !name[0] || !folder[0]) return;
    char p[128], rows[400], had[200] = "";
    params2(p, sizeof p, chat, thread);
    db_query("SELECT name FROM topic_names WHERE chat=? AND thread=?", p, rows, sizeof rows);
    json_get(rows, "name", had, sizeof had);
    if (same(had, name)) return;
    if (!group_rename(folder, name)) {
        bot_log("bridge: a folder could not be renamed");
        return;
    }
    bridge_topic_remember(chat, thread, name);
    icon_again(chat, thread);
    char l[64] = "bridge: folder ";
    append(l, folder, sizeof l);
    append(l, " renamed", sizeof l);
    bot_log(l);
}

/* The name topic [thread] was MADE with, which every message in it carries
 * for good: it names a folder that has no name yet, or only its number, and
 * never undoes a rename. "News and happenings" went back to "Blog", the name
 * it was made with, at the next message in it (2026-12-22). */
static void bridge_topic_made(const char *chat, const char *thread, const char *name,
                              const char *folder)
{
    char p[128], rows[400], had[200] = "", number[40] = "Topic ";
    params2(p, sizeof p, chat, thread);
    db_query("SELECT name FROM topic_names WHERE chat=? AND thread=?", p, rows, sizeof rows);
    json_get(rows, "name", had, sizeof had);
    append(number, thread, sizeof number);
    if (!had[0] || same(had, number)) bridge_topic_named(chat, thread, name, folder);
}

/* The folder of topic [thread] of Telegram group [chat] ([num] its
 * number), made inside [x5] when there is none yet and named [name]. 1 with
 * its callsign in [out]. */
static int bridge_topic(const char *chat, const char *num, const char *thread,
                        const char *name, const char *x5, char *out, unsigned cap)
{
    char p[128], rows[160];
    params2(p, sizeof p, chat, thread);
    db_query("SELECT folder FROM topics WHERE chat=? AND thread=?", p, rows, sizeof rows);
    json_get(rows, "folder", out, cap);
    if (out[0]) {
        bridge_topic_made(chat, thread, name, out);
        return 1;
    }
    char addr[48] = "TG";
    append(addr, num, sizeof addr);
    append(addr, "H", sizeof addr);
    append(addr, thread, sizeof addr);
    if (!group_stating("telegram", addr, out, cap)) {
        char nick[160] = "";
        if (name[0]) bot__cpy(nick, name, sizeof nick);
        else { append(nick, "Topic ", sizeof nick); append(nick, thread, sizeof nick); }
        if (!group_folder(x5, nick, out, cap)) return 0;
        if (!group_state(out, "telegram", addr)) return 0;
        bridge_topic_remember(chat, thread, nick);
    } else {
        bridge_topic_made(chat, thread, name, out);
    }
    char q[160];
    q[0] = 0;
    append(q, "[\"", sizeof q); append_json(q, chat, sizeof q);
    append(q, "\",\"", sizeof q); append_json(q, thread, sizeof q);
    append(q, "\",\"", sizeof q); append_json(q, out, sizeof q); append(q, "\"]", sizeof q);
    db_exec("INSERT OR REPLACE INTO topics(chat, thread, folder) VALUES(?,?,?)", q);
    return 1;
}

/* The words of Telegram message [m] as XPRS carries them: its text or
 * caption, and words standing for what it holds (as the app writes them,
 * telegram_bridge mediaWords). Empty for a service message (somebody joined,
 * a pin) and anything else nobody wrote. */
static void bridge_words(const char *m, char *out, unsigned cap)
{
    out[0] = 0;
    j_text(j_get(m, "text"), out, cap);
    if (!out[0]) j_text(j_get(m, "caption"), out, cap);
    static const char *const files[] = {"document", "video", "audio", "voice", "animation",
                                        "video_note", "sticker", 0};
    static const char *const other[] = {"location", "venue", "contact", "poll", "dice", 0};
    const char *media = 0;
    if (j_get(m, "photo")) media = "[photo]";
    for (int i = 0; !media && files[i]; i++) if (j_get(m, files[i])) media = "[file]";
    for (int i = 0; !media && other[i]; i++) if (j_get(m, other[i])) media = "[attachment]";
    if (!media) return;
    if (out[0]) append(out, " ", cap);
    append(out, media, cap);
}

/* A message in a Telegram group she is in. */
static void bridge_from_tg(const char *m)
{
    const char *chat = j_get(m, "chat"), *from = j_get(m, "from");
    char type[16], chat_id[32], title[96], tg[32], first[48], last[48], bot[8], mid[24], text[1200];
    j_text(chat ? j_get(chat, "type") : 0, type, sizeof type);
    j_text(chat ? j_get(chat, "id") : 0, chat_id, sizeof chat_id);
    j_text(chat ? j_get(chat, "title") : 0, title, sizeof title);
    j_text(from ? j_get(from, "id") : 0, tg, sizeof tg);
    j_text(from ? j_get(from, "first_name") : 0, first, sizeof first);
    j_text(from ? j_get(from, "last_name") : 0, last, sizeof last);
    j_text(from ? j_get(from, "is_bot") : 0, bot, sizeof bot);
    char date[24];
    j_text(j_get(m, "message_id"), mid, sizeof mid);
    j_text(j_get(m, "date"), date, sizeof date);
    bridge_words(m, text, sizeof text);
    /* A topic opened there: its folder at once, before anybody writes in
     * it (a topic is only in a supergroup). */
    /* A topic renamed there: its folder follows (only a name change says
     * "name"; an icon change does not). */
    const char *edited = j_get(m, "forum_topic_edited");
    if (edited) {
        char thread[24] = "", tname[160] = "", p[128], rows[160], folder[16] = "";
        j_text(j_get(m, "message_thread_id"), thread, sizeof thread);
        j_text(j_get(edited, "name"), tname, sizeof tname);
        params2(p, sizeof p, chat_id, thread);
        db_query("SELECT folder FROM topics WHERE chat=? AND thread=?", p, rows, sizeof rows);
        json_get(rows, "folder", folder, sizeof folder);
        if (thread[0] && tname[0]) bridge_topic_named(chat_id, thread, tname, folder);
        /* Its icon too, only when that changed; empty: it wears none now. */
        const char *worn = j_get(edited, "icon_custom_emoji_id");
        if (thread[0] && worn) {
            char emoji[32] = "", had[64] = "", icon[64] = "";
            j_text(worn, emoji, sizeof emoji);
            db_query("SELECT icon FROM topic_icons WHERE chat=? AND thread=?", p, rows, sizeof rows);
            json_get(rows, "icon", had, sizeof had);
            for (unsigned i = 0; had[i]; i++) if (had[i] == ',') had[i] = 0;
            append(icon, had[0] ? had : "7322096", sizeof icon);
            append(icon, ",", sizeof icon);
            append(icon, emoji[0] ? emoji : "0", sizeof icon);
            icon_seen(chat_id, thread, icon, 1);
        }
        return;
    }
    const char *opened = j_get(m, "forum_topic_created");
    if (opened) {
        char thread[24] = "", tname[160] = "", x5o[16], folder[16];
        j_text(j_get(m, "message_thread_id"), thread, sizeof thread);
        j_text(j_get(opened, "name"), tname, sizeof tname);
        if (thread[0] && starts(chat_id, "-100") &&
            bridge_open(chat_id, type, title, x5o, sizeof x5o))
            bridge_topic(chat_id, chat_id + 4, thread, tname, x5o, folder, sizeof folder);
        icon_made(chat_id, thread, opened, 1);
        return;
    }
    /* The group's photo changed, or was taken away. */
    if (j_get(m, "new_chat_photo") || j_get(m, "delete_chat_photo")) {
        icon_again(chat_id, "1");
        icon_next();
        return;
    }
    if (!tg[0] || same(bot, "true") || !text[0]) return;
    char x5[16];
    if (!bridge_open(chat_id, type, title, x5, sizeof x5)) return;
    /* The number Telegram knows the group by, in its ids of messages. */
    const char *num = chat_id[0] == '-' ? chat_id + 1 : chat_id;
    if (starts(chat_id, "-100")) num = chat_id + 4;
    /* What it answers. In a group split into topics a message that answers
     * nothing still points at its topic's first message: that one is no
     * message anybody wrote, and nothing is named. */
    const char *re = j_get(m, "reply_to_message");
    char rid[24] = "", r[64] = "", rbot[8] = "", topic_name[160] = "";
    const char *made = re ? j_get(re, "forum_topic_created") : 0;
    if (re) {
        if (made) j_text(j_get(made, "name"), topic_name, sizeof topic_name);
        else {
            const char *rfrom = j_get(re, "from");
            j_text(j_get(re, "message_id"), rid, sizeof rid);
            j_text(rfrom ? j_get(rfrom, "is_bot") : 0, rbot, sizeof rbot);
        }
    }
    if (rid[0] && same(rbot, "true")) {
        /* Hers, said from XPRS: the XPRS message it was. */
        char p[96], rows[160];
        params2(p, sizeof p, chat_id, rid);
        db_query("SELECT pid FROM posted WHERE chat=? AND msg=?", p, rows, sizeof rows);
        json_get(rows, "pid", r, sizeof r);
    } else if (rid[0]) {
        bot__cpy(r, num, sizeof r);
        append(r, "-", sizeof r);
        append(r, rid, sizeof r);
    }
    /* A topic other than General: its folder. */
    char topic[16] = "", in[16];
    bot__cpy(in, x5, sizeof in);
    j_text(j_get(m, "is_topic_message"), topic, sizeof topic);
    if (same(topic, "true")) {
        char thread[24] = "";
        j_text(j_get(m, "message_thread_id"), thread, sizeof thread);
        if (thread[0] && !bridge_topic(chat_id, num, thread, topic_name, x5, in, sizeof in)) {
            bot_log("bridge: a topic has no folder, its words stay in the group");
            bot__cpy(in, x5, sizeof in);
        }
        if (made) icon_made(chat_id, thread, made, 0);
    }
    char who[40] = "TG", name[100], zmid[64];
    append(who, tg, sizeof who);
    bot__cpy(name, first, sizeof name);
    if (last[0]) { append(name, " ", sizeof name); append(name, last, sizeof name); }
    bridge_name(who, name);
    bridge_join(x5, tg);
    /* Telegram's own id of the message, the chat's number and the
     * message's (9.11.5), and when it was said there: every copy of it,
     * whoever carries it, is then the same packet. */
    bot__cpy(zmid, num, sizeof zmid);
    append(zmid, "-", sizeof zmid);
    append(zmid, mid, sizeof zmid);
    long long at = 0;
    for (const char *d = date; *d >= '0' && *d <= '9'; d += 1) at = at * 10 + (*d - '0');
    carry_post(in, who, zmid, at, r[0] ? r : 0, text);
}

static void bridge_vault(const char *cm, const char *chat_id, const char *status);

/* She was added to a group, or her place there changed. */
static void bridge_member(const char *cm)
{
    const char *chat = j_get(cm, "chat"), *now = j_get(cm, "new_chat_member");
    char type[16], chat_id[32], title[96], status[24];
    j_text(chat ? j_get(chat, "type") : 0, type, sizeof type);
    j_text(chat ? j_get(chat, "id") : 0, chat_id, sizeof chat_id);
    j_text(chat ? j_get(chat, "title") : 0, title, sizeof title);
    j_text(now ? j_get(now, "status") : 0, status, sizeof status);
    if (same(type, "channel")) {
        bridge_vault(cm, chat_id, status);
        return;
    }
    char p[96], x5[16], had[16];
    params1(p, sizeof p, chat_id);
    int known = bridge_of("chat", chat_id, had, sizeof had);
    if (same(status, "left") || same(status, "kicked")) {
        /* Out of the group: she can neither read nor write there, so
         * nothing is bridged. The X5 stops stating the group, so the
         * people there who are on XPRS write in it with their own
         * accounts again; she keeps the X5 for when she is back. */
        db_exec("INSERT OR REPLACE INTO gone(chat) VALUES(?)", p);
        if (known) group_state(had, "telegram", "-");
        return;
    }
    if (!same(status, "member") && !same(status, "administrator")) return;
    int back = bridge_gone(chat_id);
    if (back) {
        db_exec("DELETE FROM gone WHERE chat=?", p);
        char addr[40];
        if (known && bridge_addr(chat_id, type, addr, sizeof addr))
            group_state(had, "telegram", addr);
    }
    if (!bridge_open(chat_id, type, title, x5, sizeof x5)) return;
    /* Whoever put her there is let into the X5 at once, when their account
     * is linked: waiting for their first words, the app of the one person
     * who wants the bridge knew nothing of it and handed over no topics. */
    const char *by = j_get(cm, "from");
    char adder[32] = "";
    j_text(by ? j_get(by, "id") : 0, adder, sizeof adder);
    if (adder[0]) bridge_join(x5, adder);
    if (known && !back) return;
    char html[200] = "Hi! This group is now on XPRS too, as <b>";
    append(html, x5, sizeof html);
    append(html, "</b>. I carry what is said here to XPRS and back.", sizeof html);
    tg_say_html(chat_id, html, "");
}

/* HTML-safe words for Telegram. */
static void bridge_html(char *out, unsigned cap, const char *in)
{
    unsigned o = 0;
    out[0] = 0;
    for (; *in && o + 6 < cap; in++) {
        const char *r = *in == '<' ? "&lt;" : *in == '>' ? "&gt;" : *in == '&' ? "&amp;" : 0;
        if (r) { while (*r) out[o++] = *r++; }
        else out[o++] = *in;
    }
    out[o] = 0;
}

/* A post in one of her X5 groups: said in its Telegram group. What she
 * just said waits here for Telegram to name the message it became. A post
 * Telegram did not take (busy, down, no free connection) is kept in
 * "unsent" and said again each minute, five times at most: the server hands
 * a group's posts again only when it starts. */
#define POSTED_MAX 8
static struct { char chat[32]; char pid[24]; char group[16]; char from[24]; char r[24]; char text[1300]; } posted_q[POSTED_MAX];
static int posted_next;

/* Post [pid] of [group] did not reach Telegram ([failed]: keep it, with
 * what bridge_say needs to say it again) or did ([failed] 0: forget it). */
static void bridge_unsent(const char *pid, const char *group, const char *from,
                          const char *text, const char *r, int failed)
{
    if (!pid[0]) return;
    static char q[3000];
    if (failed) {
        q[0] = 0;
        append(q, "[\"", sizeof q); append_json(q, pid, sizeof q);
        append(q, "\",\"", sizeof q); append_json(q, group, sizeof q);
        append(q, "\",\"", sizeof q); append_json(q, from, sizeof q);
        append(q, "\",\"", sizeof q); append_json(q, text, sizeof q);
        append(q, "\",\"", sizeof q); append_json(q, r, sizeof q); append(q, "\"]", sizeof q);
        db_exec("INSERT OR IGNORE INTO unsent(pid, grp, frm, words, r, tries) VALUES(?,?,?,?,?,0)", q);
        params1(q, sizeof q, pid);
        db_exec("UPDATE unsent SET tries = tries + 1 WHERE pid=?", q);
        db_exec("DELETE FROM unsent WHERE tries > 5", 0);
    } else {
        params1(q, sizeof q, pid);
        db_exec("DELETE FROM unsent WHERE pid=?", q);
    }
}

static void posted_sent(int status, const char *body, int len, void *ctx)
{
    int k = (int)(intptr_t)ctx;
    if (k < 0 || k >= POSTED_MAX) return;
    if (status != 200) {
        sent(status, body, len, 0);
        /* 400: Telegram will never take it (the topic is gone, the words
         * are not HTML it reads). Anything else is worth another try. */
        bridge_unsent(posted_q[k].pid, posted_q[k].group, posted_q[k].from, posted_q[k].text,
                      posted_q[k].r, status != 400);
        return;
    }
    bridge_unsent(posted_q[k].pid, "", "", "", "", 0);
    const char *res = j_get(body, "result");
    char mid[24] = "";
    j_text(res ? j_get(res, "message_id") : 0, mid, sizeof mid);
    if (!mid[0] || !posted_q[k].pid[0]) return;
    char q[160];
    q[0] = 0;
    append(q, "[\"", sizeof q); append_json(q, posted_q[k].chat, sizeof q);
    append(q, "\",\"", sizeof q); append_json(q, mid, sizeof q);
    append(q, "\",\"", sizeof q); append_json(q, posted_q[k].pid, sizeof q); append(q, "\"]", sizeof q);
    db_exec("INSERT OR REPLACE INTO posted(chat, msg, pid) VALUES(?,?,?)", q);
}

/* The Telegram chat [chat] (32) and topic [thread] (24, "" for none) that
 * [group], a bridged X5 or one of its folders, is. */
static int bridge_chat(const char *group, char *chat, char *thread)
{
    thread[0] = 0;
    if (bridge_of("x5", group, chat, 32)) return 1;
    char q[96], rows[160];
    params1(q, sizeof q, group);
    db_query("SELECT chat, thread FROM topics WHERE folder=?", q, rows, sizeof rows);
    json_get(rows, "chat", chat, 32);
    json_get(rows, "thread", thread, 24);
    return chat[0] != 0;
}

/* Telegram's number for XPRS message [id] of [group] in [chat], in [msg]
 * (24): one she said there, or one carried from there. */
static int bridge_there(const char *group, const char *chat, const char *id, char *msg)
{
    char q[96], rows[160], zmid[64], num[32];
    msg[0] = 0;
    params2(q, sizeof q, chat, id);
    db_query("SELECT msg FROM posted WHERE chat=? AND pid=?", q, rows, sizeof rows);
    json_get(rows, "msg", msg, 24);
    if (msg[0]) return 1;
    bot__cpy(num, starts(chat, "-100") ? chat + 4 : chat[0] == '-' ? chat + 1 : chat, sizeof num);
    append(num, "-", sizeof num);
    if (group_held(group, id, "zmid", zmid, sizeof zmid) && starts(zmid, num))
        bot__cpy(msg, zmid + len_of(num), 24);
    return msg[0] != 0;
}

/* Say post [id] of [group] (from [from], [text], answering [r] or "") in
 * its Telegram group or topic. */
static void bridge_say(const char *group, const char *id, const char *from, const char *text,
                       const char *r)
{
    char chat[32], thread[24];
    if (!bridge_chat(group, chat, thread)) return;
    if (bridge_gone(chat)) return;
    if (starts(from, "TG")) return; /* Telegram words never go back */
    /* Said there already: the server hands a group's posts again when it
     * starts, and a message goes to Telegram once. */
    if (id[0]) {
        char q[96], rows[128], had[24] = "";
        params2(q, sizeof q, chat, id);
        db_query("SELECT msg FROM posted WHERE chat=? AND pid=?", q, rows, sizeof rows);
        json_get(rows, "msg", had, sizeof had);
        if (had[0]) return;
    }
    static char html[1600];
    char words[1300];
    bridge_html(words, sizeof words, text);
    html[0] = 0;
    append(html, "<b>", sizeof html);
    append(html, from, sizeof html);
    append(html, "</b>: ", sizeof html);
    append(html, words, sizeof html);
    if (!token[0]) return;
    static char url[4000];
    url[0] = 0;
    append(url, api, sizeof url);
    append(url, "/bot", sizeof url);
    append(url, token, sizeof url);
    append(url, "/sendMessage?parse_mode=HTML&chat_id=", sizeof url);
    url_add(url, chat, sizeof url);
    if (thread[0]) {
        append(url, "&message_thread_id=", sizeof url);
        url_add(url, thread, sizeof url);
    }
    /* An answer to something she said there: answered there too. */
    if (r[0]) {
        char msg[24];
        bridge_there(group, chat, r, msg);
        if (msg[0]) {
            append(url, "&reply_to_message_id=", sizeof url);
            url_add(url, msg, sizeof url);
        }
    }
    append(url, "&text=", sizeof url);
    url_add(url, html, sizeof url);
    int k = posted_next;
    posted_next = (posted_next + 1) % POSTED_MAX;
    bot__cpy(posted_q[k].chat, chat, sizeof posted_q[k].chat);
    bot__cpy(posted_q[k].pid, id, sizeof posted_q[k].pid);
    bot__cpy(posted_q[k].group, group, sizeof posted_q[k].group);
    bot__cpy(posted_q[k].from, from, sizeof posted_q[k].from);
    bot__cpy(posted_q[k].r, r, sizeof posted_q[k].r);
    bot__cpy(posted_q[k].text, text, sizeof posted_q[k].text);
    if (http_get(url, posted_sent, (void *)(intptr_t)k) != 0) {
        bot_log("telegram: no free slot to send, kept for the next minute");
        bridge_unsent(id, group, from, text, r, 1);
    }
}

static void bridge_post(post_t *p)
{
    char r[24] = "";
    field(p->row, "r", r, sizeof r);
    bridge_say(p->group, p->id ? p->id : "", p->from, p->text, r);
}

/* ── likes, both ways ─────────────────────────────────────────────────── */
/* Any reaction on Telegram is a like here. A like here is the person's own
 * reaction there when their app is connected to Telegram; for everybody else
 * she puts one, and takes it back when nobody is left who needs it. */
#define HERS_MAX 8
static struct { char chat[32], msg[24]; int want; } hers_q[HERS_MAX];
static int hers_next;

static int like_count(const char *sql, const char *params)
{
    char rows[64], n[16] = "";
    db_query(sql, params, rows, sizeof rows);
    json_get(rows, "n", n, sizeof n);
    int v = 0;
    for (unsigned i = 0; n[i] >= '0' && n[i] <= '9'; i++) v = v * 10 + (n[i] - '0');
    return v;
}

static void params3(char *q, unsigned cap, const char *a, const char *b, const char *c)
{
    q[0] = 0;
    append(q, "[\"", cap); append_json(q, a, cap);
    append(q, "\",\"", cap); append_json(q, b, cap);
    append(q, "\",\"", cap); append_json(q, c, cap);
    append(q, "\"]", cap);
}

static void hers_send(const char *chat, const char *msg, int want);

static void hers_sent(int status, const char *body, int len, void *ctx)
{
    int k = (int)(intptr_t)ctx;
    if (k < 0 || k >= HERS_MAX) return;
    char q[96], chat[32], msg[24];
    int want = hers_q[k].want;
    bot__cpy(chat, hers_q[k].chat, sizeof chat);
    bot__cpy(msg, hers_q[k].msg, sizeof msg);
    hers_q[k].chat[0] = 0;
    params2(q, sizeof q, chat, msg);
    if (status != 200) {
        sent(status, body, len, 0);
        /* 400: the message is gone or takes no reactions. */
        db_exec(status == 400 ? "UPDATE likes_hers SET tries=9 WHERE chat=? AND msg=?"
                              : "UPDATE likes_hers SET tries=tries+1 WHERE chat=? AND msg=?", q);
        return;
    }
    db_exec(want ? "UPDATE likes_hers SET has=1, tries=0 WHERE chat=? AND msg=?"
                 : "UPDATE likes_hers SET has=0, tries=0 WHERE chat=? AND msg=?", q);
    /* Changed while it was on its way. */
    int now = like_count("SELECT want AS n FROM likes_hers WHERE chat=? AND msg=?", q);
    if (now != want) hers_send(chat, msg, now);
}

static void hers_send(const char *chat, const char *msg, int want)
{
    if (!token[0]) return;
    /* One on its way for this message: its answer looks again. */
    for (int i = 0; i < HERS_MAX; i++)
        if (same(hers_q[i].chat, chat) && same(hers_q[i].msg, msg)) return;
    int k = hers_next;
    if (hers_q[k].chat[0]) return; /* all busy: the next minute */
    static char url[600];
    url[0] = 0;
    append(url, api, sizeof url);
    append(url, "/bot", sizeof url);
    append(url, token, sizeof url);
    append(url, "/setMessageReaction?chat_id=", sizeof url);
    url_add(url, chat, sizeof url);
    append(url, "&message_id=", sizeof url);
    url_add(url, msg, sizeof url);
    append(url, "&reaction=", sizeof url);
    url_add(url, want ? "[{\"type\":\"emoji\",\"emoji\":\"❤\"}]" : "[]", sizeof url);
    bot__cpy(hers_q[k].chat, chat, sizeof hers_q[k].chat);
    bot__cpy(hers_q[k].msg, msg, sizeof hers_q[k].msg);
    hers_q[k].want = want;
    if (http_get(url, hers_sent, (void *)(intptr_t)k) != 0) hers_q[k].chat[0] = 0;
    else hers_next = (hers_next + 1) % HERS_MAX;
}

/* Her own reaction on [msg], as those who like it on XPRS need it now. */
static void hers_settle(const char *chat, const char *msg)
{
    char q[160], four[256];
    params2(q, sizeof q, chat, msg);
    bot__cpy(four, q, sizeof four);
    four[len_of(four) - 1] = ',';
    append(four, q + 1, sizeof four);
    int want = like_count("SELECT COUNT(*) AS n FROM likes_x WHERE chat=? AND msg=? AND x1 NOT IN "
                          "(SELECT l.x1 FROM links l, likes_tg t WHERE t.tg=l.tg AND t.chat=? AND t.msg=?)",
                          four) > 0;
    db_exec("INSERT OR IGNORE INTO likes_hers(chat, msg, want, has, tries) VALUES(?,?,0,0,0)", q);
    db_exec(want ? "UPDATE likes_hers SET want=1 WHERE chat=? AND msg=?"
                 : "UPDATE likes_hers SET want=0 WHERE chat=? AND msg=?", q);
    if (like_count("SELECT has AS n FROM likes_hers WHERE chat=? AND msg=?", q) != want)
        hers_send(chat, msg, want);
}

/* Each minute: what Telegram did not take, again. */
static void hers_again(void)
{
    static char rows[400];
    char chat[32] = "", msg[24] = "", want[8] = "";
    db_query("SELECT chat, msg, want FROM likes_hers WHERE want<>has AND tries<5 LIMIT 1", 0, rows, sizeof rows);
    json_get(rows, "chat", chat, sizeof chat);
    json_get(rows, "msg", msg, sizeof msg);
    json_get(rows, "want", want, sizeof want);
    if (chat[0]) hers_send(chat, msg, want[0] == '1');
}

/* A like on XPRS, given or taken back. */
static void bridge_like(like_t *l)
{
    char chat[32], thread[24], msg[24], q[160];
    if (starts(l->from, "TG")) return; /* Telegram's own never go back */
    if (!bridge_chat(l->group, chat, thread) || bridge_gone(chat)) return;
    if (!bridge_there(l->group, chat, l->id, msg)) return;
    params3(q, sizeof q, chat, msg, l->from);
    db_exec(l->on ? "INSERT OR IGNORE INTO likes_x(chat, msg, x1) VALUES(?,?,?)"
                  : "DELETE FROM likes_x WHERE chat=? AND msg=? AND x1=?", q);
    hers_settle(chat, msg);
}

/* Somebody's reactions on a Telegram message changed: the first one is
 * their like, whatever the emoji, and the last one gone takes it back. */
static void bridge_reacted(const char *mr)
{
    const char *chat = j_get(mr, "chat"), *user = j_get(mr, "user"), *now = j_get(mr, "new_reaction");
    char chat_id[32], msg[24], tg[32], bot[8], first[48], last[48], x5[16], q[160];
    j_text(chat ? j_get(chat, "id") : 0, chat_id, sizeof chat_id);
    j_text(j_get(mr, "message_id"), msg, sizeof msg);
    j_text(user ? j_get(user, "id") : 0, tg, sizeof tg); /* none: said as a channel */
    j_text(user ? j_get(user, "is_bot") : 0, bot, sizeof bot);
    if (!tg[0] || !msg[0] || !now || same(bot, "true")) return;
    if (!bridge_of("chat", chat_id, x5, sizeof x5) || bridge_gone(chat_id)) return;
    now = j_ws(now);
    int on = *now == '[' && *j_ws(now + 1) != ']';
    params3(q, sizeof q, chat_id, msg, tg);
    int had = like_count("SELECT COUNT(*) AS n FROM likes_tg WHERE chat=? AND msg=? AND tg=?", q) > 0;
    if (on == had) return; /* another emoji: still one like */
    int carried = !on && like_count("SELECT carried AS n FROM likes_tg WHERE chat=? AND msg=? AND tg=?", q);
    /* Liked on XPRS by the same person already: that one stands. */
    int theirs = 0;
    if (on) {
        char ltg[32] = "", luser[TG_USER_MAX] = "", x1[16] = "", p[160];
        if (link_of("tg", tg, ltg, sizeof ltg, luser, sizeof luser, x1, sizeof x1) && x1[0]) {
            params3(p, sizeof p, chat_id, msg, x1);
            theirs = like_count("SELECT COUNT(*) AS n FROM likes_x WHERE chat=? AND msg=? AND x1=?", p) > 0;
        }
    }
    if ((on && !theirs) || carried) {
        char p[96], rows[160], pid[24] = "", mid[64] = "", where[16], id[24], who[40] = "TG", name[100];
        params2(p, sizeof p, chat_id, msg);
        db_query("SELECT pid FROM posted WHERE chat=? AND msg=?", p, rows, sizeof rows);
        json_get(rows, "pid", pid, sizeof pid);
        if (!pid[0]) {
            append(mid, starts(chat_id, "-100") ? chat_id + 4 : chat_id[0] == '-' ? chat_id + 1 : chat_id, sizeof mid);
            append(mid, "-", sizeof mid);
            append(mid, msg, sizeof mid);
        }
        append(who, tg, sizeof who);
        if (group_find(x5, pid, mid, where, id)) {
            if (on) {
                j_text(j_get(user, "first_name"), first, sizeof first);
                j_text(j_get(user, "last_name"), last, sizeof last);
                bot__cpy(name, first, sizeof name);
                if (last[0]) { append(name, " ", sizeof name); append(name, last, sizeof name); }
                bridge_name(who, name);
            }
            carried = carry_like(where, who, id, on);
        }
    }
    db_exec(!on ? "DELETE FROM likes_tg WHERE chat=? AND msg=? AND tg=?"
            : carried ? "INSERT OR REPLACE INTO likes_tg(chat, msg, tg, carried) VALUES(?,?,?,1)"
                      : "INSERT OR REPLACE INTO likes_tg(chat, msg, tg, carried) VALUES(?,?,?,0)", q);
    hers_settle(chat_id, msg);
}

/* Each minute: the posts Telegram did not take, again, a few at a time. */
static void bridge_resend(void)
{
    for (int i = 0; i < 3; i++) {
        static char rows[2000];
        char pid[24] = "", grp[16] = "", from[24] = "", r[24] = "", q[64];
        static char words[1300];
        q[0] = 0;
        append(q, "[", sizeof q);
        number(q, i, sizeof q);
        append(q, "]", sizeof q);
        db_query("SELECT pid, grp, frm, words, r FROM unsent LIMIT 1 OFFSET ?", q, rows, sizeof rows);
        json_get(rows, "pid", pid, sizeof pid);
        if (!pid[0]) break;
        json_get(rows, "grp", grp, sizeof grp);
        json_get(rows, "frm", from, sizeof from);
        json_get(rows, "words", words, sizeof words);
        json_get(rows, "r", r, sizeof r);
        bridge_say(grp, pid, from, words, r);
    }
}

/* The topics a group already had when she came. Telegram lists a group's
 * topics to a person's account and never to a bot, so a person in the group
 * hands them to her, from their own account, one of two ways:
 *
 *   on Telegram, in her private chat (Telegram says who sent it):
 *     /ztopics <group chat id>
 *     <topic id> <its name>
 *     ...
 *   on XPRS, from the app of somebody linked with her:
 *     t:command d:<her> cmd:ztopic arg:TG<group>H<topic> zicon:<colour>,<emoji> m:<its name>
 *     (zicon: how Telegram draws it, 0 for no custom emoji; may be left out)
 *
 * Either way the topics wait in "offered" until Telegram says that
 * account is in the group; then each gets its folder, as a topic somebody
 * writes in does. */
static void fetch_next(void);

#define OFFER_MAX 8
static struct { char chat[32]; char tg[32]; char reply[32]; } offer_q[OFFER_MAX];
static int offer_next;

static void bridge_offered_setup(void)
{
    db_exec("CREATE TABLE IF NOT EXISTS offered(chat TEXT, thread TEXT, name TEXT, tg TEXT, PRIMARY KEY(chat, thread))", 0);
    /* The icon said with it, in a table of its own: "offered" is older. */
    db_exec("CREATE TABLE IF NOT EXISTS offered_icons(chat TEXT, thread TEXT, icon TEXT, tg TEXT, PRIMARY KEY(chat, thread))", 0);
}

/* Keep topic [thread] named [name] of [chat], said by Telegram account [tg]. */
static void offer_keep(const char *chat, const char *thread, const char *name, const char *tg)
{
    char q[400];
    q[0] = 0;
    append(q, "[\"", sizeof q); append_json(q, chat, sizeof q);
    append(q, "\",\"", sizeof q); append_json(q, thread, sizeof q);
    append(q, "\",\"", sizeof q); append_json(q, name, sizeof q);
    append(q, "\",\"", sizeof q); append_json(q, tg, sizeof q); append(q, "\"]", sizeof q);
    db_exec("INSERT OR REPLACE INTO offered(chat, thread, name, tg) VALUES(?,?,?,?)", q);
}

static void offer_checked(int status, const char *body, int len, void *ctx)
{
    (void)len;
    int k = (int)(intptr_t)ctx;
    if (k < 0 || k >= OFFER_MAX || !offer_q[k].chat[0]) return;
    char st[24] = "", p[96];
    if (status != 200) {
        /* No answer is no verdict: what was offered waits for the next
         * check of this account, and nothing is refused. */
        bot_log("bridge: Telegram did not say who is in the group, kept for the next ask");
        if (offer_q[k].reply[0]) tg_say_html(offer_q[k].reply, "Telegram did not answer me, send it again in a minute.", "");
        offer_q[k].chat[0] = 0;
        return;
    }
    const char *res = j_get(body, "result");
    j_text(res ? j_get(res, "status") : 0, st, sizeof st);
    params2(p, sizeof p, offer_q[k].chat, offer_q[k].tg);
    int made = 0, fetching = 0, in = same(st, "creator") || same(st, "administrator") || same(st, "member");
    char x5[16];
    if (!in) {
        bot_log("bridge: topics offered by somebody not in their group");
    } else if (bridge_of("chat", offer_q[k].chat, x5, sizeof x5) && !bridge_gone(offer_q[k].chat)) {
        for (int i = 0; i < 100; i++) {
            char rows[400], thread[24] = "", name[160] = "", folder[16];
            db_query("SELECT thread, name FROM offered WHERE chat=? AND tg=? LIMIT 1", p, rows, sizeof rows);
            json_get(rows, "thread", thread, sizeof thread);
            json_get(rows, "name", name, sizeof name);
            if (!thread[0]) break;
            if (bridge_topic(offer_q[k].chat, offer_q[k].chat + 4, thread, name, x5, folder, sizeof folder)) {
                /* Said by somebody who sees the topics now, so a rename. */
                bridge_topic_named(offer_q[k].chat, thread, name, folder);
                made++;
            }
            char d[96], icon[64] = "";
            params2(d, sizeof d, offer_q[k].chat, thread);
            db_query("SELECT icon FROM offered_icons WHERE chat=? AND thread=?", d, rows, sizeof rows);
            json_get(rows, "icon", icon, sizeof icon);
            icon_seen(offer_q[k].chat, thread, icon, 1);
            db_exec("DELETE FROM offered_icons WHERE chat=? AND thread=?", d);
            db_exec("DELETE FROM offered WHERE chat=? AND thread=?", d);
        }
        /* The messages it said XPRS lacks: fetched from Telegram now. */
        for (int i = 0; i < 200; i++) {
            char rows[200], msg[24] = "", thread[24] = "", q[160];
            db_query("SELECT msg, thread FROM wanted WHERE chat=? AND tg=? LIMIT 1", p, rows, sizeof rows);
            json_get(rows, "msg", msg, sizeof msg);
            json_get(rows, "thread", thread, sizeof thread);
            if (!msg[0]) break;
            q[0] = 0;
            append(q, "[\"", sizeof q); append_json(q, offer_q[k].chat, sizeof q);
            append(q, "\",\"", sizeof q); append_json(q, msg, sizeof q);
            append(q, "\",\"", sizeof q); append_json(q, thread, sizeof q); append(q, "\"]", sizeof q);
            db_exec("INSERT OR REPLACE INTO fetch(chat, msg, thread) VALUES(?,?,?)", q);
            char d[96];
            params2(d, sizeof d, offer_q[k].chat, msg);
            db_exec("DELETE FROM wanted WHERE chat=? AND msg=?", d);
            fetching++;
        }
        fetch_next();
    }
    db_exec("DELETE FROM wanted WHERE chat=? AND tg=?", p);
    db_exec("DELETE FROM offered WHERE chat=? AND tg=?", p);
    db_exec("DELETE FROM offered_icons WHERE chat=? AND tg=?", p);
    if (offer_q[k].reply[0]) {
        char t[160];
        t[0] = 0;
        if (!in) bot__cpy(t, "Telegram says you are not in that group, so I did nothing.", sizeof t);
        else if (fetching) {
            append(t, "Fetching ", sizeof t);
            number(t, fetching, sizeof t);
            append(t, fetching == 1 ? " message from Telegram." : " messages from Telegram.", sizeof t);
        } else {
            append(t, "Done: ", sizeof t);
            number(t, made, sizeof t);
            append(t, made == 1 ? " folder made." : " folders made.", sizeof t);
        }
        tg_say_html(offer_q[k].reply, t, "");
    }
    offer_q[k].chat[0] = 0;
}

/* Ask Telegram whether account [tg] is in [chat], then make the folders it
 * offered. [reply]: her private chat with it, to say what was done, or "". */
static int offer_check(const char *chat, const char *tg, const char *reply)
{
    int k = offer_next;
    offer_next = (offer_next + 1) % OFFER_MAX;
    bot__cpy(offer_q[k].chat, chat, sizeof offer_q[k].chat);
    bot__cpy(offer_q[k].tg, tg, sizeof offer_q[k].tg);
    bot__cpy(offer_q[k].reply, reply, sizeof offer_q[k].reply);
    static char url[400];
    url[0] = 0;
    append(url, api, sizeof url);
    append(url, "/bot", sizeof url);
    append(url, token, sizeof url);
    append(url, "/getChatMember?chat_id=", sizeof url);
    url_add(url, chat, sizeof url);
    append(url, "&user_id=", sizeof url);
    url_add(url, tg, sizeof url);
    if (!token[0] || http_get(url, offer_checked, (void *)(intptr_t)k) != 0) {
        offer_q[k].chat[0] = 0;
        return 0;
    }
    return 1;
}

/* Digits of [s] into [out]; the rest of [s] after them. */
static const char *digits(const char *s, char *out, unsigned cap)
{
    unsigned n = 0;
    while (*s >= '0' && *s <= '9' && n + 1 < cap) out[n++] = *s++;
    out[n] = 0;
    return s;
}

/* "/ztopics <chat>" and a topic a line, in her private chat on Telegram. */
static int bridge_tg_topics(const char *reply, const char *tg, const char *text)
{
    const char *s = text + 8; /* past "/ztopics" */
    while (*s == ' ') s++;
    char chat[32] = "-", x5[16];
    if (*s == '-') s++;
    s = digits(s, chat + 1, sizeof chat - 1);
    if (!starts(chat, "-100") || !bridge_of("chat", chat, x5, sizeof x5) || bridge_gone(chat)) {
        tg_say_html(reply, "I do not bridge that group.", "");
        return 1;
    }
    int n = 0;
    while (*s) {
        while (*s == '\n' || *s == '\r' || *s == ' ') s++;
        char thread[24], name[160];
        s = digits(s, thread, sizeof thread);
        while (*s == ' ') s++;
        unsigned k = 0;
        while (*s && *s != '\n' && *s != '\r') {
            if (k + 1 < sizeof name) name[k++] = *s;
            s++;
        }
        name[k] = 0;
        if (thread[0] && !same(thread, "1")) { offer_keep(chat, thread, name, tg); n++; }
        else if (!thread[0]) while (*s && *s != '\n') s++;
    }
    if (!n) tg_say_html(reply, "Send /ztopics with the group and then one topic a line: its number and its name.", "");
    else if (!offer_check(chat, tg, reply)) tg_say_html(reply, "I am busy, ask again later.", "");
    return 1;
}

/* "cmd:ztopic": 1 when the command was this. */
static int bridge_offer(cmd_t *c)
{
    if (!same(c->word, "ztopic")) return 0;
    char num[24] = "", thread[24] = "";
    const char *a = c->arg;
    if (starts(a, "TG")) {
        const char *r = digits(a + 2, num, sizeof num);
        if (*r == 'H') r = digits(r + 1, thread, sizeof thread);
        if (*r) thread[0] = 0;
    }
    /* Topic 1 is General, which is the group itself. */
    if (!num[0] || !thread[0] || same(thread, "1")) {
        result(c, 400, "Name the topic as TG<group>H<topic>.");
        return 1;
    }
    char chat[32] = "-100", x5[16];
    append(chat, num, sizeof chat);
    if (!bridge_of("chat", chat, x5, sizeof x5) || bridge_gone(chat)) {
        result(c, 404, "I do not bridge that group.");
        return 1;
    }
    char p[96], rows[160], had[16] = "", icon[64] = "", worn[64] = "";
    field(c->row, "zicon", icon, sizeof icon);
    for (unsigned i = 0; icon[i]; i++)
        if (icon[i] != ',' && (icon[i] < '0' || icon[i] > '9')) icon[0] = 0;
    params2(p, sizeof p, chat, thread);
    db_query("SELECT icon FROM topic_icons WHERE chat=? AND thread=?", p, rows, sizeof rows);
    json_get(rows, "icon", worn, sizeof worn);
    db_query("SELECT folder FROM topics WHERE chat=? AND thread=?", p, rows, sizeof rows);
    json_get(rows, "folder", had, sizeof had);
    if (had[0] && (!icon[0] || same(icon, worn))) {
        /* Named so already: nothing to check or do. */
        char nrows[400], was[200] = "";
        db_query("SELECT name FROM topic_names WHERE chat=? AND thread=?", p, nrows, sizeof nrows);
        json_get(nrows, "name", was, sizeof was);
        if (same(was, c->text ? c->text : "")) {
            result(c, 200, "That topic has its folder already.");
            return 1;
        }
    }
    char tg[32], tu[TG_USER_MAX], x1[16];
    if (!link_of("x1", c->from, tg, sizeof tg, tu, sizeof tu, x1, sizeof x1)) {
        result(c, 403, "Link your Telegram account with me first: send me /link.");
        return 1;
    }
    offer_keep(chat, thread, c->text ? c->text : "", tg);
    if (icon[0]) {
        char q[256];
        q[0] = 0;
        append(q, "[\"", sizeof q); append_json(q, chat, sizeof q);
        append(q, "\",\"", sizeof q); append_json(q, thread, sizeof q);
        append(q, "\",\"", sizeof q); append_json(q, icon, sizeof q);
        append(q, "\",\"", sizeof q); append_json(q, tg, sizeof q); append(q, "\"]", sizeof q);
        db_exec("INSERT OR REPLACE INTO offered_icons(chat, thread, icon, tg) VALUES(?,?,?,?)", q);
    }
    if (!offer_check(chat, tg, "")) {
        result(c, 429, "I am busy, ask again later.");
        return 1;
    }
    result(c, 200, had[0] ? "Thanks, I will keep its folder named so." : "Thanks, I will make its folder.");
    return 1;
}

/* Messages of a bridged group XPRS does not have: said before she came, or
 * while she was down longer than Telegram keeps her updates (a day). A bot
 * cannot read a group's history, but it can forward any of its messages by
 * number: she forwards each into her vault, a private channel her owner
 * made her admin of, and Telegram hands back the message itself (author,
 * date, words), which she carries as if she had heard it, then deletes the
 * copy. What she carries comes from Telegram, never from whoever asked;
 * the asker only names the numbers, from an account Telegram says is in
 * the group (offer_check), on XPRS:
 *
 *   t:command d:<her> cmd:zsync arg:TG<group>H[<topic>] m:<numbers, spaces>
 *
 * Telegram allows a bot about twenty messages a minute into one chat. */
#define FETCH_PER_MINUTE 15
static int fetch_busy, fetch_budget = FETCH_PER_MINUTE, fetch_waited, fetch_done, fetch_gone;
static char fetch_why[80];
static struct { char chat[32]; char msg[24]; char thread[24]; } fetch_at;

/* A channel made her its admin: her vault, when her owner made it so. */
static void bridge_vault(const char *cm, const char *chat_id, const char *status)
{
    char had[32] = "";
    kv_get("vault", had, sizeof had);
    if (!same(status, "administrator")) {
        if (same(had, chat_id)) {
            kv_set("vault", "");
            bot_log("bridge: my vault channel is gone, no messages are fetched");
        }
        return;
    }
    const char *by = j_get(cm, "from");
    char tg[32] = "", t[32], tu[TG_USER_MAX], x1[16] = "";
    j_text(by ? j_get(by, "id") : 0, tg, sizeof tg);
    if (!tg[0] || !link_of("tg", tg, t, sizeof t, tu, sizeof tu, x1, sizeof x1) ||
        !same(x1, owner())) {
        char l[120] = "bridge: a channel made me its admin, not by my owner ";
        append(l, owner(), sizeof l);
        append(l, ": not used", sizeof l);
        bot_log(l);
        return;
    }
    kv_set("vault", chat_id);
    bot_log("bridge: messages are fetched through my owner's channel now");
}

/* Message [msg] of [chat] (topic [thread]) as Telegram handed it back. */
static void bridge_fetched(const char *res, const char *chat, const char *msg, const char *thread)
{
    const char *o = res ? j_get(res, "forward_origin") : 0;
    const char *u = o ? j_get(o, "sender_user") : 0;
    char tg[32] = "", first[48] = "", last[48] = "", bot[8] = "", date[24], text[1200], x5[16];
    if (u) {
        j_text(j_get(u, "id"), tg, sizeof tg);
        j_text(j_get(u, "first_name"), first, sizeof first);
        j_text(j_get(u, "last_name"), last, sizeof last);
        j_text(j_get(u, "is_bot"), bot, sizeof bot);
    } else {
        /* Somebody who hides their account in forwards: only the name they
         * go by comes back. Carried as the account the station owner named
         * for this message, never as one an asker claims. */
        char p[96], rows[128];
        params2(p, sizeof p, chat, msg);
        db_query("SELECT tg FROM authors WHERE chat=? AND msg=?", p, rows, sizeof rows);
        json_get(rows, "tg", tg, sizeof tg);
        db_exec("DELETE FROM authors WHERE chat=? AND msg=?", p);
        j_text(o ? j_get(o, "sender_user_name") : 0, first, sizeof first);
        if (!tg[0]) return; /* nobody named, or a channel: not carried */
    }
    j_text(j_get(o, "date"), date, sizeof date);
    /* A bot's words: hers came from XPRS, and another bot is not carried
     * live either. */
    if (!tg[0] || same(bot, "true")) { bot_log("bridge: fetched, a bot's words, not carried"); return; }
    bridge_words(res, text, sizeof text);
    if (!text[0]) { bot_log("bridge: fetched, no words"); return; }
    if (!bridge_of("chat", chat, x5, sizeof x5) || bridge_gone(chat)) { bot_log("bridge: fetched, not a bridged group"); return; }
    const char *num = chat[0] == '-' ? chat + 1 : chat;
    if (starts(chat, "-100")) num = chat + 4;
    char in[16];
    bot__cpy(in, x5, sizeof in);
    if (thread[0] && !same(thread, "1") && !bridge_topic(chat, num, thread, "", x5, in, sizeof in))
        bot__cpy(in, x5, sizeof in);
    char who[40] = "TG", name[100], zmid[64];
    append(who, tg, sizeof who);
    bot__cpy(name, first, sizeof name);
    if (last[0]) { append(name, " ", sizeof name); append(name, last, sizeof name); }
    bridge_name(who, name);
    bot__cpy(zmid, num, sizeof zmid);
    append(zmid, "-", sizeof zmid);
    append(zmid, msg, sizeof zmid);
    long long at = 0;
    for (const char *d = date; *d >= '0' && *d <= '9'; d++) at = at * 10 + (*d - '0');
    if (!carry_post(in, who, zmid, at, 0, text)) {
        char l[120] = "bridge: fetched ";
        append(l, zmid, sizeof l);
        append(l, " not carried (", sizeof l);
        append(l, in, sizeof l);
        append(l, ")", sizeof l);
        bot_log(l);
    }
}

static void fetched(int status, const char *body, int len, void *ctx)
{
    (void)len; (void)ctx;
    fetch_busy = 0;
    fetch_waited = 0;
    fetch_done++;
    /* Too many, or no answer at all: kept for the next minute. */
    if (status != 200 && status != 400) {
        fetch_budget = 0;
        char l[64] = "bridge: a fetch got ";
        number(l, status, sizeof l);
        append(l, ", again next minute", sizeof l);
        bot_log(l);
        return;
    }
    char p[96];
    params2(p, sizeof p, fetch_at.chat, fetch_at.msg);
    db_exec("DELETE FROM fetch WHERE chat=? AND msg=?", p);
    if (status == 400) {
        fetch_gone++;
        j_text(j_get(body, "description"), fetch_why, sizeof fetch_why);
    }
    if (status == 200) {
        const char *res = j_get(body, "result");
        bridge_fetched(res, fetch_at.chat, fetch_at.msg, fetch_at.thread);
        /* The copy in the vault served its purpose. */
        char vault[32] = "", vid[24] = "";
        kv_get("vault", vault, sizeof vault);
        j_text(res ? j_get(res, "message_id") : 0, vid, sizeof vid);
        if (vault[0] && vid[0]) {
            static char url[400];
            url[0] = 0;
            append(url, api, sizeof url);
            append(url, "/bot", sizeof url);
            append(url, token, sizeof url);
            append(url, "/deleteMessage?chat_id=", sizeof url);
            url_add(url, vault, sizeof url);
            append(url, "&message_id=", sizeof url);
            url_add(url, vid, sizeof url);
            http_get(url, sent, 0);
        }
    }
    /* 400: no such message (deleted, or a service message): nothing to carry. */
    fetch_next();
}

/* The next message to fetch, while the minute allows. */
static void fetch_next(void)
{
    if (fetch_busy || fetch_budget <= 0 || !token[0]) return;
    char vault[32] = "";
    if (kv_get("vault", vault, sizeof vault) <= 0 || !vault[0]) return;
    char rows[200];
    fetch_at.chat[0] = fetch_at.msg[0] = fetch_at.thread[0] = 0;
    db_query("SELECT chat, msg, thread FROM fetch LIMIT 1", 0, rows, sizeof rows);
    json_get(rows, "chat", fetch_at.chat, sizeof fetch_at.chat);
    json_get(rows, "msg", fetch_at.msg, sizeof fetch_at.msg);
    json_get(rows, "thread", fetch_at.thread, sizeof fetch_at.thread);
    if (!fetch_at.chat[0] || !fetch_at.msg[0]) return;
    static char url[400];
    url[0] = 0;
    append(url, api, sizeof url);
    append(url, "/bot", sizeof url);
    append(url, token, sizeof url);
    append(url, "/forwardMessage?disable_notification=true&chat_id=", sizeof url);
    url_add(url, vault, sizeof url);
    append(url, "&from_chat_id=", sizeof url);
    url_add(url, fetch_at.chat, sizeof url);
    append(url, "&message_id=", sizeof url);
    url_add(url, fetch_at.msg, sizeof url);
    if (http_get(url, fetched, 0) == 0) {
        fetch_busy = 1;
        fetch_budget--;
    }
}

/* Message numbers her owner queued from the station's terminal (KV "sync",
 * `bot kv <her> sync <file>`): a line per group or topic, "<chat> <topic>
 * <numbers...>", topic 1 for General. Whoever runs the station needs no
 * Telegram check. A number may name its author, "<number>:<account>", for
 * somebody who hides their account in forwards. A line "name <chat> <topic>
 * <its name>" says what a topic is called now ("rename ..." even when it is
 * the name kept); "remake ..." makes its folder again; "icon <chat> <topic>
 * <colour>,<emoji>" says how Telegram draws a topic; "cards <chat>" gives
 * the links carried before there were cards theirs; "add <X5> <callsign>"
 * lets somebody into a group she runs. Taken once, then cleared. */
static void bridge_owner_sync(void)
{
    static char list[16384];
    if (kv_get("sync", list, sizeof list) <= 0 || !list[0]) return;
    int n = 0;
    for (const char *s = list; *s;) {
        char chat[32] = "-", thread[24] = "", x5[16];
        while (*s == ' ' || *s == '\n' || *s == '\r') s++;
        /* "cards <chat>": the group, and each of its folders. */
        if (starts(s, "cards ")) {
            s += 6;
            while (*s == ' ') s++;
            if (*s == '-') s++;
            s = digits(s, chat + 1, sizeof chat - 1);
            while (*s && *s != '\n') s++;
            char p[128], last[24] = "0", l[96] = "bridge: links to give cards: ";
            int links = 0;
            if (bridge_of("chat", chat, x5, sizeof x5)) {
                int c = group_cards(x5);
                if (c > 0) links += c;
                for (int i = 0; i < 200; i++) {
                    char fr[160], f[16] = "";
                    params2(p, sizeof p, chat, last);
                    db_query("SELECT folder, thread FROM topics WHERE chat=? AND thread>? ORDER BY thread LIMIT 1", p, fr, sizeof fr);
                    json_get(fr, "folder", f, sizeof f);
                    if (!f[0]) break;
                    json_get(fr, "thread", last, sizeof last);
                    c = group_cards(f);
                    if (c > 0) links += c;
                }
            }
            number(l, links, sizeof l);
            bot_log(l);
            continue;
        }
        /* "icon <chat> <topic> <colour>,<emoji>": how a topic is drawn. */
        if (starts(s, "icon ")) {
            char icon[64] = "";
            unsigned k = 0;
            s += 5;
            while (*s == ' ') s++;
            if (*s == '-') s++;
            s = digits(s, chat + 1, sizeof chat - 1);
            while (*s == ' ') s++;
            s = digits(s, thread, sizeof thread);
            while (*s == ' ') s++;
            while (*s && *s != '\n' && *s != '\r') {
                if (k + 1 < sizeof icon && (*s == ',' || (*s >= '0' && *s <= '9'))) icon[k++] = *s;
                s++;
            }
            icon[k] = 0;
            icon_seen(chat, thread, icon, 1);
            continue;
        }
        /* "name <chat> <topic> <its name>": what a topic is called on
         * Telegram now, for its folder. */
        /* "remake <chat> <topic> <its name>": its folder made again, the
         * old one out of the group and no longer the topic (a folder whose
         * founding was lost can be read by nobody). */
        /* "rename ...": said again even when the name is the one kept. */
        /* "add <X5> <callsign>": somebody let into a group she runs, as a
         * linked Telegram sender is (bridge_add). */
        if (starts(s, "add ")) {
            char g[16] = "", who[16] = "";
            unsigned k = 0;
            s += 4;
            while (*s == ' ') s++;
            while (*s && *s != ' ' && *s != '\n' && k + 1 < sizeof g) g[k++] = *s++;
            g[k] = 0;
            while (*s == ' ') s++;
            k = 0;
            while (*s && *s != ' ' && *s != '\n' && *s != '\r' && k + 1 < sizeof who) who[k++] = *s++;
            who[k] = 0;
            while (*s && *s != '\n') s++;
            char l[64] = "bridge: ";
            append(l, who, sizeof l);
            append(l, g[0] && who[0] && bridge_add(g, who) ? " let into " : " not let into ", sizeof l);
            append(l, g, sizeof l);
            bot_log(l);
            continue;
        }
        int remake = starts(s, "remake ");
        int again = starts(s, "rename ");
        if (remake || again || starts(s, "name ")) {
            s += remake || again ? 7 : 5;
            while (*s == ' ') s++;
            if (*s == '-') s++;
            s = digits(s, chat + 1, sizeof chat - 1);
            while (*s == ' ') s++;
            s = digits(s, thread, sizeof thread);
            while (*s == ' ') s++;
            char name[160], p[128], rows[160], folder[16] = "";
            unsigned k = 0;
            while (*s && *s != '\n' && *s != '\r') {
                if (k + 1 < sizeof name) name[k++] = *s;
                s++;
            }
            name[k] = 0;
            params2(p, sizeof p, chat, thread);
            db_query("SELECT folder FROM topics WHERE chat=? AND thread=?", p, rows, sizeof rows);
            json_get(rows, "folder", folder, sizeof folder);
            if (again) db_exec("DELETE FROM topic_names WHERE chat=? AND thread=?", p);
            if (!remake) {
                bridge_topic_named(chat, thread, name, folder);
                continue;
            }
            char made[16] = "";
            if (folder[0] && bridge_of("chat", chat, x5, sizeof x5)) {
                group_state(folder, "telegram", "-");
                group_remove(x5, folder);
                db_exec("DELETE FROM topics WHERE chat=? AND thread=?", p);
                db_exec("DELETE FROM topic_names WHERE chat=? AND thread=?", p);
                bridge_topic(chat, chat + 4, thread, name, x5, made, sizeof made);
            }
            char l[80] = "bridge: folder ";
            append(l, folder[0] ? folder : "?", sizeof l);
            append(l, made[0] ? " made again as " : " not made again", sizeof l);
            append(l, made, sizeof l);
            bot_log(l);
            continue;
        }
        if (*s == '-') s++;
        s = digits(s, chat + 1, sizeof chat - 1);
        while (*s == ' ') s++;
        s = digits(s, thread, sizeof thread);
        int ok = starts(chat, "-100") && bridge_of("chat", chat, x5, sizeof x5);
        while (*s && *s != '\n') {
            char msg[24];
            while (*s == ' ' || *s == ',') s++;
            s = digits(s, msg, sizeof msg);
            char author[24] = "";
            if (*s == ':') s = digits(s + 1, author, sizeof author);
            if (!msg[0]) { while (*s && *s != ' ' && *s != '\n') s++; continue; }
            if (!ok) continue;
            if (author[0]) {
                char a[128];
                a[0] = 0;
                append(a, "[\"", sizeof a); append_json(a, chat, sizeof a);
                append(a, "\",\"", sizeof a); append_json(a, msg, sizeof a);
                append(a, "\",\"", sizeof a); append_json(a, author, sizeof a); append(a, "\"]", sizeof a);
                db_exec("INSERT OR REPLACE INTO authors(chat, msg, tg) VALUES(?,?,?)", a);
            }
            char q[160];
            q[0] = 0;
            append(q, "[\"", sizeof q); append_json(q, chat, sizeof q);
            append(q, "\",\"", sizeof q); append_json(q, msg, sizeof q);
            append(q, "\",\"", sizeof q); append_json(q, same(thread, "1") ? "" : thread, sizeof q);
            append(q, "\"]", sizeof q);
            db_exec("INSERT OR REPLACE INTO fetch(chat, msg, thread) VALUES(?,?,?)", q);
            n++;
        }
    }
    kv_set("sync", "");
    char l[64] = "bridge: ";
    number(l, n, sizeof l);
    append(l, " messages queued from the terminal", sizeof l);
    bot_log(l);
}

/* Each minute: a fresh allowance of fetches, and the posts to say again. */
static void bridge_minute(void)
{
    bridge_owner_sync();
    /* An answer that never came (the host lost it): given up after two
     * minutes, or the queue would wait for it forever. */
    if (fetch_busy && ++fetch_waited >= 2) {
        fetch_busy = 0;
        fetch_waited = 0;
        bot_log("bridge: a fetch got no answer in two minutes, going on");
    }
    if (fetch_done) {
        char rows[64], left[16] = "0", l[128] = "bridge: fetched ";
        db_query("SELECT COUNT(*) AS n FROM fetch", 0, rows, sizeof rows);
        json_get(rows, "n", left, sizeof left);
        number(l, fetch_done, sizeof l);
        append(l, " in the last minute (", sizeof l);
        number(l, fetch_gone, sizeof l);
        append(l, " gone), ", sizeof l);
        append(l, left, sizeof l);
        append(l, " to go", sizeof l);
        bot_log(l);
        if (fetch_gone && fetch_why[0]) {
            char w[120] = "bridge: Telegram says ";
            append(w, fetch_why, sizeof w);
            bot_log(w);
        }
        fetch_done = fetch_gone = 0;
    }
    fetch_budget = FETCH_PER_MINUTE;
    fetch_next();
    /* A picture whose answer never came is given up the same way. */
    if (icon_busy && ++icon_waited >= 2) icon_done(0);
    icon_next();
    bridge_resend();
    hers_again();
}

/* Keep the message numbers in [list] (spaces or commas) of [chat], topic
 * [thread], as wanted by Telegram account [tg]. How many. */
static int bridge_want(const char *chat, const char *thread, const char *tg, const char *list)
{
    int n = 0;
    for (const char *s = list ? list : ""; *s && n < 100;) {
        char msg[24];
        while (*s == ' ' || *s == ',' || *s == '\n' || *s == '\r') s++;
        s = digits(s, msg, sizeof msg);
        if (!msg[0]) { while (*s && *s != ' ' && *s != ',' && *s != '\n') s++; continue; }
        char q[200];
        q[0] = 0;
        append(q, "[\"", sizeof q); append_json(q, chat, sizeof q);
        append(q, "\",\"", sizeof q); append_json(q, msg, sizeof q);
        append(q, "\",\"", sizeof q); append_json(q, thread, sizeof q);
        append(q, "\",\"", sizeof q); append_json(q, tg, sizeof q); append(q, "\"]", sizeof q);
        db_exec("INSERT OR REPLACE INTO wanted(chat, msg, thread, tg) VALUES(?,?,?,?)", q);
        n++;
    }
    return n;
}

/* "/zsync <chat> [topic]" and the numbers on the lines after, in her
 * private chat on Telegram: as cmd:zsync, Telegram naming the sender. */
static int bridge_tg_sync(const char *reply, const char *tg, const char *text)
{
    const char *s = text + 6; /* past "/zsync" */
    while (*s == ' ') s++;
    char chat[32] = "-", thread[24] = "", x5[16], vault[32] = "";
    if (*s == '-') s++;
    s = digits(s, chat + 1, sizeof chat - 1);
    while (*s == ' ') s++;
    s = digits(s, thread, sizeof thread);
    if (!starts(chat, "-100") || !bridge_of("chat", chat, x5, sizeof x5) || bridge_gone(chat)) {
        tg_say_html(reply, "I do not bridge that group.", "");
        return 1;
    }
    if (kv_get("vault", vault, sizeof vault) <= 0 || !vault[0]) {
        tg_say_html(reply, "I cannot fetch messages yet: my owner has not given me a channel for it.", "");
        return 1;
    }
    if (!bridge_want(chat, thread, tg, s))
        tg_say_html(reply, "Send /zsync with the group, its topic if any, and then the message numbers.", "");
    else if (!offer_check(chat, tg, reply)) tg_say_html(reply, "I am busy, ask again later.", "");
    return 1;
}

/* "cmd:zsync": 1 when the command was this. */
static int bridge_sync(cmd_t *c)
{
    if (!same(c->word, "zsync")) return 0;
    char num[24] = "", thread[24] = "";
    const char *a = c->arg;
    int ok = 0;
    if (starts(a, "TG")) {
        const char *r = digits(a + 2, num, sizeof num);
        if (*r == 'H') {
            r = digits(r + 1, thread, sizeof thread);
            ok = num[0] && !*r;
        }
    }
    if (!ok) {
        result(c, 400, "Name the group as TG<group>H, or a topic as TG<group>H<topic>.");
        return 1;
    }
    char chat[32] = "-100", x5[16], vault[32] = "";
    append(chat, num, sizeof chat);
    if (!bridge_of("chat", chat, x5, sizeof x5) || bridge_gone(chat)) {
        result(c, 404, "I do not bridge that group.");
        return 1;
    }
    if (kv_get("vault", vault, sizeof vault) <= 0 || !vault[0]) {
        result(c, 503, "I cannot fetch messages yet: my owner has not given me a channel for it.");
        return 1;
    }
    char tg[32], tu[TG_USER_MAX], x1[16];
    if (!link_of("x1", c->from, tg, sizeof tg, tu, sizeof tu, x1, sizeof x1)) {
        result(c, 403, "Link your Telegram account with me first: send me /link.");
        return 1;
    }
    int n = bridge_want(chat, thread, tg, c->text);
    if (!n) {
        result(c, 400, "Name the messages by their numbers, separated by spaces.");
        return 1;
    }
    if (!offer_check(chat, tg, "")) {
        result(c, 429, "I am busy, ask again later.");
        return 1;
    }
    result(c, 200, "Thanks, I will fetch them from Telegram.");
    return 1;
}

/* On XPRS: "/join X5..." asks her into one of her bridged groups. She
 * invites the sender; the Chat offers them the invitation. 1 when the
 * message was this. */
static int bridge_command(msg_t *m, const char *cmd, const char *x1)
{
    if (!starts(cmd, "/join")) return 0;
    char sig[16] = "";
    field(m->row, "sig", sig, sizeof sig);
    if (!same(sig, "verified")) {
        /* Anybody can write a callsign; only its key proves it. */
        reply(m, "I could not check that this came from you, so I cannot let you in. Your app has to sign it.");
        return 1;
    }
    char x5[16] = "", chat[32];
    const char *a = j_ws(cmd + 5);
    unsigned k = 0;
    while (a[k] && a[k] != ' ' && k + 1 < sizeof x5) {
        char c = a[k];
        x5[k++] = (c >= 'a' && c <= 'z') ? (char)(c - 32) : c;
    }
    x5[k] = 0;
    if (!x5[0]) {
        reply(m, "Send /join with the group, for example /join X5ABCD.");
    } else if (!bridge_of("x5", x5, chat, sizeof chat) || bridge_gone(chat)) {
        reply(m, "I do not bridge that group, so I cannot let you in.");
    } else if (bridge_add(x5, x1)) {
        char t[200] = "Done, I invited you to ";
        append(t, x5, sizeof t);
        append(t, ". Accept the invitation in the Chat and write away: I carry it to Telegram.", sizeof t);
        reply(m, t);
    } else {
        reply(m, "Something went wrong on my side. Try again in a minute.");
    }
    return 1;
}
