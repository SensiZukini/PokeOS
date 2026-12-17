#include "core/config.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/util.h"

void config_defaults(pk_config_t *c) {
    memset(c, 0, sizeof *c);
    c->theme = 0;
    c->animations = true;
}

static bool parse_bool(const char *v) { return strcmp(v, "1") == 0 || strcmp(v, "true") == 0 || strcmp(v, "yes") == 0; }

int config_load(pk_config_t *c, const char *path) {
    config_defaults(c);
    FILE *f = fopen(path, "r");
    if (!f) return 1;
    char line[640];
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char *eq = strchr(line, '=');
        if (!eq || line[0] == '#') continue;
        *eq = 0;
        const char *k = line, *v = eq + 1;
        if (strcmp(k, "theme") == 0) { int t = atoi(v); c->theme = t >= 0 && t < 64 ? t : 0; }
        else if (strcmp(k, "experimental_writes") == 0) c->experimental_writes = parse_bool(v);
        else if (strcmp(k, "japanese_names") == 0) c->japanese_names = parse_bool(v);
        else if (strcmp(k, "spoiler_free") == 0) c->spoiler_free = parse_bool(v);
        else if (strcmp(k, "animations") == 0) c->animations = parse_bool(v);
        else if (strcmp(k, "last_game") == 0) snprintf(c->last_game, sizeof c->last_game, "%s", v);
    }
    fclose(f);
    return 0;
}

int config_save(const pk_config_t *c, const char *path) {
    char buf[1024];
    int n = snprintf(buf, sizeof buf,
                     "# PokéOS settings\ntheme=%d\nexperimental_writes=%d\njapanese_names=%d\nspoiler_free=%d\nanimations=%d\nlast_game=%s\n",
                     c->theme, c->experimental_writes, c->japanese_names, c->spoiler_free, c->animations, c->last_game);
    if (n < 0 || n >= (int)sizeof buf) return -1;
    return pk_write_file_atomic(path, buf, (size_t)n);
}
