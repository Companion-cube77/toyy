/* SplashBox simulation: particle fluids, sand, rigid and soft bodies, walls. */
#ifndef SIM_H
#define SIM_H
#include <stdint.h>
#include <stddef.h>

#define WORLD_W 128          /* one unit = one particle spacing */
#define WORLD_H 72
#define MAX_P 6000
#define MAX_BODIES 96
#define SUBSTEPS_MAX 3
extern int sim_substeps;            /* 2 or 3; use sim_set_substeps to change */
void sim_set_substeps(int n);

enum { M_WATER, M_OIL, M_SLIME, M_SAND, M_WOOD, M_METAL, M_JELLY, M_COUNT };
#define IS_FLUID(m) ((m) <= M_SLIME)
#define IS_BODY(m)  ((m) >= M_WOOD)

typedef struct {
    float x, y, ox, oy;      /* position now and one substep ago */
    float qx, qy;            /* rest offset inside a body */
    uint8_t mat, shade;
    int16_t body;            /* -1 = free particle */
} Particle;

typedef struct { int count; float stiff; } Body;

typedef struct {
    int mode;                /* 0 none, 1 grab, 2 blast */
    float x, y, vx, vy, r;   /* vx/vy: cursor motion per substep */
} Force;

extern Particle *P;
extern int NP;
extern uint8_t wall[WORLD_H][WORLD_W];
extern int walls_dirty;

/* Runs fn(i) for i in [0,n); supplied by the platform layer (may be threaded). */
typedef void (*JobFn)(int i);
void par_for(JobFn fn, int n);
void par_init(int threads);   /* par.c: total threads including the caller */
void par_shutdown(void);

void sim_clear(void);
void sim_step(float gx, float gy, const Force *f);   /* advances 1/60 s */
int  sim_pour(int mat, float x, float y, float r, int max);
void sim_wall(float x0, float y0, float x1, float y1, float r, int on);
void sim_erase(float x, float y, float r);
int  sim_add_box(float x, float y, int w, int h, int mat, float stiff);
int  sim_add_ball(float x, float y, float r, int mat, float stiff);
float frand(void);
#endif
