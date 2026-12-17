#include "core/txn.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/file.h>
#include <unistd.h>

#include "core/util.h"

static int append_line(const char *path, const char *line) {
    int fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd < 0) return -1;
    size_t len = strlen(line);
    ssize_t w = write(fd, line, len);
    int ok = (w == (ssize_t)len) && fsync(fd) == 0;
    close(fd);
    return ok ? 0 : -1;
}

int txn_begin(txn_journal_t *j, const char *path) {
    memset(j, 0, sizeof *j);
    snprintf(j->path, sizeof j->path, "%s", path);
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return -1;
    int ok = write(fd, "pokeos-journal=1\n", 17) == 17 && fsync(fd) == 0;
    close(fd);
    pk_fsync_dir(path);
    return ok ? 0 : -1;
}

int txn_put(txn_journal_t *j, const char *key, const char *val) {
    char line[600];
    if (strchr(val, '\n') || strchr(key, '=')) return -1;
    snprintf(line, sizeof line, "%s=%s\n", key, val);
    if (append_line(j->path, line) != 0) return -1;
    if (j->nkv < TXN_MAX_KV) {
        snprintf(j->key[j->nkv], sizeof j->key[0], "%s", key);
        snprintf(j->val[j->nkv], sizeof j->val[0], "%s", val);
        j->nkv++;
    }
    return 0;
}

int txn_load(txn_journal_t *j, const char *path) {
    memset(j, 0, sizeof *j);
    snprintf(j->path, sizeof j->path, "%s", path);
    FILE *f = fopen(path, "r");
    if (!f) return errno == ENOENT ? 1 : -1;
    char line[600];
    int header = 0;
    while (fgets(line, sizeof line, f)) {
        size_t l = strlen(line);
        if (l == 0 || line[l - 1] != '\n') break; /* torn final line: ignore */
        line[l - 1] = 0;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        if (!header) { header = strcmp(line, "pokeos-journal") == 0; continue; }
        if (j->nkv < TXN_MAX_KV) {
            /* keys/values PokéOS writes always fit; ignore anything else */
            if ((size_t)snprintf(j->key[j->nkv], sizeof j->key[0], "%s", line) >= sizeof j->key[0] ||
                (size_t)snprintf(j->val[j->nkv], sizeof j->val[0], "%s", eq + 1) >= sizeof j->val[0])
                continue;
            j->nkv++;
        }
    }
    fclose(f);
    return header ? 0 : -1;
}

const char *txn_get(const txn_journal_t *j, const char *key) {
    for (int i = j->nkv - 1; i >= 0; i--)
        if (strcmp(j->key[i], key) == 0) return j->val[i];
    return NULL;
}

bool txn_has_phase(const txn_journal_t *j, const char *phase) {
    for (int i = 0; i < j->nkv; i++)
        if (strcmp(j->key[i], "phase") == 0 && strcmp(j->val[i], phase) == 0) return true;
    return false;
}

int txn_end(txn_journal_t *j) {
    int r = unlink(j->path);
    pk_fsync_dir(j->path);
    return r == 0 || errno == ENOENT ? 0 : -1;
}

int txn_lock(const char *lock_path) {
    int fd = open(lock_path, O_RDWR | O_CREAT, 0644);
    if (fd < 0) return -1;
    if (flock(fd, LOCK_EX | LOCK_NB) != 0) { close(fd); return -1; }
    return fd;
}

void txn_unlock(int fd) {
    if (fd >= 0) { flock(fd, LOCK_UN); close(fd); }
}
