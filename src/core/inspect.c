/* Pokémon Inspector formulas, from pret: pokeemerald
 * src/battle_script_commands.c (Cmd_hiddenpowercalc), pokecrystal
 * engine/battle/hidden_power.asm, and the Battle Frontier breeder in
 * pokeemerald data/maps/BattleFrontier_Lounge1/scripts.inc +
 * src/field_specials.c (BufferVarsForIVRater). */
#include "core/inspect.h"

/* Hidden Power type index 0..15 -> Gen III type id (skips Normal 0 and ??? 9). */
static int hp_type(int i) { return i < 8 ? i + 1 : i + 2; }

int inspect_hp_gen3(const uint8_t iv[6], int *power) {
    int t = 0, p = 0;
    for (int s = 0; s < 6; s++) {
        t |= (iv[s] & 1) << s;
        p |= ((iv[s] >> 1) & 1) << s;
    }
    if (power) *power = p * 40 / 63 + 30;
    return hp_type(t * 15 / 63);
}

int inspect_hp_gen2(const uint8_t dv[5], int *power) {
    int atk = dv[1], def = dv[2], spe = dv[3], spc = dv[4];
    int msb = (spc >> 3) | ((spe >> 3) << 1) | ((def >> 3) << 2) | ((atk >> 3) << 3);
    if (power) *power = (5 * msb + (spc & 3)) / 2 + 31;
    return hp_type(((atk & 3) << 2) | (def & 3));
}

const char *inspect_iv_judge(int total) {
    if (total <= 90) return "Average ability";
    if (total <= 120) return "Better than average";
    if (total <= 150) return "Quite impressive";
    return "Wonderfully outstanding";
}

const char *inspect_iv_stat_word(int iv) {
    if (iv <= 15) return "relatively good";
    if (iv <= 25) return "quite impressive";
    if (iv <= 30) return "outstanding";
    return "flawless";
}

bool inspect_gen2_shiny(const uint8_t dv[5]) {
    return dv[2] == 10 && dv[3] == 10 && dv[4] == 10 && (dv[1] & 2);
}

unsigned inspect_gen3_shiny_value(uint32_t pid, uint32_t otid) {
    return (unsigned)(((otid >> 16) ^ (otid & 0xFFFF) ^ (pid >> 16) ^ (pid & 0xFFFF)) & 0xFFFF);
}
