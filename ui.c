#include <stdio.h>
#include <string.h>
#include "iriumxe.h"
#include "gu.h"

#define COLS        56      /* 56 * 8 = 448 px of text area */
#define X0          16
#define ROW_H       8
#define ROW_TOP     3       /* first list row */
#define ROW_STATUS  30
#define ROW_FOOTER  32

static int row_y(int row) { return 8 + row * ROW_H; }

void ui_init(void)      { rnd_init(); }
void ui_clear_all(void) { /* the GU frame is cleared every frame in ui_begin */ }

void ui_begin(void)
{
    rnd_begin(C_BG);
    /* Frame: 2 px lavender border, inset 2 px */
    rnd_rect(2, 2, 472, 2, C_ACCENT);
    rnd_rect(2, 268, 472, 2, C_ACCENT);
    rnd_rect(2, 2, 2, 268, C_ACCENT);
    rnd_rect(476, 2, 2, 268, C_ACCENT);
}

void ui_end(void) { rnd_end(); }

static void put(int row, const char *text, uint32_t c)
{
    char b[COLS + 1];

    strncpy(b, text, COLS);
    b[COLS] = '\0';
    rnd_text(X0, row_y(row), b, c);
}

void ui_header(const char *title)
{
    char b[COLS + 1];

    snprintf(b, sizeof(b), "IriumXE  %s", title);
    put(0, b, C_ACCENT);
    rnd_rect(X0, row_y(1) + 2, COLS * ROW_H, 1, C_SUB);
}

void ui_row(int row, int selected, const char *text)
{
    int y = row_y(ROW_TOP + row);

    if (selected) {
        rnd_round_rect(X0 - 6, y, COLS * ROW_H + 12, ROW_H, 2, C_ACCENT);
        put(ROW_TOP + row, text, C_BG);
    } else {
        put(ROW_TOP + row, text, C_TEXT);
    }
}

void ui_blank(int row) { (void)row; }

void ui_status(const char *msg)
{
    put(ROW_STATUS, msg, C_ACCENT);
}

void ui_footer(const char *hint)
{
    rnd_rect(0, row_y(ROW_FOOTER), 480, ROW_H, C_BAR);
    put(ROW_FOOTER, hint, C_TEXT);
}
