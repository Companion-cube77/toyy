/* Powder mode: input, element picker, menu, scenes and rendering. */
#include "game.h"
#include "gfx.h"
#include "powder.h"

#define TOOL_HEAT E_COUNT
#define TOOL_COOL (E_COUNT + 1)
#define NSLOT 32
static const int ORDER[NSLOT] = {
    E_WALL, E_SAND, E_SALT, E_GUNP, E_SNOW, E_STNE, E_WOOD, E_COAL,
    E_WATR, E_BRIN, E_OIL, E_ACID, E_LAVA, E_MERC, E_NITR, E_ICE,
    E_GAS, E_STEM, E_SMKE, E_FIRE, E_PLSM, E_PLNT, E_GLAS, E_METL,
    E_TNT, E_SPRK, E_CLNE, E_VOID, TOOL_HEAT, TOOL_COOL, -1, -1 };
static const char *DESC[E_COUNT + 2] = {
    [E_WALL] = "INDESTRUCTIBLE WALL", [E_SAND] = "POWDER  MELTS INTO GLASS", [E_SALT] = "DISSOLVES IN WATER",
    [E_GUNP] = "EXPLODES WHEN LIT", [E_SNOW] = "COLD  MELTS INTO WATER", [E_STNE] = "COOLED LAVA  MELTS WHEN HOT",
    [E_WATR] = "BOILS AND FREEZES", [E_BRIN] = "SALT WATER  CONDUCTS SPARKS", [E_OIL] = "FLOATS ON WATER  BURNS",
    [E_ACID] = "DISSOLVES MOST THINGS", [E_LAVA] = "VERY HOT  IGNITES THINGS", [E_MERC] = "HEAVY LIQUID METAL",
    [E_NITR] = "EXPLODES WHEN HOT", [E_GAS] = "FLAMMABLE GAS", [E_STEM] = "CONDENSES BACK TO WATER",
    [E_SMKE] = "FADES AWAY", [E_FIRE] = "BURNS AND SPREADS", [E_PLSM] = "EXTREMELY HOT",
    [E_WOOD] = "BURNS", [E_COAL] = "BURNS FOR A LONG TIME", [E_ICE] = "VERY COLD  FREEZES WATER",
    [E_GLAS] = "SHATTERS UNDER PRESSURE", [E_METL] = "CONDUCTS HEAT AND SPARKS", [E_PLNT] = "GROWS IN WATER  BURNS",
    [E_TNT] = "BIG EXPLOSION", [E_SPRK] = "ELECTRIC SPARK  USE ON METL", [E_CLNE] = "COPIES THE ELEMENT TOUCHING IT",
    [E_VOID] = "DELETES ANYTHING THAT TOUCHES IT", [TOOL_HEAT] = "HEATS THINGS UP", [TOOL_COOL] = "COOLS THINGS DOWN" };
static const char *GRAV_NAME[5] = { "NORMAL", "REVERSED", "LEFT", "RIGHT", "OFF" };
static const char *VIEW_NAME[3] = { "NORMAL", "HEAT", "PRESSURE" };
#define NSCENE 5
static const char *SCENE_NAME[NSCENE] = { "EMPTY", "LAVA AND WATER", "POWDER KEG", "GARDEN", "CIRCUIT" };
static const char *SCENE_TIP[NSCENE] = { "PICK AN ELEMENT WITH SELECT", "ERASE THE MIDDLE WALL WITH B",
    "LIGHT THE FUSE WITH FIRE", "PLANTS GROW INTO WATER", "USE SPRK ON THE WIRE" };

static int sel = E_SAND, brush = 4, view, grav_menu, paused, menu_open, menu_sel, picker_open, picker_idx, help_open = 1;
static int scene, hint_timer, repeat_timer, last_raw = -1, show_fps = 1;
static float curx = PW / 2, cury = PH / 3, prevx = PW / 2, prevy = PH / 3, fps_now = 60;
static uint32_t prev_held = 0xffffffffu;
static int gdir = G_DOWN;

static const char *name_of(int id) { return id < E_COUNT ? ELEM[id].name : id == TOOL_HEAT ? "HEAT" : "COOL"; }
static uint32_t color_of(int id) { return id < E_COUNT ? ELEM[id].col : id == TOOL_HEAT ? 0xe05030 : 0x30a0e0; }

