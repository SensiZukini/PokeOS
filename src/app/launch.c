/* Game launch requests and save helpers shared by screens. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "app/app.h"
#include "core/journal.h"
#include "core/util.h"
#include "data/gen2_data.h"
#include "data/dex_data.h"
#include "data/gen3_data.h"

void launch_game(app_t *a, int idx) {
    if (!a->lib || idx < 0 || idx >= a->lib->count) return;
    const lib_game_t *g = &a->lib->games[idx];
    if (!g->rom.entry || g->rom.entry->caps.launch == CAP_UNSUPPORTED) {
        app_toast(a, "This game cannot be launched.", true);
        return;
    }
    /* Adventure Journal + automatic save history: digest and back up the
     * save now; app_after_play() compares when PokéOS starts again. */
    char save[640];
    if (g->save_path[0]) snprintf(save, sizeof save, "%s", g->save_path);
    else library_save_path(&a->lpaths, g, ".sav", save, sizeof save);
    const pk_game_entry_t *e = g->rom.entry;
    int gen = 0, hint = 0;
    if (e->generation == 3 && e->gen3_game != GEN3_GAME_UNKNOWN) { gen = 3; hint = e->gen3_game; }
    else if (e->generation == 2 && e->gen2_game != GEN2_GAME_UNKNOWN) { gen = 2; hint = e->gen2_game; }
    else if (e->generation == 1 && e->gen1_save) gen = 1;
    if (journal_begin(a->data_root, g->path, save, e->title, gen, hint) != 0)
        pk_log("journal: could not record the launch of %s", g->path);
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

bool game_has_gen2_saves(const lib_game_t *g) {
    return g->rom.entry && g->rom.entry->generation == 2 && g->rom.entry->gen2_game != GEN2_GAME_UNKNOWN &&
           g->save_path[0];
}

int app_load_gen2_save(app_t *a, const lib_game_t *g, gen2_save_t *sv, char *err, size_t errlen) {
    (void)a;
    memset(sv, 0, sizeof *sv);
    if (!game_has_gen2_saves(g)) { snprintf(err, errlen, "No save file found for this game yet."); return -1; }
    uint8_t *buf = NULL;
    size_t len = 0;
    if (pk_read_file(g->save_path, &buf, &len, 1 << 20) != 0) { snprintf(err, errlen, "Could not read the save file."); return -1; }
    int rc = gen2_save_load(sv, buf, len, g->rom.entry->gen2_game, err, errlen);
    free(buf);
    return rc;
}

bool game_has_gen1_saves(const lib_game_t *g) {
    return g->rom.entry && g->rom.entry->generation == 1 && g->rom.entry->gen1_save && g->save_path[0];
}

int app_load_gen1_save(app_t *a, const lib_game_t *g, gen1_save_t *sv, char *err, size_t errlen) {
    (void)a;
    memset(sv, 0, sizeof *sv);
    if (!game_has_gen1_saves(g)) { snprintf(err, errlen, "No save file found for this game yet."); return -1; }
    uint8_t *buf = NULL;
    size_t len = 0;
    if (pk_read_file(g->save_path, &buf, &len, 1 << 20) != 0) { snprintf(err, errlen, "Could not read the save file."); return -1; }
    int rc = gen1_save_load(sv, buf, len, err, errlen);
    free(buf);
    return rc;
}

const char *ui_item_name(int gen, int item) {
    if (item <= 0) return "None";
    if (gen == 2) return item < 256 && gen2_item_name[item] ? gen2_item_name[item] : "?";
    return item < GEN3_NUM_ITEMS && gen3_item_name[item] && gen3_item_name[item][0] ? gen3_item_name[item] : "?";
}

static const char *pick(const char *en, const char *ja, bool use_ja) {
    if (use_ja && ja && ja[0]) return ja;
    return en && en[0] ? en : "?";
}

const char *ui_species_name(const app_t *a, int n) {
    if (n > PK_NATIONAL_MAX && n <= DEX_MAX)
        return pick(dex_name_en[n - DEX_EXT_FIRST], dex_name_ja[n - DEX_EXT_FIRST], a->cfg.japanese_names);
    if (n < 1 || n > PK_NATIONAL_MAX) return "?";
    return pick(pk_species_name_en[n], pk_species_name_ja[n], a->cfg.japanese_names);
}

const char *ui_move_name(const app_t *a, int m) {
    if (m < 0 || m >= GEN3_NUM_MOVES) return "?";
    return pick(gen3_move_name_en[m], gen3_move_name_ja[m], a->cfg.japanese_names);
}

const char *ui_ability_name(const app_t *a, int ab) {
    if (ab < 0 || ab >= GEN3_NUM_ABILITIES) return "?";
    return pick(gen3_ability_name_en[ab], gen3_ability_name_ja[ab], a->cfg.japanese_names);
}

const char *ui_nature_name(const app_t *a, int n) {
    const gen3_nature_t *x = &gen3_natures[n % 25];
    return pick(x->name_en, x->name_ja, a->cfg.japanese_names);
}

void app_after_play(app_t *a) {
    char title[64];
    int n = journal_finish(a->data_root, (long long)time(NULL), title, sizeof title);
    if (n > 0) {
        char m[160];
        snprintf(m, sizeof m, "Journal updated: %s", title);
        /* The buddy shares the adventure: minutes played and highlights. */
        buddy_t *b = app_buddy(a);
        journal_session_t *js = b->active ? malloc(sizeof *js) : NULL;
        if (js && journal_read(a->data_root, js, 1) == 1) {
            int minutes = 0, hl = 0;
            for (int i = 0; i < js->nev; i++) {
                if (js->ev[i].type == JEV_PLAYTIME) minutes += js->ev[i].a;
                else if (js->ev[i].type == JEV_NEW_MON || js->ev[i].type == JEV_EVOLVED ||
                         js->ev[i].type == JEV_LEVEL_UP || js->ev[i].type == JEV_BADGES) hl++;
            }
            if (buddy_adventure(b, minutes, hl) > 0) {
                app_buddy_save(a);
                size_t ml = strlen(m);
                snprintf(m + ml, sizeof m - ml, ". %s enjoyed it!", ui_species_name(a, b->species));
            }
        }
        free(js);
        app_toast(a, m, false);
    } else if (n < 0) {
        pk_log("journal: could not record the last session");
    }
    if (n != 0) app_rescan(a);
}
