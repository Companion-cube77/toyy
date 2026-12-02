/* Host-only: runs powder scenarios headless, prints stats and dumps frames. */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "../src/powder.h"
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static int count(int type) { int n = 0; for (int y = 0; y < PH; y++) for (int x = 0; x < PW; x++) n += grid[y][x].type == type; return n; }
static void fillr(int type, int x0, int y0, int x1, int y1) { for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) pw_set(x, y, type); }
static void run(int n, int g) { for (int i = 0; i < n; i++) pw_step(g); }
#define S(name, expr) do { printf("%-28s %s\n", name, (expr) ? "ok" : "FAIL"); } while (0)
int main(void) {
    double t0;
    /* 1. sand falls and piles, water levels out */
    pw_clear(); fillr(E_WALL, 0, 170, PW, 180); fillr(E_SAND, 140, 100, 180, 140); run(400, G_DOWN);
    int top = PH; for (int y = 0; y < PH; y++) for (int x = 0; x < PW; x++) if (grid[y][x].type == E_SAND && y < top) top = y;
    S("sand piles on floor", count(E_SAND) == 1600 && top > 140);
    pw_clear(); fillr(E_WALL, 0, 170, PW, 180); fillr(E_WATR, 100, 100, 120, 169); run(600, G_DOWN);
    int ymin = PH, ymax = 0; for (int y = 0; y < PH; y++) for (int x = 0; x < PW; x++) if (grid[y][x].type == E_WATR) { if (y < ymin) ymin = y; if (y > ymax) ymax = y; }
    S("water spreads out flat", count(E_WATR) == 20 * 69 && ymax - ymin < 25);
    /* 2. oil floats on water, metal sinks */
    pw_clear(); fillr(E_WALL, 0, 170, PW, 180); fillr(E_WALL, 90, 100, 92, 170); fillr(E_WALL, 168, 100, 170, 170);
    fillr(E_OIL, 92, 120, 168, 140); fillr(E_WATR, 92, 140, 168, 169); run(5, G_DOWN);
    fillr(E_OIL, 92, 100, 168, 120); fillr(E_MERC, 120, 100, 124, 104); run(700, G_DOWN);
    double oy = 0, wy = 0, my = 0; int on = 0, wn = 0, mn = 0;
    for (int y = 0; y < PH; y++) for (int x = 0; x < PW; x++) { int t = grid[y][x].type; if (t == E_OIL) { oy += y; on++; } if (t == E_WATR) { wy += y; wn++; } if (t == E_MERC) { my += y; mn++; } }
    printf("   mean y: oil %.1f water %.1f mercury %.1f\n", oy / on, wy / wn, my / mn);
    S("oil above water above mercury", oy / on < wy / wn && wy / wn < my / mn);
    /* 3. lava + water -> steam, stone, then rain */
    pw_clear(); fillr(E_WALL, 0, 170, PW, 180); fillr(E_LAVA, 130, 140, 190, 169); fillr(E_WATR, 130, 100, 190, 139);
    run(300, G_DOWN);
    S("lava+water makes steam/stone", count(E_STNE) > 100 && (count(E_STEM) + count(E_WATR)) > 0);
    printf("   stone %d lava %d steam %d water %d\n", count(E_STNE), count(E_LAVA), count(E_STEM), count(E_WATR));
    /* 4. wood fire spreads, burns out */
    pw_clear(); fillr(E_WALL, 0, 170, PW, 180); fillr(E_WOOD, 100, 120, 200, 169); run(30, G_DOWN);
    for (int i = 0; i < 6; i++) pw_set(148 + i, 119, E_FIRE);
    int w0 = count(E_WOOD); run(900, G_DOWN);
    printf("   wood %d -> %d, fire %d\n", w0, count(E_WOOD), count(E_FIRE));
    S("wood burns away", count(E_WOOD) < w0 / 2);
    /* 5. water puts out a fire */
    pw_clear(); fillr(E_WALL, 0, 170, PW, 180); fillr(E_WALL, 98, 100, 100, 170); fillr(E_WALL, 200, 100, 202, 170); fillr(E_WOOD, 100, 150, 200, 169); fillr(E_WATR, 100, 120, 200, 150); /* wood under water */
    for (int i = 0; i < 20; i++) pw_set(110 + i, 119, E_FIRE);
    run(300, G_DOWN);
    S("submerged wood survives", count(E_WOOD) > 1400);
    /* 6. gunpowder chain + TNT explosion throws sand */
    pw_clear(); fillr(E_WALL, 0, 170, PW, 180); fillr(E_SAND, 100, 150, 220, 170); fillr(E_TNT, 155, 160, 165, 170); run(100, G_DOWN);
    int sand0 = count(E_SAND); pw_set(160, 159, E_FIRE);
    grid[159][160].life = 200; run(5, G_DOWN); for (int i = 0; i < 5; i++) pw_spark(160, 165, 3);
    run(150, G_DOWN);
    printf("   sand %d -> %d, tnt %d, plasma+fire %d\n", sand0, count(E_SAND), count(E_TNT), count(E_PLSM) + count(E_FIRE));
    S("tnt exploded", count(E_TNT) == 0);
    pw_clear(); fillr(E_WALL, 0, 170, PW, 180); fillr(E_GUNP, 100, 160, 200, 170); pw_set(100, 159, E_FIRE); grid[159][100].life = 200; pw_set(100, 160, E_FIRE); run(400, G_DOWN);
    S("gunpowder burns", count(E_GUNP) < 40);
    /* 7. plant grows in water */
    pw_clear(); fillr(E_WALL, 0, 170, PW, 180); fillr(E_WATR, 100, 150, 140, 169); pw_set(120, 169, E_PLNT); run(1500, G_DOWN);
    printf("   plant %d\n", count(E_PLNT)); S("plant grows into water", count(E_PLNT) > 40);
    /* 8. acid eats stone/wood but not glass */
    pw_clear(); fillr(E_WALL, 0, 170, PW, 180); fillr(E_WOOD, 100, 160, 140, 170); fillr(E_GLAS, 160, 160, 200, 170); fillr(E_ACID, 90, 120, 210, 160); run(600, G_DOWN);
    printf("   wood %d glass %d acid %d\n", count(E_WOOD), count(E_GLAS), count(E_ACID));
    S("acid eats wood, not glass", count(E_WOOD) < 400 && count(E_GLAS) == 400);
    /* 9. spark runs along metal and lights gas */
    pw_clear(); fillr(E_METL, 40, 100, 280, 102); fillr(E_GAS, 200, 90, 280, 100); pw_spark(40, 101, 1); run(250, G_NONE);
    S("spark ignites gas via wire", count(E_FIRE) + count(E_SMKE) > 0 || count(E_GAS) < 300);
    printf("   gas left %d, fire %d\n", count(E_GAS), count(E_FIRE));
    /* 10. clone, void */
    pw_clear(); fillr(E_WALL, 0, 170, PW, 180); pw_set(160, 20, E_CLNE); pw_set(160, 19, E_WATR); run(600, G_DOWN);
    S("clone makes water", count(E_WATR) > 100); printf("   water %d\n", count(E_WATR));
    pw_set(50, 168, E_VOID); run(600, G_DOWN);
    /* 11. ice cools water to ice; snow melts */
    pw_clear(); fillr(E_WALL, 0, 170, PW, 180); fillr(E_WALL, 98, 100, 100, 170); fillr(E_WALL, 140, 100, 142, 170); fillr(E_WATR, 100, 150, 140, 170); fillr(E_ICE, 100, 140, 140, 150); run(900, G_DOWN);
    printf("   ice %d water %d\n", count(E_ICE), count(E_WATR)); S("ice freezes water", count(E_ICE) > 400);
    /* 12. gravity directions: sand reaches the right wall */
    pw_clear(); fillr(E_SAND, 150, 80, 170, 100); run(500, G_RIGHT);
    int sx = 0, sn = 0; for (int y = 0; y < PH; y++) for (int x = 0; x < PW; x++) if (grid[y][x].type == E_SAND) { sx += x; sn++; }
    S("sideways gravity works", sn == 400 && sx / sn > 300);
    /* 13. steam -> condenses again (rain cycle) */
    pw_clear(); fillr(E_WALL, 0, 170, PW, 180); fillr(E_STEM, 100, 150, 140, 169); run(500, G_DOWN);
    printf("   steam %d water %d\n", count(E_STEM), count(E_WATR)); S("steam condenses", count(E_WATR) > 200);
    /* timing: heavy mixed scene */
    pw_clear(); fillr(E_WALL, 0, 175, PW, 180); fillr(E_SAND, 0, 100, 320, 130); fillr(E_WATR, 0, 130, 320, 175);
    run(50, G_DOWN); t0 = now(); run(300, G_DOWN); printf("full screen sand+water: %.2f ms/step (%d cells)\n", (now() - t0) / 300 * 1000, pw_count);
    pw_clear(); fillr(E_WALL, 0, 175, PW, 180); fillr(E_GAS, 0, 20, 320, 120); fillr(E_WOOD, 100, 140, 200, 175); run(30, G_NONE); t0 = now(); run(200, G_NONE); printf("gas cloud:              %.2f ms/step (%d cells)\n", (now() - t0) / 200 * 1000, pw_count);
    return 0;
}
