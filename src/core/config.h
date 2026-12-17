/* Persistent PokéOS settings (<data>/config.ini, key=value). */
#ifndef POKEOS_CONFIG_H
#define POKEOS_CONFIG_H

#include <stdbool.h>

typedef struct {
    int theme;                 /* index into theme table */
    bool experimental_writes;  /* PICO HOME save writes (off by default) */
    bool japanese_names;       /* show Japanese species names */
    bool spoiler_free;
    bool animations;
    char last_game[512];       /* path of last launched ROM (quick resume) */
} pk_config_t;

void config_defaults(pk_config_t *c);
int config_load(pk_config_t *c, const char *path);   /* missing/corrupt -> defaults */
int config_save(const pk_config_t *c, const char *path);

#endif