/* ---------- scenes ---------- */
static void rectf(int type, int x0, int y0, int x1, int y1) {
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) pw_set(x, y, type);
}
static void load_scene(int n) {
    scene = (n % NSCENE + NSCENE) % NSCENE;
    pw_clear();
    switch (scene) {
    case 1:
        rectf(E_WALL, 0, 172, PW, 180); rectf(E_WALL, 20, 120, 24, 172); rectf(E_WALL, 296, 120, 300, 172);
        rectf(E_WALL, 158, 100, 162, 172);
        rectf(E_LAVA, 24, 130, 158, 172); rectf(E_WATR, 162, 120, 296, 172);
        break;
    case 2:
        rectf(E_WALL, 0, 172, PW, 180);
        rectf(E_SAND, 120, 150, 240, 172); rectf(E_TNT, 160, 156, 200, 172);
        rectf(E_GUNP, 20, 170, 160, 172); rectf(E_GUNP, 40, 160, 44, 170);
        rectf(E_WOOD, 250, 150, 300, 172); rectf(E_OIL, 250, 130, 300, 150);
        break;
    case 3:
        rectf(E_WALL, 0, 172, PW, 180); rectf(E_WALL, 70, 110, 74, 172); rectf(E_WALL, 246, 110, 250, 172);
        rectf(E_WATR, 74, 120, 246, 172); rectf(E_SAND, 74, 160, 246, 172);
        for (int x = 80; x < 240; x += 12) pw_set(x, 159, E_PLNT);
        rectf(E_WOOD, 20, 140, 26, 172); rectf(E_COAL, 280, 150, 300, 172);
        break;
    case 4:
        rectf(E_WALL, 0, 172, PW, 180);
        rectf(E_METL, 20, 100, 270, 102); rectf(E_METL, 268, 100, 270, 150);
        rectf(E_GAS, 200, 60, 268, 99); rectf(E_WALL, 198, 56, 200, 100); rectf(E_WALL, 198, 56, 270, 58);
        rectf(E_GUNP, 250, 150, 290, 172); rectf(E_TNT, 262, 160, 276, 172);
        rectf(E_BRIN, 40, 150, 120, 172); rectf(E_WALL, 38, 140, 40, 172); rectf(E_WALL, 120, 140, 122, 172);
        break;
    default: break;
    }
    hint_timer = 200;
}

void pwui_init(void) { load_scene(1); }
void pwui_enter(void) { prev_held = 0xffffffffu; }

/* ---------- input ---------- */
#define MENU_ITEMS 9
static int menu_action(int dir, int press) {
    switch (menu_sel) {
    case 0: if (press) menu_open = 0; break;
    case 1: if (dir || press) game_set_mode(1); break;
    case 2: if (dir) load_scene(scene + dir); if (press) { load_scene(scene); menu_open = 0; } break;
    case 3: if (dir || press) grav_menu = (grav_menu + (dir ? dir : 1) + 5) % 5; break;
    case 4: if (dir || press) view = (view + (dir ? dir : 1) + 3) % 3; break;
    case 5: if (dir || press) paused = !paused; break;
    case 6: if (press) { pw_clear(); menu_open = 0; } break;
    case 7: if (press) { help_open = 1; menu_open = 0; } break;
    case 8: if (press) return 0; break;
    }
    return 1;
}
static void next_sel(int dir) {
    int i = 0;
    for (int k = 0; k < NSLOT; k++) if (ORDER[k] == sel) i = k;
    do { i = (i + dir + NSLOT) % NSLOT; } while (ORDER[i] < 0);
    sel = ORDER[i];
}

