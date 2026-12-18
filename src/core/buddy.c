/* Pokémon Buddy care logic.  See buddy.h. */
#include "core/buddy.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/util.h"

/* Seconds per point. */
#define FULL_AWAKE 1200
#define FULL_ASLEEP 2400
#define ENERGY_AWAKE 900
#define ENERGY_ASLEEP 180
#define HAPPY_NORMAL 1800
#define HAPPY_NEEDY 900
#define FRIEND_CARE 3600
#define FRIEND_NEGLECT (6 * 3600)
#define PET_COOLDOWN 600

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static uint32_t rnd(buddy_t *b) {
    uint32_t x = b->rng ? b->rng : 0x9E3779B9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    b->rng = x;
    return x;
}

void buddy_init(buddy_t *b) {
    memset(b, 0, sizeof *b);
}

void buddy_adopt(buddy_t *b, int species, long long now, uint32_t seed) {
    buddy_init(b);
    b->active = true;
    b->species = species;
    b->adopted = now;
    b->updated = now;
    b->fullness = 70;
    b->happiness = 70;
    b->energy = 80;
    b->friendship = 70;
    b->rng = seed ? seed : 0x1234567u;
}

/* Counts down an accumulator: returns how many whole points of `per`
 * seconds fit into acc + dt, keeping the remainder. */
static int drain(int *acc, int dt, int per) {
    long long t = (long long)*acc + dt;
    int n = (int)(t / per);
    *acc = (int)(t % per);
    return n;
}

static void step(buddy_t *b, int dt) {
    if (b->asleep) {
        b->fullness -= drain(&b->acc_full, dt, FULL_ASLEEP);
        b->energy += drain(&b->acc_energy, dt, ENERGY_ASLEEP);
        if (b->energy >= 100) { b->energy = 100; b->asleep = false; b->acc_energy = 0; }
    } else {
        b->fullness -= drain(&b->acc_full, dt, FULL_AWAKE);
        b->energy -= drain(&b->acc_energy, dt, ENERGY_AWAKE);
    }
    b->fullness = clampi(b->fullness, 0, 100);
    b->energy = clampi(b->energy, 0, 100);
    bool needy = b->fullness < 20 || b->energy < 15;
    if (!b->asleep) b->happiness -= drain(&b->acc_happy, dt, needy ? HAPPY_NEEDY : HAPPY_NORMAL);
    b->happiness = clampi(b->happiness, 0, 100);
    if (b->fullness == 0) {
        if (b->acc_friend > 0) b->acc_friend = 0;
        b->acc_friend -= dt;
        if (b->acc_friend <= -FRIEND_NEGLECT) { b->friendship--; b->acc_friend += FRIEND_NEGLECT; }
    } else if (b->happiness >= 60 && b->fullness >= 40) {
        if (b->acc_friend < 0) b->acc_friend = 0;
        b->acc_friend += dt;
        if (b->acc_friend >= FRIEND_CARE) { b->friendship++; b->acc_friend -= FRIEND_CARE; }
    }
    b->friendship = clampi(b->friendship, 0, 255);
}

void buddy_tick(buddy_t *b, long long now) {
    if (!b->active) return;
    if (b->updated <= 0 || now < b->updated) { b->updated = now; return; }
    long long el = now - b->updated;
    if (el > BUDDY_MAX_ELAPSED) el = BUDDY_MAX_ELAPSED;
    while (el > 0) {
        int dt = el > 60 ? 60 : (int)el;
        step(b, dt);
        el -= dt;
    }
    b->updated = now;
}

void buddy_touch(buddy_t *b, long long now) { b->updated = now; }

static const struct { const char *name, *effect; int full, happy; } k_berries[BERRY_COUNT] = {
    {"Oran Berry", "Very filling", 30, 2},
    {"Pecha Berry", "Sweet: filling and cheerful", 18, 8},
    {"Razz Berry", "A treat it loves", 10, 15},
    {"Nanab Berry", "Light snack, calming", 12, 5},
};

const char *buddy_berry_name(buddy_berry_t berry) { return berry < BERRY_COUNT ? k_berries[berry].name : "?"; }
const char *buddy_berry_effect(buddy_berry_t berry) { return berry < BERRY_COUNT ? k_berries[berry].effect : ""; }

buddy_result_t buddy_feed(buddy_t *b, buddy_berry_t berry) {
    if (!b->active) return BR_NO_BUDDY;
    if (b->asleep) return BR_ASLEEP;
    if (berry >= BERRY_COUNT) berry = BERRY_ORAN;
    if (b->fullness >= 95) {
        b->happiness = clampi(b->happiness - 2, 0, 100);
        return BR_FULL;
    }
    b->fullness = clampi(b->fullness + k_berries[berry].full, 0, 100);
    b->happiness = clampi(b->happiness + k_berries[berry].happy, 0, 100);
    if (berry == BERRY_NANAB) b->energy = clampi(b->energy + 5, 0, 100);
    b->berries++;
    return BR_OK;
}

buddy_result_t buddy_play(buddy_t *b, int guess, bool *won) {
    if (won) *won = false;
    if (!b->active) return BR_NO_BUDDY;
    if (b->asleep) return BR_ASLEEP;
    if (b->energy < 15) return BR_TIRED;
    if (b->fullness < 10) return BR_HUNGRY;
    bool w = (int)(rnd(b) >> 16 & 1) == (guess & 1);
    b->energy = clampi(b->energy - 12, 0, 100);
    b->fullness = clampi(b->fullness - 5, 0, 100);
    b->happiness = clampi(b->happiness + (w ? 15 : 6), 0, 100);
    if (w) { b->friendship = clampi(b->friendship + 2, 0, 255); b->wins++; }
    b->games++;
    if (won) *won = w;
    return BR_OK;
}

