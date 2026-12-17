/* PokéVault: verified save snapshots. */
#ifndef POKEOS_VAULT_H
#define POKEOS_VAULT_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    char path[512];
    char name[128];
    long long size;
    long long mtime;
} vault_entry_t;

/* Copy src into <root>/vault/<label>/<YYYYmmdd-HHMMSS>-<sha8>.sav, verify
 * the copy's SHA-1 against the source bytes, then apply retention (keep the
 * newest `keep` snapshots for that label; keep<=0 keeps all). out_path may
 * be NULL. */
int vault_snapshot(const char *root, const char *label, const char *src, int keep, char *out_path, size_t out_len,
                   uint8_t sha1_out[20]);
/* Lists snapshots of a label, newest first. Returns count (<= max). */
int vault_list(const char *root, const char *label, vault_entry_t *out, int max);
/* Restores a snapshot into a NEW file next to dst (dst + ".restored-<ts>")
 * unless overwrite is set. Never overwrites silently. */
int vault_restore(const char *snapshot, const char *dst, int overwrite, char *written, size_t wlen);
/* Sanitises a string for use as a directory label. */
void vault_label(const char *in, char *out, size_t outlen);

#endif
