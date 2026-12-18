/* PokéOS launcher entry point.
 *
 * Exit status:
 *   0   normal exit (frontend restarts the launcher)
 *   10  launch request written to $POKEOS_DATA/launch.req; the wrapper
 *       script runs the emulator and then restarts the launcher. */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#include "app/app.h"
#include "app/platform.h"
#include "core/util.h"

static const char *env_or(const char *k, const char *d) {
    const char *v = getenv(k);
    return v && *v ? v : d;
}

int main(int argc, char **argv) {
    const char *home = env_or("HOME", "/mnt/FunKey");
    const char *data = env_or("POKEOS_DATA", "/mnt/PokeOS");
    const char *roms = env_or("POKEOS_ROMS", "/mnt");
    int scale = atoi(env_or("POKEOS_SCALE", "0"));
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--version")) { printf("PokéOS %s\n", POKEOS_VERSION); return 0; }
        if (!strcmp(argv[i], "--scale") && i + 1 < argc) scale = atoi(argv[++i]);
    }
    char d1[600], d2[600], d3[600];
    snprintf(d1, sizeof d1, "%s/Game Boy Advance", roms);
    snprintf(d2, sizeof d2, "%s/Game Boy Color", roms);
    snprintf(d3, sizeof d3, "%s/Game Boy", roms);
    const char *dirs[3] = {d1, d2, d3};

    if (plat_init(scale) != 0) return 1;
    static app_t app;   /* large: keep off the stack */
    app_init(&app, data, dirs, 3, home);
    {   /* A failed launch leaves a one-line reason from pokeos-session. */
        char errp[700];
        snprintf(errp, sizeof errp, "%s/launch.err", data);
        uint8_t *eb = NULL;
        size_t el = 0;
        if (pk_read_file(errp, &eb, &el, 512) == 0) {
            char msg[160];
            size_t n = el < sizeof msg - 1 ? el : sizeof msg - 1;
            memcpy(msg, eb, n);
            while (n && (msg[n - 1] == '\n' || msg[n - 1] == '\r')) n--;
            msg[n] = 0;
            if (n) {
                pk_log("launch failed: %s", msg);
                app_toast(&app, msg, true);
            }
            free(eb);
            remove(errp);
        }
    }
    app_after_play(&app);
    while (!app.quit && !app.launch_rom[0]) {
        app_tick(&app, plat_ticks());
        if (app.dirty) { app_draw(&app); plat_present(&app.fb); }
        int k = plat_wait_key(app.toast[0] || app.anim ? 100 : 1000);
        if (k != KEY_NONE) app_key(&app, k);
        else if (app.anim) app.dirty = true;
        else if (app.ui.clock[0] || app.ui.battery_pct >= 0) app.dirty = app.dirty || (plat_ticks() / 1000) % 30 == 0;
    }
    int rc = 0;
    if (app.launch_rom[0]) {
        char req[700], body[1200];
        snprintf(req, sizeof req, "%s/launch.req", data);
        snprintf(body, sizeof body, "core=%s\nrom=%s\n", app.launch_core, app.launch_rom);
        if (pk_write_file_atomic(req, body, strlen(body)) == 0) rc = 10;
        else pk_log("failed to write launch request %s", req);
    }
    app_shutdown(&app);
    plat_quit();
    return rc;
}
