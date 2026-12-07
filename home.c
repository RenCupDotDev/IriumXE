#include <string.h>
#include <stdio.h>
#include "iriumxe.h"
#include "gu.h"
#include "icons.h"

#define BAR_X   20
#define BAR_Y   229
#define BAR_W   440
#define BAR_H   27
#define SLOT_W  (BAR_W / HOME_ITEMS)
#define ICON_PX 20
#define CIRCLE_R 12

static const uint32_t *icon_src[HOME_ITEMS] = {
    icon_folder, icon_apps, icon_plugins, icon_settings
};

/* Centre x of each slot in the bottom bar (evenly spaced). */
int home_slot_x(int i)
{
    return BAR_X + SLOT_W * i + SLOT_W / 2;
}

static void text_c(int cx, int y, const char *s, int scale, uint32_t c)
{
    int w = (int)strlen(s) * 8 * scale;
    rnd_text_scaled(cx - w / 2, y, s, scale, c);
}

/* Draws an icon by sampling its 32x32 alpha into ICON_PX x ICON_PX.
 * Each horizontal run of opaque pixels becomes one rectangle. */
static void draw_icon(int cx, int cy, const uint32_t *src, uint32_t colour)
{
    int x0 = cx - ICON_PX / 2, y0 = cy - ICON_PX / 2;
    int dx, dy;

    for (dy = 0; dy < ICON_PX; dy++) {
        int sy = dy * ICON_SIZE / ICON_PX;
        dx = 0;
        while (dx < ICON_PX) {
            int start = dx;
            while (dx < ICON_PX &&
                   ((src[sy * ICON_SIZE + dx * ICON_SIZE / ICON_PX] >> 24) & 0xFF) > 127)
                dx++;
            if (dx > start)
                rnd_rect(x0 + start, y0 + dy, dx - start, 1, colour);
            else
                dx++;
        }
    }
}

void home_draw(float sel_x, int sel)
{
    static const char *desc[] = {
        "IriumXE is a modern Recovery Menu for the",
        "Sony PlayStation Portable Series, with a",
        "modern UI, Full-Fledged File Manager, Plugin",
        "Manager and EBOOT Executor"
    };
    int i, cy = BAR_Y + BAR_H / 2;

    /* Close button, top right */
    rnd_round_rect(434, 18, 30, 30, 15, C_SUB);
    text_c(449, 29, "X", 1, C_TEXT);

    /* Title block */
    text_c(240, 44, "IriumXE", 3, C_TEXT);
    text_c(240, 82, "Your Menu, Reimagined", 2, C_ACCENT);
    for (i = 0; i < 4; i++)
        text_c(240, 112 + i * 11, desc[i], 1, C_TEXT);
    text_c(240, 166, "IriumXE is, and always will be, free.", 1, C_SUB);

    /* Bottom bar */
    rnd_round_rect(BAR_X, BAR_Y, BAR_W, BAR_H, BAR_H / 2, C_BAR);

    /* Sliding selection circle */
    rnd_round_rect((int)(sel_x + 0.5f) - CIRCLE_R, cy - CIRCLE_R,
                   CIRCLE_R * 2, CIRCLE_R * 2, CIRCLE_R, C_ACCENT);

    for (i = 0; i < HOME_ITEMS; i++)
        draw_icon(home_slot_x(i), cy, icon_src[i], i == sel ? C_BG : C_TEXT);
}
