#include "game.h"
#include "gfx.h"

#define SC 5.0f                      /* screen pixels per world unit */
#define FW (SCREEN_W / 2)
#define FH (SCREEN_H / 2)
#define GRAVITY 90.0f

enum { T_WATER, T_OIL, T_SLIME, T_SAND, T_WALL, T_BOX, T_BALL, T_WEIGHT, T_JELLY, T_COUNT };
static const char *TOOL_NAME[T_COUNT] = { "WATER", "OIL", "SLIME", "SAND", "WALL", "WOOD BOX", "WOOD BALL", "METAL BALL", "JELLY" };
static const uint32_t TOOL_COL[T_COUNT] = { 0x2f8fff, 0xe0a030, 0x62d84a, 0xe6c878, 0x8d97ad, 0xb9804a, 0xd29a5c, 0xaab6c6, 0xf0609a };
#define NSCENE 5
static const char *SCENE_NAME[NSCENE] = { "DAM BREAK", "FLOAT OR SINK", "SAND TIMER", "PLAYGROUND", "EMPTY BOX" };
#define NGRAV 4
static const char *GRAV_NAME[NGRAV] = { "NORMAL", "LOW", "OFF", "REVERSED" };
static const float GRAV_SCALE[NGRAV] = { 1.0f, 0.3f, 0.0f, -1.0f };

static int tool, brush = 3, scene, grav_mode, paused, menu_open, menu_sel, help_open = 1, show_fps = 1;
static float curx = WORLD_W / 2, cury = WORLD_H / 3, prevx, prevy;
static uint32_t prev_held;
static int toast, hint_timer, last_raw = -1, repeat_timer;
static float fps_now, grx, gry = GRAVITY;

/* ---------- scenes ---------- */
static void fill(int mat, int x0, int y0, int x1, int y1) {
    for (float y = y0 + 0.5f; y < y1; y += 1.0f)
        for (float x = x0 + 0.5f; x < x1 && NP < MAX_P; x += 1.0f) {
            if (wall[(int)y][(int)x]) continue;
            Particle *p = &P[NP++];
            p->x = p->ox = x + (frand() - .5f) * .1f; p->y = p->oy = y + (frand() - .5f) * .1f;
            p->qx = p->qy = 0; p->mat = (uint8_t)mat; p->body = -1; p->shade = (uint8_t)(frand() * 255);
        }
}
static void line(float x0, float y0, float x1, float y1) { sim_wall(x0, y0, x1, y1, 1.2f, 1); }

void game_load_scene(int n) {
    scene = (n % NSCENE + NSCENE) % NSCENE;
    sim_clear();
    switch (scene) {
    case 0:
        fill(M_WATER, 1, 22, 38, 71);
        sim_wall(76, 71, 76, 62, 1.2f, 1);
        sim_add_box(58, 67, 7, 7, M_WOOD, 1);
        sim_add_box(58, 59, 7, 7, M_WOOD, 1);
        sim_add_box(58, 51, 7, 7, M_WOOD, 1);
        sim_add_ball(100, 66, 4.5f, M_WOOD, 1);
        break;
    case 1:
        line(20, 30, 20, 70); line(108, 30, 108, 70); line(20, 70, 108, 70);
        fill(M_WATER, 22, 48, 107, 69);
        fill(M_OIL, 22, 41, 107, 48);
        sim_add_box(38, 22, 10, 7, M_WOOD, 1);
        sim_add_ball(64, 16, 4.0f, M_METAL, 1);
        sim_add_ball(90, 24, 5.0f, M_JELLY, 0.07f);
        break;
    case 2:
        line(30, 2, 60, 32); line(98, 2, 68, 32);
        line(60, 32, 60, 36); line(68, 32, 68, 36);
        fill(M_SAND, 40, 3, 89, 22);
        line(64, 52, 44, 62); line(64, 52, 84, 62);
        fill(M_WATER, 1, 60, 30, 71);
        break;
    case 3:
        line(2, 20, 46, 32); line(126, 34, 76, 47); line(10, 50, 54, 62);
        fill(M_WATER, 4, 2, 30, 18);
        fill(M_SLIME, 104, 12, 122, 28);
        sim_add_ball(38, 18, 4.0f, M_WOOD, 1);
        sim_add_box(92, 30, 6, 6, M_WOOD, 1);
        sim_add_ball(22, 40, 4.5f, M_JELLY, 0.07f);
        break;
    default: break;
    }
    hint_timer = 240; toast = 0;
}

