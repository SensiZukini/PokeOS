/* Adventure Journal and automatic save history (see journal.h). */
#include "core/journal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/gen1.h"
#include "core/gen2.h"
#include "core/gen3.h"
#include "core/util.h"
#include "core/vault.h"

#define JOURNAL_VAULT_KEEP 30

static void set_owned(save_digest_t *d, int n) {
    if (n >= 1 && n <= 386) d->owned[(n - 1) >> 3] |= (uint8_t)(1u << ((n - 1) & 7));
}
static bool has_owned(const save_digest_t *d, int n) {
    return n >= 1 && n <= 386 && (d->owned[(n - 1) >> 3] >> ((n - 1) & 7)) & 1;
}

static void add_mon(save_digest_t *d, uint32_t key, int species, int level, bool party) {
    if (d->nmons >= DIGEST_MAX_MONS || species <= 0) return;
    digest_mon_t *m = &d->mons[d->nmons++];
    m->key = key;
    m->species = (uint16_t)species;
    m->level = (uint8_t)level;
    m->party = party;
}

static uint32_t legacy_key(uint16_t otid, const uint8_t dv[5]) {
    return ((uint32_t)otid << 16) | (uint32_t)(dv[1] << 12 | dv[2] << 8 | dv[3] << 4 | dv[4]);
}

static uint32_t gen3_key(uint32_t pid, uint32_t otid) { return pid ^ (otid * 2654435761u); }

static void digest_gen3(save_digest_t *d, const gen3_save_t *sv) {
    gen3_trainer_name(sv, d->trainer, sizeof d->trainer);
    d->play_secs = sv->play_hours * 3600u + sv->play_minutes * 60u + sv->play_seconds;
    d->badges = -1;
    d->dex_owned = sv->dex_owned;
    d->dex_seen = sv->dex_seen;
    memcpy(d->owned, sv->dex_owned_bits, DIGEST_DEX_BYTES);
    gen3_pk3_t p;
    for (int i = 0; i < sv->party_count; i++) {
        if (gen3_pk3_parse(sv->party[i], &p) != 0 || !p.present || p.is_egg || !p.national) continue;
        add_mon(d, gen3_key(p.pid, p.otid), p.national, sv->party[i][84], true);
    }
    for (int b = 0; b < GEN3_BOXES; b++)
        for (int s = 0; s < GEN3_BOX_SLOTS; s++) {
            const uint8_t *raw = gen3_box_raw(sv, b, s);
            if (!raw || gen3_pk3_is_empty(raw) || gen3_pk3_parse(raw, &p) != 0) continue;
            if (!p.present || p.is_egg || !p.national) continue;
            add_mon(d, gen3_key(p.pid, p.otid), p.national, p.level, false);
        }
}

static void digest_gen2(save_digest_t *d, const gen2_save_t *sv) {
    gen2_trainer_name(sv, d->trainer, sizeof d->trainer);
    d->play_secs = sv->play_hours * 3600u + sv->play_minutes * 60u + sv->play_seconds;
    int b = 0;
    for (int i = 0; i < 8; i++) b += ((sv->johto_badges >> i) & 1) + ((sv->kanto_badges >> i) & 1);
    d->badges = b;
    d->dex_owned = sv->dex_owned_count;
    d->dex_seen = sv->dex_seen_count;
    for (int n = 1; n <= 251; n++) if (gen2_dex_has(sv->dex_caught, n)) set_owned(d, n);
    for (int i = 0; i < sv->party_count; i++) {
        const gen2_pk2_t *p = &sv->party[i];
        if (p->present && !p->is_egg) add_mon(d, legacy_key(p->otid, p->dv), p->species, p->level, true);
    }
    for (int bx = 0; bx < GEN2_BOXES; bx++)
        for (int s = 0; s < sv->boxes[bx].count && s < GEN2_BOX_SLOTS; s++) {
            const gen2_pk2_t *p = &sv->boxes[bx].mons[s];
            if (p->present && !p->is_egg) add_mon(d, legacy_key(p->otid, p->dv), p->species, p->level, false);
        }
}

