/* Platform abstraction: display, input, power status. */
#ifndef POKEOS_PLATFORM_H
#define POKEOS_PLATFORM_H
#include <stdbool.h>
#include "ui/fb.h"

int plat_init(int scale);
void plat_quit(void);
void plat_present(const fb_t *fb);
/* Waits up to timeout_ms for a key; returns KEY_NONE on timeout. */
int plat_wait_key(unsigned timeout_ms);
unsigned plat_ticks(void);
/* Battery percentage, or -1 when no reliable reading exists. */
int plat_battery(bool *charging);
/* True when the wall clock looks set (avoids showing 1970 times). */
bool plat_clock_reliable(void);
/* Headless only: frames written so far (0 on real platforms). */
int plat_shots_written(void);
#endif
