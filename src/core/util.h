/* PokéCore utility layer: endian helpers, hashing, safe file I/O. */
#ifndef POKEOS_UTIL_H
#define POKEOS_UTIL_H

#include <stddef.h>
#include <stdint.h>

#define PK_ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

static inline uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static inline uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static inline void wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static inline void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

uint32_t pk_crc32(uint32_t crc, const void *data, size_t len);

typedef struct { uint32_t h[5]; uint64_t len; uint8_t buf[64]; size_t n; } pk_sha1_t;
void pk_sha1_init(pk_sha1_t *s);
void pk_sha1_update(pk_sha1_t *s, const void *data, size_t len);
void pk_sha1_final(pk_sha1_t *s, uint8_t out[20]);
void pk_sha1(const void *data, size_t len, uint8_t out[20]);
void pk_hex(const uint8_t *in, size_t len, char *out); /* out: 2*len+1 */

/* Reads a whole file (max_len guards against huge inputs). Caller frees. */
int pk_read_file(const char *path, uint8_t **out, size_t *out_len, size_t max_len);
/* Durable atomic replace: write tmp, fsync, rename, fsync parent dir. */
int pk_write_file_atomic(const char *path, const void *data, size_t len);
int pk_copy_file(const char *src, const char *dst);
int pk_file_sha1(const char *path, uint8_t out[20]);
int pk_mkdirs(const char *path);
int pk_file_exists(const char *path);
long long pk_file_size(const char *path);
/* Free bytes on the filesystem containing path, or -1. */
long long pk_free_space(const char *path);
void pk_fsync_dir(const char *path);

/* Random 128-bit UUID (v4) rendered as 32 hex chars. */
void pk_uuid(char out[33]);

/* Test hook: fault injection.  When a fault point named `name` matches the
 * PK_FAULT environment variable, the process exits immediately (simulates
 * power loss at that phase). */
void pk_fault_point(const char *name);

/* Logging to stderr and optional log file. */
void pk_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void pk_log_set_file(const char *path);

#endif
