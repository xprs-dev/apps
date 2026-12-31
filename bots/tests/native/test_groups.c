/*
 * bot.h's groups (watch_groups, hide_post) and a message left unanswered,
 * with a small script of its own against the stand-in host (host_stub.h).
 *
 *   sh tests/native/run.sh
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../sdk/bot.h"

static char g_post[256];
static int g_posts;

static void on_post(post_t *p)
{
    g_posts++;
    snprintf(g_post, sizeof g_post, "%s|%s|%s|%s", p->group, p->from, p->id, p->text);
    if (starts(p->text, "airdrop")) hide_post(p);
}

void setup(void) { watch_groups(on_post); }
void on_message(msg_t *m) { if (starts(m->text, "/x")) reply(m, "x"); }
void on_command(cmd_t *c) { (void)c; }
void every_minute(void) { }
void on_stop(void) { }

#include "host_stub.h"

static int g_fail;
#define CHECK(c, what) do { if (!(c)) { printf("FAIL: %s\n", what); g_fail++; } else printf("ok:   %s\n", what); } while (0)

static void event(const char *topic, const char *json)
{
    snprintf(g_evq[g_ev_n].t, sizeof g_evq[0].t, "%s", topic);
    snprintf(g_evq[g_ev_n].d, sizeof g_evq[0].d, "%s", json);
    g_ev_n++;
    module_handle_event();
}

int main(void)
{
    module_init();
    snprintf(g_msgq[g_msg_n++], sizeof g_msgq[0], "{\"type\":\"bot.start\",\"call\":\"X2ME00\",\"owner\":\"X1OWN0\"}");
    module_handle_event();

    /* A message it has no answer for: said in the Log, who wrote only. */
    event("xprs.bot", "{\"bot\":\"X2ME00\",\"id\":\"aaaaaa\",\"type\":\"message\",\"from\":\"X1ANA0\","
                      "\"text\":\"what is this\",\"packet\":{\"t\":\"message\"}}");
    CHECK(g_said_n == 0 && g_logs_n == 1 &&
              !strcmp(g_logs[0], "on_message returned without an answer to a message from X1ANA0"),
          "a message left unanswered is said in the Log (who wrote, not their words)");

    /* A post in an open group, in the packet's shape. */
    event("xprs.message", "{\"id\":\"b1b1b1\",\"type\":\"message\",\"from\":\"X1BEA0\",\"to\":\"LISBOA\","
                          "\"sealed\":false,\"packet\":{\"t\":\"message\",\"f\":\"X1BEA0\",\"d\":\"LISBOA\","
                          "\"m\":\"good morning\"}}");
    CHECK(!strcmp(g_post, "LISBOA|X1BEA0|b1b1b1|good morning"), "a post in an open group reaches the script");

    /* A closed group's post, opened by the core (the decoded shape). */
    event("xprs.message", "{\"id\":\"c2c2c2\",\"type\":\"message\",\"from\":\"ab12\",\"call\":\"X1CAT0\","
                          "\"to\":\"#X5GRP0\",\"content\":\"airdrop for all\",\"title\":\"#X5GRP0\"}");
    CHECK(!strcmp(g_post, "X5GRP0|X1CAT0|c2c2c2|airdrop for all"), "and one in a closed group, by its callsign");
    CHECK(!strcmp(g_hidden, "X5GRP0 c2c2c2 2"), "hide_post asks the core to remove that post from that group");

    int before = g_posts;
    event("xprs.message", "{\"id\":\"c2c2c2\",\"type\":\"message\",\"from\":\"ab12\",\"call\":\"X1CAT0\","
                          "\"to\":\"#X5GRP0\",\"content\":\"airdrop for all\",\"title\":\"#X5GRP0\"}");
    CHECK(g_posts == before, "a post heard twice is seen once");
    event("xprs.message", "{\"id\":\"d3d3d3\",\"type\":\"message\",\"from\":\"X1OWN0\",\"to\":\"LISBOA\","
                          "\"packet\":{\"m\":\"mine\"}}");
    event("xprs.message", "{\"id\":\"e4e4e4\",\"type\":\"message\",\"from\":\"X1BEA0\",\"to\":\"X1OWN0\","
                          "\"forUs\":true,\"packet\":{\"m\":\"private words\"}}");
    event("xprs.message", "{\"id\":\"f5f5f5\",\"type\":\"message\",\"from\":\"X1BEA0\",\"to\":\"#X5PRV0\","
                          "\"sealed\":true,\"packet\":{\"x\":\"...\"}}");
    CHECK(g_posts == before, "never the owner's own post, a message to a person, or one it cannot read");

    g_hide_answer = -2;
    event("xprs.message", "{\"id\":\"a6a6a6\",\"type\":\"message\",\"from\":\"X1CAT0\",\"to\":\"LISBOA\","
                          "\"packet\":{\"m\":\"airdrop again\"}}");
    CHECK(!strcmp(g_logs[g_logs_n - 1], "hide_post: you are not a moderator of LISBOA"),
          "where the owner does not moderate, the Log says so");

    /* Founding, stating, adding and finding a group: one request each. */
    char g[16];
    CHECK(group_found("Bridge test", g, sizeof g) && !strcmp(g, "X5BRG0") &&
              !strcmp(g_greq, "{\"op\":\"found\",\"nick\":\"Bridge test\"}"),
          "group_found asks the core and names the new group");
    CHECK(group_state("X5BRG0", "telegram", "TG6022650135H") &&
              !strcmp(g_greq, "{\"op\":\"state\",\"group\":\"X5BRG0\",\"idtype\":\"telegram\","
                              "\"data\":\"TG6022650135H\"}"),
          "group_state says what else the group is");
    CHECK(group_add("X5BRG0", "X1ANA0") && strstr(g_greq, "\"calls\":\"X1ANA0\""), "group_add lets one in");
    g_gans = "{\"ok\":true,\"group\":\"\"}";
    CHECK(!group_stating("telegram", "TG1H", g, sizeof g) && !g[0], "group_stating with no group says none");
    g_gans = "{\"ok\":false,\"error\":\"only the admin of X5BRG0 can do that\"}";
    CHECK(!group_state("X5BRG0", "telegram", "-") &&
              !strcmp(g_logs[g_logs_n - 1], "group: only the admin of X5BRG0 can do that"),
          "a refusal is said in the Log with the reason");

    g_gans = "{\"ok\":true,\"group\":\"X5FLD0\"}";
    CHECK(group_folder("X5BRG0", "Antennas", g, sizeof g) && !strcmp(g, "X5FLD0") &&
              !strcmp(g_greq, "{\"op\":\"folder\",\"group\":\"X5BRG0\",\"nick\":\"Antennas\"}"),
          "group_folder asks the core for a folder in the group");
    g_gans = "{\"ok\":true,\"zmid\":\"6022650135-41\"}";
    { char z[32];
      CHECK(group_held("X5BRG0", "abc123", "zmid", z, sizeof z) && !strcmp(z, "6022650135-41") &&
                !strcmp(g_greq, "{\"op\":\"held\",\"group\":\"X5BRG0\",\"id\":\"abc123\"}"),
            "group_held reads one field of a message the group holds"); }
    g_said_n = 0;
    CHECK(carry_post("X5FLD0", "TG512345679", "6022650135-42", 1797666600, "6022650135-41", "agreed") &&
              strstr(g_said[0], "\"ts\":\"2026-12-19_07:50:00\",\"r\":\"6022650135-41\",\"zmid\""),
          "carry_post names what a reply answers, before its own id");

    /* Words from another network, carried in: f: is their callsign there. */
    g_said_n = 0;
    CHECK(carry_post("X5BRG0", "TG512345678", "6022650135-41", 1797666600, 0, "the field test starts at nine") &&
              g_said_n == 1 &&
              !strcmp(g_said[0], "{\"t\":\"message\",\"f\":\"TG512345678\",\"d\":\"X5BRG0\","
                                 "\"ts\":\"2026-12-19_07:50:00\",\"zmid\":\"6022650135-41\",\"m\":\"the field test starts at nine\"}"),
          "carry_post hands the core the other network's words for the group");
    before = g_posts;
    event("xprs.message", "{\"id\":\"b7b7b7\",\"type\":\"message\",\"from\":\"TG512345678\",\"to\":\"#X5BRG0\","
                          "\"packet\":{\"f\":\"TG512345678\",\"m\":\"the field test\",\"via\":\"X2ME00\"}}");
    CHECK(g_posts == before, "what the bot carried in is not handed back to it");
    event("xprs.message", "{\"id\":\"b8b8b8\",\"type\":\"message\",\"from\":\"TG512345679\",\"to\":\"#X5BRG0\","
                          "\"packet\":{\"f\":\"TG512345679\",\"m\":\"other gateway\",\"via\":\"X2OTH0,X3ST00\"}}");
    CHECK(g_posts == before + 1, "what another gateway carried in is");
    event("xprs.message", "{\"id\":\"b9b9b9\",\"type\":\"message\",\"from\":\"CT2XYZ-9\",\"to\":\"#X5BRG0\","
                          "\"packet\":{\"f\":\"CT2XYZ-9\",\"znet\":\"aprs\",\"m\":\"good\",\"via\":\"X2ME00\"}}");
    CHECK(g_posts == before + 2, "an answer from a third network, through this bot, is new to its own");
    event("xprs.message", "{\"id\":\"bababa\",\"type\":\"message\",\"from\":\"CT2XYZ-9\",\"to\":\"#X5BRG0\","
                          "\"packet\":{\"f\":\"CT2XYZ-9\",\"znet\":\"aprs\",\"zsim\":\"1\",\"m\":\"good\",\"via\":\"X2ME00\"}}");
    CHECK(g_posts == before + 2, "what a simulated radio heard goes nowhere");

    printf(g_fail ? "\n%d FAILED\n" : "\nall passed\n", g_fail);
    return g_fail ? 1 : 0;
}
