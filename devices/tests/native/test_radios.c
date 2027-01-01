/* The radios half against the core as it sees it: the list, the page, what
 * the buttons send, and going back. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "../../devices.h"

static char g_said[65536];
static char g_state[16384];
static char g_set[512];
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
uint64_t hal_time_epoch(void) { return 1000; }
int32_t hal_time_utc_offset(void) { return 60; }
int32_t hal_radio_scan(void) { g_scans++; return 1; }
int32_t hal_radio_state(char *o, uint32_t cap)
{
    int32_t n = (int32_t)strlen(g_state);
    if ((uint32_t)n > cap) return -n;
    memcpy(o, g_state, n);
    return n;
}
int32_t hal_radio_set(const char *j, uint32_t n, char *w, uint32_t wc)
{
    snprintf(g_set, sizeof g_set, "%.*s", (int)n, j);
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
    "\"plugged\":true,\"on\":%s,\"listening\":%s,\"error\":\"%s\",\"freq\":\"144.800\",\"gain\":60,\"silent\":\"set to receive only\",\"use\":\"%s\",\"allowed\":[\"CT3AAA\",\"X1QZ3N\"],\"pagers\":[{\"number\":\"1234567\",\"whose\":\"X1QZ3N\"}],\"operator\":\"%s\",\"simulated\":false,\"antenna\":true,\"sent\":1,"
    "\"offset\":120,\"frames\":%d,\"said\":1,\"reported\":2,\"xprs\":0,"
    "\"protocols\":[{\"id\":\"aprs\",\"name\":\"APRS\",\"about\":\"Radio amateurs\",\"on\":true,\"freqs\":\"144.800\",\"usual\":\"144.800\",\"heard\":2,\"last\":1798624831},"
    "{\"id\":\"pagers\",\"name\":\"Pagers\",\"about\":\"Messages to pagers\",\"on\":false,\"freqs\":\"\",\"usual\":\"439.9875\",\"heard\":0,\"last\":0}],"
    "\"switches\":[{\"id\":\"messages\",\"protocol\":\"APRS\",\"name\":\"Into the chat\",\"about\":\"a\",\"on\":true},"
    "{\"id\":\"positions\",\"protocol\":\"APRS\",\"name\":\"To the map\",\"about\":\"b\",\"on\":false}],"
    "\"tuned\":[{\"freq\":\"144.800\",\"name\":\"APRS in Europe\",\"first\":true,\"turns\":%s,\"now\":true,\"busy\":true,\"hourly\":12,\"share\":90,\"level\":-20,\"floor\":-41,\"frames\":3,\"nearly\":0,"
    "\"protocols\":[{\"id\":\"xprs\",\"name\":\"XPRS\",\"about\":\"This network\",\"carrier\":\"AX.25, 1200 baud\",\"on\":true},"
    "{\"id\":\"aprs\",\"name\":\"APRS\",\"about\":\"Radio amateurs\",\"carrier\":\"AX.25, 1200 baud\",\"on\":true}]}%s],"
    "\"traffic\":[{\"n\":8,\"at\":1798624900,\"dir\":\"out\",\"from\":\"CT7ME-5\",\"kind\":\"APRS\",\"carrier\":\"AX.25, 1200 baud\",\"words\":\"yes\",\"raw\":\"r8\"},"
    "{\"n\":7,\"at\":1798624831,\"dir\":\"in\",\"freq\":\"144.800\",\"from\":\"CT1ABC-9\",\"kind\":\"APRS\",\"carrier\":\"AX.25, 1200 baud\",\"took\":\"said\",\"words\":\"@CT2XYZ on \\\"my\\\" way\","
    "\"through\":\"CT1DIG\",\"level\":-21,\"raw\":\"CT1ABC-9>APRS,CT1DIG*::CT2XYZ   :on my way{3\"}]}],"
    "\"places\":[{\"freq\":\"144.800\",\"name\":\"APRS in Europe\"},{\"freq\":\"144.390\",\"name\":\"APRS in North America\"},{\"freq\":\"439.9875\",\"name\":\"DAPNET\"}]}";
static const char *SECOND =
    ",{\"freq\":\"437.550\",\"name\":\"\",\"first\":false,\"turns\":true,\"now\":false,\"busy\":false,\"hourly\":0,\"share\":10,\"level\":-120,\"floor\":-120,\"frames\":1,\"nearly\":0,\"sky\":true,\"shift\":\"+6.2\",\"passing\":true,\"passes\":3,\"lasts\":9,\"last\":2000,\"next\":9000,"
    "\"protocols\":[{\"id\":\"xprs\",\"name\":\"XPRS\",\"about\":\"This network\",\"carrier\":\"AX.25, 1200 baud\",\"on\":false},"
    "{\"id\":\"aprs\",\"name\":\"APRS\",\"about\":\"Radio amateurs\",\"carrier\":\"AX.25, 1200 baud\",\"on\":false},"
    "{\"id\":\"pagers\",\"name\":\"Pagers\",\"about\":\"p\",\"carrier\":\"POCSAG\",\"on\":true}]}";
static const char *g_use = "nobody", *g_oper = "";
static int g_two;
static void radio(int on, const char *err, int frames)
{
    snprintf(g_state, sizeof g_state, RADIO, on ? "true" : "false", on && !err[0] ? "true" : "false", err,
             g_use, g_oper, frames, g_two ? "true" : "false", g_two ? SECOND : "");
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
    cmd("{\"command\":\"rd_open_all\"}");
    ok(HAS("\"name\":\"RadioTraffic\"") && HAS("\"field\":\"rd_all\""), "all traffic");
    ok(HAS("{\"title\":\"All\",\"items\":[{") && HAS("{\"title\":\"APRS\",\"items\":[{") && !HAS("{\"title\":\"Pagers\""), "and each protocol by itself, once it was heard");
    cmd("{\"command\":\"rd_all_tap\",\"fields\":{\"rd_all_id\":\"7\"}}");
    cmd("{\"command\":\"screen_closed\"}");
    ok(HAS("\"name\":\"RadioTraffic\""), "a packet opened there goes back there");
    cmd("{\"command\":\"screen_closed\"}");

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
    ok(HAS("Last pass 01:33, 9 minutes long. Next about 03:30"), "afterwards: the last one, and the next");
    cmd("{\"command\":\"rd_kind_tap\",\"fields\":{\"rd_kind_id\":\"sky\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"freq\":\"437.550\",\"sky\":false}"), "or a station on the ground");
    cmd("{\"command\":\"rd_first\"}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"first\":\"437.550\"}"), "made the main one");
    cmd("{\"command\":\"rd_drop\"}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"remove\":\"437.550\"}") && HAS("\"name\":\"RadioTune\""), "or left, and back to the list");
    cmd("{\"command\":\"screen_closed\"}");
    ok(HAS("\"name\":\"Radio\"") && HAS("\"value\":\"Listening on 144.800 MHz\"") && HAS("\"Checked in turn\",\"value\":\"437.550 MHz\""), "the page says where it hears now");

    ok(HAS("\"title\":\"Listen for\"") && HAS("144.800 MHz · 2 received") && HAS("\"title\":\"Pagers\",\"subtitle\":\"Off · 439.9875 MHz\",\"switch\":false"), "what it listens for stands on its page");
    cmd("{\"command\":\"rd_listen_tap\",\"fields\":{\"rd_listen_id\":\"pagers\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"protocol\":\"pagers\",\"listen\":true}"), "a switch there is enough");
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
