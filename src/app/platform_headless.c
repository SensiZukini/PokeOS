/* Headless backend: scripted input, PNG frame capture. Used for
 * automated UI tests and documentation screenshots.
 *
 * POKEOS_SCRIPT: whitespace separated tokens:
 *   up down left right a b x y l r start menu   - key presses
 *   shot:NAME   - write the last presented frame to $POKEOS_SHOTDIR/NAME.png
 *   wait:MS     - advance the virtual clock
 * The script ends with an implicit quit. */
#include "app/platform.h"

#include <stdlib.h>
#include <string.h>

#include "app/input.h"
#include "platform_common.h"

static fb_t last;
static bool have_last;
static char *script, *cursor;
static unsigned vclock;
static int shots;
static int scale_out = 2;

int plat_init(int scale) {
    const char *s = getenv("POKEOS_SCRIPT");
    script = strdup(s ? s : "");
    cursor = script;
    if (scale > 0) scale_out = scale;
    return 0;
}

void plat_quit(void) { free(script); script = cursor = NULL; }

void plat_present(const fb_t *fb) { last = *fb; have_last = true; }

unsigned plat_ticks(void) { return vclock; }

int plat_shots_written(void) { return shots; }

static int keyword(const char *t) {
    static const struct { const char *n; int k; } map[] = {
        {"up", KEY_UP}, {"down", KEY_DOWN}, {"left", KEY_LEFT}, {"right", KEY_RIGHT}, {"a", KEY_A},
        {"b", KEY_B}, {"x", KEY_X}, {"y", KEY_Y}, {"l", KEY_L}, {"r", KEY_R}, {"start", KEY_START},
        {"menu", KEY_MENU}, {"quit", KEY_QUIT},
    };
    for (size_t i = 0; i < sizeof map / sizeof map[0]; i++)
        if (!strcmp(t, map[i].n)) return map[i].k;
    return KEY_NONE;
}

int plat_wait_key(unsigned timeout_ms) {
    for (;;) {
        if (!cursor) return KEY_QUIT;
        while (*cursor == ' ' || *cursor == '\n' || *cursor == '\t') cursor++;
        if (!*cursor) return KEY_QUIT;
        char tok[128];
        size_t n = 0;
        while (*cursor && *cursor != ' ' && *cursor != '\n' && *cursor != '\t' && n < sizeof tok - 1) tok[n++] = *cursor++;
        tok[n] = 0;
        vclock += 100;
        if (!strncmp(tok, "shot:", 5)) {
            const char *dir = getenv("POKEOS_SHOTDIR");
            char path[600];
            snprintf(path, sizeof path, "%s/%s.png", dir ? dir : ".", tok + 5);
            if (have_last && fb_write_png(&last, path, scale_out) == 0) shots++;
            else fprintf(stderr, "headless: failed to write %s\n", path);
            continue;
        }
        if (!strncmp(tok, "wait:", 5)) { vclock += (unsigned)atoi(tok + 5); return KEY_NONE; }
        int k = keyword(tok);
        if (k == KEY_NONE) { fprintf(stderr, "headless: unknown token '%s'\n", tok); continue; }
        return k;
    }
}

int plat_battery(bool *charging) {
    const char *b = getenv("POKEOS_FAKE_BATTERY");   /* screenshots only */
    if (b) { if (charging) *charging = false; return atoi(b); }
    return sysfs_battery(charging);
}

bool plat_clock_reliable(void) { return getenv("POKEOS_HIDE_CLOCK") ? false : clock_looks_set(); }
