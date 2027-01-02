/* The radios half against the core as it sees it: the list, the page, what
 * the buttons send, and going back. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "../../devices.h"

static char g_said[65536];
static char g_state[20480];
static char g_set[512], g_sets[1024];   /* the last thing set, and all since it was emptied */
static const char *g_why = "";
static char g_inbox[1024];
static char g_topic[64];
static int  g_scans, g_attached = 1;
static char g_subs[256];

int32_t hal_msg_send(const char *d, uint32_t n) { strncat(g_said, d, n); strcat(g_said, "\n"); return 0; }
uint32_t hal_msg_recv(char *b, uint32_t cap)
{
    uint32_t n = (uint32_t)strlen(g_inbox);
    if (n > cap) n = cap;
    memcpy(b, g_inbox, n);
    g_inbox[0] = 0;
    return n;
}
uint32_t hal_event_available(void) { return g_topic[0] != 0; }
uint32_t hal_event_recv(char *t, uint32_t tc, char *d, uint32_t dc)
{
    (void)dc;
    snprintf(t, tc, "%s", g_topic);
    g_topic[0] = 0;
    d[0] = 0;
    return 0;
}
void hal_event_subscribe(const char *t, uint32_t n) { strncat(g_subs, t, n); strcat(g_subs, " "); }
void hal_event_unsubscribe(const char *t, uint32_t n) { (void)t; (void)n; }
uint32_t hal_kv_get(const char *k, uint32_t kl, char *v, uint32_t vc) { (void)k; (void)kl; (void)v; (void)vc; return 0; }
int32_t hal_kv_set(const char *k, uint32_t kl, const char *v, uint32_t vl) { (void)k; (void)kl; (void)v; (void)vl; return 0; }
int32_t hal_ui_attached(void) { return g_attached; }
uint64_t hal_time_ms(void) { return 99999999; }
uint64_t hal_time_epoch(void) { return 200300; }
int32_t hal_time_utc_offset(void) { return 60; }
int32_t hal_radio_scan(void) { g_scans++; return 1; }
int32_t hal_radio_state(char *o, uint32_t cap)
{
    int32_t n = (int32_t)strlen(g_state);
    if ((uint32_t)n > cap) return -n;
    memcpy(o, g_state, n);
    return n;
}
static char g_posted[900];
int32_t hal_xprs_post(const char *j, uint32_t n, char *o, uint32_t c) { snprintf(g_posted + strlen(g_posted), sizeof g_posted - strlen(g_posted), "%.*s\n", (int)n, j); snprintf(o, c, "abc123"); return 1; }
int32_t hal_radio_set(const char *j, uint32_t n, char *w, uint32_t wc)
{
    /* That somebody looks is said each time the page opens, and sets nothing. */
    if (strstr(j, "\"live\"")) { w[0] = 0; return 0; }
    snprintf(g_set, sizeof g_set, "%.*s", (int)n, j);
    strncat(g_sets, g_set, sizeof g_sets - strlen(g_sets) - 1);
    snprintf(w, wc, "%s", g_why);
    return (int32_t)strlen(g_why);
}

static int bad, checks;
static void ok(int c, const char *what) { checks++; if (!c) { bad++; printf("FAILED %s\n%s\n", what, g_said); } }
static void cmd(const char *json) { g_said[0] = 0; snprintf(g_inbox, sizeof g_inbox, "%s", json); module_handle_event(); }
static void event(const char *t) { g_said[0] = 0; snprintf(g_topic, sizeof g_topic, "%s", t); module_tick(); }
#define HAS(s) (strstr(g_said, s) != 0)

