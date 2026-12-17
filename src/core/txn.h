/* Write-ahead journal used by every save-modifying transaction.
 *
 * The journal is a small text file of key=value lines. Each phase line is
 * appended and fsync'd before the corresponding action is considered
 * durable, so recovery can always tell how far a transaction progressed. */
#ifndef POKEOS_TXN_H
#define POKEOS_TXN_H

#include <stdbool.h>

#define TXN_MAX_KV 32

typedef struct {
    char path[512];
    int nkv;
    char key[TXN_MAX_KV][32];
    char val[TXN_MAX_KV][512];
} txn_journal_t;

int txn_begin(txn_journal_t *j, const char *path);        /* create/truncate */
int txn_put(txn_journal_t *j, const char *key, const char *val); /* append + fsync */
int txn_load(txn_journal_t *j, const char *path);         /* 0 ok, 1 none, -1 error */
const char *txn_get(const txn_journal_t *j, const char *key); /* last value */
bool txn_has_phase(const txn_journal_t *j, const char *phase);
int txn_end(txn_journal_t *j);                             /* remove journal */

/* Exclusive advisory lock on a lock file (flock). */
int txn_lock(const char *lock_path);   /* returns fd or -1 */
void txn_unlock(int fd);

#endif
