/* Falling-sand engine: ~30 elements with heat, pressure, fire, explosives, electricity. */
#ifndef POWDER_H
#define POWDER_H
#include <stdint.h>

#define PW 320
#define PH 180

enum { E_NONE, E_WALL, E_SAND, E_SALT, E_GUNP, E_SNOW, E_STNE, E_WATR, E_BRIN, E_OIL, E_ACID,
       E_LAVA, E_MERC, E_NITR, E_GAS, E_STEM, E_SMKE, E_FIRE, E_PLSM, E_WOOD, E_COAL, E_ICE,
       E_GLAS, E_METL, E_PLNT, E_TNT, E_SPRK, E_CLNE, E_VOID, E_COUNT };
enum { K_NONE, K_SOLID, K_POWDER, K_LIQUID, K_GAS, K_ENERGY };
enum { G_DOWN, G_UP, G_LEFT, G_RIGHT, G_NONE };

typedef struct {
    const char *name;
    uint32_t col;
    uint8_t kind, dens, act, flam, cond, disp;
    int16_t temp0, ign;
    uint8_t life0;
} Elem;

typedef struct { uint8_t type, life, tmp, upd; int16_t temp; } Cell;

extern const Elem ELEM[E_COUNT];
extern Cell grid[PH][PW];
extern float pres[PH][PW];
extern int pw_count;              /* occupied cells after the last step */

void pw_clear(void);
void pw_step(int gravity);
void pw_set(int x, int y, int type);                     /* spawn with default properties */
void pw_brush(int type, int cx, int cy, int r, int density);   /* place into empty cells (walls/solids overwrite) */
void pw_line(int type, int x0, int y0, int x1, int y1, int r);
void pw_erase(int cx, int cy, int r);
void pw_heat(int cx, int cy, int r, int delta);
void pw_pressure(int cx, int cy, int r, float amount);
void pw_spark(int cx, int cy, int r);
void pw_explode(int cx, int cy, int r, float power);
#endif
