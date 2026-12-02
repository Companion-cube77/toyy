#include "powder.h"
#include <string.h>

Cell grid[PH][PW];
float pres[PH][PW];
int pw_count;
static int pres_hot;                    /* frames of pressure simulation left */
static int parity = 1;
static uint32_t rs = 2463534242u;
static inline uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static inline int rn(int n) { return (int)((rnd() >> 8) % (uint32_t)n); }

#define AMBIENT 22
#define BURN_TEMP 500

/*            name    colour    kind      dens act flam cond disp temp0  ign  life0 */
const Elem ELEM[E_COUNT] = {
    [E_NONE] = { "NONE", 0x000000, K_NONE,   0,   0,  0,  0,  0,   0,    0,   0 },
    [E_WALL] = { "WALL", 0x8890a8, K_SOLID,  200, 0,  0,  0,  0,   22,   0,   0 },
    [E_SAND] = { "SAND", 0xe0b868, K_POWDER, 90,  100,0,  20, 0,   22,   0,   0 },
    [E_SALT] = { "SALT", 0xeceef2, K_POWDER, 85,  100,0,  15, 0,   22,   0,   0 },
    [E_GUNP] = { "GUNP", 0x55505c, K_POWDER, 80,  100,0,  5,  0,   22,   280, 0 },
    [E_SNOW] = { "SNOW", 0xeef6ff, K_POWDER, 30,  55, 0,  10, 0,   -30,  0,   0 },
    [E_STNE] = { "STNE", 0x888890, K_POWDER, 100, 100,0,  25, 0,   22,   0,   0 },
    [E_WATR] = { "WATR", 0x2858ee, K_LIQUID, 40,  100,0,  40, 4,   22,   0,   0 },
    [E_BRIN] = { "BRIN", 0x4a78ff, K_LIQUID, 45,  100,0,  40, 4,   22,   0,   0 },
    [E_OIL]  = { "OIL",  0x6b4a2a, K_LIQUID, 25,  100,25, 15, 3,   22,   260, 0 },
    [E_ACID] = { "ACID", 0xe050e0, K_LIQUID, 50,  100,0,  30, 3,   22,   0,   0 },
    [E_LAVA] = { "LAVA", 0xe04a10, K_LIQUID, 70,  14, 0,  40, 2,   1300, 0,   0 },
    [E_MERC] = { "MERC", 0xaeb4bc, K_LIQUID, 130, 100,0,  90, 3,   22,   0,   0 },
    [E_NITR] = { "NITR", 0x20b030, K_LIQUID, 42,  100,0,  10, 3,   22,   140, 0 },
    [E_GAS]  = { "GAS",  0xc4e46c, K_GAS,    2,   100,40, 3,  25,  22,   250, 0 },
    [E_STEM] = { "STEM", 0xb4c8e8, K_GAS,    1,   100,0,  5,  60,  130,  0,   0 },
    [E_SMKE] = { "SMKE", 0x484850, K_GAS,    1,   100,0,  3,  55,  60,   0,   110 },
    [E_FIRE] = { "FIRE", 0xff9020, K_ENERGY, 0,   100,0,  30, 42,  700,  0,   40 },
    [E_PLSM] = { "PLSM", 0xb878ff, K_ENERGY, 0,   100,0,  30, 50,  1500, 0,   28 },
    [E_WOOD] = { "WOOD", 0xa87c48, K_SOLID,  50,  0,  16,  8,  0,   22,   380, 0 },
    [E_COAL] = { "COAL", 0x2c2c32, K_SOLID,  60,  0,  4,  20, 0,   22,   520, 0 },
    [E_ICE]  = { "ICE",  0xa0d8ff, K_SOLID,  50,  0,  0,  35, 0,   -80,  0,   0 },
    [E_GLAS] = { "GLAS", 0x70b8c8, K_SOLID,  50,  0,  0,  15, 0,   22,   0,   0 },
    [E_METL] = { "METL", 0x6a7898, K_SOLID,  80,  0,  0,  95, 0,   22,   0,   0 },
    [E_PLNT] = { "PLNT", 0x28b028, K_SOLID,  40,  0,  14,  10, 0,   22,   330, 0 },
    [E_TNT]  = { "TNT",  0xc82424, K_SOLID,  50,  0,  0,  5,  0,   22,   300, 0 },
    [E_SPRK] = { "SPRK", 0xffff80, K_SOLID,  50,  0,  0,  50, 0,   22,   0,   0 },
    [E_CLNE] = { "CLNE", 0xf0c840, K_SOLID,  50,  0,  0,  10, 0,   22,   0,   0 },
    [E_VOID] = { "VOID", 0x401040, K_SOLID,  50,  0,  0,  0,  0,   22,   0,   0 },
};

