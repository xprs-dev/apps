/* Host test of sdk/wapp_xprs.h: cc -o /tmp/t sdk/tests/test_wapp_xprs.c && /tmp/t */
#include <stdio.h>
#include <string.h>
#include "../wapp_xprs.h"
int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)
int main(void) {
  char v[200];
  const char *row = "{\"id\":\"ab12cd\",\"sig\":\"verified\",\"packet\":{\"t\":\"message\",\"f\":\"X1QZ3N\",\"m\":\"say \\\"hi\\\" \\u00e9 \\ud83d\\ude00 x\",\"sig\":\"KKK\"},\"wire\":\"x\"}";
  CHECK(pkt_get(row, "f", v, sizeof v) && !strcmp(v, "X1QZ3N"), "f '%s'", v);
  CHECK(pkt_get(row, "m", v, sizeof v) && !strcmp(v, "say \"hi\" \xc3\xa9 \xf0\x9f\x98\x80 x"), "m '%s'", v);
  CHECK(pkt_get(row, "sig", v, sizeof v) && !strcmp(v, "KKK"), "packet's sig, not the row's: '%s'", v);
  CHECK(!pkt_get(row, "d", v, sizeof v) && !v[0], "absent d");
  CHECK(pkt_get("{\"t\":\"ping\",\"f\":\"A\"}", "t", v, sizeof v) && !strcmp(v, "ping"), "bare packet '%s'", v);
  CHECK(pkt_get(row, "m", v, 6) && !strcmp(v, "say \""), "truncates safely '%s'", v);
  char p[200] = "";
  pkt_put(p, sizeof p, "t", "command");
  pkt_put(p, sizeof p, "d", "X3AAAA");
  pkt_put(p, sizeof p, "only", "");
  pkt_put(p, sizeof p, "m", "a \"quote\"\n");
  unsigned n = pkt_end(p, sizeof p);
  CHECK(n && !strcmp(p, "{\"t\":\"command\",\"d\":\"X3AAAA\",\"m\":\"a \\\"quote\\\"\\n\"}"), "built %s", p);
  /* row_get reads the row's own keys, never the packet's. */
  CHECK(row_get(row, "sig", v, sizeof v) && !strcmp(v, "verified"), "row sig '%s'", v);
  /* pkt_obj / pkt_next walk every field in order; pkt_copy re-sends one. */
  char keys[64] = "", k[16], val[64];
  const char *q = pkt_obj(row);
  while (q && (q = pkt_next(q, k, sizeof k, val, sizeof val))) { strcat(keys, k); strcat(keys, ","); }
  CHECK(!strcmp(keys, "t,f,m,sig,"), "walk %s", keys);
  char cp[200];
  CHECK(pkt_copy(row, cp, sizeof cp) && cp[0] == '{' && strstr(cp, "\"KKK\"}"), "copy %s", cp);
  char e[8] = "";
  CHECK(pkt_end(e, sizeof e) == 0, "empty");
  printf(fails ? "%d failed\n" : "ok\n", fails);
  return fails != 0;
}
