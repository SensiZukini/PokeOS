/* Adventure Journal: what changed in each play session, newest first. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "app/app.h"
#include "core/journal.h"

#define J_MAX_SESSIONS 40
#define J_MAX_LINES 600

typedef struct { bool header; char text[96]; char sub[40]; } jline_t;

static journal_session_t *sess;
static jline_t *lines;
static int nlines, top;

static void fmt_date(long long when, char *out, size_t n) {
    time_t t = (time_t)when;
    struct tm tm;
    out[0] = 0;
    if (!localtime_r(&t, &tm) || tm.tm_year + 1900 < 2024) return;   /* clock not set (B-006) */
    static const char *mon[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    snprintf(out, n, "%s %d · %02d:%02d", mon[tm.tm_mon], tm.tm_mday, tm.tm_hour, tm.tm_min);
}

static bool listed_as_new(const journal_session_t *s, int species) {
    for (int i = 0; i < s->nev; i++)
        if ((s->ev[i].type == JEV_NEW_MON && s->ev[i].a == species) ||
            (s->ev[i].type == JEV_EVOLVED && s->ev[i].b == species)) return true;
    return false;
}

static int add(bool header, const char *text, const char *sub) {
    if (nlines >= J_MAX_LINES) return -1;
    lines[nlines].header = header;
    snprintf(lines[nlines].text, sizeof lines[nlines].text, "%s", text);
    snprintf(lines[nlines].sub, sizeof lines[nlines].sub, "%s", sub ? sub : "");
    return nlines++;
}

static void event_text(const app_t *a, const journal_session_t *s, const jev_t *e, char *o, size_t n) {
    o[0] = 0;
    switch (e->type) {
    case JEV_PLAYTIME:
        if (e->a >= 60) snprintf(o, n, "Played %dh %02dm", e->a / 60, e->a % 60);
        else if (e->a > 0) snprintf(o, n, "Played %d min", e->a);
        else snprintf(o, n, "Played under a minute");
        break;
    case JEV_NEW_GAME: snprintf(o, n, "Started a new adventure"); break;
    case JEV_BADGES:
        if (e->a == 1) snprintf(o, n, "Earned a badge (%d total)", e->b);
        else snprintf(o, n, "Earned %d badges (%d total)", e->a, e->b);
        break;
    case JEV_NEW_MON: snprintf(o, n, "New: %s Lv %d", ui_species_name(a, e->a), e->b); break;
    case JEV_EVOLVED: snprintf(o, n, "%s evolved into %s", ui_species_name(a, e->a), ui_species_name(a, e->b)); break;
    case JEV_LEVEL_UP: snprintf(o, n, "%s grew to Lv %d (from %d)", ui_species_name(a, e->a), e->c, e->b); break;
    case JEV_DEX_NEW:
        if (!listed_as_new(s, e->a)) snprintf(o, n, "Pokédex: registered %s", ui_species_name(a, e->a));
        break;
    case JEV_LEFT: snprintf(o, n, "Left the save: %s Lv %d", ui_species_name(a, e->a), e->b); break;
    }
}

void journal_enter(app_t *a) {
    if (!sess) sess = calloc(J_MAX_SESSIONS, sizeof *sess);
    if (!lines) lines = calloc(J_MAX_LINES, sizeof *lines);
    nlines = top = 0;
    if (!sess || !lines) return;
    int ns = journal_read(a->data_root, sess, J_MAX_SESSIONS);
    char t[96], d[40];
    for (int i = 0; i < ns; i++) {
        fmt_date(sess[i].when, d, sizeof d);
        add(true, sess[i].title, d);
        int shown = 0;
        for (int k = 0; k < sess[i].nev; k++) {
            event_text(a, &sess[i], &sess[i].ev[k], t, sizeof t);
            if (t[0] && add(false, t, NULL) >= 0) shown++;
        }
        if (!shown) add(false, "Nothing new this time", NULL);
    }
}

static int line_h(const jline_t *l) { return l->header ? 24 : 15; }

void journal_key(app_t *a, int k) {
    int page = 8;
    if (k == KEY_UP && top > 0) top--;
    else if (k == KEY_DOWN && top < nlines - 1) top++;
    else if (k == KEY_LEFT || k == KEY_L) top = top > page ? top - page : 0;
    else if (k == KEY_RIGHT || k == KEY_R) top = top + page < nlines ? top + page : (nlines ? nlines - 1 : 0);
    else if (k == KEY_B || k == KEY_MENU) { app_pop(a); return; }
    a->dirty = true;
}

void journal_draw(app_t *a) {
    ui_t *ui = &a->ui;
    const theme_t *t = ui->th;
    ui_background(ui);
    ui_header(ui, "Adventure Journal");
    if (!nlines) {
        ui_panel(ui, 10, CONTENT_Y + 12, FB_W - 20, 110);
        ui_wrap(ui, &font_small, 20, CONTENT_Y + 22, FB_W - 40, 13,
                "Play a game from PokéOS and come back: the journal notes the time you played, Pokémon you "
                "caught, evolutions, level-ups and badges. Your save is also backed up before and after each session.",
                t->text_dim, 8);
    }
    int y = CONTENT_Y + 4, bottom = FB_H - FOOTER_H - 2;
    for (int i = top; i < nlines; i++) {
        const jline_t *l = &lines[i];
        if (y + line_h(l) > bottom) break;
        bool last = i + 1 >= nlines || lines[i + 1].header;
        if (l->header) {
            fb_round(ui->fb, 6, y + 3, FB_W - 18, 21, 4, t->accent);
            font_draw_fit(ui->fb, &font_body, 12, y + 5, l->sub[0] ? 120 : FB_W - 30, l->text, t->text_on_accent);
            if (l->sub[0]) font_draw_right(ui->fb, &font_small, FB_W - 18, y + 8, l->sub, t->text_on_accent);
        } else {
            fb_fill(ui->fb, 6, y, FB_W - 18, line_h(l) + (last ? 3 : 0), t->panel);
            fb_circle(ui->fb, 16, y + 7, 2, t->accent);
            font_draw_fit(ui->fb, &font_small, 24, y + 1, FB_W - 36, l->text, t->text);
        }
        y += line_h(l);
    }
    ui_scrollbar(ui, FB_W - 8, CONTENT_Y + 2, CONTENT_H - 4, top, 10, nlines);
    static const ui_hint_t h[] = {{BTN_L, "Page"}, {BTN_R, "Page"}, {BTN_B, "Back"}, {0, NULL}};
    ui_footer(ui, h);
}
