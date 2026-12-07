#ifndef GU_RENDER_H
#define GU_RENDER_H

#include <stdint.h>

/* Colours in ABGR order for the PSP GU. Palette: midnight violet set. */
#define RGBA8(r, g, b) (0xFF000000u | ((uint32_t)(b) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(r))
#define C_BG     RGBA8(0x2b, 0x19, 0x3d)   /* midnight violet */
#define C_BAR    RGBA8(0x2c, 0x36, 0x5e)   /* twilight indigo */
#define C_ACCENT RGBA8(0x90, 0x9c, 0xc2)   /* lavender grey   */
#define C_TEXT   RGBA8(0xfa, 0xf4, 0xd3)   /* cornsilk        */
#define C_SUB    RGBA8(0x48, 0x4d, 0x6d)   /* dusty grape     */

void rnd_init(void);
void rnd_begin(uint32_t clear_colour);
void rnd_end(void);
void rnd_rect(int x, int y, int w, int h, uint32_t c);
void rnd_round_rect(int x, int y, int w, int h, int r, uint32_t c);
void rnd_text(int x, int y, const char *s, uint32_t c);
void rnd_text_scaled(int x, int y, const char *s, int scale, uint32_t c);

#endif
