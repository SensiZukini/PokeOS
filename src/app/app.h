/* PokéOS launcher application state. */
#ifndef POKEOS_APP_H
#define POKEOS_APP_H

#include <stdbool.h>

#include "app/input.h"
#include "core/buddy.h"
#include "core/config.h"
#include "core/gen1.h"
#include "core/gen2.h"
#include "core/gen3.h"
#include "core/home.h"
#include "core/library.h"
#include "core/sprites.h"
#include "ui/widgets.h"

#define POKEOS_VERSION "0.1.0-dev"

enum {
    SCR_HOME, SCR_WORLDS, SCR_GAMEINFO, SCR_PICO, SCR_SUMMARY, SCR_DEX, SCR_DEXENTRY,
    SCR_TRAINER, SCR_SETTINGS, SCR_ABOUT, SCR_VAULT, SCR_JOURNAL, SCR_EVENTS, SCR_BUDDY, SCR_COUNT
};

/* A Pokémon prepared for display (from a save slot or a HOME record). */
typedef struct {
    bool present;
    int gen;               /* 3 (pk valid), 2 (pk2) or 1 (pk1); 1/2 read-only */
    gen3_pk3_t pk;
    gen2_pk2_t pk2;
    gen1_pk1_t pk1;
    gen2_game_t gen2_game;
    bool from_home;
    home_record_t rec;     /* valid when from_home */
    char source_label[64];
} mon_view_t;

typedef struct app {
    fb_t fb;
    ui_t ui;
    pk_config_t cfg;
    char data_root[512];
    char config_path[600];
    char log_path[600];
    library_paths_t lpaths;
    char rom_dir_store[4][512];
    char picoarch_home[512];
    library_t *lib;
    home_t home;
    bool home_ok;
    char home_error[256];

    int stack[12];
    int depth;
    bool dirty;
    bool quit;

    char toast[160];
    bool toast_err;
    unsigned toast_until;
    unsigned now_ms;

    /* confirm dialog */
    bool dlg_open;
    char dlg_title[48];
    char dlg_body[320];
    int dlg_action;
    bool dlg_danger;

    /* launch request (consumed by main after the loop exits) */
    char launch_rom[512];
    char launch_core[32];

    /* shared selection for summary */
    mon_view_t summary;
    int summary_page;
    int dex_selected;
    int gameinfo_index;
    bool home_visited;
    spk_pack_t *sprites;     /* bundled sprite pack, or NULL (placeholders) */
    bool pico_reload;        /* PICO HOME cells changed elsewhere */
    int events_game;         /* library index for the Event Pokémon screen */
    bool sprites_tried;      /* pack lookup done (found or not) */
    buddy_t buddy;           /* Pokémon Buddy (data/buddy.ini) */
    bool buddy_loaded;
    bool anim;               /* current screen wants periodic redraws */
} app_t;

#ifndef POKEOS_SPRITE_PACK
#define POKEOS_SPRITE_PACK "/usr/share/pokeos/sprites.pak"
#endif
/* Loads the sprite pack once (see app.c for the search order). */
void app_load_sprites(app_t *a);
void app_init(app_t *a, const char *data_root, const char *const *rom_dirs, int n_rom_dirs, const char *picoarch_home);
void app_shutdown(app_t *a);
void app_key(app_t *a, int key);
void app_draw(app_t *a);
void app_tick(app_t *a, unsigned now_ms);
void app_push(app_t *a, int scr);
void app_pop(app_t *a);
void app_toast(app_t *a, const char *msg, bool err);
void app_confirm(app_t *a, const char *title, const char *body, int action, bool danger);
bool app_ensure_home(app_t *a);
void app_rescan(app_t *a);

/* Screens */
void home_enter(app_t *a);   void home_key(app_t *a, int k);   void home_draw(app_t *a);
void worlds_enter(app_t *a); void worlds_key(app_t *a, int k); void worlds_draw(app_t *a);
void gameinfo_key(app_t *a, int k); void gameinfo_draw(app_t *a);
void pico_enter(app_t *a);   void pico_key(app_t *a, int k);   void pico_draw(app_t *a);
void pico_dialog_result(app_t *a, int action, bool ok);
void summary_key(app_t *a, int k); void summary_draw(app_t *a);
void summary_dialog_result(app_t *a, int action, bool ok);
void dex_enter(app_t *a);    void dex_key(app_t *a, int k);    void dex_draw(app_t *a);
void dexentry_key(app_t *a, int k); void dexentry_draw(app_t *a);
int dex_stored(int national);    /* Living Dex: copies found at the last dex_enter */
int dex_living_total(void);
int list_count_dex(void);        /* entries in the Pokédex list */
void trainer_enter(app_t *a); void trainer_key(app_t *a, int k); void trainer_draw(app_t *a);
void settings_enter(app_t *a); void settings_key(app_t *a, int k); void settings_draw(app_t *a);
void settings_dialog_result(app_t *a, int action, bool ok);
void about_key(app_t *a, int k); void about_draw(app_t *a);
void vault_enter(app_t *a); void vault_key(app_t *a, int k); void vault_draw(app_t *a);
void vault_dialog_result(app_t *a, int action, bool ok);
void journal_enter(app_t *a); void journal_key(app_t *a, int k); void journal_draw(app_t *a);
void events_enter(app_t *a); void events_key(app_t *a, int k); void events_draw(app_t *a);
void events_dialog_result(app_t *a, int action, bool ok);
void buddy_enter(app_t *a); void buddy_key(app_t *a, int k); void buddy_draw(app_t *a);
void buddy_leave(app_t *a);
void buddy_dialog_result(app_t *a, int action, bool ok);
/* Loads data/buddy.ini once and applies the time passed (if the clock is set). */
buddy_t *app_buddy(app_t *a);
void app_buddy_save(app_t *a);
/* Event unlocks offered for a library game (needs a save and write support). */
#include "core/events.h"
int app_game_events(const lib_game_t *g, const ev_def_t **out, int max);
/* Called once after start-up: records the session that just ended. */
void app_after_play(app_t *a);

/* Launch helpers (launch.c) */
void launch_game(app_t *a, int lib_index);
const char *origin_game_name(int origin);
/* Loads a Gen III save for a library game; returns 0 on success. */
int app_load_gen3_save(app_t *a, const lib_game_t *g, gen3_save_t *sv, char *err, size_t errlen);
bool game_has_gen3_saves(const lib_game_t *g);
/* Gen II (international Gold/Silver/Crystal): read-only. */
bool game_has_gen2_saves(const lib_game_t *g);
int app_load_gen2_save(app_t *a, const lib_game_t *g, gen2_save_t *sv, char *err, size_t errlen);
/* Gen I (international Red/Blue/Yellow): read-only. */
bool game_has_gen1_saves(const lib_game_t *g);
int app_load_gen1_save(app_t *a, const lib_game_t *g, gen1_save_t *sv, char *err, size_t errlen);
/* Item name for display: Gen II or Gen III index space. */
const char *ui_item_name(int gen, int item);
/* Localised names (Settings › Japanese names). */
const char *ui_species_name(const app_t *a, int national);
const char *ui_move_name(const app_t *a, int move);
const char *ui_ability_name(const app_t *a, int ability);
const char *ui_nature_name(const app_t *a, int nature);

/* Dialog action ids */
enum { DLG_NONE, DLG_DEPOSIT, DLG_WITHDRAW, DLG_ENABLE_WRITES, DLG_RESTORE, DLG_EVENT, DLG_TRADE, DLG_BUDDY };

#endif
