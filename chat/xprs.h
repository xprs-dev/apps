/*
 * xprs -- what the chat wapp needs to know about addresses and time, and the
 * section 5 identifier its tests derive. It builds no packet and reads none:
 * the core composes everything said (hal_xprs_post) and delivers everything
 * heard as fields.
 */
#ifndef XPRS_H
#define XPRS_H

/* Epoch <-> "YYYY-MM-DD_HH:MM:SS" UTC, XPRS section 4.8. Exposed for tests. */
void xprs_stamp(char *out, unsigned max, unsigned long long epoch);
unsigned long long xprs_parse_stamp(const char *s);

/* Does an address name a callsign rather than an open group? The core's
 * verdict (hal_xprs_kind), remembered. */
int xprs_is_station(const char *addr);

/* The other network this address belongs to, written the way a person reads
 * it ("Meshtastic", "MeshCore"), or "" when it is one of ours. The core
 * names the network in its kind word (`foreign:meshcore`); this wapp does
 * not know the prefixes and must not learn them. */
const char *xprs_network_name(const char *addr);

/* Message identifier, XPRS section 5: first 6 lowercase hex characters of
 * sha256 over [len] bytes of [wire], passed WITHOUT sig:/via:. For the tests'
 * stand-in core (tests/native). */
void xprs_id(const char *wire, unsigned len, char out[7]);

#endif
