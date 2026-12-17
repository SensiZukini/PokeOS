#include "core/vault.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "core/util.h"

void vault_label(const char *in, char *out, size_t outlen) {
    size_t o = 0;
    for (const char *p = in; *p && o + 1 < outlen; p++) {
        unsigned char c = (unsigned char)*p;
        out[o++] = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' ? (char)c : '_';
    }
    out[o] = 0;
    if (o == 0 || strcmp(out, ".") == 0 || strcmp(out, "..") == 0) snprintf(out, outlen, "unnamed");
}

static int cmp_entry(const void *a, const void *b) {
    const vault_entry_t *x = a, *y = b;
    return strcmp(y->name, x->name); /* names start with timestamp: newest first */
}

int vault_list(const char *root, const char *label, vault_entry_t *out, int max) {
    char dir[512], lab[128];
    vault_label(label, lab, sizeof lab);
    snprintf(dir, sizeof dir, "%s/vault/%s", root, lab);
    DIR *d = opendir(dir);
    if (!d) return 0;
    int n = 0, cap = 64;
    vault_entry_t *all = malloc(sizeof *all * (size_t)cap);
    struct dirent *de;
    while (all && (de = readdir(d))) {
        size_t l = strlen(de->d_name);
        if (l < 5 || strcmp(de->d_name + l - 4, ".sav") != 0) continue;
        if (n == cap) { cap *= 2; vault_entry_t *t = realloc(all, sizeof *all * (size_t)cap); if (!t) break; all = t; }
        vault_entry_t *e = &all[n++];
        snprintf(e->name, sizeof e->name, "%s", de->d_name);
        snprintf(e->path, sizeof e->path, "%s/%s", dir, de->d_name);
        struct stat st;
        if (stat(e->path, &st) == 0) { e->size = st.st_size; e->mtime = st.st_mtime; }
    }
    closedir(d);
    if (!all) return 0;
    qsort(all, (size_t)n, sizeof *all, cmp_entry);
    int c = n < max ? n : max;
    if (out) memcpy(out, all, sizeof *all * (size_t)c);
    free(all);
    return out ? c : n;
}

int vault_snapshot(const char *root, const char *label, const char *src, int keep, char *out_path, size_t out_len,
                   uint8_t sha1_out[20]) {
    uint8_t *buf; size_t len;
    if (pk_read_file(src, &buf, &len, 64u << 20) != 0) return -1;
    uint8_t sha[20];
    pk_sha1(buf, len, sha);
    char hex[41], lab[128], dir[512], path[700];
    pk_hex(sha, 20, hex);
    vault_label(label, lab, sizeof lab);
    snprintf(dir, sizeof dir, "%s/vault/%s", root, lab);
    if (pk_mkdirs(dir) != 0) { free(buf); return -1; }
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    snprintf(path, sizeof path, "%s/%04d%02d%02d-%02d%02d%02d-%.8s.sav", dir, tm.tm_year + 1900, tm.tm_mon + 1,
             tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec, hex);
    int r = 0;
    if (!pk_file_exists(path)) r = pk_write_file_atomic(path, buf, len);
    free(buf);
    if (r != 0) return -1;
    uint8_t chk[20];
    if (pk_file_sha1(path, chk) != 0 || memcmp(chk, sha, 20) != 0) return -1;
    if (sha1_out) memcpy(sha1_out, sha, 20);
    if (out_path) snprintf(out_path, out_len, "%s", path);
    if (keep > 0) {
        vault_entry_t list[256];
        int n = vault_list(root, label, list, 256);
        for (int i = keep; i < n; i++)
            if (strcmp(list[i].path, path) != 0) unlink(list[i].path);
    }
    return 0;
}

int vault_restore(const char *snapshot, const char *dst, int overwrite, char *written, size_t wlen) {
    char target[700];
    if (overwrite) snprintf(target, sizeof target, "%s", dst);
    else {
        time_t t = time(NULL);
        snprintf(target, sizeof target, "%s.restored-%lld", dst, (long long)t);
    }
    if (pk_copy_file(snapshot, target) != 0) return -1;
    uint8_t a[20], b[20];
    if (pk_file_sha1(snapshot, a) != 0 || pk_file_sha1(target, b) != 0 || memcmp(a, b, 20) != 0) return -1;
    if (written) snprintf(written, wlen, "%s", target);
    return 0;
}
