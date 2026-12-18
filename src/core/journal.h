/* Adventure Journal and automatic save history.
 *
 * Before a game is launched PokéOS records a digest of its save (trainer,
 * play time, badges, Pokédex, every Pokémon's identity/species/level) and
 * snapshots the save into the vault.  When PokéOS starts again after the
 * emulator, the save is digested once more; the difference becomes one
 * journal entry and the new save is snapshotted too.  Nothing here writes
 * to a game save. */
#ifndef POKEOS_JOURNAL_H
#define POKEOS_JOURNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define DIGEST_MAX_MONS 460
#define DIGEST_DEX_BYTES 49            /* 386 national dex bits */

typedef struct {
    uint32_t key;      /* identity: Gen III PID^OTID mix, Gen I/II OT ID + DVs */
    uint16_t species;  /* national dex number */
    uint8_t level;
    uint8_t party;     /* 1 if in the party */
} digest_mon_t;

typedef struct {
    int gen;                    /* 1, 2, 3; 0 = no readable save */
    char trainer[24];
    uint32_t play_secs;
    int badges;                 /* -1 if unknown */
    int dex_owned, dex_seen;
    uint8_t owned[DIGEST_DEX_BYTES];
    int nmons;
    digest_mon_t mons[DIGEST_MAX_MONS];
} save_digest_t;

/* Builds a digest from a save image. game_hint: gen3_game_t for gen 3,
 * gen2_game_t for gen 2, ignored for gen 1. Returns 0 or -1 (d->gen = 0). */
int digest_from_image(save_digest_t *d, const uint8_t *buf, size_t len, int gen, int game_hint,
                      char *err, size_t errlen);
int digest_from_file(save_digest_t *d, const char *path, int gen, int game_hint, char *err, size_t errlen);

typedef enum {
    JEV_PLAYTIME = 1,   /* a = seconds played */
    JEV_NEW_MON,        /* a = species, b = level */
    JEV_EVOLVED,        /* a = from species, b = to species */
    JEV_LEVEL_UP,       /* a = species, b = from level, c = to level */
    JEV_BADGES,         /* a = badges gained, b = total */
    JEV_DEX_NEW,        /* a = species newly registered as owned */
    JEV_LEFT,           /* a = species, b = level: no longer in the save */
    JEV_NEW_GAME,       /* save appeared or the trainer changed */
} jev_type_t;

typedef struct { uint8_t type; uint16_t a, b, c; } jev_t;

/* Differences between two digests of the same game, most notable first.
 * Returns the number of events written (<= max). */
int digest_diff(const save_digest_t *before, const save_digest_t *after, jev_t *ev, int max);

/* Journal file: <root>/journal.txt, one session per block:
 *   S <unix time> 0 <title>              (second field reserved)
 *   E <type> <a> <b> <c>             (repeated)
 * Sessions are only appended; the reader returns them newest first. */
typedef struct {
    long long when;
    char title[64];
    int nev;
    jev_t ev[24];
} journal_session_t;

int journal_append(const char *root, long long when, const char *title, const jev_t *ev, int nev);
/* Reads up to max sessions, newest first. Returns the count (0 if none). */
int journal_read(const char *root, journal_session_t *out, int max);

/* Pending launch record: <root>/journal/pending.bin (digest + paths). */
int journal_begin(const char *root, const char *rom_path, const char *save_path, const char *title,
                  int gen, int game_hint);
/* If a pending record exists: digest the save again, append a journal entry
 * when anything changed, snapshot the save into the vault when its contents
 * differ from the newest snapshot, and remove the record. Returns the number
 * of events recorded (0 if nothing changed or no record), -1 on error.
 * title_out may be NULL. */
int journal_finish(const char *root, long long now, char *title_out, size_t title_len);

/* Snapshot save into the vault unless the newest snapshot has the same
 * contents. Returns 1 if a snapshot was made, 0 if skipped, -1 on error. */
int journal_backup_if_changed(const char *root, const char *save_path);

#endif
