/* Libretro core smoke test: dlopen a core, load a ROM, run 120 frames.
 * Build with the FunKey SDK and run under qemu-arm against the firmware's
 * target dir (see BUILD.md). Exit 0 if >= 100 frames were produced. */
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdarg.h>
#include <stdint.h>
struct retro_game_info { const char *path; const void *data; size_t size; const char *meta; };
struct retro_system_info { const char *n, *v, *ext; bool need_fullpath, block_extract; };
static int frames, audio;
static const char *sysdir = ".";
static void logcb(int lvl, const char *fmt, ...) { va_list ap; va_start(ap, fmt); if (lvl >= 2) vfprintf(stderr, fmt, ap); va_end(ap); }
static bool env(unsigned cmd, void *data) {
    switch (cmd) {
    case 9: case 31: *(const char **)data = sysdir; return true;   /* system / save dir */
    case 10: return true;
    case 3: *(bool *)data = true; return true;                    /* can dupe */
    case 27: ((void **)data)[0] = (void *)logcb; return true;     /* log interface */
    case 15: case 16: return false;                                /* variables */
    default: return false;
    }
}
static void vid(const void *d, unsigned w, unsigned h, size_t p) { (void)d; (void)p; if (w && h) frames++; }
static void aud(int16_t l, int16_t r) { (void)l; (void)r; audio++; }
static size_t audb(const int16_t *d, size_t f) { (void)d; audio += (int)f; return f; }
static void poll(void) {}
static int16_t st(unsigned a, unsigned b, unsigned c, unsigned d) { (void)a; (void)b; (void)c; (void)d; return 0; }
int main(int argc, char **argv) {
    if (argc < 3) return 2;
    void *h = dlopen(argv[1], RTLD_NOW);
    if (!h) { printf("dlopen: %s\n", dlerror()); return 1; }
#define S(t, n) typedef t; n##_t n = (n##_t)dlsym(h, #n); if (!n) { printf("missing %s\n", #n); return 1; }
    S(unsigned (*retro_api_version_t)(void), retro_api_version)
    S(void (*retro_get_system_info_t)(struct retro_system_info *), retro_get_system_info)
    S(void (*retro_set_environment_t)(bool (*)(unsigned, void *)), retro_set_environment)
    S(void (*retro_set_video_refresh_t)(void (*)(const void *, unsigned, unsigned, size_t)), retro_set_video_refresh)
    S(void (*retro_set_audio_sample_t)(void (*)(int16_t, int16_t)), retro_set_audio_sample)
    S(void (*retro_set_audio_sample_batch_t)(size_t (*)(const int16_t *, size_t)), retro_set_audio_sample_batch)
    S(void (*retro_set_input_poll_t)(void (*)(void)), retro_set_input_poll)
    S(void (*retro_set_input_state_t)(int16_t (*)(unsigned, unsigned, unsigned, unsigned)), retro_set_input_state)
    S(void (*retro_init_t)(void), retro_init)
    S(bool (*retro_load_game_t)(const struct retro_game_info *), retro_load_game)
    S(void (*retro_run_t)(void), retro_run)
    S(void (*retro_deinit_t)(void), retro_deinit)
    S(void (*retro_unload_game_t)(void), retro_unload_game)
    S(size_t (*retro_get_memory_size_t)(unsigned), retro_get_memory_size)
    struct retro_system_info si; memset(&si, 0, sizeof si);
    retro_get_system_info(&si);
    printf("core %s %s api %u\n", si.n, si.v, retro_api_version());
    retro_set_environment(env); retro_init();
    retro_set_video_refresh(vid); retro_set_audio_sample(aud); retro_set_audio_sample_batch(audb);
    retro_set_input_poll(poll); retro_set_input_state(st);
    FILE *f = fopen(argv[2], "rb"); fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f);
    void *rom = malloc(n); if (fread(rom, 1, n, f) != (size_t)n) return 1; fclose(f);
    struct retro_game_info gi = { argv[2], rom, (size_t)n, NULL };
    if (!retro_load_game(&gi)) { printf("load_game failed\n"); return 1; }
    for (int i = 0; i < 120; i++) retro_run();
    printf("frames %d audio %d sram %zu\n", frames, audio, retro_get_memory_size(0));
    retro_unload_game(); retro_deinit();
    return frames >= 100 ? 0 : 1;
}
