/* Game launch requests and save helpers shared by screens. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app/app.h"
#include "core/util.h"

void launch_game(app_t *a, int idx) {
    if (!a->lib || idx < 0 || idx >= a->lib->count) return;
    const lib_game_t *g = &a->lib->games[idx];
    if (!g->rom.entry || g->rom.entry->caps.launch == CAP_UNSUPPORTED) {
        app_toast(a, "This game cannot be launched.", true);
        return;
    }
    snprintf(a->launch_rom, sizeof a->launch_rom, "%s", g->path);
    snprintf(a->launch_core, sizeof a->launch_core, "%s", g->rom.entry->core);
    snprintf(a->cfg.last_game, sizeof a->cfg.last_game, "%s", g->path);
    config_save(&a->cfg, a->config_path);
    pk_log("launch %s core=%s", g->path, g->rom.entry->core);
}

const char *origin_game_name(int o) {
    switch (o) {
    case 1: return "Sapphire";
    case 2: return "Ruby";
    case 3: return "Emerald";
    case 4: return "FireRed";
    case 5: return "LeafGreen";
    case 15: return "Colosseum/XD";
    default: return "Unknown";
    }
}

bool game_has_gen3_saves(const lib_game_t *g) {
    return g->rom.entry && g->rom.entry->generation == 3 && g->save_path[0];
}

int app_load_gen3_save(app_t *a, const lib_game_t *g, gen3_save_t *sv, char *err, size_t errlen) {
    (void)a;
    memset(sv, 0, sizeof *sv);
    if (!game_has_gen3_saves(g)) { snprintf(err, errlen, "No save file found for this game yet."); return -1; }
    uint8_t *buf = NULL;
    size_t len = 0;
    if (pk_read_file(g->save_path, &buf, &len, 1 << 20) != 0) { snprintf(err, errlen, "Could not read the save file."); return -1; }
    int rc = gen3_save_load(sv, buf, len, g->rom.entry->gen3_game, err, errlen);
    free(buf);
    return rc;
}
