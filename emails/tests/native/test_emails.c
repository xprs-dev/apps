/* The Emails wapp against a stand-in host: mail arrives, is opened without
 * asking, read, answered and passed on. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../hal/xprs_wasm_hal.h"

void module_init(void);
void module_handle_event(void);

/* ── the stand-in host ─────────────────────────────────────────────── */

static char g_out[4 * 1024 * 1024];     /* everything the wapp said */
static size_t g_out_n;
static char g_ev_topic[64], g_ev[256 * 1024];
static int g_ev_full;
static char g_msg_in[256 * 1024];
static int g_msg_full;
static char g_posted[256 * 1024];
static int g_post_answer = 2;
static int g_ui = 1;
static char g_asked[64 * 1024];         /* the hal_email requests, a line each */
/* What the core answers for a mail file and an attachment file. */
static const char *g_mail_state = "{\"state\":\"none\"}";
/* The state of one file alone, for mails that come after each other. */
static struct { char file[40], state[1024]; } g_one[8];
static int g_ones;
static const char *g_att_state = "{\"state\":\"none\"}";
static const char *g_unsent = "[]";

int32_t hal_ui_attached(void) { return g_ui; }
void hal_log(int32_t l, const char *m, uint32_t n) { printf("  log %d: %.*s\n", (int)l, (int)n, m); }
uint64_t hal_time_ms(void) { static uint64_t t = 1700000000000ULL; return t += 7; }
uint64_t hal_time_epoch(void) { return 1798000000ULL; }
int32_t hal_time_utc_offset(void) { return 0; }
void hal_msg_send(const char *p, uint32_t n)
{
    if (g_out_n + n + 2 < sizeof g_out) {
        memcpy(g_out + g_out_n, p, n);
        g_out_n += n;
        g_out[g_out_n++] = '\n';
        g_out[g_out_n] = 0;
    }
}
uint32_t hal_msg_available(void) { return g_msg_full; }
uint32_t hal_msg_recv(char *b, uint32_t cap)
{
    size_t n = strlen(g_msg_in);
    if (!g_msg_full || n > cap) return 0;
    memcpy(b, g_msg_in, n);
    g_msg_full = 0;
    return (uint32_t)n;
}
int32_t hal_event_subscribe(const char *t, uint32_t n) { (void)t; (void)n; return 0; }
int32_t hal_event_unsubscribe(const char *t, uint32_t n) { (void)t; (void)n; return 0; }
uint32_t hal_event_available(void) { return g_ev_full; }
uint32_t hal_event_recv(char *t, uint32_t tcap, char *d, uint32_t cap)
{
    size_t n = strlen(g_ev);
    if (!g_ev_full || n > cap) return 0;
    snprintf(t, tcap, "%s", g_ev_topic);
    memcpy(d, g_ev, n);
    g_ev_full = 0;
    return (uint32_t)n;
}
int32_t hal_xprs_post(const char *j, uint32_t n, char *id, uint32_t cap)
{
    snprintf(g_posted, sizeof g_posted, "%.*s", (int)n, j);
    if (g_post_answer > 0) snprintf(id, cap, "abc123");
    return g_post_answer;
}
static const char *g_sending = "{\"writing\":[],\"waiting\":[],\"near\":false,\"sent\":[]}";
int32_t hal_email(const char *req, uint32_t n, char *out, uint32_t cap)
{
    static char r[8192];
    snprintf(r, sizeof r, "%.*s", (int)n, req);
    const char *a = "";
    if (strstr(r, "\"op\":\"state\"")) a = "{\"address\":\"x1me@xprs.chat\",\"enabled\":true,\"may_send\":true}";
    else if (strstr(r, "\"op\":\"mail\"")) {
        a = g_mail_state;
        for (int i = 0; i < g_ones; i++) if (strstr(r, g_one[i].file)) a = g_one[i].state;
    }
    else if (strstr(r, "\"op\":\"attachment_state\"")) a = g_att_state;
    else if (strstr(r, "\"op\":\"unsent\"")) { a = g_unsent; g_unsent = "[]"; }
    else if (strstr(r, "\"op\":\"sending\"")) a = g_sending;
    else {
        strncat(g_asked, r, sizeof g_asked - strlen(g_asked) - 2);
        strcat(g_asked, "\n");
        return 0;
    }
    size_t k = strlen(a);
    if (k > cap) return -(int32_t)k;
    memcpy(out, a, k);
    return (int32_t)k;
}