void game_init(void) { game_load_scene(0); pwui_init(); }

/* ---------- input ---------- */
static int mode = 0;     /* 0 = powder, 1 = physics sandbox */
void game_set_mode(int m) {
    mode = m; prev_held = 0xffffffffu;
    if (m == 0) pwui_enter(); else { menu_open = 0; hint_timer = 200; }
}
#define MENU_ITEMS 10
static int menu_action(int dir, int press) {
    switch (menu_sel) {
    case 0: if (press) menu_open = 0; break;
    case 1: if (dir || press) game_set_mode(0); break;
    case 2: if (dir) game_load_scene(scene + dir); if (press) { game_load_scene(scene); menu_open = 0; } break;
    case 3: if (dir || press) grav_mode = (grav_mode + (dir ? dir : 1) + NGRAV) % NGRAV; break;
    case 4: if (dir || press) paused = !paused; break;
    case 5: if (dir || press) sim_set_substeps(sim_substeps == 3 ? 2 : 3); break;
    case 6: if (dir || press) show_fps = !show_fps; break;
    case 7: if (press) { sim_clear(); menu_open = 0; } break;
    case 8: if (press) { help_open = 1; menu_open = 0; } break;
    case 9: if (press) return 0; break;
    }
    return 1;
}

int game_frame(const Input *in, float fps) {
    uint32_t held = in->held, hit = held & ~prev_held;
    prev_held = held; fps_now = fps; last_raw = in->raw_button;
#define HELD(b) (held & (1u << (b)))
#define HIT(b)  (hit & (1u << (b)))
    if (HIT(B_MENU) || (HELD(B_SELECT) && HELD(B_START))) return 0;
    if (mode == 0) return pwui_frame(in, fps);
    if (hint_timer > 0) hint_timer--;
    {   /* sustained slowness while the sim is running: drop to the cheaper setting once */
        static int slow, dropped;
        if (!paused && !menu_open && NP > 600 && fps > 0 && fps < 45) slow++; else if (slow > 0) slow--;
        if (slow > 120 && !dropped && sim_substeps == 3) {
            dropped = 1; sim_set_substeps(2); slow = 0; hint_timer = 180; toast = 1;
        }
    }

    if (help_open) { if (HIT(B_A) || HIT(B_START) || HIT(B_B)) help_open = 0; return 1; }
    if (menu_open) {
        if (HIT(B_START) || HIT(B_B)) menu_open = 0;
        if (HIT(B_UP)) menu_sel = (menu_sel + MENU_ITEMS - 1) % MENU_ITEMS;
        if (HIT(B_DOWN)) menu_sel = (menu_sel + 1) % MENU_ITEMS;
        int dir = HIT(B_LEFT) ? -1 : HIT(B_RIGHT) ? 1 : 0;
        if (dir || HIT(B_A)) return menu_action(dir, HIT(B_A) != 0);
        return 1;
    }
    if (HIT(B_START)) { menu_open = 1; menu_sel = 0; return 1; }
    if (HIT(B_SELECT)) game_load_scene(scene + 1);
    if (HIT(B_L1)) tool = (tool + T_COUNT - 1) % T_COUNT;
    if (HIT(B_R1)) tool = (tool + 1) % T_COUNT;
    if (HELD(B_L2) || HELD(B_R2)) {
        if (HIT(B_L2) || HIT(B_R2)) repeat_timer = 0;
        if (repeat_timer-- <= 0) {
            brush += HELD(B_R2) ? 1 : -1;
            brush = brush < 1 ? 1 : brush > 10 ? 10 : brush;
            repeat_timer = 8;
        }
    }

    /* cursor: left stick or d-pad */
    float mx = in->lx, my = in->ly;
    if (mx * mx + my * my < 0.04f) mx = my = 0;
    mx *= __builtin_fabsf(mx); my *= __builtin_fabsf(my);
    if (HELD(B_LEFT)) mx = -0.7f;
    if (HELD(B_RIGHT)) mx = 0.7f;
    if (HELD(B_UP)) my = -0.7f;
    if (HELD(B_DOWN)) my = 0.7f;
    prevx = curx; prevy = cury;
    curx += mx * 1.4f; cury += my * 1.4f;
    curx = curx < 0.5f ? 0.5f : curx > WORLD_W - 0.5f ? WORLD_W - 0.5f : curx;
    cury = cury < 0.5f ? 0.5f : cury > WORLD_H - 0.5f ? WORLD_H - 0.5f : cury;

    /* gravity: right stick tilts, release returns to the menu setting */
    float tx = 0, ty = GRAVITY * GRAV_SCALE[grav_mode];
    float rl = in->rx * in->rx + in->ry * in->ry;
    if (rl > 0.12f) { float k = GRAVITY / __builtin_sqrtf(rl); tx = in->rx * k; ty = in->ry * k; }
    grx = tx; gry = ty;

    float br = (float)brush + 0.5f;
    Force f = { 0, curx, cury, (curx - prevx) / sim_substeps, (cury - prevy) / sim_substeps, br + 3.0f };
    if (HELD(B_B)) sim_erase(curx, cury, br);
    else if (HELD(B_A)) {
        switch (tool) {
        case T_WATER: case T_OIL: case T_SLIME: case T_SAND:
            sim_pour(tool - T_WATER + M_WATER, curx, cury, br, 4 + brush * 3); break;
        case T_WALL: sim_wall(HIT(B_A) ? curx : prevx, HIT(B_A) ? cury : prevy, curx, cury, brush < 2 ? 1.0f : br * 0.6f, 1); break;
        case T_BOX: if (HIT(B_A)) sim_add_box(curx, cury, 3 + brush, 3 + brush, M_WOOD, 1); break;
        case T_BALL: if (HIT(B_A)) sim_add_ball(curx, cury, 1.5f + brush * 0.7f, M_WOOD, 1); break;
        case T_WEIGHT: if (HIT(B_A)) sim_add_ball(curx, cury, 1.5f + brush * 0.5f, M_METAL, 1); break;
        case T_JELLY: if (HIT(B_A)) sim_add_ball(curx, cury, 2.0f + brush * 0.7f, M_JELLY, 0.07f); break;
        }
    }
    if (HELD(B_Y)) f.mode = 1;
    else if (HELD(B_X)) f.mode = 2;
    if (!paused) sim_step(grx, gry, &f);
    return 1;
}

