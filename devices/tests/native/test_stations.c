/*
 * The Firmwares wapp against a mock HAL: every step of setting a station up
 * (XPRS.md 11.9, 11.10), as the core would drive it, in one process.
 *
 * What these hold the wapp to:
 *   - it believes an ask to be claimed only when the core verified it and
 *     the callsign derives from the key it carries, and says so once;
 *   - every packet it hands the core is the packet's JSON form (XPRS.md
 *     4.10), never a wire, and a sealed one carries at most 128 characters
 *     of x: (11.10: what fits one packet once signed);
 *   - a password reaches hal_encrypt and nothing else: not a packet, not the
 *     KV, not the screen, and the field is cleared;
 *   - it sends a command once and leaves the rest to the core: no clock, no
 *     re-send, and it hears answers only while it has asked something;
 *   - it believes an answer only when it is for this phone and verified,
 *     and a station only under the key it first came with;
 *   - it re-stamps a 408 once, follows a new key, and reads the stats it
 *     asked for.
 */
#include <stdio.h>
#include <string.h>

#include "../../stations.c"

/* from hal_mock.c */
extern char g_sealed_plain[16][256];
extern char g_sealed_to[16][80];
extern int g_sealed_n;
extern char g_aired[64][600];
extern char g_aired_id[64][8];
extern int g_aired_n;
extern int g_send_rc;
extern uint64_t g_ms, g_epoch;
extern const char *g_mock_npub;
extern char g_station_json[1024];
extern char g_stations_json[2048];
extern char g_fwup_json[2048], g_fwup_start[512];
void cap_clear(void);
int cap_count(const char *s);
const char *cap_last(const char *s);
void inbox_set(const char *s);
void event_push(const char *t, const char *d);
int subscribed(const char *t);
const char *kv_dump(void);