static char g_kv[32768];
uint32_t hal_kv_size(const char *k, uint32_t n) { (void)k; (void)n; return (uint32_t)strlen(g_kv); }
uint32_t hal_kv_get(const char *k, uint32_t n, char *v, uint32_t cap)
{
    (void)k; (void)n;
    uint32_t l = (uint32_t)strlen(g_kv);
    if (l > cap) l = cap;
    memcpy(v, g_kv, l);
    return l;
}
int32_t hal_kv_set(const char *k, uint32_t n, const char *v, uint32_t l)
{
    (void)k; (void)n;
    snprintf(g_kv, sizeof g_kv, "%.*s", (int)l, v);
    return 0;
}
int32_t hal_kv_delete(const char *k, uint32_t n) { (void)k; (void)n; g_kv[0] = 0; return 0; }

/* ── the test ──────────────────────────────────────────────────────── */

static int g_bad, g_n;
static void ok_(int yes, const char *what, int line)
{
    g_n++;
    if (!yes) { g_bad++; printf("FAILED line %d: %s\n", line, what); }
}
#define ok(x) ok_(!!(x), #x, __LINE__)
static int said(const char *s) { return strstr(g_out, s) != 0; }
static int asked(const char *s) { return strstr(g_asked, s) != 0; }
static int posted(const char *s) { return strstr(g_posted, s) != 0; }
static void clear(void) { g_out_n = 0; g_out[0] = 0; g_asked[0] = 0; g_posted[0] = 0; }

static void event(const char *topic, const char *data)
{
    snprintf(g_ev_topic, sizeof g_ev_topic, "%s", topic);
    snprintf(g_ev, sizeof g_ev, "%s", data);
    g_ev_full = 1;
    module_handle_event();
}
static void cmd(const char *name, const char *fields)
{
    snprintf(g_msg_in, sizeof g_msg_in, "{\"command\":\"%s\",\"fields\":{%s}}", name, fields);
    g_msg_full = 1;
    module_handle_event();
}
static void arrives(const char *id, const char *words, const char *file, long size)
{
    static char b[4096];
    snprintf(b, sizeof b,
        "{\"network\":\"email\",\"id\":\"%s\",\"call\":\"ann@example.org\",\"content\":\"%s\","
        "\"file\":\"%s\",\"size\":%ld,\"gateway\":\"X3GW\",\"ts\":1797990000}", id, words, file, size);
    event("xprs.message", b);
}
static const char READY[] =
    "{\"state\":\"ready\",\"mail\":{\"subject\":\"Lunch at nine?\",\"from\":\"ann@example.org\","
    "\"from_name\":\"Ann Example\",\"reply_to\":\"office@example.org\",\"message_id\":\"<M1@Example.org>\","
    "\"to\":[\"x1me@xprs.chat\",\"bob@example.net\"],\"text\":\"Shall we meet?\\n> older\\nAnn\","
    "\"attachments\":[{\"name\":\"map.jpg\",\"size\":5000,\"file\":\"file:P.bin\",\"sha256\":\"aa\",\"type\":\"image/jpeg\"},"
    "{\"name\":\"plan.pdf\",\"size\":9000,\"file\":\"file:D.bin\",\"sha256\":\"bb\",\"type\":\"application/pdf\"}]}}";

/* A line of a terminal of [cols] columns, as the host sends it. */
static void term(const char *what, const char *cli, const char *args, const char *more)
{
    clear();
    snprintf(g_msg_in, sizeof g_msg_in, "{\"command\":\"%s\",\"cli\":\"%s\",\"args\":\"%s\",\"cols\":\"46\","
             "\"rows\":\"30\",\"colors\":\"0\"%s}", what, cli, args, more);
    g_msg_full = 1;
    module_handle_event();
}
static void letter_from(const char *id, const char *who, const char *name, const char *title, long long ts)
{
    static char b[4096];
    char *file = g_one[g_ones].file, *st = g_one[g_ones].state;
    g_ones++;
    snprintf(file, 40, "file:%s.eml", id);
    snprintf(st, 1024, "{\"state\":\"ready\",\"mail\":{\"subject\":\"%s\",\"from\":\"%s\",\"from_name\":\"%s\","
             "\"to\":[\"x1me@xprs.chat\"],\"text\":\"The words of %s\",\"attachments\":[]}}", title, who, name, id);
    snprintf(b, sizeof b, "{\"network\":\"email\",\"id\":\"%s\",\"call\":\"%s\",\"content\":\"%s\","
             "\"file\":\"%s\",\"size\":400,\"gateway\":\"X3GW\",\"ts\":%lld}", id, who, title, file, ts);
    event("xprs.message", b);
    event("core.email", "{}");
}
/* Where [s] stands in what was said, or -1. */
static long where(const char *s) { const char *p = strstr(g_out, s); return p ? (long)(p - g_out) : -1; }

