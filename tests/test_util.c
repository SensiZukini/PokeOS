#include <stdlib.h>
#include <string.h>
#include "core/util.h"
#include "testlib.h"
#include "core/vault.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void t_hashes(void) {
    uint8_t d[20];
    char hx[41];
    pk_sha1("abc", 3, d);
    pk_hex(d, 20, hx);
    CHECK_STR(hx, "a9993e364706816aba3e25717850c26c9cd0d89d");
    pk_sha1("", 0, d);
    pk_hex(d, 20, hx);
    CHECK_STR(hx, "da39a3ee5e6b4b0d3255bfef95601890afd80709");
    const char *m = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    pk_sha1(m, strlen(m), d);
    pk_hex(d, 20, hx);
    CHECK_STR(hx, "84983e441c3bd26ebaae4aa1f95129e5e54670f1");
    CHECK_EQ(pk_crc32(0, "123456789", 9), 0xCBF43926u);
}

static void t_files(void) {
    const char *dir = t_tmpdir("util");
    char p[512];
    snprintf(p, sizeof p, "%s/a/b/c", dir);
    CHECK_EQ(pk_mkdirs(p), 0);
    snprintf(p, sizeof p, "%s/a/b/c/file.bin", dir);
    CHECK_EQ(pk_write_file_atomic(p, "hello", 5), 0);
    uint8_t *b; size_t n;
    CHECK_EQ(pk_read_file(p, &b, &n, 100), 0);
    CHECK_EQ(n, 5);
    CHECK(memcmp(b, "hello", 5) == 0);
    free(b);
    CHECK_EQ(pk_read_file(p, &b, &n, 3), -1); /* max_len guard */
    char tmp[600];
    snprintf(tmp, sizeof tmp, "%s.pkos-tmp", p);
    CHECK(!pk_file_exists(tmp));
    char u1[33], u2[33];
    pk_uuid(u1); pk_uuid(u2);
    CHECK_EQ(strlen(u1), 32);
    CHECK(strcmp(u1, u2) != 0);
    CHECK_EQ(u1[12], '4');
}

static void t_vault(void) {
    const char *root = t_tmpdir("vault");
    char src[600], p[700];
    snprintf(src, sizeof src, "%s/game.sav", root);
    /* five different contents in quick succession (same second) */
    for (int i = 0; i < 5; i++) {
        uint8_t data[64];
        memset(data, 'a' + i, sizeof data);
        CHECK_EQ(pk_write_file_atomic(src, data, sizeof data), 0);
        CHECK_EQ(vault_snapshot(root, "game.sav", src, 3, p, sizeof p, NULL), 0);
    }
    vault_entry_t e[10];
    int n = vault_list(root, "game.sav", e, 10);
    CHECK_EQ(n, 3);                                   /* retention */
    uint8_t *b; size_t len;
    CHECK_EQ(pk_read_file(e[0].path, &b, &len, 1024), 0);
    CHECK_EQ(b[0], 'e');                              /* newest first despite equal timestamps */
    free(b);
    CHECK_EQ(strncmp(e[0].name, "000005-", 7), 0);
    CHECK_EQ(strncmp(e[2].name, "000003-", 7), 0);
    /* identical content -> newest snapshot reused, no new file */
    CHECK_EQ(vault_snapshot(root, "game.sav", src, 3, p, sizeof p, NULL), 0);
    CHECK_EQ(vault_list(root, "game.sav", e, 10), 3);
    CHECK_STR(p, e[0].path);
    /* damaged newest snapshot does not block a new backup */
    uint8_t junk[64];
    memset(junk, 'e', sizeof junk);
    junk[10] = 'X';
    FILE *f = fopen(e[0].path, "r+b");
    fwrite(junk, 1, sizeof junk, f);
    fclose(f);
    CHECK_EQ(vault_snapshot(root, "game.sav", src, 10, p, sizeof p, NULL), 0);
    n = vault_list(root, "game.sav", e, 10);
    CHECK_EQ(n, 4);
    CHECK_EQ(strncmp(e[0].name, "000006-", 7), 0);
    /* restore to a side file never overwrites */
    char w[700];
    CHECK_EQ(vault_restore(e[0].path, src, 0, w, sizeof w), 0);
    CHECK(strstr(w, ".restored-") != NULL);
}

int main(void) {
    RUN(t_hashes);
    RUN(t_vault);
    RUN(t_files);
    return t_report("test_util");
}
