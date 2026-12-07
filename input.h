#ifndef INPUT_H
#define INPUT_H

#include "iriumxe.h"

/* Single-line text prompt, using the same L/R character picker as the editor. */
typedef struct {
    char title[64];
    char buf[MAX_NAME];
    int  len;
    int  pick;
} prompt_t;

void prompt_start(prompt_t *p, const char *title, const char *init);
int  prompt_handle(prompt_t *p, unsigned int pressed);   /* 0 editing, 1 accept, 2 cancel */
char prompt_current_char(const prompt_t *p);

#endif
