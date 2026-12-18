/* Sprite pack loader: format, validation and fallbacks on synthetic packs
 * (procedural discs, no game art). Leaks are caught by LeakSanitizer. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/sprites.h"
#include "core/sprites_synth.h"
#include "core/util.h"
#include "testlib.h"

static int colour_at(const spk_image_t *im, int x, int y) { return im->pal[spr_px(im->tiles, im->w, x, y)]; }

static void load_synth(spk_pack_t *p, unsigned flags) {
    size_t len;
    uint8_t *buf = spk_synth_pack(386, flags, &len);
    char err[160];
    CHECK(buf != NULL);
    CHECK_EQ(spk_parse(p, buf, len, err, sizeof err), 0);
}

static void t_basic(void) {
    spk_pack_t p;
    load_synth(&p, 0);
    CHECK_STR(p.source, "synthetic test pack");
    CHECK_EQ(p.dropped, 0);
    spk_image_t im;
    CHECK(spk_get(&p, 1, SPK_FRONT, 0, false, -1, &im));
    CHECK_EQ(im.w, 32);
    CHECK_EQ(im.h, 32);
    CHECK(!im.animated);
    CHECK_EQ(im.nframes, 1);
    CHECK_EQ(colour_at(&im, 16, 16), SPK_SYNTH_BODY);
    CHECK_EQ(spr_px(im.tiles, im.w, 0, 0), 0);               /* transparent corner */
    CHECK(spk_get(&p, 386, SPK_ICON, 0, false, -1, &im));
    CHECK_EQ(im.w, 16);
    CHECK(spk_get(&p, 2, SPK_FRONT, 0, true, -1, &im));
    CHECK_EQ(colour_at(&im, 16, 16), SPK_SYNTH_SHINY);
    spk_free(&p);
    CHECK(p.file == NULL && p.e == NULL && p.n == 0);
    spk_free(&p);                                             /* double free is safe */
}

static void t_fallbacks(void) {
    spk_pack_t p;
    load_synth(&p, 0);
    spk_image_t im;
    /* shiny missing (odd species) -> normal colours */
    CHECK(spk_get(&p, 3, SPK_FRONT, 0, true, -1, &im));
    CHECK_EQ(colour_at(&im, 16, 16), SPK_SYNTH_BODY);
    /* form present (Unown 2) vs missing (Unown 20 -> default form) */
    CHECK(spk_get(&p, 201, SPK_FRONT, 2, false, -1, &im));
    CHECK_EQ(colour_at(&im, 16, 16), 201);
    CHECK(spk_get(&p, 201, SPK_FRONT, 20, false, -1, &im));
    CHECK_EQ(colour_at(&im, 16, 16), SPK_SYNTH_BODY);
    CHECK(spk_get(&p, 201, SPK_FRONT, 999, false, -1, &im)); /* bad form value */
    /* animation: frames cycle; species without one gets the still front */
    CHECK(spk_get(&p, 3, SPK_ANIM, 0, false, 1, &im));
    CHECK(im.animated);
    CHECK_EQ(im.nframes, 3);
    CHECK_EQ(im.delay_ms, 120);
    CHECK_EQ(colour_at(&im, 16, 16), SPK_SYNTH_ANIM);
    CHECK(spk_get(&p, 3, SPK_ANIM, 0, false, 4, &im));       /* 4 % 3 = frame 1 */
    CHECK_EQ(colour_at(&im, 16, 16), SPK_SYNTH_ANIM);
    CHECK(spk_get(&p, 3, SPK_ANIM, 0, false, 3, &im));       /* frame 0 */
    CHECK_EQ(colour_at(&im, 16, 16), SPK_SYNTH_BODY);
    CHECK(spk_get(&p, 4, SPK_ANIM, 0, true, 2, &im));        /* no animation */
    CHECK(!im.animated);
    CHECK_EQ(im.nframes, 1);
    CHECK_EQ(colour_at(&im, 16, 16), SPK_SYNTH_SHINY);
    /* species absent entirely, out of range */
    CHECK(!spk_get(&p, 7, SPK_FRONT, 0, false, -1, &im));
    CHECK(!spk_get(&p, 7, SPK_ANIM, 0, false, 0, &im));
    CHECK(!spk_get(&p, 0, SPK_FRONT, 0, false, -1, &im));
    CHECK(!spk_get(&p, 387, SPK_ICON, 0, false, -1, &im));     /* valid number, not in this pack */
    CHECK(!spk_get(&p, 1026, SPK_ICON, 0, false, -1, &im));
    CHECK(!spk_get(&p, -5, SPK_ICON, 0, false, -1, &im));
    CHECK(!spk_get(NULL, 1, SPK_ICON, 0, false, -1, &im));
    spk_free(&p);

    load_synth(&p, SPK_SYNTH_NO_ICONS);                       /* icon -> front */
    CHECK(spk_get(&p, 5, SPK_ICON, 0, false, -1, &im));
    CHECK_EQ(im.w, 32);
    spk_free(&p);
    load_synth(&p, SPK_SYNTH_NO_FRONTS);                      /* front -> icon */
    CHECK(spk_get(&p, 5, SPK_FRONT, 0, true, -1, &im));
    CHECK_EQ(im.w, 16);
    CHECK(spk_get(&p, 6, SPK_ANIM, 0, false, 0, &im));       /* animation still there */
    CHECK(im.animated);
    spk_free(&p);
    load_synth(&p, SPK_SYNTH_DROP_FRAME);                     /* missing frame -> frame 0 */
    CHECK(spk_get(&p, 9, SPK_ANIM, 0, false, 2, &im));
    CHECK(im.animated);
    CHECK_EQ(colour_at(&im, 16, 16), SPK_SYNTH_BODY);
    spk_free(&p);
}

