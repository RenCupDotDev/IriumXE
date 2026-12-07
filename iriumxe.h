#ifndef IRIUMXE_H
#define IRIUMXE_H

#include <pspctrl.h>

#define MAX_ENTRIES   256
#define MAX_NAME      256
#define MAX_PATH_LEN  512
#define VISIBLE_ROWS  26

#define PATH_ROOT     "ms0:/"
#define PATH_PLUGINS  "ms0:/seplugins/PLUGINS.TXT"
#define PATH_GAMES    "ms0:/PSP/GAME"
#define PATH_LOG      "ms0:/IriumXE.log"

typedef struct {
    char name[MAX_NAME];
    int  is_dir;
    int  size;
} entry_t;

typedef struct {
    char path[MAX_PATH_LEN];
    entry_t entries[MAX_ENTRIES];
    int count;
    int cursor;
    int top;
} listing_t;

typedef struct {
    char runlevel[32];
    char path[MAX_PATH_LEN];
    int  enabled;
} plugin_t;

/* ui.c (GU renderer) */
void ui_init(void);
void ui_begin(void);
void ui_end(void);
void ui_clear_all(void);
void ui_header(const char *title);
void ui_footer(const char *hint);
void ui_row(int row, int selected, const char *text);
void ui_blank(int row);
void ui_status(const char *msg);

/* fs.c */
int  fs_list(listing_t *l);
int  fs_join(char *dst, const char *dir, const char *name);
int  fs_parent(char *path);
int  fs_exists(const char *path);
int  fs_read_text(const char *path, char *buf, int max);
int  fs_write_text(const char *path, const char *buf, int len);
int  fs_copy(const char *src, const char *dst);
int  fs_rename(const char *src, const char *dst);
int  fs_delete(const char *path, int is_dir);
int  fs_mkdir(const char *path);
void fs_size_str(int size, char *out, int max);
void fs_log(const char *msg);

/* plugins.c */
int  plugins_load(plugin_t *list, int max);
int  plugins_save(const plugin_t *list, int count);

/* apps.c */
int  apps_scan(entry_t *list, int max);
int  apps_launch(const char *eboot_path);

/* home.c */
#define HOME_ITEMS 4
int  home_slot_x(int i);
void home_draw(float sel_x, int sel);

/* editor.c */
int  editor_open(const char *path);
int  editor_handle(unsigned int pressed);
void editor_draw(int frame);

#endif