/* ---------- drawing ---------- */
static uint32_t bg[SCREEN_W * SCREEN_H];
static uint16_t fd[FW * FH];
static uint32_t fr[FW * FH], fg[FW * FH], fbl[FW * FH];
static uint32_t fcol[FW * FH];
static void build_background(void) {
    for (int y = 0; y < SCREEN_H; y++)
        for (int x = 0; x < SCREEN_W; x++) {
            int t = y * 256 / SCREEN_H;
            uint32_t c = g_mix(0xff101426, 0xff1c2238, t);
            if (x % 40 == 0 || y % 40 == 0) c = g_mix(c, 0xff8090c0, 14);
            int wx = x / 5, wy = y / 5;
            if (wall[wy][wx]) {
                c = ((x + y) / 4 & 1) ? 0xff56607a : 0xff4e576f;
                if (wy > 0 && !wall[wy - 1][wx] && y % 5 < 2) c = 0xffa3aec8;
                else if (wy < WORLD_H - 1 && !wall[wy + 1][wx] && y % 5 > 2) c = 0xff30364a;
            }
            bg[y * SCREEN_W + x] = c;
        }
    walls_dirty = 0;
}

/* liquid: splat into a half-resolution field, then threshold it */
#define KR 4
static void splat_liquids(void) {
    static uint8_t kern[4][4][KR * 2 + 2][KR * 2 + 2];
    static int ready;
    if (!ready) {
        for (int sy = 0; sy < 4; sy++) for (int sx = 0; sx < 4; sx++)
            for (int j = 0; j < KR * 2 + 2; j++) for (int i = 0; i < KR * 2 + 2; i++) {
                float dx = i - KR - sx * 0.25f, dy = j - KR - sy * 0.25f;
                float t = 1.0f - (dx * dx + dy * dy) / (KR * KR);
                kern[sy][sx][j][i] = t > 0 ? (uint8_t)(t * t * 64.0f) : 0;
            }
        ready = 1;
    }
    for (int i = 0; i < FW * FH; i++) { fd[i] = 0; fr[i] = fg[i] = fbl[i] = 0; }
    for (int n = 0; n < NP; n++) {
        Particle *p = &P[n];
        if (!IS_FLUID(p->mat)) continue;
        float vx = p->x - p->ox, vy = p->y - p->oy;
        int foam = (int)((vx * vx + vy * vy - 0.02f) * 1800.0f);
        foam = foam < 0 ? 0 : foam > 140 ? 140 : foam;
        uint32_t c = p->mat == M_WATER ? 0xff1e78e8 : p->mat == M_OIL ? 0xffd89420 : 0xff4cc038;
        if (p->mat == M_WATER) c = g_mix(c, 0xffd8f0ff, foam);
        int cr = c >> 16 & 255, cg = c >> 8 & 255, cb = c & 255;
        int qx = (int)(p->x * SC * 2.0f), qy = (int)(p->y * SC * 2.0f);   /* quarter field pixels */
        int ix = (qx >> 2) - KR, iy = (qy >> 2) - KR;
        for (int j = 0; j < KR * 2 + 2; j++) {
            int y = iy + j; if (y < 0 || y >= FH) continue;
            for (int i = 0; i < KR * 2 + 2; i++) {
                int x = ix + i; if (x < 0 || x >= FW) continue;
                int w = kern[qy & 3][qx & 3][j][i], k = y * FW + x;
                fd[k] += w; fr[k] += w * cr; fg[k] += w * cg; fbl[k] += w * cb;
            }
        }
    }
}