static void t_corrupt(void) {
    size_t len;
    char err[160];
    spk_pack_t p;
    uint8_t *good = spk_synth_pack(20, 0, &len);
    CHECK(good != NULL);
    uint8_t *b;
#define DUP() do { b = malloc(len); memcpy(b, good, len); } while (0)
    /* bad magic, truncated, extra bytes, absurd header: rejected, no leak */
    DUP(); b[0] = 'X';
    CHECK_EQ(spk_parse(&p, b, len, err, sizeof err), -1);
    CHECK(strstr(err, "not a") != NULL);
    CHECK_EQ(p.n, 0);
    DUP();
    CHECK_EQ(spk_parse(&p, b, len - 1, err, sizeof err), -1);
    CHECK(strstr(err, "size") != NULL);
    b = malloc(len + 4); memcpy(b, good, len);
    CHECK_EQ(spk_parse(&p, b, len + 4, err, sizeof err), -1);
    DUP(); wr32(b + 8, 0xFFFFFFFF);
    CHECK_EQ(spk_parse(&p, b, len, err, sizeof err), -1);
    b = malloc(10); memcpy(b, good, 10);
    CHECK_EQ(spk_parse(&p, b, 10, err, sizeof err), -1);
    CHECK_EQ(spk_parse(&p, NULL, 0, err, sizeof err), -1);
    /* bad entries are dropped one by one; the rest still loads */
    uint32_t n = rd32(good + 8);
    DUP();
    wr32(b + SPK_HEADER + 0 * SPK_ENTRY + 12, 0x7FFFFFFF);   /* pixels past the end */
    b[SPK_HEADER + 1 * SPK_ENTRY + 8] = 0;                   /* zero width */
    wr16(b + SPK_HEADER + 2 * SPK_ENTRY + 10, 0xFFFF);       /* palette out of range */
    wr16(b + SPK_HEADER + 3 * SPK_ENTRY, 1026);              /* species out of range */
    b[SPK_HEADER + 4 * SPK_ENTRY + 5] = 9;                   /* frame >= nframes */
    CHECK_EQ(spk_parse(&p, b, len, err, sizeof err), 0);
    CHECK_EQ(p.dropped, 5);
    CHECK_EQ(p.n, (int)n - 5);
    spk_image_t im;
    CHECK(spk_get(&p, 20, SPK_FRONT, 0, false, -1, &im));
    spk_free(&p);
    /* every entry bad: rejected */
    DUP();
    for (uint32_t i = 0; i < n; i++) b[SPK_HEADER + i * SPK_ENTRY + 2] = 7;
    CHECK_EQ(spk_parse(&p, b, len, err, sizeof err), -1);
    CHECK(strstr(err, "no usable") != NULL);
    /* unsorted entries are sorted on load */
    DUP();
    uint8_t tmp[SPK_ENTRY];
    memcpy(tmp, b + SPK_HEADER, SPK_ENTRY);
    memcpy(b + SPK_HEADER, b + SPK_HEADER + (n - 1) * SPK_ENTRY, SPK_ENTRY);
    memcpy(b + SPK_HEADER + (n - 1) * SPK_ENTRY, tmp, SPK_ENTRY);
    CHECK_EQ(spk_parse(&p, b, len, err, sizeof err), 0);
    CHECK(spk_get(&p, 1, SPK_FRONT, 0, false, -1, &im));
    CHECK(spk_get(&p, 20, SPK_ICON, 0, false, -1, &im));
    for (int i = 1; i < p.n; i++) CHECK(p.e[i - 1].national <= p.e[i].national);
    spk_free(&p);
    /* file I/O */
    const char *d = t_tmpdir("spk");
    char path[600];
    snprintf(path, sizeof path, "%s/sprites.pak", d);
    CHECK_EQ(spk_load(&p, path, err, sizeof err), -1);       /* missing file */
    CHECK_EQ(pk_write_file_atomic(path, good, len), 0);
    CHECK_EQ(spk_load(&p, path, err, sizeof err), 0);
    CHECK(p.n > 0);
    spk_free(&p);
    free(good);
}

int main(void) {
    RUN(t_basic);
    RUN(t_fallbacks);
    RUN(t_corrupt);
    return t_report("test_sprites");
}
