/* pokecore-cli: command-line access to PokéCore for diagnostics, tests and
 * the PokéStudio desktop workflow. Read-only unless a write command is used.
 *
 *   pokecore-cli identify ROM
 *   pokecore-cli inspect SAVE [rs|e|frlg]
 *   pokecore-cli inspect1 SAVE                 (Gen I, read-only)
 *   pokecore-cli inspect2 SAVE [gs|c]          (Gen II, read-only)
 *   pokecore-cli synth-save OUT [rs|e|frlg] [TRAINER]
 *   pokecore-cli synth-save1 OUT [TRAINER]
 *   pokecore-cli synth-save2 OUT [gs|c] [TRAINER]
 *   pokecore-cli sps-extract IN.sps OUT.sav     (SharkPort -> raw save)
 *   pokecore-cli home-list ROOT
 *   pokecore-cli deposit ROOT SAVE BOX SLOT [rs|e|frlg]
 *   pokecore-cli withdraw ROOT UUID SAVE BOX SLOT [rs|e|frlg]
 *   pokecore-cli recover ROOT
 *   pokecore-cli vault-list ROOT LABEL
 *   pokecore-cli demo DIR      (synthetic header-only ROM stubs + synthetic saves)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/gen1.h"
#include "core/gen1_synth.h"
#include "core/gen2.h"
#include "core/gen2_synth.h"
#include "core/gen3.h"
#include "core/gen3_synth.h"
#include "core/home.h"
#include "core/library.h"
#include "core/rom.h"
#include "core/sharkport.h"
#include "core/util.h"
#include "core/vault.h"
#include "data/gen2_data.h"
#include "data/gen3_data.h"

static gen3_game_t parse_game(const char *s) {
    if (!s) return GEN3_GAME_UNKNOWN;
    if (!strcmp(s, "rs")) return GEN3_GAME_RS;
    if (!strcmp(s, "e")) return GEN3_GAME_E;
    if (!strcmp(s, "frlg")) return GEN3_GAME_FRLG;
    return GEN3_GAME_UNKNOWN;
}

static int cmd_identify(const char *path) {
    pk_rom_info_t ri;
    if (pk_rom_identify_file(path, true, &ri) != 0) { fprintf(stderr, "cannot read %s\n", path); return 1; }
    char sha[41];
    pk_hex(ri.sha1, 20, sha);
    printf("platform=%s\ntitle=%s\ncode=%s\nrevision=%d\nheader_ok=%d\nsize=%lld\ncrc32=%08x\nsha1=%s\n",
           pk_platform_name(ri.platform), ri.title, ri.code, ri.revision, ri.header_ok, ri.size, ri.crc32, sha);
    if (!ri.entry) { printf("recognised=0\n"); return 2; }
    const pk_game_entry_t *e = ri.entry;
    printf("recognised=1\nid=%s\ngame=%s\nlanguage=%s\ngeneration=%d\ncore=%s\n", e->id, e->title, e->language, e->generation, e->core);
    printf("cap.launch=%s\ncap.read_boxes=%s\ncap.write_boxes=%s\n", pk_cap_name(e->caps.launch), pk_cap_name(e->caps.read_boxes),
           pk_cap_name(e->caps.write_boxes));
    return 0;
}

static int load(const char *path, gen3_game_t hint, gen3_save_t *sv) {
    uint8_t *buf;
    size_t len;
    char err[200];
    if (pk_read_file(path, &buf, &len, 1 << 20) != 0) { fprintf(stderr, "cannot read %s\n", path); return -1; }
    int r = gen3_save_load(sv, buf, len, hint, err, sizeof err);
    free(buf);
    if (r) fprintf(stderr, "save rejected: %s\n", err);
    return r;
}

static void print_mon(const char *where, const gen3_pk3_t *p) {
    char nick[32], ot[32];
    gen3_pk3_nickname(p, nick, sizeof nick);
    gen3_pk3_ot_name(p, ot, sizeof ot);
    printf("%s #%03u %-10s \"%s\" Lv%u %s%s%s OT=%s/%05u checksum=%s\n", where, p->national,
           p->national ? pk_species_name_en[p->national] : "?", nick, p->level, gen3_natures[p->nature % 25].name_en,
           p->shiny ? " shiny" : "", p->is_egg ? " egg" : "", ot, (unsigned)(p->otid & 0xFFFF), p->checksum_ok ? "ok" : "BAD");
}

static int cmd_inspect(const char *path, const char *g) {
    gen3_save_t sv;
    if (load(path, parse_game(g), &sv)) return 1;
    char name[16];
    gen3_trainer_name(&sv, name, sizeof name);
    printf("layout=%s active_slot=%d counter=%u other_slot=%s\n", gen3_game_name(sv.game), sv.active_slot,
           sv.slots[sv.active_slot].counter, sv.slots[!sv.active_slot].status == 1 ? "valid" : sv.slots[!sv.active_slot].status == 2 ? "corrupt" : "empty");
    printf("trainer=%s tid=%05u play=%u:%02u:%02u dex_owned=%u dex_seen=%u\n", name, sv.tid, sv.play_hours, sv.play_minutes,
           sv.play_seconds, sv.dex_owned, sv.dex_seen);
    for (int i = 0; i < sv.party_count; i++) {
        gen3_pk3_t p;
        gen3_pk3_parse(sv.party[i], &p);
        char w[32];
        snprintf(w, sizeof w, "party%d", i + 1);
        print_mon(w, &p);
    }
    for (int b = 0; b < GEN3_BOXES; b++)
        for (int s = 0; s < GEN3_BOX_SLOTS; s++) {
            const uint8_t *raw = gen3_box_raw(&sv, b, s);
            if (gen3_pk3_is_empty(raw)) continue;
            gen3_pk3_t p;
            gen3_pk3_parse(raw, &p);
            char w[32];
            snprintf(w, sizeof w, "box%02d/%02d", b + 1, s + 1);
            print_mon(w, &p);
        }
    gen3_save_free(&sv);
    return 0;
}

static gen2_game_t parse_game2(const char *s) {
    if (!s) return GEN2_GAME_UNKNOWN;
    if (!strcmp(s, "gs")) return GEN2_GAME_GS;
    if (!strcmp(s, "c")) return GEN2_GAME_C;
    return GEN2_GAME_UNKNOWN;
}

static void print_mon2(const char *where, const gen2_pk2_t *p) {
    char nick[32], ot[32];
    gen2_pk2_nickname(p, nick, sizeof nick);
    gen2_pk2_ot_name(p, ot, sizeof ot);
    printf("%s #%03u %-10s \"%s\" Lv%u DV=%u/%u/%u/%u/%u%s%s item=%s OT=%s/%05u\n", where, p->species,
           p->species && p->species <= GEN2_DEX_MAX ? pk_species_name_en[p->species] : "?", nick, p->level,
           p->dv[0], p->dv[1], p->dv[2], p->dv[3], p->dv[4], p->shiny ? " shiny" : "", p->is_egg ? " egg" : "",
           p->item ? (gen2_item_name[p->item] ? gen2_item_name[p->item] : "?") : "-", ot, (unsigned)p->otid);
}

static int cmd_inspect2(const char *path, const char *g) {
    uint8_t *buf;
    size_t len;
    char err[200];
    if (pk_read_file(path, &buf, &len, 1 << 20) != 0) { fprintf(stderr, "cannot read %s\n", path); return 1; }
    gen2_save_t *sv = malloc(sizeof *sv);
    int r = sv ? gen2_save_load(sv, buf, len, parse_game2(g), err, sizeof err) : -1;
    free(buf);
    if (r) { fprintf(stderr, "save rejected: %s\n", sv ? err : "out of memory"); free(sv); return 1; }
    char name[32];
    gen2_trainer_name(sv, name, sizeof name);
    printf("layout=%s copy=%s\n", gen2_game_name(sv->game), sv->used_backup ? "backup" : "main");
    printf("trainer=%s tid=%05u play=%u:%02u:%02u money=%u badges=%02x/%02x dex_owned=%u dex_seen=%u current_box=%u\n",
           name, sv->tid, sv->play_hours, sv->play_minutes, sv->play_seconds, sv->money, sv->johto_badges, sv->kanto_badges,
           sv->dex_owned_count, sv->dex_seen_count, sv->cur_box + 1);
    for (int i = 0; i < sv->party_count; i++) {
        char w[32];
        snprintf(w, sizeof w, "party%d", i + 1);
        print_mon2(w, &sv->party[i]);
    }
    for (int b = 0; b < GEN2_BOXES; b++) {
        if (!sv->boxes[b].valid) { printf("box%02d damaged (species list inconsistent)\n", b + 1); continue; }
        for (int s = 0; s < sv->boxes[b].count; s++) {
            char w[32];
            snprintf(w, sizeof w, "box%02d/%02d", b + 1, s + 1);
            print_mon2(w, &sv->boxes[b].mons[s]);
        }
    }
    free(sv);
    return 0;
}

static void print_mon1(const char *where, const gen1_pk1_t *p) {
    char nick[32], ot[32];
    gen1_pk1_nickname(p, nick, sizeof nick);
    gen1_pk1_ot_name(p, ot, sizeof ot);
    const char *sp = p->species ? pk_species_name_en[p->species] : "?";
    printf("%s #%03d %s \"%s\" Lv%d OT=%s/%05u DV=%d/%d/%d/%d/%d%s\n", where, p->species, sp ? sp : "?", nick,
           p->level, ot, p->otid, p->dv[0], p->dv[1], p->dv[2], p->dv[3], p->dv[4], p->in_party ? " party" : "");
}

static int cmd_inspect1(const char *path) {
    uint8_t *buf;
    size_t len;
    char err[200];
    if (pk_read_file(path, &buf, &len, 1 << 20) != 0) { fprintf(stderr, "cannot read %s\n", path); return 1; }
    gen1_save_t *sv = malloc(sizeof *sv);
    int r = sv ? gen1_save_load(sv, buf, len, err, sizeof err) : -1;
    free(buf);
    if (r) { fprintf(stderr, "save rejected: %s\n", sv ? err : "out of memory"); free(sv); return 1; }
    char name[32];
    gen1_trainer_name(sv, name, sizeof name);
    printf("layout=%s\n", sv->detail);
    printf("trainer=%s tid=%05u play=%u:%02u:%02u money=%u badges=%02x dex_owned=%u dex_seen=%u current_box=%u banks=%s\n",
           name, sv->tid, sv->play_hours, sv->play_minutes, sv->play_seconds, sv->money, sv->badges,
           sv->dex_owned_count, sv->dex_seen_count, sv->cur_box + 1, sv->boxes_initialized ? "initialized" : "unused");
    for (int i = 0; i < sv->party_count; i++) {
        char w[32];
        snprintf(w, sizeof w, "party%d", i + 1);
        print_mon1(w, &sv->party[i]);
    }
    for (int b = 0; b < GEN1_BOXES; b++) {
        if (!sv->boxes[b].valid) { printf("box%02d damaged (species list inconsistent)\n", b + 1); continue; }
        if (!sv->boxes[b].checksum_ok) printf("box%02d note: stored box checksum is stale (not checked by the game)\n", b + 1);
        for (int s = 0; s < sv->boxes[b].count; s++) {
            char w[32];
            snprintf(w, sizeof w, "box%02d/%02d", b + 1, s + 1);
            print_mon1(w, &sv->boxes[b].mons[s]);
        }
    }
    free(sv);
    return 0;
}

static void synth1(const char *out, const char *trainer, uint16_t tid) {
    static gen1_synth_mon_t boxes[GEN1_BOXES * GEN1_BOX_SLOTS];
    static bool occ[GEN1_BOXES * GEN1_BOX_SLOTS];
    memset(occ, 0, sizeof occ);
    const gen1_synth_mon_t party[] = {
        {6, 42, 13, 11, 14, 9, 12000, NULL, {53, 163, 17, 91}},       /* Charizard */
        {25, 28, 10, 7, 12, 8, 3000, "SPARKY", {84, 85, 98, 86}},      /* Pikachu */
        {131, 30, 9, 12, 6, 11, 2000, NULL, {57, 58, 47, 0}},         /* Lapras */
        {143, 35, 15, 15, 3, 10, 0, NULL, {29, 34, 156, 0}},          /* Snorlax */
    };
    static const uint8_t pool[] = {1, 4, 7, 16, 19, 39, 52, 54, 63, 66, 74, 81, 92, 129, 133, 147};
    for (size_t i = 0; i < sizeof pool; i++) {
        int b = (int)(i / 6), s = (int)(i % 6);
        boxes[b * GEN1_BOX_SLOTS + s] = (gen1_synth_mon_t){pool[i], (uint8_t)(3 + i * 3), (uint8_t)(i % 16), (uint8_t)(15 - i % 16), 7, 8, 0, NULL, {33, 0, 0, 0}};
        occ[b * GEN1_BOX_SLOTS + s] = true;
    }
    gen1_synth_save_t cfg = {trainer, tid, 0, true, false};
    static uint8_t img[GEN1_SAVE_SIZE];
    gen1_synth_save(&cfg, party, (int)(sizeof party / sizeof party[0]), boxes, occ, img);
    if (pk_write_file_atomic(out, img, sizeof img) != 0) fprintf(stderr, "cannot write %s\n", out);
}