static void color_job(int band) {
    for (int k = band * FW * 10; k < (band + 1) * FW * 10; k++) {
        if (!fd[k]) { fcol[k] = 0; continue; }
        float inv = 1.0f / fd[k];
        fcol[k] = g_rgb((int)(fr[k] * inv), (int)(fg[k] * inv), (int)(fbl[k] * inv));
    }
}

#define THRESH 34
static void compose_job(int band) {
    for (int y = band * 20; y < (band + 1) * 20; y++) {
        uint32_t *row = g_out + y * SCREEN_W;
        const uint32_t *bgr = bg + y * SCREEN_W;
        int fy = y >> 1, fy2 = fy + (y & 1); if (fy2 >= FH) fy2 = FH - 1;
        for (int x = 0; x < SCREEN_W; x++) {
            int fx = x >> 1, fx2 = fx + (x & 1); if (fx2 >= FW) fx2 = FW - 1;
            int d = (fd[fy * FW + fx] + fd[fy * FW + fx2] + fd[fy2 * FW + fx] + fd[fy2 * FW + fx2]) >> 2;
            uint32_t c = bgr[x];
            if (d > THRESH - 8) {
                uint32_t l = fcol[fy * FW + fx];
                if (!l) l = fcol[fy2 * FW + fx2];
                if (l) {
                    if (d < THRESH + 16) l = g_mix(l, 0xffffffff, 90);          /* surface rim */
                    else if (d > 90) l = g_mix(l, 0xff081030, d > 170 ? 60 : (d - 90) * 3 / 4); /* depth */
                    int a = (d - (THRESH - 8)) * 32; if (a > 235) a = 235;
                    c = g_mix(c, l, a);
                }
            }
            row[x] = c;
        }
    }
}

