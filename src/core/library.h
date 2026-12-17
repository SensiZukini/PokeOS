/* PokéWorkshop library: local ROM discovery and save mapping. */
#ifndef POKEOS_LIBRARY_H
#define POKEOS_LIBRARY_H

#include <stdbool.h>
#include "core/rom.h"

#define LIB_MAX_GAMES 256

typedef struct {
    char path[512];
    char file[160];
    pk_rom_info_t rom;
    char save_path[640];     /* resolved save file ("" if none yet) */
    char save_path_alt[640]; /* the other extension if both exist (ambiguous) */
    bool save_ambiguous;
    long long save_mtime;
    long long last_played;   /* from recent list, 0 if never */
} lib_game_t;

typedef struct {
    int count;
    lib_game_t games[LIB_MAX_GAMES];
    int skipped_unrecognised;
    int skipped_long_names;   /* name/path too long for the library buffers */
    int skipped_archives;
} library_t;

typedef struct {
    const char *rom_dirs[8];
    int n_rom_dirs;
    const char *picoarch_home;   /* $HOME used by picoarch */
} library_paths_t;

void library_scan(library_t *lib, const library_paths_t *paths);
/* Expected save path for a game even if none exists yet. */
void library_save_path(const library_paths_t *paths, const lib_game_t *g, const char *ext, char *out, size_t n);

#endif
