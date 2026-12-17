#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "core/home.h"

#include <dirent.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "core/txn.h"
#include "core/util.h"
#include "core/vault.h"
#include "data/gen3_data.h"

#define REC_MAGIC "PKHR"
#define BOX_MAGIC "PKHB"
#define REC_HDR 122
#define BOX_REC (24 + 1 + HOME_BOX_SLOTS * HOME_UUID_LEN)
#define VAULT_KEEP 30

static void seterr(home_t *h, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(h->last_error, sizeof h->last_error, fmt, ap);
    va_end(ap);
    pk_log("HOME: %s", h->last_error);
}

static void path_of(const home_t *h, char *out, size_t n, const char *fmt, const char *arg) {
    char sub[256];
    snprintf(sub, sizeof sub, fmt, arg ? arg : "");
    /* A truncated path could name a different file: return "" instead so
     * the following open/rename fails cleanly. */
    if ((size_t)snprintf(out, n, "%s/%s", h->root, sub) >= n) out[0] = 0;
}

static bool valid_uuid(const char *u) {
    if (strlen(u) != HOME_UUID_LEN) return false;
    for (int i = 0; i < HOME_UUID_LEN; i++)
        if (!((u[i] >= '0' && u[i] <= '9') || (u[i] >= 'a' && u[i] <= 'f'))) return false;
    return true;
}

/* ---- records ---- */
static size_t rec_encode(const home_record_t *r, uint8_t *b) {
    memset(b, 0, REC_HDR + sizeof r->payload + 4);
    memcpy(b, REC_MAGIC, 4);
    wr16(b + 4, 1);
    b[6] = r->format; b[7] = r->state; b[8] = r->flags; b[9] = r->provenance;
    b[10] = r->source_box; b[11] = r->source_slot;
    wr32(b + 12, (uint32_t)r->created); wr32(b + 16, (uint32_t)(r->created >> 32));
    memcpy(b + 20, r->uuid, HOME_UUID_LEN);
    memcpy(b + 52, r->source_game, strnlen(r->source_game, 47));
    b[99] = r->copies_at_deposit;   /* was always 0: older readers ignore it */
    memcpy(b + 100, r->source_save_sha1, 20);
    wr16(b + 120, r->payload_len);
    memcpy(b + REC_HDR, r->payload, r->payload_len);
    size_t n = REC_HDR + r->payload_len;
    wr32(b + n, pk_crc32(0, b, n));
    return n + 4;
}

static int rec_decode(const uint8_t *b, size_t len, home_record_t *r) {
    if (len < REC_HDR + 4 || memcmp(b, REC_MAGIC, 4) != 0 || rd16(b + 4) != 1) return -1;
    uint16_t pl = rd16(b + 120);
    if (pl > sizeof r->payload || len != REC_HDR + pl + 4u) return -1;
    if (pk_crc32(0, b, REC_HDR + pl) != rd32(b + REC_HDR + pl)) return -1;
    memset(r, 0, sizeof *r);
    r->format = b[6]; r->state = b[7]; r->flags = b[8]; r->provenance = b[9];
    r->source_box = b[10]; r->source_slot = b[11];
    r->created = rd32(b + 12) | ((uint64_t)rd32(b + 16) << 32);
    memcpy(r->uuid, b + 20, HOME_UUID_LEN);
    r->uuid[HOME_UUID_LEN] = 0;
    memcpy(r->source_game, b + 52, 47);
    r->copies_at_deposit = b[99];
    memcpy(r->source_save_sha1, b + 100, 20);
    r->payload_len = pl;
    memcpy(r->payload, b + REC_HDR, pl);
    return valid_uuid(r->uuid) ? 0 : -1;
}

static int rec_read_path(const char *path, home_record_t *r) {
    uint8_t *buf; size_t len;
    if (pk_read_file(path, &buf, &len, 4096) != 0) return -1;
    int rc = rec_decode(buf, len, r);
    free(buf);
    return rc;
}

int home_record_read(const home_t *h, const char *uuid, home_record_t *r) {
    if (!valid_uuid(uuid)) return -1;
    char p[700];
    path_of(h, p, sizeof p, "home/records/%s.pkr", uuid);
    return rec_read_path(p, r);
}