static const char *RADIO =
    "{\"supported\":true,\"radios\":[{\"call\":\"X4HACK\",\"name\":\"HackRF One\",\"nick\":\"\",\"model\":\"HackRF One\","
    "\"plugged\":true,\"on\":%s,\"listening\":%s,\"error\":\"%s\",\"freq\":\"144.800\",\"gain\":60,\"silent\":\"set to receive only\",\"use\":\"%s\",\"allowed\":[\"CT3AAA\",\"X1QZ3N\"],\"pagers\":[{\"number\":\"1234567\",\"whose\":\"X1QZ3N\"}],\"operator\":\"%s\",\"simulated\":false,\"sends\":%s,\"template\":\"%s\",\"share\":\"%s\",\"why\":\"%s\",%s\"antenna\":true,\"sent\":1,"
    "\"offset\":120,\"frames\":%d,\"said\":1,\"reported\":2,\"xprs\":0,"
    "\"protocols\":[{\"id\":\"aprs\",\"name\":\"APRS\",\"about\":\"Radio amateurs\",\"on\":true,\"freqs\":\"144.800\",\"usual\":\"144.800\",\"heard\":2,\"last\":1798624831},"
    "{\"id\":\"pagers\",\"name\":\"Pagers\",\"about\":\"Messages to pagers\",\"on\":false,\"freqs\":\"\",\"usual\":\"439.9875\",\"heard\":0,\"last\":0}],"
    "\"switches\":[{\"id\":\"messages\",\"protocol\":\"APRS\",\"name\":\"Into the chat\",\"about\":\"a\",\"on\":true},"
    "{\"id\":\"positions\",\"protocol\":\"APRS\",\"name\":\"To the map\",\"about\":\"b\",\"on\":false}],"
    "\"tuned\":[{\"freq\":\"144.800\",\"name\":\"APRS in Europe\",\"first\":true,\"speaks\":true,\"place\":1,\"alone\":true,\"turns\":%s,\"now\":true,\"busy\":true,\"hourly\":12,\"share\":90,\"level\":-20,\"floor\":-41,\"frames\":3,\"nearly\":0,"
    "\"protocols\":[{\"id\":\"xprs\",\"name\":\"XPRS\",\"about\":\"This network\",\"carrier\":\"AX.25, 1200 baud\",\"on\":true},"
    "{\"id\":\"aprs\",\"name\":\"APRS\",\"about\":\"Radio amateurs\",\"carrier\":\"AX.25, 1200 baud\",\"on\":true}]}%s],"
    "\"traffic\":[{\"n\":8,\"at\":1798624900,\"dir\":\"out\",\"from\":\"CT7ME-5\",\"kind\":\"APRS\",\"carrier\":\"AX.25, 1200 baud\",\"words\":\"yes\",\"raw\":\"r8\"},"
    "{\"n\":7,\"at\":1798624831,\"dir\":\"in\",\"freq\":\"144.800\",\"from\":\"CT1ABC-9\",\"kind\":\"APRS\",\"carrier\":\"AX.25, 1200 baud\",\"took\":\"said\",\"words\":\"@CT2XYZ on \\\"my\\\" way\","
    "\"through\":\"CT1DIG\",\"level\":-21,\"raw\":\"CT1ABC-9>APRS,CT1DIG*::CT2XYZ   :on my way{3\"}]}],"
    "\"templates\":[{\"id\":\"amateurs\",\"name\":\"Messages of radio amateurs\",\"about\":\"Short messages\",\"icon\":\"chat\",\"freqs\":\"144.800\"},"
    "{\"id\":\"weather\",\"name\":\"Weather pictures\",\"about\":\"Clouds\",\"icon\":\"image\",\"freqs\":\"137.900\"}],"
    "\"places\":[{\"freq\":\"144.800\",\"name\":\"APRS in Europe\"},{\"freq\":\"144.390\",\"name\":\"APRS in North America\"},{\"freq\":\"439.9875\",\"name\":\"DAPNET\"}]}";
static const char *SECOND =
    ",{\"freq\":\"437.550\",\"name\":\"\",\"first\":false,\"speaks\":true,\"place\":2,\"ahead\":false,\"turns\":true,\"now\":false,\"busy\":false,\"hourly\":0,\"share\":10,\"level\":-120,\"floor\":-120,\"frames\":1,\"nearly\":0,\"sky\":true,\"shift\":\"+6.2\",\"passing\":true,\"passes\":3,\"lasts\":9,\"last\":2000,\"next\":9000,"
    "\"protocols\":[{\"id\":\"xprs\",\"name\":\"XPRS\",\"about\":\"This network\",\"carrier\":\"AX.25, 1200 baud\",\"on\":false},"
    "{\"id\":\"aprs\",\"name\":\"APRS\",\"about\":\"Radio amateurs\",\"carrier\":\"AX.25, 1200 baud\",\"on\":false},"
    "{\"id\":\"pagers\",\"name\":\"Pagers\",\"about\":\"p\",\"carrier\":\"POCSAG\",\"on\":true}]}";
