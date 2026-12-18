/* Sprite extraction from a synthetic Gen III ROM layout. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "core/sprites.h"
#include "core/sprites_synth.h"
#include "core/util.h"
#include "testlib.h"

static void t_lz77(void) {
    /* "ABC" literals then a back-reference of 6 bytes at distance 3 */
    const uint8_t s[] = {0x10, 9, 0, 0, 0x10, 'A', 'B', 'C', 0x30, 0x02};
    uint8_t d[16] = {0};
    CHECK_EQ(spr_lz77(s, sizeof s, d, sizeof d), 9);
    CHECK(memcmp(d, "ABCABCABC", 9) == 0);
    /* wrong type, truncated, over capacity, distance before start */
    const uint8_t bad_type[] = {0x11, 1, 0, 0, 0, 'A'};
    CHECK_EQ(spr_lz77(bad_type, sizeof bad_type, d, sizeof d), -1);
    CHECK_EQ(spr_lz77(s, 7, d, sizeof d), -1);
    CHECK_EQ(spr_lz77(s, sizeof s, d, 4), -1);
    const uint8_t far[] = {0x10, 4, 0, 0, 0x40, 'A', 0x00, 0x05};
    CHECK_EQ(spr_lz77(far, sizeof far, d, sizeof d), -1);
}

static void t_scan_extract(void) {
    size_t len;
    uint8_t *rom = spr_synth_rom(&len);
    CHECK(rom != NULL);
    spr_tables_t t;
    CHECK_EQ(spr_scan(rom, len, &t), 0);
    CHECK(t.front_table && t.back_table && t.front_table != t.back_table);
    CHECK_EQ(t.back_table + SPR_TABLE_LEN * 8, t.pal_table);
    CHECK(t.icon_table && t.icon_index == t.icon_table + SPR_TABLE_LEN * 4);
    spr_set_t *set = malloc(sizeof *set);
    CHECK_EQ(spr_extract(rom, len, set), 0);
    CHECK_STR(set->code, "BPEE");
    int present = 0;
    for (int s = 0; s < SPR_SPECIES; s++) present += set->mon[s].present;
    CHECK_EQ(present, SPR_SPECIES - 1);
    CHECK(!set->mon[0].present);
    /* palettes map to the right species; front picture comes from the
     * front table (disc radius 10 for s%4==0), not the back table */
    CHECK_EQ(set->mon[25].pal[1], spr_synth_color(25));
    CHECK_EQ(set->mon[25].shiny[1], spr_synth_color(25) ^ 0x7FFF);
    CHECK_EQ(set->mon[400].pal[1], spr_synth_color(400));
    CHECK_EQ(spr_px(set->mon[4].front, 64, 32, 36), 1);
    CHECK_EQ(spr_px(set->mon[4].front, 64, 32 + 13, 36), 0);  /* r=10: outside */
    CHECK(spr_px(set->mon[7].front, 64, 32 + 13, 36) != 0);   /* r=28 */
    CHECK_EQ(set->mon[7].icon_pal, 7 % SPR_ICON_PALS);
    CHECK_EQ(spr_px(set->mon[7].icon, 32, 16, 18), 1);
    CHECK_EQ(set->icon_pals[0][1], 0x001F);

    /* cache round trip */
    char dir[] = "/tmp/pokeos_sprXXXXXX";
    CHECK(mkdtemp(dir) != NULL);
    char path[128], romp[128];
    snprintf(path, sizeof path, "%s/gen3.bin", dir);
    snprintf(romp, sizeof romp, "%s/synth.gba", dir);
    CHECK_EQ(pk_write_file_atomic(romp, rom, len), 0);
    CHECK_EQ(spr_build_cache(romp, path), 0);
    spr_set_t *b = malloc(sizeof *b);
    CHECK_EQ(spr_load(b, path), 0);
    CHECK(memcmp(b, set, sizeof *set) == 0 || (b->mon[25].pal[1] == set->mon[25].pal[1] &&
          memcmp(b->mon[300].front, set->mon[300].front, SPR_FRONT_BYTES) == 0));
    /* corrupt / truncated cache is rejected */
    uint8_t junk[64] = {0};
    CHECK_EQ(pk_write_file_atomic(path, junk, sizeof junk), 0);
    CHECK_EQ(spr_load(b, path), -1);
    /* a ROM without tables yields no cache */
    memset(rom + 0x1000, 0, len - 0x1000);
    CHECK_EQ(pk_write_file_atomic(romp, rom, len), 0);
    unlink(path);
    CHECK_EQ(spr_build_cache(romp, path), -1);
    CHECK(!pk_file_exists(path));
    CHECK_EQ(spr_scan(rom, len, &t), -1);
    unlink(romp);
    rmdir(dir);
    free(b);
    free(set);
    free(rom);
}

int main(void) {
    RUN(t_lz77);
    RUN(t_scan_extract);
    return t_report("test_sprites");
}
