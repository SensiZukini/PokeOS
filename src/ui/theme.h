/* PokéOS theme packages (original palettes). */
#ifndef POKEOS_THEME_H
#define POKEOS_THEME_H
#include <stdint.h>

typedef struct {
    const char *name;
    uint16_t bg_top, bg_bottom;   /* background gradient */
    uint16_t panel, panel_alt;    /* cards / list rows */
    uint16_t accent, accent_dark; /* header, focus */
    uint16_t text, text_dim, text_on_accent;
    uint16_t focus;               /* focus ring / selection fill */
    uint16_t good, warn, bad;
    uint16_t shadow;
} theme_t;

int theme_count(void);
const theme_t *theme_get(int i);
uint16_t type_color(int gen3_type);  /* Gen III type order */
#endif