static int rec_write_dir(const home_t *h, const char *dir, const home_record_t *r) {
    uint8_t buf[REC_HDR + GEN3_PK3_PARTY_SIZE + 4];
    size_t n = rec_encode(r, buf);
    char p[700], sub[128];
    snprintf(sub, sizeof sub, "home/%s/%%s.pkr", dir);
    path_of(h, p, sizeof p, sub, r->uuid);
    return pk_write_file_atomic(p, buf, n);
}

int home_record_write(const home_t *h, const home_record_t *r) { return rec_write_dir(h, "records", r); }

/* ---- boxes ---- */
static int ensure_boxes(home_t *h, int n) {
    if (n <= h->nboxes) return 0;
    if (n > HOME_MAX_BOXES) return -1;
    home_box_t *nb = realloc(h->boxes, sizeof *nb * (size_t)n);
    if (!nb) return -1;
    for (int i = h->nboxes; i < n; i++) {
        memset(&nb[i], 0, sizeof nb[i]);
        snprintf(nb[i].name, sizeof nb[i].name, "Box %d", i + 1);
        nb[i].wallpaper = (uint8_t)(i % 8);
    }
    h->boxes = nb;
    h->nboxes = n;
    return 0;
}

int home_save_boxes(home_t *h) {
    size_t len = 8 + (size_t)h->nboxes * BOX_REC + 4;
    uint8_t *b = calloc(1, len);
    if (!b) return -1;
    memcpy(b, BOX_MAGIC, 4);
    wr16(b + 4, 1);
    wr16(b + 6, (uint16_t)h->nboxes);
    for (int i = 0; i < h->nboxes; i++) {
        uint8_t *p = b + 8 + (size_t)i * BOX_REC;
        strncpy((char *)p, h->boxes[i].name, 23);
        p[24] = h->boxes[i].wallpaper;
        for (int s = 0; s < HOME_BOX_SLOTS; s++)
            if (h->boxes[i].slot[s][0]) memcpy(p + 25 + s * HOME_UUID_LEN, h->boxes[i].slot[s], HOME_UUID_LEN);
    }
    wr32(b + len - 4, pk_crc32(0, b, len - 4));
    char p[700];
    path_of(h, p, sizeof p, "home/boxes.bin", NULL);
    int r = pk_write_file_atomic(p, b, len);
    free(b);
    return r;
}

static int load_boxes(home_t *h) {
    char p[700];
    path_of(h, p, sizeof p, "home/boxes.bin", NULL);
    uint8_t *b; size_t len;
    if (pk_read_file(p, &b, &len, 8u << 20) != 0) return 1;
    int ok = len >= 12 && memcmp(b, BOX_MAGIC, 4) == 0 && rd16(b + 4) == 1;
    int n = ok ? rd16(b + 6) : 0;
    ok = ok && n <= HOME_MAX_BOXES && len == 8 + (size_t)n * BOX_REC + 4 && pk_crc32(0, b, len - 4) == rd32(b + len - 4);
    if (!ok) { free(b); return -1; }
    free(h->boxes); h->boxes = NULL; h->nboxes = 0;
    if (ensure_boxes(h, n) != 0) { free(b); return -1; }
    for (int i = 0; i < n; i++) {
        uint8_t *q = b + 8 + (size_t)i * BOX_REC;
        memcpy(h->boxes[i].name, q, 23);
        h->boxes[i].name[23] = 0;
        h->boxes[i].wallpaper = q[24];
        for (int s = 0; s < HOME_BOX_SLOTS; s++) {
            char u[HOME_UUID_LEN + 1];
            memcpy(u, q + 25 + s * HOME_UUID_LEN, HOME_UUID_LEN);
            u[HOME_UUID_LEN] = 0;
            if (valid_uuid(u)) memcpy(h->boxes[i].slot[s], u, sizeof u);
        }
    }
    free(b);
    return 0;
}

static bool find_uuid(const home_t *h, const char *uuid, int *box, int *slot) {
    for (int i = 0; i < h->nboxes; i++)
        for (int s = 0; s < HOME_BOX_SLOTS; s++)
            if (strcmp(h->boxes[i].slot[s], uuid) == 0) { if (box) *box = i; if (slot) *slot = s; return true; }
    return false;
}