static void draw_grains(void) {
    for (int n = 0; n < NP; n++) {                      /* body outlines first */
        Particle *p = &P[n];
        if (p->body < 0 || p->shade != 255) continue;
        uint32_t c = p->mat == M_WOOD ? 0xff4a2c14 : p->mat == M_METAL ? 0xff3a424e : 0xff8a1c50;
        g_disc((int)(p->x * SC), (int)(p->y * SC), 4, c);
    }
    for (int n = 0; n < NP; n++) {
        Particle *p = &P[n];
        int x = (int)(p->x * SC), y = (int)(p->y * SC);
        if (p->mat == M_SAND) {
            int s = (p->shade % 48) - 24;
            g_disc(x, y, 3, g_rgb(222 + s, 188 + s, 108 + s / 2));
        } else if (p->body >= 0 && p->shade != 255) {
            int stripe = ((int)(p->qy + 40) % 3) == 0;
            uint32_t c = p->mat == M_WOOD ? (stripe ? 0xffa86c38 : 0xffc88c50)
                       : p->mat == M_METAL ? (p->qx + p->qy < -1 ? 0xffd4deea : 0xff96a2b4)
                       : (p->qx + p->qy < -2 ? 0xffff9cc4 : 0xfff0589a);
            g_disc(x, y, 4, c);
        }
    }
    for (int n = 0; n < NP; n++) {                      /* thin rim highlight */
        Particle *p = &P[n];
        if (p->body < 0 || p->shade != 255) continue;
        uint32_t c = p->mat == M_WOOD ? 0xff80502a : p->mat == M_METAL ? 0xff6c7888 : 0xffc83878;
        g_disc((int)(p->x * SC), (int)(p->y * SC), 2, c);
    }
}

static void draw_cursor(void) {
    int cx = (int)(curx * SC), cy = (int)(cury * SC), r = (int)((brush + 0.5f) * SC);
    uint32_t c = 0xff000000u | TOOL_COL[tool];
    for (int j = -r - 1; j <= r + 1; j++)
        for (int i = -r - 1; i <= r + 1; i++) {
            int d = i * i + j * j, x = cx + i, y = cy + j;
            if (x < 0 || y < 0 || x >= SCREEN_W || y >= SCREEN_H) continue;
            if (d <= r * r + r && d >= r * r - r) g_out[y * SCREEN_W + x] = g_mix(c, 0xffffffff, 110);
        }
    g_rect(cx - 5, cy, 11, 1, 0xffffffff, 220); g_rect(cx, cy - 5, 1, 11, 0xffffffff, 220);
}

static void draw_hud(void) {
    char buf[64], *d;
    int w = g_text_w(TOOL_NAME[tool], 2);
    g_rect(6, 6, w + 78, 24, 0xff000000, 150);
    g_rect(11, 11, 14, 14, 0xff000000u | TOOL_COL[tool], 256);
    g_text(32, 11, TOOL_NAME[tool], 2, 0xffffffff);
    d = g_put_str(buf, " "); g_put_int(d, brush);
    g_text(32 + w, 11, buf, 2, 0xff9fb0d8);
    d = g_put_int(buf, NP); d = g_put_str(d, "/"); g_put_int(d, MAX_P);
    if (show_fps) { char *e = buf; while (*e) e++; e = g_put_str(e, "  "); e = g_put_int(e, (int)(fps_now + 0.5f)); g_put_str(e, " FPS"); }
    w = g_text_w(buf, 1);
    g_rect(SCREEN_W - w - 16, 6, w + 10, 15, 0xff000000, 150);
    g_text(SCREEN_W - w - 11, 10, buf, 1, NP >= MAX_P ? 0xffff8060 : 0xffc0cce8);
    if (paused) g_text(SCREEN_W / 2 - g_text_w("PAUSED", 2) / 2, 11, "PAUSED", 2, 0xffffd060);
    if (hint_timer == 0) toast = 0;
    if (hint_timer > 0 && !help_open && !menu_open) {
        const char *s = toast ? "QUALITY SET TO FAST" : SCENE_NAME[scene];
        g_text(SCREEN_W / 2 - g_text_w(s, 3) / 2, 52, s, 3, 0xffffffff);
        s = toast ? "CHANGE IT IN THE MENU" : "A USE   L1/R1 TOOL   START MENU";
        g_text(SCREEN_W / 2 - g_text_w(s, 2) / 2, 84, s, 2, 0xffc0cce8);
    }
    float gl = grx * grx + gry * gry;
    if (gl > 1 && (grx > 1 || grx < -1 || gry < 0)) {   /* gravity indicator */
        for (int k = 0; k < 20; k++)
            g_disc(SCREEN_W - 30 + (int)(grx / GRAVITY * k), 50 + (int)(gry / GRAVITY * k), k > 15 ? 3 : 1, 0xffffd060);
    }
}