static int Dx = 0, Dy = 1, Px = 1, Py = 0;
static const int DX4[4] = { 1, -1, 0, 0 }, DY4[4] = { 0, 0, 1, -1 };

static inline int inb(int x, int y) { return (unsigned)x < PW && (unsigned)y < PH; }
static inline int empty(int x, int y) { return inb(x, y) && grid[y][x].type == E_NONE; }
static inline int barrier(int t) { return ELEM[t].kind == K_SOLID; }
static inline int movable(int t) { return ELEM[t].kind >= K_POWDER; }

void pw_set(int x, int y, int type) {
    if (!inb(x, y)) return;
    Cell *c = &grid[y][x];
    const Elem *e = &ELEM[type];
    c->type = (uint8_t)type; c->tmp = 0; c->upd = (uint8_t)parity; c->temp = e->temp0;
    c->life = e->life0;
    if (type == E_FIRE || type == E_PLSM || type == E_SMKE) c->life = (uint8_t)(e->life0 / 2 + rn(e->life0 / 2 + 1));
}

void pw_clear(void) {
    memset(grid, 0, sizeof grid); memset(pres, 0, sizeof pres); pres_hot = 0; pw_count = 0;
}

static void swap_cells(int x, int y, int nx, int ny) {
    Cell t = grid[y][x]; grid[y][x] = grid[ny][nx]; grid[ny][nx] = t;
    grid[y][x].upd = grid[ny][nx].upd = (uint8_t)parity;
}
static void move_cell(int x, int y, int nx, int ny) {
    grid[ny][nx] = grid[y][x]; grid[ny][nx].upd = (uint8_t)parity;
    memset(&grid[y][x], 0, sizeof(Cell));
}

/* ---------- ignition and explosions ---------- */

void pw_explode(int cx, int cy, int r, float power) {
    pres_hot = 240;
    for (int y = cy - r; y <= cy + r; y++)
        for (int x = cx - r; x <= cx + r; x++) {
            if (!inb(x, y)) continue;
            int dx = x - cx, dy = y - cy, d2 = dx * dx + dy * dy;
            if (d2 > r * r) continue;
            Cell *c = &grid[y][x];
            if (barrier(c->type) && c->type != E_TNT && c->type != E_WOOD && c->type != E_PLNT) continue;
            float f = 1.0f - (float)d2 / (float)(r * r);
            pres[y][x] += power * f;
            if (c->type == E_NONE || ELEM[c->type].kind == K_GAS) {
                if (rn(100) < 55) { pw_set(x, y, d2 < r * r / 4 ? E_PLSM : E_FIRE); grid[y][x].life = (uint8_t)(6 + rn(20)); }
            } else if (c->type == E_TNT || c->type == E_NITR || c->type == E_GUNP || c->type == E_GAS) {
                c->temp = 900;
            } else if (c->type == E_WOOD || c->type == E_PLNT || c->type == E_COAL) {
                if (rn(100) < 60) { c->tmp = 1; c->life = (uint8_t)(40 + rn(50)); }
            }
        }
    pw_set(cx, cy, E_PLSM);
}

