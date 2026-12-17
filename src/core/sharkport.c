#include "core/sharkport.h"

#include <string.h>

static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

static int rd_str(const uint8_t *buf, size_t len, size_t *o, char *out, size_t outlen) {
    if (*o + 4 > len) return -1;
    uint32_t n = rd32(buf + *o);
    *o += 4;
    if (n > len - *o) return -1;
    if (out) {
        size_t c = n < outlen - 1 ? n : outlen - 1;
        memcpy(out, buf + *o, c);
        out[c] = 0;
    }
    *o += n;
    return 0;
}

int sps_parse(const uint8_t *buf, size_t len, sps_info_t *out) {
    memset(out, 0, sizeof *out);
    size_t o = 0;
    char magic[16];
    if (rd_str(buf, len, &o, magic, sizeof magic) || strcmp(magic, "SharkPortSave") != 0) return -1;
    if (o + 4 > len || rd32(buf + o) != 0x000F0000u) return -1;
    o += 4;
    if (rd_str(buf, len, &o, out->title, sizeof out->title) || rd_str(buf, len, &o, out->date, sizeof out->date) ||
        rd_str(buf, len, &o, NULL, 0))
        return -1;
    if (o + 4 > len) return -1;
    uint32_t pl = rd32(buf + o);
    o += 4;
    if (pl < 0x1C || pl > len - o) return -1;
    memcpy(out->game_code, buf + o + 12, 4);
    for (int i = 0; i < 4; i++)
        if ((unsigned char)out->game_code[i] < 0x20 || (unsigned char)out->game_code[i] > 0x7E) out->game_code[i] = '?';
    out->data = buf + o + 0x1C;
    out->data_len = pl - 0x1C;
    return 0;
}