int home_find_free(home_t *h, int *box, int *slot) {
    for (int i = 0; i < h->nboxes; i++)
        for (int s = 0; s < HOME_BOX_SLOTS; s++)
            if (!h->boxes[i].slot[s][0]) { *box = i; *slot = s; return 0; }
    if (ensure_boxes(h, h->nboxes + 1) != 0) return -1;
    *box = h->nboxes - 1;
    *slot = 0;
    return 0;
}

static int place(home_t *h, const char *uuid, int box, int slot) {
    if (find_uuid(h, uuid, NULL, NULL)) return 0;
    if (box < 0 || box >= h->nboxes || slot < 0 || slot >= HOME_BOX_SLOTS || h->boxes[box].slot[slot][0])
        if (home_find_free(h, &box, &slot) != 0) return -1;
    snprintf(h->boxes[box].slot[slot], HOME_UUID_LEN + 1, "%s", uuid);
    return home_save_boxes(h);
}

static int unplace(home_t *h, const char *uuid) {
    int b, s;
    if (!find_uuid(h, uuid, &b, &s)) return 0;
    h->boxes[b].slot[s][0] = 0;
    return home_save_boxes(h);
}

/* Rebuild layout from records/ when boxes.bin is missing or corrupt. */
static int rebuild_boxes(home_t *h) {
    char dir[700];
    path_of(h, dir, sizeof dir, "home/records", NULL);
    free(h->boxes); h->boxes = NULL; h->nboxes = 0;
    ensure_boxes(h, 8);
    DIR *d = opendir(dir);
    if (d) {
        struct dirent *de;
        while ((de = readdir(d))) {
            size_t l = strlen(de->d_name);
            if (l != HOME_UUID_LEN + 4 || strcmp(de->d_name + HOME_UUID_LEN, ".pkr") != 0) continue;
            char uuid[HOME_UUID_LEN + 1];
            memcpy(uuid, de->d_name, HOME_UUID_LEN);
            uuid[HOME_UUID_LEN] = 0;
            home_record_t r;
            if (home_record_read(h, uuid, &r) != 0) { pk_log("HOME: unreadable record %s left in place", uuid); continue; }
            if (r.state != REC_COMMITTED) continue;
            int b, s;
            if (home_find_free(h, &b, &s) == 0) snprintf(h->boxes[b].slot[s], HOME_UUID_LEN + 1, "%s", uuid);
        }
        closedir(d);
    }
    return home_save_boxes(h);
}

int home_count(const home_t *h) {
    int n = 0;
    for (int i = 0; i < h->nboxes; i++) n += home_box_count(h, i);
    return n;
}
int home_box_count(const home_t *h, int box) {
    int n = 0;
    if (box < 0 || box >= h->nboxes) return 0;
    for (int s = 0; s < HOME_BOX_SLOTS; s++) n += h->boxes[box].slot[s][0] != 0;
    return n;
}

int home_move(home_t *h, int fb, int fs, int tb, int ts) {
    if (fb < 0 || fb >= h->nboxes || tb < 0 || tb >= h->nboxes || fs < 0 || fs >= HOME_BOX_SLOTS || ts < 0 || ts >= HOME_BOX_SLOTS) return -1;
    char tmp[HOME_UUID_LEN + 1];
    memcpy(tmp, h->boxes[tb].slot[ts], sizeof tmp);
    memcpy(h->boxes[tb].slot[ts], h->boxes[fb].slot[fs], sizeof tmp);
    memcpy(h->boxes[fb].slot[fs], tmp, sizeof tmp);
    if (tb == h->nboxes - 1 && home_box_count(h, tb) > 0) ensure_boxes(h, h->nboxes + 1);
    return home_save_boxes(h);
}

