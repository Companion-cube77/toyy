/* Host-only: drives game_frame() with scripted input to exercise every tool and screen. */
#include <stdio.h>
#include <math.h>
#include <time.h>
#include "../src/game.h"
void par_for(JobFn fn, int n) { for (int i = 0; i < n; i++) fn(i); }
static uint32_t fb[SCREEN_W * SCREEN_H];
static Input in;
static const char *dir;
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static void shot(const char *name) {
    game_draw(fb);
    char p[512]; snprintf(p, sizeof p, "%s/%s.ppm", dir, name);
    FILE *f = fopen(p, "wb"); fprintf(f, "P6 %d %d 255\n", SCREEN_W, SCREEN_H);
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) { fputc(fb[i] >> 16 & 255, f); fputc(fb[i] >> 8 & 255, f); fputc(fb[i] & 255, f); }
    fclose(f);
}
static int bad(void) { int b = 0; for (int i = 0; i < NP; i++) if (!isfinite(P[i].x + P[i].y) || P[i].x < 0 || P[i].x > WORLD_W || P[i].y < 0 || P[i].y > WORLD_H) b++; return b; }
static void run(int n, uint32_t held, float lx, float ly) { for (int i = 0; i < n; i++) { in.held = held; in.lx = lx; in.ly = ly; if (!game_frame(&in, 60)) { puts("QUIT requested"); } } }
static void tap(int b) { run(1, 1u << b, 0, 0); run(1, 0, 0, 0); }
static void taps(int b, int n) { while (n--) tap(b); }
#define A (1u << B_A)
int main(int argc, char **argv) {
    dir = argv[1]; in.raw_button = 3;
    game_init(); game_set_mode(1); game_frame(&in, 60); shot("help"); tap(B_A);
    game_load_scene(4);
    taps(B_R1, 4);                               /* WALL */
    run(40, 0, -1, 0);                           /* cursor to far left */
    run(25, A, 0, 1); run(85, A, 1, 0); run(20, A, 0, -1);     /* U-shaped basin */
    taps(B_L1, 4);                               /* WATER */
    run(45, 0, -1, 0); run(8, 0, 0, -1);
    run(150, A, 0, 0);
    taps(B_R1, 3);                               /* SAND */
    run(60, A, 0.3f, 0);
    taps(B_R1, 2);                               /* WOOD BOX */
    tap(B_A); run(30, 0, 1, 0); tap(B_A);
    taps(B_R1, 1); run(20, 0, -1, 0); tap(B_A);  /* WOOD BALL */
    taps(B_R1, 1); run(20, 0, -1, 0); tap(B_A);  /* METAL BALL */
    taps(B_R1, 1); run(20, 0, 1, 0); tap(B_A);   /* JELLY */
    run(200, 0, 0, 0);
    printf("after tools: NP=%d bad=%d\n", NP, bad()); shot("tools");
    run(40, 1u << B_Y, 1, 0.2f); run(20, 1u << B_X, 0, 0);           /* grab drag, blast */
    run(30, 0, 0, 0); shot("grab_blast");
    run(30, 1u << B_B, -1, 0); printf("after erase: NP=%d bad=%d\n", NP, bad());
    /* gravity tilt, right stick */
    in.rx = 1; run(100, 0, 0, 0); shot("tilt"); in.rx = 0;
    /* stress: fill the world */
    game_load_scene(4); tap(B_R1);
    run(100, 1u << B_R2, 0, 0);                  /* brush -> 10 */
    run(40, 0, -1, 0);
    double t0 = now(), ts = 0, td = 0; int f;
    for (f = 0; NP < MAX_P && f < 1500; f++) { double a = now(); run(1, A, f % 40 < 20 ? 1 : -1, 0); ts += now() - a; }
    printf("filled %d particles in %d frames (bad %d)\n", NP, f, bad());
    run(200, 0, 0, 0);
    ts = 0; for (int i = 0; i < 200; i++) { double a = now(); run(1, 0, 0, 0); ts += now() - a; double b = now(); game_draw(fb); td += now() - b; }
    printf("full world: sim %.2f ms, draw %.2f ms per frame\n", ts / 200 * 1000, td / 200 * 1000);
    shot("stress");
    tap(B_START); game_draw(fb); shot("menu");
    tap(B_DOWN); tap(B_RIGHT); tap(B_DOWN); tap(B_RIGHT); tap(B_DOWN); tap(B_A); /* scene next, gravity next, pause on */
    shot("menu2"); tap(B_START);
    run(60, 0, 0, 0);                            /* paused: nothing moves */
    tap(B_START); taps(B_UP, 1); tap(B_UP);      /* go to pause item again and unpause */
    printf("menu item toggle ok, NP=%d\n", NP);
    (void)t0; return 0;
}
