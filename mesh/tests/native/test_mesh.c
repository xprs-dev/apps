/*
 * Native integration test for the mesh wapp. Drives module_init/tick/
 * handle_event against the canned mock HAL and asserts the messages the wapp
 * emits (graph/status pushes, hub list, host-action forwarding).
 *
 * Run:  sh tests/native/run.sh
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* From the wapp */
void module_init(void);
void module_tick(void);
void module_handle_event(void);

/* From hal_mock.c */
void cap_clear(void);
int  cap_contains(const char *s);
int  cap_count(void);
const char *cap_at(int i);
void inbox_set(const char *s);
void event_push(const char *topic);
const char *last_filter(void);
uint32_t hal_kv_get(const char *k, uint32_t kl, char *out, uint32_t cap);

static int g_fail = 0;
static void check(int cond, const char *name) {
    printf("  [%s] %s\n", cond ? "PASS" : "FAIL", name);
    if (!cond) g_fail = 1;
}

/* hal_mock.c */
void event_push(const char* topic);
int  event_subscribed(const char* topic);

/* A tick does one piece of work: enough of them for everything that waits. */
extern unsigned long long g_now;
static void settle(void) { for (int k = 0; k < 8; k++) { g_now++; module_tick(); } }

int main(void) {
    printf("mesh native test\n");

    module_init();

    /* ── boot pushes a frame ──
     *
     * This used to clear the capture buffer and then assert on module_tick(),
     * which has been empty since the wapp stopped polling: six assertions on
     * nothing. What module_init() emitted is the frame that matters. */
    check(!cap_contains("\"type\":\"ui.graph.set\""),
          "the graph is not built at boot (the host fills it as it opens)");
    check(cap_contains("\"field\":\"stations\""), "the list is drawn at start, from the copy");
    check(cap_contains("\"type\":\"ui.graph.hubs\""), "hubs forwarded to host");
    check(cap_contains("rns.beleth.net:4242"), "hub endpoint forwarded");
    check(cap_contains("\"connected\":true"), "hub connected flag forwarded");
    cap_clear();
    module_tick();
    check(cap_contains("\"type\":\"ui.map.markers.clear\"") && cap_contains("\"type\":\"ui.map.status\""),
          "the map on the first tick: a JSON page never says ready");
    cap_clear();
    settle();
    settle();
    check(cap_contains("\"type\":\"ui.graph.set\""), "the graph follows on a tick of its own");
    check(cap_contains("\"nodes\""), "graph carries nodes");
    check(cap_contains("\"edges\""), "graph carries edges");

    /* ── it redraws on a core event, and on nothing else ── */
    check(event_subscribed("core.rns.graph"), "subscribed to the announce topic");
    check(event_subscribed("core.monitor"),
          "subscribed to the station table — most XPRS devices are heard on "
          "the air and never announce on Reticulum");

    cap_clear();
    settle();
    check(!cap_contains("\"type\":\"ui.graph.set\""),
          "a tick with nothing new does not redraw the graph (a poll here is the regression)");

    cap_clear();
    event_push("core.rns.graph");
    module_handle_event();
    check(!cap_contains("\"type\":\"ui.graph.set\""),
          "an announce does not redraw the graph at once (two a second on a busy hub)");
    settle();
    settle();
    check(cap_contains("\"type\":\"ui.graph.set\""), "an announce redraws within seconds");

    cap_clear();
    event_push("core.monitor");
    module_handle_event();
    settle();
    settle();
    check(cap_contains("\"type\":\"ui.graph.set\""),
          "a station heard on the air redraws");
    /* The network of a city: the list changes at every tick. */
    cap_clear();
    for (int k = 0; k < 4; k++) { event_push("core.monitor"); module_handle_event(); settle(); }
    check(cap_contains("\"type\":\"ui.graph.set\"") && cap_contains("\"field\":\"stations\""),
          "the list and the graph take turns, neither waits for ever");

    /* A busy network moves in every second. The page worked a tenth of a second
     * in each of them; what the network moves is drawn every five. */
    {
        int graphs = 0, lists = 0;
        for (int k = 0; k < 60; k++) {
            event_push("core.monitor"); module_handle_event();
            cap_clear(); g_now++; module_tick();
            graphs += cap_contains("\"type\":\"ui.graph.set\"");
            lists += cap_contains("\"field\":\"stations\"");
        }
        printf("  a minute of a busy network: %d graphs, %d lists\n", graphs, lists);
        check(graphs >= 6 && graphs <= 13 && lists >= 6 && lists <= 13,
              "a busy network is drawn about every five seconds, not every second");
        settle(); settle();
    }

    cap_clear();
    module_handle_event();
    check(cap_count() == 0, "an empty queue draws nothing");

    /* ── graph_filter from the page persists + re-fetches with the filter ── */
    cap_clear();
    inbox_set("{\"command\":\"graph_filter\",\"xprsOnly\":true,"
              "\"service\":\"files\",\"search\":\"ab\"}");
    module_handle_event();
    check(cap_contains("\"type\":\"ui.graph.set\""), "filter triggers graph re-push");
    check(strstr(last_filter(), "\"xprsOnly\":true") != NULL,
          "filter forwards xprsOnly");
    check(strstr(last_filter(), "\"service\":\"files\"") != NULL,
          "filter forwards service");
    check(strstr(last_filter(), "\"search\":\"ab\"") != NULL,
          "filter forwards search");
    char kv[16];
    /* "xonly", not "geo": save_state renamed the key (main.c) and this check
     * was left behind, so it read a key nothing writes and passed on nothing. */
    check(hal_kv_get("xonly", 5, kv, sizeof(kv) - 1) > 0 && kv[0] == '1',
          "xprsOnly persisted to kv");
    /* The role bucket rides the same filter, and is OMITTED when unset so the
     * common frame stays byte-identical to what earlier builds sent. */
    check(strstr(last_filter(), "\"role\"") == NULL,
          "no role key in the filter when no role is picked");

    cap_clear();
    inbox_set("{\"command\":\"graph_filter\",\"xprsOnly\":true,"
              "\"service\":\"\",\"search\":\"\",\"role\":\"super\"}");
    module_handle_event();
    check(strstr(last_filter(), "\"role\":\"super\"") != NULL,
          "filter forwards role");

    /* An undefined bucket is forwarded like any other string -- the host
     * whitelists it. What must NOT happen is the wapp choking on it. */
    cap_clear();
    inbox_set("{\"command\":\"graph_filter\",\"role\":\"nonsense\"}");
    module_handle_event();
    check(cap_contains("\"type\":\"ui.graph.set\""),
          "unknown role still re-pushes the graph");

    /* Buffer regression. json_str UNESCAPES, so filling g_search to its full
     * 63 characters with quotes takes 126 escaped bytes on the way in -- and
     * every one of them escapes again on the way out. service does the same.
     * That is 17 + 12+62 + 12+126 + 16 + 2 = 247 bytes, and at the old
     * filter[160] it truncated MID-STRING. str_cat and json_cat_escaped both
     * stop silently, so the wapp shipped invalid JSON, the host's decode threw
     * (wapp_engine.dart wraps it in catch), every field fell back to its
     * default and the graph came back UNFILTERED with no error anywhere. */
    {
        char cmd[600];
        unsigned c = 0;
        const char *head =
            "{\"command\":\"graph_filter\",\"xprsOnly\":true,\"service\":\"";
        for (const char *h = head; *h; h++) cmd[c++] = *h;
        for (int i = 0; i < 31; i++) { cmd[c++] = '\\'; cmd[c++] = '"'; }
        const char *mid = "\",\"search\":\"";
        for (const char *h = mid; *h; h++) cmd[c++] = *h;
        for (int i = 0; i < 63; i++) { cmd[c++] = '\\'; cmd[c++] = '"'; }
        const char *tail = "\",\"role\":\"normal\"}";
        for (const char *h = tail; *h; h++) cmd[c++] = *h;
        cmd[c] = '\0';

        cap_clear();
        inbox_set(cmd);
        module_handle_event();
        const char *f = last_filter();
        size_t fl = strlen(f);
        check(fl > 200, "worst-case filter is actually long (guard is real)");
        check(fl > 0 && f[fl - 1] == '}', "worst-case filter is still closed JSON");
        check(strstr(f, "\"role\":\"normal\"") != NULL,
              "role survives a worst-case escaped search");
    }

    /* ── hub_add forwards a host action carrying the endpoint field ── */
    cap_clear();
    inbox_set("{\"command\":\"hub_add\",\"fields\":{\"hub_endpoint\":\"newhub:4242\"}}");
    module_handle_event();
    check(cap_contains("\"type\":\"rns.hub.add\"") && cap_contains("newhub:4242"),
          "hub_add forwards rns.hub.add");

    /* ── hub_remove ── */
    cap_clear();
    inbox_set("{\"command\":\"hub_remove\",\"fields\":{\"hub_endpoint\":\"newhub:4242\"}}");
    module_handle_event();
    check(cap_contains("\"type\":\"rns.hub.remove\""), "hub_remove forwards rns.hub.remove");

    /* ── apply_settings forwards the passive toggle ── */
    cap_clear();
    inbox_set("{\"command\":\"apply_settings\",\"fields\":{\"passive\":true}}");
    module_handle_event();
    check(cap_contains("\"type\":\"rns.passive.set\"") && cap_contains("true"),
          "apply_settings forwards rns.passive.set true");

    /* ── ready re-streams a frame ── */
    cap_clear();
    inbox_set("{\"command\":\"ready\"}");
    module_handle_event();
    settle();
    settle();
    check(cap_contains("\"type\":\"ui.graph.set\""), "ready streams a graph frame");

    /* ── The stations as a list: every one known, freshest first ── */
    extern char g_station_req[8][256];
    extern int g_station_reqn;
    void module_tick(void);
    cap_clear();
    inbox_set("{\"command\":\"ready\"}");
    module_handle_event();
    check(cap_contains("\"field\":\"stations\",\"sections\":[{\"title\":\"4 in reach in the last 24 h\""),
          "the list says how many stations are known");
    check(cap_contains("\"title\":\"X3PTZM\",\"subtitle\":\"Station \xc2\xb7 LAN, Bluetooth \xc2\xb7 420 m\""),
          "a station heard here says what it is, how it is heard and how far");
    check(cap_contains("\"just now\",\"Browse\""), "a station with an API is marked to browse");
    check(cap_contains("{\"type\":\"ui.map.status\",\"items\":[]}") && !cap_contains("online now"),
          "nothing said over the map: the counts are the numbers");
    check(cap_contains("\"type\":\"ui.map.markers.clear\"") && cap_contains("\"type\":\"ui.map.status\""),
          "the map is drawn when the page opens");
    check(cap_contains("\"type\":\"ui.map.viewport\",\"lat\":38.7077,\"lon\":-9.1365"),
          "and starts where this phone says it is");

    /* ── One station: how it is reached, and what it shares ── */
    cap_clear();
    inbox_set("{\"command\":\"stations_tap\",\"fields\":{\"stations_id\":\"X3PTZM\"}}");
    module_handle_event();
    check(cap_contains("\"field\":\"s_ways\",\"value\":{\"call\":\"X3PTZM\"") && cap_contains("\"know\":\"heard\""),
          "the ways are handed to the screen as the core gave them");
    check(cap_contains("\"id\":\"room:X562EL:gallery\"") && cap_contains("\"title\":\"Landscapes\""),
          "its public gallery is listed");
    check(cap_contains("\"id\":\"room:X5VK3U:music\",\"icon\":\"lock\"") && cap_contains("private, you are a member"),
          "a private room this profile belongs to is listed, with a lock");
    check(cap_contains("\"type\":\"ui.screen.open\",\"name\":\"Station\",\"title\":\"X3PTZM\""), "the station screen opens");

    cap_clear();
    inbox_set("{\"command\":\"s_offers_tap\",\"fields\":{\"s_offers_id\":\"profile\"}}");
    module_handle_event();
    check(cap_contains("\"type\":\"ui.profile.open\",\"callsign\":\"X3PTZM\""), "Profile and messages opens the host profile");

    cap_clear();
    inbox_set("{\"command\":\"s_offers_tap\",\"fields\":{\"s_offers_id\":\"room:X562EL:gallery\"}}");
    module_handle_event();
    check(cap_contains("\"field\":\"r_folders\"") && cap_contains("\"title\":\"Coast and city\",\"subtitle\":\"2 items\""),
          "a gallery lists its events by name and count");
    check(cap_contains("\"name\":\"Room\",\"title\":\"Gallery\""), "the room screen opens");

    cap_clear();
    g_station_reqn = 0;
    inbox_set("{\"command\":\"r_folders_tap\",\"fields\":{\"r_folders_id\":\"f:ab12cd\"}}");
    module_handle_event();
    check(cap_contains("\"field\":\"f_media\",\"value\":{\"layout\":\"grid\"") &&
          cap_contains("\"token\":\"file:Uc3nRw8kFa5xPd1qGz7mYb0tJe6vHs2iLoA9XfCqK4E.jpg\",\"preview\":\"file:nYxKzGm4vT2pQ8dW5jR7cL0aFbNs9hUe3oXiC6EkM1w.jpg\",\"title\":\"the mast\""),
          "a gallery folder is a grid of its files by token");
    check(cap_contains("\"label\":\"Coast and city\",\"value\":\"1 to 2 of 2\""), "the folder says its name and count");
    check(cap_contains("\"field\":\"f_more__hidden\",\"value\":true"), "no next page when everything is shown");
    {
        int named = 0;
        for (int i = 0; i < g_station_reqn; i++)
            if (strstr(g_station_req[i], "ble") || strstr(g_station_req[i], "lan") || strstr(g_station_req[i], "rns")) named = 1;
        check(!named, "no request names a bearer");
    }

    /* ── Back goes up one level ── */
    cap_clear();
    inbox_set("{\"command\":\"screen_closed\"}");
    module_handle_event();
    check(cap_contains("\"type\":\"ui.screen.open\",\"name\":\"Room\""), "back from a folder shows its room");
    cap_clear();
    inbox_set("{\"command\":\"screen_closed\"}");
    module_handle_event();
    check(cap_contains("\"type\":\"ui.screen.open\",\"name\":\"Station\""), "back from a room shows its station");
    cap_clear();
    inbox_set("{\"command\":\"screen_closed\"}");
    module_handle_event();
    check(!cap_contains("ui.screen.open"), "back from the station is the list");
    inbox_set("{\"command\":\"stations_tap\",\"fields\":{\"stations_id\":\"X3PTZM\"}}");
    module_handle_event();
    inbox_set("{\"command\":\"s_offers_tap\",\"fields\":{\"s_offers_id\":\"room:X562EL:gallery\"}}");
    module_handle_event();
    inbox_set("{\"command\":\"r_folders_tap\",\"fields\":{\"r_folders_id\":\"f:ab12cd\"}}");
    module_handle_event();

    /* ── core.station redraws the screen that is open, the room does not ── */
    cap_clear();
    event_push("core.station");
    module_handle_event();
    check(cap_contains("\"field\":\"f_media\"") && !cap_contains("ui.graph.set"),
          "core.station redraws the open folder and not the graph");
    cap_clear();
    event_push("core.monitor");
    module_handle_event();
    check(!cap_contains("\"field\":\"stations\""), "a heard packet does not redraw the list at once");
    settle();
    settle();
    check(cap_contains("\"field\":\"stations\""), "the list redraws within seconds of something moving");
    settle();
    settle();
    cap_clear();
    settle();
    check(cap_count() == 0, "and not again while nothing moves");

    /* ── this phone is a station too ─────────────────────────────────── */
    {
        extern int g_host_serving;
        extern char g_set_pref[];
        cap_clear();
        inbox_set("{\"command\":\"screen_closed\"}"); module_handle_event();
        inbox_set("{\"command\":\"screen_closed\"}"); module_handle_event();
        inbox_set("{\"command\":\"screen_closed\"}"); module_handle_event();
        cap_clear();
        event_push("core.monitor"); module_handle_event(); settle();
        check(cap_contains("\"id\":\"X1MINE\"") && cap_contains("\"title\":\"This phone\"") &&
              cap_contains("\"Private\""), "the list starts with this phone, private until its owner says");
        cap_clear();
        inbox_set("{\"command\":\"stations_tap\",\"fields\":{\"stations_id\":\"X1MINE\"}}");
        module_handle_event();
        check(cap_contains("host:toggle") && cap_contains("host:gallery") && cap_contains("host:music") &&
              cap_contains("host:library") && !cap_contains("\"id\":\"profile\""),
              "its page has the switch and the three things to share, not a profile row");
        check(cap_contains("\"id\":\"host:place\"") && cap_contains("Not on the map") &&
              cap_contains("No position yet") && cap_contains("\"id\":\"host:place_set\""),
              "with no place known it says why it is not on the map, and offers the settings");
        cap_clear();
        inbox_set("{\"command\":\"s_offers_tap\",\"fields\":{\"s_offers_id\":\"host:place_set\"}}");
        module_handle_event();
        check(cap_contains("\"type\":\"wapp.open\",\"wapp\":\"host:position\""),
              "the settings row opens the host page for the position");
        {
            extern const char *g_host_place;
            const char *was = g_host_place;
            g_host_place = ",\"place\":\"off\"";
            cap_clear();
            event_push("core.station"); module_handle_event();
            check(cap_contains("Position sharing is off"), "sharing switched off is said as that");
            g_host_place = ",\"place\":\"gps\",\"place_pos\":\"40.25000,-8.35000\",\"place_half\":5566,"
                           "\"place_acc\":10000,\"place_ts\":1700000000";
            cap_clear();
            event_push("core.station"); module_handle_event();
            check(cap_contains("On the map, within 10 km") && cap_contains("Position from "),
                  "with a place the page says how near and how old");
            cap_clear();
            inbox_set("{\"command\":\"s_offers_tap\",\"fields\":{\"s_offers_id\":\"host:place\"}}");
            module_handle_event();
            check(cap_contains("ui.screen.close") &&
                  cap_contains("\"type\":\"ui.map.locate\",\"lat\":40.25000,\"lon\":-8.35000") &&
                  cap_contains("\"id\":\"pl:X1MINE\""), "a tap shows this phone on the map");
            cap_clear();
            inbox_set("{\"command\":\"ready\"}"); module_handle_event();
            check(cap_contains("\"type\":\"ui.map.marker\",\"id\":\"pl:X1MINE\",\"lat\":40.25000,\"lon\":-8.35000") &&
                  cap_contains("This phone") && cap_contains("\"On the map\""),
                  "this phone has its own marker, where everyone else sees it");
            g_host_place = was;
            cap_clear();
            inbox_set("{\"command\":\"stations_tap\",\"fields\":{\"stations_id\":\"X1MINE\"}}");
            module_handle_event();
        }
        check(cap_contains("\"here\":true"), "and no route to itself");
        inbox_set("{\"command\":\"s_offers_tap\",\"fields\":{\"s_offers_id\":\"host:toggle\"}}");
        module_handle_event();
        check(strcmp(g_set_pref, "hostStation=1") == 0 && g_host_serving, "the switch asks the core to answer visitors");
        cap_clear();
        event_push("core.station"); module_handle_event();
        check(cap_contains("Others can browse this phone"), "and the page says so when the core did");
        cap_clear();
        inbox_set("{\"command\":\"s_offers_tap\",\"fields\":{\"s_offers_id\":\"host:music\"}}");
        module_handle_event();
        check(cap_contains("\"type\":\"station.share\",\"kind\":\"music\""), "sharing music asks the host to pick and file it");
        /* A room of its own: who sees it, the people added, stop sharing. */
        cap_clear();
        inbox_set("{\"command\":\"s_offers_tap\",\"fields\":{\"s_offers_id\":\"room:X5OWNR:gallery\"}}");
        module_handle_event();
        check(cap_contains("own:vis") && cap_contains("Only people you add see this") &&
              cap_contains("\"id\":\"m:X1PAL\"") && cap_contains("own:add") && cap_contains("own:close"),
              "the owner's room shows its audience, the people added and how to stop");
        cap_clear();
        inbox_set("{\"command\":\"r_folders_tap\",\"fields\":{\"r_folders_id\":\"own:vis\"}}");
        module_handle_event();
        check(cap_contains("\"type\":\"station.manage\",\"room\":\"X5OWNR\",\"action\":\"public\""),
              "a tap on the audience opens a private room to everybody");
        cap_clear();
        inbox_set("{\"command\":\"r_folders_tap\",\"fields\":{\"r_folders_id\":\"m:X1PAL\"}}");
        module_handle_event();
        check(cap_contains("ui.prompt") && !cap_contains("station.manage"), "removing a person is asked first");
        cap_clear();
        inbox_set("{\"command\":\"prompt\",\"fields\":{\"prompt_id\":\"m:X1PAL\",\"prompt_input\":\"\"}}");
        module_handle_event();
        check(cap_contains("\"action\":\"remove\",\"member\":\"X1PAL\""), "and done on yes");
        cap_clear();
        inbox_set("{\"command\":\"prompt\",\"fields\":{\"prompt_id\":\"own:add\",\"prompt_input\":\"X1NEW\"}}");
        module_handle_event();
        check(cap_contains("\"action\":\"add\",\"member\":\"X1NEW\""), "a person is added by callsign");
    }

    /* ── The map of every station, and the drawer's search and chips ── */
    {
        extern unsigned long long g_now;
        extern char g_archive[16384], g_names[2048], g_names_q[256], g_followed_kind[64];
        void al_stamp(char *out, unsigned cap, unsigned long long epoch);
        char st[24], st2[24], st3[24], st4[24], w1[300], w2[300], w3[300], w4[300], w5[300], w6[300], w7[300], w8[300];
        const char *bar = "\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88";
        al_stamp(st, sizeof st, g_now - 3600);
        snprintf(w1, sizeof w1, "{\"t\":\"identity\",\"f\":\"X3ARCH\",\"ts\":\"%s\",\"nick\":\"Hill\",\"pos\":\"38.7200,-9.1400\",\"k\":\"npub1arch\",\"sig\":\"x\"}", st);
        snprintf(w2, sizeof w2, "{\"t\":\"service\",\"f\":\"X3ARCH\",\"ts\":\"%s\",\"serve\":\"archive,relay\",\"source\":\"solar\",\"sig\":\"x\"}", st);
        snprintf(w3, sizeof w3, "{\"t\":\"identity\",\"f\":\"X3SQR1\",\"ts\":\"%s\",\"pos\":\"38%s,-9%s\",\"sig\":\"x\"}", st, bar, bar);
        snprintf(w4, sizeof w4, "{\"t\":\"identity\",\"f\":\"X3SQR2-1\",\"ts\":\"%s\",\"nick\":\"Twin\",\"pos\":\"38%s,-9%s\",\"sig\":\"x\"}", st, bar, bar);
        snprintf(w5, sizeof w5, "{\"t\":\"identity\",\"f\":\"X1KEYD\",\"ts\":\"%s\",\"nick\":\"Ana\",\"k\":\"npub1keyd\",\"sig\":\"x\"}", st);
        /* Newer, and directed: the archiver's claim to the names keeper. It
         * says nothing of what it serves and must not wipe serve:archive. */
        al_stamp(st2, sizeof st2, g_now - 1800);
        snprintf(w6, sizeof w6, "{\"t\":\"service\",\"f\":\"X3ARCH\",\"d\":\"X3KEEP\",\"ts\":\"%s\",\"dial\":\"1.2.3.4\",\"sig\":\"x\"}", st2);
        /* Heard of three days ago (a lab's test phone, say): history, which
         * is the archivers' to keep (a search asks them), not this copy's.
         * Seven months ago: the same. */
        al_stamp(st3, sizeof st3, g_now - 3 * 86400);
        snprintf(w7, sizeof w7, "{\"t\":\"identity\",\"f\":\"X1OLDY\",\"ts\":\"%s\",\"nick\":\"Oldie\",\"pos\":\"38.7300,-9.1500\",\"sig\":\"x\"}", st3);
        al_stamp(st4, sizeof st4, g_now - 210 * 86400);
        snprintf(w8, sizeof w8, "{\"t\":\"identity\",\"f\":\"X1GONE\",\"ts\":\"%s\",\"nick\":\"Gone\",\"pos\":\"38.7400,-9.1600\",\"sig\":\"x\"}", st4);
        snprintf(g_archive, sizeof g_archive,
                 "[{\"id\":\"a7\",\"type\":\"identity\",\"sig\":\"verified\",\"packet\":%s},"
                 "{\"id\":\"a8\",\"type\":\"identity\",\"sig\":\"verified\",\"packet\":%s},"
                 "{\"id\":\"a1\",\"type\":\"identity\",\"sig\":\"verified\",\"packet\":%s},"
                 "{\"id\":\"a2\",\"type\":\"service\",\"sig\":\"verified\",\"packet\":%s},"
                 "{\"id\":\"a3\",\"type\":\"identity\",\"sig\":\"verified\",\"packet\":%s},"
                 "{\"id\":\"a4\",\"type\":\"identity\",\"sig\":\"verified\",\"packet\":%s},"
                 "{\"id\":\"a5\",\"type\":\"identity\",\"sig\":\"verified\",\"packet\":%s},"
                 "{\"id\":\"a6\",\"type\":\"service\",\"sig\":\"verified\",\"packet\":%s}]",
                 w7, w8, w6, w1, w2, w3, w4, w5);
        check(strstr(g_followed_kind, "identity") && strstr(g_followed_kind, "service"),
              "identities and service announcements are followed, from anyone");

        /* Two minutes on, the copy is brought up to date behind the page. */
        g_now += 300;
        cap_clear();
        settle();
        settle();
        settle();
        check(cap_contains("\"id\":\"pl:X3ARCH\"") && cap_contains("\"lat\":38.7200,\"lon\":-9.1400") &&
              cap_contains("{\"id\":\"message\",\"label\":\"Message\"}") && !cap_contains("\"label\":\"Open\""),
              "a station at its point, offering Visit and Message (it published a key), never Open");
        check(cap_contains("\"heard\":"), "a marker says when it was heard, for the map's live ring and popup");
        check(cap_contains("{\"id\":\"keep\",\"label\":\"Keep my messages here\"}") &&
              cap_contains("\"tags\":[\"Archive\",\"Relay\",\"Solar\"]") && cap_contains("\"coords\":false"),
              "an archiver offers to keep this phone's messages; its tags are chips in the popup");
        check(cap_contains("\"id\":\"pl:X3SQR1\"") && cap_contains("\"id\":\"pl:X3SQR2\"") &&
              cap_contains("\"lat\":38.5000,\"lon\":-9.5000") && cap_contains("Within 111 km") &&
              !cap_contains("sq:"),
              "two in one square: a marker each at its middle, for the map to fan out");
        check(!cap_contains("\"id\":\"pl:X1OLDY\"") && !cap_contains("\"title\":\"X1OLDY\"") &&
              !cap_contains("\"id\":\"pl:X1GONE\""),
              "somebody not heard of today is neither on the map nor in the list");
        check(cap_contains("\"id\":\"pl:X3ARCH\"") && cap_contains("\"kind\":\"archive\"") &&
              cap_contains("{\"id\":\"visit\",\"label\":\"Visit\"}"),
              "an archiver is marked as one, and offers Visit");
        check(cap_contains("\"title\":\"X3ARCH\"") && cap_contains("\"action\":\"st_visit\",\"actionLabel\":\"Visit\""),
              "its row's button is Visit too");
        check(cap_contains("Hill \\u00b7 Archives \\u00b7 Relays \\u00b7 Solar") ||
              cap_contains("Hill \xc2\xb7 Archives \xc2\xb7 Relays \xc2\xb7 Solar"),
              "a row says what the station serves and runs on");
        check(cap_contains("\"title\":\"X1KEYD\"") && cap_contains("\"action\":\"st_msg\",\"actionLabel\":\"Message\""),
              "a person never placed is listed, with Message when they can be messaged");
        check(cap_contains("\"title\":\"X3SQR1\"") && !cap_contains("\"label\":\"Open\""),
              "no Open anywhere");
        check(cap_contains("\"type\":\"ui.map.filter\",\"items\":[{\"id\":\"all\",\"label\":\"All\"") &&
              cap_contains("{\"id\":\"archive\",\"label\":\"Archives\",\"count\":1,\"on\":false}") &&
              cap_contains("{\"id\":\"people\",\"label\":\"People\"") && cap_contains("{\"id\":\"other\",\"label\":\"Stations\""),
              "the filter over the map: All, People, Archives, Stations, with counts");
        check(!cap_contains("\"id\":\"serve:archive\",\"label\"") &&
              cap_contains("\"id\":\"reach:local\",\"label\":\"Nearby\",\"count\":2") &&
              cap_contains("\"id\":\"source:solar\",\"label\":\"Solar\",\"count\":1"),
              "the chips: how stations are heard, what they serve and run on, with how many");

        cap_clear();
        inbox_set("{\"command\":\"map_filter\",\"id\":\"archive\"}");
        module_handle_event();
        check(cap_contains("\"title\":\"1 of 8 in reach in the last 24 h\"") && cap_contains("\"title\":\"X3ARCH\"") &&
              !cap_contains("\"title\":\"X3SQR1\"") && cap_contains("{\"id\":\"archive\",\"label\":\"Archives\",\"count\":1,\"on\":true}"),
              "Archives: only the archivers in the list, the filter on");
        cap_clear();
        settle();
        check(cap_contains("\"id\":\"pl:X3ARCH\"") && !cap_contains("\"id\":\"pl:X3SQR1\""), "and on the map");
        cap_clear();
        inbox_set("{\"command\":\"map_filter\",\"id\":\"all\"}");
        module_handle_event();
        check(cap_contains("\"title\":\"8 in reach in the last 24 h\""), "All: every station heard of today");
        check(cap_contains("\"title\":\"CT1LIC\""), "a licensed station the core counts is listed too");
        {
            /* Somebody online a minute ago with nothing in the archive goes
             * quiet: the core's day stops naming them, and so does the list
             * (a row kept their minute for a day, and Mesh counted more
             * than the launcher). */
            extern int g_active_quiet;
            int wst_active_sync(void);
            g_active_quiet = 1;
            wst_active_sync();
            cap_clear();
            inbox_set("{\"command\":\"stations_search\",\"fields\":{\"stations_query\":\"\"}}");
            module_handle_event();
            check(cap_contains("\"title\":\"7 in reach in the last 24 h\""),
                  "who the core stops naming stops counting here too");
            g_active_quiet = 0;
            wst_active_sync();
        }
        {
            /* Whoever the gateways brought in is listed with the network
             * they are on, a pill for each network; All is everybody a
             * message can get to, so a Telegram account is under its own
             * pill only, and an e-mail address is nobody a map lists. */
            extern int g_bridged;
            int wst_active_sync(void);
            g_bridged = 1;
            wst_active_sync();
            cap_clear();
            inbox_set("{\"command\":\"stations_search\",\"fields\":{\"stations_query\":\"\"}}");
            module_handle_event();
            check(cap_contains("\"title\":\"12 in reach in the last 24 h\""),
                  "in reach: XPRS, the bot, and those on Meshtastic and APRS; not Telegram");
            check(cap_contains("\"title\":\"MT0C39F654\",\"subtitle\":\"Meshtastic\"") &&
                  cap_contains("\"title\":\"CT9APR\",\"subtitle\":\"APRS\""),
                  "a row of another network says which");
            check(!cap_contains("\"title\":\"TG1234567890\"") && !cap_contains("EXAMPLE.ORG"),
                  "All lists nobody reached through an account");
            check(cap_contains("{\"id\":\"net:meshtastic\",\"label\":\"Meshtastic\",\"count\":2,\"on\":false}") &&
                  cap_contains("{\"id\":\"net:aprs\",\"label\":\"APRS\",\"count\":1,\"on\":false}") &&
                  cap_contains("{\"id\":\"net:telegram\",\"label\":\"Telegram\",\"count\":1,\"on\":false}") &&
                  cap_contains("{\"id\":\"bots\",\"label\":\"Bots\",\"count\":1,\"on\":false}") &&
                  !cap_contains("\"id\":\"net:email\"") && !cap_contains("\"id\":\"net:xprs\""),
                  "a pill for each network somebody is on, and for the bots");
            cap_clear();
            inbox_set("{\"command\":\"map_filter\",\"id\":\"net:meshtastic\"}");
            module_handle_event();
            check(cap_contains("Through a gateway") && !cap_contains("Not heard now\",\"collapsed\":true,\"items\":[{"),
                  "people of another network are a section of their own, not under Not heard now");
            check(cap_contains("\"title\":\"2 of 12 in reach in the last 24 h\"") &&
                  cap_contains("\"title\":\"MT0C39F655\"") && !cap_contains("\"title\":\"X3ARCH\"") &&
                  cap_contains("\"id\":\"MT0C39F654\",\"call\":\"MT0C39F654\"") &&
                  cap_contains("\"action\":\"st_msg\",\"actionLabel\":\"Message\""),
                  "Meshtastic: its nodes alone, each with Message");
            cap_clear();
            inbox_set("{\"command\":\"map_filter\",\"id\":\"net:telegram\"}");
            module_handle_event();
            check(cap_contains("\"title\":\"TG1234567890\",\"subtitle\":\"Telegram\"") &&
                  !cap_contains("\"actionLabel\":\"Message\""),
                  "Telegram: listed under its own pill, with nothing to press");
            cap_clear();
            inbox_set("{\"command\":\"map_filter\",\"id\":\"people\"}");
            module_handle_event();
            check(!cap_contains("\"title\":\"MT0C39F654\"") && !cap_contains("\"title\":\"X2BOTT\""),
                  "People are the people of XPRS");
            g_bridged = 0;
            wst_active_sync();
            cap_clear();
            inbox_set("{\"command\":\"map_filter\",\"id\":\"all\"}");
            module_handle_event();
            check(cap_contains("\"title\":\"8 in reach in the last 24 h\""),
                  "and who the core stops naming is gone again");
        }

        cap_clear();
        inbox_set("{\"command\":\"stations_search\",\"fields\":{\"stations_query\":\"sqr\"}}");
        module_handle_event();
        /* A search reaches every station kept: the eight of today, and the
         * five the gateways brought in a moment ago. */
        check(cap_contains("\"title\":\"2 of 13 stations\"") && cap_contains("\"title\":\"X3SQR1\"") &&
              cap_contains("\"title\":\"X3SQR2\"") && !cap_contains("\"title\":\"X3ARCH\""),
              "a search finds by part of a callsign, any case");
        cap_clear();
        inbox_set("{\"command\":\"stations_search\",\"fields\":{\"stations_query\":\"twin\"}}");
        module_handle_event();
        check(cap_contains("\"title\":\"X3SQR2\"") && !cap_contains("\"title\":\"X3SQR1\""), "and by name");
        cap_clear();
        inbox_set("{\"command\":\"stations_search\",\"fields\":{\"stations_query\":\"oldie\"}}");
        module_handle_event();
        check(!cap_contains("\"title\":\"X1OLDY\"") && strstr(g_names_q, "\"q\":\"oldie\""),
              "somebody heard of days ago is not kept here: a search asks the archivers");
        cap_clear();
        inbox_set("{\"command\":\"stations_search\",\"fields\":{\"stations_query\":\"gone\"}}");
        module_handle_event();
        check(!cap_contains("\"title\":\"X1GONE\""), "somebody not heard of for half a year is forgotten");

        snprintf(g_names, sizeof g_names, "[{\"call\":\"X3ZZZZ\",\"nick\":\"Zed\",\"kind\":\"station\",\"ts\":%llu}]", g_now - 100);
        cap_clear();
        inbox_set("{\"command\":\"stations_search\",\"fields\":{\"stations_query\":\"zed\"}}");
        module_handle_event();
        check(strstr(g_names_q, "\"q\":\"zed\"") && strstr(g_names_q, "\"ask\":true") && cap_contains("\"title\":\"X3ZZZZ\""),
              "what is known nowhere here is asked of the archivers by name");
        cap_clear();
        inbox_set("{\"command\":\"stations_search\",\"fields\":{\"stations_query\":\"\"}}");
        module_handle_event();

        cap_clear();
        inbox_set("{\"command\":\"markers_here\",\"id\":\"pl:X3SQR1\",\"ids\":[\"pl:X3SQR1\",\"pl:X3SQR2\"]}");
        module_handle_event();
        /* X3ZZZZ, found by name above, is a name, not somebody heard: the
         * counts stay the core's 7. A search used to make whoever the
         * archivers' directory named "recent", and the count only grew. */
        check(cap_contains("\"title\":\"2 of 8 in reach in the last 24 h\"") && cap_contains("\"id\":\"area\"") &&
              cap_contains("\"type\":\"ui.drawer\",\"state\":\"half\""),
              "a crowd too big to fan out: the drawer opens on the stations at that point");
        cap_clear();
        inbox_set("{\"command\":\"st_tags_tap\",\"fields\":{\"st_tags_id\":\"area\"}}");
        module_handle_event();
        check(cap_contains("\"title\":\"8 in reach in the last 24 h\"") && !cap_contains("\"id\":\"area\""), "its chip lets go of the square");

        cap_clear();
        inbox_set("{\"command\":\"marker_action\",\"id\":\"pl:X3ARCH\",\"action\":\"message\"}");
        module_handle_event();
        check(cap_contains("\"type\":\"mesh.message\",\"callsign\":\"X3ARCH\""), "Message opens Chat with it");
        cap_clear();
        inbox_set("{\"command\":\"marker_action\",\"id\":\"pl:X3ARCH\",\"action\":\"open\"}");
        module_handle_event();
        check(cap_contains("\"name\":\"Station\",\"title\":\"X3ARCH\"") && cap_contains("\"id\":\"msg\"") &&
              cap_contains("\"title\":\"Show on map\""),
              "Open: its panel, with Message and Show on map");
        cap_clear();
        inbox_set("{\"command\":\"s_offers_tap\",\"fields\":{\"s_offers_id\":\"map\"}}");
        module_handle_event();
        check(cap_contains("\"type\":\"ui.map.locate\",\"lat\":38.7200,\"lon\":-9.1400,\"zoom\":14"),
              "Show on map goes to it");
        cap_clear();
        inbox_set("{\"command\":\"marker_action\",\"id\":\"pl:X3ARCH\",\"action\":\"visit\"}");
        module_handle_event();
        check(cap_contains("\"name\":\"Station\",\"title\":\"X3ARCH\"") && cap_contains("\"type\":\"ui.people.set\",\"field\":\"s_offers\""),
              "Visit: the archiver's page, asked what it offers its visitors");
        cap_clear();
        inbox_set("{\"command\":\"st_visit\",\"fields\":{\"stations_id\":\"X3ARCH\"}}");
        module_handle_event();
        check(cap_contains("\"name\":\"Station\",\"title\":\"X3ARCH\""), "and from its row");
        cap_clear();
        inbox_set("{\"command\":\"stations_tap\",\"fields\":{\"stations_id\":\"X3ARCH\"}}");
        module_handle_event();
        check(cap_contains("\"type\":\"ui.map.locate\",\"lat\":38.7200,\"lon\":-9.1400,\"zoom\":14,\"id\":\"pl:X3ARCH\"") &&
              !cap_contains("\"name\":\"Station\""),
              "a row on the map: its marker, centred and opened");
        /* Keep my messages here: added to this phone's archivers. */
        {
            extern char g_set_pref[128];
            cap_clear();
            inbox_set("{\"command\":\"marker_action\",\"id\":\"pl:X3ARCH\",\"action\":\"keep\"}");
            module_handle_event();
            check(strcmp(g_set_pref, "archivers=X3HOME,X3ARCH") == 0 && cap_contains("X3ARCH keeps your messages now"),
                  "Keep my messages here: added after the archivers already chosen");
            cap_clear();
            settle();
            check(cap_contains("\"id\":\"pl:X3ARCH\"") && cap_contains("\"filled\":true") &&
                  cap_contains("\"Keeps your messages\"") && !cap_contains("\"id\":\"keep\""),
                  "then drawn filled, tagged Keeps your messages, and not offered again");
            cap_clear();
            inbox_set("{\"command\":\"marker_action\",\"id\":\"pl:X3ARCH\",\"action\":\"visit\"}");
            module_handle_event();
            check(cap_contains("\"title\":\"Keeps your messages\""), "its page says so too");
        }
        cap_clear();
        inbox_set("{\"command\":\"st_msg\",\"fields\":{\"stations_id\":\"X1KEYD\"}}");
        module_handle_event();
        check(cap_contains("\"type\":\"mesh.message\",\"callsign\":\"X1KEYD\""), "a row's Message button too");
    }

    /* ── A deep walk is paused, not restarted ──
     * Every few hours the copy is read down to the oldest kept. A phone's
     * archive can take longer than Mesh stays open, and a deep walk that
     * started from the top each time never ended ("Updated" stood still for
     * days on a phone). It saves where it got to; a catch-up due in between
     * pauses it, and it goes on from there. */
    {
        extern unsigned long long g_now, g_archive_top;
        extern int g_archive_gen, g_history_nq;
        extern char g_history_qs[8][400];
        unsigned long long al_epoch(const char *ts);
        int al_json(const char *json, const char *key, char *out, unsigned cap);
        int wst_busy(void);
        /* A walk the blocks above left going (their clock jumps days)
         * ends first, on their small archive. */
        for (int k = 0; k < 40 && wst_busy(); k++) settle();
        g_now += 7 * 3600;                         /* a deep walk is due */
        g_archive_top = g_now - 60;
        g_archive_gen = 3000;                      /* 30 pages, one a minute */
        /* Per page read in a tick: 1 catch-up, 2 deep from the top, 3 deep
         * going on (with its "until"). */
        int kinds[64], nk;
        unsigned long long untils[64];
        #define TICK() do { \
            g_history_nq = 0; module_tick(); nk = 0; \
            for (int i = 0; i < g_history_nq; i++) { \
                char v[32]; \
                int deep = !al_json(g_history_qs[i], "since", v, sizeof v) || al_epoch(v) + 86400ULL < g_now; \
                untils[nk] = al_json(g_history_qs[i], "until", v, sizeof v) ? al_epoch(v) : 0; \
                kinds[nk] = !deep ? 1 : untils[nk] ? 3 : 2; nk++; \
            } } while (0)
        int t, tops = 0, deep_pages = 0, caught = 0, resumed = 0;
        unsigned long long last = 0, again = 0;
        /* The catch-up first, then a few pages of the deep walk. */
        for (t = 0; t < 40 && deep_pages < 6; t++) {
            TICK();
            for (int i = 0; i < nk; i++) {
                if (kinds[i] == 2) tops++;
                if (kinds[i] >= 2) { deep_pages++; last = untils[i]; }
            }
        }
        check(deep_pages >= 6 && tops == 1, "after the catch-up, the deep walk reads down from the top");
        /* Two minutes on: a catch-up is due. The deep walk pauses for it. */
        g_now += 300;
        for (t = 0; t < 40 && !resumed; t++) {
            TICK();
            for (int i = 0; i < nk && !resumed; i++) {
                if (kinds[i] == 1) caught = 1;
                else if (caught) { resumed = kinds[i]; again = untils[i]; }
            }
        }
        check(caught, "a catch-up due pauses the deep walk");
        check(resumed == 3 && again && last && again <= last,
              "then the deep walk goes on from where it stopped, not from the top");
        for (t = 0; t < 80 && wst_busy(); t++) {
            TICK();
            for (int i = 0; i < nk; i++) if (kinds[i] == 2) tops++;
        }
        check(!wst_busy() && tops == 1, "and ends, having started from the top once");
        g_archive_gen = 0;
        #undef TICK
    }

    /* ── the map is kept where it was left (2026-12-07) ── */
    {
        char v[80];
        inbox_set("{\"type\":\"setViewport\",\"lat\":30.00000000000001,\"lon\":-94.921875,\"zoom\":2}");
        module_handle_event();
        uint32_t n = hal_kv_get("view", 4, v, sizeof v - 1);
        printf("  view kept: '%.*s'\n", (int)n, v);
        check(n > 0 && strcmp(v, "30.00000000000001,-94.921875,2") == 0,
              "the map's view is kept when it is moved");
    }

    /* ── the terminal (cli.c) ── */
    {
        extern unsigned long long g_now;
        extern char g_names[2048];
        #define CLI(m) do { cap_clear(); inbox_set(m); module_handle_event(); } while (0)
        g_now += 60;
        CLI("{\"command\":\"cli.ls\",\"cli\":\"nodes\",\"args\":\"\"}");
        check(cap_contains("\"name\":\"nearby\",\"dir\":true,\"type\":\"2 stations\"") &&
              cap_contains("\"name\":\"internet\",\"dir\":true,\"type\":\"1 station\"") &&
              cap_contains("\"name\":\"earlier\"") && !cap_contains("\"name\":\"radio\""),
              "ls: a folder for each distance with stations, none for the others");
        const char *m = cap_at(0);
        check(cap_count() == 1 && strstr(m, "nearby") < strstr(m, "internet") && strstr(m, "internet") < strstr(m, "earlier"),
              "the nearest first");
        CLI("{\"command\":\"cli.ls\",\"cli\":\"nodes\",\"args\":\"nearby\"}");
        m = cap_at(0);
        check(cap_contains("\"name\":\"X3PTZM\"") && cap_contains("\"name\":\"X1NEAR\"") && !cap_contains("X1FAR") &&
              strstr(m, "X3PTZM") < strstr(m, "X1NEAR"), "the stations of one distance, newest first");
        CLI("{\"command\":\"cli.ls\",\"cli\":\"nodes\",\"args\":\"nearby/X3PTZM\"}");
        printf("  %s\n", cap_at(0));
        check(cap_contains("49.7 8.6  within 10 km"), "its place without the hidden digits");
        check(cap_contains("archive  relay") && cap_contains("\"name\":\"version\"") && cap_contains("1.2.3"), "its details");
        check(cap_contains("2 stations  the stations it hears"), "and the stations it hears");
        CLI("{\"command\":\"cli.ls\",\"cli\":\"nodes\",\"args\":\"nearby/X3PTZM/hears\"}");
        check(cap_contains("\"name\":\"X3DEEP\",\"dir\":true") && cap_contains("\"name\":\"X1NEAR\""), "a folder of them");
        CLI("{\"command\":\"cli.ls\",\"cli\":\"nodes\",\"args\":\"nearby/X3PTZM/hears/X3DEEP\"}");
        check(cap_contains("\"name\":\"kind\"") && !cap_contains("\"none\":true"), "and into one of them");
        CLI("{\"command\":\"cli.ls\",\"cli\":\"nodes\",\"args\":\"nearby/X3PTZM/hears/X1FAR\"}");
        check(cap_contains("\"none\":true"), "not into one it does not hear");
        CLI("{\"command\":\"cli.ls\",\"cli\":\"nodes\",\"args\":\"moon\"}");
        check(cap_contains("\"none\":true"), "nor into a folder there is not");
        CLI("{\"command\":\"cli.ls\",\"cli\":\"nodes\",\"args\":\"nearby/X1NOBODY\"}");
        check(cap_contains("\"none\":true"), "nor a station nobody knows");
        strcpy(g_names, "[{\"call\":\"X5HILL\",\"nick\":\"Hill club\",\"kind\":\"group\",\"ts\":1795000000},"
                        "{\"call\":\"X3OLDY\",\"nick\":\"Hill\",\"kind\":\"station\",\"ts\":1795000000}]");
        CLI("{\"command\":\"cli.run\",\"cli\":\"find\",\"args\":\"hill\"}");
        check(cap_contains("\"name\":\"earlier/X3OLDY\"") && !cap_contains("X5HILL"), "find: a station by its name, no group");
        CLI("{\"command\":\"cli.run\",\"cli\":\"find\",\"args\":\"ptz\"}");
        check(cap_contains("\"name\":\"nearby/X3PTZM\""), "and one present, with its folder");
        CLI("{\"command\":\"cli.run\",\"cli\":\"node\",\"args\":\"x3ptzm\"}");
        check(cap_contains("\"name\":\"version\""), "node: the details from anywhere");
        CLI("{\"command\":\"cli.run\",\"cli\":\"node\",\"args\":\"X9\"}");
        check(cap_contains("not known here"), "node: nobody");
        CLI("{\"command\":\"cli.tab\",\"cli\":\"node\",\"args\":\"x3p\"}");
        check(cap_contains("\"value\":\"X3PTZM\""), "Tab");
        strcpy(g_names, "[]");
    }

    /* ── Somebody a radio of this device hears ── */
    {
        extern int g_radio_row;
        extern unsigned long long g_now;
        int wst_row(const char *call, char *out, unsigned cap);
        char row[600] = "";
        g_radio_row = 1;
        g_now += 120;
        cap_clear();
        inbox_set("{\"command\":\"ready\"}");
        for (int k = 0; k < 30; k++) settle();
        g_now += 30;                       /* listed first, placed at the next look */
        for (int k = 0; k < 10; k++) settle();
        check(wst_row("CT4WX", row, sizeof row) && strstr(row, "38.7000"), "by radio: its place is known from what it said");
        check(cap_contains("\"title\":\"By radio\""), "by radio: a group of its own");
        const char *at = 0;
        for (int k = 0; k < 4000 && !at; k++) at = strstr(cap_at(k), "\"title\":\"CT4WX\"");
        const char *end = at ? strchr(at, '}') : 0;
        const char *visit = at ? strstr(at, "st_visit") : 0;
        check(at && (!visit || visit > end), "by radio: nothing to visit");
        g_radio_row = 0;
    }

    /* ── A pass that changes nothing asks the store nothing ──
     * Who is active and who is heard were compared with the table a row at
     * a time: a statement per station at every pass, a few thousand a
     * minute on a phone, on the thread that draws (performance.md 8.52).
     * The compared values are kept in memory; so is a start on a table
     * already in shape. Four hundred people are active here. */
    {
        unsigned long wst_db_calls(void);
        int wst_active_sync(void), wst_busy(void), wst_total(void);
        void module_init(void);
        for (int k = 0; k < 200 && wst_busy(); k++) settle();
        {
            extern unsigned long long g_now, g_archive_top;
            extern int g_archive_gen;
            g_archive_gen = 3000;
            g_archive_top = g_now - 60;            /* four hundred said something today */
        }
        /* Until the table says what the core says (those no longer named
         * are let go sixty-four a pass). */
        unsigned long a = 0, b = 1;
        for (int k = 0; k < 40 && b != a; k++) {
            a = wst_db_calls();
            wst_active_sync();
            b = wst_db_calls();
        }
        int known = wst_total();
        a = wst_db_calls();
        wst_active_sync();
        b = wst_db_calls();
        printf("  %d stations known; statements for a pass with nothing new: %lu\n", known, b - a);
        check(known >= 300, "hundreds of stations are known");
        check(b - a == 0, "a pass over the active that changes nothing sends no statement");
        a = wst_db_calls();
        module_init();
        wst_active_sync();
        b = wst_db_calls();
        printf("  statements for a start and its first pass: %lu\n", b - a);
        check(b - a <= 40, "a start reads the table in pages, not a row per station");
        check(wst_total() == known, "and knows the same stations after it");
    }

    printf(g_fail ? "\nRESULT: FAIL\n" : "\nRESULT: PASS\n");
    return g_fail;
}