static void synth2(const char *out, gen2_game_t g, const char *trainer, uint16_t tid) {
    static gen2_synth_mon_t boxes[GEN2_BOXES * GEN2_BOX_SLOTS];
    static bool occ[GEN2_BOXES * GEN2_BOX_SLOTS];
    memset(occ, 0, sizeof occ);
    const gen2_synth_mon_t party[] = {
        {157, 36, 12, 9, 14, 11, NULL, 0x92, {53, 98, 129, 172}, false},   /* Typhlosion */
        {181, 30, 10, 10, 10, 10, "SPARKLE", 0, {84, 86, 9, 178}, false},  /* shiny Ampharos */
        {201, 18, 6, 2, 9, 13, NULL, 0, {237, 0, 0, 0}, false},            /* Unown */
        {175, 5, 3, 3, 3, 3, NULL, 0, {0}, true},                          /* egg */
    };
    static const uint8_t pool[] = {152, 155, 158, 161, 163, 165, 167, 172, 179, 183, 187, 194, 198, 200, 215, 246};
    int k = 0;
    for (size_t i = 0; i < sizeof pool; i++) {
        int b = (int)(i / 6), s = (int)(i % 6);
        boxes[b * GEN2_BOX_SLOTS + s] = (gen2_synth_mon_t){pool[i], (uint8_t)(4 + i * 3), (uint8_t)(i % 16), (uint8_t)(15 - i % 16), 7, 8, NULL, 0, {33, 0, 0, 0}, false};
        occ[b * GEN2_BOX_SLOTS + s] = true;
        k++;
    }
    gen2_synth_save_t cfg = {g, trainer, tid, g == GEN2_GAME_C ? 1 : 0, 0, true, false};
    static uint8_t img[GEN2_SAVE_SIZE];
    gen2_synth_save(&cfg, party, (int)(sizeof party / sizeof party[0]), boxes, occ, img);
    pk_write_file_atomic(out, img, sizeof img);
    (void)k;
}