static void digest_gen1(save_digest_t *d, const gen1_save_t *sv) {
    gen1_trainer_name(sv, d->trainer, sizeof d->trainer);
    d->play_secs = sv->play_hours * 3600u + sv->play_minutes * 60u + sv->play_seconds;
    int b = 0;
    for (int i = 0; i < 8; i++) b += (sv->badges >> i) & 1;
    d->badges = b;
    d->dex_owned = sv->dex_owned_count;
    d->dex_seen = sv->dex_seen_count;
    for (int n = 1; n <= 151; n++) if (gen1_dex_has(sv->dex_owned, n)) set_owned(d, n);
    for (int i = 0; i < sv->party_count; i++) {
        const gen1_pk1_t *p = &sv->party[i];
        if (p->present && p->species) add_mon(d, legacy_key(p->otid, p->dv), p->species, p->level, true);
    }
    for (int bx = 0; bx < GEN1_BOXES; bx++)
        for (int s = 0; s < sv->boxes[bx].count && s < GEN1_BOX_SLOTS; s++) {
            const gen1_pk1_t *p = &sv->boxes[bx].mons[s];
            if (p->present && p->species) add_mon(d, legacy_key(p->otid, p->dv), p->species, p->level, false);
        }
}

int digest_from_image(save_digest_t *d, const uint8_t *buf, size_t len, int gen, int hint, char *err, size_t n) {
    memset(d, 0, sizeof *d);
    d->badges = -1;
    int rc = -1;
    if (gen == 3) {
        gen3_save_t *sv = calloc(1, sizeof *sv);
        if (!sv) { snprintf(err, n, "out of memory"); return -1; }
        if (gen3_save_load(sv, buf, len, (gen3_game_t)hint, err, n) == 0) { digest_gen3(d, sv); rc = 0; }
        gen3_save_free(sv);
        free(sv);
    } else if (gen == 2) {
        gen2_save_t *sv = calloc(1, sizeof *sv);
        if (!sv) { snprintf(err, n, "out of memory"); return -1; }
        if (gen2_save_load(sv, buf, len, (gen2_game_t)hint, err, n) == 0) { digest_gen2(d, sv); rc = 0; }
        free(sv);
    } else if (gen == 1) {
        gen1_save_t *sv = calloc(1, sizeof *sv);
        if (!sv) { snprintf(err, n, "out of memory"); return -1; }
        if (gen1_save_load(sv, buf, len, err, n) == 0) { digest_gen1(d, sv); rc = 0; }
        free(sv);
    } else {
        snprintf(err, n, "unsupported generation");
    }
    if (rc == 0) d->gen = gen;
    else memset(d, 0, sizeof *d), d->badges = -1;
    return rc;
}

int digest_from_file(save_digest_t *d, const char *path, int gen, int hint, char *err, size_t n) {
    uint8_t *buf = NULL;
    size_t len = 0;
    memset(d, 0, sizeof *d);
    d->badges = -1;
    if (!path || !path[0] || pk_read_file(path, &buf, &len, 1 << 20) != 0) {
        snprintf(err, n, "no save file");
        return -1;
    }
    int rc = digest_from_image(d, buf, len, gen, hint, err, n);
    free(buf);
    return rc;
}

/* ---- diff ------------------------------------------------------------ */

static int push(jev_t *ev, int n, int max, int type, int a, int b, int c) {
    if (n >= max) return n;
    ev[n].type = (uint8_t)type;
    ev[n].a = (uint16_t)a;
    ev[n].b = (uint16_t)b;
    ev[n].c = (uint16_t)c;
    return n + 1;
}

