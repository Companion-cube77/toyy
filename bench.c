/* Host-only harness: runs scenes without SDL, reports timing and stats, dumps frames. */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>
#include "../src/game.h"
void par_for(JobFn fn, int n) { for (int i = 0; i < n; i++) fn(i); }
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static uint32_t fb[SCREEN_W * SCREEN_H];
static void dump(const char *name) {
    FILE *f = fopen(name, "wb"); fprintf(f, "P6 %d %d 255\n", SCREEN_W, SCREEN_H);
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) { fputc(fb[i] >> 16 & 255, f); fputc(fb[i] >> 8 & 255, f); fputc(fb[i] & 255, f); }
    fclose(f);
}
int main(int argc, char **argv) {
    if (argc > 2) sim_set_substeps(atoi(argv[2]));
    game_init(); game_set_mode(1);
    Input in = {0}; in.raw_button = -1; game_frame(&in, 60);
    in.held = 1 << B_A; game_frame(&in, 60); in.held = 0;
    for (int s = 0; s < 5; s++) {
        game_load_scene(s);
        double ts = 0, td = 0;
        for (int f = 0; f <= 900; f++) {
            double a = now(); if (f) game_frame(&in, 60); double b = now(); game_draw(fb); double c = now();
            ts += b - a; td += c - b;
            if (argc > 1 && (f == 45 || f == 240 || f == 900)) { char n[256]; snprintf(n, sizeof n, "%s/s%d_%d.ppm", argv[1], s, f); dump(n); }
            if (f % 300 == 0 || f == 60) {
                float vmax = 0, vs = 0; int bad = 0; float y[M_COUNT] = {0}; int c_[M_COUNT] = {0};
                for (int i = 0; i < NP; i++) {
                    float vx = P[i].x - P[i].ox, vy = P[i].y - P[i].oy, v = sqrtf(vx*vx+vy*vy) * 60 * sim_substeps;
                    if (!isfinite(P[i].x + P[i].y)) bad++;
                    if (v > vmax) vmax = v;
                    vs += v; y[P[i].mat] += P[i].y; c_[P[i].mat]++;
                }
                printf("scene %d f %3d n %d bad %d vavg %.2f vmax %.1f meanY", s, f, NP, bad, NP ? vs/NP : 0, vmax);
                for (int m = 0; m < M_COUNT; m++) if (c_[m]) printf(" m%d=%.1f", m, y[m]/c_[m]);
                puts("");
            }
        }
        printf("scene %d: sim %.2f ms, draw %.2f ms per frame\n", s, ts / 900 * 1000, td / 901 * 1000);
    }
}
