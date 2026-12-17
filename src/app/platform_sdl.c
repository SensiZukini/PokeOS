/* SDL 1.2 backend for the RG Nano (FunKey SDK) and the desktop preview.
 *
 * RG Nano buttons arrive as keyboard events from fkgpiod:
 *   A=a B=b X=x Y=y Up=u Down=d Left=l Right=r Start=s L=m R=n Menu=q Fn=k
 * The desktop preview additionally accepts arrow keys, Enter, Backspace
 * and Escape. */
#include "app/platform.h"

#include <SDL/SDL.h>
#include <signal.h>
#include <string.h>

#include "app/input.h"
#include "platform_common.h"

static SDL_Surface *screen;
static int scale = 1;
static volatile sig_atomic_t quit_signal;

static void on_signal(int sig) { (void)sig; quit_signal = 1; }

int plat_init(int s) {
#ifdef POKEOS_TARGET_RGNANO
    scale = 1;
#else
    scale = s > 0 ? s : 2;
#endif
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return -1; }
    screen = SDL_SetVideoMode(FB_W * scale, FB_H * scale, 16, SDL_SWSURFACE);
    if (!screen) { fprintf(stderr, "SDL_SetVideoMode: %s\n", SDL_GetError()); SDL_Quit(); return -1; }
    SDL_ShowCursor(SDL_DISABLE);
    SDL_WM_SetCaption("PokéOS preview", NULL);
    SDL_EnableKeyRepeat(260, 70);
    /* powerdown sends SIGUSR1 to the recorded frontend pid before shutdown. */
    signal(SIGUSR1, on_signal);
    signal(SIGTERM, on_signal);
    signal(SIGINT, on_signal);
    return 0;
}

void plat_quit(void) { SDL_Quit(); }

void plat_present(const fb_t *fb) {
    if (SDL_MUSTLOCK(screen)) SDL_LockSurface(screen);
    uint8_t *dst = screen->pixels;
    if (scale == 1 && screen->pitch == FB_W * 2) {
        memcpy(dst, fb->px, sizeof fb->px);
    } else {
        for (int y = 0; y < FB_H * scale; y++) {
            uint16_t *row = (uint16_t *)(dst + y * screen->pitch);
            const uint16_t *src = fb->px + (y / scale) * FB_W;
            for (int x = 0; x < FB_W * scale; x++) row[x] = src[x / scale];
        }
    }
    if (SDL_MUSTLOCK(screen)) SDL_UnlockSurface(screen);
    SDL_Flip(screen);
}

unsigned plat_ticks(void) { return SDL_GetTicks(); }
int plat_shots_written(void) { return 0; }

static int map_key(SDLKey k) {
    switch (k) {
    case SDLK_u: case SDLK_UP: return KEY_UP;
    case SDLK_d: case SDLK_DOWN: return KEY_DOWN;
    case SDLK_l: case SDLK_LEFT: return KEY_LEFT;
    case SDLK_r: case SDLK_RIGHT: return KEY_RIGHT;
    case SDLK_a: case SDLK_RETURN: return KEY_A;
    case SDLK_b: case SDLK_BACKSPACE: return KEY_B;
    case SDLK_x: return KEY_X;
    case SDLK_y: return KEY_Y;
    case SDLK_m: case SDLK_PAGEUP: return KEY_L;
    case SDLK_n: case SDLK_PAGEDOWN: return KEY_R;
    case SDLK_s: return KEY_START;
    case SDLK_q: case SDLK_ESCAPE: return KEY_MENU;
    default: return KEY_NONE;
    }
}

int plat_wait_key(unsigned timeout_ms) {
    unsigned end = SDL_GetTicks() + timeout_ms;
    for (;;) {
        if (quit_signal) return KEY_QUIT;
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) return KEY_QUIT;
            if (ev.type == SDL_KEYDOWN) {
                int k = map_key(ev.key.keysym.sym);
                if (k != KEY_NONE) return k;
            }
        }
        if (SDL_GetTicks() >= end) return KEY_NONE;
        SDL_Delay(10);
    }
}

int plat_battery(bool *charging) { return sysfs_battery(charging); }
bool plat_clock_reliable(void) { return clock_looks_set(); }