static void ignite(int x, int y) {
    Cell *c = &grid[y][x];
    switch (c->type) {
    case E_WOOD: case E_COAL: case E_PLNT:
        if (c->tmp) return;
        c->tmp = 1; c->temp = BURN_TEMP;
        c->life = (uint8_t)(c->type == E_COAL ? 200 + rn(55) : c->type == E_WOOD ? 70 + rn(80) : 30 + rn(40));
        break;
    case E_OIL:  pw_set(x, y, E_FIRE); grid[y][x].life = (uint8_t)(45 + rn(30)); break;
    case E_GUNP: pw_set(x, y, E_FIRE); grid[y][x].life = (uint8_t)(10 + rn(10)); pres[y][x] += 0.7f; pres_hot = 120; break;
    case E_GAS:  pw_set(x, y, E_FIRE); grid[y][x].life = (uint8_t)(6 + rn(10)); pres[y][x] += 0.3f; pres_hot = 120; break;
    case E_NITR: pw_explode(x, y, 5, 6.0f); break;
    case E_TNT:  pw_explode(x, y, 13, 22.0f); break;
    default: break;
    }
}

/* ---------- per-cell helpers ---------- */

static void conduct(int x, int y, Cell *c, const Elem *e) {
    int k = rn(4), nx = x + DX4[k], ny = y + DY4[k];
    if (!inb(nx, ny)) return;
    Cell *n = &grid[ny][nx];
    if (n->type == E_NONE) {
        c->temp = (int16_t)(c->temp + (AMBIENT - c->temp) * (e->cond + 8) / 6000);
    } else if (n->type != E_WALL) {
        int kk = (e->cond + ELEM[n->type].cond) >> 1;
        int d = ((int)n->temp - c->temp) * kk / 200;
        c->temp = (int16_t)(c->temp + d); n->temp = (int16_t)(n->temp - d);
    }
}

static int try_fall(int x, int y, int nx, int ny, int myd) {
    if (!inb(nx, ny)) return 0;
    int t = grid[ny][nx].type;
    if (t == E_NONE) { move_cell(x, y, nx, ny); return 1; }
    int k = ELEM[t].kind;
    if ((k == K_LIQUID || k == K_GAS) && myd > ELEM[t].dens) { swap_cells(x, y, nx, ny); return 1; }
    return 0;
}

static int pressure_push(int x, int y) {
    if (x < 1 || y < 1 || x >= PW - 1 || y >= PH - 1) return 0;
    float gx = pres[y][x + 1] - pres[y][x - 1], gy = pres[y + 1][x] - pres[y - 1][x];
    float ax = gx < 0 ? -gx : gx, ay = gy < 0 ? -gy : gy, mag = ax + ay;
    if (mag < 0.25f || rn(100) >= (int)(mag * 45.0f)) return 0;
    int dx = 0, dy = 0;
    if (ax >= ay) dx = gx > 0 ? -1 : 1; else dy = gy > 0 ? -1 : 1;
    int nx = x + dx, ny = y + dy;
    if (!inb(nx, ny)) return 0;
    int t = grid[ny][nx].type;
    if (t == E_NONE) {                         /* strong pressure throws material several cells */
        int steps = 1 + (int)(mag * 0.9f); if (steps > 9) steps = 9;
        int k = 1;
        while (k < steps && empty(x + dx * (k + 1), y + dy * (k + 1))) k++;
        move_cell(x, y, x + dx * k, y + dy * k);
        return 1;
    }
    if (ELEM[t].kind == K_GAS && ELEM[grid[y][x].type].kind != K_GAS) { swap_cells(x, y, nx, ny); return 1; }
    return 0;
}

static void gas_move(int x, int y, int rise) {
    int dx, dy, r = rn(100), s = (rnd() & 1) ? 1 : -1;
    if (Dx == 0 && Dy == 0) { int k = rn(4); dx = DX4[k]; dy = DY4[k]; }
    else if (r < rise) { dx = -Dx; dy = -Dy; }
    else if (r < rise + (100 - rise) / 2) { dx = Px * s; dy = Py * s; }
    else { dx = -Dx + Px * s; dy = -Dy + Py * s; }
    if (empty(x + dx, y + dy)) { move_cell(x, y, x + dx, y + dy); return; }
    dx = Px * -s; dy = Py * -s;
    if (empty(x + dx, y + dy)) move_cell(x, y, x + dx, y + dy);
}