static const char *g_use = "nobody", *g_oper = "";
static int g_two;
static const char *g_template = "own", *g_sends = "true", *g_share = "auto", *g_reason = "", *g_past = "";
/* 3 January 1970 is today here (hal_time_epoch), an hour east of UTC. */
static const char *PAST =
    "\"history\":{\"kind\":\"\",\"dir\":\"\",\"before\":%d,\"read\":%s,\"more\":%s,\"kept\":30,\"lines\":["
    "{\"n\":70,\"at\":200000,\"dir\":\"in\",\"from\":\"Pager 1234\",\"kind\":\"Pagers\",\"took\":\"read\",\"words\":\"call the office\",\"raw\":\"p\"},"
    "{\"n\":69,\"at\":100000,\"dir\":\"out\",\"from\":\"CT7ME-5\",\"kind\":\"APRS\",\"words\":\"yes\",\"raw\":\"q\"},"
    "{\"n\":42,\"at\":1000,\"dir\":\"in\",\"from\":\"CT1ABC-9\",\"kind\":\"APRS\",\"took\":\"said\",\"words\":\"good day\",\"raw\":\"CT1ABC-9>APRS:good day\"}]},";
static void radio(int on, const char *err, int frames)
{
    snprintf(g_state, sizeof g_state, RADIO, on ? "true" : "false", on && !err[0] ? "true" : "false", err,
             g_use, g_oper, g_sends, g_template, g_share, g_reason, g_past, frames, g_two ? "true" : "false", g_two ? SECOND : "");
}

