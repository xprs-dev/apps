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
    "\"plugged\":true,\"on\":%s,\"listening\":%s,\"error\":\"%s\",\"freq\":\"144.800\",\"gain\":60,\"silent\":\"set to receive only\",\"use\":\"%s\",\"allowed\":[\"CT3AAA\",\"X1QZ3N\"],\"operator\":\"%s\",\"simulated\":false,\"antenna\":true,\"sent\":1,"
    "\"offset\":120,\"frames\":%d,\"said\":1,\"reported\":2,\"xprs\":0,"
    "\"switches\":[{\"id\":\"messages\",\"protocol\":\"APRS\",\"name\":\"Into the chat\",\"about\":\"a\",\"on\":true},"
    "{\"id\":\"positions\",\"protocol\":\"APRS\",\"name\":\"To the map\",\"about\":\"b\",\"on\":false}],"
    "\"tuned\":[{\"freq\":\"144.800\",\"name\":\"APRS in Europe\",\"first\":true,\"turns\":%s,\"level\":-20,\"floor\":-41,\"frames\":3,\"nearly\":0,"
    "\"protocols\":[{\"id\":\"xprs\",\"name\":\"XPRS\",\"about\":\"This network\",\"carrier\":\"AX.25, 1200 baud\",\"on\":true},"
    "{\"id\":\"aprs\",\"name\":\"APRS\",\"about\":\"Radio amateurs\",\"carrier\":\"AX.25, 1200 baud\",\"on\":true}]}%s],"
    "\"place\":\"50.11,8.68\",\"placed\":\"device\",\"sky\":[{\"id\":\"iss\",\"title\":\"Space station\",\"info\":\"Repeats\",\"at\":\"145.825\",\"choices\":[{\"freq\":\"145.825\",\"usual\":true,\"waits\":\"\"},{\"freq\":\"437.825\",\"usual\":false,\"waits\":\"144.800\"}],%s}],\"traffic\":[{\"n\":8,\"at\":1798624900,\"dir\":\"out\",\"from\":\"CT7ME-5\",\"kind\":\"APRS\",\"carrier\":\"AX.25, 1200 baud\",\"words\":\"yes\",\"raw\":\"r8\"},"
    "{\"n\":7,\"at\":1798624831,\"dir\":\"in\",\"freq\":\"144.800\",\"from\":\"CT1ABC-9\",\"kind\":\"APRS\",\"carrier\":\"AX.25, 1200 baud\",\"took\":\"said\",\"words\":\"@CT2XYZ on \\\"my\\\" way\","
    "\"through\":\"CT1DIG\",\"level\":-21,\"raw\":\"CT1ABC-9>APRS,CT1DIG*::CT2XYZ   :on my way{3\"}]}],"
    "\"places\":[{\"freq\":\"144.800\",\"name\":\"APRS in Europe\"},{\"freq\":\"144.390\",\"name\":\"APRS in North America\"}]}";
static const char *SECOND =
    ",{\"freq\":\"437.550\",\"name\":\"\",\"first\":false,\"turns\":true,\"level\":-120,\"floor\":-120,\"frames\":1,\"nearly\":0,"
    "\"protocols\":[{\"id\":\"xprs\",\"name\":\"XPRS\",\"about\":\"This network\",\"carrier\":\"AX.25, 1200 baud\",\"on\":false},"
    "{\"id\":\"aprs\",\"name\":\"APRS\",\"about\":\"Radio amateurs\",\"carrier\":\"AX.25, 1200 baud\",\"on\":false}]}";