static void emit(int x, int y, int type, int life) {
    int k = rn(4), nx = x + DX4[k], ny = y + DY4[k];
    if (empty(nx, ny)) { pw_set(nx, ny, type); grid[ny][nx].life = (uint8_t)life; }
}

static int conductor(int t) { return t == E_METL || t == E_BRIN; }

/* ---------- element updates ---------- */

static void update(int x, int y) {
    Cell *c = &grid[y][x];
    int t = c->type;
    const Elem *e = &ELEM[t];
    c->upd = (uint8_t)parity;
    if (t == E_WALL) return;
    pw_count++;
    if (t == E_FIRE || t == E_PLSM) c->temp = e->temp0;
    else conduct(x, y, c, e);
    if (c->life && (t == E_METL || t == E_BRIN)) c->life--;           /* spark cooldown */
    if (t == E_STEM && rn(100) < 70) c->temp--;                       /* steam cools as it rises */
    int T = c->temp;

    /* temperature driven changes and ignition */
    switch (t) {
    case E_WATR: if (T >= 100) { pw_set(x, y, E_STEM); grid[y][x].temp = 150; return; } if (T <= 0) { pw_set(x, y, E_ICE); grid[y][x].temp = -2; return; } break;
    case E_BRIN: if (T >= 104) { pw_set(x, y, E_STEM); grid[y][x].temp = 150; return; } if (T <= -12) { pw_set(x, y, E_ICE); grid[y][x].temp = -14; return; } break;
    case E_STEM: if (T < 80) { pw_set(x, y, E_WATR); grid[y][x].temp = 60; return; } break;
    case E_ICE: if (T >= 2) { pw_set(x, y, E_WATR); grid[y][x].temp = 3; return; } break;
    case E_SNOW: if (T >= 2) { pw_set(x, y, E_WATR); grid[y][x].temp = 3; return; } break;
    case E_LAVA: if (T <= 700) { pw_set(x, y, E_STNE); grid[y][x].temp = 690; return; } break;
    case E_STNE: if (T >= 1000) { pw_set(x, y, E_LAVA); grid[y][x].temp = 1100; return; } break;
    case E_SAND: if (T >= 1100) { pw_set(x, y, E_GLAS); grid[y][x].temp = T; return; } break;
    case E_GLAS: if (T >= 1500) { pw_set(x, y, E_LAVA); grid[y][x].temp = T; return; } if (pres[y][x] > 9.0f || pres[y][x] < -9.0f) { memset(c, 0, sizeof *c); return; } break;
    case E_METL: if (T >= 1550) { pw_set(x, y, E_LAVA); grid[y][x].temp = T; return; } break;
    default: break;
    }
    if (e->ign && T >= e->ign && !c->tmp) { ignite(x, y); if (grid[y][x].type != t) return; }

    switch (t) {
    case E_STNE: case E_SAND: case E_SALT: case E_GUNP: case E_SNOW: {
        if (t == E_SALT) {
            int k = rn(4), nx = x + DX4[k], ny = y + DY4[k];
            if (inb(nx, ny) && grid[ny][nx].type == E_WATR && rn(100) < 35) { grid[ny][nx].type = E_BRIN; memset(c, 0, sizeof *c); return; }
        }
        if (pres_hot && pressure_push(x, y)) return;
        if (e->act < 100 && rn(100) >= e->act) return;
        if (try_fall(x, y, x + Dx, y + Dy, e->dens)) return;
        int s = (rnd() & 1) ? 1 : -1;
        if (Dx || Dy) {
            if (try_fall(x, y, x + Dx + Px * s, y + Dy + Py * s, e->dens)) return;
            try_fall(x, y, x + Dx - Px * s, y + Dy - Py * s, e->dens);
        }
        break;
    }
    case E_WATR: case E_BRIN: case E_OIL: case E_ACID: case E_LAVA: case E_MERC: case E_NITR: {
        if (t == E_ACID) {
            int k = rn(4), nx = x + DX4[k], ny = y + DY4[k];
            if (inb(nx, ny)) {
                int nt = grid[ny][nx].type;
                int p = nt == E_SAND || nt == E_SALT || nt == E_STNE || nt == E_WOOD || nt == E_PLNT || nt == E_COAL || nt == E_SNOW || nt == E_ICE ? 18
                      : nt == E_METL ? 6 : nt == E_GUNP || nt == E_TNT ? 10 : 0;
                if (p && rn(100) < p) { memset(&grid[ny][nx], 0, sizeof(Cell)); if (rn(100) < 40) { memset(c, 0, sizeof *c); return; } }
            }
        }
        if (t == E_LAVA) {   /* lava ignites what it touches and boils water on contact */
            int k = rn(4), nx = x + DX4[k], ny = y + DY4[k];
            if (inb(nx, ny) && ELEM[grid[ny][nx].type].ign && rn(100) < 20) ignite(nx, ny);
        }
        if (pres_hot && pressure_push(x, y)) return;
        if (e->act < 100 && rn(100) >= e->act) return;
        if (try_fall(x, y, x + Dx, y + Dy, e->dens)) return;
        int s = (rnd() & 1) ? 1 : -1;
        if (Dx || Dy) {
            if (try_fall(x, y, x + Dx + Px * s, y + Dy + Py * s, e->dens)) return;
            if (try_fall(x, y, x + Dx - Px * s, y + Dy - Py * s, e->dens)) return;
            for (int side = 0; side < 2; side++, s = -s) {      /* spread sideways up to disp cells */
                int k = 0;
                while (k < e->disp && empty(x + Px * s * (k + 1), y + Py * s * (k + 1))) k++;
                if (k > 0) { move_cell(x, y, x + Px * s * k, y + Py * s * k); return; }
            }
        }
        break;
    }
    case E_GAS: case E_STEM: case E_SMKE: {
        if (t == E_SMKE) { if (c->life == 0 || --c->life == 0) { memset(c, 0, sizeof *c); return; } }
        if (t == E_GAS) {   /* flammable: burns next to fire */
            for (int k = 0; k < 4; k++) {
                int nx = x + DX4[k], ny = y + DY4[k];
                if (inb(nx, ny)) { int nt = grid[ny][nx].type; if (nt == E_FIRE || nt == E_PLSM || nt == E_SPRK || nt == E_LAVA || (grid[ny][nx].tmp && ELEM[nt].flam)) { ignite(x, y); return; } }
            }
        }
        if (pres_hot && pressure_push(x, y)) return;
        gas_move(x, y, e->disp);
        break;
    }
    case E_FIRE: case E_PLSM: {
        if (c->life == 0 || --c->life == 0) {
            memset(c, 0, sizeof *c);
            if (t == E_FIRE && rn(100) < 22) { pw_set(x, y, E_SMKE); }
            return;
        }
        for (int k = 0; k < 4; k++) {
            int nx = x + DX4[k], ny = y + DY4[k];
            if (!inb(nx, ny)) continue;
            Cell *n = &grid[ny][nx];
            int nt = n->type;
            if (nt == E_WATR || nt == E_BRIN) {          /* put out by water */
                if (rn(100) < 50) { memset(c, 0, sizeof *c); if (rn(100) < 30) pw_set(nx, ny, E_STEM); return; }
            } else if (ELEM[nt].flam && !n->tmp && rn(100) < ELEM[nt].flam * (t == E_PLSM ? 3 : 1)) ignite(nx, ny);
            else if (nt == E_TNT || nt == E_NITR || nt == E_GUNP) ignite(nx, ny);
        }
        if (pres_hot && pressure_push(x, y)) return;
        gas_move(x, y, e->disp);
        break;
    }
    case E_WOOD: case E_COAL: case E_PLNT: {
        if (t == E_PLNT) {     /* grows into neighbouring water */
            int k = rn(4), nx = x + DX4[k], ny = y + DY4[k];
            if (inb(nx, ny) && grid[ny][nx].type == E_WATR && rn(100) < 4) { pw_set(nx, ny, E_PLNT); return; }
        }
        if (!c->tmp) break;
        c->temp = BURN_TEMP;
        int k = rn(4), nx = x + DX4[k], ny = y + DY4[k];
        if (inb(nx, ny)) {
            Cell *n = &grid[ny][nx];
            if (n->type == E_WATR || n->type == E_BRIN) { if (rn(100) < 40) { c->tmp = 0; c->temp = 100; return; } }
            else if (ELEM[n->type].flam && !n->tmp && rn(100) < ELEM[n->type].flam * 2) ignite(nx, ny);
            else if (n->type == E_NONE && rn(100) < 14) { pw_set(nx, ny, E_FIRE); n->life = (uint8_t)(14 + rn(24)); }
        }
        if (rn(100) < 2) emit(x, y, E_SMKE, 80);
        if (c->life == 0 || --c->life == 0) {
            if (t == E_WOOD && rn(100) < 25) { pw_set(x, y, E_COAL); } else memset(c, 0, sizeof *c);
        }
        break;
    }
    case E_ICE: break;
    case E_SPRK: {
        int orig = c->tmp;
        for (int k = 0; k < 4; k++) {
            int nx = x + DX4[k], ny = y + DY4[k];
            if (!inb(nx, ny)) continue;
            Cell *n = &grid[ny][nx];
            if (conductor(n->type) && n->life == 0) { n->tmp = n->type; n->type = E_SPRK; n->life = 4; n->upd = (uint8_t)parity; }
            else if (n->type == E_GUNP || n->type == E_GAS || n->type == E_NITR || n->type == E_TNT || n->type == E_OIL) ignite(nx, ny);
            else if ((n->type == E_WOOD || n->type == E_PLNT) && rn(100) < 4) ignite(nx, ny);
        }
        if (c->life == 0 || --c->life == 0) { c->type = (uint8_t)orig; c->tmp = 0; c->life = 6; }
        break;
    }
    case E_CLNE: {
        if (!c->tmp) {
            for (int k = 0; k < 4; k++) {
                int nx = x + DX4[k], ny = y + DY4[k];
                if (!inb(nx, ny)) continue;
                int nt = grid[ny][nx].type;
                if (nt != E_NONE && nt != E_CLNE && nt != E_WALL && nt != E_VOID && nt != E_SPRK) { c->tmp = (uint8_t)nt; break; }
            }
        } else if (rn(100) < 60) {
            int k = rn(4), nx = x + DX4[k], ny = y + DY4[k];
            if (empty(nx, ny)) pw_set(nx, ny, c->tmp);
        }
        break;
    }
    case E_VOID: {
        int k = rn(4), nx = x + DX4[k], ny = y + DY4[k];
        if (inb(nx, ny) && grid[ny][nx].type != E_NONE && grid[ny][nx].type != E_WALL && grid[ny][nx].type != E_VOID) memset(&grid[ny][nx], 0, sizeof(Cell));
        break;
    }
    default: break;
    }
}

