#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "core/util.h"

#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

/* ---- CRC32 (IEEE, reflected) ---- */
static uint32_t crc_table[256];
static int crc_ready;

uint32_t pk_crc32(uint32_t crc, const void *data, size_t len) {
    if (!crc_ready) {
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            crc_table[i] = c;
        }
        crc_ready = 1;
    }
    const uint8_t *p = data;
    crc = ~crc;
    while (len--) crc = crc_table[(crc ^ *p++) & 0xFF] ^ (crc >> 8);
    return ~crc;
}

/* ---- SHA-1 (FIPS 180-1) ---- */
#define ROL(v, n) (((v) << (n)) | ((v) >> (32 - (n))))
static void sha1_block(pk_sha1_t *s, const uint8_t *b) {
    uint32_t w[80], a, bb, c, d, e;
    for (int i = 0; i < 16; i++)
        w[i] = ((uint32_t)b[i * 4] << 24) | ((uint32_t)b[i * 4 + 1] << 16) | ((uint32_t)b[i * 4 + 2] << 8) | b[i * 4 + 3];
    for (int i = 16; i < 80; i++) w[i] = ROL(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    a = s->h[0]; bb = s->h[1]; c = s->h[2]; d = s->h[3]; e = s->h[4];
    for (int i = 0; i < 80; i++) {
        uint32_t f, k;
        if (i < 20) { f = (bb & c) | (~bb & d); k = 0x5A827999; }
        else if (i < 40) { f = bb ^ c ^ d; k = 0x6ED9EBA1; }
        else if (i < 60) { f = (bb & c) | (bb & d) | (c & d); k = 0x8F1BBCDC; }
        else { f = bb ^ c ^ d; k = 0xCA62C1D6; }
        uint32_t t = ROL(a, 5) + f + e + k + w[i];
        e = d; d = c; c = ROL(bb, 30); bb = a; a = t;
    }
    s->h[0] += a; s->h[1] += bb; s->h[2] += c; s->h[3] += d; s->h[4] += e;
}
void pk_sha1_init(pk_sha1_t *s) {
    s->h[0] = 0x67452301; s->h[1] = 0xEFCDAB89; s->h[2] = 0x98BADCFE; s->h[3] = 0x10325476; s->h[4] = 0xC3D2E1F0;
    s->len = 0; s->n = 0;
}
void pk_sha1_update(pk_sha1_t *s, const void *data, size_t len) {
    const uint8_t *p = data;
    s->len += len;
    while (len) {
        size_t take = 64 - s->n;
        if (take > len) take = len;
        memcpy(s->buf + s->n, p, take);
        s->n += take; p += take; len -= take;
        if (s->n == 64) { sha1_block(s, s->buf); s->n = 0; }
    }
}
void pk_sha1_final(pk_sha1_t *s, uint8_t out[20]) {
    uint64_t bits = s->len * 8;
    uint8_t pad = 0x80, z = 0, lb[8];
    pk_sha1_update(s, &pad, 1);
    while (s->n != 56) pk_sha1_update(s, &z, 1);
    for (int i = 0; i < 8; i++) lb[i] = (uint8_t)(bits >> (56 - 8 * i));
    pk_sha1_update(s, lb, 8);
    for (int i = 0; i < 5; i++) {
        out[i * 4] = (uint8_t)(s->h[i] >> 24); out[i * 4 + 1] = (uint8_t)(s->h[i] >> 16);
        out[i * 4 + 2] = (uint8_t)(s->h[i] >> 8); out[i * 4 + 3] = (uint8_t)s->h[i];
    }
}
void pk_sha1(const void *data, size_t len, uint8_t out[20]) {
    pk_sha1_t s; pk_sha1_init(&s); pk_sha1_update(&s, data, len); pk_sha1_final(&s, out);
}
void pk_hex(const uint8_t *in, size_t len, char *out) {
    static const char hx[] = "0123456789abcdef";
    for (size_t i = 0; i < len; i++) { out[i * 2] = hx[in[i] >> 4]; out[i * 2 + 1] = hx[in[i] & 15]; }
    out[len * 2] = 0;
}

/* ---- Files ---- */
int pk_read_file(const char *path, uint8_t **out, size_t *out_len, size_t max_len) {
    *out = NULL; *out_len = 0;
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return -1; }
    long sz = ftell(f);
    if (sz < 0 || (size_t)sz > max_len) { fclose(f); errno = EFBIG; return -1; }
    rewind(f);
    uint8_t *buf = malloc(sz ? (size_t)sz : 1);
    if (!buf) { fclose(f); return -1; }
    if (sz && fread(buf, 1, (size_t)sz, f) != (size_t)sz) { free(buf); fclose(f); return -1; }
    fclose(f);
    *out = buf; *out_len = (size_t)sz;
    return 0;
}