int digest_diff(const save_digest_t *A, const save_digest_t *B, jev_t *ev, int max) {
    int n = 0;
    if (B->gen == 0) return 0;
    if (A->gen == 0 || strcmp(A->trainer, B->trainer) != 0 || B->play_secs < A->play_secs) {
        n = push(ev, n, max, JEV_NEW_GAME, 0, 0, 0);
        return n;
    }
    if (B->play_secs > A->play_secs) n = push(ev, n, max, JEV_PLAYTIME, 0, 0, 0);
    if (A->badges >= 0 && B->badges > A->badges) n = push(ev, n, max, JEV_BADGES, B->badges - A->badges, B->badges, 0);

    /* Match Pokémon by identity key (multiset: clones are matched once each). */
    static bool usedA[DIGEST_MAX_MONS], matchedB[DIGEST_MAX_MONS];
    static int partner[DIGEST_MAX_MONS];
    memset(usedA, 0, sizeof usedA);
    memset(matchedB, 0, sizeof matchedB);
    for (int j = 0; j < B->nmons; j++) {
        partner[j] = -1;
        for (int i = 0; i < A->nmons; i++)
            if (!usedA[i] && A->mons[i].key == B->mons[j].key) { usedA[i] = true; matchedB[j] = true; partner[j] = i; break; }
    }
    /* new Pokémon */
    for (int j = 0; j < B->nmons; j++)
        if (!matchedB[j]) n = push(ev, n, max, JEV_NEW_MON, B->mons[j].species, B->mons[j].level, 0);
    /* evolutions, then level-ups of party members */
    for (int j = 0; j < B->nmons; j++) {
        if (partner[j] < 0) continue;
        const digest_mon_t *a = &A->mons[partner[j]], *b = &B->mons[j];
        if (a->species != b->species) n = push(ev, n, max, JEV_EVOLVED, a->species, b->species, 0);
    }
    for (int j = 0; j < B->nmons; j++) {
        if (partner[j] < 0) continue;
        const digest_mon_t *a = &A->mons[partner[j]], *b = &B->mons[j];
        if ((a->party || b->party) && b->level > a->level) n = push(ev, n, max, JEV_LEVEL_UP, b->species, a->level, b->level);
    }
    /* newly registered species */
    for (int s = 1; s <= 386; s++)
        if (has_owned(B, s) && !has_owned(A, s)) n = push(ev, n, max, JEV_DEX_NEW, s, 0, 0);
    /* Pokémon that left the save (released, traded away, moved to HOME) */
    for (int i = 0; i < A->nmons; i++)
        if (!usedA[i]) n = push(ev, n, max, JEV_LEFT, A->mons[i].species, A->mons[i].level, 0);
    /* nothing but play time: keep only that */
    return n;
}

/* ---- journal file ------------------------------------------------------ */

int journal_append(const char *root, long long when, const char *title, const jev_t *ev, int nev) {
    char path[700];
    snprintf(path, sizeof path, "%s/journal.txt", root);
    FILE *f = fopen(path, "a");
    if (!f) return -1;
    fprintf(f, "S %lld 0 %s\n", when, title);   /* field 2 reserved */
    for (int i = 0; i < nev; i++) fprintf(f, "E %d %d %d %d\n", ev[i].type, ev[i].a, ev[i].b, ev[i].c);
    int rc = fflush(f);
    fclose(f);
    return rc == 0 ? 0 : -1;
}

int journal_read(const char *root, journal_session_t *out, int max) {
    char path[700];
    snprintf(path, sizeof path, "%s/journal.txt", root);
    FILE *f = fopen(path, "r");
    if (!f || max <= 0) { if (f) fclose(f); return 0; }
    /* ring buffer of the newest `max` sessions, then reversed */
    int count = 0, head = -1;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        if (line[0] == 'S' && line[1] == ' ') {
            head = (head + 1) % max;
            journal_session_t *s = &out[head];
            memset(s, 0, sizeof *s);
            long long w = 0, p = 0;
            int off = 0;
            if (sscanf(line + 2, "%lld %lld %n", &w, &p, &off) < 2) { head = (head + max - 1) % max; continue; }
            s->when = w;
            snprintf(s->title, sizeof s->title, "%s", line + 2 + off);
            s->title[strcspn(s->title, "\r\n")] = 0;
            if (count < max) count++;
        } else if (line[0] == 'E' && head >= 0) {
            journal_session_t *s = &out[head];
            int t, a, b, c;
            if (sscanf(line + 2, "%d %d %d %d", &t, &a, &b, &c) == 4 && s->nev < (int)PK_ARRAY_LEN(s->ev)) {
                s->ev[s->nev].type = (uint8_t)t;
                s->ev[s->nev].a = (uint16_t)a;
                s->ev[s->nev].b = (uint16_t)b;
                s->ev[s->nev].c = (uint16_t)c;
                s->nev++;
            }
        }
    }
    fclose(f);
    if (count == 0) return 0;
    /* reorder newest first */
    journal_session_t *tmp = malloc(sizeof *tmp * (size_t)count);
    if (!tmp) return 0;
    for (int i = 0; i < count; i++) tmp[i] = out[((head - i) % max + max) % max];
    memcpy(out, tmp, sizeof *tmp * (size_t)count);
    free(tmp);
    return count;
}

/* ---- pending launch record --------------------------------------------- */

typedef struct {
    char magic[8];
    char rom[512];
    char save[640];
    char title[64];
    int gen, hint;
    save_digest_t before;
} pending_t;