/* ---- open / close ---- */
int home_open(home_t *h, const char *root) {
    memset(h, 0, sizeof *h);
    h->lock_fd = -1;
    snprintf(h->root, sizeof h->root, "%s", root);
    char p[700];
    const char *dirs[] = {"home/records", "home/history", "journal", "vault"};
    for (size_t i = 0; i < PK_ARRAY_LEN(dirs); i++) {
        path_of(h, p, sizeof p, "%s", dirs[i]);
        if (pk_mkdirs(p) != 0) { seterr(h, "cannot create %s: %s", p, strerror(errno)); return -1; }
    }
    path_of(h, p, sizeof p, "journal/lock", NULL);
    h->lock_fd = txn_lock(p);
    if (h->lock_fd < 0) { seterr(h, "PICO HOME is locked by another process"); return -1; }
    int lb = load_boxes(h);
    if (lb != 0) {
        if (lb < 0) {
            char bad[760], src[700];
            path_of(h, src, sizeof src, "home/boxes.bin", NULL);
            snprintf(bad, sizeof bad, "%s.corrupt-%lld", src, (long long)time(NULL));
            rename(src, bad);
            pk_log("HOME: boxes.bin corrupt, preserved as %s and rebuilt from records", bad);
        }
        if (rebuild_boxes(h) != 0) { seterr(h, "cannot write boxes.bin"); return -1; }
    }
    if (h->nboxes < 8) ensure_boxes(h, 8);
    if (home_box_count(h, h->nboxes - 1) > 0) ensure_boxes(h, h->nboxes + 1);
    return home_recover(h);
}

void home_close(home_t *h) {
    txn_unlock(h->lock_fd);
    h->lock_fd = -1;
    free(h->boxes);
    h->boxes = NULL;
    h->nboxes = 0;
}

static void history_log(home_t *h, const char *op, const char *uuid, const home_record_t *r, const char *save, int box, int slot) {
    char p[700];
    path_of(h, p, sizeof p, "home/history.log", NULL);
    FILE *f = fopen(p, "a");
    if (!f) return;
    gen3_pk3_t pk;
    gen3_pk3_parse(r->payload, &pk);
    time_t t = time(NULL);
    struct tm tm;
    gmtime_r(&t, &tm);
    fprintf(f, "%04d-%02d-%02dT%02d:%02d:%02dZ %s %s species=%u save=%s box=%d slot=%d\n", tm.tm_year + 1900,
            tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec, op, uuid, pk.national, save, box + 1, slot + 1);
    fflush(f);
    fsync(fileno(f));
    fclose(f);
}

/* ---- preflight ---- */
void home_preflight_deposit(const gen3_save_t *sv, int box, int slot, home_preflight_t *pf) {
    memset(pf, 0, sizeof *pf);
    const uint8_t *raw = gen3_box_raw(sv, box, slot);
    if (!raw) { snprintf(pf->reason, sizeof pf->reason, "Invalid box position."); return; }
    if (sv->game == GEN3_GAME_UNKNOWN) { snprintf(pf->reason, sizeof pf->reason, "Save layout not identified."); return; }
    if (gen3_pk3_is_empty(raw)) { snprintf(pf->reason, sizeof pf->reason, "That slot is empty."); return; }
    gen3_pk3_t p;
    gen3_pk3_parse(raw, &p);
    if (!p.checksum_ok) { snprintf(pf->reason, sizeof pf->reason, "Pokémon data checksum is invalid; refusing to move it."); return; }
    if (p.bad_egg) { snprintf(pf->reason, sizeof pf->reason, "This is a Bad Egg; it cannot be stored."); return; }
    if (!p.national) { snprintf(pf->reason, sizeof pf->reason, "Unknown species index %u.", p.species); return; }
    pf->ok = true;
}

static int count_in_save(const gen3_save_t *sv, const uint8_t *payload, int *first_box) {
    int n = 0;
    *first_box = -1;
    for (int b = 0; b < GEN3_BOXES; b++)
        for (int s = 0; s < GEN3_BOX_SLOTS; s++)
            if (memcmp(gen3_box_raw(sv, b, s), payload, GEN3_PK3_BOX_SIZE) == 0) { if (*first_box < 0) *first_box = b; n++; }
    for (int i = 0; i < sv->party_count; i++)
        if (memcmp(sv->party[i], payload, GEN3_PK3_BOX_SIZE) == 0) { if (*first_box < 0) *first_box = GEN3_BOXES; n++; }
    return n;
}

int home_count_identical(const home_t *h, const uint8_t payload[GEN3_PK3_BOX_SIZE]) {
    int n = 0;
    for (int b = 0; b < h->nboxes; b++)
        for (int s = 0; s < HOME_BOX_SLOTS; s++) {
            if (!h->boxes[b].slot[s][0]) continue;
            home_record_t r;
            if (home_record_read(h, h->boxes[b].slot[s], &r) == 0 && r.payload_len == GEN3_PK3_BOX_SIZE &&
                memcmp(r.payload, payload, GEN3_PK3_BOX_SIZE) == 0)
                n++;
        }
    return n;
}