int pwui_frame(const Input *in, float fps) {
    uint32_t held = in->held, hit = held & ~prev_held;
    prev_held = held; fps_now = fps; last_raw = in->raw_button;
#define HELD(b) (held & (1u << (b)))
#define HIT(b)  (hit & (1u << (b)))
    if (hint_timer > 0) hint_timer--;
    if (help_open) { if (HIT(B_A) || HIT(B_START) || HIT(B_B)) help_open = 0; return 1; }
    if (picker_open) {
        if (HIT(B_B) || HIT(B_SELECT) || HIT(B_START)) picker_open = 0;
        if (HIT(B_LEFT) && picker_idx % 8 > 0) picker_idx--;
        if (HIT(B_RIGHT) && picker_idx % 8 < 7) picker_idx++;
        if (HIT(B_UP) && picker_idx >= 8) picker_idx -= 8;
        if (HIT(B_DOWN) && picker_idx < NSLOT - 8) picker_idx += 8;
        if (HIT(B_L1)) picker_idx = (picker_idx + NSLOT - 1) % NSLOT;
        if (HIT(B_R1)) picker_idx = (picker_idx + 1) % NSLOT;
        if (HIT(B_A) && ORDER[picker_idx] >= 0) { sel = ORDER[picker_idx]; picker_open = 0; }
        return 1;
    }
    if (menu_open) {
        if (HIT(B_START) || HIT(B_B)) menu_open = 0;
        if (HIT(B_UP)) menu_sel = (menu_sel + MENU_ITEMS - 1) % MENU_ITEMS;
        if (HIT(B_DOWN)) menu_sel = (menu_sel + 1) % MENU_ITEMS;
        int dir = HIT(B_LEFT) ? -1 : HIT(B_RIGHT) ? 1 : 0;
        if (dir || HIT(B_A)) return menu_action(dir, HIT(B_A) != 0);
        return 1;
    }
    if (HIT(B_START)) { menu_open = 1; menu_sel = 0; return 1; }
    if (HIT(B_SELECT)) { picker_open = 1; picker_idx = 0; for (int k = 0; k < NSLOT; k++) if (ORDER[k] == sel) picker_idx = k; return 1; }
    if (HIT(B_Y)) view = (view + 1) % 3;
    if (HIT(B_L1)) next_sel(-1);
    if (HIT(B_R1)) next_sel(1);
    if (HELD(B_L2) || HELD(B_R2)) {
        if (HIT(B_L2) || HIT(B_R2)) repeat_timer = 0;
        if (repeat_timer-- <= 0) {
            brush += HELD(B_R2) ? 1 : -1;
            brush = brush < 1 ? 1 : brush > 14 ? 14 : brush;
            repeat_timer = 7;
        }
    }
    float mx = in->lx, my = in->ly;
    if (mx * mx + my * my < 0.04f) mx = my = 0;
    mx *= __builtin_fabsf(mx); my *= __builtin_fabsf(my);
    if (HELD(B_LEFT)) mx = -0.6f;
    if (HELD(B_RIGHT)) mx = 0.6f;
    if (HELD(B_UP)) my = -0.6f;
    if (HELD(B_DOWN)) my = 0.6f;
    prevx = curx; prevy = cury;
    curx += mx * 3.2f; cury += my * 3.2f;
    curx = curx < 0 ? 0 : curx > PW - 1 ? PW - 1 : curx;
    cury = cury < 0 ? 0 : cury > PH - 1 ? PH - 1 : cury;

    gdir = grav_menu;
    if (in->rx * in->rx + in->ry * in->ry > 0.3f)
        gdir = __builtin_fabsf(in->rx) > __builtin_fabsf(in->ry) ? (in->rx > 0 ? G_RIGHT : G_LEFT) : (in->ry > 0 ? G_DOWN : G_UP);

    int cx = (int)curx, cy = (int)cury, px = (int)prevx, py = (int)prevy;
    if (HELD(B_B)) {
        int n = (cx > px ? cx - px : px - cx) > (cy > py ? cy - py : py - cy) ? (cx > px ? cx - px : px - cx) : (cy > py ? cy - py : py - cy);
        if (n == 0) n = 1;
        for (int i = 0; i <= n; i++) pw_erase(px + (cx - px) * i / n, py + (cy - py) * i / n, brush);
    } else if (HELD(B_A)) {
        if (sel == TOOL_HEAT) pw_heat(cx, cy, brush, 30);
        else if (sel == TOOL_COOL) pw_heat(cx, cy, brush, -30);
        else if (sel == E_SPRK) pw_spark(cx, cy, brush);
        else {
            int kind = ELEM[sel].kind;
            if (kind == K_SOLID) { if (HIT(B_A)) pw_brush(sel, cx, cy, brush, 100); else pw_line(sel, px, py, cx, cy, brush); }
            else pw_brush(sel, cx, cy, brush, kind == K_POWDER ? 55 : kind == K_LIQUID ? 60 : kind == K_GAS ? 14 : 35);
        }
    }
    if (HELD(B_X)) pw_pressure(cx, cy, brush + 2, 1.6f);
    if (!paused) pw_step(gdir);
    return 1;
}