int main(void)
{
    radio(0, "", 0);
    module_init();
    ok(strstr(g_subs, "core.radio") != 0, "listens to the radio while somebody looks");
    ok(HAS("Radios on this device") && HAS("X4HACK · Not listening"), "the list names it and what it does");

    cmd("{\"command\":\"refresh\"}");
    ok(g_scans == 1, "Look again looks for radios");

    cmd("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"X4HACK\"}}");
    ok(HAS("\"ui.screen.open\",\"name\":\"Radio\",\"title\":\"HackRF One · X4HACK\""), "a tap opens its page");
    ok(HAS("\"rd_start__hidden\",\"value\":false") && HAS("\"rd_stop__hidden\",\"value\":true"), "Start is offered");

    cmd("{\"command\":\"rd_start\"}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"on\":true}"), "Start switches it on");

    radio(1, "", 1);
    event("core.radio");
    ok(HAS("Listening on 144.800 MHz"), "the page says so");
    ok(HAS("\"value\":\"21\",\"unit\":\"dB\""), "the signal above the noise");
    ok(HAS("\"label\":\"Sent\",\"value\":\"1\"") && HAS("set to receive only"), "what it sent, and why no more");
    ok(HAS("CT1ABC-9") && HAS("\"subtitle\":\"@CT2XYZ on \\\"my\\\" way\"") && HAS("[\"APRS\",\"Regional chat\",\"through CT1DIG\""), "what came in and where it went");
    ok(HAS("\"title\":\"CT7ME-5 · ") && HAS("\"Sent\",\"APRS\"]"), "what went out, told apart");
    event("core.radio");
    ok(!HAS("rd_traffic"), "the traffic is not drawn again for a level");

    cmd("{\"command\":\"rd_traffic_tap\",\"fields\":{\"rd_traffic_id\":\"7\"}}");
    ok(HAS("\"name\":\"RadioPacket\"") && HAS("CT1ABC-9>APRS,CT1DIG*::CT2XYZ   :on my way{3"), "a packet as it was on the air");
    ok(HAS("144.800 MHz") && HAS("11:00:31") && HAS("AX.25, 1200 baud") && HAS("20 dB above the noise") && HAS("Repeated by"), "and what is known of it");
    cmd("{\"command\":\"screen_closed\"}");
    ok(HAS("\"name\":\"Radio\",\"title\":\"HackRF One"), "back to the page of the radio");
    /* The history: asked of the core, drawn when it is there. */
    static char past[2048];
    g_sets[0] = 0;
    cmd("{\"command\":\"rd_open_all\"}");
    ok(strstr(g_sets, "\"history\":{\"kind\":\"\",\"dir\":\"\",\"before\":0,\"most\":25}") != 0, "the past is asked for");
    ok(HAS("\"name\":\"RadioTraffic\",\"title\":\"History\"") && !HAS("\"field\":\"rd_all\""), "nothing is drawn before it is there");
    ok(HAS("{\"id\":\"\",\"label\":\"All\",\"on\":true}") && HAS("{\"id\":\"Pagers\",\"label\":\"Pagers\",\"on\":false}") && HAS("{\"id\":\"out\",\"label\":\"Sent\",\"on\":false}"), "the kinds and the directions to choose from");
    snprintf(past, sizeof past, PAST, 0, "true", "true");
    g_past = past;
    radio(1, "", 1);
    event("core.radio");
    ok(HAS("{\"title\":\"Today\",\"items\":[{\"id\":\"70\"") && HAS("{\"title\":\"Yesterday\",\"items\":[{\"id\":\"69\"") && HAS("{\"title\":\"1 January\",\"items\":[{\"id\":\"42\""), "by day");
    ok(HAS("\"subtitle\":\"call the office\",\"tags\":[\"Pagers\",\"private, for another pager\"]"), "a call to the pager of somebody else, with its words");
    ok(HAS("\"id\":\"older 42\",\"title\":\"Show older\"") && !HAS("Back to the newest"), "and there is more");
    event("core.radio");
    ok(!HAS("rd_all"), "not drawn again for a level");
    cmd("{\"command\":\"rd_all_tap\",\"fields\":{\"rd_all_id\":\"42\"}}");
    ok(HAS("CT1ABC-9>APRS:good day") && HAS("1 January, 01:16:40"), "one of them whole");
    cmd("{\"command\":\"screen_closed\"}");
    ok(HAS("\"name\":\"RadioTraffic\"") && HAS("older 42"), "a packet opened there goes back there");
    cmd("{\"command\":\"rd_all_tap\",\"fields\":{\"rd_all_id\":\"older 42\"}}");
    ok(strstr(g_set, "\"before\":0,\"most\":50}") != 0, "the list grows by older ones");
    for (int k = 0; k < 5; k++) cmd("{\"command\":\"rd_all_tap\",\"fields\":{\"rd_all_id\":\"older 42\"}}");
    ok(strstr(g_set, "\"before\":42,\"most\":25}") != 0, "a very long one begins anew");
    snprintf(past, sizeof past, PAST, 42, "true", "false");
    radio(1, "", 1);
    event("core.radio");
    ok(HAS("\"id\":\"newest\"") && HAS("This is all") && HAS("for 30 days"), "the end, and the way back");
    cmd("{\"command\":\"rd_all_tap\",\"fields\":{\"rd_all_id\":\"newest\"}}");
    ok(strstr(g_set, "\"before\":0,\"most\":25}") != 0, "back to the newest");
    cmd("{\"command\":\"rd_kinds_tap\",\"fields\":{\"rd_kinds_id\":\"Pagers\"}}");
    cmd("{\"command\":\"rd_dirs_tap\",\"fields\":{\"rd_dirs_id\":\"in\"}}");
    ok(strstr(g_set, "{\"kind\":\"Pagers\",\"dir\":\"in\",\"before\":0,\"most\":25}") != 0, "one kind, one direction");
    ok(HAS("{\"id\":\"Pagers\",\"label\":\"Pagers\",\"on\":true}") && HAS("{\"id\":\"in\",\"label\":\"Received\",\"on\":true}"), "and the page says which");
    cmd("{\"command\":\"screen_closed\"}");
    ok(strstr(g_set, "\"history\":false") != 0 && HAS("\"name\":\"Radio\""), "nobody looks any more");
    g_past = "";
    radio(1, "", 1);

    /* A weather satellite: the picture as it grows, and what is kept of a pass. */
    g_past = "\"picture\":{\"satellite\":\"METEOR-M2 4\",\"seconds\":250,\"quality\":11,\"lines\":400,\"preview\":\"/9j/AAAA\"},";
    radio(1, "", 1);
    event("core.radio");
    ok(HAS("\"Receiving a picture\",\"value\":\"METEOR-M2 4, for 4 minutes\"") && HAS("400 lines, signal 11 dB"), "who passes, and how far it is");
    ok(HAS("\"rd_live\",\"value\":\"data:image/jpeg;base64,/9j/AAAA\"}"), "and its picture");
    event("core.radio");
    ok(!HAS("rd_live"), "the same picture is not drawn twice");
    g_past = "\"history\":{\"kind\":\"\",\"dir\":\"\",\"before\":0,\"read\":true,\"more\":false,\"kept\":30,\"lines\":["
        "{\"n\":80,\"at\":200000,\"dir\":\"in\",\"from\":\"METEOR-M2 4\",\"kind\":\"Weather pictures\",\"took\":\"picture\",\"words\":\"9 minutes, 2400 lines\",\"quality\":11,\"raw\":\"\","
        "\"pictures\":[{\"kind\":\"colour\",\"token\":\"file:AAA.jpg\"},{\"kind\":\"heat\",\"token\":\"file:BBB.jpg\"}]}]},";
    radio(1, "", 1);
    event("core.radio");
    ok(HAS("\"rd_live\",\"value\":\"\"}"), "it has set: nothing grows any more");
    cmd("{\"command\":\"rd_open_all\"}");
    ok(HAS("9 minutes, 2400 lines") && HAS("\"icon\":\"image\""), "a pass in the history");
    cmd("{\"command\":\"rd_all_tap\",\"fields\":{\"rd_all_id\":\"80\"}}");
    ok(HAS("\"rd_pictures\",\"value\":{\"layout\":\"grid\",\"items\":[{\"token\":\"file:AAA.jpg\"},{\"token\":\"file:BBB.jpg\"}]}}") && HAS("\"rd_turn__hidden\",\"value\":false") && HAS("\"rd_share_it__hidden\",\"value\":false"), "its pictures");
    ok(HAS("\"title\":\"Weather picture\"") && HAS("\"label\":\"Satellite\",\"value\":\"METEOR-M2 4\"") && !HAS("Carried by"), "in words for somebody who looks at a picture");
    cmd("{\"command\":\"rd_turn\"}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"turn\":80}"), "upside down");
    cmd("{\"command\":\"rd_share_it\"}");
    ok(strstr(g_posted, "{\"scope\":\"regional\",\"text\":\"Weather picture from METEOR-M2 4, 08:33 file:AAA.jpg\"}") && strstr(g_posted, "file:BBB.jpg") && HAS("Shared in the Regional chat"), "shared, each by itself");
    cmd("{\"command\":\"rd_delete\"}");
    ok(strstr(g_sets, "\"drop\":80}") && HAS("\"name\":\"RadioTraffic\""), "deleted, and back to the list");
    cmd("{\"command\":\"screen_closed\"}");
    g_past = "";
    radio(1, "", 1);

    /* A radio that can only listen offers nothing about sending. */
    g_sends = "false";
    radio(1, "", 1);
    event("core.radio");
    ok(HAS("\"rd_open_use__hidden\",\"value\":true") && !HAS("\"label\":\"Sent\""), "a radio without a way out");
    g_sends = "true";
    radio(1, "", 1);
    event("core.radio");
    ok(HAS("\"rd_open_use__hidden\",\"value\":false"), "and one that has it");

    cmd("{\"command\":\"rd_open_tune\"}");
    ok(HAS("\"name\":\"RadioTune\"") && HAS("\"id\":\"144.800\",\"title\":\"144.800 MHz\",\"subtitle\":\"APRS in Europe\",\"tags\":[]"), "the frequency it listens on");
    ok(!HAS("One after the other"), "heard all the time");
    ok(HAS("\"field\":\"rd_new_sky\",\"value\":false}"), "nothing of the last one typed is left, the satellite switch included");
    ok(HAS("144.390 MHz") && HAS("\"action\":\"rd_places_tap\",\"actionLabel\":\"Add\"}"), "the suggestions, each with what a tap does");
    ok(HAS("\"title\":\"439.9875 MHz\",\"subtitle\":\"DAPNET\""), "and with what is there");
    ok(HAS("\"title\":\"Into the chat\",\"subtitle\":\"a\",\"switch\":true}") && HAS("\"title\":\"To the map\",\"subtitle\":\"b\",\"switch\":false}"), "what it shows: switches that say on or off");
    cmd("{\"command\":\"rd_switches_tap\",\"fields\":{\"rd_switches_id\":\"positions\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"positions\":true}"), "a tap turns one of them");
    cmd("{\"command\":\"rd_places_tap\",\"fields\":{\"rd_places_id\":\"144.390\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"add\":\"144.390\"}"), "a tap adds a usual frequency");
    cmd("{\"command\":\"rd_tune\",\"fields\":{\"rd_freq\":\"437.550\",\"rd_new_sky\":true}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"add\":\"437.550\",\"sky\":true}") && HAS("\"rd_freq\",\"value\":\"\""), "or the one typed");
    g_why = "A frequency is a number in MHz";
    cmd("{\"command\":\"rd_tune\",\"fields\":{\"rd_freq\":\"abc\"}}");
    ok(HAS("\"field\":\"rd_tuned\"") && HAS("Not added") && HAS("A frequency is a number in MHz"), "a refusal is said where it happened");
    ok(!HAS("\"field\":\"rd_freq\""), "and what was typed stays");
    g_why = "";
    event("core.radio");
    ok(!HAS("\"rd_freq\""), "what is being typed is left alone");
    g_two = 1;
    radio(1, "", 1);
    g_set[0] = 0;
    cmd("{\"command\":\"rd_places_tap\",\"fields\":{\"rd_places_id\":\"144.800\"}}");
    ok(!g_set[0] && HAS("\"name\":\"RadioChannel\",\"title\":\"144.800 MHz\""), "one it has already is shown");
    ok(HAS("3 packets") && !HAS("Sending") && HAS("Switch on if a satellite uses this frequency\",\"switch\":false}"), "and what is known of it, no more");
    ok(HAS("\"rd_first__hidden\",\"value\":true") && HAS("\"rd_drop__hidden\",\"value\":false"), "a radio that only receives is not asked where it sends");
    cmd("{\"command\":\"rd_protocols_tap\",\"fields\":{\"rd_protocols_id\":\"aprs\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"freq\":\"144.800\",\"protocol\":\"aprs\",\"listen\":false}"), "a tap switches a protocol there");
    cmd("{\"command\":\"screen_closed\"}");
    ok(HAS("\"name\":\"RadioTune\"") && HAS("\"rd_turns\"") && HAS("checked for one minute every ten minutes") && HAS("Mostly on 144.800 MHz") && HAS("APRS in Europe · 12 messages an hour · 90% of the time\",\"tags\":[\"Listening now\"]") && HAS("\"subtitle\":\"quiet · 10% of the time\"") && HAS("\"tags\":[\"Satellite\"]"), "back to the frequencies, now two in turn");
    cmd("{\"command\":\"rd_channels_tap\",\"fields\":{\"rd_channels_id\":\"437.550\"}}");
    ok(HAS("437.550 MHz") && HAS("1 packet"), "the other one");
    ok(HAS("\"rd_pager__hidden\",\"value\":false") && HAS("Private messages to X1QZ3N") && HAS("rd_pager_drop"), "my pager, where pagers are heard");
    cmd("{\"command\":\"rd_pager_add\",\"fields\":{\"rd_pager\":\"7654321\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"pager\":\"7654321\"}") && HAS("\"rd_pager\",\"value\":\"\""), "one more pager");
    g_why = "The number of a pager is between 1 and 2097151";
    cmd("{\"command\":\"rd_pager_add\",\"fields\":{\"rd_pager\":\"x\"}}");
    ok(HAS("\"field\":\"rd_pager_why\"") && HAS("between 1 and 2097151") && !HAS("\"field\":\"rd_pager\","), "or why not");
    g_why = "";
    cmd("{\"command\":\"rd_pager_drop\",\"fields\":{\"rd_pagers_id\":\"1234567\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"noPager\":\"1234567\"}"), "one pager less");
    ok(HAS("\"title\":\"Satellite tracking\",\"subtitle\":\"Passing now, heard +6.2 kHz beside its frequency\",\"switch\":true}"), "what was learned there by listening");
    ok(HAS("\"title\":\"APRS\",\"subtitle\":\"Radio amateurs\",\"switch\":false}"), "one switch for it, one for each protocol");
    event("core.radio");
    ok(!HAS("rd_channel"), "nothing new there, nothing drawn");
    { char *p = strstr(g_state, "+6.2"); memcpy(p, "+5.1", 4); }
    event("core.radio");
    ok(HAS("heard +5.1 kHz"), "while it passes the page goes along");
    { char *p = strstr(g_state, "\"passing\":true"); memcpy(p, "\"passing\":null", 14); }
    event("core.radio");
    ok(HAS("Last pass Thu 01:33, 9 minutes long. Next about Thu 03:30"), "afterwards: the last one, and the next");
    ok(HAS("\"title\":\"Passes come first\",\"subtitle\":\"The other frequencies wait while it passes\",\"switch\":false}"), "whether its passes come first is the owner's to say");
    cmd("{\"command\":\"rd_kind_tap\",\"fields\":{\"rd_kind_id\":\"ahead\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"freq\":\"437.550\",\"ahead\":true}"), "a tap says so");
    cmd("{\"command\":\"rd_kind_tap\",\"fields\":{\"rd_kind_id\":\"sky\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"freq\":\"437.550\",\"sky\":false}"), "or a station on the ground");
    cmd("{\"command\":\"rd_first\"}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"first\":\"437.550\"}"), "made the main one");
    cmd("{\"command\":\"rd_drop\"}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"remove\":\"437.550\"}") && HAS("\"name\":\"RadioTune\""), "or left, and back to the list");
    cmd("{\"command\":\"screen_closed\"}");
    ok(HAS("\"name\":\"Radio\"") && HAS("\"value\":\"Listening on 144.800 MHz\"") && HAS("\"Checked in turn\",\"value\":\"437.550 MHz\""), "the page says where it hears now");

    /* Who decides where it listens. */
    cmd("{\"command\":\"rd_open_tune\"}");
    ok(HAS("\"title\":\"Where most is said\",\"subtitle\":\"The others are checked for a minute every ten minutes\",\"chosen\":true}") && HAS("\"rd_only__hidden\",\"value\":true") && !HAS("rd_up"), "by itself");
    g_share = "order"; g_reason = "order";
    radio(1, "", 1);
    cmd("{\"command\":\"rd_share_tap\",\"fields\":{\"rd_share_id\":\"order\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"share\":\"order\"}") && HAS("\"title\":\"1. 144.800 MHz\"") && HAS("\"title\":\"2. 437.550 MHz\"") && HAS("\"action\":\"rd_up\""), "in the order of the person");
    cmd("{\"command\":\"rd_up\",\"fields\":{\"rd_channels_id\":\"437.550\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"up\":\"437.550\"}"), "one goes up");
    cmd("{\"command\":\"screen_closed\"}");
    ok(HAS("\"Why there\",\"value\":\"The first of your order where somebody is heard\""), "the page says why it listens there");
    cmd("{\"command\":\"rd_open_tune\"}");
    g_share = "one"; g_reason = "only";
    radio(1, "", 1);
    cmd("{\"command\":\"rd_share_tap\",\"fields\":{\"rd_share_id\":\"one\"}}");
    ok(HAS("\"title\":\"Which one\"") && HAS("\"title\":\"144.800 MHz\",\"subtitle\":\"APRS in Europe\",\"chosen\":true}"), "or one alone, and which");
    cmd("{\"command\":\"rd_only_tap\",\"fields\":{\"rd_only_id\":\"437.550\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"only\":\"437.550\"}"), "another one");
    cmd("{\"command\":\"screen_closed\"}");
    ok(HAS("\"Not listened to now\",\"value\":\"437.550 MHz\""), "the rest is not heard, and the page says so");
    g_share = "auto"; g_reason = "";
    radio(1, "", 1);
    cmd("{\"command\":\"rd_open_tune\"}");
    cmd("{\"command\":\"screen_closed\"}");

    ok(HAS("What do you want to receive?") && HAS("\"title\":\"Messages of radio amateurs\",\"subtitle\":\"Short messages\",\"chosen\":false}") && HAS("\"title\":\"My own choice\",\"subtitle\":\"144.800, 437.550 MHz. Tap to change\",\"chosen\":true}"), "what to receive, in words");
    g_template = "weather";
    radio(1, "", 1);
    cmd("{\"command\":\"rd_listen_tap\",\"fields\":{\"rd_listen_id\":\"weather\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"template\":\"weather\",\"on\":true}") && HAS("\"title\":\"Weather pictures\",\"subtitle\":\"Clouds\",\"chosen\":true}"), "one tap, and it listens for that");
    ok(HAS("Frequencies by hand, for people who know radio"), "by hand is for who wants it");
    cmd("{\"command\":\"rd_listen_tap\",\"fields\":{\"rd_listen_id\":\"own\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"template\":\"own\"}") && HAS("\"name\":\"RadioTune\""), "and opens the frequencies");
    g_template = "own";
    radio(1, "", 1);
    cmd("{\"command\":\"screen_closed\"}");
    cmd("{\"command\":\"rd_open_use\"}");
    ok(HAS("\"name\":\"RadioUse\"") && HAS("Everybody with a licence") && HAS("\"title\":\"Receive only\",\"subtitle\":\"Nothing is sent\",\"chosen\":true}") && HAS("\"chosen\":false}"), "who may use it: one of them holds");
    ok(HAS("\"rd_allow__hidden\",\"value\":true") && !HAS("CT3AAA"), "the list of callsigns only where it counts");
    g_use = "chosen";
    radio(1, "", 1);
    cmd("{\"command\":\"rd_use_tap\",\"fields\":{\"rd_use_id\":\"chosen\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"use\":\"chosen\"}"), "a tap chooses");
    ok(HAS("\"title\":\"CT3AAA\"") && HAS("\"title\":\"X1QZ3N\"") && HAS("rd_disallow") && HAS("\"rd_allow__hidden\",\"value\":false"), "the callsigns, each to be removed");
    ok(HAS("your profile has no licensed callsign"), "why nothing goes out yet");
    g_oper = "CT7ME";
    radio(1, "", 1);
    cmd("{\"command\":\"rd_allow_add\",\"fields\":{\"rd_allow\":\"CT1ABC\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"allow\":\"CT1ABC\"}") && HAS("\"Operator\",\"value\":\"CT7ME. Everything") && HAS("\"rd_allow\",\"value\":\"\""), "one more");
    g_why = "Write the callsign of a person";
    cmd("{\"command\":\"rd_allow_add\",\"fields\":{\"rd_allow\":\"?\"}}");
    ok(HAS("\"field\":\"rd_allowed_why\"") && HAS("Write the callsign of a person") && !HAS("\"field\":\"rd_allow\","), "or why not");
    g_why = "";
    cmd("{\"command\":\"rd_disallow\",\"fields\":{\"rd_allowed_id\":\"CT3AAA\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"disallow\":\"CT3AAA\"}"), "one less");
    cmd("{\"command\":\"screen_closed\"}");

    g_sets[0] = 0;
    cmd("{\"command\":\"rd_clear\"}");
    ok(strstr(g_sets, "\"clearHistory\":true") != 0 && HAS("The history is deleted"), "the history is deleted in the settings");
    cmd("{\"command\":\"rd_open_setup\"}");
    ok(HAS("\"rd_gain\",\"value\":\"60\"") && HAS("\"rd_sim\",\"value\":false") && HAS("\"rd_sim__hidden\",\"value\":false"), "its settings are filled in");

    cmd("{\"command\":\"rd_save\",\"fields\":{\"rd_name\":\"roof \\\"n\\\"\",\"rd_gain\":\"80\",\"rd_sim\":true}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"nick\":\"roof \\\"n\\\"\",\"gain\":80,\"simulate\":true}"), "Save sends all of it");
    radio(1, "no permission", 1);
    event("core.radio");
    ok(HAS("This account may not open it") && HAS("\"rd_start__hidden\",\"value\":false"), "a radio it may not open");

    cmd("{\"command\":\"screen_closed\"}");
    ok(HAS("Radios on this device"), "back is the list");
    cmd("{\"command\":\"rd_start\"}");
    ok(strstr(g_set, "simulate") != 0, "no radio open, nothing sent");

    /* Pulled out: nothing to start, and it can be removed. */
    radio(1, "", 1);
    { char *p = strstr(g_state, "\"plugged\":true"); memcpy(p, "\"plugged\":null", 14); }
    cmd("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"X4HACK\"}}");
    ok(HAS("Not plugged in") && HAS("\"rd_forget__hidden\",\"value\":false") && HAS("\"rd_start__hidden\",\"value\":true"), "a radio that is gone can be removed");
    cmd("{\"command\":\"rd_forget\"}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"forget\":true}"), "Remove");
    cmd("{\"command\":\"screen_closed\"}");

    strcpy(g_state, "{\"supported\":true,\"radios\":[]}");
    event("core.radio");
    ok(HAS("Connect a radio by USB") && !HAS("X4HACK"), "no radio: how to get one here");

    printf("radios: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
