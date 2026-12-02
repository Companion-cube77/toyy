#include "gfx.h"
#include "font.h"

uint32_t *g_out;

uint32_t g_rgb(int r, int g, int b) {
    r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
    return 0xff000000u | (uint32_t)r << 16 | (uint32_t)g << 8 | (uint32_t)b;
}
uint32_t g_mix(uint32_t a, uint32_t b, int t) {
    uint32_t rb = ((a & 0xff00ff) * (256 - t) + (b & 0xff00ff) * t) >> 8;
    uint32_t g = ((a & 0x00ff00) * (256 - t) + (b & 0x00ff00) * t) >> 8;
    return 0xff000000u | (rb & 0xff00ff) | (g & 0x00ff00);
}
void g_disc(int cx, int cy, int r, uint32_t c) {
    for (int j = -r; j <= r; j++) {
        int y = cy + j; if (y < 0 || y >= SCREEN_H) continue;
        for (int i = -r; i <= r; i++) {
            int x = cx + i; if (x < 0 || x >= SCREEN_W || i * i + j * j > r * r + r / 2) continue;
            g_out[y * SCREEN_W + x] = c;
        }
    }
}
void g_rect(int x0, int y0, int w, int h, uint32_t c, int a) {
    for (int y = y0 < 0 ? 0 : y0; y < y0 + h && y < SCREEN_H; y++)
        for (int x = x0 < 0 ? 0 : x0; x < x0 + w && x < SCREEN_W; x++)
            g_out[y * SCREEN_W + x] = g_mix(g_out[y * SCREEN_W + x], c, a);
}
int g_text_w(const char *s, int sc) { int n = 0; while (s[n]) n++; return n * 6 * sc - sc; }
void g_text(int x, int y, const char *s, int sc, uint32_t c) {
    for (; *s; s++, x += 6 * sc) {
        const uint8_t *g = glyph(*s);
        for (int j = 0; j < 7; j++)
            for (int i = 0; i < 5; i++)
                if (g[j] >> (4 - i) & 1)
                    for (int v = 0; v < sc; v++)
                        for (int u = 0; u < sc; u++) {
                            int px = x + i * sc + u, py = y + j * sc + v;
                            if (px >= 0 && py >= 0 && px < SCREEN_W - 1 && py < SCREEN_H - 1) g_out[py * SCREEN_W + px] = c;
                        }
    }
}
char *g_put_str(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; return d; }
char *g_put_int(char *d, int v) {
    char t[12]; int n = 0;
    if (v < 0) { *d++ = '-'; v = -v; }
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (n) *d++ = t[--n];
    *d = 0; return d;
}