static void draw_help(void) {
    static const char *rows[][2] = {
        { "STICK/DPAD", "MOVE CURSOR" }, { "A", "POUR / PLACE (HOLD)" }, { "B", "ERASE" },
        { "Y", "GRAB AND DRAG" }, { "X", "BLAST" }, { "L1 / R1", "CHANGE TOOL" },
        { "L2 / R2", "BRUSH SIZE" }, { "RIGHT STICK", "TILT GRAVITY" },
        { "SELECT", "NEXT SCENE" }, { "START", "MENU" }, { "MENU", "QUIT" } };
    g_rect(60, 22, 520, 316, 0xff05070f, 225);
    g_text(SCREEN_W / 2 - g_text_w("SPLASHBOX", 4) / 2, 36, "SPLASHBOX", 4, 0xff5ab0ff);
    for (int i = 0; i < 11; i++) {
        g_text(100, 80 + i * 20, rows[i][0], 2, 0xffffd060);
        g_text(270, 80 + i * 20, rows[i][1], 2, 0xffffffff);
    }
    g_text(SCREEN_W / 2 - g_text_w("PRESS A TO PLAY", 2) / 2, 308, "PRESS A TO PLAY", 2, 0xff80ff90);
}

static void draw_menu(void) {
    char buf[48];
    g_rect(130, 30, 380, 300, 0xff05070f, 225);
    g_text(SCREEN_W / 2 - g_text_w("MENU", 3) / 2, 40, "MENU", 3, 0xff5ab0ff);
    for (int i = 0; i < MENU_ITEMS; i++) {
        char *d = buf;
        switch (i) {
        case 0: g_put_str(d, "RESUME"); break;
        case 1: g_put_str(d, "MODE  < SPLASH PHYSICS >"); break;
        case 2: d = g_put_str(d, "SCENE  < "); d = g_put_str(d, SCENE_NAME[scene]); g_put_str(d, " >"); break;
        case 3: d = g_put_str(d, "GRAVITY  < "); d = g_put_str(d, GRAV_NAME[grav_mode]); g_put_str(d, " >"); break;
        case 4: g_put_str(d, paused ? "PAUSE PHYSICS: ON" : "PAUSE PHYSICS: OFF"); break;
        case 5: g_put_str(d, sim_substeps == 3 ? "QUALITY  < HIGH >" : "QUALITY  < FAST >"); break;
        case 6: g_put_str(d, show_fps ? "SHOW FPS: ON" : "SHOW FPS: OFF"); break;
        case 7: g_put_str(d, "CLEAR EVERYTHING"); break;
        case 8: g_put_str(d, "CONTROLS"); break;
        case 9: g_put_str(d, "QUIT"); break;
        }
        if (i == menu_sel) g_rect(142, 68 + i * 23, 356, 20, 0xff3060c0, 200);
        g_text(154, 72 + i * 23, buf, 2, 0xffffffff);
    }
    if (last_raw >= 0) {
        char *d = g_put_str(buf, "LAST BUTTON NUMBER: "); g_put_int(d, last_raw);
        g_text(154, 311, buf, 1, 0xff8090b0);
    }
}

void game_draw(uint32_t *fb) {
    g_out = fb;
    if (mode == 0) { pwui_draw(fb); return; }
    if (walls_dirty) build_background();
    splat_liquids();
    par_for(color_job, FH / 10);
    par_for(compose_job, SCREEN_H / 20);
    draw_grains();
    draw_cursor();
    draw_hud();
    if (help_open) draw_help();
    else if (menu_open) draw_menu();
}
