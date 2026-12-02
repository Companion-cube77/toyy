/*
 * Position-based particle solver.
 * Fluids use double density relaxation (Clavet et al. 2005); sand and solids
 * use contact constraints with friction; solids are held together by 2D shape
 * matching. Particles are re-sorted into a grid every substep, and the pair
 * pass runs on alternating vertical strips so threads never touch the same data.
 */
#include "sim.h"

#define H_RAD 2.0f
#define GW (WORLD_W / 2)
#define GH (WORLD_H / 2)
#define NCELL (GW * GH)
#define STRIP 4
#define NSTRIP (GW / STRIP)
#define MAXNB 40

#define REST_DENSITY 1.45f
#define STIFF 0.11f
#define STIFF_NEAR 0.16f
#define MAX_STEP 0.55f
#define PRADIUS 0.5f

static const float MASS[M_COUNT]  = { 1.0f, 0.62f, 1.35f, 2.2f, 0.45f, 4.0f, 0.85f };
static const float VISC[M_COUNT]  = { 0.012f, 0.05f, 0.22f, 0, 0, 0, 0 };
static const float TENS[M_COUNT]  = { 0.20f, 0.22f, 0.75f, 0, 0, 0, 0 };
static const float MU[M_COUNT]    = { 0, 0, 0, 0.9f, 0.45f, 0.35f, 0.7f };
static const float WALLF[M_COUNT] = { 0.01f, 0.02f, 0.20f, 0.55f, 0.18f, 0.10f, 0.30f };

static Particle bufA[MAX_P], bufB[MAX_P];
Particle *P = bufA;
static Particle *Q = bufB;
int NP;
uint8_t wall[WORLD_H][WORLD_W];
int walls_dirty = 1;
static Body bodies[MAX_BODIES];
static int cellStart[NCELL + 1];
static int cellOf[MAX_P];
int sim_substeps = 3;
static float sub_gx, sub_gy;     /* gravity displacement per substep */