int main(void)
{
    module_init();
    /* Somebody is looking: the e-mail server is asked what is new. */
    ok(asked("\"op\":\"check\""));

    /* A mail arrives: it is opened with nobody asking, and filed whole. */
    clear();
    g_mail_state = "{\"state\":\"fetching\"}";
    arrives("m1", "[sealed message \xE2\x80\x94 waiting for a key]", "file:A.eml", 9000);
    ok(asked("\"op\":\"open\",\"auto\":true,\"file\":\"file:A.eml\""));
    ok(!said("[sealed"));
    ok(said("New e-mail from ann@example.org"));
    ok(said("Downloading, 9 KB"));
    clear();
    g_mail_state = READY;
    event("core.email", "{}");
    ok(said("\"title\":\"Ann Example\""));
    ok(said("Lunch at nine?"));
    ok(said("Shall we meet?"));

    /* A large one waits to be asked for. */
    clear();
    g_mail_state = "{\"state\":\"none\"}";
    arrives("big", "Video", "file:B.eml", 3000000);
    ok(!asked("file:B.eml"));
    ok(said("Not downloaded, 2.8 MB"));
    cmd("mails_tap", "\"mails_id\":\"big\"");
    ok(!asked("file:B.eml"));
    ok(said("\"label\":\"Download, 2.8 MB\""));
    clear();
    g_mail_state = "{\"state\":\"fetching\"}";
    cmd("m_download", "");
    ok(asked("\"op\":\"open\",\"file\":\"file:B.eml\""));
    ok(said("Downloading the message"));
    clear();
    g_mail_state = "{\"state\":\"failed\"}";
    event("core.email", "{}");
    ok(said("Try again, 2.8 MB"));
    cmd("back", "");

    /* Reading: who, to whom, the picture asked for on its own, the file not. */
    clear();
    g_mail_state = READY;
    cmd("mails_tap", "\"mails_id\":\"m1\"");
    ok(said("\"name\":\"Mail\",\"title\":\"Inbox\""));
    ok(said("\"field\":\"letter\""));
    ok(said("\"name\":\"Ann Example\""));
    ok(said("\"address\":\"ann@example.org\""));
    ok(said("to x1me@xprs.chat, bob@example.net"));
    ok(asked("\"file\":\"file:P.bin\"") && asked("\"view\":false"));
    ok(!asked("file:D.bin"));
    clear();
    g_att_state = "{\"state\":\"ready\",\"path\":\"/tmp/map.jpg\"}";
    event("core.email", "{}");
    ok(said("\"picture\":\"/tmp/map.jpg\""));
    cmd("m_att", "\"letter_id\":\"1\"");
    ok(asked("file:D.bin") && asked("\"view\":true"));

    /* An answer: to where answers are wanted, the mail below it, its name. */
    clear();
    cmd("m_reply", "");
    ok(said("\"field\":\"c_to\",\"value\":\"office@example.org\""));
    ok(said("\"value\":\"Re: Lunch at nine?\""));
    ok(said("\"field\":\"c_quote__hidden\",\"value\":false"));
    cmd("c_send", "\"c_to\":\"office@example.org\",\"c_subject\":\"Re: Lunch at nine?\",\"c_body\":\"Yes\",\"c_quote\":true");
    ok(posted("\"r\":\"<M1@Example.org>\""));
    ok(posted("Yes\\n\\nOn "));
    ok(posted("Ann Example wrote:\\n> Shall we meet?\\n>> older\\n> Ann\\n"));
    ok(said("Sending. The message is in the Outbox"));

    /* Without the original, still the same conversation. */
    cmd("mails_tap", "\"mails_id\":\"m1\"");
    cmd("m_reply", "");
    clear();
    cmd("c_send", "\"c_to\":\"office@example.org\",\"c_subject\":\"Re: x\",\"c_body\":\"Yes\",\"c_quote\":false");
    ok(posted("<M1@Example.org>") && !posted("wrote:"));

    /* Left unfinished, it is still an answer when it is opened again. */
    cmd("mails_tap", "\"mails_id\":\"m1\"");
    cmd("m_reply", "");
    cmd("back", "\"c_to\":\"office@example.org\",\"c_subject\":\"Re: x\",\"c_body\":\"Later\"");
    cmd("back", "");
    clear();
    cmd("go_folder", "\"menu_id\":\"drafts\"");
    char *at = strstr(g_out, "\"id\":\"o");
    ok(at != 0);
    if (at) {
        char id[32] = "", f[64];
        sscanf(at, "\"id\":\"%31[^\"]", id);
        snprintf(f, sizeof f, "\"mails_id\":\"%s\"", id);
        cmd("mails_tap", f);
        ok(said("\"title\":\"Reply\""));
        cmd("c_send", "\"c_to\":\"office@example.org\",\"c_subject\":\"Re: x\",\"c_body\":\"Later\",\"c_quote\":true");
        ok(posted("<M1@Example.org>") && posted("> Shall we meet?"));
    }

    /* Passed on: whole, to somebody else, a conversation of its own. */
    cmd("go_folder", "\"menu_id\":\"inbox\"");
    cmd("mails_tap", "\"mails_id\":\"m1\"");
    clear();
    cmd("m_forward", "");
    ok(said("\"value\":\"Fwd: Lunch at nine?\""));
    ok(said("attachments are not forwarded"));
    cmd("c_send", "\"c_to\":\"bob@example.org\",\"c_subject\":\"Fwd: Lunch at nine?\",\"c_body\":\"\"");
    ok(posted("Forwarded message") && posted("From: Ann Example <ann@example.org>"));
    ok(posted("Shall we meet?\\n> older") && !posted("\"r\":"));

    /* A new one after it answers nobody. */
    clear();
    cmd("compose", "");
    ok(said("\"field\":\"c_quote__hidden\",\"value\":true"));
    cmd("c_send", "\"c_to\":\"bob@example.org\",\"c_subject\":\"Hi\",\"c_body\":\"Hello\"");
    ok(posted("Hello\"") && !posted("\"r\":") && !posted("wrote:"));

    /* On its way: in the Outbox, saying where it stands; opened, it is
     * read, not written on. */
    g_sending = "{\"writing\":[\"abc123\"],\"waiting\":[],\"near\":false,\"sent\":[]}";
    event("core.email", "{}");
    clear();
    cmd("go_folder", "\"menu_id\":\"outbox\"");
    ok(said("\"detail\":\"Sending\""));
    g_sending = "{\"writing\":[],\"waiting\":[\"abc123\"],\"near\":false,\"sent\":[]}";
    clear();
    event("core.email", "{}");
    ok(said("Waiting: the e-mail server is not in reach"));
    g_sending = "{\"writing\":[],\"waiting\":[\"abc123\"],\"near\":true,\"sent\":[]}";
    clear();
    event("core.email", "{}");
    ok(said("Sending: waiting for the e-mail server to collect it"));
    clear();
    cmd("mails_tap", "\"mails_id\":\"abc123\"");
    ok(said("\"busy\":\"Sending: waiting for the e-mail server to collect it\""));
    ok(!said("\"field\":\"c_to\""));
    cmd("back", "");
    /* The server says it is out: it moves to Sent and the writer is told. */
    g_sending = "{\"writing\":[],\"waiting\":[],\"near\":true,\"sent\":[{\"id\":\"abc123\",\"ms\":5}]}";
    clear();
    event("core.email", "{}");
    ok(said("Message sent to bob@example.org."));
    g_sending = "{\"writing\":[],\"waiting\":[],\"near\":true,\"sent\":[]}";
    clear();
    cmd("go_folder", "\"menu_id\":\"outbox\"");
    ok(!said("\"id\":\"abc123\""));
    clear();
    cmd("go_folder", "\"menu_id\":\"sent\"");
    ok(said("\"id\":\"abc123\"") && said("To: bob@example.org"));

    /* The core could not send it: the Outbox says why, for as long as it
     * is there. */
    g_unsent = "[{\"id\":\"abc123\",\"why\":\"there is no room\"}]";
    event("core.email", "{}");
    clear();
    cmd("go_folder", "\"menu_id\":\"outbox\"");
    ok(said("Not sent: there is no room"));

    /* A letter written elsewhere (a terminal, another device) comes in as our
     * own: it stands in Sent, and nobody is told of new mail. */
    g_mail_state = "{\"state\":\"fetching\"}";
    cmd("go_folder", "\"menu_id\":\"sent\"");
    clear();
    event("xprs.message", "{\"network\":\"email\",\"id\":\"own1\",\"call\":\"cat@example.org\","
          "\"content\":\"From the terminal\",\"file\":\"file:O.eml\",\"size\":300,"
          "\"gateway\":\"X3GW\",\"own\":true,\"history\":true,\"ts\":1797990100}");
    ok(said("\"id\":\"own1\"") && said("To: cat@example.org") && said("From the terminal"));
    ok(!said("\"type\":\"notify\""));
    clear();
    cmd("go_folder", "\"menu_id\":\"inbox\"");
    ok(!said("\"id\":\"own1\""));
    /* Its text came: it is still a letter to them, in Sent. */
    g_mail_state = "{\"state\":\"ready\",\"mail\":{\"subject\":\"From the terminal\",\"from\":\"x1me@xprs.chat\","
                   "\"to\":[\"cat@example.org\"],\"text\":\"Whole.\",\"attachments\":[]}}";
    event("core.email", "{}");
    clear();
    cmd("go_folder", "\"menu_id\":\"sent\"");
    ok(said("\"id\":\"own1\"") && said("To: cat@example.org"));

    /* Without a screen mail is opened all the same, and nothing is drawn. */
    g_ui = 0;
    clear();
    g_mail_state = READY;
    arrives("m2", "Later", "file:C.eml", 400);
    ok(asked("file:C.eml"));
    ok(!said("ui.people.set") && !said("letter"));

    /* In a terminal: the inbox is the folder itself, a mail one line, the newest last. */
    g_ui = 2;
    letter_from("t1", "tom@example.org", "Tom Berg", "Meeting on Friday", 1797996000);
    letter_from("t2", "dhl@example.org", "DHL", "Your parcel is here, and this title is far too long for a line", 1797998000);
    term("cli.open", "mailboxes", "", "");
    ok(where("sent/") >= 0 && where("spam/") > where("sent/") && where("Meeting") > where("spam/") && where("Your parcel") > where("Meeting"));
    ok(!said("inbox/"));
    ok(said("*  1  Your parce") && said("*  2  Meeting on ") && said("tom@exampl"));
    for (const char *p = g_out; (p = strstr(p, "\"text\":\"")) != 0;) {
        p += 8;
        int w = 0;
        for (; *p && *p != '"'; p++) if (((unsigned char)*p & 0xC0) != 0x80) w++;
        ok(w <= 46);
    }
    /* A mail is a folder: by its number, by words of its title, and nothing else is. */
    term("cli.ls", "mailboxes", "2", ""); ok(said("cli.ls") && !said("\"none\":true"));
    term("cli.ls", "mailboxes", "parcel", ""); ok(!said("\"none\":true"));
    term("cli.ls", "mailboxes", "99", ""); ok(said("\"none\":true"));
    term("cli.ls", "mailboxes", "nowhere", ""); ok(said("\"none\":true"));
    term("cli.open", "mailboxes", "2", "");
    ok(said("The words of t1") && said("From Tom Berg <tom@example.org>") && said("cli.at") && said("Type reply"));
    /* One that comes now does not change what the numbers mean. */
    letter_from("t3", "eve@example.org", "Eve", "Newest of all", 1797999000);
    term("cli.run", "reply", "", ""); ok(said("tom@example.org") && said("Re: Meeting on Friday"));
    term("cli.run", "next", "", ""); ok(said("\"cli.cd\"") && said("\"path\":\"3\""));
    term("cli.run", "previous", "", ""); ok(said("\"path\":\"1\""));
    term("cli.run", "read", "2", ""); ok(said("\"path\":\"2\""));
    term("cli.open", "mailboxes", "", ""); ok(said("*  1  Newest of all") && said("   3  Meeting"));
    term("cli.open", "mailboxes", "", ",\"most\":\"1\""); ok(said("older messages") && !said("Meeting"));
    /* Out of the inbox from inside the mail: back to the list. */
    term("cli.open", "mailboxes", "1", "");
    term("cli.run", "spam", "", ""); ok(said("Moved to Spam") && said("\"cli.cd\"") && said("\"path\":\"\""));
    term("cli.open", "mailboxes", "spam", ""); ok(said("Newest of all") && !said("Meeting"));
    term("cli.open", "mailboxes", "spam/1", ""); ok(said("The words of t3"));
    term("cli.run", "move", "inbox", ""); ok(said("Moved to Inbox") && said("\"path\":\"spam\""));
    term("cli.open", "mailboxes", "", "");
    term("cli.run", "delete", "2", ""); ok(said("Moved to Trash") && !said("cli.cd"));
    term("cli.run", "find", "meeting", ""); ok(said("   2  Meeting"));
    term("cli.ls", "mailboxes", "2", ""); ok(!said("\"none\":true"));
    term("cli.open", "mailboxes", "2", ""); ok(said("The words of t1"));
    term("cli.run", "delete", "", "");
    term("cli.run", "delete", "", ""); ok(said("Which message?"));

    printf("%d checks, %d failed\n", g_n, g_bad);
    return g_bad ? 1 : 0;
}
