/* Shared 2D drawing helpers for the 640x360 ARGB framebuffer. */
#ifndef GFX_H
#define GFX_H
#include <stdint.h>
#include "game.h"
extern uint32_t *g_out;                                 /* current framebuffer */
uint32_t g_rgb(int r, int g, int b);
uint32_t g_mix(uint32_t a, uint32_t b, int t);          /* t: 0..256 */
void g_rect(int x0, int y0, int w, int h, uint32_t c, int a);   /* a: 0..256 */
void g_disc(int cx, int cy, int r, uint32_t c);
int  g_text_w(const char *s, int scale);
void g_text(int x, int y, const char *s, int scale, uint32_t c);
char *g_put_str(char *d, const char *s);
char *g_put_int(char *d, int v);
#endif
