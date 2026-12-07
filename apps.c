#include <pspkernel.h>
#include <psploadexec.h>
#include <string.h>
#include <stdio.h>
#include "iriumxe.h"

int apps_scan(entry_t *list, int max)
{
    static listing_t l;
    int n = 0, i;

    memset(&l, 0, sizeof(l));
    strcpy(l.path, PATH_GAMES);
    if (fs_list(&l) < 0)
        return 0;

    for (i = 0; i < l.count && n < max; i++) {
        char eboot[MAX_PATH_LEN];

        if (!l.entries[i].is_dir)
            continue;
        if (fs_join(eboot, PATH_GAMES, l.entries[i].name) < 0)
            continue;
        strncat(eboot, "/EBOOT.PBP", MAX_PATH_LEN - strlen(eboot) - 1);
        if (!fs_exists(eboot))
            continue;
        list[n++] = l.entries[i];
    }
    return n;
}

/*
 * Returns only on failure. The error code is written to IriumXE.log.
 */
int apps_launch(const char *eboot_path)
{
    struct SceKernelLoadExecParam param;
    char path[MAX_PATH_LEN];
    char msg[MAX_PATH_LEN + 64];
    int rc;

    strncpy(path, eboot_path, MAX_PATH_LEN - 1);
    path[MAX_PATH_LEN - 1] = '\0';

    if (!fs_exists(path)) {
        snprintf(msg, sizeof(msg), "Not found: %s", path);
        fs_log(msg);
        return -1;
    }

    memset(&param, 0, sizeof(param));
    param.size = sizeof(param);
    param.args = strlen(path) + 1;
    param.argp = path;
    param.key  = NULL;

    rc = sceKernelLoadExec(path, &param);

    snprintf(msg, sizeof(msg), "LoadExec failed (0x%08X): %s", rc, path);
    fs_log(msg);
    return rc;
}
