/* SDL2 front end: window, controller mapping, main loop. */
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"

/* Defaults follow the stock firmware / NextUI layout for the Smart Pro.
 * Everything can be overridden in controls.cfg next to the program. */
typedef struct { int btn[B_COUNT]; int lx, ly, rx, ry, l2axis, r2axis; } Map;
static Map map = {
    .btn = { [B_A] = 1, [B_B] = 0, [B_X] = 3, [B_Y] = 2, [B_L1] = 4, [B_R1] = 5, [B_L2] = -1, [B_R2] = -1,
             [B_SELECT] = 6, [B_START] = 7, [B_MENU] = 8, [B_UP] = -1, [B_DOWN] = -1, [B_LEFT] = -1, [B_RIGHT] = -1 },
    .lx = 0, .ly = 1, .rx = 3, .ry = 4, .l2axis = 2, .r2axis = 5 };
static const char *NAMES[B_COUNT] = { "A", "B", "X", "Y", "L1", "R1", "L2", "R2", "SELECT", "START", "MENU", "UP", "DOWN", "LEFT", "RIGHT" };

static void load_cfg(const char *path) {
    FILE *f = fopen(path, "r"); char line[128];
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        char k[32]; int v;
        if (line[0] == '#' || sscanf(line, " %31[A-Za-z0-9_] = %d", k, &v) != 2) continue;
        for (int i = 0; i < B_COUNT; i++) if (!strcmp(k, NAMES[i])) map.btn[i] = v;
        if (!strcmp(k, "LX")) map.lx = v; else if (!strcmp(k, "LY")) map.ly = v;
        else if (!strcmp(k, "RX")) map.rx = v; else if (!strcmp(k, "RY")) map.ry = v;
        else if (!strcmp(k, "L2AXIS")) map.l2axis = v; else if (!strcmp(k, "R2AXIS")) map.r2axis = v;
    }
    fclose(f);
}

static float axis(SDL_Joystick *js, int a) {
    if (!js || a < 0 || a >= SDL_JoystickNumAxes(js)) return 0;
    return SDL_JoystickGetAxis(js, a) / 32767.0f;
}
/* triggers rest at -1 or 0 depending on the driver: count only a clear push from rest */
static float trig_rest[2] = { 2, 2 };
static int trigger(SDL_Joystick *js, int a, int which) {
    if (!js || a < 0 || a >= SDL_JoystickNumAxes(js)) return 0;
    float v = axis(js, a);
    if (trig_rest[which] > 1.5f) trig_rest[which] = v;
    return v - trig_rest[which] > 0.5f;
}

static void poll_input(SDL_Joystick *js, Input *in) {
    uint32_t h = 0;
    float rx = 0, ry = 0, lx = 0, ly = 0;
    if (js) {
        int nb = SDL_JoystickNumButtons(js);
        for (int i = 0; i < B_COUNT; i++)
            if (map.btn[i] >= 0 && map.btn[i] < nb && SDL_JoystickGetButton(js, map.btn[i])) h |= 1u << i;
        for (int b = 0; b < nb; b++) if (SDL_JoystickGetButton(js, b)) in->raw_button = b;
        if (SDL_JoystickNumHats(js) > 0) {
            Uint8 hat = SDL_JoystickGetHat(js, 0);
            if (hat & SDL_HAT_UP) h |= 1u << B_UP;
            if (hat & SDL_HAT_DOWN) h |= 1u << B_DOWN;
            if (hat & SDL_HAT_LEFT) h |= 1u << B_LEFT;
            if (hat & SDL_HAT_RIGHT) h |= 1u << B_RIGHT;
        }
        if (trigger(js, map.l2axis, 0)) h |= 1u << B_L2;
        if (trigger(js, map.r2axis, 1)) h |= 1u << B_R2;
        lx = axis(js, map.lx); ly = axis(js, map.ly); rx = axis(js, map.rx); ry = axis(js, map.ry);
    }
    /* keyboard, for testing on a PC */
    const Uint8 *k = SDL_GetKeyboardState(0);
    static const int KEYS[B_COUNT] = { SDL_SCANCODE_X, SDL_SCANCODE_Z, SDL_SCANCODE_S, SDL_SCANCODE_A, SDL_SCANCODE_Q, SDL_SCANCODE_W,
        SDL_SCANCODE_E, SDL_SCANCODE_R, SDL_SCANCODE_TAB, SDL_SCANCODE_RETURN, SDL_SCANCODE_ESCAPE,
        SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT };
    for (int i = 0; i < B_COUNT; i++) if (k[KEYS[i]]) h |= 1u << i;
    in->held = h; in->lx = lx; in->ly = ly; in->rx = rx; in->ry = ry;
}