static void synth(const char *out, gen3_game_t g, const char *trainer, uint16_t tid, int variant) {
    static uint8_t boxes[GEN3_BOXES * GEN3_BOX_SLOTS][GEN3_PK3_BOX_SIZE];
    static bool occ[GEN3_BOXES * GEN3_BOX_SLOTS];
    memset(occ, 0, sizeof occ);
    static const uint16_t pool[3][8] = {
        {252, 255, 258, 263, 280, 304, 333, 371},
        {1, 4, 7, 25, 133, 143, 147, 150},
        {261, 270, 273, 278, 285, 296, 318, 349},
    };
    for (int i = 0; i < 8; i++) {
        gen3_synth_mon_t m = {pool[variant % 3][i], (uint8_t)(5 + i * 7), 0x1000193u * (uint32_t)(i + 1 + variant * 13), NULL, 0, {33, 45, 0, 0}, false};
        if (i == 3) m.pid = 0x00000000u ^ ((uint32_t)tid << 16) ^ tid;   /* shiny for this OT (sid 0 below) */
        int slot = i < 6 ? i : 30 + (i - 6);
        gen3_synth_pk3(&m, tid, 0, boxes[slot]);
        occ[slot] = true;
    }
    static uint8_t img[GEN3_SAVE_SIZE];
    gen3_synth_save_t cfg = {g, trainer, tid, 0, 40 + (uint32_t)variant, true, variant % 14};
    gen3_synth_save(&cfg, (const uint8_t(*)[GEN3_PK3_BOX_SIZE])boxes, occ, GEN3_BOXES * GEN3_BOX_SLOTS, img);
    if (pk_write_file_atomic(out, img, sizeof img) != 0) fprintf(stderr, "cannot write %s\n", out);
}

