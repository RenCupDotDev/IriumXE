#include <pspctrl.h>
#include <string.h>
#include "input.h"

/* Characters allowed in file names. */
static const char fchars[] =
    " abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.()[]+=,";
#define NF ((int)sizeof(fchars) - 1)

void prompt_start(prompt_t *p, const char *title, const char *init)
{
    strncpy(p->title, title, sizeof(p->title) - 1);
    p->title[sizeof(p->title) - 1] = '\0';
    strncpy(p->buf, init, MAX_NAME - 1);
    p->buf[MAX_NAME - 1] = '\0';
    p->len = (int)strlen(p->buf);
    p->pick = 0;
}

int prompt_handle(prompt_t *p, unsigned int pr)
{
    if (pr & PSP_CTRL_LTRIGGER)
        p->pick = (p->pick + NF - 1) % NF;
    if (pr & PSP_CTRL_RTRIGGER)
        p->pick = (p->pick + 1) % NF;
    if ((pr & PSP_CTRL_CROSS) && p->len < MAX_NAME - 2) {
        p->buf[p->len++] = fchars[p->pick];
        p->buf[p->len] = '\0';
    }
    if ((pr & PSP_CTRL_SQUARE) && p->len > 0) {
        p->buf[--p->len] = '\0';
    }
    if (pr & PSP_CTRL_TRIANGLE)
        return 1;
    if (pr & PSP_CTRL_CIRCLE)
        return 2;
    return 0;
}

char prompt_current_char(const prompt_t *p)
{
    return fchars[p->pick];
}
