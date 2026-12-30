/* The radios half, absent: the stations and the things tests link the real
 * shell against this. */
#include "../../../hal/xprs_wasm_hal.h"
#include "../../devices.h"
void rd_init(void) {}
void rd_event(void) {}
int  rd_command(const char *cmd) { (void)cmd; return 0; }
int  rd_screen(void) { return 0; }
int  rd_has(const char *id) { (void)id; return 0; }
void rd_open(const char *id) { (void)id; }
const char *rd_sections(void) { return ""; }
