#include "core/library.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "core/util.h"

static bool has_ext(const char *name, const char *const *exts) {
    const char *dot = strrchr(name, '.');
    if (!dot) return false;
    for (int i = 0; exts[i]; i++)
        if (strcasecmp(dot + 1, exts[i]) == 0) return true;
    return false;
}

static void base_noext(const char *file, char *out, size_t n) {
    snprintf(out, n, "%s", file);
    char *dot = strrchr(out, '.');
    if (dot) *dot = 0;
}

void library_save_path(const library_paths_t *p, const lib_game_t *g, const char *ext, char *out, size_t n) {
    char base[160];
    base_noext(g->file, base, sizeof base);
    const char *core = g->rom.entry ? g->rom.entry->core : (g->rom.platform == PK_PLAT_GBA ? "gpsp" : "gambatte");
    char legacy[512];
    /* picoarch keeps using ~/.picoarch-<core>/ when it already exists */
    snprintf(legacy, sizeof legacy, "%s/.picoarch-%s", p->picoarch_home, core);
    struct stat st;
    if (stat(legacy, &st) == 0 && S_ISDIR(st.st_mode)) snprintf(out, n, "%s/%s%s", legacy, base, ext);
    else snprintf(out, n, "%s/.picoarch/data/%s/%s%s", p->picoarch_home, core, base, ext);
}

static void resolve_save(const library_paths_t *p, lib_game_t *g) {
    char srm[640], sav[640];
    library_save_path(p, g, ".srm", srm, sizeof srm);
    library_save_path(p, g, ".sav", sav, sizeof sav);
    struct stat a, b;
    bool ha = stat(srm, &a) == 0, hb = stat(sav, &b) == 0;
    g->save_path[0] = g->save_path_alt[0] = 0;
    if (ha && hb) {
        /* picoarch reads .sav first (use_srm=0 default) -- mirror that and
         * flag the ambiguity so writes are refused until resolved. */
        snprintf(g->save_path, sizeof g->save_path, "%s", sav);
        snprintf(g->save_path_alt, sizeof g->save_path_alt, "%s", srm);
        g->save_ambiguous = true;
        g->save_mtime = b.st_mtime;
    } else if (hb) {
        snprintf(g->save_path, sizeof g->save_path, "%s", sav);
        g->save_mtime = b.st_mtime;
    } else if (ha) {
        snprintf(g->save_path, sizeof g->save_path, "%s", srm);
        g->save_mtime = a.st_mtime;
    }
}

static int cmp_title(const void *x, const void *y) {
    const lib_game_t *a = x, *b = y;
    int ga = a->rom.entry ? a->rom.entry->generation : 9, gb = b->rom.entry ? b->rom.entry->generation : 9;
    if (ga != gb) return ga - gb;
    const char *ta = a->rom.entry ? a->rom.entry->title : a->file, *tb = b->rom.entry ? b->rom.entry->title : b->file;
    return strcmp(ta, tb);
}

void library_scan(library_t *lib, const library_paths_t *p) {
    static const char *const rom_exts[] = {"gba", "gb", "gbc", NULL};
    static const char *const arc_exts[] = {"zip", "7z", NULL};
    memset(lib, 0, sizeof *lib);
    for (int d = 0; d < p->n_rom_dirs; d++) {
        DIR *dir = opendir(p->rom_dirs[d]);
        if (!dir) continue;
        struct dirent *de;
        while ((de = readdir(dir)) && lib->count < LIB_MAX_GAMES) {
            if (de->d_name[0] == '.') continue;
            if (has_ext(de->d_name, arc_exts)) { lib->skipped_archives++; continue; }
            if (!has_ext(de->d_name, rom_exts)) continue;
            lib_game_t *g = &lib->games[lib->count];
            memset(g, 0, sizeof *g);
            /* A truncated name would point at the wrong save file: skip it. */
            if ((size_t)snprintf(g->path, sizeof g->path, "%s/%s", p->rom_dirs[d], de->d_name) >= sizeof g->path ||
                (size_t)snprintf(g->file, sizeof g->file, "%s", de->d_name) >= sizeof g->file) {
                lib->skipped_long_names++;
                continue;
            }
            if (pk_rom_identify_file(g->path, false, &g->rom) != 0 || !g->rom.entry) {
                /* Pokémon-only launcher: unrecognised ROMs are not listed. */
                lib->skipped_unrecognised++;
                continue;
            }
            resolve_save(p, g);
            lib->count++;
        }
        closedir(dir);
    }
    qsort(lib->games, (size_t)lib->count, sizeof lib->games[0], cmp_title);
}