/* Save kind from an optional game argument, else detected from the file:
 * "rby"/"1" Gen I, "gs"/"c" Gen II, "rs"/"e"/"frlg" Gen III. */
static home_kind_t parse_kind(const char *g, const char *path) {
    home_kind_t k = {0, GEN3_GAME_UNKNOWN, GEN2_GAME_UNKNOWN};
    if (g && (!strcmp(g, "rby") || !strcmp(g, "1"))) { k.gen = 1; return k; }
    if (g && (parse_game2(g) || !strcmp(g, "2"))) { k.gen = 2; k.g2 = parse_game2(g); return k; }
    if (g && parse_game(g)) { k.gen = 3; k.g3 = parse_game(g); return k; }
    uint8_t *buf; size_t len;
    if (pk_read_file(path, &buf, &len, 1u << 20) != 0) return k;
    char err[200];
    if (len >= GEN3_SAVE_SIZE) k.gen = 3;
    else {
        gen2_save_t *s2 = malloc(sizeof *s2);
        gen1_save_t *s1 = malloc(sizeof *s1);
        if (s2 && gen2_save_load(s2, buf, len, GEN2_GAME_UNKNOWN, err, sizeof err) == 0) k.gen = 2;
        else if (s1 && gen1_save_load(s1, buf, len, err, sizeof err) == 0) k.gen = 1;
        free(s1); free(s2);
    }
    free(buf);
    return k;
}

