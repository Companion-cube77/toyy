/* Tools, scenes, menu and drawing. Platform independent. */
#ifndef GAME_H
#define GAME_H
#include "sim.h"

#define SCREEN_W 640
#define SCREEN_H 360

enum { B_A, B_B, B_X, B_Y, B_L1, B_R1, B_L2, B_R2, B_SELECT, B_START, B_MENU,
       B_UP, B_DOWN, B_LEFT, B_RIGHT, B_COUNT };

typedef struct {
    uint32_t held;           /* bit per B_* */
    float lx, ly, rx, ry;    /* sticks, -1..1 */
    int raw_button;          /* last joystick button number, -1 if none yet */
} Input;

void game_init(void);
int  game_frame(const Input *in, float fps);   /* returns 0 to quit */
void game_draw(uint32_t *fb);                  /* SCREEN_W x SCREEN_H, ARGB */
void game_load_scene(int n);
void game_set_mode(int mode);                  /* 0 = powder, 1 = physics sandbox */
void pwui_init(void);
void pwui_enter(void);
int  pwui_frame(const Input *in, float fps);
void pwui_draw(uint32_t *fb);
#endif