static void diffuse_pressure(void) {
    static uint8_t block[PH][PW];
    for (int y = 0; y < PH; y++) for (int x = 0; x < PW; x++) block[y][x] = barrier(grid[y][x].type);
    float peak = 0;
    for (int y = 0; y < PH; y++)
        for (int x = 0; x < PW; x++) {
            if (block[y][x]) { pres[y][x] = 0; continue; }
            float sum = 0; int cnt = 0;
            for (int k = 0; k < 4; k++) {
                int nx = x + DX4[k], ny = y + DY4[k];
                if (!inb(nx, ny)) { cnt++; continue; }        /* screen edge vents to zero */
                if (!block[ny][nx]) { sum += pres[ny][nx]; cnt++; }
            }
            float p = pres[y][x];
            if (cnt) p += (sum / cnt - p) * 0.55f;
            p *= 0.965f;
            if (p > 40) p = 40; else if (p < -40) p = -40;
            pres[y][x] = p;
            float a = p < 0 ? -p : p; if (a > peak) peak = a;
        }
    if (peak < 0.02f && pres_hot > 0) pres_hot = pres_hot > 8 ? 8 : pres_hot;
}

void pw_step(int gravity) {
    switch (gravity) {
    case G_UP:    Dx = 0;  Dy = -1; Px = 1;  Py = 0; break;
    case G_LEFT:  Dx = -1; Dy = 0;  Px = 0;  Py = 1; break;
    case G_RIGHT: Dx = 1;  Dy = 0;  Px = 0;  Py = 1; break;
    case G_NONE:  Dx = 0;  Dy = 0;  Px = 1;  Py = 0; break;
    default:      Dx = 0;  Dy = 1;  Px = 1;  Py = 0; break;
    }
    parity = parity == 1 ? 2 : 1;
    pw_count = 0;
    int flip = parity & 1;
    if (Dx == 0) {             /* rows: process the gravity side first */
        int up = Dy < 0;
        for (int j = 0; j < PH; j++) {
            int y = up ? j : PH - 1 - j;
            if (flip) { for (int x = 0; x < PW; x++) if (grid[y][x].type && grid[y][x].upd != parity) update(x, y); }
            else      { for (int x = PW - 1; x >= 0; x--) if (grid[y][x].type && grid[y][x].upd != parity) update(x, y); }
        }
    } else {                   /* columns */
        int left = Dx < 0;
        for (int i = 0; i < PW; i++) {
            int x = left ? i : PW - 1 - i;
            if (flip) { for (int y = 0; y < PH; y++) if (grid[y][x].type && grid[y][x].upd != parity) update(x, y); }
            else      { for (int y = PH - 1; y >= 0; y--) if (grid[y][x].type && grid[y][x].upd != parity) update(x, y); }
        }
    }
    if (pres_hot > 0) { pres_hot--; diffuse_pressure(); }
}

