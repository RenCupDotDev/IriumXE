#include <pspkernel.h>
#include <psptypes.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "iriumxe.h"

static int cmp_entry(const entry_t *a, const entry_t *b)
{
    if (a->is_dir != b->is_dir)
        return b->is_dir - a->is_dir;      /* folders first */
    return strcasecmp(a->name, b->name);
}

static void sort_entries(listing_t *l)
{
    int i, j;
    for (i = 1; i < l->count; i++) {
        entry_t t = l->entries[i];
        j = i - 1;
        while (j >= 0 && cmp_entry(&l->entries[j], &t) > 0) {
            l->entries[j + 1] = l->entries[j];
            j--;
        }
        l->entries[j + 1] = t;
    }
}

int fs_join(char *dst, const char *dir, const char *name)
{
    size_t len = strlen(dir);

    if (len + strlen(name) + 2 > MAX_PATH_LEN)
        return -1;

    strcpy(dst, dir);
    if (len > 0 && dst[len - 1] != '/')
        strcat(dst, "/");
    strcat(dst, name);
    return 0;
}

/* "ms0:/PSP/GAME" -> "ms0:/PSP" -> "ms0:/" ; stops at the root. */
int fs_parent(char *path)
{
    char *slash = strrchr(path, '/');

    if (!slash)
        return -1;
    if (slash == path + 4) {               /* parent is the root "ms0:/" */
        if (strcmp(path, "ms0:/") == 0)
            return -1;
        path[5] = '\0';
        return 0;
    }
    *slash = '\0';
    return 0;
}

int fs_exists(const char *path)
{
    SceIoStat st;
    return sceIoGetstat(path, &st) >= 0;
}

int fs_list(listing_t *l)
{
    SceUID dfd;
    SceIoDirent dir;
    int n = 0;

    l->count = 0;
    dfd = sceIoDopen(l->path);
    if (dfd < 0)
        return -1;

    memset(&dir, 0, sizeof(dir));
    while (n < MAX_ENTRIES && sceIoDread(dfd, &dir) > 0) {
        if (strcmp(dir.d_name, ".") == 0 || strcmp(dir.d_name, "..") == 0) {
            memset(&dir, 0, sizeof(dir));
            continue;
        }
        strncpy(l->entries[n].name, dir.d_name, MAX_NAME - 1);
        l->entries[n].name[MAX_NAME - 1] = '\0';
        l->entries[n].is_dir = FIO_S_ISDIR(dir.d_stat.st_mode);
        l->entries[n].size = (int)dir.d_stat.st_size;
        n++;
        memset(&dir, 0, sizeof(dir));
    }
    sceIoDclose(dfd);

    l->count = n;
    sort_entries(l);
    if (l->cursor >= n)
        l->cursor = n > 0 ? n - 1 : 0;
    return n;
}

int fs_read_text(const char *path, char *buf, int max)
{
    SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0777);
    int n;

    if (fd < 0)
        return -1;
    n = sceIoRead(fd, buf, max - 1);
    sceIoClose(fd);
    if (n < 0)
        return -1;
    buf[n] = '\0';
    return n;
}

int fs_write_text(const char *path, const char *buf, int len)
{
    SceUID fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    int n;

    if (fd < 0)
        return -1;
    n = sceIoWrite(fd, buf, len);
    sceIoClose(fd);
    return n == len ? 0 : -1;
}

/* Copies one file in chunks. Returns 0 on success, negative on failure. */
int fs_copy(const char *src, const char *dst)
{
    static char buf[8192];
    SceUID in, out;
    int r = 0, rc = 0;

    in = sceIoOpen(src, PSP_O_RDONLY, 0777);
    if (in < 0)
        return -1;
    out = sceIoOpen(dst, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (out < 0) {
        sceIoClose(in);
        return -2;
    }
    while ((r = sceIoRead(in, buf, sizeof(buf))) > 0) {
        if (sceIoWrite(out, buf, r) != r) {
            rc = -3;
            break;
        }
    }
    if (r < 0)
        rc = -4;
    sceIoClose(in);
    sceIoClose(out);
    return rc;
}

int fs_delete(const char *path, int is_dir)
{
    return is_dir ? sceIoRmdir(path) : sceIoRemove(path);
}

int fs_mkdir(const char *path)
{
    return sceIoMkdir(path, 0777);
}

void fs_size_str(int size, char *out, int max)
{
    if (size < 1024)
        snprintf(out, max, "%d B", size);
    else if (size < 1024 * 1024)
        snprintf(out, max, "%d.%d KB", size / 1024, (size % 1024) * 10 / 1024);
    else
        snprintf(out, max, "%d.%d MB", size / (1024 * 1024),
                 (size % (1024 * 1024)) * 10 / (1024 * 1024));
}

void fs_log(const char *msg)
{
    SceUID fd = sceIoOpen(PATH_LOG, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
    if (fd < 0)
        return;
    sceIoWrite(fd, msg, strlen(msg));
    sceIoWrite(fd, "\n", 1);
    sceIoClose(fd);
}

int fs_rename(const char *src, const char *dst)
{
    return sceIoRename(src, dst);
}
