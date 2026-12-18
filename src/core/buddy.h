/* Pokémon Buddy: a Tamagotchi-style companion living in PokéOS.
 *
 * The buddy is one of the player's own species (picked from what they have
 * stored).  Fullness, happiness and energy change with real time while the
 * clock is set; friendship grows with good care and with adventures played
 * together.  Nothing here touches a game save: the state lives in
 * <data>/buddy.ini.  All functions take the current time explicitly so the
 * logic is deterministic under test. */
#ifndef POKEOS_BUDDY_H
#define POKEOS_BUDDY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BUDDY_MAX_ELAPSED (7LL * 24 * 3600)   /* longer gaps count as a week */

typedef struct {
    bool active;
    int species;            /* national dex number */
    long long adopted;      /* unix time; 0 if unknown */
    long long updated;      /* time of the last tick; 0 = never ticked */
    int fullness;           /* 0..100 */
    int happiness;          /* 0..100 */
    int energy;             /* 0..100 */
    int friendship;         /* 0..255 */
    bool asleep;
    long long last_pet;
    /* accumulated seconds not yet turned into whole stat points */
    int acc_full, acc_happy, acc_energy, acc_friend;
    /* lifetime counters */
    uint32_t berries, games, wins, pets, minutes_together, adventures;
    uint32_t rng;
} buddy_t;

typedef enum { BERRY_ORAN, BERRY_PECHA, BERRY_RAZZ, BERRY_NANAB, BERRY_COUNT } buddy_berry_t;

typedef enum {
    BMOOD_ASLEEP, BMOOD_STARVING, BMOOD_HUNGRY, BMOOD_TIRED, BMOOD_LONELY,
    BMOOD_OK, BMOOD_HAPPY, BMOOD_DELIGHTED
} buddy_mood_t;

typedef enum {
    BR_OK,           /* action done */
    BR_ASLEEP,       /* buddy is asleep: wake it first */
    BR_FULL,         /* not hungry */
    BR_TIRED,        /* too tired to play */
    BR_HUNGRY,       /* too hungry to play */
    BR_TOO_SOON,     /* pet again later */
    BR_NO_BUDDY
} buddy_result_t;

void buddy_init(buddy_t *b);
/* Adopts a new buddy (resets care stats and counters). */
void buddy_adopt(buddy_t *b, int species, long long now, uint32_t seed);
/* Applies the time passed since the last tick.  If the clock went
 * backwards, nothing changes and the reference time is reset. */
void buddy_tick(buddy_t *b, long long now);
/* Sets the reference time without applying any change (clock not set). */
void buddy_touch(buddy_t *b, long long now);

const char *buddy_berry_name(buddy_berry_t berry);
const char *buddy_berry_effect(buddy_berry_t berry);
buddy_result_t buddy_feed(buddy_t *b, buddy_berry_t berry);
/* "Which hand?": guess 0 = left, 1 = right.  *won receives the outcome. */
buddy_result_t buddy_play(buddy_t *b, int guess, bool *won);
buddy_result_t buddy_pet(buddy_t *b, long long now);
void buddy_sleep(buddy_t *b, bool asleep);
/* After a game session: minutes played and notable events (catches,
 * level-ups, badges).  Returns the friendship points gained. */
int buddy_adventure(buddy_t *b, int minutes, int highlights);

buddy_mood_t buddy_mood(const buddy_t *b);
const char *buddy_mood_text(buddy_mood_t m);       /* "is hungry", ... */
const char *buddy_friend_label(int friendship);   /* "Best friends", ... */
int buddy_hearts(int friendship);                 /* 0..5 */

int buddy_load(buddy_t *b, const char *path);     /* 0 loaded, 1 none, -1 bad */
int buddy_save(const buddy_t *b, const char *path);

#endif