/* ---------- editing ---------- */

void pw_brush(int type, int cx, int cy, int r, int density) {
    for (int y = cy - r; y <= cy + r; y++)
        for (int x = cx - r; x <= cx + r; x++) {
            if (!inb(x, y) || (x - cx) * (x - cx) + (y - cy) * (y - cy) > r * r + r / 2) continue;
            if (grid[y][x].type != E_NONE && type != E_WALL) continue;
            if (density < 100 && rn(100) >= density) continue;
            pw_set(x, y, type);
        }
}
void pw_line(int type, int x0, int y0, int x1, int y1, int r) {
    int dx = x1 - x0, dy = y1 - y0, n = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy);
    if (n == 0) { pw_brush(type, x0, y0, r, 100); return; }
    for (int i = 0; i <= n; i++) pw_brush(type, x0 + dx * i / n, y0 + dy * i / n, r, 100);
}
void pw_erase(int cx, int cy, int r) {
    for (int y = cy - r; y <= cy + r; y++)
        for (int x = cx - r; x <= cx + r; x++)
            if (inb(x, y) && (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r + r / 2) { memset(&grid[y][x], 0, sizeof(Cell)); pres[y][x] = 0; }
}
void pw_heat(int cx, int cy, int r, int delta) {
    for (int y = cy - r; y <= cy + r; y++)
        for (int x = cx - r; x <= cx + r; x++)
            if (inb(x, y) && grid[y][x].type != E_NONE && grid[y][x].type != E_WALL && (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r + r / 2) {
                int t = grid[y][x].temp + delta; grid[y][x].temp = (int16_t)(t > 3000 ? 3000 : t < -273 ? -273 : t);
            }
}
void pw_pressure(int cx, int cy, int r, float amount) {
    pres_hot = 120;
    for (int y = cy - r; y <= cy + r; y++)
        for (int x = cx - r; x <= cx + r; x++)
            if (inb(x, y) && !barrier(grid[y][x].type) && (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r + r / 2) pres[y][x] += amount;
}
void pw_spark(int cx, int cy, int r) {
    for (int y = cy - r; y <= cy + r; y++)
        for (int x = cx - r; x <= cx + r; x++) {
            if (!inb(x, y) || (x - cx) * (x - cx) + (y - cy) * (y - cy) > r * r + r / 2) continue;
            Cell *c = &grid[y][x];
            if (conductor(c->type) && c->life == 0) { c->tmp = c->type; c->type = E_SPRK; c->life = 4; c->upd = 0; }
            else if (ELEM[c->type].ign) ignite(x, y);
        }
}
