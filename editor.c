#include <pspctrl.h>
#include <string.h>
#include <stdio.h>
#include "iriumxe.h"

#define ED_MAX_LINES 512
#define ED_MAX_COLS  120
#define ED_FILE_MAX  65536

static char lines[ED_MAX_LINES][ED_MAX_COLS];
static int nlines = 1, row = 0, col = 0, top = 0, dirty = 0, disc_armed = 0;
static int pick = 0;
static char file[MAX_PATH_LEN];
static char msg[96] = "";
static char raw[ED_FILE_MAX];
static char out[ED_FILE_MAX];

static const char charset[] =
    " !\"#$%&'()*+,-./0123456789:;<=>?@"
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`"
    "abcdefghijklmnopqrstuvwxyz{|}~";
#define NCHARS ((int)sizeof(charset) - 1)

static void ed_msg(const char *m)
{
    strncpy(msg, m, sizeof(msg) - 1);
    msg[sizeof(msg) - 1] = '\0';
}

static int linelen(int r) { return (int)strlen(lines[r]); }

static void clamp_col(void)
{
    if (col > linelen(row))
        col = linelen(row);
}

static void ensure_visible(void)
{
    if (row < top)
        top = row;
    if (row >= top + VISIBLE_ROWS)
        top = row - VISIBLE_ROWS + 1;
}

static void remove_line(int r)
{
    memmove(lines[r], lines[r + 1], (nlines - r - 1) * ED_MAX_COLS);
    nlines--;
}

static void insert_char(char c)
{
    int l = linelen(row);

    if (l >= ED_MAX_COLS - 1) {
        ed_msg("Line too long");
        return;
    }
    memmove(lines[row] + col + 1, lines[row] + col, l - col + 1);
    lines[row][col] = c;
    col++;
    dirty = 1;
}

static void backspace(void)
{
    if (col > 0) {
        int l = linelen(row);
        memmove(lines[row] + col - 1, lines[row] + col, l - col + 1);
        col--;
        dirty = 1;
    } else if (row > 0) {
        int pl = linelen(row - 1), l = linelen(row);

        if (pl + l >= ED_MAX_COLS - 1) {
            ed_msg("Line too long to join");
            return;
        }
        memcpy(lines[row - 1] + pl, lines[row], l + 1);
        remove_line(row);
        row--;
        col = pl;
        dirty = 1;
    }
}

static void newline(void)
{
    int i;

    if (nlines >= ED_MAX_LINES) {
        ed_msg("Too many lines");
        return;
    }
    for (i = nlines; i > row + 1; i--)
        memcpy(lines[i], lines[i - 1], ED_MAX_COLS);
    memcpy(lines[row + 1], lines[row] + col, linelen(row) - col + 1);
    lines[row][col] = '\0';
    nlines++;
    row++;
    col = 0;
    dirty = 1;
}

int editor_open(const char *path)
{
    char *s, *p;
    int n;

    strncpy(file, path, MAX_PATH_LEN - 1);
    file[MAX_PATH_LEN - 1] = '\0';
    nlines = 0;
    row = col = top = dirty = disc_armed = 0;

    n = fs_read_text(path, raw, sizeof(raw));
    if (n < 0) {
        raw[0] = '\0';
        ed_msg("New file");
    } else {
        ed_msg("Opened");
    }

    s = raw;
    while (*s && nlines < ED_MAX_LINES) {
        int len;

        p = strchr(s, '\n');
        len = p ? (int)(p - s) : (int)strlen(s);
        if (len > 0 && s[len - 1] == '\r')
            len--;
        if (len > ED_MAX_COLS - 1)
            len = ED_MAX_COLS - 1;
        memcpy(lines[nlines], s, len);
        lines[nlines][len] = '\0';
        nlines++;
        if (!p)
            break;
        s = p + 1;
    }
    if (nlines == 0) {
        lines[0][0] = '\0';
        nlines = 1;
    }
    return 0;
}

static int editor_save(void)
{
    int len = 0, i;

    for (i = 0; i < nlines; i++) {
        int l = linelen(i);
        if (len + l + 1 >= ED_FILE_MAX) {
            ed_msg("File too large to save");
            return -1;
        }
        memcpy(out + len, lines[i], l);
        len += l;
        out[len++] = '\n';
    }
    if (fs_write_text(file, out, len) < 0) {
        ed_msg("Save failed");
        return -1;
    }
    dirty = 0;
    ed_msg("Saved");
    return 0;
}

int editor_handle(unsigned int p)
{
    if (p & PSP_CTRL_UP)    { if (row > 0) { row--; clamp_col(); } }
    if (p & PSP_CTRL_DOWN)  { if (row < nlines - 1) { row++; clamp_col(); } }
    if (p & PSP_CTRL_LEFT)  {
        if (col > 0) col--;
        else if (row > 0) { row--; col = linelen(row); }
    }
    if (p & PSP_CTRL_RIGHT) {
        if (col < linelen(row)) col++;
        else if (row < nlines - 1) { row++; col = 0; }
    }
    if (p & PSP_CTRL_LTRIGGER) {
        pick = (pick + NCHARS - 1) % NCHARS;
        snprintf(msg, sizeof(msg), "Character: '%c'  (X inserts it)", charset[pick]);
    }
    if (p & PSP_CTRL_RTRIGGER) {
        pick = (pick + 1) % NCHARS;
        snprintf(msg, sizeof(msg), "Character: '%c'  (X inserts it)", charset[pick]);
    }
    if (p & PSP_CTRL_CROSS)    insert_char(charset[pick]);
    if (p & PSP_CTRL_SQUARE)   backspace();
    if (p & PSP_CTRL_TRIANGLE) newline();
    if (p & PSP_CTRL_SELECT)   editor_save();

    if (p & ~PSP_CTRL_CIRCLE)
        disc_armed = 0;
    if (p & PSP_CTRL_CIRCLE) {
        if (!dirty || disc_armed) {
            disc_armed = 0;
            return 1;
        }
        disc_armed = 1;
        ed_msg("Unsaved changes. O again to discard, SELECT to save");
    }

    clamp_col();
    ensure_visible();
    return 0;
}

void editor_draw(int frame)
{
    char disp[ED_MAX_COLS + 2];
    char hint[96];
    int r, i;
    int hs = col > 50 ? col - 50 : 0;   /* horizontal scroll so the cursor stays on screen */

    ui_header(file);
    for (r = 0; r < VISIBLE_ROWS; r++) {
        int len, off;

        i = top + r;
        if (i >= nlines) {
            ui_blank(r);
            continue;
        }
        len = linelen(i);
        off = hs < len ? hs : len;

        if (i == row && (frame / 20) % 2 == 0)
            snprintf(disp, sizeof(disp), "%.*s|%s", col - off, lines[i] + off, lines[i] + col);
        else
            snprintf(disp, sizeof(disp), "%s", lines[i] + off);
        ui_row(r, 0, disp);
    }
    ui_status(msg);
    snprintf(hint, sizeof(hint), "X type [%c] L/R pick SQ bksp TRI enter SEL save O exit",
             charset[pick]);
    ui_footer(hint);
}