/* Duplication guard.  A save may already hold identical copies of a
 * Pokémon (made before PokéOS, e.g. by an in-game cloning glitch).  The
 * record remembers how many copies existed in that save + HOME when it was
 * deposited; a withdrawal is refused only if it would raise that total, e.g.
 * after an older save state that still contains the deposited Pokémon was
 * loaded.  Records without that count (older versions) keep the strict rule:
 * no identical copy may be in the destination save. */
void home_preflight_withdraw(const home_record_t *r, const gen3_save_t *sv, int box, int slot, int home_identical,
                             home_preflight_t *pf) {
    memset(pf, 0, sizeof *pf);
    if (r->format != REC_FMT_PK3 || r->payload_len != GEN3_PK3_BOX_SIZE) {
        snprintf(pf->reason, sizeof pf->reason, "Record format is not compatible with Gen III."); return;
    }
    if (r->state != REC_COMMITTED) { snprintf(pf->reason, sizeof pf->reason, "Record is mid-transaction."); return; }
    if (sv->game == GEN3_GAME_UNKNOWN) { snprintf(pf->reason, sizeof pf->reason, "Destination save layout not identified."); return; }
    const uint8_t *dst = gen3_box_raw(sv, box, slot);
    if (!dst || !gen3_pk3_is_empty(dst)) { snprintf(pf->reason, sizeof pf->reason, "Destination slot is not empty."); return; }
    gen3_pk3_t p;
    gen3_pk3_parse(r->payload, &p);
    if (!p.checksum_ok || !p.national) { snprintf(pf->reason, sizeof pf->reason, "Stored Pokémon data failed validation."); return; }
    int first_box;
    int in_save = count_in_save(sv, r->payload, &first_box);
    if (in_save > 0) {
        if (home_identical < 1) home_identical = 1;
        if (r->copies_at_deposit == 0 || in_save + home_identical > r->copies_at_deposit) {
            if (first_box == GEN3_BOXES)
                snprintf(pf->reason, sizeof pf->reason, "An identical Pokémon is already in this save's party. Refusing to duplicate.");
            else
                snprintf(pf->reason, sizeof pf->reason, "An identical Pokémon is already in this save (box %d). Refusing to duplicate.", first_box + 1);
            return;
        }
    }
    pf->ok = true;
}

/* ---- transactions ---- */
static int load_save(home_t *h, const char *path, gen3_game_t hint, gen3_save_t *sv, uint8_t pre_sha[20]) {
    uint8_t *buf; size_t len;
    if (pk_read_file(path, &buf, &len, 1u << 20) != 0) { seterr(h, "cannot read save %s", path); return -1; }
    char err[200];
    int r = gen3_save_load(sv, buf, len, hint, err, sizeof err);
    if (r == 0 && pre_sha) pk_sha1(buf, len, pre_sha);
    free(buf);
    if (r != 0) seterr(h, "save rejected: %s", err);
    return r;
}

static int write_and_verify(home_t *h, const char *path, const uint8_t *img, size_t len, const uint8_t post[20]) {
    if (pk_write_file_atomic(path, img, len) != 0) { seterr(h, "writing save failed: %s", strerror(errno)); return -1; }
    uint8_t chk[20];
    if (pk_file_sha1(path, chk) != 0 || memcmp(chk, post, 20) != 0) { seterr(h, "save verification after write failed"); return -1; }
    return 0;
}

static void journal_path(const home_t *h, char *p, size_t n) { path_of(h, p, n, "journal/txn.journal", NULL); }