static void pending_path(const char *root, char *out, size_t n) { snprintf(out, n, "%s/journal/pending.bin", root); }

static const char *base(const char *p) { const char *s = strrchr(p, '/'); return s ? s + 1 : p; }

int journal_backup_if_changed(const char *root, const char *save_path) {
    if (!save_path || !save_path[0] || !pk_file_exists(save_path)) return 0;
    uint8_t sha[20];
    if (pk_file_sha1(save_path, sha) != 0) return -1;
    char hex[41];
    pk_hex(sha, 20, hex);
    vault_entry_t e[1];
    if (vault_list(root, base(save_path), e, 1) == 1) {
        /* snapshot names end in -<first 8 hex of sha1>.sav */
        size_t L = strlen(e[0].name);
        if (L > 12 && strncmp(e[0].name + L - 12, hex, 8) == 0) return 0;
    }
    return vault_snapshot(root, base(save_path), save_path, JOURNAL_VAULT_KEEP, NULL, 0, NULL) == 0 ? 1 : -1;
}

int journal_begin(const char *root, const char *rom, const char *save, const char *title, int gen, int hint) {
    pending_t *p = calloc(1, sizeof *p);
    if (!p) return -1;
    memcpy(p->magic, "PKJRNL1", 8);
    snprintf(p->rom, sizeof p->rom, "%s", rom ? rom : "");
    snprintf(p->save, sizeof p->save, "%s", save ? save : "");
    snprintf(p->title, sizeof p->title, "%s", title ? title : "");
    p->gen = gen;
    p->hint = hint;
    char err[128];
    if (gen >= 1 && gen <= 3) digest_from_file(&p->before, p->save, gen, hint, err, sizeof err);
    else { memset(&p->before, 0, sizeof p->before); p->before.badges = -1; }
    char dir[700], path[720];
    snprintf(dir, sizeof dir, "%s/journal", root);
    pk_mkdirs(dir);
    pending_path(root, path, sizeof path);
    int rc = pk_write_file_atomic(path, p, sizeof *p);
    free(p);
    if (save && save[0]) journal_backup_if_changed(root, save);
    return rc;
}

int journal_finish(const char *root, long long now, char *title_out, size_t title_len) {
    char path[720];
    pending_path(root, path, sizeof path);
    uint8_t *buf = NULL;
    size_t len = 0;
    if (title_out && title_len) title_out[0] = 0;
    if (pk_read_file(path, &buf, &len, 1 << 20) != 0) return 0;
    pending_t *p = (pending_t *)buf;
    if (len != sizeof *p || memcmp(p->magic, "PKJRNL1", 8) != 0) { free(buf); remove(path); return -1; }
    p->rom[sizeof p->rom - 1] = p->save[sizeof p->save - 1] = p->title[sizeof p->title - 1] = 0;
    if (title_out) snprintf(title_out, title_len, "%s", p->title);
    /* picoarch may have created the first save as .srm instead of .sav */
    size_t sl = strlen(p->save);
    if (sl > 4 && !pk_file_exists(p->save) && !strcmp(p->save + sl - 4, ".sav")) {
        char alt[640];
        snprintf(alt, sizeof alt, "%.*s.srm", (int)(sl - 4), p->save);
        if (pk_file_exists(alt)) snprintf(p->save, sizeof p->save, "%s", alt);
    }
    int nev = 0;
    if (p->gen >= 1 && p->gen <= 3) {
        save_digest_t *after = calloc(1, sizeof *after);
        jev_t ev[24];
        char err[128];
        if (after && digest_from_file(after, p->save, p->gen, p->hint, err, sizeof err) == 0) {
            nev = digest_diff(&p->before, after, ev, (int)PK_ARRAY_LEN(ev));
            /* encode play time delta into the PLAYTIME event */
            for (int i = 0; i < nev; i++)
                if (ev[i].type == JEV_PLAYTIME) {
                    uint32_t d = after->play_secs - p->before.play_secs;
                    ev[i].a = (uint16_t)(d / 60 > 65535 ? 65535 : d / 60);   /* minutes */
                    ev[i].b = (uint16_t)(d % 60);
                }
            if (nev > 0 && journal_append(root, now, p->title, ev, nev) != 0) nev = -1;
        }
        free(after);
    }
    journal_backup_if_changed(root, p->save);
    free(buf);
    remove(path);
    return nev;
}
