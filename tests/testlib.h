/* Minimal test harness (no external dependency). */
#ifndef POKEOS_TESTLIB_H
#define POKEOS_TESTLIB_H
#include <stdio.h>
#include <string.h>
extern int t_fail, t_pass;
#define CHECK(c) do { if (c) t_pass++; else { t_fail++; fprintf(stderr, "  FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
#define CHECK_EQ(a, b) do { long long _a = (long long)(a), _b = (long long)(b); if (_a == _b) t_pass++; else { t_fail++; \
    fprintf(stderr, "  FAIL %s:%d: %s == %s (%lld vs %lld)\n", __FILE__, __LINE__, #a, #b, _a, _b); } } while (0)
#define CHECK_STR(a, b) do { const char *_a = (a), *_b = (b); if (_a && _b && strcmp(_a, _b) == 0) t_pass++; else { t_fail++; \
    fprintf(stderr, "  FAIL %s:%d: \"%s\" == \"%s\"\n", __FILE__, __LINE__, _a ? _a : "(null)", _b ? _b : "(null)"); } } while (0)
#define RUN(fn) do { fprintf(stderr, "- %s\n", #fn); fn(); } while (0)
int t_report(const char *suite);
/* Creates a fresh temporary directory; returns static path. */
const char *t_tmpdir(const char *tag);
#endif