int home_deposit_gen3(home_t *h, const char *save_path, gen3_game_t hint, const char *source_id, int box, int slot,
                      int home_box, int home_slot, char out_uuid[HOME_UUID_LEN + 1]) {
    gen3_save_t sv;
    uint8_t pre[20], post[20];
    char hex[41], jp[700], backup[700], num[32];
    if (load_save(h, save_path, hint, &sv, pre) != 0) return -1;
    home_preflight_t pf;
    home_preflight_deposit(&sv, box, slot, &pf);
    if (!pf.ok) { seterr(h, "%s", pf.reason); gen3_save_free(&sv); return -1; }
    long long need = 4LL * (long long)sv.size;
    long long fs1 = pk_free_space(h->root), fs2 = pk_free_space(save_path);
    if ((fs1 >= 0 && fs1 < need) || (fs2 >= 0 && fs2 < need)) { seterr(h, "not enough free space"); gen3_save_free(&sv); return -1; }

    home_record_t r;
    memset(&r, 0, sizeof r);
    pk_uuid(r.uuid);
    r.format = REC_FMT_PK3;
    r.state = REC_PENDING_DEPOSIT;
    r.provenance = PROV_GAME_SAVE;
    r.created = (uint64_t)time(NULL);
    snprintf(r.source_game, sizeof r.source_game, "%s", source_id ? source_id : gen3_game_name(sv.game));
    memcpy(r.source_save_sha1, pre, 20);
    r.source_box = (uint8_t)box;
    r.source_slot = (uint8_t)slot;
    r.payload_len = GEN3_PK3_BOX_SIZE;
    memcpy(r.payload, gen3_box_raw(&sv, box, slot), GEN3_PK3_BOX_SIZE);
    {
        int fb, total = count_in_save(&sv, r.payload, &fb) + home_count_identical(h, r.payload);
        r.copies_at_deposit = (uint8_t)(total > 255 ? 255 : total);
    }

    txn_journal_t j;
    journal_path(h, jp, sizeof jp);
    if (txn_begin(&j, jp) != 0) { seterr(h, "cannot create journal"); gen3_save_free(&sv); return -1; }
    pk_hex(pre, 20, hex);
    txn_put(&j, "op", "deposit");
    txn_put(&j, "save", save_path);
    txn_put(&j, "save_pre_sha1", hex);
    txn_put(&j, "record", r.uuid);
    snprintf(num, sizeof num, "%d", home_box); txn_put(&j, "home_box", num);
    snprintf(num, sizeof num, "%d", home_slot); txn_put(&j, "home_slot", num);
    txn_put(&j, "phase", "BEGIN");
    pk_fault_point("deposit_after_begin");

    char label[128];
    snprintf(label, sizeof label, "%s", strrchr(save_path, '/') ? strrchr(save_path, '/') + 1 : save_path);
    if (vault_snapshot(h->root, label, save_path, VAULT_KEEP, backup, sizeof backup, NULL) != 0) {
        seterr(h, "backup failed; nothing was changed");
        txn_end(&j); gen3_save_free(&sv); return -1;
    }
    txn_put(&j, "backup", backup);
    txn_put(&j, "phase", "BACKUP_OK");
    pk_fault_point("deposit_after_backup");

    if (home_record_write(h, &r) != 0) { seterr(h, "cannot write HOME record"); txn_end(&j); gen3_save_free(&sv); return -1; }
    txn_put(&j, "phase", "RECORD_STAGED");
    pk_fault_point("deposit_after_record");

    gen3_box_set(&sv, box, slot, NULL);
    uint8_t *img; size_t len;
    char err[200];
    if (gen3_save_build(&sv, &img, &len, err, sizeof err) != 0) {
        seterr(h, "%s", err);
        home_recover(h); /* rolls back the pending record */
        gen3_save_free(&sv);
        return -1;
    }
    pk_sha1(img, len, post);
    pk_hex(post, 20, hex);
    txn_put(&j, "save_post_sha1", hex);
    txn_put(&j, "phase", "SAVE_STAGED");
    pk_fault_point("deposit_after_stage");

    int wr = write_and_verify(h, save_path, img, len, post);
    free(img);
    gen3_save_free(&sv);
    if (wr != 0) { home_recover(h); return -1; }
    txn_put(&j, "phase", "SAVE_COMMITTED");
    pk_fault_point("deposit_after_commit");

    if (home_recover(h) != 0) return -1; /* finalize via the same idempotent path */
    if (out_uuid) snprintf(out_uuid, HOME_UUID_LEN + 1, "%s", r.uuid);
    return 0;
}