/* ---------- rendering ---------- */
#define BG 0xff0a0c16u
static inline uint32_t lerp(uint32_t a, uint32_t b, int t) { return g_mix(a, b, t < 0 ? 0 : t > 256 ? 256 : t); }

static uint32_t heat_col(int T) {
    if (T <= 22) return lerp(0xff3c6cff, 0xff1c1c30, (T + 80) * 256 / 102);
    if (T < 400) return lerp(0xff1c1c30, 0xffd02020, (T - 22) * 256 / 378);
    if (T < 1000) return lerp(0xffd02020, 0xffffdc30, (T - 400) * 256 / 600);
    return lerp(0xffffdc30, 0xffffffff, (T - 1000) * 256 / 600);
}

static inline uint32_t cell_color(int x, int y) {
    const Cell *c = &grid[y][x];
    int t = c->type;
    uint32_t h = (uint32_t)(x * 73856093) ^ (uint32_t)(y * 19349663);
    int v = (int)((h >> 13) & 15) - 8;
    uint32_t base = 0xff000000u | ELEM[t].col;
    uint32_t col;
    switch (t) {
    case E_FIRE: col = c->life > 24 ? 0xffffe080 : c->life > 12 ? 0xffff9a20 : 0xffc83410; col = lerp(col, 0xffffffff, (v + 8) * 3); break;
    case E_PLSM: col = lerp(0xffa060ff, 0xffffffff, c->life * 8 + (v + 8) * 4); break;
    case E_SPRK: col = (c->life & 1) ? 0xffffffc0 : 0xffffe040; break;
    case E_STEM: col = lerp(BG, base, 120 + v * 3); break;
    case E_GAS:  col = lerp(BG, base, 110 + v * 4); break;
    case E_SMKE: col = lerp(BG, base, 40 + c->life * 2); break;
    case E_LAVA: col = lerp(0xffff7a18, 0xffb02000, (v + 8) * 10 + (1300 - c->temp) / 4); break;
    default:
        col = g_rgb((int)(base >> 16 & 255) + v * 2, (int)(base >> 8 & 255) + v * 2, (int)(base & 255) + v * 2);
        if (c->tmp && ELEM[t].flam) col = lerp(col, (h & 4) ? 0xffff8020 : 0xffe03010, 150);
        else if (c->temp > 450 && t != E_WALL) col = lerp(col, 0xffffa040, (c->temp - 450) * 220 / 650);
        else if (t == E_ICE || t == E_SNOW) col = lerp(col, 0xffffffff, (v + 8) * 5);
        if (t == E_CLNE && c->tmp) col = lerp(col, 0xff000000u | ELEM[c->tmp].col, 120);
        break;
    }
    return col;
}

static void draw_cells(void) {
    for (int y = 0; y < PH; y++) {
        uint32_t *r0 = g_out + (y * 2) * SCREEN_W, *r1 = r0 + SCREEN_W;
        for (int x = 0; x < PW; x++) {
            const Cell *c = &grid[y][x];
            uint32_t col;
            if (view == 0) col = c->type ? cell_color(x, y) : BG;
            else if (view == 1) col = c->type ? (c->type == E_WALL ? 0xff303848 : heat_col(c->temp)) : BG;
            else {
                float p = pres[y][x];
                col = c->type ? lerp(cell_color(x, y), BG, 150) : BG;
                if (p > 0.05f || p < -0.05f) {
                    int a = (int)((p < 0 ? -p : p) * 40.0f); if (a > 240) a = 240;
                    col = lerp(col, p > 0 ? 0xffff3020 : 0xff2060ff, a);
                }
            }
            r0[x * 2] = r0[x * 2 + 1] = r1[x * 2] = r1[x * 2 + 1] = col;
        }
    }
}