void pk_fsync_dir(const char *path) {
    char dir[1024];
    snprintf(dir, sizeof dir, "%s", path);
    char *slash = strrchr(dir, '/');
    if (slash) { if (slash == dir) slash[1] = 0; else *slash = 0; } else snprintf(dir, sizeof dir, ".");
    int fd = open(dir, O_RDONLY | O_DIRECTORY);
    if (fd >= 0) { fsync(fd); close(fd); }
}

int pk_write_file_atomic(const char *path, const void *data, size_t len) {
    char tmp[1100];
    snprintf(tmp, sizeof tmp, "%s.pkos-tmp", path);
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return -1;
    const uint8_t *p = data;
    size_t left = len;
    while (left) {
        ssize_t w = write(fd, p, left);
        if (w < 0) { if (errno == EINTR) continue; close(fd); unlink(tmp); return -1; }
        p += w; left -= (size_t)w;
    }
    if (fsync(fd) != 0) { close(fd); unlink(tmp); return -1; }
    if (close(fd) != 0) { unlink(tmp); return -1; }
    pk_fault_point("atomic_before_rename");
    if (rename(tmp, path) != 0) { unlink(tmp); return -1; }
    pk_fsync_dir(path);
    return 0;
}

int pk_copy_file(const char *src, const char *dst) {
    uint8_t *buf; size_t len;
    if (pk_read_file(src, &buf, &len, 64u << 20) != 0) return -1;
    int r = pk_write_file_atomic(dst, buf, len);
    free(buf);
    return r;
}

int pk_file_sha1(const char *path, uint8_t out[20]) {
    uint8_t *buf; size_t len;
    if (pk_read_file(path, &buf, &len, 64u << 20) != 0) return -1;
    pk_sha1(buf, len, out);
    free(buf);
    return 0;
}

int pk_mkdirs(const char *path) {
    char tmp[1024];
    snprintf(tmp, sizeof tmp, "%s", path);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') { *p = 0; if (mkdir(tmp, 0755) != 0 && errno != EEXIST) return -1; *p = '/'; }
    }
    if (mkdir(tmp, 0755) != 0 && errno != EEXIST) return -1;
    return 0;
}

int pk_file_exists(const char *path) { struct stat st; return stat(path, &st) == 0; }
long long pk_file_size(const char *path) { struct stat st; return stat(path, &st) == 0 ? (long long)st.st_size : -1; }
long long pk_free_space(const char *path) {
    struct statvfs v;
    if (statvfs(path, &v) != 0) return -1;
    return (long long)v.f_bavail * (long long)v.f_frsize;
}

void pk_uuid(char out[33]) {
    uint8_t b[16];
    int ok = 0;
    int fd = open("/dev/urandom", O_RDONLY);
    if (fd >= 0) { ok = read(fd, b, 16) == 16; close(fd); }
    if (!ok) {
        struct timeval tv; gettimeofday(&tv, NULL);
        srand((unsigned)(tv.tv_sec ^ tv.tv_usec ^ getpid()));
        for (int i = 0; i < 16; i++) b[i] = (uint8_t)rand();
    }
    b[6] = (b[6] & 0x0F) | 0x40; b[8] = (b[8] & 0x3F) | 0x80;
    pk_hex(b, 16, out);
}

void pk_fault_point(const char *name) {
    static int hits;
    const char *f = getenv("PK_FAULT");
    if (f && strcmp(f, name) == 0) {
        const char *nth = getenv("PK_FAULT_NTH");
        if (++hits < (nth ? atoi(nth) : 1)) return;
        fprintf(stderr, "[fault] simulated power loss at %s\n", name);
        _exit(99);
    }
}

static char log_path[512];
void pk_log_set_file(const char *path) { snprintf(log_path, sizeof log_path, "%s", path ? path : ""); }
void pk_log(const char *fmt, ...) {
    char msg[1024];
    va_list ap; va_start(ap, fmt); vsnprintf(msg, sizeof msg, fmt, ap); va_end(ap);
    fprintf(stderr, "[pokeos] %s\n", msg);
    if (log_path[0]) {
        FILE *f = fopen(log_path, "a");
        if (f) {
            time_t t = time(NULL); struct tm tm; localtime_r(&t, &tm);
            fprintf(f, "%04d-%02d-%02d %02d:%02d:%02d %s\n", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
                    tm.tm_hour, tm.tm_min, tm.tm_sec, msg);
            fclose(f);
        }
    }
}