int home_withdraw_gen3(home_t *h, const char *uuid, const char *save_path, gen3_game_t hint, int box, int slot) {
    home_record_t r;
    if (home_record_read(h, uuid, &r) != 0) { seterr(h, "record %s unreadable", uuid); return -1; }
    gen3_save_t sv;
    uint8_t pre[20], post[20];
    char hex[41], jp[700], backup[700], num[32];
    if (load_save(h, save_path, hint, &sv, pre) != 0) return -1;
    home_preflight_t pf;
    home_preflight_withdraw(&r, &sv, box, slot, home_count_identical(h, r.payload), &pf);
    if (!pf.ok) { seterr(h, "%s", pf.reason); gen3_save_free(&sv); return -1; }
    long long need = 4LL * (long long)sv.size;
    long long fs1 = pk_free_space(h->root), fs2 = pk_free_space(save_path);
    if ((fs1 >= 0 && fs1 < need) || (fs2 >= 0 && fs2 < need)) { seterr(h, "not enough free space"); gen3_save_free(&sv); return -1; }

    txn_journal_t j;
    journal_path(h, jp, sizeof jp);
    if (txn_begin(&j, jp) != 0) { seterr(h, "cannot create journal"); gen3_save_free(&sv); return -1; }
    pk_hex(pre, 20, hex);
    txn_put(&j, "op", "withdraw");
    txn_put(&j, "save", save_path);
    txn_put(&j, "save_pre_sha1", hex);
    txn_put(&j, "record", uuid);
    snprintf(num, sizeof num, "%d", box); txn_put(&j, "save_box", num);
    snprintf(num, sizeof num, "%d", slot); txn_put(&j, "save_slot", num);
    txn_put(&j, "phase", "BEGIN");
    pk_fault_point("withdraw_after_begin");

    char label[128];
    snprintf(label, sizeof label, "%s", strrchr(save_path, '/') ? strrchr(save_path, '/') + 1 : save_path);
    if (vault_snapshot(h->root, label, save_path, VAULT_KEEP, backup, sizeof backup, NULL) != 0) {
        seterr(h, "backup failed; nothing was changed");
        txn_end(&j); gen3_save_free(&sv); return -1;
    }
    txn_put(&j, "backup", backup);
    txn_put(&j, "phase", "BACKUP_OK");
    pk_fault_point("withdraw_after_backup");

    r.state = REC_PENDING_WITHDRAW;
    if (home_record_write(h, &r) != 0) { seterr(h, "cannot update record"); home_recover(h); gen3_save_free(&sv); return -1; }
    txn_put(&j, "phase", "RECORD_STAGED");
    pk_fault_point("withdraw_after_record");

    gen3_box_set(&sv, box, slot, r.payload);
    uint8_t *img; size_t len;
    char err[200];
    if (gen3_save_build(&sv, &img, &len, err, sizeof err) != 0) {
        seterr(h, "%s", err); home_recover(h); gen3_save_free(&sv); return -1;
    }
    pk_sha1(img, len, post);
    pk_hex(post, 20, hex);
    txn_put(&j, "save_post_sha1", hex);
    txn_put(&j, "phase", "SAVE_STAGED");
    pk_fault_point("withdraw_after_stage");

    int wr = write_and_verify(h, save_path, img, len, post);
    free(img);
    gen3_save_free(&sv);
    if (wr != 0) { home_recover(h); return -1; }
    txn_put(&j, "phase", "SAVE_COMMITTED");
    pk_fault_point("withdraw_after_commit");
    return home_recover(h);
}

/* ---- recovery ---- */
static int finalize_deposit(home_t *h, const txn_journal_t *j) {
    const char *uuid = txn_get(j, "record");
    home_record_t r;
    if (!uuid || home_record_read(h, uuid, &r) != 0) return -1;
    if (r.state != REC_COMMITTED) {
        r.state = REC_COMMITTED;
        if (home_record_write(h, &r) != 0) return -1;
    }
    pk_fault_point("deposit_finalize_mid");
    const char *hb = txn_get(j, "home_box"), *hs = txn_get(j, "home_slot");
    if (place(h, uuid, hb ? atoi(hb) : -1, hs ? atoi(hs) : -1) != 0) return -1;
    history_log(h, "deposit", uuid, &r, txn_get(j, "save"), r.source_box, r.source_slot);
    return 0;
}

