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
uint64_t hal_time_ms(void) { return 0; }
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
    "\"plugged\":true,\"on\":%s,\"listening\":%s,\"error\":\"%s\",\"freq\":\"144.800\",\"gain\":60,\"silent\":\"it only listens\",\"sent\":1,"
    "\"level\":-20,\"floor\":-41,\"offset\":120,\"frames\":%d,\"said\":1,\"reported\":2,\"xprs\":0,"
    "\"protocols\":[{\"id\":\"xprs\",\"name\":\"XPRS\",\"about\":\"This network\",\"carrier\":\"AX.25, 1200 baud\",\"on\":true},"
    "{\"id\":\"aprs\",\"name\":\"APRS\",\"about\":\"Radio amateurs\",\"carrier\":\"AX.25, 1200 baud\",\"on\":true}],"
    "\"switches\":[{\"id\":\"messages\",\"protocol\":\"APRS\",\"name\":\"Into the chat\",\"about\":\"a\",\"on\":true},"
    "{\"id\":\"positions\",\"protocol\":\"APRS\",\"name\":\"To the map\",\"about\":\"b\",\"on\":false}],"
    "\"traffic\":[{\"n\":8,\"at\":1798624900,\"dir\":\"out\",\"from\":\"CT7ME-5\",\"kind\":\"APRS\",\"carrier\":\"AX.25, 1200 baud\",\"words\":\"yes\",\"raw\":\"r8\"},"
    "{\"n\":7,\"at\":1798624831,\"dir\":\"in\",\"freq\":\"144.800\",\"from\":\"CT1ABC-9\",\"kind\":\"APRS\",\"carrier\":\"AX.25, 1200 baud\",\"took\":\"said\",\"words\":\"@CT2XYZ on \\\"my\\\" way\","
    "\"through\":\"CT1DIG\",\"level\":-21,\"raw\":\"CT1ABC-9>APRS,CT1DIG*::CT2XYZ   :on my way{3\"}]}],"
    "\"places\":[{\"freq\":\"144.800\",\"name\":\"APRS in Europe\"},{\"freq\":\"144.390\",\"name\":\"APRS in North America\"}]}";
static void radio(int on, const char *err, int frames)
{
    snprintf(g_state, sizeof g_state, RADIO, on ? "true" : "false", on && !err[0] ? "true" : "false", err, frames);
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
    ok(HAS("\"label\":\"Sent\",\"value\":\"1\"") && HAS("it only listens"), "what it sent, and why no more");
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
    ok(HAS("\"name\":\"RadioTune\"") && HAS("\"rd_freq\",\"value\":\"144.800\""), "the frequency");
    ok(HAS("\"id\":\"xprs\",\"title\":\"XPRS\"") && HAS("\"On\",\"AX.25, 1200 baud\""), "the protocols the core knows");
    ok(HAS("144.390 MHz") && HAS("Set now"), "the usual frequencies");
    cmd("{\"command\":\"rd_protocols_tap\",\"fields\":{\"rd_protocols_id\":\"aprs\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"protocol\":\"aprs\",\"listen\":false}"), "a tap switches a protocol");
    ok(HAS("\"id\":\"messages\",\"title\":\"Into the chat\"") && HAS("\"Off\",\"APRS\""), "what it lets in, as the core lists it");
    cmd("{\"command\":\"rd_switches_tap\",\"fields\":{\"rd_switches_id\":\"positions\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"positions\":true}"), "a tap turns one of them");
    cmd("{\"command\":\"rd_places_tap\",\"fields\":{\"rd_places_id\":\"144.390\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"freq\":\"144.390\"}"), "a tap tunes to a usual frequency");
    cmd("{\"command\":\"rd_tune\",\"fields\":{\"rd_freq\":\"145.825\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"freq\":\"145.825\"}"), "or to the one typed");
    event("core.radio");
    ok(!HAS("\"rd_freq\""), "what is being typed is left alone");
    cmd("{\"command\":\"screen_closed\"}");

    cmd("{\"command\":\"rd_open_setup\"}");
    ok(HAS("\"rd_gain\",\"value\":\"60\""), "its settings are filled in");

    cmd("{\"command\":\"rd_save\",\"fields\":{\"rd_name\":\"roof \\\"n\\\"\",\"rd_gain\":\"80\"}}");
    ok(!strcmp(g_set, "{\"radio\":\"X4HACK\",\"nick\":\"roof \\\"n\\\"\",\"gain\":80}"), "Save sends all of it");
    g_why = "A frequency is a number in MHz";
    cmd("{\"command\":\"rd_tune\",\"fields\":{\"rd_freq\":\"abc\"}}");
    ok(HAS("\"field\":\"rd_tuned\"") && HAS("Not changed") && HAS("A frequency is a number in MHz"), "a refusal is said where it happened");
    ok(!HAS("\"field\":\"rd_freq\""), "and what was typed stays");
    g_why = "";

    radio(1, "no permission", 1);
    event("core.radio");
    ok(HAS("This account may not open it") && HAS("\"rd_start__hidden\",\"value\":false"), "a radio it may not open");

    cmd("{\"command\":\"screen_closed\"}");
    ok(HAS("Radios on this device"), "back is the list");
    cmd("{\"command\":\"rd_start\"}");
    ok(strstr(g_set, "abc") != 0, "no radio open, nothing sent");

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
