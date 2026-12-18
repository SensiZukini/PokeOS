/* Event Pokémon unlocks.
 *
 * The distribution events (Mystery Gift, e-Reader, Pokémon Center events,
 * the Crystal GS Ball) are long gone. Each unlock here performs exactly what
 * the official distribution did to the save — give the key item and set the
 * same flags the gift script sets (pret: data/scripts/gift_*.inc,
 * record_mixing.c, Crystal's Virtual Console hook) — so the encounter is
 * then reached in the game itself. No Pokémon is created by PokéOS.
 */
#ifndef POKEOS_EVENTS_H
#define POKEOS_EVENTS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "core/gen3.h"

typedef enum { EV_READY, EV_UNLOCKED, EV_DONE } ev_status_t;

typedef struct {
    const char *id;          /* stable id, e.g. "e.old_sea_map" */
    const char *item;        /* "Old Sea Map" */
    const char *pokemon;     /* "Mew" */
    const char *place;       /* "Faraway Island" */
    const char *how;         /* what to do in the game afterwards */
    int gen;                 /* 3 or 2 */
    gen3_game_t game;        /* Gen III layout */
    uint16_t item_id;        /* Gen III key item (0 for Gen II) */
    int16_t set_flags[3];    /* flags set by the gift script (-1 = none) */
    int16_t done_flags[3];   /* any set: encounter already used */
    int16_t clear_flag;      /* Hall of Fame flag the ferry checks */
    uint16_t species[2];     /* national dex numbers met (0 = none) */
} ev_def_t;

/* Events available for a game. gen2_crystal: true for Crystal (intl). */
int ev_list(int gen, gen3_game_t g3, bool gen2_crystal, const ev_def_t **out, int max);
const ev_def_t *ev_find(const char *id);

ev_status_t ev_status_gen3(const gen3_save_t *sv, const ev_def_t *e);
bool ev_cleared_gen3(const gen3_save_t *sv, const ev_def_t *e);   /* Hall of Fame entered */
/* Stages the unlock into sv (key item + flags). 0 ok; -1 with a reason. */
int ev_apply_gen3(gen3_save_t *sv, const ev_def_t *e, char *err, size_t n);

/* Crystal (international): sGSBallFlag / sGSBallFlagBackup = GS_BALL_AVAILABLE. */
#define EV_CRYSTAL_GSBALL_OFF 0x3E3C
#define EV_CRYSTAL_GSBALL_BACKUP_OFF 0x3E44
#define EV_CRYSTAL_GSBALL_AVAILABLE 0x0B
ev_status_t ev_status_crystal(const uint8_t *save, size_t len);
int ev_apply_crystal(uint8_t *save, size_t len, char *err, size_t n);

/* Unlocks e in the save file through home_patch_save (backup, journal,
 * atomic write, verification). The caller checks the Save writes setting
 * and the game's write capability. 0 ok; -1 with a user-facing reason. */
struct home;
int ev_unlock(struct home *h, const char *save_path, const ev_def_t *e, char *err, size_t n);

#endif