int main(int argc, char **argv) {
    int max_frames = 0, threads = 0, windowed = 0;
    char path[512] = "controls.cfg";
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--frames") && i + 1 < argc) max_frames = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--threads") && i + 1 < argc) threads = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--windowed")) windowed = 1;
        else if (!strcmp(argv[i], "--cfg") && i + 1 < argc) snprintf(path, sizeof path, "%s", argv[++i]);
    }
    load_cfg(path);
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK) < 0) { fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 1; }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_Window *win = SDL_CreateWindow("SplashBox", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, 1280, 720,
                                       windowed ? SDL_WINDOW_SHOWN : SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (!win) { fprintf(stderr, "window: %s\n", SDL_GetError()); return 1; }
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) { fprintf(stderr, "renderer: %s\n", SDL_GetError()); return 1; }
    SDL_RenderSetLogicalSize(ren, SCREEN_W, SCREEN_H);
    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H);
    if (!tex) { fprintf(stderr, "texture: %s\n", SDL_GetError()); return 1; }
    SDL_ShowCursor(0);

    SDL_Joystick *js = 0;
    if (SDL_NumJoysticks() > 0) js = SDL_JoystickOpen(0);
    if (threads <= 0) { threads = SDL_GetCPUCount(); if (threads > 4) threads = 4; if (threads < 1) threads = 1; }
    par_init(threads);
    fprintf(stderr, "splashbox: %d threads, joystick %s\n", threads, js ? SDL_JoystickName(js) : "none");

    static uint32_t fb[SCREEN_W * SCREEN_H];
    Input in; memset(&in, 0, sizeof in); in.raw_button = -1;
    game_init();
    Uint64 freq = SDL_GetPerformanceFrequency(), last = SDL_GetPerformanceCounter(), acc = 0;
    float fps = 60; int running = 1, frames = 0; Uint32 fps_t = SDL_GetTicks(); int fps_n = 0;
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) if (e.type == SDL_QUIT) running = 0;
        if (!js && SDL_NumJoysticks() > 0) js = SDL_JoystickOpen(0);
        poll_input(js, &in);
        if (!game_frame(&in, fps)) break;
        game_draw(fb);
        SDL_UpdateTexture(tex, 0, fb, SCREEN_W * 4);
        SDL_RenderClear(ren);
        SDL_RenderCopy(ren, tex, 0, 0);
        SDL_RenderPresent(ren);
        /* hold 60 fps even when vsync is unavailable */
        Uint64 now = SDL_GetPerformanceCounter();
        acc = now - last; last = now;
        double dt = (double)acc / freq;
        if (dt < 1.0 / 60 - 0.001) SDL_Delay((Uint32)((1.0 / 60 - dt) * 1000));
        fps_n++;
        if (SDL_GetTicks() - fps_t >= 500) { fps = fps_n * 1000.0f / (SDL_GetTicks() - fps_t); fps_n = 0; fps_t = SDL_GetTicks(); }
        if (max_frames && ++frames >= max_frames) break;
    }
    par_shutdown();
    if (js) SDL_JoystickClose(js);
    SDL_DestroyTexture(tex); SDL_DestroyRenderer(ren); SDL_DestroyWindow(win); SDL_Quit();
    return 0;
}
