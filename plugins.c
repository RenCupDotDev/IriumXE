#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "iriumxe.h"

/* Trim leading/trailing spaces and CR/LF in place. */
static char *trim(char *s)
{
    char *end;

    while (*s == ' ' || *s == '\t')
        s++;

    end = s + strlen(s);
    while (end > s && (end[-1] == ' ' || end[-1] == '\t' ||
                       end[-1] == '\r' || end[-1] == '\n'))
        *--end = '\0';

    return s;
}

/*
 * Format per line: "runlevel, path, switch"
 * Enabled when switch is one of: 1, on, true, enabled. Anything else disables.
 */
int plugins_load(plugin_t *list, int max)
{
    static char buf[16384];
    char *line, *next;
    int n = 0;

    if (fs_read_text(PATH_PLUGINS, buf, sizeof(buf)) < 0)
        return 0;

    line = buf;
    while (line && *line && n < max) {
        char *f1, *f2, *f3;

        next = strchr(line, '\n');
        if (next)
            *next++ = '\0';

        line = trim(line);
        if (*line == '\0' || *line == '#') {
            line = next;
            continue;
        }

        f1 = line;
        f2 = strchr(f1, ',');
        if (!f2) { line = next; continue; }
        *f2++ = '\0';

        f3 = strchr(f2, ',');
        if (!f3) { line = next; continue; }
        *f3++ = '\0';

        strncpy(list[n].runlevel, trim(f1), sizeof(list[n].runlevel) - 1);
        list[n].runlevel[sizeof(list[n].runlevel) - 1] = '\0';

        strncpy(list[n].path, trim(f2), MAX_PATH_LEN - 1);
        list[n].path[MAX_PATH_LEN - 1] = '\0';

        {
            char *sw = trim(f3);
            list[n].enabled = (strcmp(sw, "1") == 0 ||
                               strcasecmp(sw, "on") == 0 ||
                               strcasecmp(sw, "true") == 0 ||
                               strcasecmp(sw, "enabled") == 0);
        }

        n++;
        line = next;
    }

    return n;
}

int plugins_save(const plugin_t *list, int count)
{
    static char out[16384];
    int len = 0;
    int i;

    for (i = 0; i < count; i++) {
        int w = snprintf(out + len, sizeof(out) - len, "%s, %s, %s\n",
                         list[i].runlevel, list[i].path,
                         list[i].enabled ? "on" : "off");
        if (w < 0 || len + w >= (int)sizeof(out))
            return -1;
        len += w;
    }

    /* Keep a backup of the previous file so a bad write can be reverted. */
    if (fs_exists(PATH_PLUGINS)) {
        static char old[16384];
        int n = fs_read_text(PATH_PLUGINS, old, sizeof(old));
        if (n > 0)
            fs_write_text("ms0:/seplugins/PLUGINS.BAK", old, n);
    }

    return fs_write_text(PATH_PLUGINS, out, len);
}