static void draw_cursor(void) {
    int cx = (int)curx * 2 + 1, cy = (int)cury * 2 + 1, r = brush * 2 + 1;
    for (int j = -r - 1; j <= r + 1; j++)
        for (int i = -r - 1; i <= r + 1; i++) {
            int d = i * i + j * j, x = cx + i, y = cy + j;
            if (x < 0 || y < 0 || x >= SCREEN_W || y >= SCREEN_H) continue;
            if (d <= r * r + r && d >= r * r - r) g_out[y * SCREEN_W + x] = 0xffffffffu;
        }
    g_rect(cx - 4, cy, 9, 1, 0xffffffff, 200); g_rect(cx, cy - 4, 1, 9, 0xffffffff, 200);
}

static char *put_tenths(char *d, float v) {
    int n = (int)(v * 10.0f + (v < 0 ? -0.5f : 0.5f));
    if (n < 0) { *d++ = '-'; n = -n; }
    d = g_put_int(d, n / 10); *d++ = '.'; *d++ = (char)('0' + n % 10); *d = 0; return d;
}

static void draw_hud(void) {
    char buf[64], *d;
    int w = g_text_w(name_of(sel), 2);
    g_rect(6, 6, w + 58, 24, 0xff000000, 160);
    g_rect(11, 11, 14, 14, 0xff000000u | color_of(sel), 256);
    g_text(32, 11, name_of(sel), 2, 0xffffffff);
    d = g_put_str(buf, " "); g_put_int(d, brush);
    g_text(32 + w, 11, buf, 2, 0xff9fb0d8);
    d = g_put_int(buf, pw_count); d = g_put_str(d, " CELLS");
    if (show_fps) { d = g_put_str(d, "  "); d = g_put_int(d, (int)(fps_now + 0.5f)); g_put_str(d, " FPS"); }
    w = g_text_w(buf, 1);
    g_rect(SCREEN_W - w - 16, 6, w + 10, 15, 0xff000000, 160);
    g_text(SCREEN_W - w - 11, 10, buf, 1, 0xffc0cce8);
    /* cell under the cursor */
    int cx = (int)curx, cy = (int)cury;
    const Cell *c = &grid[cy][cx];
    d = g_put_str(buf, c->type ? ELEM[c->type].name : "AIR");
    if (c->type) { d = g_put_str(d, "  "); d = g_put_int(d, c->temp); d = g_put_str(d, "C"); }
    d = g_put_str(d, "  P "); put_tenths(d, pres[cy][cx]);
    w = g_text_w(buf, 1);
    g_rect(6, SCREEN_H - 20, w + 10, 15, 0xff000000, 160);
    g_text(11, SCREEN_H - 16, buf, 1, 0xffc0cce8);
    /* status line */
    d = buf; *d = 0;
    if (view) { d = g_put_str(d, VIEW_NAME[view]); d = g_put_str(d, " VIEW  "); }
    if (gdir != G_DOWN) { d = g_put_str(d, "GRAVITY "); d = g_put_str(d, GRAV_NAME[gdir]); d = g_put_str(d, "  "); }
    if (paused) g_put_str(d, "PAUSED");
    if (buf[0]) g_text(SCREEN_W / 2 - g_text_w(buf, 2) / 2, 11, buf, 2, 0xffffd060);
    if (hint_timer > 0 && !help_open && !menu_open && !picker_open) {
        g_text(SCREEN_W / 2 - g_text_w(SCENE_NAME[scene], 3) / 2, 52, SCENE_NAME[scene], 3, 0xffffffff);
        g_text(SCREEN_W / 2 - g_text_w(SCENE_TIP[scene], 2) / 2, 84, SCENE_TIP[scene], 2, 0xffc0cce8);
    }
}

