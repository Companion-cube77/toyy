/* Host-only: scripted input through game_frame() in powder mode, dumps screenshots. */
#include <stdio.h>
#include <time.h>
#include "../src/game.h"
#include "../src/powder.h"
void par_for(JobFn fn, int n) { for (int i = 0; i < n; i++) fn(i); }
static uint32_t fb[SCREEN_W * SCREEN_H];
static Input in;
static const char *dir;
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static double tstep; static int nf;
static void shot(const char *name) {
    game_draw(fb);
    char p[512]; snprintf(p, sizeof p, "%s/%s.ppm", dir, name);
    FILE *f = fopen(p, "wb"); fprintf(f, "P6 %d %d 255\n", SCREEN_W, SCREEN_H);
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) { fputc(fb[i] >> 16 & 255, f); fputc(fb[i] >> 8 & 255, f); fputc(fb[i] & 255, f); }
    fclose(f);
}
static void run(int n, uint32_t held, float lx, float ly) {
    for (int i = 0; i < n; i++) { in.held = held; in.lx = lx; in.ly = ly; double a = now(); game_frame(&in, 60); tstep += now() - a; nf++; }
}
static void tap(int b) { run(1, 1u << b, 0, 0); run(1, 0, 0, 0); }
static void taps(int b, int n) { while (n--) tap(b); }
#define A (1u << B_A)
#define Bb (1u << B_B)
int main(int argc, char **argv) {
    dir = argv[1]; in.raw_button = 4;
    game_init(); shot("p_help"); tap(B_A);
    /* lava and water: erase the dam */
    run(70, Bb, 0, 1); run(240, 0, 0, 0); shot("p_lavawater"); run(300, 0, 0, 0); shot("p_lavawater2");
    /* picker */
    tap(B_SELECT); taps(B_DOWN, 2); taps(B_RIGHT, 3); shot("p_picker"); tap(B_B);
    /* heat and pressure views */
    tap(B_Y); run(1, 0, 0, 0); shot("p_heat"); tap(B_Y); shot("p_pressure"); tap(B_Y);
    /* menu */
    tap(B_START); tap(B_DOWN); shot("p_menu");
    taps(B_DOWN, 1); tap(B_RIGHT);                 /* scene -> powder keg */
    tap(B_START);
    /* choose FIRE from the picker: sand(1) -> down 2 = 17 -> right 2 = 19 */
    tap(B_SELECT); taps(B_DOWN, 2); taps(B_RIGHT, 2); tap(B_A);
    run(43, 0, -1, 0); run(4, 0, 0, -1);           /* cursor to the left end of the fuse */
    run(6, A, 0, 0); run(70, 0, 0, 0); shot("p_fuse");
    for (int guard = 0; guard < 600; guard++) { int tnt = 0; for (int y = 0; y < PH; y++) for (int x = 0; x < PW; x++) tnt += grid[y][x].type == E_TNT; if (!tnt) break; run(1, 0, 0, 0); }
    run(4, 0, 0, 0); shot("p_boom1"); run(8, 0, 0, 0); shot("p_boom2"); tap(B_Y); tap(B_Y); shot("p_boom_pressure"); tap(B_Y);
    run(25, 0, 0, 0); shot("p_boom3"); run(200, 0, 0, 0); shot("p_boom4");
    printf("avg frame logic %.2f ms over %d frames, cells %d\n", tstep / nf * 1000, nf, pw_count);
    double t0 = now(); for (int i = 0; i < 100; i++) game_draw(fb); printf("draw %.2f ms\n", (now() - t0) / 100 * 1000);
    return 0;
}
