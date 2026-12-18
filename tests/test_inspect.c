/* Pokémon Inspector formulas. */
#include <string.h>

#include "core/gen2.h"
#include "core/gen3.h"
#include "core/inspect.h"
#include "testlib.h"

enum { FIGHTING = 1, FLYING, POISON, GROUND, ROCK, BUG, GHOST, STEEL, FIRE = 10, WATER, GRASS, ELECTRIC, PSYCHIC, ICE, DRAGON, DARK };

static void t_hp_gen3(void) {
    int p;
    uint8_t all31[6] = {31, 31, 31, 31, 31, 31}, all0[6] = {0};
    CHECK_EQ(inspect_hp_gen3(all31, &p), DARK); CHECK_EQ(p, 70);
    CHECK_EQ(inspect_hp_gen3(all0, &p), FIGHTING); CHECK_EQ(p, 30);
    /* Fire: 31/30/31/30/31/30 in HP/Atk/Def/SpA/SpD/Spe notation; arrays
     * here are HP Atk Def Spe SpA SpD (the game's bit order) */
    uint8_t fire[6] = {31, 30, 31, 30, 30, 31};
    CHECK_EQ(inspect_hp_gen3(fire, &p), FIRE); CHECK_EQ(p, 70);
    /* 31/30/30/31/31/31: Ice */
    uint8_t ice[6] = {31, 30, 30, 31, 31, 31};
    CHECK_EQ(inspect_hp_gen3(ice, &p), ICE);
    /* Grass: 31/30/31/30/31/31 (HP/Atk/Def/SpA/SpD/Spe) */
    uint8_t grass[6] = {31, 30, 31, 31, 30, 31};
    CHECK_EQ(inspect_hp_gen3(grass, &p), GRASS);
    /* never Normal or ??? over all type bits */
    int bad = 0;
    for (int bits = 0; bits < 64; bits++) {
        uint8_t iv[6];
        for (int s = 0; s < 6; s++) iv[s] = (uint8_t)(((bits >> s) & 1) | 2);
        int t = inspect_hp_gen3(iv, &p);
        if (t < 1 || t > 17 || t == 9 || p < 30 || p > 70) bad++;
    }
    CHECK_EQ(bad, 0);
}

static void t_hp_gen2(void) {
    int p;
    uint8_t max[5] = {15, 15, 15, 15, 15}, zero[5] = {0};
    CHECK_EQ(inspect_hp_gen2(max, &p), DARK); CHECK_EQ(p, 70);
    CHECK_EQ(inspect_hp_gen2(zero, &p), FIGHTING); CHECK_EQ(p, 31);
    /* Atk 14 Def 15: type index (2<<2)|3 = 11 -> Electric */
    uint8_t d[5] = {0, 14, 15, 15, 15};
    CHECK_EQ(inspect_hp_gen2(d, &p), ELECTRIC); CHECK_EQ(p, 70);
    /* shiny DVs: Atk 10 -> Grass 69, Atk 2 -> Grass 49, Atk 11 -> Dragon 69 */
    uint8_t sh[5] = {0, 10, 10, 10, 10};
    CHECK_EQ(inspect_hp_gen2(sh, &p), GRASS); CHECK_EQ(p, 69);
    uint8_t sh2[5] = {0, 2, 10, 10, 10};
    CHECK_EQ(inspect_hp_gen2(sh2, &p), GRASS); CHECK_EQ(p, 49);
    CHECK(inspect_gen2_shiny(sh2));
    uint8_t sh3[5] = {0, 11, 10, 10, 10};
    CHECK_EQ(inspect_hp_gen2(sh3, &p), DRAGON); CHECK_EQ(p, 69);
    CHECK(inspect_gen2_shiny(sh));
    uint8_t ns[5] = {0, 9, 10, 10, 10};
    CHECK(!inspect_gen2_shiny(ns));
    uint8_t ns2[5] = {0, 10, 10, 11, 10};
    CHECK(!inspect_gen2_shiny(ns2));
}

static void t_judge(void) {
    CHECK_STR(inspect_iv_judge(90), "Average ability");
    CHECK_STR(inspect_iv_judge(91), "Better than average");
    CHECK_STR(inspect_iv_judge(150), "Quite impressive");
    CHECK_STR(inspect_iv_judge(151), "Wonderfully outstanding");
    CHECK_STR(inspect_iv_stat_word(15), "relatively good");
    CHECK_STR(inspect_iv_stat_word(25), "quite impressive");
    CHECK_STR(inspect_iv_stat_word(30), "outstanding");
    CHECK_STR(inspect_iv_stat_word(31), "flawless");
}

static void t_shiny_value(void) {
    /* TID 12345 SID 54321, PID chosen so the halves cancel: shiny value 0 */
    uint32_t otid = (54321u << 16) | 12345u;
    uint32_t pid = ((12345u ^ 54321u) << 16) | 0;
    CHECK_EQ(inspect_gen3_shiny_value(pid, otid), 0);
    CHECK_EQ(inspect_gen3_shiny_value(pid ^ 7, otid), 7);
    CHECK(inspect_gen3_shiny_value(pid ^ 8, otid) >= 8);
}

int main(void) {
    RUN(t_hp_gen3);
    RUN(t_hp_gen2);
    RUN(t_judge);
    RUN(t_shiny_value);
    return t_report("test_inspect");
}