static void draw_help(void) {
    static const char *rows[][2] = {
        { "STICK/DPAD", "MOVE CURSOR" }, { "A", "PAINT (HOLD)" }, { "B", "ERASE" }, { "X", "BLAST (PRESSURE)" },
        { "Y", "NORMAL/HEAT/PRESSURE VIEW" }, { "L1 / R1", "PREVIOUS / NEXT ELEMENT" }, { "SELECT", "ELEMENT PICKER" },
        { "L2 / R2", "BRUSH SIZE" }, { "RIGHT STICK", "GRAVITY DIRECTION" }, { "START", "MENU" }, { "MENU", "QUIT" } };
    g_rect(40, 16, 560, 328, 0xff05070f, 230);
    g_text(SCREEN_W / 2 - g_text_w("POWDER MODE", 4) / 2, 28, "POWDER MODE", 4, 0xffff9a30);
    for (int i = 0; i < 11; i++) {
        g_text(70, 72 + i * 19, rows[i][0], 2, 0xffffd060);
        g_text(230, 72 + i * 19, rows[i][1], 2, 0xffffffff);
    }
    g_text(SCREEN_W / 2 - g_text_w("TRY LAVA ON WATER   FIRE ON WOOD   SPRK ON METL", 1) / 2, 288, "TRY LAVA ON WATER   FIRE ON WOOD   SPRK ON METL", 1, 0xff9fb0d8);
    g_text(SCREEN_W / 2 - g_text_w("PRESS A TO PLAY", 2) / 2, 312, "PRESS A TO PLAY", 2, 0xff80ff90);
}

static void draw_picker(void) {
    g_rect(16, 14, 608, 332, 0xff05070f, 235);
    g_text(SCREEN_W / 2 - g_text_w("ELEMENTS", 3) / 2, 22, "ELEMENTS", 3, 0xffff9a30);
    for (int k = 0; k < NSLOT; k++) {
        int id = ORDER[k], tx = 24 + (k % 8) * 74, ty = 56 + (k / 8) * 58;
        if (id < 0) continue;
        if (k == picker_idx) g_rect(tx - 3, ty - 3, 72, 54, 0xff3060c0, 230);
        g_rect(tx + 4, ty, 56, 24, 0xff000000u | color_of(id), 256);
        g_text(tx + 32 - g_text_w(name_of(id), 2) / 2, ty + 29, name_of(id), 2, id == sel ? 0xffffd060 : 0xffffffff);
    }
    int id = ORDER[picker_idx];
    if (id >= 0 && DESC[id]) g_text(SCREEN_W / 2 - g_text_w(DESC[id], 2) / 2, 300, DESC[id], 2, 0xffc0cce8);
    g_text(SCREEN_W / 2 - g_text_w("A SELECT   B CLOSE", 1) / 2, 328, "A SELECT   B CLOSE", 1, 0xff8090b0);
}

static void draw_menu(void) {
    char buf[48];
    g_rect(130, 30, 380, 300, 0xff05070f, 230);
    g_text(SCREEN_W / 2 - g_text_w("MENU", 3) / 2, 40, "MENU", 3, 0xffff9a30);
    for (int i = 0; i < MENU_ITEMS; i++) {
        char *d = buf;
        switch (i) {
        case 0: g_put_str(d, "RESUME"); break;
        case 1: g_put_str(d, "MODE  < POWDER >"); break;
        case 2: d = g_put_str(d, "SCENE  < "); d = g_put_str(d, SCENE_NAME[scene]); g_put_str(d, " >"); break;
        case 3: d = g_put_str(d, "GRAVITY  < "); d = g_put_str(d, GRAV_NAME[grav_menu]); g_put_str(d, " >"); break;
        case 4: d = g_put_str(d, "VIEW  < "); d = g_put_str(d, VIEW_NAME[view]); g_put_str(d, " >"); break;
        case 5: g_put_str(d, paused ? "PAUSE: ON" : "PAUSE: OFF"); break;
        case 6: g_put_str(d, "CLEAR EVERYTHING"); break;
        case 7: g_put_str(d, "CONTROLS"); break;
        case 8: g_put_str(d, "QUIT"); break;
        }
        if (i == menu_sel) g_rect(142, 74 + i * 26, 356, 22, 0xff3060c0, 200);
        g_text(154, 79 + i * 26, buf, 2, 0xffffffff);
    }
    if (last_raw >= 0) {
        char *d = g_put_str(buf, "LAST BUTTON NUMBER: "); g_put_int(d, last_raw);
        g_text(154, 312, buf, 1, 0xff8090b0);
    }
}

void pwui_draw(uint32_t *fb) {
    g_out = fb;
    draw_cells();
    draw_cursor();
    draw_hud();
    if (help_open) draw_help();
    else if (picker_open) draw_picker();
    else if (menu_open) draw_menu();
}