buddy_result_t buddy_pet(buddy_t *b, long long now) {
    if (!b->active) return BR_NO_BUDDY;
    if (b->asleep) return BR_ASLEEP;
    if (b->last_pet && now >= b->last_pet && now - b->last_pet < PET_COOLDOWN) return BR_TOO_SOON;
    b->last_pet = now;
    b->happiness = clampi(b->happiness + 6, 0, 100);
    b->friendship = clampi(b->friendship + 1, 0, 255);
    b->pets++;
    return BR_OK;
}

void buddy_sleep(buddy_t *b, bool asleep) {
    if (b->asleep != asleep) b->acc_energy = 0;
    b->asleep = asleep;
}

int buddy_adventure(buddy_t *b, int minutes, int highlights) {
    if (!b->active || (minutes <= 0 && highlights <= 0)) return 0;
    if (minutes < 0) minutes = 0;
    int gain = minutes / 15 + (highlights > 10 ? 10 : highlights);
    if (gain > 20) gain = 20;
    int before = b->friendship;
    b->friendship = clampi(b->friendship + gain, 0, 255);
    b->happiness = clampi(b->happiness + (minutes > 30 ? 10 : minutes / 3) + (highlights ? 5 : 0), 0, 100);
    b->minutes_together += (uint32_t)minutes;
    b->adventures++;
    return b->friendship - before;
}

buddy_mood_t buddy_mood(const buddy_t *b) {
    if (b->asleep) return BMOOD_ASLEEP;
    if (b->fullness == 0) return BMOOD_STARVING;
    if (b->fullness < 25) return BMOOD_HUNGRY;
    if (b->energy < 20) return BMOOD_TIRED;
    if (b->happiness < 30) return BMOOD_LONELY;
    if (b->happiness >= 85 && b->friendship >= 150) return BMOOD_DELIGHTED;
    if (b->happiness >= 60) return BMOOD_HAPPY;
    return BMOOD_OK;
}

const char *buddy_mood_text(buddy_mood_t m) {
    static const char *t[] = {"is fast asleep", "is starving!", "is hungry", "looks sleepy",
                              "seems lonely", "is doing fine", "is happy", "loves being with you!"};
    return (unsigned)m < PK_ARRAY_LEN(t) ? t[m] : "";
}

const char *buddy_friend_label(int f) {
    if (f >= 255) return "Best friends";
    if (f >= 220) return "Very close";
    if (f >= 150) return "Close";
    if (f >= 70) return "Friendly";
    return "Getting to know you";
}

int buddy_hearts(int f) {
    if (f >= 255) return 5;
    if (f >= 220) return 4;
    if (f >= 150) return 3;
    if (f >= 100) return 2;
    if (f >= 70) return 1;
    return 0;
}

int buddy_load(buddy_t *b, const char *path) {
    buddy_init(b);
    FILE *f = fopen(path, "r");
    if (!f) return 1;
    char line[160];
    bool magic = false;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!strcmp(line, "# PokéOS buddy 1")) { magic = true; continue; }
        char *eq = strchr(line, '=');
        if (!eq || line[0] == '#') continue;
        *eq = 0;
        const char *k = line;
        long long v = strtoll(eq + 1, NULL, 10);
#define I(name) else if (!strcmp(k, #name)) b->name = (int)v
#define U(name) else if (!strcmp(k, #name)) b->name = (uint32_t)v
#define L(name) else if (!strcmp(k, #name)) b->name = v
        if (0) {}
        I(species); L(adopted); L(updated); I(fullness); I(happiness); I(energy); I(friendship);
        L(last_pet); I(acc_full); I(acc_happy); I(acc_energy); I(acc_friend);
        U(berries); U(games); U(wins); U(pets); U(minutes_together); U(adventures); U(rng);
        else if (!strcmp(k, "asleep")) b->asleep = v != 0;
#undef I
#undef U
#undef L
    }
    fclose(f);
    if (!magic || b->species < 1 || b->species > 386) { buddy_init(b); return -1; }
    b->active = true;
    b->fullness = clampi(b->fullness, 0, 100);
    b->happiness = clampi(b->happiness, 0, 100);
    b->energy = clampi(b->energy, 0, 100);
    b->friendship = clampi(b->friendship, 0, 255);
    return 0;
}

int buddy_save(const buddy_t *b, const char *path) {
    char buf[1024];
    int n = snprintf(buf, sizeof buf,
                     "# PokéOS buddy 1\nspecies=%d\nadopted=%lld\nupdated=%lld\nfullness=%d\nhappiness=%d\n"
                     "energy=%d\nfriendship=%d\nasleep=%d\nlast_pet=%lld\nacc_full=%d\nacc_happy=%d\n"
                     "acc_energy=%d\nacc_friend=%d\nberries=%u\ngames=%u\nwins=%u\npets=%u\n"
                     "minutes_together=%u\nadventures=%u\nrng=%u\n",
                     b->species, b->adopted, b->updated, b->fullness, b->happiness, b->energy, b->friendship,
                     b->asleep, b->last_pet, b->acc_full, b->acc_happy, b->acc_energy, b->acc_friend,
                     b->berries, b->games, b->wins, b->pets, b->minutes_together, b->adventures, b->rng);
    if (n < 0 || n >= (int)sizeof buf) return -1;
    return pk_write_file_atomic(path, buf, (size_t)n);
}
