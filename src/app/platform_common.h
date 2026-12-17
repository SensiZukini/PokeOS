/* Helpers shared by platform backends (included once per backend). */
#include <stdio.h>
#include <time.h>

static int read_int_file(const char *path, int *out) {
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    int ok = fscanf(f, "%d", out) == 1;
    fclose(f);
    return ok ? 0 : -1;
}

static int sysfs_battery(bool *charging) {
    int present = 0, cap = -1, usb = 0;
    if (charging) *charging = false;
    if (read_int_file("/sys/class/power_supply/axp20x-battery/present", &present) != 0 || !present) return -1;
    if (read_int_file("/sys/class/power_supply/axp20x-battery/capacity", &cap) != 0) return -1;
    if (cap < 0 || cap > 100) return -1;
    if (read_int_file("/sys/class/power_supply/axp20x-usb/present", &usb) == 0 && charging) *charging = usb != 0;
    return cap;
}

static bool clock_looks_set(void) {
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    return tm.tm_year + 1900 >= 2024;
}
