#define _GNU_SOURCE
#include "testlib.h"
#include <stdlib.h>
#include <unistd.h>
int t_fail, t_pass;
int t_report(const char *suite) {
    fprintf(stderr, "%s: %d passed, %d failed\n", suite, t_pass, t_fail);
    return t_fail ? 1 : 0;
}
const char *t_tmpdir(const char *tag) {
    static char buf[256];
    const char *base = getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp";
    snprintf(buf, sizeof buf, "%s/pokeos-%s-XXXXXX", base, tag);
    if (!mkdtemp(buf)) { perror("mkdtemp"); exit(2); }
    return buf;
}
