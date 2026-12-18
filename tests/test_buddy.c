/* Pokémon Buddy care logic: deterministic time-based tests. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/buddy.h"
#include "core/util.h"
#include "testlib.h"

#define T0 1800000000LL

static void t_adopt_tick(void) {
    buddy_t b;
    buddy_adopt(&b, 25, T0, 42);
    CHECK(b.active);
    CHECK_EQ(b.species, 25);
    CHECK_EQ(b.fullness, 70);
    buddy_tick(&b, T0 + 3600);                 /* 1 h awake */
    CHECK_EQ(b.fullness, 67);                  /* -1 / 20 min */
    CHECK_EQ(b.energy, 76);                    /* -1 / 15 min */
    CHECK_EQ(b.happiness, 68);                 /* -1 / 30 min */
    CHECK_EQ(b.friendship, 71);                /* +1 / h of good care */
    /* split ticks give the same result as one tick */
    buddy_t c;
    buddy_adopt(&c, 25, T0, 42);
    for (int i = 1; i <= 36; i++) buddy_tick(&c, T0 + i * 100);
    CHECK_EQ(c.fullness, b.fullness);
    CHECK_EQ(c.energy, b.energy);
    CHECK_EQ(c.happiness, b.happiness);
    CHECK_EQ(c.friendship, b.friendship);
    /* clock going backwards changes nothing */
    buddy_tick(&b, T0 - 5000);
    CHECK_EQ(b.fullness, 67);
    CHECK_EQ(b.updated, T0 - 5000);
    /* a month away counts as a week: hungry and lonely, but still there */
    buddy_tick(&b, T0 - 5000 + 30LL * 86400);
    CHECK(b.active);
    CHECK_EQ(b.fullness, 0);
    CHECK_EQ(b.energy, 0);
    CHECK_EQ(b.happiness, 0);
    CHECK(b.friendship < 71);
    CHECK(b.friendship > 40);
    CHECK_EQ(buddy_mood(&b), BMOOD_STARVING);
}

static void t_sleep(void) {
    buddy_t b;
    buddy_adopt(&b, 1, T0, 1);
    b.energy = 10;
    buddy_sleep(&b, true);
    CHECK_EQ(buddy_mood(&b), BMOOD_ASLEEP);
    CHECK_EQ(buddy_feed(&b, BERRY_ORAN), BR_ASLEEP);
    bool won;
    CHECK_EQ(buddy_play(&b, 0, &won), BR_ASLEEP);
    CHECK_EQ(buddy_pet(&b, T0), BR_ASLEEP);
    buddy_tick(&b, T0 + 180 * 45);             /* +45 energy */
    CHECK_EQ(b.energy, 55);
    CHECK(b.asleep);
    CHECK_EQ(b.happiness, 70);                 /* no loneliness while asleep */
    buddy_tick(&b, T0 + 180 * 90);             /* wakes up by itself at 100 */
    CHECK(!b.asleep);
    CHECK_EQ(b.energy, 100);
    buddy_tick(&b, T0 + 180 * 90 + 900 * 4);   /* awake again: -1 / 15 min */
    CHECK_EQ(b.energy, 96);
}

static void t_actions(void) {
    buddy_t b;
    buddy_adopt(&b, 133, T0, 7);
    b.fullness = 40;
    CHECK_EQ(buddy_feed(&b, BERRY_ORAN), BR_OK);
    CHECK_EQ(b.fullness, 70);
    CHECK_EQ(buddy_feed(&b, BERRY_RAZZ), BR_OK);
    CHECK_EQ(b.fullness, 80);
    CHECK_EQ(b.happiness, 87);
    CHECK_EQ(b.berries, 2);
    b.fullness = 96;
    CHECK_EQ(buddy_feed(&b, BERRY_ORAN), BR_FULL);
    CHECK_EQ(b.happiness, 85);
    CHECK_EQ(buddy_pet(&b, T0), BR_OK);
    CHECK_EQ(buddy_pet(&b, T0 + 60), BR_TOO_SOON);
    CHECK_EQ(buddy_pet(&b, T0 + 601), BR_OK);
    CHECK_EQ(b.pets, 2);
    int wins = 0, losses = 0;
    for (int i = 0; i < 40; i++) {
        b.energy = 100; b.fullness = 100;
        bool won;
        CHECK_EQ(buddy_play(&b, i & 1, &won), BR_OK);
        won ? wins++ : losses++;
    }
    CHECK(wins > 5 && losses > 5);             /* both hands come up */
    CHECK_EQ(b.games, 40);
    CHECK_EQ(b.wins, (uint32_t)wins);
    b.energy = 10;
    CHECK_EQ(buddy_play(&b, 0, NULL), BR_TIRED);
    b.energy = 50; b.fullness = 5;
    CHECK_EQ(buddy_play(&b, 0, NULL), BR_HUNGRY);
    int f = b.friendship;
    CHECK_EQ(buddy_adventure(&b, 60, 3), 7);   /* 60/15 + 3 */
    CHECK_EQ(b.friendship, f + 7);
    CHECK_EQ(b.minutes_together, 60);
    CHECK_EQ(buddy_adventure(&b, 0, 0), 0);
    CHECK_EQ(b.adventures, 1);
    b.friendship = 254;
    CHECK_EQ(buddy_adventure(&b, 600, 50), 1); /* capped at 255 */
    CHECK_EQ(buddy_hearts(b.friendship), 5);
    CHECK_STR(buddy_friend_label(b.friendship), "Best friends");
    CHECK_STR(buddy_friend_label(0), "Getting to know you");
    buddy_t none;
    buddy_init(&none);
    CHECK_EQ(buddy_feed(&none, BERRY_ORAN), BR_NO_BUDDY);
}

static void t_persist(void) {
    const char *d = t_tmpdir("buddy");
    char p[600];
    snprintf(p, sizeof p, "%s/buddy.ini", d);
    buddy_t b, c;
    CHECK_EQ(buddy_load(&c, p), 1);
    CHECK(!c.active);
    buddy_adopt(&b, 386, T0, 99);
    buddy_tick(&b, T0 + 12345);
    buddy_pet(&b, T0 + 12345);
    buddy_sleep(&b, true);
    CHECK_EQ(buddy_save(&b, p), 0);
    CHECK_EQ(buddy_load(&c, p), 0);
    CHECK(memcmp(&b, &c, sizeof b) == 0);
    FILE *f = fopen(p, "w");
    fputs("species=25\n", f);                  /* no header: refused */
    fclose(f);
    CHECK_EQ(buddy_load(&c, p), -1);
    CHECK(!c.active);
    f = fopen(p, "w");
    fputs("# PokéOS buddy 1\nspecies=999\n", f);
    fclose(f);
    CHECK_EQ(buddy_load(&c, p), -1);
    f = fopen(p, "w");
    fputs("# PokéOS buddy 1\nspecies=7\nfullness=900\nfriendship=-4\n", f);
    fclose(f);
    CHECK_EQ(buddy_load(&c, p), 0);
    CHECK_EQ(c.fullness, 100);
    CHECK_EQ(c.friendship, 0);
}

int main(void) {
    RUN(t_adopt_tick);
    RUN(t_sleep);
    RUN(t_actions);
    RUN(t_persist);
    return t_report("test_buddy");
}