static const char *g_use = "nobody", *g_oper = "";
static int g_two;
static const char *g_skystate = "\"follow\":false,\"age\":-1,\"passes\":[]";
static void radio(int on, const char *err, int frames)
{
    snprintf(g_state, sizeof g_state, RADIO, on ? "true" : "false", on && !err[0] ? "true" : "false", err,
             g_use, g_oper, frames, g_two ? "true" : "false", g_two ? SECOND : "", g_skystate);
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
    ok(HAS("CT1ABC-9") && HAS("@CT2XYZ on \\\"my\\\" way") && HAS("\"Received\",\"APRS\",\"Regional chat\",\"through CT1DIG\""), "what came in and where it went");
    ok(HAS("\"title\":\"CT7ME-5\"") && HAS("\"Sent\",\"APRS\"]"), "what went out, told apart");
    event("core.radio");
    ok(!HAS("rd_traffic"), "the traffic is not drawn again for a level");

    cmd("{\"command\":\"rd_traffic_tap\",\"fields\":{\"rd_traffic_id\":\"7\"}}");
    ok(HAS("\"name\":\"RadioPacket\"") && HAS("CT1ABC-9>APRS,CT1DIG*::CT2XYZ   :on my way{3"), "a packet as it was on the air");
    ok(HAS("144.800 MHz") && HAS("11:00:31") && HAS("AX.25, 1200 baud") && HAS("20 dB above the noise") && HAS("Repeated by"), "and what is known of it");
    cmd("{\"command\":\"screen_closed\"}");
    ok(HAS("\"name\":\"Radio\",\"title\":\"HackRF One"), "back to the page of the radio");
    cmd("{\"command\":\"rd_open_all\"}");
    ok(HAS("\"name\":\"RadioTraffic\"") && HAS("\"field\":\"rd_all\""), "all traffic");
    cmd("{\"command\":\"rd_all_tap\",\"fields\":{\"rd_all_id\":\"7\"}}");
    cmd("{\"command\":\"screen_closed\"}");
    ok(HAS("\"name\":\"RadioTraffic\""), "a packet opened there goes back there");
    cmd("{\"command\":\"screen_closed\"}");

    cmd("{\"command\":\"rd_open_tune\"}");
    ok(HAS("\"name\":\"RadioTune\"") && HAS("\"id\":\"144.800\",\"title\":\"144.800 MHz\",\"subtitle\":\"APRS in Europe\",\"tags\":[\"Main\",\"XPRS\",\"APRS\"]"), "the frequency it listens on");
    ok(!HAS("One after the other"), "heard all the time");
    ok(HAS("144.390 MHz") && HAS("\"title\":\"144.800 MHz\",\"subtitle\":\"APRS in Europe\",\"tags\":[\"On\"]"), "the usual frequencies");
    ok(HAS("\"id\":\"messages\",\"title\":\"Into the chat\"") && HAS("\"Off\",\"APRS\""), "what it lets in, as the core lists it");
    cmd("{\"command\":\"rd_switches_tap\",\"fields\":{\"rd_switches_id\":\"positions\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"positions\":true}"), "a tap turns one of them");
    cmd("{\"command\":\"rd_places_tap\",\"fields\":{\"rd_places_id\":\"144.390\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"add\":\"144.390\"}"), "a tap adds a usual frequency");
    cmd("{\"command\":\"rd_tune\",\"fields\":{\"rd_freq\":\"437.550\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"add\":\"437.550\"}") && HAS("\"rd_freq\",\"value\":\"\""), "or the one typed");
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
    ok(HAS("21 dB above the noise") && HAS("3 packets") && HAS("Nothing: set to receive only"), "and what is known of it");
    ok(HAS("\"rd_first__hidden\",\"value\":true") && HAS("\"rd_drop__hidden\",\"value\":false"), "the main one cannot be made main, but left");
    cmd("{\"command\":\"rd_protocols_tap\",\"fields\":{\"rd_protocols_id\":\"aprs\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"freq\":\"144.800\",\"protocol\":\"aprs\",\"listen\":false}"), "a tap switches a protocol there");
    cmd("{\"command\":\"screen_closed\"}");
    ok(HAS("\"name\":\"RadioTune\"") && HAS("\"rd_turns\"") && HAS("some messages are missed") && HAS("No protocol"), "back to the frequencies, now two in turn");
    cmd("{\"command\":\"rd_channels_tap\",\"fields\":{\"rd_channels_id\":\"437.550\"}}");
    ok(HAS("437.550 MHz") && HAS("1 packet") && HAS("Sending"), "the other one");
    cmd("{\"command\":\"rd_first\"}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"first\":\"437.550\"}"), "made the main one");
    cmd("{\"command\":\"rd_drop\"}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"remove\":\"437.550\"}") && HAS("\"name\":\"RadioTune\""), "or left, and back to the list");
    cmd("{\"command\":\"screen_closed\"}");
    ok(HAS("\"name\":\"Radio\"") && HAS("Listening on 144.800, 437.550 MHz") && HAS("Receive only"), "the page says all of it");

    /* Satellites: off, then followed, then overhead. */
    cmd("{\"command\":\"rd_open_sky\"}");
    ok(HAS("\"name\":\"RadioSky\"") && HAS("\"title\":\"Space station\"") && HAS("\"Off\"") && HAS("\"rd_sky_at__hidden\",\"value\":true"), "satellites, none followed");
    cmd("{\"command\":\"rd_sky_tap\",\"fields\":{\"rd_sky_id\":\"iss\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"sky\":\"iss\",\"at\":\"145.825\"}"), "a tap follows it on its usual frequency");
    g_skystate = "\"follow\":true,\"age\":0,\"up\":34,\"towards\":\"south-west\",\"until\":52980,\"got\":2,\"passes\":[{\"start\":52320,\"end\":52980,\"top\":62,\"from\":\"west\",\"to\":\"east\"},{\"start\":144000,\"end\":144600,\"top\":18,\"from\":\"north-west\",\"to\":\"south\"}]";
    radio(1, "", 1);
    event("core.radio");
    ok(HAS("34 degrees up in the south-west, until 15:43") && HAS("\"Heard so far\",\"value\":\"2 packets\""), "overhead now");
    ok(HAS("\"15:32\",\"value\":\"Until 15:43, 62 degrees at its highest, west to east\"") && HAS("\"Tomorrow 17:00\""), "and the next passes");
    ok(HAS("\"title\":\"437.825 MHz\",\"subtitle\":\"Not heard while it passes: 144.800\""), "what another frequency costs");
    ok(HAS("\"Space station\",\"value\":\"34 degrees up"), "the page of the radio says so too");
    event("core.radio");
    ok(!HAS("rd_passes"), "nothing moved, nothing drawn");
    cmd("{\"command\":\"rd_sky_at_tap\",\"fields\":{\"rd_sky_at_id\":\"iss 437.825\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"sky\":\"iss\",\"at\":\"437.825\"}"), "the other frequency");
    cmd("{\"command\":\"rd_sky_tap\",\"fields\":{\"rd_sky_id\":\"iss\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"sky\":\"iss\",\"at\":\"\"}"), "a second tap leaves it");
    cmd("{\"command\":\"rd_place_set\",\"fields\":{\"rd_place\":\"50.11, 8.68\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"place\":\"50.11, 8.68\"}") && HAS("\"Saved\""), "where the antenna is");
    cmd("{\"command\":\"screen_closed\"}");

    cmd("{\"command\":\"rd_open_use\"}");
    ok(HAS("\"name\":\"RadioUse\"") && HAS("Everybody with a licence") && HAS("\"title\":\"Receive only\",\"subtitle\":\"Nothing is sent\",\"tags\":[\"Set now\"]"), "who may use it");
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
    ok(HAS("ui.people.set") && !HAS("Radios on this device"), "no radio, no section");

    printf("radios: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