static int rollback_deposit(home_t *h, const txn_journal_t *j) {
    const char *uuid = txn_get(j, "record");
    if (!uuid || !valid_uuid(uuid)) return 0;
    home_record_t r;
    char p[700];
    path_of(h, p, sizeof p, "home/records/%s.pkr", uuid);
    if (home_record_read(h, uuid, &r) == 0 && r.state == REC_PENDING_DEPOSIT) {
        unlink(p);
        pk_fsync_dir(p);
    }
    unplace(h, uuid);
    return 0;
}

static int finalize_withdraw(home_t *h, const txn_journal_t *j) {
    const char *uuid = txn_get(j, "record");
    if (!uuid || !valid_uuid(uuid)) return -1;
    home_record_t r;
    char p[700];
    path_of(h, p, sizeof p, "home/records/%s.pkr", uuid);
    if (home_record_read(h, uuid, &r) == 0) {
        r.state = REC_WITHDRAWN;
        if (rec_write_dir(h, "history", &r) != 0) return -1;
        pk_fault_point("withdraw_finalize_mid");
        unlink(p);
        pk_fsync_dir(p);
        const char *sb = txn_get(j, "save_box"), *ss = txn_get(j, "save_slot");
        history_log(h, "withdraw", uuid, &r, txn_get(j, "save"), sb ? atoi(sb) : -1, ss ? atoi(ss) : -1);
    }
    return unplace(h, uuid);
}

static int rollback_withdraw(home_t *h, const txn_journal_t *j) {
    const char *uuid = txn_get(j, "record");
    home_record_t r;
    if (uuid && home_record_read(h, uuid, &r) == 0 && r.state != REC_COMMITTED) {
        r.state = REC_COMMITTED;
        return home_record_write(h, &r);
    }
    return 0;
}

int home_recover(home_t *h) {
    char jp[700];
    journal_path(h, jp, sizeof jp);
    txn_journal_t j;
    int lr = txn_load(&j, jp);
    if (lr == 1) return 0;
    if (lr < 0) {
        /* Torn header: journal created but nothing durable happened. */
        pk_log("HOME: discarding unreadable journal");
        unlink(jp);
        return 0;
    }
    const char *op = txn_get(&j, "op");
    bool dep = op && strcmp(op, "deposit") == 0;
    bool wd = op && strcmp(op, "withdraw") == 0;
    if (!dep && !wd) { txn_end(&j); return 0; }
    const char *save = txn_get(&j, "save");
    const char *pre_hex = txn_get(&j, "save_pre_sha1"), *post_hex = txn_get(&j, "save_post_sha1");
    const char *backup = txn_get(&j, "backup");
    int rc = 0;

    if (txn_has_phase(&j, "SAVE_COMMITTED")) {
        rc = dep ? finalize_deposit(h, &j) : finalize_withdraw(h, &j);
    } else if (!txn_has_phase(&j, "RECORD_STAGED")) {
        /* Save untouched by construction. */
        rc = dep ? rollback_deposit(h, &j) : rollback_withdraw(h, &j);
    } else {
        uint8_t cur[20];
        char cur_hex[41] = "";
        if (save && pk_file_sha1(save, cur) == 0) pk_hex(cur, 20, cur_hex);
        if (post_hex && strcmp(cur_hex, post_hex) == 0) {
            rc = dep ? finalize_deposit(h, &j) : finalize_withdraw(h, &j);
        } else if (pre_hex && strcmp(cur_hex, pre_hex) == 0) {
            rc = dep ? rollback_deposit(h, &j) : rollback_withdraw(h, &j);
        } else {
            /* Torn or unexpected save content: restore the verified backup. */
            uint8_t bsha[20];
            char bhex[41] = "";
            if (backup && pk_file_sha1(backup, bsha) == 0) pk_hex(bsha, 20, bhex);
            if (save && pre_hex && strcmp(bhex, pre_hex) == 0 && pk_copy_file(backup, save) == 0) {
                pk_log("HOME: restored %s from backup %s", save, backup);
                rc = dep ? rollback_deposit(h, &j) : rollback_withdraw(h, &j);
            } else {
                seterr(h, "Unrecoverable transaction: save does not match any known state and no valid backup. Journal kept at %s", jp);
                h->needs_attention = true;
                return -1;
            }
        }
    }
    if (rc != 0) { h->needs_attention = true; seterr(h, "recovery step failed; journal kept"); return -1; }
    txn_end(&j);
    h->recovered_txns++;
    return 0;
}