static int g_checks, g_fail;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { g_fail++; printf("  FAIL %s:%d ", __func__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* A station key and the callsign it derives to: X3AB3D. */
static const char *ST_NPUB = "npub1ab3dqpzry9x8gf2tvdw0s3jn54khce6mua7lqpzry9x8gf2tvdw0s3jnqp";
static const char *ST = "X3AB3D";
static const char *NEW_NPUB = "npub1k7w2qpzry9x8gf2tvdw0s3jn54khce6mua7lqpzry9x8gf2tvdw0s3jnqp";

/* A delivery the way the host makes one: the row's own keys, then the
 * packet the core parsed, in its JSON form (XPRS.md 4.10). */
static char g_row[1200];
static const char *row_to(const char *type, const char *from, const char *sig, int for_us,
                          const char *packet)
{
    snprintf(g_row, sizeof g_row,
             "{\"id\":\"000000\",\"type\":\"%s\",\"from\":\"%s\",\"to\":\"\",\"ts\":\"\","
             "\"forUs\":%s,\"sealed\":false,\"scope\":\"local\","
             "\"bearer\":\"ble\",\"rssi\":-71,\"via\":\"\",\"link\":\"\",\"sig\":\"%s\","
             "\"packet\":%s}", type, from, for_us ? "true" : "false", sig, packet);
    return g_row;
}
static const char *row(const char *type, const char *from, const char *sig, const char *packet)
{
    return row_to(type, from, sig, 0, packet);
}

static void deliver(const char *topic, const char *r) { event_push(topic, r); module_handle_event(); }
static void command(const char *json) { inbox_set(json); module_handle_event(); }

static void ask_owner(const char *sig, const char *call, const char *npub)
{
    char w[300];
    snprintf(w, sizeof w, "{\"t\":\"request\",\"f\":\"%s\",\"q\":\"owner\",\"scope\":\"local\",\"ts\":\"2026-09-10_12:00:00\",\"k\":\"%s\",\"sig\":\"KKKK\"}", call, npub);
    deliver("xprs.request", row("request", call, sig, w));
}

/* [tail]: the answer's own members, "\"code\":\"200\",...". */
static void result_as(const char *from, const char *id, const char *sig, int for_us,
                      const char *tail)
{
    char w[700];
    snprintf(w, sizeof w, "{\"t\":\"result\",\"f\":\"%s\",\"d\":\"X1ME77\",\"ts\":\"2026-09-10_12:00:01\","
             "\"r\":\"%s\",%s}", from, id, tail);
    deliver("xprs.result", row_to("result", from, sig, for_us, w));
}
static void result(const char *from, const char *id, const char *tail)
{
    result_as(from, id, "verified", 1, tail);
}

static void status_tx(const char *id, const char *state)
{
    char r[160];
    snprintf(r, sizeof r, "{\"id\":\"%s\",\"peer\":\"X3AB3D\",\"state\":\"%s\"}", id, state);
    deliver("xprs.status.tx", r);
}

static const char *last_aired(void) { return g_aired_n ? g_aired[g_aired_n - 1] : ""; }
/* The identifier the core gave what was aired last (the mock's, by
 * hal_xprs_send's id_out). */
static void last_id(char out[7]) { snprintf(out, 7, "%.6s", g_aired_n ? g_aired_id[g_aired_n - 1] : ""); }
/* Handed over as JSON (4.10), never as a wire. */
static int is_json(const char *w) { size_t n = strlen(w); return n > 2 && w[0] == '{' && w[n - 1] == '}'; }
/* The sealed x: of a packet fits one packet once signed: 128 characters. */
static int x_fits(const char *w) { char x[400]; return pkt_get(w, "x", x, sizeof x) && strlen(x) <= 128; }

static void test_keys_are_real_length(void)
{
    CHECK(strlen(ST_NPUB) == 63 && strlen(NEW_NPUB) == 63 && strlen(g_mock_npub) == 63,
          "fixtures are npub-length");
}

static void test_ask_is_believed_only_when_it_should_be(void)
{
    ask_owner("unverified", ST, ST_NPUB);
    CHECK(cap_count("Waiting for an owner") == 0, "an unverified ask is not a station");
    ask_owner("verified", "X3ZZZZ", ST_NPUB);
    CHECK(cap_count("Waiting for an owner") == 0, "a callsign the key does not derive to is nobody");
    ask_owner("verified", ST, ST_NPUB);
    CHECK(cap_count("Waiting for an owner") >= 1, "a verified ask lists the station");
    CHECK(cap_count("\"type\":\"notify\"") == 1, "and the person is told");
    CHECK(cap_count("firmwares.unowned.X3AB3D") == 1, "tagged, so the host tells them once ever");
    int said = cap_count("ui.people.set");
    ask_owner("verified", ST, ST_NPUB);
    CHECK(cap_count("\"type\":\"notify\"") == 1, "a second ask is not a second notification");
    CHECK(cap_count("ui.people.set") == said, "nor a second list: a repeat is not news");
    CHECK(strstr(kv_dump(), "st.X3AB3D=npub1ab3d") != 0, "kept across the engine's restarts");
    CHECK(subscribed("xprs.request") && !subscribed("xprs.result") &&
          !subscribed("xprs.identity") && !subscribed("xprs.observation"),
          "an idle phone listens for asks and nothing else");
}

static void test_a_callsign_is_its_key(void)
{
    /* Somebody ground a key whose callsign is X3AB3D too: the wapp keeps the
     * one it knew. The mock's derivation check is real, so the ground key
     * has to derive for the test to mean anything; here it stands in. */
    const char *other = "npub1ab3dqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqq";
    int i = find(ST);
    ask_owner("verified", ST, other);
    CHECK(dv_eq(g_st[i].npub, ST_NPUB), "the station keeps the key it came with");
}

static void test_claim(void)
{
    char tap[200];
    snprintf(tap, sizeof tap, "{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"%s\"}}", ST);
    command(tap);
    CHECK(cap_count("\"ui.screen.open\",\"name\":\"Station\"") == 1, "the Station screen opens");
    CHECK(cap_last("\"field\":\"info\"") != 0, "with what is known about it, as rows");
    CHECK(cap_count("\"field\":\"claim__hidden\",\"value\":false") == 1, "Claim shows while nobody owns it");
    CHECK(cap_count("\"field\":\"open_wifi__hidden\",\"value\":true") == 1, "and WiFi does not");

    int before = g_aired_n;
    command("{\"command\":\"claim\",\"fields\":{}}");
    CHECK(g_aired_n == before + 1, "one claim aired");
    const char *w = last_aired();
    CHECK(strstr(w, "{\"t\":\"command\",\"f\":\"X1ME77\",\"d\":\"X3AB3D\",\"ts\":\"") == w, "addressed to the station: %s", w);
    CHECK(strstr(w, "\"cmd\":\"set\",\"owner\":\"X1ME77\",\"k\":\"npub1me77") != 0, "claims with our key: %s", w);
    CHECK(is_json(w), "handed over as its JSON form: %s", w);
    CHECK(subscribed("xprs.result") && subscribed("xprs.status.tx"), "listening for its answer");
    CHECK(!subscribed("xprs.observation"), "and not for a clock");

    char id[7];
    last_id(id);
    result_as(ST, id, "verified", 0, "\"code\":\"200\",\"owner\":\"X1ME77\",\"use\":\"all\",\"first\":\"none\",\"serve\":\"archive\"");
    CHECK(cap_count("Claimed.") == 0, "an answer to somebody else is not ours");
    result_as(ST, id, "unverified", 1, "\"code\":\"200\",\"owner\":\"X1ME77\",\"use\":\"all\",\"first\":\"none\",\"serve\":\"archive\"");
    CHECK(cap_count("Claimed.") == 0, "an answer nobody can check is not believed");
    result(ST, id, "\"code\":\"200\",\"owner\":\"X1ME77\",\"use\":\"all\",\"first\":\"none\",\"serve\":\"archive\"");
    CHECK(cap_count("Claimed.") == 1, "the person is told it is theirs");
    CHECK(cap_last("\"title\":\"Your stations\"") != 0, "and it moves to Your stations");
    CHECK(cap_count("\"field\":\"claim__hidden\",\"value\":true") >= 1, "Claim goes");
    {
        const char *se = cap_last("\"field\":\"st_settings\"");
        CHECK(se && strstr(se, "\"id\":\"open_wifi\"") && strstr(se, "\"id\":\"open_name\"") && strstr(se, "\"id\":\"open_identity\""),
              "its settings come, WiFi, Name and Callsign among them: %s", se ? se : "");
        CHECK(se && strstr(se, "\"id\":\"open_checkin\""), "and Check-in: %s", se ? se : "");
    }
    CHECK(!subscribed("xprs.result") && !subscribed("xprs.status.tx"), "and stops listening");
}

static void test_wifi_sealed_in_one(void)
{
    g_sealed_n = 0;
    cap_clear();
    command("{\"command\":\"wifi_apply\",\"fields\":{\"ssid\":\"Casa do Mar\",\"wifi_pass\":\"sardinha na brasa 2026\"}}");
    CHECK(g_sealed_n == 1, "sealed once");
    CHECK(strcmp(g_sealed_plain[0], "cmd:set\nssid:Casa do Mar\npass:sardinha na brasa 2026") == 0,
          "the body is 11.10's lines: %s", g_sealed_plain[0]);
    CHECK(strcmp(g_sealed_to[0], ST_NPUB) == 0, "sealed to the station's key");
    const char *w = last_aired();
    CHECK(strstr(w, "\"x\":\"") != 0 && !strstr(w, "\"cmd\""), "cmd: rides inside x:: %s", w);
    CHECK(!strstr(w, "sardinha") && !strstr(w, "Casa"), "no plaintext on the air");
    CHECK(is_json(w) && x_fits(w), "JSON, and its x: fits one packet: %s", w);
    CHECK(!strstr(kv_dump(), "sardinha"), "not in the KV");
    CHECK(cap_count("sardinha") == 0, "not on any screen");
    CHECK(cap_count("\"field\":\"wifi_pass\",\"value\":\"\"") == 1, "and the field is cleared");
    CHECK(g_buf[0] == 0, "and the command's buffer holds nothing after it");

    char id[7];
    last_id(id);
    result(ST, id, "\"code\":\"202\",\"wifi\":\"joining\",\"ap\":\"on\",\"zone\":\"auto\"");
    CHECK(cap_count("Joining the network") >= 1, "202 says it is joining");
    result(ST, id, "\"code\":\"200\",\"wifi\":\"up\",\"ip\":\"192.168.1.40\",\"ap\":\"on\",\"zone\":\"auto\"");
    CHECK(cap_count("On the network at 192.168.1.40") >= 1, "200 says where");
}

static void test_wifi_long_goes_in_two(void)
{
    g_sealed_n = 0;
    cap_clear();
    command("{\"command\":\"wifi_apply\",\"fields\":{\"ssid\":\"abcdefghijklmnopqrstuvwxyz012345\","
            "\"wifi_pass\":\"ppppppppppppppppppppppppppppppppppppppppppppppppppppppppppppppp\"}}");
    CHECK(g_sealed_n == 2, "two bodies sealed: %d", g_sealed_n);
    CHECK(strncmp(g_sealed_plain[1], "cmd:set\nssid:", 13) == 0 &&
          strncmp(g_sealed_plain[0], "cmd:set\npass:", 13) == 0, "the name on its own, the password on its own");
    int aired = g_aired_n;
    char id[7];
    last_id(id);
    CHECK(x_fits(last_aired()), "the first fits");
    result(ST, id, "\"code\":\"200\",\"wifi\":\"off\",\"ap\":\"on\",\"zone\":\"auto\"");
    CHECK(g_aired_n == aired + 1, "the password follows the name's 200");
    CHECK(x_fits(last_aired()), "and fits: %s", last_aired());
    last_id(id);
    result(ST, id, "\"code\":\"202\",\"wifi\":\"joining\",\"ap\":\"on\",\"zone\":\"auto\"");
    result(ST, id, "\"code\":\"500\",\"wifi\":\"failed\",\"ap\":\"on\",\"zone\":\"auto\",\"sig\":\"KKKK\",\"m\":\"wrong password\"");
    CHECK(cap_count("Could not join: wrong password") >= 1, "the reason, in its own words");
}

static void test_the_core_delivers(void)
{
    cap_clear();
    command("{\"command\":\"stats\",\"fields\":{}}");
    int aired = g_aired_n;
    char id[7];
    last_id(id);
    g_ms += 400000;
    ask_owner("verified", "X3ZZZZ", ST_NPUB);  /* anything at all arriving */
    CHECK(g_aired_n == aired, "the wapp never says it twice: re-airing is the core's");
    status_tx("abcdef", "unanswered");
    CHECK(cap_count("No answer in five minutes") == 0, "another command's fate is not this one's");
    status_tx(id, "unanswered");
    CHECK(cap_count("No answer in five minutes") >= 1, "the core gave up, and the person is told");
    CHECK(!subscribed("xprs.result"), "and nothing is listened for any more");
    command("{\"command\":\"stats\",\"fields\":{}}");
    last_id(id);
    result(ST, id, "\"code\":\"202\"");
    status_tx(id, "unfinished");
    CHECK(cap_count("never said how it ended") >= 1, "taken and never finished is said so");
}

/* A Save that changes nothing says so under the button, not only in
 * Answers: on the phone it looked as if Save did nothing (2026-12-15). */
static void test_save_nothing_says_so(void)
{
    cap_clear();
    command("{\"command\":\"stats\",\"fields\":{}}");
    char id[7];
    last_id(id);
    result(ST, id, "\"code\":\"200\",\"wifi\":\"up\",\"ip\":\"192.168.1.40\",\"ap\":\"off\",\"nick\":\"roof\",\"zone\":\"+01:00\"");
    cap_clear();
    int aired = g_aired_n;
    command("{\"command\":\"station_apply\",\"fields\":{\"nick\":\"\",\"zone\":\"+01:00\",\"hotspot\":\"same\"}}");
    CHECK(g_aired_n == aired, "nothing to send, nothing aired");
    const char *n = cap_last("\"field\":\"settings_now\"");
    CHECK(n && strstr(n, "Nothing to change"), "said under Save: %s", n ? n : "");
}

static void test_408_restamps_once(void)
{
    cap_clear();
    command("{\"command\":\"station_apply\",\"fields\":{\"nick\":\"roof\",\"zone\":\"+01:00\",\"hotspot\":\"off\"}}");
    const char *w = last_aired();
    CHECK(strstr(w, "\"cmd\":\"set\",\"nick\":\"roof\",\"zone\":\"+01:00\",\"ap\":\"off\"") != 0, "the settings, in the clear: %s", w);
    char id[7];
    last_id(id);
    int aired = g_aired_n;
    result(ST, id, "\"code\":\"408\",\"m\":\"not newer than the last cmd:set\"");
    CHECK(g_aired_n == aired + 1, "said again, re-stamped");
    CHECK(strcmp(last_aired(), w) != 0, "a new ts:, a new command");
    CHECK(strstr(last_aired(), "\"cmd\":\"set\",\"nick\":\"roof\",\"zone\":\"+01:00\",\"ap\":\"off\"") != 0, "the same settings");
    last_id(id);
    result(ST, id, "\"code\":\"408\",\"m\":\"not newer than the last cmd:set\"");
    CHECK(cap_count("phone's clock") >= 1, "the second 408 is the clock, said once");
}

/* 14.8: the LoRa mode is read from the station's answer, shown, and sent
 * only when it changes. */
static void test_lora_mode(void)
{
    cap_clear();
    command("{\"command\":\"stats\",\"fields\":{}}");
    char id[7];
    last_id(id);
    result(ST, id, "\"code\":\"200\",\"wifi\":\"up\",\"ip\":\"192.168.1.40\",\"ap\":\"off\",\"lora\":\"meshtastic\",\"nick\":\"roof\",\"zone\":\"+01:00\"");
    const char *st = cap_last("\"field\":\"st_station\"");
    CHECK(st && strstr(st, "\"label\":\"LoRa\",\"value\":\"+Meshtastic\""),
          "the running mode, shown: %s", st ? st : "");

    cap_clear();
    command("{\"command\":\"open_name\",\"fields\":{}}");
    CHECK(cap_count("\"field\":\"lora__hidden\",\"value\":false") >= 1,
          "a station with a radio offers the choice");
    command("{\"command\":\"station_apply\",\"fields\":{\"nick\":\"\",\"zone\":\"+01:00\",\"hotspot\":\"same\",\"lora\":\"xprs\"}}");
    CHECK(strstr(last_aired(), "\"cmd\":\"set\",\"lora\":\"xprs\"") != 0, "a new mode is sent: %s", last_aired());
    /* The station takes it at once: 200, and the mode it is now running. */
    last_id(id);
    result(ST, id, "\"code\":\"200\",\"wifi\":\"up\",\"ip\":\"192.168.1.40\",\"ap\":\"off\",\"lora\":\"xprs\",\"nick\":\"roof\",\"zone\":\"+01:00\"");

    cap_clear();
    int aired = g_aired_n;
    command("{\"command\":\"station_apply\",\"fields\":{\"nick\":\"\",\"zone\":\"+01:00\",\"hotspot\":\"same\",\"lora\":\"xprs\"}}");
    CHECK(g_aired_n == aired, "the mode it already runs is not sent");
    CHECK(cap_count("Nothing to change") >= 1, "and the person is told");

    /* 14.8: the channel. Not every board is an 868 MHz board, so an owner
     * names a frequency and reads back where the station landed. */
    cap_clear();
    command("{\"command\":\"station_apply\",\"fields\":{\"nick\":\"\",\"zone\":\"+01:00\",\"hotspot\":\"same\",\"lora\":\"same\",\"freq\":\"433.900MHz\"}}");
    CHECK(strstr(last_aired(), "\"cmd\":\"set\",\"freq\":\"433.900MHz\"") != 0,
          "the frequency is sent: %s", last_aired());
    last_id(id);
    result(ST, id, "\"code\":\"200\",\"wifi\":\"up\",\"ip\":\"192.168.1.40\",\"ap\":\"off\",\"lora\":\"xprs\","
                   "\"freq\":\"433.900MHz\",\"region\":\"eu\",\"nick\":\"roof\",\"zone\":\"+01:00\"");
    cap_clear();
    command("{\"command\":\"stats\",\"fields\":{}}");
    last_id(id);
    result(ST, id, "\"code\":\"200\",\"wifi\":\"up\",\"ip\":\"192.168.1.40\",\"ap\":\"off\",\"lora\":\"xprs\","
                   "\"freq\":\"433.900MHz\",\"region\":\"eu\",\"nick\":\"roof\",\"zone\":\"+01:00\"");
    const char *st3 = cap_last("\"field\":\"st_settings\"");
    CHECK(st3 && strstr(st3, "LoRa XPRS 433.900MHz"),
          "and shown in its settings: %s", st3 ? st3 : "");
    cap_clear();
    int aired2 = g_aired_n;
    command("{\"command\":\"station_apply\",\"fields\":{\"nick\":\"\",\"zone\":\"+01:00\",\"hotspot\":\"same\",\"lora\":\"same\",\"freq\":\"433.900MHz\"}}");
    CHECK(g_aired_n == aired2, "the channel it already has is not sent again");

    /* The third mode is a mode like the others, not a special case. */
    cap_clear();
    command("{\"command\":\"station_apply\",\"fields\":{\"nick\":\"\",\"zone\":\"+01:00\",\"hotspot\":\"same\",\"lora\":\"meshcore\"}}");
    CHECK(strstr(last_aired(), "\"cmd\":\"set\",\"lora\":\"meshcore\"") != 0,
          "MeshCore is sent too: %s", last_aired());
    last_id(id);
    result(ST, id, "\"code\":\"200\",\"wifi\":\"up\",\"ip\":\"192.168.1.40\",\"ap\":\"off\",\"lora\":\"meshcore\",\"nick\":\"roof\",\"zone\":\"+01:00\"");
    cap_clear();
    command("{\"command\":\"stats\",\"fields\":{}}");
    last_id(id);
    result(ST, id, "\"code\":\"200\",\"wifi\":\"up\",\"ip\":\"192.168.1.40\",\"ap\":\"off\",\"lora\":\"meshcore\",\"nick\":\"roof\",\"zone\":\"+01:00\"");
    const char *st2 = cap_last("\"field\":\"st_station\"");
    CHECK(st2 && strstr(st2, "\"label\":\"LoRa\",\"value\":\"+MeshCore\""),
          "and shown by name: %s", st2 ? st2 : "");
}

static void test_zdiag(void)
{
    cap_clear();
    command("{\"command\":\"stats\",\"fields\":{}}");
    CHECK(strstr(last_aired(), "\"cmd\":\"zdiag\"") != 0, "asks zdiag");
    char id[7];
    last_id(id);
    result(ST, id, "\"code\":\"200\",\"fw\":\"0.1.0\",\"uptime\":\"2h\",\"peers\":\"4\",\"zr\":\"power-on\",\"zm\":\"58/31/35\",\"zh\":\"1e/1f\",\"zn\":\"1/2/3/4\",\"zs\":\"5/6/0\",\"zp\":\"ota_0/2\",\"zc\":\"idx\"");
    const char *d = cap_last("\"field\":\"st_diag\"");
    CHECK(d && strstr(d, "\"hint\":\"58 KB memory free, lowest 35 KB\""),
          "memory with health, on one card: %s", d ? d : "");
    const char *st0 = cap_last("\"field\":\"st_station\"");
    CHECK(st0 && strstr(st0, "last restart: power-on"), "the reset reason, with how long it is up");
    CHECK(d && strstr(d, "\"value\":\"1 part down\""), "zh: one required part is down");
    CHECK(d && !strstr(d, "Slot"), "no OTA slot card: nobody needs it to run a station");
    CHECK(d && strstr(d, "\"label\":\"ESP-NOW heard\",\"value\":\"1\",\"hint\":\"sent 2, dropped 4\""),
          "ESP-NOW, when it moved");
    CHECK(d && strstr(d, "\"label\":\"Crashed in\",\"value\":\"idx\""), "a crash, shown");
    CHECK(cap_count("\"field\":\"crash__hidden\",\"value\":false") >= 1, "and its button");
    const char *st = cap_last("\"field\":\"st_station\"");
    CHECK(st && strstr(st, "\"hint\":\"XPRS 0.1.0"), "15.5 cards from the answer");
}

/* After an update the station restarts and announces itself: it is asked
 * for its stats then, and the page says the update is over once it runs
 * the version it was sent. */
static void test_update_over_after_restart(void)
{
    int i = find("X3K7W2");
    CHECK(i >= 0, "the station that took a new key is listed");
    if (i < 0) return;
    command("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"X3K7W2\"}}");
    command("{\"command\":\"fw_ble\",\"fields\":{\"fw_board\":\"sensecap-p1-pro\"}}");   /* listens to core.fwup */
    snprintf(g_fwup_json, sizeof g_fwup_json,
             "{\"phase\":\"done\",\"busy\":false,\"via\":\"ble\",\"target\":\"X3K7W2\",\"message\":\"\","
             "\"send\":{\"phase\":\"done\",\"target\":\"X3K7W2\",\"version\":\"0.9.9\",\"done\":9,\"total\":9,"
             "\"missing\":0,\"code\":202,\"message\":\"It took 0.9.9 and restarted; its next announcement says what it runs.\"}}");
    deliver("core.fwup", "{\"topic\":\"core.fwup\",\"rev\":9}");
    CHECK(subscribed("xprs.identity"), "identities are heard while it restarts");
    g_aired_n = 0;
    char w[300];
    snprintf(w, sizeof w, "{\"t\":\"identity\",\"f\":\"X3K7W2\",\"ts\":\"2026-09-10_12:30:00\",\"k\":\"%s\",\"sig\":\"KKKK\"}", NEW_NPUB);
    deliver("xprs.identity", row("identity", "X3K7W2", "verified", w));
    CHECK(g_aired_n > 0 && strstr(last_aired(), "\"d\":\"X3K7W2\"") && strstr(last_aired(), "\"cmd\":\"zdiag\""),
          "back from its restart it is asked for its stats: %s", last_aired());
    char id[7];
    last_id(id);
    cap_clear();
    result("X3K7W2", id, "\"code\":\"200\",\"fw\":\"0.9.9\",\"uptime\":\"30s\"");
    command("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"X3K7W2\"}}");
    CHECK(cap_count("Updated: it runs 0.9.9 now.") >= 1, "and the page says the update is over");
    CHECK(!subscribed("xprs.identity"), "identities are nobody's business again");
}

static void test_new_key(void)
{
    cap_clear();
    command("{\"command\":\"identity_apply\",\"fields\":{\"identity\":\"new\",\"nsec\":\"\"}}");
    CHECK(strstr(last_aired(), "\"cmd\":\"set\",\"key\":\"new\"") != 0, "key:new, in the clear");
    CHECK(subscribed("xprs.identity"), "identities are heard while the key changes");
    char id[7];
    last_id(id);
    char tail[160];
    snprintf(tail, sizeof tail, "\"code\":\"202\",\"k\":\"%s\"", NEW_NPUB);
    result(ST, id, tail);
    CHECK(cap_count("Restarting under a new identity, X3K7W2") >= 1, "it names the new callsign");
    char w[300];
    snprintf(w, sizeof w, "{\"t\":\"identity\",\"f\":\"X3K7W2\",\"ts\":\"2026-09-10_12:00:20\",\"k\":\"%s\",\"sig\":\"KKKK\"}", NEW_NPUB);
    deliver("xprs.identity", row("identity", "X3K7W2", "verified", w));
    CHECK(find("X3K7W2") >= 0 && find(ST) < 0, "the station is followed to its new callsign");
    result("X3K7W2", id, "\"code\":\"200\",\"wifi\":\"up\",\"ip\":\"192.168.1.40\",\"ap\":\"off\",\"nick\":\"roof\",\"zone\":\"+01:00\"");
    CHECK(cap_count("New identity in use") >= 1, "and its 200 closes it");
    CHECK(!subscribed("xprs.identity"), "and identities are nobody's business again");
}

static void test_new_key_202_missed(void)
{
    cap_clear();
    command("{\"command\":\"identity_apply\",\"fields\":{\"identity\":\"new\",\"nsec\":\"\"}}");
    char id[7];
    last_id(id);
    /* The 202 never arrives; the restarted station announces itself and
     * answers under its new callsign. */
    const char *nk = "npub1h8zqqpzry9x8gf2tvdw0s3jn54khce6mua7lqpzry9x8gf2tvdw0s3jnqp";
    char w[300];
    snprintf(w, sizeof w, "{\"t\":\"identity\",\"f\":\"X3H8ZQ\",\"ts\":\"2026-09-10_12:01:00\",\"k\":\"%s\",\"sig\":\"KKKK\"}", nk);
    deliver("xprs.identity", row("identity", "X3H8ZQ", "verified", w));
    result("X3H8ZQ", id, "\"code\":\"200\",\"wifi\":\"up\",\"ip\":\"192.168.1.40\",\"ap\":\"off\",\"zone\":\"+01:00\"");
    CHECK(find("X3H8ZQ") >= 0, "followed by its announced key");
    CHECK(cap_count("New identity in use") >= 1, "and closed");
}

static void test_new_key_answer_brings_its_key(void)
{
    cap_clear();
    command("{\"command\":\"identity_apply\",\"fields\":{\"identity\":\"new\",\"nsec\":\"\"}}");
    char id[7];
    last_id(id);
    /* Neither the 202 nor the t:identity arrived: only the 200, which says
     * which key it is under. */
    const char *nk = "npub1t9vzqpzry9x8gf2tvdw0s3jn54khce6mua7lqpzry9x8gf2tvdw0s3jnqp";
    char tail[160];
    snprintf(tail, sizeof tail, "\"code\":\"200\",\"k\":\"%s\",\"wifi\":\"up\",\"ip\":\"192.168.1.40\"", nk);
    result("X3T9VZ", id, tail);
    CHECK(find("X3T9VZ") >= 0, "followed by the key in its answer");
    CHECK(cap_count("New identity in use") >= 1, "and closed");
}

/* 6.4.2: the owner's licensed callsign, under the same key. Nothing derives
 * it, so the station is followed by the key we already hold for it, on its
 * t:identity or on the k: of its 200, and back again the same way. */
static void test_licensed_callsign(void)
{
    char was[16], npub[80];
    snprintf(was, sizeof was, "%s", g_st[g_sel].call);
    snprintf(npub, sizeof npub, "%s", g_st[g_sel].npub);

    cap_clear();
    int aired = g_aired_n;
    command("{\"command\":\"call_apply\",\"fields\":{\"call\":\"x1qz3n\"}}");
    CHECK(g_aired_n == aired, "a key's callsign is not sent as a licence");
    CHECK(cap_count("X1 to X5 come from a key") >= 1, "and it says why");

    command("{\"command\":\"call_apply\",\"fields\":{\"call\":\" ct1abc-9 \"}}");
    CHECK(strstr(last_aired(), "\"cmd\":\"set\",\"call\":\"CT1ABC-9\"") != 0, "call:, uppercase, in the clear: %s", last_aired());
    CHECK(subscribed("xprs.identity"), "identities are heard while the name changes");
    char id[7];
    last_id(id);
    result(was, id, "\"code\":\"202\",\"wifi\":\"up\",\"ip\":\"192.168.1.40\",\"ap\":\"off\",\"zone\":\"+01:00\"");
    CHECK(cap_count("Restarting as CT1ABC-9") >= 1, "the 202 names it");

    char w[300];
    snprintf(w, sizeof w, "{\"t\":\"identity\",\"f\":\"CT1ABC-9\",\"ts\":\"2026-09-10_12:02:00\",\"k\":\"%s\",\"sig\":\"KKKK\"}", NEW_NPUB);
    deliver("xprs.identity", row("identity", "CT1ABC-9", "verified", w));
    CHECK(find("CT1ABC-9") < 0 && find(was) >= 0, "the name under another key is somebody else");

    snprintf(w, sizeof w, "{\"t\":\"identity\",\"f\":\"CT1ABC-9\",\"ts\":\"2026-09-10_12:02:00\",\"k\":\"%s\",\"sig\":\"KKKK\"}", npub);
    deliver("xprs.identity", row("identity", "CT1ABC-9", "verified", w));
    CHECK(find("CT1ABC-9") >= 0 && find(was) < 0, "followed by the key it keeps");
    CHECK(dv_eq(g_st[find("CT1ABC-9")].npub, npub), "and the key did not change");

    char tail[200];
    snprintf(tail, sizeof tail, "\"code\":\"200\",\"k\":\"%s\",\"wifi\":\"up\",\"ip\":\"192.168.1.40\"", npub);
    result("CT1ABC-9", id, tail);
    CHECK(cap_count("Transmitting as CT1ABC-9") >= 1, "its 200 closes it");
    CHECK(!subscribed("xprs.identity"), "and identities are nobody's business again");

    cap_clear();
    command("{\"command\":\"open_identity\",\"fields\":{}}");
    CHECK(cap_count("\"field\":\"call\",\"value\":\"CT1ABC-9\"") >= 1, "the panel shows the licence");
    CHECK(cap_count("\"field\":\"call_derived__hidden\",\"value\":false") >= 1, "with the way back");

    /* Back to the derived one; only the 200 arrives. */
    command("{\"command\":\"call_derived\",\"fields\":{\"call\":\"CT1ABC-9\"}}");
    CHECK(strstr(last_aired(), "\"cmd\":\"set\",\"call\":\"derived\"") != 0, "call:derived: %s", last_aired());
    last_id(id);
    result("CT1ABC-9", id, "\"code\":\"202\",\"wifi\":\"up\"");
    result(was, id, tail);
    CHECK(find(was) >= 0 && find("CT1ABC-9") < 0, "followed back by the k: in its answer");

    cap_clear();
    command("{\"command\":\"open_identity\",\"fields\":{}}");
    CHECK(cap_count("\"field\":\"call_derived__hidden\",\"value\":true") >= 1, "no way back from where it is");
}

static void test_stats_from_the_core(void)
{
    /* What the core heard on beacons and service announcements (15.5) is
     * read through hal_xprs_station, and the policy comes back as an
     * observation anybody may ask for (11.9). */
    cap_clear();
    /* The import above is still waiting; the core gives up on it. */
    if (g_st[g_sel].pend_id[0]) status_tx(g_st[g_sel].pend_id, "unanswered");
    snprintf(g_station_json, sizeof g_station_json,
             "{\"call\":\"%s\",\"bearer\":\"ble\",\"bearers\":[\"ble\",\"lan\"],\"rssi\":-71,"
             "\"lastMs\":5,\"agoMs\":12000,\"lastDirectMs\":5,\"packets\":9,\"peers\":4,\"mail\":3,"
             "\"uptime\":\"26h\",\"lifetime\":\"38day\",\"fw\":\"0.4.0\",\"count\":1234,"
             "\"serve\":[\"archive\"],\"hears\":[\"X1WATT\",\"X3MEAV\"],\"sig\":\"verified\"}",
             g_st[g_sel].call);
    int before = g_aired_n;
    char tap[120];
    snprintf(tap, sizeof tap, "{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"%s\"}}", g_st[g_sel].call);
    g_st[g_sel].ask_pol = 0;
    command(tap);
    CHECK(g_aired_n == before + 4, "opening the station asks: policy, mail, what it answers, zdiag (%d)", g_aired_n - before);
    {
        /* The station's earlier figures stay on the screen; a tile it never
         * filled says the ask is out. */
        CHECK(g_st[g_sel].asking, "the screen knows the asks are out: an empty tile reads ...");
    }
    {   /* the answers land, and the screen is redrawn with them */
        char id[7]; last_id(id);
        result(g_st[g_sel].call, id, "\"code\":\"200\",\"fw\":\"0.4.0\",\"uptime\":\"26h\",\"peers\":\"4\",\"zr\":\"sw\",\"zm\":\"60/40/30\",\"zh\":\"3/3\",\"zn\":\"0/0/0/0\",\"zs\":\"0/0/0\",\"zp\":\"ota_1/1\"");
        const char *d = cap_last("\"field\":\"st_diag\"");
        CHECK(d && strstr(d, "\"hint\":\"60 KB memory free, lowest 30 KB\""), "and the figures are on the screen");
        CHECK(d && !strstr(d, "ESP-NOW"), "no ESP-NOW card when it carried nothing");
        CHECK(strstr(kv_dump(), "stx.") != 0, "kept for the next open");
    }
    cap_clear();
    command(tap);
    const char *st = cap_last("\"field\":\"st_station\"");
    CHECK(st && strstr(st, "\"label\":\"Up for\",\"value\":\"26 h\",\"hint\":\"XPRS 0.4.0; 38 days in all; last restart: sw\""), "up, in all, and the last restart, in words: %s", st ? st : "");
    CHECK(st && strstr(st, "\"label\":\"Messages kept\",\"value\":\"1,234\",\"hint\":\"3 messages waiting for their people\""), "what it keeps, mail with it");
    CHECK(st && strstr(st, "\"label\":\"Heard over\",\"value\":\"BLE\",\"hint\":\"-71 dBm, 12 s ago; lanes: ble, lan\""),
          "how it is heard, how strong, how lately, on which lanes: %s", st ? st : "");
    CHECK(st && strstr(st, "\"label\":\"Reaches\",\"value\":\"4\",\"unit\":\"stations\",\"hint\":\"X1WATT, X3MEAV and 1 more\""), "whom it reaches, by name");
    {
        const char *r = cap_last("\"field\":\"reaches\"");
        CHECK(r && strstr(r, "\"title\":\"Reaches 4 stations\"") && strstr(r, "\"id\":\"X1WATT\"")
              && strstr(r, "\"id\":\"X3MEAV\""), "who it reaches, each a row, the true count as the title: %s", r ? r : "-");
        CHECK(st && !strstr(st, "has room"), "no card that says only \"has room\"");
    }
    CHECK(cap_count("\"ui.screen.open\",\"name\":\"Station\"") == 1, "the one Station screen opens");
    {   /* close the open's zdiag so Refresh may send */
        char id[7]; last_id(id);
        result(g_st[g_sel].call, id, "\"code\":\"200\",\"fw\":\"0.4.0\",\"uptime\":\"26h\",\"peers\":\"4\",\"zr\":\"sw\",\"zm\":\"60/40/30\",\"zh\":\"3/3\",\"zn\":\"0/0/0/0\",\"zs\":\"0/0/0\",\"zp\":\"ota_1/1\"");
    }

    int aired = g_aired_n;
    command("{\"command\":\"stats\",\"fields\":{}}");
    CHECK(g_aired_n == aired + 3, "Refresh asks policy, mail and zdiag: %d", g_aired_n - aired);
    CHECK(strstr(g_aired[aired], "\"q\":\"policy\"") && strstr(g_aired[aired], "\"t\":\"request\""), "q:policy is a request: %s", g_aired[aired]);
    CHECK(strstr(g_aired[aired + 1], "\"q\":\"mail\"") != 0, "then q:mail");
    CHECK(subscribed("xprs.observation"), "observations are heard while the ask is out");
    char w[300];
    snprintf(w, sizeof w, "{\"t\":\"observation\",\"f\":\"%s\",\"d\":\"X1ME77\",\"s\":\"policy\",\"owner\":\"X1ME77\",\"use\":\"all\",\"first\":\"none\",\"serve\":\"archive\",\"ts\":\"2026-09-10_12:05:00\",\"sig\":\"KKKK\"}",
             g_st[g_sel].call);
    deliver("xprs.observation", row_to("observation", g_st[g_sel].call, "verified", 1, w));
    const char *po = cap_last("\"field\":\"st_policy\"");
    CHECK(po && strstr(po, "\"label\":\"Administrators\",\"value\":\"X1ME77\"")
          && strstr(po, "\"label\":\"Keeps their messages\",\"value\":\"yes, it keeps an archive\"")
          && strstr(po, "\"label\":\"May send through it\",\"value\":\"anybody\""),
          "the policy, in words: %s", po ? po : "-");
    CHECK(cap_count("\"field\":\"room_stop__hidden\",\"value\":false") >= 1, "its owner may stop it taking new people");
    {
        int a0 = g_aired_n;
        char id0[7]; last_id(id0);
        result(g_st[g_sel].call, id0, "\"code\":\"200\",\"fw\":\"0.4.0\",\"uptime\":\"26h\",\"peers\":\"4\",\"zr\":\"sw\",\"zm\":\"60/40/30\",\"zh\":\"3/3\",\"zn\":\"0/0/0/0\",\"zs\":\"0/0/0\",\"zp\":\"ota_1/1\"");
        command("{\"command\":\"room_stop\",\"fields\":{}}");
        CHECK(g_aired_n == a0 + 1 && strstr(last_aired(), "\"cmd\":\"set\",\"room\":\"no\""), "room:no, a policy key: %s", last_aired());
        char id1[7]; last_id(id1);
        cap_clear();
        result(g_st[g_sel].call, id1, "\"code\":\"200\",\"owner\":\"X1ME77\",\"use\":\"all\",\"first\":\"none\",\"serve\":\"archive\",\"room\":\"no\"");
        const char *t = cap_last("\"field\":\"st_station\"");
        CHECK(t && strstr(t, "\"label\":\"Room\",\"value\":\"full\""), "the station says it, and the card shows it: %s", t ? t : "-");
        CHECK(cap_count("\"field\":\"room_take__hidden\",\"value\":false") >= 1, "and offers to take people again");
        command("{\"command\":\"room_take\",\"fields\":{}}");
        last_id(id1);
        result(g_st[g_sel].call, id1, "\"code\":\"200\",\"owner\":\"X1ME77\",\"use\":\"all\",\"first\":\"none\",\"serve\":\"archive\",\"room\":\"yes\"");
    }
    CHECK(!subscribed("xprs.observation"), "and observations are let go");
    snprintf(w, sizeof w, "{\"t\":\"observation\",\"f\":\"%s\",\"d\":\"X1ME77\",\"s\":\"mail\",\"mail\":\"7\",\"ts\":\"2026-09-10_12:05:01\",\"sig\":\"KKKK\"}", g_st[g_sel].call);
    deliver("xprs.observation", row_to("observation", g_st[g_sel].call, "verified", 1, w));
    st = cap_last("\"field\":\"st_station\"");
    CHECK(st && strstr(st, "3 messages waiting"), "the core's mail count stands while it has one");
    char id[7];
    last_id(id);
    result(g_st[g_sel].call, id, "\"code\":\"200\",\"fw\":\"0.4.0\",\"uptime\":\"26h\",\"peers\":\"4\",\"zr\":\"sw\",\"zm\":\"60/40/30\",\"zh\":\"3/3\",\"zn\":\"0/0/0/0\",\"zs\":\"0/0/0\",\"zp\":\"ota_1/1\"");
    CHECK(cap_count("\"field\":\"crash__hidden\",\"value\":true") >= 1, "no crash, no crash button");
    g_station_json[0] = 0;
}

static void test_somebody_elses_station(void)
{
    /* A station that answers a policy ask naming another owner is theirs:
     * listed under Others, with nothing but Stats and Answers offered. And
     * opening a station that the core can hear is what asks. */
    cap_clear();
    snprintf(g_station_json, sizeof g_station_json, "{\"call\":\"X3XYZ1\",\"bearer\":\"ble\",\"rssi\":-60,\"agoMs\":5000}");
    char mine[12];
    snprintf(mine, sizeof mine, "%s", g_st[g_sel].call);   /* renamed by the rekeys above */
    ask_owner("verified", "X3XYZ1", "npub1xyz1qpzry9x8gf2tvdw0s3jn54khce6mua7lqpzry9x8gf2tvdw0s3jnqp");
    char tap[200];
    snprintf(tap, sizeof tap, "{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"X3XYZ1\"}}");
    int aired = g_aired_n;
    command(tap);
    CHECK(g_aired_n == aired + 2 && strstr(g_aired[aired], "\"q\":\"policy\""), "opening it asks whose it is");
    g_station_json[0] = 0;
    deliver("xprs.observation", row_to("observation", "X3XYZ1", "verified", 1,
            "{\"t\":\"observation\",\"f\":\"X3XYZ1\",\"d\":\"X1ME77\",\"s\":\"policy\",\"owner\":\"X1OTHER\",\"use\":\"listed\",\"first\":\"none\",\"serve\":\"relay\",\"ts\":\"2026-09-10_12:06:00\",\"sig\":\"KKKK\"}"));
    CHECK(cap_last("\"title\":\"Other stations nearby\"") != 0, "listed under Other stations nearby");
    CHECK(cap_count("X1OTHER") >= 1, "its owner is named");
    CHECK(cap_count("Somebody else's") == 0, "with no banner to say it");
    CHECK(cap_count("\"field\":\"claim__hidden\",\"value\":true") >= 1, "no Claim");
    CHECK(cap_count("\"field\":\"open_wifi__hidden\",\"value\":true") >= 1, "no WiFi");
    command("{\"command\":\"forget\",\"fields\":{}}");
    CHECK(find("X3XYZ1") < 0, "forgotten on request");
    CHECK(cap_count("\"type\":\"ui.screen.close\"") >= 1, "and its screen closes");
    snprintf(tap, sizeof tap, "{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"%s\"}}", mine);
    command(tap);
    CHECK(g_sel >= 0 && strcmp(g_st[g_sel].call, mine) == 0, "back to our own station");
}

static void test_open_network_clears_the_box(void)
{
    cap_clear();
    g_sealed_n = 0;
    command("{\"command\":\"wifi_apply\",\"fields\":{\"ssid\":\"Cafe\",\"wifi_pass\":\"\"}}");
    CHECK(strncmp(g_sealed_plain[g_sealed_n - 1], "cmd:set\nssid:Cafe\nwifi:join", 27) == 0, "an open network joins by name: %s / %s",
          g_sealed_plain[g_sealed_n - 1], cap_last("ui.log.append") ? cap_last("ui.log.append") : "-");
    CHECK(cap_count("\"field\":\"wifi_pass\",\"value\":\"\"") == 1, "the password box is cleared either way");
    char id[7];
    last_id(id);
    result(g_st[g_sel].call, id, "\"code\":\"200\",\"wifi\":\"up\",\"ip\":\"10.0.0.9\",\"ap\":\"on\",\"zone\":\"auto\"");
    CHECK(cap_count("On the network at 10.0.0.9") >= 1, "and it joins");
}

static void test_reset_station_starts_over(void)
{
    int i = g_sel;
    cap_clear();
    char w[300];
    snprintf(w, sizeof w, "{\"t\":\"request\",\"f\":\"%s\",\"q\":\"owner\",\"scope\":\"local\",\"ts\":\"2026-09-10_13:00:00\",\"k\":\"%s\",\"sig\":\"KKKK\"}",
             g_st[i].call, g_st[i].npub);
    deliver("xprs.request", row("request", g_st[i].call, "verified", w));
    CHECK(!g_st[i].mine && g_st[i].unowned, "back to waiting for an owner");
    CHECK(!g_st[i].nick[0] && !g_st[i].fw[0], "and nothing stale kept");
}

static void test_import_is_sealed(void)
{
    g_sealed_n = 0;
    cap_clear();
    command("{\"command\":\"identity_apply\",\"fields\":{\"identity\":\"import\",\"nsec\":"
            "\"nsec1qqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqqq\"}}");
    CHECK(g_sealed_n == 1 && strncmp(g_sealed_plain[0], "cmd:set\nnsec:nsec1", 18) == 0, "sealed");
    CHECK(!strstr(last_aired(), "nsec1"), "never on the air in the clear");
    CHECK(is_json(last_aired()) && x_fits(last_aired()), "fits: %s", last_aired());
    CHECK(cap_count("\"field\":\"nsec\",\"value\":\"\"") == 1, "the field is cleared");
}

static void test_refusal_words(void)
{
    cap_clear();
    char id[7];
    last_id(id);
    command("{\"command\":\"stats\",\"fields\":{}}");
    last_id(id);
    result(g_st[g_sel].call, id, "\"code\":\"403\",\"sig\":\"KKKK\",\"m\":\"not the owner\"");
    CHECK(cap_count("Refused: not the owner") >= 1, "a 403 in its own words: %s",
          cap_last("ui.log.append") ? cap_last("ui.log.append") : "-");
}

/* ── Flashing over USB ────────────────────────────────────────────────── */
extern char g_flash_json[12288];
extern char g_flash_calls[16][160];
extern int g_flash_calln;
extern int g_flash_rc;

#define DEVS "\"devices\":[{\"id\":\"/dev/ttyACM1\",\"port\":\"/dev/ttyACM1\",\"product\":\"USB JTAG/serial debug unit\"," \
    "\"vid\":12346,\"pid\":4097,\"permitted\":true,\"nativeUsb\":true}," \
    "{\"id\":\"/dev/ttyUSB0\",\"port\":\"/dev/ttyUSB0\",\"product\":\"CP2102\",\"vid\":4292,\"pid\":60000," \
    "\"permitted\":false,\"nativeUsb\":false}]"
#define BOARDS(TDONGLE_LOCAL, TDONGLE_BYTES) "\"boards\":[{\"id\":\"tdeck\",\"name\":\"T-Deck\",\"family\":\"esp32s3\",\"flashMb\":16,\"port\":\"native-usb\"," \
    "\"version\":\"0.4.0\",\"flashable\":true,\"local\":\"\",\"localBytes\":0,\"photo\":\"https://x/tdeck.jpg\"}," \
    "{\"id\":\"tdongle-s3\",\"name\":\"T-Dongle-S3\",\"family\":\"esp32s3\",\"flashMb\":16,\"port\":\"native-usb\"," \
    "\"version\":\"0.4.0\",\"flashable\":true,\"local\":\"" TDONGLE_LOCAL "\",\"localBytes\":" TDONGLE_BYTES ",\"photo\":\"https://x/tdongle.jpg\"}," \
    "{\"id\":\"sensecap-p1-pro\",\"name\":\"P1\",\"family\":\"nrf52\",\"flashMb\":1,\"port\":\"uf2\"," \
    "\"version\":\"0.1.0\",\"flashable\":false,\"local\":\"\",\"localBytes\":0,\"photo\":\"https://x/p1.jpg\"}]"
#define PROBED "\"device\":{\"id\":\"/dev/ttyACM1\",\"chip\":\"esp32s3\",\"chipLabel\":\"ESP32-S3\",\"flashBytes\":16777216," \
    "\"runs\":\"tdongle_xprs\",\"runsVersion\":\"0.4.0\",\"suggested\":\"tdongle-s3\",\"likely\":\"tdongle-s3 tdeck\"}"
#define PROBED_TWO "\"device\":{\"id\":\"/dev/ttyACM1\",\"chip\":\"esp32s3\",\"chipLabel\":\"ESP32-S3\",\"flashBytes\":16777216," \
    "\"runs\":\"\",\"runsVersion\":\"\",\"suggested\":\"\",\"likely\":\"tdeck tdongle-s3\"}"

static const char *FLASH_IDLE =
    "{\"phase\":\"idle\",\"busy\":false,\"message\":\"\",\"error\":\"\",\"supported\":true," DEVS "," BOARDS("", "0") ","
    "\"device\":{},\"board\":\"\",\"part\":\"\",\"partIndex\":0,\"partCount\":0,\"done\":0,\"total\":0}";

static void flash_state(const char *json) { snprintf(g_flash_json, sizeof g_flash_json, "%s", json); }
static void flash_event(void) { event_push("core.flash", "{\"topic\":\"core.flash\",\"rev\":1}"); module_tick(); }

static void test_flash_tab_lists_the_cable(void)
{
    cap_clear();
    g_flash_calln = 0;
    flash_state(FLASH_IDLE);
    inbox_set("{\"command\":\"flash_refresh\",\"fields\":{}}");
    module_handle_event();
    CHECK(g_flash_calln == 1 && !strcmp(g_flash_calls[0], "scan"), "Refresh asks the core to scan");
    CHECK(subscribed("core.flash"), "and listens for what it finds");
    const char *list = cap_last("\"field\":\"devices\"");
    CHECK(list && strstr(list, "{\"title\":\"Connected by cable\",\"collapsed\":false,\"items\":[{\"id\":\"/dev/ttyACM1\""), "the cable leads the one list: %s", list ? list : "");
    CHECK(list && strstr(list, "\"id\":\"/dev/ttyACM1\",\"title\":\"ESP32 board\",\"subtitle\":\"Tap to see what it is\",\"tags\":[\"USB ttyACM1\"],\"icon\":\"usb\""),
          "a board on the cable says what it is and what a tap does: %s", list ? list : "");
    CHECK(list && strstr(list, "\"title\":\"Board on a USB adapter\"") && strstr(list, "\"asks first\""), "a board behind an adapter, which asks first, says so");
    CHECK(list && !strstr(list, "T-Deck"), "the list shows boards on the cable, not the catalogue");
    CHECK(list && !strstr(list, "Install XPRS on a new board"), "no how-to row while a board is plugged in");
}

static void test_device_is_identified_and_the_match_is_chosen(void)
{
    cap_clear();
    g_flash_calln = 0;
    flash_state(FLASH_IDLE);
    inbox_set("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"/dev/ttyACM1\"}}");
    module_handle_event();
    const char *open = cap_last("ui.screen.open");
    CHECK(open && strstr(open, "\"name\":\"Flash\"") && strstr(open, "Board on the cable"), "tapping a board opens the Flash panel: %s", open ? open : "");
    CHECK(g_flash_calln == 1 && !strcmp(g_flash_calls[0], "probe /dev/ttyACM1"), "opening a device identifies it: %s", g_flash_calls[0]);
    const char *now = cap_last("\"field\":\"dev_now\"");
    CHECK(now && strstr(now, "Identifying the board"), "the Now line says so: %s", now ? now : "");
    CHECK(cap_last("\"field\":\"flash_write__hidden\",\"value\":true"), "Flash hidden until there is a firmware");
    CHECK(cap_last("\"field\":\"flash_choose__hidden\",\"value\":false"), "Choose the board offered");
    CHECK(cap_last("\"field\":\"fl_advanced__hidden\",\"value\":true"), "under Advanced options, folded away");

    /* The core answers: an S3 running the dongle's own image. One match, so
     * it is chosen and fetched without a tap. */
    char st[4096];
    snprintf(st, sizeof st, "{\"phase\":\"idle\",\"busy\":false,\"message\":\"Looks like a T-Dongle-S3\",\"error\":\"\",\"supported\":true,"
             DEVS "," BOARDS("", "0") "," PROBED ",\"board\":\"\",\"part\":\"\",\"partIndex\":0,\"partCount\":0,\"done\":0,\"total\":0}");
    flash_state(st);
    cap_clear();
    g_flash_calln = 0;
    flash_event();
    CHECK(g_flash_calln == 1 && !strcmp(g_flash_calls[0], "fetch tdongle-s3"), "the match is downloaded on its own: %s", g_flash_calln ? g_flash_calls[0] : "");
    const char *info = cap_last("\"field\":\"fl_info\"");
    CHECK(info && strstr(info, "\"label\":\"Board\",\"value\":\"T-Dongle-S3\""), "the board, named: %s", info ? info : "");
    CHECK(info && strstr(info, "\"label\":\"Chip\",\"value\":\"ESP32-S3, 16 MB\""), "chip and flash size");
    CHECK(info && strstr(info, "\"label\":\"Runs now\",\"value\":\"XPRS 0.4.0\""), "what runs there, in words");
    CHECK(info && strstr(info, "\"value\":\"XPRS 0.4.0"), "what will be installed");
    CHECK(info && strstr(info, "\"label\":\"Cable\",\"value\":\"ttyACM1\""), "and the port");
    CHECK(cap_last("\"field\":\"fl_pic\",\"value\":\"https://x/tdongle.jpg\""), "its picture, from the website");
    const char *l = cap_last("\"field\":\"devices\"");
    CHECK(l && strstr(l, "\"title\":\"T-Dongle-S3\",\"subtitle\":\"XPRS 0.4.0\"") && strstr(l, "\"picture\":\"https://x/tdongle.jpg\""),
          "the list's row now says what it is, with its picture: %s", l ? l : "");

    /* Downloaded: Flash is offered and the line says so. */
    snprintf(st, sizeof st, "{\"phase\":\"idle\",\"busy\":false,\"message\":\"T-Dongle-S3 0.4.0 downloaded\",\"error\":\"\",\"supported\":true,"
             DEVS "," BOARDS("0.4.0", "1498736") "," PROBED ",\"board\":\"tdongle-s3\",\"part\":\"\",\"partIndex\":0,\"partCount\":0,\"done\":0,\"total\":0}");
    flash_state(st);
    cap_clear();
    g_flash_calln = 0;
    flash_event();
    CHECK(g_flash_calln <= 1 && (g_flash_calln == 0 || strcmp(g_flash_calls[0], "fetch tdongle-s3")),
          "nothing more asked for this board once it is here: %s", g_flash_calln ? g_flash_calls[0] : "");
    now = cap_last("\"field\":\"dev_now\"");
    CHECK(now && strstr(now, "It runs the newest XPRS (0.4.0)"), "the Now line: %s", now ? now : "");
    CHECK(cap_last("\"field\":\"flash_reinstall__label\",\"value\":\"Reinstall XPRS 0.4.0\""),
          "the button says what it will do: it already runs the newest");
    info = cap_last("\"field\":\"fl_info\"");
    CHECK(info && strstr(info, "\"label\":\"Newest\",\"value\":\"XPRS 0.4.0, downloaded\""), "the panel says downloaded: %s", info ? info : "");
    CHECK(cap_last("\"field\":\"dev_hub__hidden\",\"value\":true"), "no progress bar with nothing in progress");
    CHECK(cap_last("\"field\":\"flash_write__hidden\",\"value\":true"), "nothing to install in front: it is up to date");
    CHECK(cap_last("\"field\":\"flash_reinstall__hidden\",\"value\":false"), "Reinstall offered under Advanced");
    CHECK(cap_last("\"field\":\"fl_save__hidden\",\"value\":false"), "and its settings can be saved over the cable");

    /* A catalogue a release left behind (it names 0.4.0, the image's own
     * manifest said 0.6.0): what is downloaded is still flashed, not waited
     * for, and not downloaded again. */
    snprintf(st, sizeof st, "{\"phase\":\"idle\",\"busy\":false,\"message\":\"T-Dongle-S3 0.6.0 downloaded\",\"error\":\"\",\"supported\":true,"
             DEVS "," BOARDS("0.6.0", "1498736") "," PROBED ",\"board\":\"tdongle-s3\",\"part\":\"\",\"partIndex\":0,\"partCount\":0,\"done\":0,\"total\":0}");
    flash_state(st);
    cap_clear();
    g_flash_calln = 0;
    flash_event();
    CHECK(g_flash_calln == 0, "a catalogue behind the download fetches nothing again");
    info = cap_last("\"field\":\"fl_info\"");
    CHECK(info && strstr(info, "\"label\":\"Installs\",\"value\":\"XPRS 0.6.0, downloaded\""), "the panel names what was downloaded: %s", info ? info : "");
    CHECK(cap_last("\"field\":\"flash_write__hidden\",\"value\":false"), "and Update is in front");
    CHECK(cap_last("\"field\":\"flash_write__label\",\"value\":\"Update to 0.6.0\""), "named Update");
}

/* A firmware picked while the core was still identifying the chip is
 * downloaded once the core is free, instead of waiting forever. */
static void test_pick_while_busy_is_fetched_later(void)
{
    int was = g_prefetch;
    g_prefetch = 0;                      /* the downloads in the background have their own test */
    char st[4096];
    snprintf(st, sizeof st, "{\"phase\":\"probing\",\"busy\":true,\"message\":\"Waiting for the board...\",\"error\":\"\",\"supported\":true,"
             DEVS "," BOARDS("", "0") "," PROBED_TWO ",\"board\":\"\",\"part\":\"\",\"partIndex\":0,\"partCount\":0,\"done\":0,\"total\":0}");
    flash_state(st);
    g_flash_rc = 0;                      /* the core refuses: busy */
    cap_clear();
    g_flash_calln = 0;
    inbox_set("{\"command\":\"flash_pick_tap\",\"fields\":{\"flash_pick_id\":\"tdeck\"}}");
    module_handle_event();
    g_flash_rc = 1;
    snprintf(st, sizeof st, "{\"phase\":\"idle\",\"busy\":false,\"message\":\"\",\"error\":\"\",\"supported\":true,"
             DEVS "," BOARDS("", "0") "," PROBED_TWO ",\"board\":\"\",\"part\":\"\",\"partIndex\":0,\"partCount\":0,\"done\":0,\"total\":0}");
    flash_state(st);
    cap_clear();
    g_flash_calln = 0;
    flash_event();
    CHECK(g_flash_calln == 1 && !strcmp(g_flash_calls[0], "fetch tdeck"), "the pick is fetched once the core is free: %s", g_flash_calln ? g_flash_calls[0] : "");
    cap_clear();
    g_flash_calln = 0;
    flash_event();
    CHECK(g_flash_calln == 0, "and only once");
    g_prefetch = was;
}

static void test_flash_writes_and_reports(void)
{
    /* Continues with the device identified and the firmware downloaded. */
    cap_clear();
    g_flash_calln = 0;
    command("{\"command\":\"fl_wipe\",\"fields\":{\"wipe\":true}}");
    const char *in = cap_last("\"field\":\"fl_info\"");
    CHECK(in && strstr(in, "\"label\":\"Settings\",\"value\":\"erased on the next install: key, owner and WiFi\""), "the panel says what Erase will do: %s", in ? in : "");
    g_flash_calln = 0;
    inbox_set("{\"command\":\"flash_write\",\"fields\":{\"wipe\":true}}");
    module_handle_event();
    CHECK(g_flash_calln == 1 && !strcmp(g_flash_calls[0], "setup /dev/ttyACM1 {\"set\":{},\"install\":\"tdongle-s3\",\"wipe\":true}"), "Install writes that board to that device, wiped: %s", g_flash_calls[0]);
    CHECK(cap_count("settings wiped") >= 1, "and says so in the log");

    char st[4096];
    snprintf(st, sizeof st, "{\"phase\":\"writing\",\"busy\":true,\"message\":\"Writing firmware.bin (1440 KB)...\",\"error\":\"\",\"supported\":true,"
             DEVS "," BOARDS("0.4.0", "1498736") "," PROBED ",\"board\":\"tdongle-s3\",\"part\":\"firmware.bin\",\"partIndex\":3,\"partCount\":3,\"done\":1000000,\"total\":1474736}");
    flash_state(st);
    cap_clear();
    flash_event();
    const char *tiles = cap_last("\"field\":\"dev_hub\"");
    CHECK(tiles && strstr(tiles, "\"label\":\"Installing\",\"value\":\"67\",\"unit\":\"%\",\"hint\":\"firmware.bin, part 3 of 3\",\"progress\":0.67,\"wide\":true"),
          "a progress bar, in percent, with the part: %s", tiles ? tiles : "");
    CHECK(cap_last("\"field\":\"dev_hub__hidden\",\"value\":false"), "shown while it works");
    CHECK(cap_last("\"field\":\"flash_write__hidden\",\"value\":true"), "Flash hidden while writing");
    CHECK(cap_last("\"field\":\"flash_choose__hidden\",\"value\":true"), "Choose hidden while writing");
    CHECK(cap_last("\"field\":\"flash_cancel__hidden\",\"value\":false"), "Stop offered");
    const char *hub = cap_last("\"field\":\"dev_now\"");
    CHECK(hub && strstr(hub, "Writing firmware.bin (1440 KB)..."), "the Now line follows the core: %s", hub ? hub : "");

    snprintf(st, sizeof st, "{\"phase\":\"done\",\"busy\":false,\"message\":\"T-Dongle-S3 0.4.0 written and verified. It is restarting.\",\"error\":\"\",\"supported\":true,"
             "\"devices\":[]," BOARDS("0.4.0", "1498736") "," PROBED ",\"board\":\"tdongle-s3\",\"part\":\"firmware.bin\",\"partIndex\":3,\"partCount\":3,\"done\":1474736,\"total\":1474736}");
    flash_state(st);
    cap_clear();
    flash_event();
    const char *now = cap_last("\"field\":\"dev_now\"");
    CHECK(now && strstr(now, "written and verified"), "done is the line, before anything else: %s", now ? now : "");
    CHECK(cap_last("\"field\":\"flash_cancel__hidden\",\"value\":true"), "Stop put away");
    hub = cap_last("\"field\":\"devices\"");
    CHECK(hub && strstr(hub, "Install XPRS on a new board"), "the restarting board left the cable list: %s", hub ? hub : "");

    snprintf(st, sizeof st, "{\"phase\":\"failed\",\"busy\":false,\"message\":\"Writing firmware.bin\",\"error\":\"firmware.bin at 0x20000 did not verify\",\"supported\":true,"
             DEVS "," BOARDS("0.4.0", "1498736") "," PROBED ",\"board\":\"tdongle-s3\",\"part\":\"\",\"partIndex\":0,\"partCount\":0,\"done\":0,\"total\":0}");
    flash_state(st);
    cap_clear();
    flash_event();
    now = cap_last("\"field\":\"dev_now\"");
    CHECK(now && strstr(now, "did not verify"), "the error is the line: %s", now ? now : "");
    CHECK(cap_last("\"field\":\"flash_write__hidden\",\"value\":false") || cap_last("\"field\":\"flash_reinstall__hidden\",\"value\":false"), "and Install is offered again, to retry");

    cap_clear();
    g_flash_calln = 0;
    inbox_set("{\"command\":\"flash_cancel\",\"fields\":{}}");
    module_handle_event();
    CHECK(g_flash_calln == 1 && !strcmp(g_flash_calls[0], "cancel"), "Stop cancels");
}

static void test_flash_claims_over_the_cable(void)
{
    /* The core wrote the owner on the board's console after the image
     * (XPRS.md 11.9): the station is on the list as ours at once, once per
     * claim, and a failed claim adds nothing. */
    char st[4096];
    snprintf(st, sizeof st, "{\"phase\":\"done\",\"busy\":false,\"message\":\"C3 written and verified. X3CABL is now yours (X1ME77), set over the cable.\",\"error\":\"\",\"supported\":true,"
             "\"claim\":{\"station\":\"X3CABL\",\"ok\":true,\"already\":false,\"why\":\"\",\"owner\":\"X1ME77\",\"seq\":1},"
             "\"devices\":[]," BOARDS("0.4.0", "1498736") "," PROBED ",\"board\":\"tdongle-s3\",\"part\":\"\",\"partIndex\":0,\"partCount\":0,\"done\":0,\"total\":0}");
    flash_state(st);
    cap_clear();
    flash_event();
    int i = find("X3CABL");
    CHECK(i >= 0 && g_st[i].mine && !g_st[i].unowned, "the claimed board is listed as ours");
    CHECK(i >= 0 && !strcmp(g_st[i].pol_owner, "X1ME77"), "owned by this profile");
    CHECK(cap_count("Made yours over the USB cable") == 1, "and the log says how");
    const char *list = cap_last("\"field\":\"devices\"");
    CHECK(list && strstr(list, "{\"title\":\"Your stations\",\"collapsed\":false,\"items\":[{\"id\":\"X3CABL\""),
          "the list is redrawn with it under Your stations: %s", list ? list : "");
    CHECK(strstr(kv_dump(), "fl.X3CABL=") != 0, "when it was installed here is kept, for Installed N days ago");
    flash_event();
    CHECK(cap_count("Made yours over the USB cable") == 1, "once per claim, however often the state is read");

    snprintf(st, sizeof st, "{\"phase\":\"done\",\"busy\":false,\"message\":\"written\",\"error\":\"\",\"supported\":true,"
             "\"claim\":{\"station\":\"X3FAIL\",\"ok\":false,\"already\":false,\"why\":\"the board did not answer on its console\",\"owner\":\"X1ME77\",\"seq\":2},"
             "\"devices\":[]," BOARDS("0.4.0", "1498736") "," PROBED ",\"board\":\"tdongle-s3\",\"part\":\"\",\"partIndex\":0,\"partCount\":0,\"done\":0,\"total\":0}");
    flash_state(st);
    flash_event();
    CHECK(find("X3FAIL") < 0, "a claim that did not take adds nothing: it will ask to be claimed");
    command("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"X3CABL\"}}");
    command("{\"command\":\"forget\",\"fields\":{}}");
}

static void test_two_boards_fit_and_the_picture_picker(void)
{
    /* A fresh device: the probe says an S3 with nothing known on it and two
     * boards that fit. Nothing is chosen for the person. */
    cap_clear();
    g_flash_calln = 0;
    char st[4096];
    flash_state(FLASH_IDLE);
    inbox_set("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"/dev/ttyUSB0\"}}");
    module_handle_event();
    cap_clear();
    g_flash_calln = 0;
    inbox_set("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"/dev/ttyACM1\"}}");
    module_handle_event();
    CHECK(g_flash_calln == 1 && !strcmp(g_flash_calls[0], "probe /dev/ttyACM1"), "a device tapped after another is identified");
    snprintf(st, sizeof st, "{\"phase\":\"idle\",\"busy\":false,\"message\":\"2 boards fit\",\"error\":\"\",\"supported\":true,"
             DEVS "," BOARDS("", "0") "," PROBED_TWO ",\"board\":\"\",\"part\":\"\",\"partIndex\":0,\"partCount\":0,\"done\":0,\"total\":0}");
    flash_state(st);
    cap_clear();
    g_flash_calln = 0;
    flash_event();
    CHECK(!g_board[0], "two fits: nothing chosen for the person");
    for (int k = 0; k < g_flash_calln; k++)
        CHECK(strncmp(g_flash_calls[k], "fetch ", 6) == 0, "only a download in the background: %s", g_flash_calls[k]);
    const char *now = cap_last("\"field\":\"dev_now\"");
    CHECK(now && strstr(now, "Several boards use this chip. Open Advanced options"), "the Now line says to choose: %s", now ? now : "");
    CHECK(cap_last("\"field\":\"flash_write__hidden\",\"value\":true"), "Flash hidden with nothing chosen");

    /* The picker: pictures, the fitting boards first. */
    cap_clear();
    inbox_set("{\"command\":\"flash_choose\",\"fields\":{}}");
    module_handle_event();
    const char *open = cap_last("ui.screen.open");
    CHECK(open && strstr(open, "\"name\":\"Firmware\""), "the Firmware screen opens");
    const char *pick = cap_last("\"field\":\"flash_pick\"");
    CHECK(pick && strstr(pick, "\"title\":\"Fits this board\",\"items\":[{\"id\":\"tdeck\""), "the fitting boards lead: %s", pick ? pick : "");
    CHECK(pick && strstr(pick, "\"picture\":\"https://x/tdeck.jpg\""), "each with its picture from the website");
    CHECK(pick && strstr(pick, "\"title\":\"All boards\",\"items\":[{\"id\":\"sensecap-p1-pro\"") && strstr(pick, "\"not over USB\"") && strstr(pick, "\"dim\":true"),
          "the rest follow, a uf2 board dim and marked");

    /* Picking one chooses it, fetches it and goes back. */
    cap_clear();
    g_flash_calln = 0;
    inbox_set("{\"command\":\"flash_pick_tap\",\"fields\":{\"flash_pick_id\":\"tdeck\"}}");
    module_handle_event();
    CHECK(g_flash_calln == 1 && !strcmp(g_flash_calls[0], "fetch tdeck"), "the pick is downloaded: %s", g_flash_calln ? g_flash_calls[0] : "");
    open = cap_last("ui.screen.open");
    CHECK(open && strstr(open, "\"name\":\"Flash\"") && strstr(open, "T-Deck"), "and the Flash panel comes back, named after it: %s", open ? open : "");
    const char *tiles = cap_last("\"field\":\"fl_info\"");
    CHECK(tiles && strstr(tiles, "\"label\":\"Board\",\"value\":\"T-Deck\""), "the panel names it: %s", tiles ? tiles : "");
    pick = cap_last("\"field\":\"flash_pick\"");
    CHECK(pick && strstr(pick, "\"id\":\"tdeck\"") && strstr(pick, "\"chosen\""), "the picker marks the choice");
    now = cap_last("\"field\":\"dev_now\"");
    CHECK(now && strstr(now, "Downloading"), "and the Next line waits for the download: %s", now ? now : "");
}

static void test_flash_refusals(void)
{
    cap_clear();
    g_flash_calln = 0;
    g_flash_rc = 0;
    flash_state(FLASH_IDLE);
    inbox_set("{\"command\":\"flash_identify\",\"fields\":{}}");
    module_handle_event();
    CHECK(cap_count("Busy, wait") >= 1, "a probe the core refused is said");
    g_flash_rc = 1;
    g_dev[0] = 0;
    g_board[0] = 0;
    cap_clear();
    inbox_set("{\"command\":\"flash_write\",\"fields\":{\"wipe\":false}}");
    module_handle_event();
    CHECK(cap_count("Choose the board first") >= 1, "no board, no write");
    CHECK(g_flash_calln == 1, "and the core was not asked");
    flash_state("{\"phase\":\"idle\",\"busy\":false,\"message\":\"\",\"error\":\"\",\"supported\":false,\"devices\":[],\"boards\":[],\"device\":{},\"board\":\"\"}");
    cap_clear();
    flash_event();
    const char *hub = cap_last("\"field\":\"devices\"");
    CHECK(hub && strstr(hub, "This device cannot flash over USB"), "a platform without USB says so: %s", hub ? hub : "");
}


static void test_owned_station_is_found(void)
{
    /* A station owned by cable never asks to be claimed, so it is found by
     * asking the stations in earshot whose they are: kept when the answer
     * names this phone, dropped (and not asked again) when it names
     * somebody else, and never asked when it was heard only earlier. Its
     * key comes from the core, and the WiFi is sealed to it. */
    static const char *OWN_NPUB = "npub1own1qpzry9x8gf2tvdw0s3jn54khce6mua7lqpzry9x8gf2tvdw0s3jnqp";
    char before[12];
    snprintf(before, sizeof before, "%s", g_sel >= 0 ? g_st[g_sel].call : "");
    cap_clear();
    snprintf(g_stations_json, sizeof g_stations_json,
        "[{\"title\":\"Heard over the air (4)\",\"items\":["
        /* the row as the core really writes it: an object (`heard`) inside,
         * before `kind`, which the first parser stopped at */
        "{\"id\":\"X3OWN1\",\"title\":\"X3OWN1\",\"subtitle\":\"BLE\",\"tags\":[\"5s\",\"BLE\"],\"heard\":{\"ble\":5,\"lan\":12},\"rssi\":-60,\"kind\":\"station\"},"
        "{\"id\":\"X3THEM\",\"title\":\"X3THEM\",\"subtitle\":\"LAN\",\"tags\":[\"9s\",\"LAN\"],\"kind\":\"station\"},"
        "{\"id\":\"X1ME77\",\"title\":\"X1ME77\",\"subtitle\":\"BLE\",\"tags\":[],\"kind\":\"user\"},"
        "{\"id\":\"X1PAL2\",\"title\":\"X1PAL2\",\"subtitle\":\"BLE\",\"tags\":[],\"kind\":\"user\"}]},"
        "{\"title\":\"Heard this hour (1)\",\"items\":["
        "{\"id\":\"X3LATE\",\"title\":\"X3LATE\",\"subtitle\":\"BLE\",\"tags\":[],\"kind\":\"station\"}]}]");
    int aired = g_aired_n;
    command("{\"command\":\"refresh\",\"fields\":{}}");
    int own = 0, them = 0, late = 0, user = 0;
    for (int i = aired; i < g_aired_n; i++) {
        if (!strstr(g_aired[i], "\"q\":\"policy\"")) continue;
        if (strstr(g_aired[i], "\"d\":\"X3OWN1\"")) own++;
        if (strstr(g_aired[i], "\"d\":\"X3THEM\"")) them++;
        if (strstr(g_aired[i], "\"d\":\"X3LATE\"")) late++;
        if (strstr(g_aired[i], "\"d\":\"X1")) user++;
    }
    CHECK(own == 1 && them == 1, "the stations in earshot are asked whose they are (%d, %d)", own, them);
    CHECK(late == 0, "not one heard only earlier this hour");
    CHECK(user == 0, "and never a person, this phone included");
    CHECK(subscribed("xprs.observation"), "listening for the answers while asked");
    CHECK(!cap_last("X3OWN1"), "not listed before it has answered");

    aired = g_aired_n;
    command("{\"command\":\"refresh\",\"fields\":{}}");
    int re = 0;
    for (int k = aired; k < g_aired_n; k++) if (strstr(g_aired[k], "\"q\":\"policy\"")) re++;
    CHECK(re == 2, "a station that has not answered is asked again on the next refresh (%d)", re);

    deliver("xprs.observation", row_to("observation", "X3THEM", "verified", 1,
            "{\"t\":\"observation\",\"f\":\"X3THEM\",\"d\":\"X1ME77\",\"s\":\"policy\",\"owner\":\"X1OTHER\",\"use\":\"listed\",\"first\":\"none\",\"serve\":\"relay\",\"ts\":\"2026-09-10_12:07:00\",\"sig\":\"KKKK\"}"));
    CHECK(find("X3THEM") >= 0 && g_st[find("X3THEM")].theirs, "somebody else's: listed apart, as theirs");
    CHECK(!owner_is_me("X3ME7") && !owner_is_me("X1ME770") && owner_is_me("X1OTHER,X1ME77")
          && owner_is_me("X2ME77") && !owner_is_me("CT1ME77"), "owner: read by callsign or key suffix");

    snprintf(g_station_json, sizeof g_station_json,
             "{\"call\":\"X3OWN1\",\"kind\":\"station\",\"bearer\":\"ble\",\"rssi\":-55,\"agoMs\":3000,\"npub\":\"%s\"}", OWN_NPUB);
    deliver("xprs.observation", row_to("observation", "X3OWN1", "verified", 1,
            "{\"t\":\"observation\",\"f\":\"X3OWN1\",\"d\":\"X1ME77\",\"s\":\"policy\",\"owner\":\"X3ME77\",\"use\":\"all\",\"first\":\"none\",\"serve\":\"archive\",\"ts\":\"2026-09-10_12:07:01\",\"sig\":\"KKKK\"}"));
    int i = find("X3OWN1");
    CHECK(i >= 0 && g_st[i].mine, "ours: kept, and mine, though owned by cable it names us X3ME77");
    CHECK(i >= 0 && strcmp(g_st[i].npub, OWN_NPUB) == 0, "with the key the core holds for it");
    const char *list = cap_last("\"field\":\"devices\"");
    CHECK(list && strstr(list, "\"title\":\"Your stations\"") && strstr(list, "\"id\":\"X3OWN1\"") &&
          strstr(list, "\"id\":\"X3OWN1\"") < strstr(list, "Other stations nearby"), "listed under Your stations: %s", list ? list : "");
    CHECK(list && strstr(list, "Install XPRS on a new board") > strstr(list, "Other stations nearby"),
          "and the how-to for a cable comes last");
    CHECK(list && strstr(list, "\"title\":\"Other stations nearby\",\"collapsed\":true,\"items\":[{\"id\":\"X3THEM\""), "and the other one under Other stations nearby, folded at first");
    CHECK(list && strstr(list, "\"icon\":\"bluetooth\""), "each row says how it is heard, by its icon, not a pattern");

    aired = g_aired_n;
    command("{\"command\":\"refresh\",\"fields\":{}}");
    int again = 0;
    for (int k = aired; k < g_aired_n; k++) if (strstr(g_aired[k], "\"q\":\"policy\"")) again++;
    CHECK(again == 0, "a refresh asks nobody again: one is listed, one said no (%d)", again);

    g_sealed_n = 0;
    command("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"X3OWN1\"}}");
    command("{\"command\":\"wifi_apply\",\"fields\":{\"ssid\":\"Casa do Mar\",\"wifi_pass\":\"sardinha na brasa 2026\"}}");
    CHECK(g_sealed_n == 1 && strcmp(g_sealed_to[0], OWN_NPUB) == 0, "its WiFi is sealed to that key");
    CHECK(strstr(last_aired(), "\"d\":\"X3OWN1\"") && strstr(last_aired(), "\"x\":\""), "and goes to it: %s", last_aired());

    char id[7];
    last_id(id);
    result("X3OWN1", id, "\"code\":\"500\",\"wifi\":\"up\",\"ip\":\"192.168.1.7\",\"ap\":\"on\",\"zone\":\"auto\",\"m\":\"wrong password\"");
    command("{\"command\":\"forget\",\"fields\":{}}");
    g_stations_json[0] = 0;
    g_station_json[0] = 0;
    char tap[200];
    snprintf(tap, sizeof tap, "{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"%s\"}}", before);
    command(tap);
    CHECK(g_sel >= 0 && strcmp(g_st[g_sel].call, before) == 0, "back to the station before");
}

/* ── The redesign: one list, plain facts, one button per job ───────────── */
static void claim_over_cable(const char *call, unsigned seq)
{
    char st[4096];
    snprintf(st, sizeof st, "{\"phase\":\"done\",\"busy\":false,\"message\":\"written\",\"error\":\"\",\"supported\":true,"
             "\"claim\":{\"station\":\"%s\",\"ok\":true,\"already\":false,\"why\":\"\",\"owner\":\"X1ME77\",\"seq\":%u},"
             "\"devices\":[]," BOARDS("0.4.0", "1498736") "," PROBED ",\"board\":\"tdongle-s3\",\"part\":\"\",\"partIndex\":0,\"partCount\":0,\"done\":0,\"total\":0}",
             call, seq);
    flash_state(st);
    flash_event();
}

static void test_versions_are_ordered(void)
{
    CHECK(dv_ver_cmp("0.6.0-beta.9", "0.6.0") < 0, "a beta is older than its release");
    CHECK(dv_ver_cmp("0.10.0", "0.9.1") > 0, "numbers, not letters");
    CHECK(dv_ver_cmp("0.6.0-beta.9", "0.6.0-beta.10") < 0, "betas by their number");
    CHECK(dv_ver_cmp("v0.6.0", "0.6.0") == 0 && dv_ver_cmp("0.6", "0.6.0") == 0, "a v and a missing .0 change nothing");
    CHECK(dv_ver_cmp("", "0.1.0") < 0, "nothing is older than anything");
}

static void test_station_facts_and_update_over_the_air(void)
{
    int was = g_prefetch;
    g_prefetch = 0;
    snprintf(g_station_json, sizeof g_station_json,
             "{\"call\":\"X3UPDT\",\"kind\":\"station\",\"bearer\":\"lan\",\"bearers\":[\"lan\"],\"rssi\":0,\"agoMs\":2000,"
             "\"fw\":\"0.3.1\",\"uptime\":\"2h\",\"lifetime\":\"5day\",\"peers\":3,"
             "\"npub\":\"npub1updtqpzry9x8gf2tvdw0s3jn54khce6mua7lqpzry9x8gf2tvdw0s3jnqp\"}");
    cap_clear();
    claim_over_cable("X3UPDT", 21);
    const char *list = cap_last("\"field\":\"devices\"");
    CHECK(list && strstr(list, "\"id\":\"X3UPDT\",\"title\":\"X3UPDT\",\"subtitle\":\"WiFi network · reaches 3\",\"tags\":[\"update available\",\"XPRS 0.3.1\"],\"icon\":\"wifi\""),
          "a station of ours behind the catalogue says so on the list: %s", list ? list : "");

    cap_clear();
    command("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"X3UPDT\"}}");
    const char *info = cap_last("\"field\":\"info\"");
    const char *tl = cap_last("\"field\":\"st_station\"");
    const char *po = cap_last("\"field\":\"st_policy\"");
    CHECK(tl && strstr(tl, "{\"id\":\"fw\",\"label\":\"Up for\",\"value\":\"2 h\",\"hint\":\"XPRS 0.3.1, 0.4.0 is out; 5 days in all\",\"icon\":\"schedule\",\"color\":\"#4DB6AC\",\"alert\":true"),
          "what it runs and what is newer, as a tile: %s", tl ? tl : "");
    CHECK(info && strstr(info, "\"label\":\"Installed\",\"value\":\"today, from this device\""), "when this device installed it");
    CHECK(tl && strstr(tl, "5 days in all"), "how long it has run");
    CHECK(tl && strstr(tl, "\"label\":\"Heard over\",\"value\":\"LAN\",\"hint\":\"2 s ago\""), "how it is reached: %s", tl ? tl : "");
    CHECK(po && strstr(po, "\"label\":\"Owner\",\"value\":\"You\""), "whose it is");
    CHECK(info && !strstr(info, "\"value\":\"?\""), "no row of question marks: a fact not known is left out");
    CHECK(cap_last("\"field\":\"update__hidden\",\"value\":false") &&
          cap_last("\"field\":\"update__label\",\"value\":\"Update to 0.4.0\""), "Update to 0.4.0 offered");

    cap_clear();
    command("{\"command\":\"update\",\"fields\":{}}");
    CHECK(cap_last("\"ui.screen.open\",\"name\":\"Update\""), "Update opens the roads to new firmware");
    command("{\"command\":\"fw_self\",\"fields\":{}}");
    CHECK(strstr(last_aired(), "\"d\":\"X3UPDT\"") && strstr(last_aired(), "\"cmd\":\"update\",\"ver\":\"0.4.0\""), "11.8, pinned to the newest: %s", last_aired());
    char id[7];
    last_id(id);
    result("X3UPDT", id, "\"code\":\"202\"");
    CHECK(cap_count("Updating to 0.4.0") >= 1, "202: it is on its way, and restarts");
    snprintf(g_station_json, sizeof g_station_json,
             "{\"call\":\"X3UPDT\",\"kind\":\"station\",\"bearer\":\"lan\",\"agoMs\":1000,\"fw\":\"0.4.0\","
             "\"npub\":\"npub1updtqpzry9x8gf2tvdw0s3jn54khce6mua7lqpzry9x8gf2tvdw0s3jnqp\"}");
    result("X3UPDT", id, "\"code\":\"200\",\"fw\":\"0.4.0\"");
    CHECK(cap_count("Updated: now XPRS 0.4.0") >= 1, "200, aired by the new firmware: done");
    CHECK(cap_last("\"field\":\"update__hidden\",\"value\":true"), "and nothing newer to offer");

    /* Back from a task's screen lands on the station, not the list. */
    cap_clear();
    command("{\"command\":\"open_wifi\",\"fields\":{}}");
    CHECK(cap_last("\"ui.screen.open\",\"name\":\"WiFi\""), "WiFi opens");
    command("{\"command\":\"screen_closed\",\"fields\":{}}");
    const char *open = cap_last("ui.screen.open");
    CHECK(open && strstr(open, "\"name\":\"Station\""), "the back arrow steps back to the station: %s", open ? open : "");
    cap_clear();
    command("{\"command\":\"screen_closed\",\"fields\":{}}");
    CHECK(cap_count("ui.screen.open") == 0, "and from the station, back to the list");
    command("{\"command\":\"forget\",\"fields\":{}}");
    g_station_json[0] = 0;
    g_prefetch = was;
}

static void test_a_chosen_callsign_follows_the_flash(void)
{
    int was = g_prefetch;
    g_prefetch = 0;
    static const char *NSEC = "nsec1maxqqpzry9x8gf2tvdw0s3jn54khce6mua7lqpzry9x8gf2tvdw0s3jnqp";
    cap_clear();
    command("{\"command\":\"fl_callsign\",\"fields\":{}}");
    const char *pick = cap_last("ui.callsign.pick");
    CHECK(pick && strstr(pick, "\"prefix\":\"X3\"") && strstr(pick, "\"length\":4"), "the app's own search screen is asked for, for a station: %s", pick ? pick : "");
    char cmd[300];
    snprintf(cmd, sizeof cmd, "{\"command\":\"vanity_picked\",\"fields\":{\"vanity_call\":\"X3MAXQ\",\"vanity_nsec\":\"%s\"}}", NSEC);
    command(cmd);
    CHECK(g_buf[0] == 0, "the key does not outlive the command that brought it");
    CHECK(!strstr(kv_dump(), "nsec1"), "and is written nowhere");
    flash_state(FLASH_IDLE);
    command("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"/dev/ttyACM1\"}}");
    const char *info = cap_last("\"field\":\"fl_callnow\"");
    CHECK(info && strstr(info, "\"label\":\"Callsign\",\"value\":\"X3MAXQ, given to it over the cable"), "the panel says which callsign the board gets: %s", info ? info : "");

    /* Flashed and made ours over the cable, but not heard yet: it waits. */
    g_sealed_n = 0;
    g_station_json[0] = 0;
    claim_over_cable("X3NEWC", 22);
    CHECK(g_sealed_n == 0, "nothing is sent before the station's own key is known");
    CHECK(subscribed("xprs.identity"), "it listens for the board to say its key");
    char w[300];
    snprintf(w, sizeof w, "{\"t\":\"identity\",\"f\":\"X3NEWC\",\"ts\":\"2026-09-10_12:10:00\",\"k\":\"npub1newcqpzry9x8gf2tvdw0s3jn54khce6mua7lqpzry9x8gf2tvdw0s3jnqp\",\"sig\":\"KKKK\"}");
    deliver("xprs.identity", row("identity", "X3NEWC", "verified", w));
    CHECK(g_sealed_n == 1 && strstr(g_sealed_plain[0], "nsec:nsec1maxq") &&
          !strcmp(g_sealed_to[0], "npub1newcqpzry9x8gf2tvdw0s3jn54khce6mua7lqpzry9x8gf2tvdw0s3jnqp"),
          "then the key goes to it, sealed to its own key: %s", g_sealed_n ? g_sealed_plain[0] : "");
    CHECK(cap_count("Giving it the callsign X3MAXQ") >= 1, "and the person is told");
    CHECK(!strstr(last_aired(), "nsec1"), "no key on the air in the clear");
    CHECK(!g_want_nsec[0] && !g_want_call[0], "the next board makes its own again");
    command("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"X3NEWC\"}}");
    command("{\"command\":\"forget\",\"fields\":{}}");
    g_prefetch = was;
}

static void test_erase_never_carries_over(void)
{
    g_wipe = 1;
    cap_clear();
    g_adv = 1;
    module_init();
    CHECK(!g_wipe && cap_last("\"field\":\"wipe\",\"value\":false"), "a new visit starts with Erase off");
    CHECK(!g_adv && cap_last("\"field\":\"fl_adv\",\"value\":false"), "and Advanced options folded");
}

static void test_a_board_known_from_before_is_ready_at_once(void)
{
    /* The app identified the board on an earlier visit: opening it again
     * does not restart it to ask again, and its board is chosen at once. */
    char st[4096];
    snprintf(st, sizeof st, "{\"phase\":\"idle\",\"busy\":false,\"message\":\"\",\"error\":\"\",\"supported\":true,"
             DEVS "," BOARDS("0.4.0", "1498736") "," PROBED ",\"board\":\"\",\"part\":\"\",\"partIndex\":0,\"partCount\":0,\"done\":0,\"total\":0}");
    flash_state(st);
    g_dev[0] = 0;
    g_board[0] = 0;
    g_flash_calln = 0;
    cap_clear();
    command("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"/dev/ttyACM1\"}}");
    CHECK(g_flash_calln == 0, "no second probe, nothing to download: %s", g_flash_calln ? g_flash_calls[0] : "");
    CHECK(!strcmp(g_board, "tdongle-s3"), "its board chosen: %s", g_board);
    CHECK(cap_last("\"field\":\"flash_reinstall__hidden\",\"value\":false"), "and Reinstall is there at once");
    const char *open = cap_last("ui.screen.open");
    CHECK(open && strstr(open, "T-Dongle-S3"), "named after it: %s", open ? open : "");
}

static void test_published_firmwares_are_kept_here(void)
{
    /* While the page is open every published firmware is downloaded, one
     * at a time, each asked for once. */
    g_prefetch = 1;
    g_ntried = 0;
    char st[4096];
    snprintf(st, sizeof st, "{\"phase\":\"idle\",\"busy\":false,\"message\":\"\",\"error\":\"\",\"supported\":true,"
             DEVS "," BOARDS("", "0") ",\"device\":{},\"board\":\"\",\"part\":\"\",\"partIndex\":0,\"partCount\":0,\"done\":0,\"total\":0}");
    flash_state(st);
    g_dev[0] = 0;
    g_board[0] = 0;
    g_flash_calln = 0;
    flash_event();
    CHECK(g_flash_calln == 1 && !strcmp(g_flash_calls[0], "fetch tdeck"), "the first: %s", g_flash_calln ? g_flash_calls[0] : "");
    g_flash_calln = 0;
    flash_event();
    CHECK(g_flash_calln == 1 && !strcmp(g_flash_calls[0], "fetch tdongle-s3"), "then the next: %s", g_flash_calln ? g_flash_calls[0] : "");
    g_flash_calln = 0;
    flash_event();
    CHECK(g_flash_calln == 0, "a board not flashed over USB is not fetched, and nothing twice");
}

/* ── administrators, and the device administering itself ──────────────── */
extern const char *g_mock_device;

static void test_this_device_is_listed_as_yours(void)
{
    /* The phone this runs on is a station its profiles own: listed with no
     * claim and no ask, and offered nothing a person holding it does by
     * hand (WiFi, firmware, callsign). */
    g_mock_device = "X3PH0N";
    int aired = g_aired_n;
    command("{\"command\":\"ready\",\"fields\":{}}");
    module_handle_event();
    const char *l = cap_last("ui.people.set");
    CHECK(find("X3PH0N") >= 0 && g_st[find("X3PH0N")].mine, "the device is ours");
    CHECK(l && strstr(l, "\"title\":\"Your stations\"") && strstr(l, "X3PH0N"), "under Your stations: %s", l ? l : "");
    CHECK(l && strstr(l, "This device"), "and says it is this device");
    cap_clear();
    command("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"X3PH0N\"}}");
    {
        const char *se = cap_last("\"field\":\"st_settings\"");
        CHECK(se && strstr(se, "\"id\":\"open_admins\""), "Administrators is offered: %s", se ? se : "");
        CHECK(se && !strstr(se, "\"id\":\"open_wifi\""), "no WiFi for a phone");
        CHECK(se && !strstr(se, "\"id\":\"open_identity\""), "no Callsign");
    }
    CHECK(cap_count("\"field\":\"forget__hidden\",\"value\":true") >= 1, "and it cannot be forgotten");
    /* Nothing hears its own beacons: its figures are its own answer. */
    CHECK(strstr(last_aired(), "\"d\":\"X3PH0N\"") && strstr(last_aired(), "\"cmd\":\"zdiag\""),
          "the device is asked how it is doing, like any station of ours: %s", last_aired());
    {
        char id[7];
        last_id(id);
        cap_clear();
        result("X3PH0N", id, "\"code\":\"200\",\"uptime\":\"3h\",\"lifetime\":\"9day\",\"peers\":\"5\",\"count\":\"812\",\"size\":\"2GB\",\"mail\":\"6\","
                             "\"owner\":\"X1ME77\",\"use\":\"all\",\"first\":\"none\",\"serve\":\"archive\",\"room\":\"yes\"");
        const char *t = cap_last("\"field\":\"st_station\"");
        CHECK(t && strstr(t, "\"label\":\"Messages kept\",\"value\":\"812\"") &&
              strstr(t, "\"label\":\"Room for more\",\"value\":\"5.3M\",\"hint\":\"2GB free\"") &&
              strstr(t, "\"label\":\"Up for\",\"value\":\"3 h\""), "and shows them: %s", t ? t : "-");
        const char *po = cap_last("\"field\":\"st_policy\"");
        CHECK(po && strstr(po, "yes, it keeps an archive") && strstr(po, "\"label\":\"New people\",\"value\":\"taken\""),
              "with what it does for others: %s", po ? po : "-");
    }
}

static void test_administrators_are_set_by_an_owner(void)
{
    /* Still on the device's own page. Adding the account that will run it
     * from somewhere else is one cmd:set owner: (11.9). */
    st_t *s = &g_st[g_sel];
    CHECK(strcmp(s->call, "X3PH0N") == 0, "on the device's page");
    command("{\"command\":\"open_admins\",\"fields\":{}}");
    CHECK(cap_count("\"name\":\"Administrators\"") >= 1, "the screen opens");
    char id[7];
    /* The ask the screen made is answered, so a command may go out. */
    last_id(id);
    deliver("xprs.observation", row_to("observation", "X3PH0N", "verified", 1,
            "{\"t\":\"observation\",\"f\":\"X3PH0N\",\"d\":\"X1ME77\",\"s\":\"policy\",\"owner\":\"X1ME77\",\"use\":\"all\",\"first\":\"none\",\"serve\":\"none\",\"ts\":\"2026-11-28_10:00:00\",\"sig\":\"KKKK\"}"));
    /* The mock keeps the last 64 airings, so "nothing went out" is read off
     * the last one, not off a count. */
    char was[600];
    snprintf(was, sizeof was, "%s", last_aired());
    command("{\"command\":\"admins_apply\",\"fields\":{\"owners\":\"x1far9\",\"backups\":\"same\"}}");
    CHECK(strcmp(was, last_aired()) == 0, "a list without yourself is not sent: that would hand it over");
    command("{\"command\":\"admins_apply\",\"fields\":{\"owners\":\"X1ME77, x1far9\",\"backups\":\"on\"}}");
    CHECK(strstr(last_aired(), "\"d\":\"X3PH0N\"") && strstr(last_aired(), "\"cmd\":\"set\",\"owner\":\"X1ME77,X1FAR9\",\"serve\":\"archive\""),
          "owner list and the backups word: %s", last_aired());
    last_id(id);
    result("X3PH0N", id, "\"code\":\"200\",\"owner\":\"X1ME77,X1FAR9\",\"use\":\"all\",\"first\":\"none\",\"serve\":\"archive\"");
    CHECK(strcmp(s->pol_owner, "X1ME77,X1FAR9") == 0, "what the station says is what is kept: %s", s->pol_owner);
    CHECK(strcmp(s->pol_serve, "archive") == 0, "and what it serves: %s", s->pol_serve);
    CHECK(s->mine, "still ours");
    /* Turning backups off takes the one word out and keeps the rest. */
    dv_cpy(s->pol_serve, "relay,archive", sizeof s->pol_serve);
    command("{\"command\":\"admins_apply\",\"fields\":{\"owners\":\"X1ME77,X1FAR9\",\"backups\":\"off\"}}");
    CHECK(strstr(last_aired(), "\"cmd\":\"set\",\"serve\":\"relay\"") && !strstr(last_aired(), "owner:"),
          "only what changed is said: %s", last_aired());
    last_id(id);
    result("X3PH0N", id, "\"code\":\"200\",\"owner\":\"X1ME77,X1FAR9\",\"use\":\"all\",\"first\":\"none\",\"serve\":\"relay\"");
    snprintf(was, sizeof was, "%s", last_aired());
    command("{\"command\":\"admins_apply\",\"fields\":{\"owners\":\"X1ME77,X1FAR9\",\"backups\":\"same\"}}");
    CHECK(strcmp(was, last_aired()) == 0, "nothing to change sends nothing");
    g_mock_device = "";
}

extern const char *g_mock_owned;

extern const char *g_mock_position;
static void test_a_board_is_administered_from_its_page(void)
{
    /* A board its owner holds: the place it announces comes from this phone,
     * never finer than this phone shares nor than the owner chose. */
    g_mock_owned = "[\"X3BRD1\"]";
    g_station_json[0] = 0;
    command("{\"command\":\"ready\",\"fields\":{}}");
    module_handle_event();
    command("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"X3BRD1\"}}");
    st_t *s = &g_st[g_sel];
    CHECK(strcmp(s->call, "X3BRD1") == 0 && s->mine, "on the board's page, ours");
    command("{\"command\":\"open_position\",\"fields\":{}}");
    CHECK(cap_count("\"name\":\"Position\"") >= 1, "the Position screen opens");
    int asked = 0;
    for (int q = 0; q < g_aired_n; q++)
        if (strstr(g_aired[q], "\"d\":\"X3BRD1\"") && strstr(g_aired[q], "\"q\":\"policy\"")) asked = 1;
    CHECK(asked, "it asks where it says it is");
    deliver("xprs.observation", row_to("observation", "X3BRD1", "verified", 1,
            "{\"t\":\"observation\",\"f\":\"X3BRD1\",\"d\":\"X1ME77\",\"s\":\"policy\",\"owner\":\"X1ME77\",\"use\":\"all\",\"first\":\"none\",\"serve\":\"archive\",\"alerts\":\"owner\",\"pos\":\"-\",\"ts\":\"2026-12-02_10:00:00\",\"sig\":\"KKKK\"}"));
    CHECK(strcmp(s->pol_pos, "-") == 0, "it announces none: %s", s->pol_pos);
    g_mock_position = "";
    char was[600];
    snprintf(was, sizeof was, "%s", last_aired());
    command("{\"command\":\"pos_from_phone\",\"fields\":{\"pos_range\":\"10000\"}}");
    CHECK(strcmp(was, last_aired()) == 0, "a phone that shares no position sends nothing");
    g_mock_position = "{\"pos\":\"49.72,8.61\",\"acc\":1000}";
    s->pend_id[0] = 0;
    command("{\"command\":\"pos_from_phone\",\"fields\":{\"pos_range\":\"10000\"}}");
    CHECK(strstr(last_aired(), "\"cmd\":\"set\",\"pos\":\"49.72,8.61\",\"acc\":\"10000m\""), "the phone's point at the range chosen: %s", last_aired());
    char id[7];
    last_id(id);
    result("X3BRD1", id, "\"code\":\"200\",\"owner\":\"X1ME77\",\"use\":\"all\",\"first\":\"none\",\"serve\":\"archive\",\"alerts\":\"owner\",\"pos\":\"49.7\xE2\x96\x88,8.6\xE2\x96\x88\",\"acc\":\"10000m\"");
    CHECK(strncmp(s->pol_pos, "49.7", 4) == 0 && strcmp(s->pol_acc, "10000m") == 0, "what it now says: %s %s", s->pol_pos, s->pol_acc);
    g_mock_position = "{\"pos\":\"49,8\",\"acc\":100000}";
    s->pend_id[0] = 0;
    command("{\"command\":\"pos_from_phone\",\"fields\":{\"pos_range\":\"100\"}}");
    CHECK(strstr(last_aired(), "\"cmd\":\"set\",\"pos\":\"49,8\",\"acc\":\"100000m\""), "never finer than this phone shares: %s", last_aired());
    s->pend_id[0] = 0;
    command("{\"command\":\"pos_off\",\"fields\":{}}");
    CHECK(strstr(last_aired(), "\"cmd\":\"set\",\"pos\":\"-\""), "and it can stop: %s", last_aired());
    g_mock_position = "";

    /* Radios: its usage profile, and the one we talk over is cut only on
     * purpose. */
    s->pend_id[0] = 0;
    g_api_id[0] = 0;
    command("{\"command\":\"open_radios\",\"fields\":{}}");
    CHECK(cap_count("\"name\":\"Radios\"") >= 1, "the Radios screen opens");
    CHECK(strstr(last_aired(), "\"cmd\":\"zbearers\"") && !strstr(last_aired(), "zd:"), "it asks which are on: %s", last_aired());
    last_id(id);
    result("X3BRD1", id, "\"code\":\"200\",\"zd\":\"ble=on,espnow=on,wifi=on,ap=off,lora=meshtastic,rns=up\"");
    CHECK(strstr(g_zbear, "lora=meshtastic") != NULL, "kept: %s", g_zbear);
    CHECK(cap_count("XPRS + Meshtastic") >= 1, "and shown in words");
    g_api_id[0] = 0;
    g_api_next[0] = 0;
    command("{\"command\":\"rad_apply\",\"fields\":{\"rad_ble\":\"off\",\"rad_espnow\":\"same\",\"rad_wifi\":\"same\",\"rad_ap\":\"same\"}}");
    CHECK(strstr(last_aired(), "\"cmd\":\"zbearers\",\"zd\":\"ble=off\"") && !strstr(last_aired(), "force"), "one switch: %s", last_aired());
    last_id(id);
    result("X3BRD1", id, "\"code\":\"409\",\"m\":\"that is the bearer this ask came on: force=1\"");
    CHECK(g_rad_409, "refused: it is the way we reach it");
    CHECK(cap_count("Turn it off anyway?") >= 1, "and the page says so");
    command("{\"command\":\"rad_force\",\"fields\":{}}");
    CHECK(strstr(last_aired(), "\"cmd\":\"zbearers\",\"zd\":\"ble=off,force=1\""), "confirmed, it goes: %s", last_aired());
    last_id(id);
    result("X3BRD1", id, "\"code\":\"200\",\"zd\":\"ble=off/restart,espnow=on,wifi=on,ap=off,lora=meshtastic,rns=up\"");
    CHECK(!g_rad_409 && cap_count("off from its next start") >= 1, "and Bluetooth goes at its next start");

    /* Power: what keeps it going, in 13.0.4's words. */
    s->pend_id[0] = 0;
    command("{\"command\":\"open_power\",\"fields\":{}}");
    CHECK(cap_count("\"name\":\"Power\"") >= 1, "the Power screen opens");
    command("{\"command\":\"pw_apply\",\"fields\":{\"pw_source\":\"solar\",\"pw_backup\":\"battery\",\"pw_uplink\":\"same\",\"pw_plan\":\"same\"}}");
    CHECK(strstr(last_aired(), "\"cmd\":\"set\",\"source\":\"solar\",\"backup\":\"battery\"") && !strstr(last_aired(), "uplink:"),
          "only what changed: %s", last_aired());

    /* Who may send through it, on the Administrators screen. */
    s->pend_id[0] = 0;
    dv_cpy(s->pol_owner, "X1ME77", sizeof s->pol_owner);
    dv_cpy(s->pol_use, "all", sizeof s->pol_use);
    command("{\"command\":\"admins_apply\",\"fields\":{\"owners\":\"X1ME77\",\"backups\":\"same\",\"use\":\"owners\",\"alerts\":\"same\"}}");
    CHECK(strstr(last_aired(), "\"cmd\":\"set\",\"use\":\"owners\""), "who may use it: %s", last_aired());

    /* Heard only through another station: its stats ask says why the answer
     * may not come, rather than "Asking..." for five minutes. */
    snprintf(g_station_json, sizeof g_station_json,
             "{\"call\":\"X3BRD1\",\"bearers\":[\"lan\"],\"hops\":1,\"via\":\"X3SQS6\"}");
    s->pend_id[0] = 0;
    cap_clear();
    command("{\"command\":\"stats\",\"fields\":{}}");
    CHECK(strstr(last_aired(), "\"cmd\":\"zdiag\""), "the stats ask goes: %s", last_aired());
    CHECK(cap_count("heard here only through X3SQS6") >= 1, "and the page says it is relayed");
    snprintf(g_station_json, sizeof g_station_json,
             "{\"call\":\"X3BRD1\",\"bearers\":[\"lan\",\"rns\"],\"hops\":1,\"via\":\"X3SQS6\"}");
    s->pend_id[0] = 0;
    cap_clear();
    command("{\"command\":\"stats\",\"fields\":{}}");
    CHECK(cap_count("heard here only through") == 0, "not when Reticulum reaches it too");
    g_station_json[0] = 0;
    g_mock_owned = "[]";
}

static void test_a_station_owned_elsewhere_is_listed_unheard(void)
{
    /* The phone at home named us an administrator, and its signed word
     * reached the core over the internet. It was never in earshot here, and
     * it is still ours to open and change. */
    g_mock_owned = "[\"X3HOME\"]";
    g_station_json[0] = 0;
    command("{\"command\":\"ready\",\"fields\":{}}");
    module_handle_event();
    int i = find("X3HOME");
    CHECK(i >= 0 && g_st[i].mine, "ours by the station's own word");
    const char *l = cap_last("ui.people.set");
    CHECK(l && strstr(l, "X3HOME"), "listed without having been heard");
    command("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"X3HOME\"}}");
    command("{\"command\":\"open_admins\",\"fields\":{}}");
    dv_cpy(g_st[g_sel].pol_owner, "X1HOME,X1ME77", sizeof g_st[g_sel].pol_owner);
    g_st[g_sel].pend_id[0] = 0;
    command("{\"command\":\"admins_apply\",\"fields\":{\"owners\":\"X1HOME,X1ME77\",\"backups\":\"on\"}}");
    CHECK(strstr(last_aired(), "\"d\":\"X3HOME\"") && strstr(last_aired(), "\"cmd\":\"set\",\"serve\":\"archive\""),
          "and commanded like any other: %s", last_aired());
    /* Its owner reads how it is doing, wherever it is: the diagnostics ask,
     * answered by a phone in the words every station uses. */
    g_st[g_sel].pend_id[0] = 0;
    cap_clear();
    command("{\"command\":\"stats\",\"fields\":{}}");
    CHECK(strstr(last_aired(), "\"d\":\"X3HOME\"") && strstr(last_aired(), "\"cmd\":\"zdiag\""), "asking again asks: %s", last_aired());
    char id[7];
    last_id(id);
    result("X3HOME", id, "\"code\":\"200\",\"uptime\":\"26h\",\"count\":\"1200\",\"size\":\"3GB\",\"mail\":\"4\"");
    CHECK(cap_count("\"label\":\"Messages kept\",\"value\":\"1,200\"") >= 1, "records held");
    CHECK(cap_count("\"hint\":\"3GB free\"") >= 1, "the disk room left, to its owner");
    CHECK(cap_count("4 messages waiting for their people") >= 1, "mail held");
    g_mock_owned = "";
}


/* A board on the cable that runs XPRS says on its console who it is
 * (device.station): the page names it, offers Manage and Save when it is
 * ours and Make it yours when it is not, fills Set it up with what it has,
 * and writes only what the person changed. */
#define PROBED_STATION(MINE, OWNER) "\"device\":{\"id\":\"/dev/ttyACM1\",\"chip\":\"esp32s3\",\"chipLabel\":\"ESP32-S3\",\"flashBytes\":16777216," \
    "\"runs\":\"tdongle_xprs\",\"runsVersion\":\"0.4.0\",\"suggested\":\"tdongle-s3\",\"likely\":\"tdongle-s3\"," \
    "\"station\":{\"station\":\"X3SQS6\",\"ownerCall\":\"" OWNER "\",\"name\":\"desk\",\"ssid\":\"home\",\"wifi\":true," \
    "\"zone\":\"+01:00\",\"hotspot\":true,\"answered\":true,\"mine\":" MINE ",\"owned\":true}}"

static void test_a_station_on_the_cable_is_managed_there(void)
{
    int was = g_prefetch;
    g_prefetch = 0;
    char st[6144];
    snprintf(st, sizeof st, "{\"phase\":\"idle\",\"busy\":false,\"message\":\"\",\"error\":\"\",\"supported\":true,"
             DEVS "," BOARDS("0.4.0", "1498736") "," PROBED_STATION("true", "X1ME77") ",\"board\":\"\",\"part\":\"\",\"partIndex\":0,\"partCount\":0,\"done\":0,\"total\":0}");
    flash_state(st);
    g_dev[0] = 0;
    g_board[0] = 0;
    g_filled[0] = 0;
    cap_clear();
    command("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"/dev/ttyACM1\"}}");
    flash_event();
    const char *open = cap_last("ui.screen.open");
    CHECK(open && strstr(open, "\"title\":\"desk\""), "the page is named after the station: %s", open ? open : "");
    const char *now = cap_last("\"field\":\"dev_now\"");
    CHECK(now && strstr(now, "X3SQS6 is yours and runs XPRS 0.4.0"), "the Now line says who it is and whose: %s", now ? now : "");
    const char *info = cap_last("\"field\":\"fl_info\"");
    CHECK(info && strstr(info, "\"label\":\"Station\",\"value\":\"X3SQS6\"") && strstr(info, "\"label\":\"Owner\",\"value\":\"you\"") &&
          strstr(info, "\"label\":\"WiFi\",\"value\":\"home\""), "its station, owner and WiFi: %s", info ? info : "");
    CHECK(cap_last("\"field\":\"fl_manage__hidden\",\"value\":false"), "Manage this station offered");
    CHECK(cap_last("\"field\":\"fl_claim__hidden\",\"value\":true"), "no Make it yours: it is");
    CHECK(cap_last("\"field\":\"fl_save__hidden\",\"value\":false"), "Save to the board offered");
    CHECK(cap_last("\"field\":\"fl_setup__hidden\",\"value\":false"), "Set it up shown");
    CHECK(cap_last("\"field\":\"fl_nick\",\"value\":\"desk\"") && cap_last("\"field\":\"fl_ssid\",\"value\":\"home\"") &&
          cap_last("\"field\":\"fl_zone\",\"value\":\"+01:00\""), "Set it up holds what the board has");
    const char *l = cap_last("\"field\":\"devices\"");
    CHECK(l && strstr(l, "\"title\":\"X3SQS6\",\"subtitle\":\"T-Dongle-S3 · XPRS 0.4.0 · yours\""), "the list row names the station: %s", l ? l : "");

    /* Unchanged: nothing is written. */
    g_flash_calln = 0;
    cap_clear();
    command("{\"command\":\"fl_save\",\"fields\":{\"fl_nick\":\"desk\",\"fl_ssid\":\"home\",\"fl_pass\":\"\",\"fl_zone\":\"+01:00\",\"fl_ap\":\"on\"}}");
    CHECK(g_flash_calln == 0, "Save with nothing changed writes nothing");
    now = cap_last("\"field\":\"dev_now\"");
    CHECK(now && strstr(now, "Nothing changed"), "and says so: %s", now ? now : "");

    /* A new name and a password: only those (and the network, which the
     * password belongs to) go. */
    g_flash_calln = 0;
    command("{\"command\":\"fl_save\",\"fields\":{\"fl_nick\":\"roof\",\"fl_ssid\":\"home\",\"fl_pass\":\"s3cret pw\",\"fl_zone\":\"+01:00\",\"fl_ap\":\"off\"}}");
    CHECK(g_flash_calln == 1 && !strcmp(g_flash_calls[0],
          "setup /dev/ttyACM1 {\"set\":{\"nick\":\"roof\",\"ssid\":\"home\",\"pass\":\"s3cret pw\",\"ap\":\"off\"}}"),
          "Save writes what changed over the cable: %s", g_flash_calln ? g_flash_calls[0] : "");
    CHECK(g_setup[0] == 0, "the request, password and all, is gone once the core has it");
    CHECK(!strstr(kv_dump(), "s3cret"), "and the password is written nowhere");

    /* A callsign chosen here goes over the cable with Save, and the key is
     * forgotten once the core has it. */
    static const char *NSEC = "nsec1maxqqpzry9x8gf2tvdw0s3jn54khce6mua7lqpzry9x8gf2tvdw0s3jnqp";
    char cmd[300];
    snprintf(cmd, sizeof cmd, "{\"command\":\"vanity_picked\",\"fields\":{\"vanity_call\":\"X3MAXQ\",\"vanity_nsec\":\"%s\"}}", NSEC);
    command(cmd);
    g_flash_calln = 0;
    command("{\"command\":\"fl_save\",\"fields\":{\"fl_nick\":\"desk\",\"fl_ssid\":\"home\",\"fl_pass\":\"\",\"fl_zone\":\"+01:00\",\"fl_ap\":\"on\"}}");
    CHECK(g_flash_calln == 1 && strstr(g_flash_calls[0], "\"nsec\":\"nsec1maxq"), "the chosen key goes with Save: %s", g_flash_calln ? g_flash_calls[0] : "");
    CHECK(!g_want_nsec[0] && !strcmp(g_want_call, "X3MAXQ"), "the key is forgotten, the callsign shown until it is back");

    /* It came back up as the new callsign: the list follows. */
    snprintf(st, sizeof st, "{\"phase\":\"done\",\"busy\":false,\"message\":\"Settings saved. It restarted as X3MAXQ.\",\"error\":\"\",\"supported\":true,"
             "\"setup\":{\"ok\":true,\"why\":\"\",\"station\":\"X3MAXQ\",\"seq\":1},"
             DEVS "," BOARDS("0.4.0", "1498736") ","
             "\"device\":{\"id\":\"/dev/ttyACM1\",\"chip\":\"esp32s3\",\"chipLabel\":\"ESP32-S3\",\"flashBytes\":16777216,"
             "\"runs\":\"tdongle_xprs\",\"runsVersion\":\"0.4.0\",\"suggested\":\"tdongle-s3\",\"likely\":\"tdongle-s3\","
             "\"station\":{\"station\":\"X3MAXQ\",\"ownerCall\":\"X1ME77\",\"name\":\"desk\",\"ssid\":\"home\",\"wifi\":true,"
             "\"zone\":\"+01:00\",\"hotspot\":true,\"answered\":true,\"mine\":true,\"owned\":true}}"
             ",\"board\":\"\",\"part\":\"\",\"partIndex\":0,\"partCount\":0,\"done\":0,\"total\":0}");
    flash_state(st);
    cap_clear();
    flash_event();
    int i = find("X3MAXQ");
    CHECK(i >= 0 && g_st[i].mine, "the station is listed as ours under its new callsign");
    CHECK(!g_want_call[0], "and the chosen callsign is done with");
    l = cap_last("\"field\":\"devices\"");
    CHECK(l && strstr(l, "\"title\":\"X3MAXQ\""), "the cable row follows it: %s", l ? l : "");
    CHECK(l && strstr(l, "\"on the cable\""), "and its station row says it is on the cable");

    /* Manage opens the station's own page. */
    cap_clear();
    command("{\"command\":\"fl_manage\",\"fields\":{}}");
    open = cap_last("ui.screen.open");
    CHECK(open && strstr(open, "\"name\":\"Station\""), "Manage opens the station's page: %s", open ? open : "");
    command("{\"command\":\"forget\",\"fields\":{}}");

    /* Somebody else's: Make it yours, over the cable. */
    snprintf(st, sizeof st, "{\"phase\":\"idle\",\"busy\":false,\"message\":\"\",\"error\":\"\",\"supported\":true,"
             DEVS "," BOARDS("0.4.0", "1498736") "," PROBED_STATION("false", "X1WATT") ",\"board\":\"\",\"part\":\"\",\"partIndex\":0,\"partCount\":0,\"done\":0,\"total\":0}");
    flash_state(st);
    cap_clear();
    flash_event();
    now = cap_last("\"field\":\"dev_now\"");
    CHECK(now && strstr(now, "X3SQS6 belongs to X1WATT"), "whose it is: %s", now ? now : "");
    CHECK(cap_last("\"field\":\"fl_claim__hidden\",\"value\":false") && cap_last("\"field\":\"fl_manage__hidden\",\"value\":true"),
          "Make it yours offered, Manage not");
    g_flash_calln = 0;
    command("{\"command\":\"fl_claim\",\"fields\":{\"fl_nick\":\"desk\",\"fl_ssid\":\"home\",\"fl_pass\":\"\",\"fl_zone\":\"+01:00\",\"fl_ap\":\"on\"}}");
    CHECK(g_flash_calln == 1 && !strcmp(g_flash_calls[0], "setup /dev/ttyACM1 {\"set\":{},\"claim\":true}"),
          "Make it yours claims it over the cable: %s", g_flash_calln ? g_flash_calls[0] : "");
    g_prefetch = was;
}

/* An nRF52 station on the cable (the P1-Pro): no WiFi, and its settings
 * and claim go over the air, so the page offers neither; an offer older
 * than what it runs says it goes back. */
static void test_an_nrf52_station_on_the_cable(void)
{
    int was = g_prefetch;
    g_prefetch = 0;
    char st[4096];
    snprintf(st, sizeof st, "{\"phase\":\"idle\",\"busy\":false,\"message\":\"\",\"error\":\"\",\"supported\":true,"
             "\"devices\":[{\"id\":\"/dev/ttyACM1\",\"port\":\"/dev/ttyACM1\",\"product\":\"XIAO nRF52840\","
             "\"vid\":10374,\"pid\":32836,\"permitted\":true,\"nativeUsb\":true}],"
             "\"boards\":[{\"id\":\"sensecap-p1-pro\",\"name\":\"SenseCAP Solar Node P1-Pro\",\"family\":\"nrf52\",\"flashMb\":1,"
             "\"port\":\"nrf52-dfu\",\"version\":\"0.6.0\",\"flashable\":true,\"local\":\"0.6.0\",\"localBytes\":280483,"
             "\"photo\":\"https://x/p1.jpg\"}],"
             "\"device\":{\"id\":\"/dev/ttyACM1\",\"chip\":\"nrf52\",\"chipLabel\":\"nrf52\",\"flashBytes\":0,"
             "\"runs\":\"xprs\",\"runsVersion\":\"0.7.1\",\"suggested\":\"sensecap-p1-pro\",\"likely\":\"sensecap-p1-pro\","
             "\"station\":{\"station\":\"X3S7S8\",\"ownerCall\":\"\",\"name\":\"\",\"ssid\":\"\",\"wifi\":true,"
             "\"zone\":\"auto\",\"hotspot\":true,\"answered\":true,\"mine\":false,\"owned\":true}},"
             "\"board\":\"\",\"part\":\"\",\"partIndex\":0,\"partCount\":0,\"done\":0,\"total\":0}");
    flash_state(st);
    g_dev[0] = 0;
    g_board[0] = 0;
    g_filled[0] = 0;
    cap_clear();
    command("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"/dev/ttyACM1\"}}");
    flash_event();
    const char *now = cap_last("\"field\":\"dev_now\"");
    CHECK(now && strstr(now, "X3S7S8 belongs to somebody else and runs XPRS 0.7.1.") && !strstr(now, "Make it yours"),
          "whose it is, and no claim over the cable: %s", now ? now : "");
    CHECK(cap_last("\"field\":\"fl_claim__hidden\",\"value\":true"), "no Make it yours on the cable");
    CHECK(cap_last("\"field\":\"fl_setup__hidden\",\"value\":true"), "no Set it up: no WiFi, settings over the air");
    CHECK(cap_last("\"field\":\"wipe__hidden\",\"value\":true"), "no Erase: its install keeps its files");
    const char *det = cap_last("\"field\":\"fl_info\"");
    CHECK(!det || !strstr(det, "Hotspot"), "no WiFi or hotspot rows: %s", det ? det : "");
    CHECK(cap_last("\"field\":\"flash_reinstall__label\",\"value\":\"Go back to XPRS 0.6.0\""),
          "an older offer says it goes back");

    /* Another board's image fetched in the background is not this page's news. */
    char *ph = strstr(st, "\"phase\":\"idle\",\"busy\":false,\"message\":\"\"");
    char st2[4096];
    snprintf(st2, sizeof st2, "{\"phase\":\"fetching\",\"busy\":true,\"message\":\"Downloading WiFi LoRa 32 (V3) 0.7.1...\"%s",
             ph + strlen("{\"phase\":\"idle\",\"busy\":false,\"message\":\"\""));
    char st3[4096];
    char *bd = strstr(st2, ",\"board\":\"\"");
    CHECK(bd != 0, "the state names its board");
    if (bd) { *bd = 0; snprintf(st3, sizeof st3, "%s,\"board\":\"heltec-v3\"%s", st2, bd + strlen(",\"board\":\"\"")); }
    flash_state(bd ? st3 : st2);
    cap_clear();
    flash_event();
    now = cap_last("\"field\":\"dev_now\"");
    CHECK(now && !strstr(now, "WiFi LoRa") && strstr(now, "X3S7S8"), "another board's download is not shown here: %s", now ? now : "");
    CHECK(cap_last("\"field\":\"flash_cancel__hidden\",\"value\":true"), "and its Stop is not offered here");
    command("{\"command\":\"forget\",\"fields\":{}}");
    g_prefetch = was;
}

/* Every section folds, and the choice is kept. */
static void test_sections_fold(void)
{
    cap_clear();
    command("{\"command\":\"refresh\",\"fields\":{}}");
    module_tick();
    const char *l = cap_last("\"field\":\"devices\"");
    CHECK(l && strstr(l, "\"title\":\"Connected by cable\",\"collapsed\":false"), "the cable starts open: %s", l ? l : "");
    command("{\"command\":\"devices_fold\",\"fields\":{\"devices_id\":\"Connected by cable\"}}");
    l = cap_last("\"field\":\"devices\"");
    CHECK(l && strstr(l, "\"title\":\"Connected by cable\",\"collapsed\":true"), "a tap folds it");
    CHECK(strstr(kv_dump(), "fold.Connected by cable=1") != 0, "kept for the next visit");
    command("{\"command\":\"devices_fold\",\"fields\":{\"devices_id\":\"Connected by cable\"}}");
    l = cap_last("\"field\":\"devices\"");
    CHECK(l && strstr(l, "\"title\":\"Connected by cable\",\"collapsed\":false"), "and another opens it again");
}


/* A native-USB board nobody here has seen is identified once on its own,
 * while the list is on screen; a board behind an adapter waits for a tap.
 * What it turned out to be is kept by its USB serial number. */
#define DEVS_SERIAL "\"devices\":[{\"id\":\"/dev/ttyACM1\",\"port\":\"/dev/ttyACM1\",\"product\":\"USB JTAG/serial debug unit\"," \
    "\"serial\":\"48:F6:EE:E2:E9:6C\",\"vid\":12346,\"pid\":4097,\"permitted\":true,\"nativeUsb\":true}," \
    "{\"id\":\"/dev/ttyUSB0\",\"port\":\"/dev/ttyUSB0\",\"product\":\"CP2102\",\"serial\":\"0001\",\"vid\":4292,\"pid\":60000," \
    "\"permitted\":true,\"nativeUsb\":false}]"

static void test_new_boards_are_identified_once(void)
{
    int was = g_prefetch;
    g_prefetch = 0;
    for (int i = 0; i < 4; i++) g_cab[i].id[0] = 0;
    g_nauto = 0;
    g_screen[0] = 0;
    g_dev[0] = 0;
    char st[6144];
    snprintf(st, sizeof st, "{\"phase\":\"idle\",\"busy\":false,\"message\":\"\",\"error\":\"\",\"supported\":true,"
             DEVS_SERIAL "," BOARDS("0.4.0", "1498736") ",\"device\":{},\"board\":\"\",\"part\":\"\",\"partIndex\":0,\"partCount\":0,\"done\":0,\"total\":0}");
    flash_state(st);
    g_flash_calln = 0;
    flash_event();
    CHECK(g_flash_calln == 1 && !strcmp(g_flash_calls[0], "probe /dev/ttyACM1"), "the new board on its own USB is identified: %s", g_flash_calln ? g_flash_calls[0] : "");
    g_flash_calln = 0;
    flash_event();
    CHECK(g_flash_calln == 0, "once, and the one behind an adapter is left alone: %s", g_flash_calln ? g_flash_calls[0] : "");

    snprintf(st, sizeof st, "{\"phase\":\"idle\",\"busy\":false,\"message\":\"\",\"error\":\"\",\"supported\":true,"
             DEVS_SERIAL "," BOARDS("0.4.0", "1498736") "," PROBED_STATION("true", "X1ME77") ",\"board\":\"\",\"part\":\"\",\"partIndex\":0,\"partCount\":0,\"done\":0,\"total\":0}");
    flash_state(st);
    cap_clear();
    flash_event();
    const char *l = cap_last("\"field\":\"devices\"");
    CHECK(l && strstr(l, "\"title\":\"X3SQS6\""), "the list names what is on the cable: %s", l ? l : "");
    CHECK(strstr(kv_dump(), "cab.48:F6:EE:E2:E9:6C=X3SQS6|tdongle-s3|0.4.0|X1ME77|xmo") != 0, "kept by its serial: %s", kv_dump());

    /* The next visit: no probe, and the list knows it. */
    for (int i = 0; i < 4; i++) g_cab[i].id[0] = 0;
    g_nauto = 0;
    snprintf(st, sizeof st, "{\"phase\":\"idle\",\"busy\":false,\"message\":\"\",\"error\":\"\",\"supported\":true,"
             DEVS_SERIAL "," BOARDS("0.4.0", "1498736") ",\"device\":{},\"board\":\"\",\"part\":\"\",\"partIndex\":0,\"partCount\":0,\"done\":0,\"total\":0}");
    flash_state(st);
    g_flash_calln = 0;
    cap_clear();
    g_cable_key[0] = 0;
    flash_event();
    CHECK(g_flash_calln == 0, "a board known from before is not restarted to ask again");
    l = cap_last("\"field\":\"devices\"");
    CHECK(l && strstr(l, "\"title\":\"X3SQS6\",\"subtitle\":\"T-Dongle-S3 · XPRS 0.4.0 · yours\""), "and is named at once: %s", l ? l : "");
    g_prefetch = was;
}

/* The owner's station API (firmware docs/station-api.md): a figure opens
 * what the station says of itself, asked while the page is open. */
static void test_the_owners_api(void)
{
    g_mock_owned = "[\"X3HOME\"]";
    command("{\"command\":\"ready\",\"fields\":{}}");
    command("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"X3HOME\"}}");
    int i = find("X3HOME");
    CHECK(i >= 0 && g_st[i].mine, "an owned station");
    g_st[i].pend_id[0] = 0;
    char id[7];

    /* LAN: opening it asked what it answers, then its network, with no
     * tap (a "?" card waited for one, 2026-12-10); every address over two
     * pages. */
    CHECK(dv_eq(g_api_what, "caps") && dv_eq(g_api_call, "X3HOME"), "opening asks what it answers: %s", g_api_what);
    CHECK(subscribed("xprs.result"), "and listens for the answer");
    dv_cpy(id, g_api_id, sizeof id);
    cap_clear();
    result("X3HOME", id, "\"code\":\"200\",\"zd\":\"cmd=znet,cmd=zstore,cmd=zrestart,store=limit,store=clear,api=1\"");
    CHECK(strstr(last_aired(), "\"cmd\":\"znet\""), "then its network: %s", last_aired());
    last_id(id);
    result("X3HOME", id, "\"code\":\"206\",\"zd\":\"ip=cable/eth0/192.168.1.148/24,ip=wifi/wlan0/fe80::1/64,ip=p2p/p2p0/192.168.49.1/24,ip=wifi/wlan0/2a02:908::7/64\"");
    CHECK(cap_count("192.168.1.148") == 0, "a page is kept until the last");
    result("X3HOME", id, "\"code\":\"200\",\"zd\":\"port=web/8510,port=rns/4242,name=x3home.xprs.dev,wifi=Casa%20do%20Mar\"");
    command("{\"command\":\"st_station_tap\",\"fields\":{\"st_station_id\":\"signal\"}}");
    const char *l = cap_last("\"field\":\"tile_list\"");
    CHECK(l && strstr(l, "\"title\":\"192.168.1.148\"") && strstr(l, "Cable (eth0)"), "an address per row: %s", l ? l : "");
    CHECK(l && strstr(l, "\"title\":\"Casa do Mar\""), "the WiFi it is on, first");
    CHECK(l && strstr(l, "192.168.1.148") < strstr(l, "2a02:908::7"), "IPv4 before IPv6");
    CHECK(l && !strstr(l, "fe80::1") && !strstr(l, "192.168.49.1"), "no link-local or Wi-Fi Direct address: %s", l ? l : "");
    CHECK(l && strstr(l, "x3home.xprs.dev") && strstr(l, "From the internet"), "its name, apart");
    const char *d = cap_last("\"field\":\"tile_info\"");
    CHECK(d && strstr(d, "Casa do Mar") && strstr(d, "\"label\":\"Port: web page\",\"value\":\"8510\""), "its WiFi and ports: %s", d ? d : "");
    CHECK(!subscribed("xprs.result"), "and stops listening");
    int aired = g_aired_n;
    command("{\"command\":\"st_station_tap\",\"fields\":{\"st_station_id\":\"signal\"}}");
    CHECK(g_aired_n == aired, "opened again within a minute: not asked again");
    command("{\"command\":\"tile_list_tap\",\"fields\":{\"tile_list_id\":\"a1\"}}");
    const char *pr = cap_last("ui.prompt");
    CHECK(pr && strstr(pr, "\"open\":\"http://192.168.1.148:8510/\"") && strstr(pr, "\"qr\":"), "a row opens its web page: %s", pr ? pr : "");
    command("{\"command\":\"tile_list_tap\",\"fields\":{\"tile_list_id\":\"a2\"}}");
    pr = cap_last("ui.prompt");
    CHECK(pr && strstr(pr, "http://[2a02:908::7]:8510/"), "an IPv6 address in brackets: %s", pr ? pr : "");

    /* The disk: one card, the bar, and a limit it refuses. */
    cap_clear();
    command("{\"command\":\"st_station_tap\",\"fields\":{\"st_station_id\":\"room\"}}");
    CHECK(strstr(last_aired(), "\"cmd\":\"zstore\"") && !strstr(last_aired(), "zd:"), "asks its disk: %s", last_aired());
    last_id(id);
    result("X3HOME", id, "\"code\":\"200\",\"zd\":\"vol=data/214748364800/2147483648,limit=524288000,mine=10/4000,others=1000/314572800,mail=3/1200,fit=524288\"");
    const char *f = cap_last("\"field\":\"tile_figs\"");
    CHECK(f && strstr(f, "Used of 200 GB") && strstr(f, "\"value\":\"198 GB\"") && strstr(f, "\"progress\":0.99"), "used of total, the bar: %s", f ? f : "");
    CHECK(f && strstr(f, "2 GB free, room for about 524,288 more messages"), "and what still fits");
    d = cap_last("\"field\":\"tile_info\"");
    CHECK(d && strstr(d, "Held for people who are away") && strstr(d, "3 messages, 1.1 KB"), "where the space goes: %s", d ? d : "");
    CHECK(cap_count("\"field\":\"tile_clear__hidden\",\"value\":false") >= 1, "clear is offered");
    command("{\"command\":\"prompt\",\"fields\":{\"prompt_id\":\"zlimit\",\"prompt_input\":\"900000\"}}");
    CHECK(strstr(last_aired(), "\"cmd\":\"zstore\",\"zd\":\"limit=900000\""), "a limit asked: %s", last_aired());
    last_id(id);
    result("X3HOME", id, "\"code\":\"400\",\"m\":\"at most 2348 MB\"");
    CHECK(cap_count("at most 2348 MB") >= 1, "and its refusal said");
    command("{\"command\":\"prompt\",\"fields\":{\"prompt_id\":\"zlimit\",\"prompt_input\":\"0,5\"}}");
    CHECK(strstr(last_aired(), "\"cmd\":\"zstore\",\"zd\":\"limit=0.5\""), "a board's half MB, typed with a comma: %s", last_aired());
    last_id(id);
    result("X3HOME", id, "\"code\":\"400\",\"m\":\"at most 0.6 MB\"");
    aired = g_aired_n;
    command("{\"command\":\"prompt\",\"fields\":{\"prompt_id\":\"zlimit\",\"prompt_input\":\"0\"}}");
    CHECK(g_aired_n == aired && cap_count("like 500 or 0.5") >= 1, "nothing is not a limit");

    /* A phone's data folder is never called damaged; a board's flash nearly
     * full of nothing it keeps is, and an owner may repair it when the
     * station offers it (store=repair). The count is the station's own. */
    CHECK(cap_last("\"field\":\"tile_repair__hidden\"") && strstr(cap_last("\"field\":\"tile_repair__hidden\""), "true"),
          "no repair for a phone's disk");
    dv_cpy(g_zcaps, "cmd=znet,cmd=zstore,cmd=zrestart,store=limit,store=clear,store=repair,api=1", sizeof g_zcaps);
    g_zstore_ms = 0;   /* an old answer: opening the page asks again */
    cap_clear();
    command("{\"command\":\"st_station_tap\",\"fields\":{\"st_station_id\":\"room\"}}");
    CHECK(strstr(last_aired(), "\"cmd\":\"zstore\"") && !strstr(last_aired(), "zd:"), "asks its disk again: %s", last_aired());
    last_id(id);
    result("X3HOME", id, "\"code\":\"200\",\"zd\":\"vol=flash/11534336/4096,limit=9227468,mine=4/1600,others=57/22800,mail=175/70000\"");
    d = cap_last("\"field\":\"tile_info\"");
    CHECK(d && strstr(d, "\"label\":\"Damaged\""), "a lost volume is said: %s", d ? d : "");
    CHECK(cap_last("\"field\":\"tile_repair__hidden\"") && strstr(cap_last("\"field\":\"tile_repair__hidden\""), "false"),
          "and repair offered");
    CHECK(store_rows_kept(&g_st[i]) == 236, "the count is the station's own: %llu", store_rows_kept(&g_st[i]));
    command("{\"command\":\"tile_repair\",\"fields\":{}}");
    CHECK(strstr(last_aired(), "\"cmd\":\"zstore\",\"zd\":\"repair=1\""), "repair asked: %s", last_aired());
    last_id(id);
    result("X3HOME", id, "\"code\":\"202\",\"m\":\"restarting to repair its storage\"");
    CHECK(cap_count("restarting to repair its storage. It will be back") >= 1, "and what it does said: %s", g_zmsg);
    CHECK(!g_api_id[0], "and it is not asked again while it restarts");
    g_zstore_ms = 0;   /* a minute later */
    command("{\"command\":\"st_station_tap\",\"fields\":{\"st_station_id\":\"room\"}}");
    last_id(id);
    result("X3HOME", id, "\"code\":\"200\",\"zd\":\"vol=flash/11534336/11000000,limit=9227468,mine=4/1600,others=0/0,mail=175/70000\"");
    d = cap_last("\"field\":\"tile_info\"");
    CHECK(d && !strstr(d, "Damaged"), "after the repair it is not: %s", d ? d : "");
    CHECK(cap_last("\"field\":\"tile_repair__hidden\"") && strstr(cap_last("\"field\":\"tile_repair__hidden\""), "true"),
          "nor offered repair");

    /* Up for: restart, refused by a phone; then a station that says nothing. */
    command("{\"command\":\"st_station_tap\",\"fields\":{\"st_station_id\":\"up\"}}");
    CHECK(cap_count("\"field\":\"tile_restart__hidden\",\"value\":false") >= 1, "restart is offered");
    CHECK(cap_last("\"field\":\"tile_room_stop__hidden\"") && strstr(cap_last("\"field\":\"tile_room_stop__hidden\""), "true"),
          "and not the room switch, which is the disk's");
    command("{\"command\":\"tile_restart\",\"fields\":{}}");
    CHECK(strstr(last_aired(), "\"cmd\":\"zrestart\""), "restart asked");
    last_id(id);
    result("X3HOME", id, "\"code\":\"501\",\"m\":\"a phone or a desktop cannot restart itself\"");
    CHECK(cap_count("cannot restart itself") >= 1, "a phone says it cannot");
    command("{\"command\":\"tile_ask\",\"fields\":{}}");
    command("{\"command\":\"st_station_tap\",\"fields\":{\"st_station_id\":\"room\"}}");
    last_id(id);
    status_tx(id, "unanswered");
    CHECK(cap_count("need an update to answer this") >= 1, "no answer: maybe an old station");
    aired = g_aired_n;
    command("{\"command\":\"st_station_tap\",\"fields\":{\"st_station_id\":\"room\"}}");
    CHECK(g_aired_n == aired, "and not asked again at once");
    g_mock_owned = "";
}

extern int g_fwup_rc, g_fwup_starts, g_fwup_cancels;
extern char g_subs[16][40];
extern int g_subn;

/* The roads to new firmware (update-carriers.md): from this phone over
 * Bluetooth, or from this phone through one of the owner's LoRa stations,
 * which only relays (section 4); the board is named once and kept;
 * progress comes back on core.fwup. */
static void test_firmware_roads(void)
{
    int was = g_prefetch;
    g_prefetch = 0;
    /* A LoRa station of ours that can relay it. */
    snprintf(g_station_json, sizeof g_station_json,
             "{\"call\":\"X3CARY\",\"kind\":\"station\",\"bearer\":\"lan\",\"bearers\":[\"lan\"],\"agoMs\":1000,"
             "\"fw\":\"0.7.0\",\"lora\":\"meshtastic\","
             "\"npub\":\"npub1caryqpzry9x8gf2tvdw0s3jn54khce6mua7lqpzry9x8gf2tvdw0s3jnqp\"}");
    claim_over_cable("X3CARY", 31);
    int ci = find("X3CARY");
    CHECK(ci >= 0, "the relay is listed");
    if (ci >= 0) dv_cpy(g_st[ci].lora, "meshtastic", sizeof g_st[ci].lora);
    /* The station on the pole: ours, says nothing of its firmware. */
    snprintf(g_station_json, sizeof g_station_json,
             "{\"call\":\"X3POLE\",\"kind\":\"station\",\"bearer\":\"lan\",\"bearers\":[\"lan\"],\"agoMs\":3000,"
             "\"npub\":\"npub1poleqpzry9x8gf2tvdw0s3jn54khce6mua7lqpzry9x8gf2tvdw0s3jnqp\"}");
    claim_over_cable("X3POLE", 32);
    /* Not installed from here and silent on its version: what a P1-Pro on a
     * pole looks like. */
    int pi = find("X3POLE");
    if (pi >= 0) g_st[pi].fw[0] = 0;
    kv_put("fl.X3POLE", "");
    cap_clear();
    command("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"X3POLE\"}}");
    CHECK(cap_last("\"field\":\"update__hidden\",\"value\":false"),
          "a station of ours that has not said what it runs is offered the roads");
    cap_clear();
    command("{\"command\":\"update\",\"fields\":{}}");
    CHECK(cap_last("\"ui.screen.open\",\"name\":\"Update\""), "the Update page opens");
    CHECK(cap_last("\"field\":\"fw_relay\",\"value\":\"X3CARY\""), "our LoRa station is proposed as the relay");
    const char *now = cap_last("\"field\":\"fw_now\"");
    CHECK(now && strstr(now, "X3CARY"), "the stations with LoRa are named: %s", now ? now : "");

    /* No board named: asked for, nothing started. */
    int starts = g_fwup_starts;
    command("{\"command\":\"fw_ble\",\"fields\":{\"fw_board\":\"\"}}");
    CHECK(g_fwup_starts == starts, "no transfer without the board");
    CHECK(cap_count("Which board is it?") >= 1, "and it says why");

    /* From this phone through X3CARY, which relays it over LoRa. */
    command("{\"command\":\"fw_route\",\"fields\":{\"fw_board\":\"sensecap-p1-pro\",\"fw_channel\":\"beta\",\"fw_relay\":\"x3cary\"}}");
    CHECK(g_fwup_starts == starts + 1, "the core is asked");
    CHECK(strstr(g_fwup_start, "\"target\":\"X3POLE\"") && strstr(g_fwup_start, "\"via\":\"route\"") &&
          strstr(g_fwup_start, "\"relay\":\"X3CARY\"") && strstr(g_fwup_start, "\"leaseVia\":\"X3CARY\"") &&
          strstr(g_fwup_start, "\"lease\":true") && strstr(g_fwup_start, "\"board\":\"sensecap-p1-pro\"") &&
          strstr(g_fwup_start, "\"channel\":\"beta\""),
          "with the road spelled out, the target always asked to move: %s", g_fwup_start);
    CHECK(!strstr(g_fwup_start, "\"carrier\""), "and no carrier: the relay only forwards");
    int heard = 0;
    for (int k = 0; k < g_subn; k++) if (strstr(g_subs[k], "core.fwup")) heard = 1;
    CHECK(heard, "and core.fwup listened to");

    /* The sender reports. */
    snprintf(g_fwup_json, sizeof g_fwup_json,
             "{\"phase\":\"send\",\"busy\":true,\"via\":\"route\",\"target\":\"X3POLE\",\"message\":\"\","
             "\"send\":{\"phase\":\"text\",\"target\":\"X3POLE\",\"done\":120,\"total\":640,"
             "\"missing\":3,\"code\":206,\"relay\":\"X3CARY\","
             "\"message\":\"Sending 3 pieces again...\"}}");
    cap_clear();
    deliver("core.fwup", "{\"topic\":\"core.fwup\",\"rev\":1}");
    now = cap_last("\"field\":\"fw_now\"");
    CHECK(now && strstr(now, "120 of 640 pieces") && strstr(now, "3 to send again"),
          "progress: %s", now ? now : "");
    CHECK(now && strstr(now, "\"value\":[{\"title\":\"\",\"items\":[{\"label\":"),
          "in a section, or the host shows nothing: %s", now ? now : "");
    CHECK(cap_last("\"field\":\"fw_stop__hidden\",\"value\":false"), "Stop is offered while it runs");

    /* Stop. */
    command("{\"command\":\"fw_stop\",\"fields\":{}}");
    CHECK(g_fwup_cancels >= 1, "Stop reaches the core");

    /* It failed; Go on resumes the same road. */
    snprintf(g_fwup_json, sizeof g_fwup_json,
             "{\"phase\":\"failed\",\"busy\":false,\"via\":\"route\",\"target\":\"X3POLE\",\"message\":\"\","
             "\"send\":{\"phase\":\"failed\",\"code\":504,\"message\":\"X3POLE stopped answering after 300/640\"}}");
    cap_clear();
    deliver("core.fwup", "{\"topic\":\"core.fwup\",\"rev\":2}");
    CHECK(cap_last("\"field\":\"fw_resume__hidden\",\"value\":false"), "Go on is offered after a failure");
    CHECK(cap_count("stopped answering after 300/640") >= 1, "the failure is said");
    command("{\"command\":\"fw_resume\",\"fields\":{\"fw_board\":\"sensecap-p1-pro\",\"fw_relay\":\"X3CARY\"}}");
    CHECK(strstr(g_fwup_start, "\"resume\":true") && strstr(g_fwup_start, "\"via\":\"route\""),
          "resume on the same road: %s", g_fwup_start);

    /* From this phone; the board is remembered. */
    cap_clear();
    command("{\"command\":\"update\",\"fields\":{}}");
    CHECK(cap_last("\"field\":\"fw_board\",\"value\":\"sensecap-p1-pro\""), "the board named before is kept");
    command("{\"command\":\"fw_ble\",\"fields\":{\"fw_board\":\"sensecap-p1-pro\"}}");
    CHECK(strstr(g_fwup_start, "\"via\":\"ble\"") && strstr(g_fwup_start, "\"resume\":false"), "Bluetooth: %s", g_fwup_start);

    /* It took the image; "Now" says the update is over only once the station
     * itself announces the version it was sent. */
    snprintf(g_fwup_json, sizeof g_fwup_json,
             "{\"phase\":\"done\",\"busy\":false,\"via\":\"ble\",\"target\":\"X3POLE\",\"message\":\"\","
             "\"send\":{\"phase\":\"done\",\"target\":\"X3POLE\",\"version\":\"0.3.1\",\"done\":640,\"total\":640,"
             "\"missing\":0,\"code\":202,"
             "\"message\":\"It took 0.3.1 and restarted; its next announcement says what it runs.\"}}");
    deliver("core.fwup", "{\"topic\":\"core.fwup\",\"rev\":3}");
    int pu = find("X3POLE");
    CHECK(pu >= 0, "the pole station is listed");
    if (pu >= 0) {
        take_state(&g_st[pu], "{\"t\":\"result\",\"f\":\"X3POLE\",\"d\":\"X1ME\",\"r\":\"abc124\",\"code\":\"200\",\"fw\":\"0.3.0\",\"uptime\":\"5s\"}");
        cap_clear();
        command("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"X3POLE\"}}");
        CHECK(!cap_count("Updated: it runs"), "not before it says so");
        CHECK(cap_count("It took 0.3.1 and restarted") >= 1, "it took it");
        take_state(&g_st[pu], "{\"t\":\"result\",\"f\":\"X3POLE\",\"d\":\"X1ME\",\"r\":\"abc125\",\"code\":\"200\",\"fw\":\"0.3.1\",\"uptime\":\"40s\"}");
        cap_clear();
        command("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"X3POLE\"}}");
        const char *nw = cap_last("\"field\":\"now\"");
        CHECK(nw && strstr(nw, "Updated: it runs 0.3.1 now."), "and once it runs it, it is said: %s", nw ? nw : "");
    }

    /* It says which board it is (zb: in its zdiag answer): the Update page
     * names the board without asking, and the page offers only what an
     * nRF52 station takes. */
    int pi2 = find("X3POLE");
    CHECK(pi2 >= 0, "the pole station is still listed");
    if (pi2 >= 0) {
        kv_put("fwb.X3POLE", "");
        take_state(&g_st[pi2], "{\"t\":\"result\",\"f\":\"X3POLE\",\"d\":\"X1ME\",\"r\":\"abc123\",\"code\":\"200\",\"fw\":\"0.3.0\",\"uptime\":\"5s\",\"zb\":\"sensecap-p1-pro\",\"boots\":\"2\"}");
        CHECK(dv_eq(g_st[pi2].board, "sensecap-p1-pro"), "zb: is kept as its board");
        cap_clear();
        command("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"X3POLE\"}}");
        CHECK(cap_last("\"field\":\"open_wifi__hidden\",\"value\":true"), "no WiFi on an nRF52 station");
        CHECK(cap_last("\"field\":\"open_name__hidden\",\"value\":true"), "no Settings");
        CHECK(cap_last("\"field\":\"open_identity__hidden\",\"value\":true"), "no Callsign");
        CHECK(cap_last("\"field\":\"open_admins__hidden\",\"value\":true"), "no Administrators");
        CHECK(cap_last("\"field\":\"update__hidden\",\"value\":false"), "Update is still offered");
        cap_clear();
        command("{\"command\":\"update\",\"fields\":{}}");
        CHECK(cap_last("\"field\":\"fw_board\",\"value\":\"sensecap-p1-pro\""), "the board it said is chosen");
        CHECK(cap_last("\"field\":\"fw_self__hidden\",\"value\":true"), "no 'It fetches it itself' for an nRF52 station");

        /* Heard only as another station's relayed copy: the row names that
         * station, not the bearer the copy came in on. */
        snprintf(g_station_json, sizeof g_station_json,
                 "{\"call\":\"X3POLE\",\"kind\":\"station\",\"bearer\":\"lan\",\"bearers\":[\"lan\"],\"agoMs\":3000,"
                 "\"hops\":1,\"via\":\"X3PTZM\","
                 "\"npub\":\"npub1poleqpzry9x8gf2tvdw0s3jn54khce6mua7lqpzry9x8gf2tvdw0s3jnqp\"}");
        cap_clear();
        command("{\"command\":\"back\",\"fields\":{}}");
        command("{\"command\":\"back\",\"fields\":{}}");
        command("{\"command\":\"ready\",\"fields\":{}}");
        module_handle_event();
        const char *l = cap_last("ui.people.set");
        CHECK(l && strstr(l, "\"subtitle\":\"through X3PTZM over WiFi network\""),
              "a relayed station names the relay and how its copy reached us: %s", l ? l : "");
        CHECK(l && strstr(l, "\"title\":\"X3POLE (P1)\"") && strstr(l, "\"picture\":\"https://x/p1.jpg\""),
              "the board its owner named, by the catalogue's name and picture: %s", l ? l : "");

        /* The core knows the road (route) and what each station said it
         * is (kind:, 15.5): every leg and its network, on the row and on
         * the station's page. */
        snprintf(g_station_json, sizeof g_station_json,
                 "{\"call\":\"X3POLE\",\"kind\":\"station\",\"bearer\":\"lan\",\"bearers\":[\"lan\"],\"agoMs\":3000,"
                 "\"hops\":1,\"via\":\"X3PTZM\",\"machine\":\"tdeck\","
                 "\"route\":[{\"call\":\"X3PTZM\",\"over\":\"lan\",\"machine\":\"android\"},"
                 "{\"call\":\"X3POLE\",\"over\":\"lora\",\"machine\":\"tdeck\"}],"
                 "\"npub\":\"npub1poleqpzry9x8gf2tvdw0s3jn54khce6mua7lqpzry9x8gf2tvdw0s3jnqp\"}");
        cap_clear();
        command("{\"command\":\"ready\",\"fields\":{}}");
        module_handle_event();
        l = cap_last("ui.people.set");
        CHECK(l && strstr(l, "\"subtitle\":\"through X3PTZM over WiFi network, then LoRa radio\""),
              "every leg with its network: %s", l ? l : "");
        CHECK(l && strstr(l, "\"title\":\"X3POLE (T-Deck)\"") && strstr(l, "\"picture\":\"https://x/tdeck.jpg\""),
              "what the station says it is wins over the owner's old choice: %s", l ? l : "");

        cap_clear();
        command("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"X3POLE\"}}");
        command("{\"command\":\"st_station_tap\",\"fields\":{\"st_station_id\":\"signal\"}}");
        CHECK(cap_count("\"label\":\"This device to X3PTZM (Android phone)\",\"value\":\"WiFi network\"") >= 1
              && cap_count("\"label\":\"X3PTZM to X3POLE (T-Deck)\",\"value\":\"LoRa radio\"") >= 1,
              "the road here, leg by leg");

        /* A leg its carrier never described says so, it is not left out. */
        snprintf(g_station_json, sizeof g_station_json,
                 "{\"call\":\"X3POLE\",\"kind\":\"station\",\"bearer\":\"ble\",\"bearers\":[\"ble\"],\"agoMs\":3000,"
                 "\"hops\":2,\"via\":\"X3NEAR\","
                 "\"route\":[{\"call\":\"X3NEAR\",\"over\":\"ble\",\"machine\":\"server\"},"
                 "{\"call\":\"X3MIDL\",\"over\":\"ble\"},{\"call\":\"X3POLE\",\"over\":\"\"}],"
                 "\"npub\":\"npub1poleqpzry9x8gf2tvdw0s3jn54khce6mua7lqpzry9x8gf2tvdw0s3jnqp\"}");
        cap_clear();
        command("{\"command\":\"back\",\"fields\":{}}");
        command("{\"command\":\"back\",\"fields\":{}}");
        command("{\"command\":\"ready\",\"fields\":{}}");
        module_handle_event();
        l = cap_last("ui.people.set");
        CHECK(l && strstr(l, "through X3NEAR over Bluetooth, X3MIDL over Bluetooth, then a network it did not say"),
              "two relays, and the leg nobody described: %s", l ? l : "");
    }

    g_fwup_json[0] = 0;
    command("{\"command\":\"forget\",\"fields\":{}}");
    command("{\"command\":\"devices_tap\",\"fields\":{\"devices_id\":\"X3CARY\"}}");
    command("{\"command\":\"forget\",\"fields\":{}}");
    g_station_json[0] = 0;
    g_prefetch = was;
}

int main(void)
{
    module_init();
    test_keys_are_real_length();
    test_ask_is_believed_only_when_it_should_be();
    test_a_callsign_is_its_key();
    test_claim();
    test_wifi_sealed_in_one();
    test_wifi_long_goes_in_two();
    test_the_core_delivers();
    test_408_restamps_once();
    test_save_nothing_says_so();
    test_lora_mode();
    test_zdiag();
    test_new_key();
    test_update_over_after_restart();
    test_new_key_202_missed();
    test_new_key_answer_brings_its_key();
    test_licensed_callsign();
    test_import_is_sealed();
    test_stats_from_the_core();
    test_somebody_elses_station();
    test_owned_station_is_found();
    test_open_network_clears_the_box();
    test_refusal_words();
    test_reset_station_starts_over();
    test_flash_tab_lists_the_cable();
    test_device_is_identified_and_the_match_is_chosen();
    test_flash_writes_and_reports();
    test_pick_while_busy_is_fetched_later();
    test_flash_claims_over_the_cable();
    test_two_boards_fit_and_the_picture_picker();
    test_flash_refusals();
    test_versions_are_ordered();
    test_station_facts_and_update_over_the_air();
    test_firmware_roads();
    test_a_chosen_callsign_follows_the_flash();
    test_erase_never_carries_over();
    test_a_board_known_from_before_is_ready_at_once();
    test_a_station_on_the_cable_is_managed_there();
    test_an_nrf52_station_on_the_cable();
    test_sections_fold();
    test_new_boards_are_identified_once();
    test_published_firmwares_are_kept_here();
    test_this_device_is_listed_as_yours();
    test_administrators_are_set_by_an_owner();
    test_a_station_owned_elsewhere_is_listed_unheard();
    test_the_owners_api();
    test_a_board_is_administered_from_its_page();
    printf("stations: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