static uint32_t rng = 0x1234567u;
float frand(void) {
    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
    return (float)(rng >> 8) * (1.0f / 16777216.0f);
}
static inline float fsqrt(float v) { return __builtin_sqrtf(v); }
static inline float fclamp(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

void sim_clear(void) {
    NP = 0;
    for (int i = 0; i < MAX_BODIES; i++) bodies[i].count = 0;
    for (int y = 0; y < WORLD_H; y++)
        for (int x = 0; x < WORLD_W; x++) wall[y][x] = 0;
    for (int i = 0; i <= NCELL; i++) cellStart[i] = 0;
    walls_dirty = 1;
}

static inline int cell_index(float x, float y) {
    int cx = (int)(x * 0.5f), cy = (int)(y * 0.5f);
    cx = cx < 0 ? 0 : cx >= GW ? GW - 1 : cx;
    cy = cy < 0 ? 0 : cy >= GH ? GH - 1 : cy;
    return cx * GH + cy;     /* column-major: a column's cells are contiguous */
}

static void sort_particles(void) {
    static int pos[NCELL];
    for (int i = 0; i <= NCELL; i++) cellStart[i] = 0;
    for (int i = 0; i < NP; i++) { cellOf[i] = cell_index(P[i].x, P[i].y); cellStart[cellOf[i] + 1]++; }
    for (int i = 0; i < NCELL; i++) { cellStart[i + 1] += cellStart[i]; pos[i] = cellStart[i]; }
    for (int i = 0; i < NP; i++) Q[pos[cellOf[i]]++] = P[i];
    Particle *t = P; P = Q; Q = t;
}

typedef struct { int j; float q, nx, ny, r; } Nb;

static void solve_particle(int i, int cx, int cy) {
    Particle *a = &P[i];
    Nb nb[MAXNB];
    int n = 0;
    int fluid = IS_FLUID(a->mat);
    float rho = 0, near = 0;
    float ax = a->x, ay = a->y;
    int y0 = cy > 0 ? cy - 1 : 0, y1 = cy < GH - 1 ? cy + 1 : GH - 1;
    for (int gx = cx - 1; gx <= cx + 1; gx++) {
        if (gx < 0 || gx >= GW) continue;
        int end = cellStart[gx * GH + y1 + 1];
        for (int j = cellStart[gx * GH + y0]; j < end; j++) {
            if (j == i) continue;
            Particle *b = &P[j];
            /* solid pairs are handled once, from the lower index */
            if (!fluid && (j < i || IS_FLUID(b->mat) || (a->body >= 0 && a->body == b->body))) continue;
            float dx = b->x - ax, dy = b->y - ay;
            float d2 = dx * dx + dy * dy;
            if (d2 >= (fluid ? H_RAD * H_RAD : 1.0f) || n >= MAXNB) continue;
            float r = fsqrt(d2);
            Nb *e = &nb[n++];
            e->j = j; e->r = r;
            if (r > 1e-4f) { e->nx = dx / r; e->ny = dy / r; }
            else { e->nx = (i & 1) ? 1.0f : -1.0f; e->ny = 0; }
            e->q = 1.0f - r * (1.0f / H_RAD);
            rho += e->q * e->q;
            near += e->q * e->q * e->q;
        }
    }
    float ma = MASS[a->mat], wa = 1.0f / ma;

    if (!fluid) {
        for (int k = 0; k < n; k++) {
            Particle *b = &P[nb[k].j];
            float dx = b->x - a->x, dy = b->y - a->y;
            float d2 = dx * dx + dy * dy;
            if (d2 >= 1.0f || d2 < 1e-8f) continue;
            float r = fsqrt(d2), nx = dx / r, ny = dy / r, pen = 1.0f - r;
            float wb = 1.0f / MASS[b->mat], sum = wa + wb;
            float sa = wa / sum, sb = wb / sum;
            float c = pen * 0.9f;
            a->x -= nx * c * sa; a->y -= ny * c * sa;
            b->x += nx * c * sb; b->y += ny * c * sb;
            /* friction: cancel sliding, limited by penetration depth */
            float rx = (a->x - a->ox) - (b->x - b->ox), ry = (a->y - a->oy) - (b->y - b->oy);
            float rn = rx * nx + ry * ny;
            float tx = rx - rn * nx, ty = ry - rn * ny;
            float tl = fsqrt(tx * tx + ty * ty);
            if (tl < 1e-7f) continue;
            float lim = (MU[a->mat] + MU[b->mat]) * 0.5f * pen;
            float f = tl <= lim ? 1.0f : lim / tl;
            a->x -= tx * f * sa; a->y -= ty * f * sa;
            b->x += tx * f * sb; b->y += ty * f * sb;
        }
        return;
    }

    float press = STIFF * (rho - REST_DENSITY);
    if (press < 0) press *= TENS[a->mat];
    float pnear = STIFF_NEAR * near;
    float vax = a->x - a->ox, vay = a->y - a->oy;
    float movex = 0, movey = 0, msum = ma, mcnt = 1;
    for (int k = 0; k < n; k++) {
        Particle *b = &P[nb[k].j];
        float q = nb[k].q, nx = nb[k].nx, ny = nb[k].ny;
        float mb = MASS[b->mat];
        float wb = 1.0f / mb, sum = wa + wb;
        float sa = wa / sum, sb = wb / sum;
        float d = (press * q + pnear * q * q) * 0.5f;
        d = fclamp(d, -0.12f, 0.2f);
        /* keep liquid from leaking into solids and sand */
        if (!IS_FLUID(b->mat)) { if (nb[k].r < 0.85f) d += (0.85f - nb[k].r) * 0.25f; }
        else {
            msum += mb; mcnt += 1;
            float rvx = (b->x - b->ox) - vax, rvy = (b->y - b->oy) - vay;
            float u = rvx * nx + rvy * ny;
            float vis = (VISC[a->mat] + VISC[b->mat]) * 0.5f * q;
            /* approaching pairs are damped most; sticky fluids also damp shear */
            float imp = u < 0 ? u * vis : u * vis * 0.3f;
            float shear = VISC[a->mat] > 0.1f ? vis * 0.5f : 0;
            float ix = imp * nx + shear * (rvx - u * nx), iy = imp * ny + shear * (rvy - u * ny);
            movex += ix * sa; movey += iy * sa;
            b->x -= ix * sb; b->y -= iy * sb;
        }
        b->x += nx * d * sb; b->y += ny * d * sb;
        movex -= nx * d * sa; movey -= ny * d * sa;
    }
    /* buoyancy between liquids of different density */
    float lift = (msum / mcnt - ma) * wa * 0.9f;
    a->x += movex - sub_gx * lift;
    a->y += movey - sub_gy * lift;
}

static int strip_phase;
static void strip_job(int k) {
    int s = k * 2 + strip_phase;
    for (int cx = s * STRIP; cx < (s + 1) * STRIP; cx++)
        for (int cy = GH - 1; cy >= 0; cy--) {
            int c = cx * GH + cy;
            for (int i = cellStart[c]; i < cellStart[c + 1]; i++) solve_particle(i, cx, cy);
        }
}

static void collide(Particle *p) {
    float x = p->x, y = p->y, f = WALLF[p->mat];
    int hitx = 0, hity = 0;
    if (x < PRADIUS) { x = PRADIUS; hitx = 1; }
    if (x > WORLD_W - PRADIUS) { x = WORLD_W - PRADIUS; hitx = 1; }
    if (y < PRADIUS) { y = PRADIUS; hity = 1; }
    if (y > WORLD_H - PRADIUS) { y = WORLD_H - PRADIUS; hity = 1; }
    int cx = (int)x, cy = (int)y;
    if (cx >= WORLD_W) cx = WORLD_W - 1;
    if (cy >= WORLD_H) cy = WORLD_H - 1;
    if (wall[cy][cx]) {
        /* centre is inside a wall: leave through the cheapest open face */
        float best = 1e9f, bx = p->ox, by = p->oy; int axis = 0;
        for (int d = 1; d <= 6 && best > 1e8f; d++) {
            if (cx - d >= 0 && !wall[cy][cx - d]) { float t = x - (cx - d + 1); if (t < best) { best = t; bx = cx - d + 1 - PRADIUS; by = y; axis = 0; } }
            if (cx + d < WORLD_W && !wall[cy][cx + d]) { float t = (cx + d) - x; if (t < best) { best = t; bx = cx + d + PRADIUS; by = y; axis = 0; } }
            if (cy - d >= 0 && !wall[cy - d][cx]) { float t = y - (cy - d + 1); if (t < best) { best = t; bx = x; by = cy - d + 1 - PRADIUS; axis = 1; } }
            if (cy + d < WORLD_H && !wall[cy + d][cx]) { float t = (cy + d) - y; if (t < best) { best = t; bx = x; by = cy + d + PRADIUS; axis = 1; } }
        }
        x = bx; y = by; if (axis) hity = 1; else hitx = 1;
    } else {
        for (int j = cy - 1; j <= cy + 1; j++) {
            if (j < 0 || j >= WORLD_H) continue;
            for (int i = cx - 1; i <= cx + 1; i++) {
                if (i < 0 || i >= WORLD_W || !wall[j][i]) continue;
                float nx = x - fclamp(x, (float)i, (float)i + 1), ny = y - fclamp(y, (float)j, (float)j + 1);
                float d2 = nx * nx + ny * ny;
                if (d2 >= PRADIUS * PRADIUS || d2 < 1e-9f) continue;
                float d = fsqrt(d2), push = (PRADIUS - d) / d;
                x += nx * push; y += ny * push;
                if (nx * nx > ny * ny) hitx = 1; else hity = 1;
            }
        }
    }
    if (hitx) p->oy += (y - p->oy) * f;
    if (hity) p->ox += (x - p->ox) * f;
    p->x = fclamp(x, PRADIUS, WORLD_W - PRADIUS);
    p->y = fclamp(y, PRADIUS, WORLD_H - PRADIUS);
}

static void shape_match(void) {
    static float cx[MAX_BODIES], cy[MAX_BODIES], ca[MAX_BODIES], cb[MAX_BODIES], qx[MAX_BODIES], qy[MAX_BODIES];
    static int cnt[MAX_BODIES];
    for (int b = 0; b < MAX_BODIES; b++) { cx[b] = cy[b] = ca[b] = cb[b] = qx[b] = qy[b] = 0; cnt[b] = 0; }
    for (int i = 0; i < NP; i++) {
        int b = P[i].body; if (b < 0) continue;
        cx[b] += P[i].x; cy[b] += P[i].y; qx[b] += P[i].qx; qy[b] += P[i].qy; cnt[b]++;
    }
    for (int b = 0; b < MAX_BODIES; b++) {
        bodies[b].count = cnt[b];
        if (cnt[b]) { cx[b] /= cnt[b]; cy[b] /= cnt[b]; qx[b] /= cnt[b]; qy[b] /= cnt[b]; }
    }
    for (int i = 0; i < NP; i++) {
        int b = P[i].body; if (b < 0) continue;
        float rx = P[i].x - cx[b], ry = P[i].y - cy[b];
        float ux = P[i].qx - qx[b], uy = P[i].qy - qy[b];
        ca[b] += rx * ux + ry * uy;
        cb[b] += ry * ux - rx * uy;
    }
    for (int b = 0; b < MAX_BODIES; b++) {
        float l = fsqrt(ca[b] * ca[b] + cb[b] * cb[b]);
        if (l > 1e-6f) { ca[b] /= l; cb[b] /= l; } else { ca[b] = 1; cb[b] = 0; }
    }
    for (int i = 0; i < NP; i++) {
        int b = P[i].body; if (b < 0) continue;
        float ux = P[i].qx - qx[b], uy = P[i].qy - qy[b];
        float tx = cx[b] + ca[b] * ux - cb[b] * uy;
        float ty = cy[b] + cb[b] * ux + ca[b] * uy;
        float s = bodies[b].stiff;
        P[i].x += (tx - P[i].x) * s;
        P[i].y += (ty - P[i].y) * s;
    }
}

static void integrate(const Force *f) {
    for (int i = 0; i < NP; i++) {
        Particle *p = &P[i];
        float vx = (p->x - p->ox) * 0.9995f, vy = (p->y - p->oy) * 0.9995f;
        vx += sub_gx; vy += sub_gy;
        if (f && f->mode) {
            float dx = f->x - p->x, dy = f->y - p->y, d2 = dx * dx + dy * dy;
            if (d2 < f->r * f->r) {
                if (f->mode == 1) {
                    float tx = dx * 0.04f + f->vx, ty = dy * 0.04f + f->vy;
                    vx += (tx - vx) * 0.25f; vy += (ty - vy) * 0.25f;
                } else if (d2 > 0.01f) {
                    float d = fsqrt(d2), k = 0.045f * (1.0f - d / f->r) / d;
                    vx -= dx * k; vy -= dy * k;
                }
            }
        }
        float s2 = vx * vx + vy * vy;
        if (s2 > MAX_STEP * MAX_STEP) { float k = MAX_STEP / fsqrt(s2); vx *= k; vy *= k; }
        p->ox = p->x; p->oy = p->y;
        p->x += vx; p->y += vy;
    }
}

void sim_set_substeps(int n) {
    if (n < 2) n = 2;
    if (n > SUBSTEPS_MAX) n = SUBSTEPS_MAX;
    if (n == sim_substeps) return;
    float k = (float)sim_substeps / n;      /* keep real-world speed: displacement is per substep */
    for (int i = 0; i < NP; i++) { P[i].ox = P[i].x - (P[i].x - P[i].ox) * k; P[i].oy = P[i].y - (P[i].y - P[i].oy) * k; }
    sim_substeps = n;
}

void sim_step(float gx, float gy, const Force *f) {
    const float dt = 1.0f / (60.0f * sim_substeps);
    sub_gx = gx * dt * dt; sub_gy = gy * dt * dt;
    for (int s = 0; s < sim_substeps; s++) {
        integrate(f);
        sort_particles();
        for (strip_phase = 0; strip_phase < 2; strip_phase++) par_for(strip_job, NSTRIP / 2);
        for (int it = 0; it < 2; it++) {
            for (int i = 0; i < NP; i++) if (P[i].body >= 0) collide(&P[i]);
            shape_match();
        }
        for (int i = 0; i < NP; i++) collide(&P[i]);
    }
}

/* ---------- editing ---------- */

static int occupied(float x, float y, float r) {
    for (int i = 0; i < NP; i++) {
        float dx = P[i].x - x, dy = P[i].y - y;
        if (dx * dx + dy * dy < r * r) return 1;
    }
    return 0;
}

static Particle *new_particle(int mat, float x, float y) {
    if (NP >= MAX_P) return 0;
    Particle *p = &P[NP++];
    p->x = p->ox = x; p->y = p->oy = y;
    p->qx = p->qy = 0; p->mat = (uint8_t)mat; p->body = -1;
    p->shade = (uint8_t)(frand() * 255);
    return p;
}

/* Fill free space inside a circle, up to max new particles. */
int sim_pour(int mat, float x, float y, float r, int max) {
    static float lx[1024], ly[1024];
    int n = 0, added = 0;
    for (float j = -r; j <= r; j += 1.05f)
        for (float i = -r; i <= r; i += 1.05f) {
            if (i * i + j * j > r * r || n >= 1024) continue;
            float px = x + i + (frand() - 0.5f) * 0.15f, py = y + j + (frand() - 0.5f) * 0.15f;
            if (px < 0.6f || py < 0.6f || px > WORLD_W - 0.6f || py > WORLD_H - 0.6f) continue;
            if (wall[(int)py][(int)px]) continue;
            lx[n] = px; ly[n] = py; n++;
        }
    while (n > 0 && added < max && NP < MAX_P) {
        int k = (int)(frand() * n); if (k >= n) k = n - 1;
        float px = lx[k], py = ly[k];
        lx[k] = lx[n - 1]; ly[k] = ly[n - 1]; n--;
        if (occupied(px, py, 0.85f)) continue;
        Particle *np = new_particle(mat, px, py);
        /* start moving along gravity so the spawn slot clears quickly */
        if (np && sub_gy != 0) np->oy = py - (sub_gy > 0 ? 0.22f : -0.22f);
        added++;
    }
    return added;
}

void sim_wall(float x0, float y0, float x1, float y1, float r, int on) {
    float dx = x1 - x0, dy = y1 - y0, len = fsqrt(dx * dx + dy * dy);
    int steps = (int)(len * 2) + 1;
    for (int s = 0; s <= steps; s++) {
        float t = (float)s / steps, x = x0 + dx * t, y = y0 + dy * t;
        for (int j = (int)(y - r) - 1; j <= (int)(y + r) + 1; j++)
            for (int i = (int)(x - r) - 1; i <= (int)(x + r) + 1; i++) {
                if (i < 0 || j < 0 || i >= WORLD_W || j >= WORLD_H) continue;
                float ex = i + 0.5f - x, ey = j + 0.5f - y;
                if (ex * ex + ey * ey <= r * r && wall[j][i] != on) { wall[j][i] = (uint8_t)on; walls_dirty = 1; }
            }
    }
}

void sim_erase(float x, float y, float r) {
    uint8_t dead[MAX_BODIES] = {0};
    for (int i = 0; i < NP; i++) {
        float dx = P[i].x - x, dy = P[i].y - y;
        if (P[i].body >= 0 && dx * dx + dy * dy < r * r) dead[P[i].body] = 1;
    }
    int n = 0;
    for (int i = 0; i < NP; i++) {
        float dx = P[i].x - x, dy = P[i].y - y;
        if (P[i].body >= 0 ? dead[P[i].body] : dx * dx + dy * dy < r * r) continue;
        P[n++] = P[i];
    }
    NP = n;
    for (int b = 0; b < MAX_BODIES; b++) if (dead[b]) bodies[b].count = 0;
    sim_wall(x, y, x, y, r, 0);
}

/* w x h box, or a disc of radius r when r > 0. Returns 0 if it does not fit. */
static int add_body(float x, float y, int w, int h, float r, int mat, float stiff) {
    static float lx[512], ly[512];
    int id = -1, n = 0;
    for (int b = 0; b < MAX_BODIES; b++) if (!bodies[b].count) { id = b; break; }
    if (id < 0) return 0;
    if (r > 0) { w = h = (int)(r * 2) + 1; }
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            float ux = i - (w - 1) * 0.5f, uy = j - (h - 1) * 0.5f;
            if (r > 0 && ux * ux + uy * uy > r * r) continue;
            float px = x + ux, py = y + uy;
            if (px < 0.5f || py < 0.5f || px > WORLD_W - 0.5f || py > WORLD_H - 0.5f) return 0;
            if (wall[(int)py][(int)px] || n >= 512) return 0;
            lx[n] = ux; ly[n] = uy; n++;
        }
    for (int k = 0; k < n; k++)
        for (int i = 0; i < NP; i++) {
            float dx = P[i].x - x - lx[k], dy = P[i].y - y - ly[k];
            if (P[i].body >= 0 && dx * dx + dy * dy < 0.8f) return 0;
        }
    /* displace loose material where the new body goes */
    int m = 0;
    for (int i = 0; i < NP; i++) {
        int hit = 0;
        if (P[i].body < 0)
            for (int k = 0; k < n && !hit; k++) {
                float dx = P[i].x - x - lx[k], dy = P[i].y - y - ly[k];
                hit = dx * dx + dy * dy < 0.64f;
            }
        if (!hit) P[m++] = P[i];
    }
    NP = m;
    if (NP + n > MAX_P) return 0;
    for (int k = 0; k < n; k++) {
        Particle *p = new_particle(mat, x + lx[k], y + ly[k]);
        p->qx = lx[k]; p->qy = ly[k]; p->body = (int16_t)id;
        /* shade marks the rim (255) so bodies draw with an outline */
        int edge = r > 0 ? (lx[k] * lx[k] + ly[k] * ly[k] > (r - 1.1f) * (r - 1.1f))
                         : (lx[k] <= -(w - 1) * 0.5f || lx[k] >= (w - 1) * 0.5f ||
                            ly[k] <= -(h - 1) * 0.5f || ly[k] >= (h - 1) * 0.5f);
        p->shade = edge ? 255 : (uint8_t)(id * 53 % 200);
    }
    bodies[id].count = n; bodies[id].stiff = stiff;
    return 1;
}
int sim_add_box(float x, float y, int w, int h, int mat, float stiff) { return add_body(x, y, w, h, 0, mat, stiff); }
int sim_add_ball(float x, float y, float r, int mat, float stiff) { return add_body(x, y, 0, 0, r, mat, stiff); }
