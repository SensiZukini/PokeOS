/* Fault injection: simulated power loss at every durable phase of deposit
 * and withdraw, followed by recovery. Invariant: the Pokémon exists in
 * exactly one place (save XOR HOME), the save always parses, and no
 * journal is left behind after recovery. */
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "core/home.h"
#include "fixture.h"
#include "testlib.h"

static int count_in_save(const char *save, const uint8_t mon[80]) {
    gen3_save_t sv;
    if (fx_load(save, &sv) != 0) return -1;
    int n = 0;
    for (int b = 0; b < GEN3_BOXES; b++)
        for (int s = 0; s < GEN3_BOX_SLOTS; s++)
            if (memcmp(gen3_box_raw(&sv, b, s), mon, 80) == 0) n++;
    gen3_save_free(&sv);
    return n;
}

static int count_in_home(home_t *h, const uint8_t mon[80]) {
    int n = 0;
    for (int b = 0; b < h->nboxes; b++)
        for (int s = 0; s < HOME_BOX_SLOTS; s++) {
            if (!h->boxes[b].slot[s][0]) continue;
            home_record_t r;
            if (home_record_read(h, h->boxes[b].slot[s], &r) == 0 && r.state == REC_COMMITTED && memcmp(r.payload, mon, 80) == 0) n++;
        }
    return n;
}

typedef int (*op_fn)(const char *root, const char *save);

static int do_deposit(const char *root, const char *save) {
    home_t h;
    if (home_open(&h, root) != 0) return 1;
    char u[33];
    int r = home_deposit_gen3(&h, save, GEN3_GAME_E, NULL, 0, 1, -1, -1, u);
    home_close(&h);
    return r == 0 ? 0 : 2;
}

static int do_withdraw(const char *root, const char *save) {
    home_t h;
    if (home_open(&h, root) != 0) return 1;
    int r = home_withdraw_gen3(&h, h.boxes[0].slot[0], save, GEN3_GAME_E, 4, 4);
    home_close(&h);
    return r == 0 ? 0 : 2;
}

static int run_with_fault(op_fn fn, const char *root, const char *save, const char *fault, int nth) {
    pid_t pid = fork();
    if (pid == 0) {
        setenv("PK_FAULT", fault, 1);
        char n[16];
        snprintf(n, sizeof n, "%d", nth);
        setenv("PK_FAULT_NTH", n, 1);
        _exit(fn(root, save));
    }
    int st = 0;
    waitpid(pid, &st, 0);
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

static void scenario(const char *opname, const char *fault, int nth, int corrupt_save) {
    const char *root = t_tmpdir("txn");
    char save[600];
    snprintf(save, sizeof save, "%s/game.sav", root);
    fx_write_save(save, GEN3_GAME_E, 4);
    gen3_save_t sv;
    fx_load(save, &sv);
    uint8_t mon[80];
    memcpy(mon, gen3_box_raw(&sv, 0, 1), 80);
    gen3_save_free(&sv);
    bool wd = strcmp(opname, "withdraw") == 0;
    if (wd) CHECK_EQ(do_deposit(root, save), 0); /* precondition: mon in HOME */

    int code = run_with_fault(wd ? do_withdraw : do_deposit, root, save, fault, nth);
    if (corrupt_save) {
        /* torn write: truncate the save to half */
        uint8_t *b; size_t n;
        pk_read_file(save, &b, &n, 1 << 20);
        pk_write_file_atomic(save, b, n / 2);
        free(b);
    }
    home_t h;
    int open_rc = home_open(&h, root);
    CHECK_EQ(open_rc, 0);
    if (open_rc != 0) { fprintf(stderr, "    %s\n", h.last_error); return; }
    int in_save = count_in_save(save, mon), in_home = count_in_home(&h, mon);
    char jp[700];
    snprintf(jp, sizeof jp, "%s/journal/txn.journal", root);
    fprintf(stderr, "    %-8s fault=%-24s nth=%d corrupt=%d exit=%d -> save=%d home=%d\n", opname, fault, nth, corrupt_save,
            code, in_save, in_home);
    CHECK(in_save >= 0);                 /* save parses */
    CHECK_EQ(in_save + in_home, 1);      /* exactly one copy */
    CHECK(!pk_file_exists(jp));
    CHECK(!h.needs_attention);
    /* no pending records left behind */
    for (int b = 0; b < h.nboxes; b++)
        for (int s = 0; s < HOME_BOX_SLOTS; s++)
            if (h.boxes[b].slot[s][0]) {
                home_record_t r;
                CHECK_EQ(home_record_read(&h, h.boxes[b].slot[s], &r), 0);
                CHECK_EQ(r.state, REC_COMMITTED);
            }
    home_close(&h);
}

static void t_deposit_faults(void) {
    const char *faults[] = {"deposit_after_begin", "deposit_after_backup", "deposit_after_record",
                            "deposit_after_stage", "deposit_after_commit", "deposit_finalize_mid"};
    for (size_t i = 0; i < sizeof faults / sizeof *faults; i++) scenario("deposit", faults[i], 1, 0);
    /* every atomic rename (backup, record, save, record finalize, boxes) */
    for (int nth = 1; nth <= 6; nth++) scenario("deposit", "atomic_before_rename", nth, 0);
    /* power loss after staging + torn save file -> backup restore */
    scenario("deposit", "deposit_after_stage", 1, 1);
}

static void t_withdraw_faults(void) {
    const char *faults[] = {"withdraw_after_begin", "withdraw_after_backup", "withdraw_after_record",
                            "withdraw_after_stage", "withdraw_after_commit", "withdraw_finalize_mid"};
    for (size_t i = 0; i < sizeof faults / sizeof *faults; i++) scenario("withdraw", faults[i], 1, 0);
    for (int nth = 1; nth <= 6; nth++) scenario("withdraw", "atomic_before_rename", nth, 0);
    scenario("withdraw", "withdraw_after_stage", 1, 1);
}

int main(void) {
    RUN(t_deposit_faults);
    RUN(t_withdraw_faults);
    return t_report("test_txn");
}