static void print_record(const char *where, const home_record_t *r) {
    switch (home_record_gen(r)) {
    case 3: { gen3_pk3_t p; gen3_pk3_parse(r->payload, &p); print_mon(where, &p); break; }
    case 2: { gen2_pk2_t p; gen2_payload_parse(r->payload, home_record_gen2_game(r), &p); print_mon2(where, &p); break; }
    case 1: { gen1_pk1_t p; gen1_payload_parse(r->payload, &p); print_mon1(where, &p); break; }
    default: printf("%s unknown record format %u\n", where, r->format);
    }
}

static int cmd_home_list(const char *root) {
    home_t h;
    if (home_open(&h, root) != 0) { fprintf(stderr, "home: %s\n", h.last_error); return 1; }
    printf("records=%d boxes=%d recovered=%d\n", home_count(&h), h.nboxes, h.recovered_txns);
    for (int b = 0; b < h.nboxes; b++)
        for (int s = 0; s < HOME_BOX_SLOTS; s++) {
            if (!h.boxes[b].slot[s][0]) continue;
            home_record_t r;
            if (home_record_read(&h, h.boxes[b].slot[s], &r) != 0) { printf("box%03d/%02d %s UNREADABLE\n", b + 1, s + 1, h.boxes[b].slot[s]); continue; }
            char w[160];
            snprintf(w, sizeof w, "box%03d/%02d %s gen=%d from=%s", b + 1, s + 1, r.uuid, home_record_gen(&r), r.source_game);
            print_record(w, &r);
        }
    home_close(&h);
    return 0;
}

/* deposit ROOT SAVE BOX SLOT [game] */
static int cmd_deposit(int argc, char **argv) {
    home_t h;
    home_kind_t k = parse_kind(argc > 6 ? argv[6] : NULL, argv[3]);
    if (!k.gen) { fprintf(stderr, "deposit failed: save not recognised\n"); return 1; }
    if (home_open(&h, argv[2]) != 0) { fprintf(stderr, "home: %s\n", h.last_error); return 1; }
    int hb, hs;
    char uuid[HOME_UUID_LEN + 1];
    int rc = 1;
    if (home_find_free(&h, &hb, &hs) == 0 &&
        home_deposit(&h, argv[3], k, NULL, atoi(argv[4]) - 1, atoi(argv[5]) - 1, hb, hs, uuid) == 0) {
        printf("deposited uuid=%s gen=%d home_box=%d slot=%d\n", uuid, k.gen, hb + 1, hs + 1);
        rc = 0;
    } else fprintf(stderr, "deposit failed: %s\n", h.last_error);
    home_close(&h);
    return rc;
}

