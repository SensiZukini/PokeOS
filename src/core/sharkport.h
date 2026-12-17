/* SharkPort (.sps) save container, written by GameShark / Action Replay
 * save tools.  Layout (little-endian): u32 len + "SharkPortSave", u32
 * platform (0x000F0000 = GBA), three u32-length strings (title, date,
 * notes), u32 payload length, payload = 28-byte cartridge header excerpt
 * (title[12], game code[4], ...) followed by the raw save data, then a u32
 * checksum.  Only extraction is supported; PokéOS never writes .sps. */
#ifndef POKEOS_SHARKPORT_H
#define POKEOS_SHARKPORT_H
#include <stddef.h>
#include <stdint.h>

typedef struct {
    char title[64];
    char date[64];
    char game_code[5];      /* from the embedded header excerpt */
    const uint8_t *data;    /* points into the input buffer */
    size_t data_len;
} sps_info_t;

/* 0 on success; -1 if buf is not a well-formed SharkPort GBA save. */
int sps_parse(const uint8_t *buf, size_t len, sps_info_t *out);

#endif