/* withdraw ROOT UUID SAVE BOX SLOT [game]; BOX 0 = first box with room. */
static int cmd_withdraw(int argc, char **argv) {
    home_t h;
    home_kind_t k = parse_kind(argc > 7 ? argv[7] : NULL, argv[4]);
    if (!k.gen) { fprintf(stderr, "withdraw failed: save not recognised\n"); return 1; }
    if (home_open(&h, argv[2]) != 0) { fprintf(stderr, "home: %s\n", h.last_error); return 1; }
    int rc = home_withdraw(&h, argv[3], argv[4], k, atoi(argv[5]) - 1, atoi(argv[6]) - 1);
    if (rc) fprintf(stderr, "withdraw failed: %s\n", h.last_error);
    else printf("withdrawn %s\n", argv[3]);
    home_close(&h);
    return rc ? 1 : 0;
}

static void write_stub_gba(const char *path, const char *title, const char *code) {
    uint8_t rom[0x200] = {0};
    const uint8_t logo4[4] = {0x24, 0xFF, 0xAE, 0x51};   /* identifier checks these 4 bytes only */
    memcpy(rom + 4, logo4, 4);
    memcpy(rom + 0xA0, title, strlen(title));
    memcpy(rom + 0xAC, code, 4);
    rom[0xB2] = 0x96;
    uint8_t c = 0;
    for (int i = 0xA0; i <= 0xBC; i++) c = (uint8_t)(c - rom[i]);
    rom[0xBD] = (uint8_t)(c - 0x19);
    pk_write_file_atomic(path, rom, sizeof rom);
}

static void write_stub_gb(const char *path, const char *title, uint8_t cgb) {
    uint8_t rom[0x200] = {0};
    const uint8_t logo4[4] = {0xCE, 0xED, 0x66, 0x66};
    memcpy(rom + 0x104, logo4, 4);
    memcpy(rom + 0x134, title, strlen(title));
    rom[0x143] = cgb;
    rom[0x14A] = 1;
    uint8_t x = 0;
    for (int i = 0x134; i <= 0x14C; i++) x = (uint8_t)(x - rom[i] - 1);
    rom[0x14D] = x;
    pk_write_file_atomic(path, rom, sizeof rom);
}

/* Demo environment for the host preview and screenshots. Every file is
 * synthetic: ROM "stubs" are 512-byte headers (not playable), saves are
 * generated by gen3_synth / gen2_synth / gen1_synth with OT "SYNTH". */
static int cmd_demo(const char *dir) {
    char p[700], gba[600], gbc[600], gb[600], home[600];
    snprintf(gba, sizeof gba, "%s/roms/Game Boy Advance", dir);
    snprintf(gbc, sizeof gbc, "%s/roms/Game Boy Color", dir);
    snprintf(gb, sizeof gb, "%s/roms/Game Boy", dir);
    snprintf(home, sizeof home, "%s/home", dir);
    pk_mkdirs(gba); pk_mkdirs(gbc); pk_mkdirs(gb); pk_mkdirs(home);
    snprintf(p, sizeof p, "%s/Emerald (demo stub).gba", gba); write_stub_gba(p, "POKEMON EMER", "BPEE");
    snprintf(p, sizeof p, "%s/FireRed (demo stub).gba", gba); write_stub_gba(p, "POKEMON FIRE", "BPRE");
    snprintf(p, sizeof p, "%s/Ruby (demo stub).gba", gba); write_stub_gba(p, "POKEMON RUBY", "AXVE");
    snprintf(p, sizeof p, "%s/Crystal (demo stub).gbc", gbc); write_stub_gb(p, "PM_CRYSTAL", 0xC0);
    snprintf(p, sizeof p, "%s/Red (demo stub).gb", gb); write_stub_gb(p, "POKEMON RED", 0x00);

    library_t *lib = calloc(1, sizeof *lib);
    const char *dirs[3] = {gba, gbc, gb};
    library_paths_t lp = {{dirs[0], dirs[1], dirs[2]}, 3, home};
    library_scan(lib, &lp);
    int made = 0;
    for (int i = 0; i < lib->count; i++) {
        const lib_game_t *g = &lib->games[i];
        if (!g->rom.entry || (g->rom.entry->generation != 3 && g->rom.entry->gen2_game == GEN2_GAME_UNKNOWN &&
                              !g->rom.entry->gen1_save)) continue;
        char sp[700];
        library_save_path(&lp, g, ".sav", sp, sizeof sp);
        char d[700];
        snprintf(d, sizeof d, "%s", sp);
        char *slash = strrchr(d, '/');
        if (slash) { *slash = 0; pk_mkdirs(d); }
        if (g->rom.entry->generation == 1) {
            synth1(sp, "RED", (uint16_t)(31000 + made * 1111));
        } else if (g->rom.entry->generation == 2) {
            synth2(sp, g->rom.entry->gen2_game, "KRIS", (uint16_t)(31000 + made * 1111));
        } else {
            gen3_game_t gg = g->rom.entry->gen3_game;
            synth(sp, gg, gg == GEN3_GAME_FRLG ? "RED" : gg == GEN3_GAME_E ? "MAY" : "BRENDAN", (uint16_t)(31000 + made * 1111), made);
        }
        printf("save %s\n", sp);
        made++;
    }
    printf("demo ready: POKEOS_ROMS=%s/roms HOME=%s POKEOS_DATA=%s/data (%d games, %d synthetic saves)\n", dir, home, dir, lib->count, made);
    free(lib);
    return 0;
}

static int cmd_sps_extract(const char *in, const char *out) {
    uint8_t *buf;
    size_t len;
    if (pk_read_file(in, &buf, &len, 4 << 20) != 0) { fprintf(stderr, "cannot read %s\n", in); return 1; }
    sps_info_t si;
    if (sps_parse(buf, len, &si) != 0) { fprintf(stderr, "not a SharkPort GBA save\n"); free(buf); return 1; }
    int rc = pk_write_file_atomic(out, si.data, si.data_len);
    printf("title=%s code=%s date=%s save=%zu bytes -> %s\n", si.title, si.game_code, si.date, si.data_len, rc ? "write failed" : out);
    free(buf);
    return rc ? 1 : 0;
}

static int usage(void) {
    fprintf(stderr, "usage: pokecore-cli identify|inspect|inspect1|inspect2|synth-save|synth-save1|synth-save2|sps-extract|home-list|deposit|withdraw|recover|vault-list|demo ...\n");
    return 64;
}

int main(int argc, char **argv) {
    if (argc < 2) return usage();
    const char *c = argv[1];
    if (!strcmp(c, "identify") && argc >= 3) return cmd_identify(argv[2]);
    if (!strcmp(c, "inspect") && argc >= 3) return cmd_inspect(argv[2], argc > 3 ? argv[3] : NULL);
    if (!strcmp(c, "inspect1") && argc >= 3) return cmd_inspect1(argv[2]);
    if (!strcmp(c, "synth-save1") && argc >= 3) { synth1(argv[2], argc > 3 ? argv[3] : "SYNTH", 12345); return 0; }
    if (!strcmp(c, "inspect2") && argc >= 3) return cmd_inspect2(argv[2], argc > 3 ? argv[3] : NULL);
    if (!strcmp(c, "synth-save2") && argc >= 3) {
        gen2_game_t g = parse_game2(argc > 3 ? argv[3] : "c");
        synth2(argv[2], g ? g : GEN2_GAME_C, argc > 4 ? argv[4] : "SYNTH", 12345);
        return 0;
    }
    if (!strcmp(c, "synth-save") && argc >= 3) {
        gen3_game_t g = parse_game(argc > 3 ? argv[3] : "e");
        synth(argv[2], g ? g : GEN3_GAME_E, argc > 4 ? argv[4] : "SYNTH", 12345, 0);
        return 0;
    }
    if (!strcmp(c, "sps-extract") && argc >= 4) return cmd_sps_extract(argv[2], argv[3]);
    if (!strcmp(c, "home-list") && argc >= 3) return cmd_home_list(argv[2]);
    if (!strcmp(c, "deposit") && argc >= 6) return cmd_deposit(argc, argv);
    if (!strcmp(c, "withdraw") && argc >= 7) return cmd_withdraw(argc, argv);
    if (!strcmp(c, "recover") && argc >= 3) {
        home_t h;
        if (home_open(&h, argv[2]) != 0) { fprintf(stderr, "home: %s\n", h.last_error); return 1; }
        printf("recovered=%d needs_attention=%d\n", h.recovered_txns, h.needs_attention);
        home_close(&h);
        return 0;
    }
    if (!strcmp(c, "vault-list") && argc >= 4) {
        vault_entry_t e[64];
        int n = vault_list(argv[2], argv[3], e, 64);
        for (int i = 0; i < n; i++) printf("%s %lld\n", e[i].path, e[i].size);
        return 0;
    }
    if (!strcmp(c, "demo") && argc >= 3) return cmd_demo(argv[2]);
    return usage();
}
