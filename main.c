#include <pspkernel.h>
#include <pspctrl.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include "iriumxe.h"
#include "input.h"

PSP_MODULE_INFO("IriumXE", 0, 0, 3);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER);

typedef enum {
    S_HOME, S_MENU, S_FILES, S_PLUGINS, S_APPS, S_EDITOR,
    S_ACTIONS, S_CONFIRM, S_PROMPT, S_INFO
} screen_t;

typedef enum { P_RENAME, P_NEWFILE, P_NEWDIR } prompt_kind_t;

#define ACT_N 10

static screen_t scr = S_HOME;
static int home_sel;
static float sel_x = 75.0f;
static int reveal;                        /* rows revealed by the entry animation */
static char status[96] = "Ready";

static int menu_cur;

static listing_t files;
static char clip[MAX_PATH_LEN];
static int clip_set, clip_move;

static char target[MAX_PATH_LEN], target_name[MAX_NAME];
static int target_is_dir, target_size;
static int act_cur, confirm_cur;

static prompt_t prompt;
static prompt_kind_t prompt_kind;
static char info[4][160];

static plugin_t plugins[64];
static int nplug, plug_cur, plug_top, plugins_dirty, discard_armed;

static entry_t apps[64];
static int napps, app_cur, app_top;

static const char *menu_items[] = {
    "File manager",
    "Plugin manager (ARK-4 / ARK-5)",
    "App launcher (EBOOT.PBP)",
    "Exit"
};
#define MENU_N ((int)(sizeof(menu_items) / sizeof(menu_items[0])))

static const char *act_items[ACT_N] = {
    "Open / Edit", "Copy", "Move", "Rename", "Delete",
    "New file", "New folder", "Properties", "Paste here", "Cancel"
};

/* ---------- helpers ---------- */

static void set_status(const char *m)
{
    strncpy(status, m, sizeof(status) - 1);
    status[sizeof(status) - 1] = '\0';
}

static void clamp_top(int cur, int *top)
{
    if (cur < *top)
        *top = cur;
    if (cur >= *top + VISIBLE_ROWS)
        *top = cur - VISIBLE_ROWS + 1;
    if (*top < 0)
        *top = 0;
}

static void move_cursor(int *cur, int *top, int count, int dir)
{
    if (count <= 0)
        return;
    *cur += dir;
    if (*cur < 0)
        *cur = 0;
    if (*cur >= count)
        *cur = count - 1;
    clamp_top(*cur, top);
}

static void enter(screen_t s)
{
    scr = s;
    reveal = 0;
    ui_clear_all();
}

static void open_dir(const char *path)
{
    strncpy(files.path, path, MAX_PATH_LEN - 1);
    files.path[MAX_PATH_LEN - 1] = '\0';
    files.cursor = 0;
    files.top = 0;
    fs_list(&files);
}

static void refresh_files(void)
{
    int c = files.cursor;

    open_dir(files.path);
    files.cursor = c < files.count ? c : (files.count ? files.count - 1 : 0);
    clamp_top(files.cursor, &files.top);
}

static void start_prompt(prompt_kind_t k, const char *title, const char *init)
{
    prompt_kind = k;
    prompt_start(&prompt, title, init);
    enter(S_PROMPT);
}

/* ---------- drawing ---------- */

static void draw_menu(void)
{
    int i;

    ui_header("Home");
    for (i = 0; i < MENU_N; i++) {
        if (i < reveal)
            ui_row(i, i == menu_cur, menu_items[i]);
        else
            ui_blank(i);
    }
    ui_status(status);
    ui_footer("X select  UP/DOWN move  START exit");
}

static void draw_files(void)
{
    char line[MAX_NAME + 32], sz[16], nm[48];
    int r, i;

    ui_header(files.path);
    for (r = 0; r < VISIBLE_ROWS; r++) {
        i = files.top + r;
        if (i >= files.count || r >= reveal) {
            ui_blank(r);
            continue;
        }
        fs_size_str(files.entries[i].size, sz, sizeof(sz));
        snprintf(nm, sizeof(nm), "%.40s%s", files.entries[i].name,
                 files.entries[i].is_dir ? "/" : "");
        snprintf(line, sizeof(line), "%-42s %8s", nm,
                 files.entries[i].is_dir ? "<DIR>" : sz);
        ui_row(r, i == files.cursor, line);
    }
    ui_status(status);
    ui_footer("X open/edit  O up  TRI actions  SEL paste  START menu");
}

static void draw_plugins(void)
{
    char line[MAX_PATH_LEN + 16];
    int r, i;

    ui_header("Plugin manager - ms0:/seplugins/PLUGINS.TXT");
    for (r = 0; r < VISIBLE_ROWS; r++) {
        i = plug_top + r;
        if (i >= nplug || r >= reveal) {
            ui_blank(r);
            continue;
        }
        snprintf(line, sizeof(line), "[%s] %s",
                 plugins[i].enabled ? "ON " : "OFF", plugins[i].path);
        ui_row(r, i == plug_cur, line);
    }
    ui_status(status);
    ui_footer("X toggle  SQ save  O back (O twice if unsaved)");
}

static void draw_apps(void)
{
    int r, i;

    ui_header("App launcher - ms0:/PSP/GAME");
    for (r = 0; r < VISIBLE_ROWS; r++) {
        i = app_top + r;
        if (i >= napps || r >= reveal) {
            ui_blank(r);
            continue;
        }
        ui_row(r, i == app_cur, apps[i].name);
    }
    ui_status(status);
    ui_footer("X launch  O back");
}

static void draw_actions(void)
{
    char title[80];
    int i;

    snprintf(title, sizeof(title), "Actions for %.40s", target_name);
    ui_header(title);
    for (i = 0; i < ACT_N; i++) {
        if (i < reveal)
            ui_row(i + 2, i == act_cur, act_items[i]);
        else
            ui_blank(i + 2);
    }
    ui_status(status);
    ui_footer("X choose  O cancel  UP/DOWN move");
}

static void draw_confirm(void)
{
    char m[96];

    ui_header("Confirm delete");
    snprintf(m, sizeof(m), "Delete %.60s ?", target_name);
    ui_row(2, 0, m);
    ui_row(4, confirm_cur == 0, "Yes");
    ui_row(5, confirm_cur == 1, "No");
    ui_status(status);
    ui_footer("UP/DOWN choose  X ok  O cancel");
}

static void draw_prompt(void)
{
    char line[MAX_NAME + 8], hint[80];

    ui_header(prompt.title);
    snprintf(line, sizeof(line), "> %s_", prompt.buf);
    ui_row(2, 1, line);
    snprintf(hint, sizeof(hint), "Char [%c]  L/R pick  X add  SQ back  TRI ok",
             prompt_current_char(&prompt));
    ui_row(4, 0, hint);
    ui_status(status);
    ui_footer("TRI confirm  O cancel");
}

static void draw_info(void)
{
    int i;

    ui_header("Properties");
    for (i = 0; i < 4; i++)
        ui_row(i + 2, 0, info[i]);
    ui_status(status);
    ui_footer("X or O close");
}

static void draw_current(int frame)
{
    switch (scr) {
    case S_HOME:    home_draw(sel_x, home_sel); break;
    case S_MENU:    draw_menu();          break;
    case S_FILES:   draw_files();         break;
    case S_PLUGINS: draw_plugins();       break;
    case S_APPS:    draw_apps();          break;
    case S_EDITOR:  editor_draw(frame);   break;
    case S_ACTIONS: draw_actions();       break;
    case S_CONFIRM: draw_confirm();       break;
    case S_PROMPT:  draw_prompt();        break;
    case S_INFO:    draw_info();          break;
    }
}

/* ---------- file operations ---------- */

static void open_actions(void)
{
    entry_t *e = &files.entries[files.cursor];

    fs_join(target, files.path, e->name);
    strncpy(target_name, e->name, MAX_NAME - 1);
    target_name[MAX_NAME - 1] = '\0';
    target_is_dir = e->is_dir;
    target_size = e->size;
    act_cur = 0;
    enter(S_ACTIONS);
}

static void mark_for_paste(int move)
{
    char m[128];

    if (target_is_dir && !move) {
        set_status("Folders can't be copied yet, use Move");
        return;
    }
    strncpy(clip, target, MAX_PATH_LEN - 1);
    clip[MAX_PATH_LEN - 1] = '\0';
    clip_set = 1;
    clip_move = move;
    snprintf(m, sizeof(m), "%s marked: %.40s. Open a folder, then Paste here",
             move ? "Move" : "Copy", target_name);
    set_status(m);
}

static void paste_here(void)
{
    char dst[MAX_PATH_LEN], m[128];
    const char *name;
    int rc;

    if (!clip_set) {
        set_status("Nothing marked: use Copy or Move first");
        return;
    }
    name = strrchr(clip, '/');
    name = name ? name + 1 : clip;
    fs_join(dst, files.path, name);

    if (fs_exists(dst)) {
        set_status("Already exists here");
        return;
    }
    if (clip_move) {
        rc = fs_rename(clip, dst);
        if (rc < 0) {                       /* fall back to copy + delete */
            rc = fs_copy(clip, dst);
            if (rc == 0)
                rc = fs_delete(clip, 0);
        }
    } else {
        rc = fs_copy(clip, dst);
    }

    if (rc == 0) {
        if (clip_move)
            clip_set = 0;
        snprintf(m, sizeof(m), "Done: %.40s", name);
        set_status(m);
        refresh_files();
    } else {
        snprintf(m, sizeof(m), "Failed (%d)", rc);
        set_status(m);
    }
}

static void do_action(int i)
{
    char sz[16];

    switch (i) {
    case 0:                                   /* Open / Edit */
        if (target_is_dir) {
            open_dir(target);
            enter(S_FILES);
        } else {
            editor_open(target);
            enter(S_EDITOR);
        }
        break;
    case 1: mark_for_paste(0); enter(S_FILES); break;
    case 2: mark_for_paste(1); enter(S_FILES); break;
    case 3: start_prompt(P_RENAME, "Rename", target_name); break;
    case 4: confirm_cur = 1; enter(S_CONFIRM); break;
    case 5: start_prompt(P_NEWFILE, "New file name", ""); break;
    case 6: start_prompt(P_NEWDIR, "New folder name", ""); break;
    case 7:                                   /* Properties */
        snprintf(info[0], sizeof(info[0]), "Name: %s", target_name);
        snprintf(info[1], sizeof(info[1]), "Path: %s", target);
        snprintf(info[2], sizeof(info[2]), "Type: %s", target_is_dir ? "Folder" : "File");
        fs_size_str(target_size, sz, sizeof(sz));
        snprintf(info[3], sizeof(info[3]), "Size: %s", target_is_dir ? "-" : sz);
        enter(S_INFO);
        break;
    case 8: paste_here(); enter(S_FILES); break;
    case 9: enter(S_FILES); break;
    }
}

static void finish_prompt(void)
{
    char dst[MAX_PATH_LEN], m[128];
    int rc = 0;

    if (prompt.len == 0) {
        set_status("Name is empty");
        enter(S_FILES);
        return;
    }
    fs_join(dst, files.path, prompt.buf);

    switch (prompt_kind) {
    case P_RENAME:
        if (fs_exists(dst)) {
            set_status("Name already used here");
        } else {
            rc = fs_rename(target, dst);
            if (rc == 0)
                snprintf(m, sizeof(m), "Renamed to %.40s", prompt.buf);
            else
                snprintf(m, sizeof(m), "Rename failed (%d)", rc);
            set_status(m);
        }
        break;
    case P_NEWFILE:
        if (fs_exists(dst)) {
            set_status("Already exists here");
        } else if (fs_write_text(dst, "", 0) == 0) {
            editor_open(dst);
            enter(S_EDITOR);
            return;
        } else {
            set_status("Couldn't create file");
        }
        break;
    case P_NEWDIR:
        if (fs_exists(dst)) {
            set_status("Already exists here");
        } else {
            rc = fs_mkdir(dst);
            set_status(rc == 0 ? "Folder created" : "Couldn't create folder");
        }
        break;
    }

    refresh_files();
    enter(S_FILES);
}

/* ---------- screen loaders ---------- */

static void load_plugins(void)
{
    nplug = plugins_load(plugins, 64);
    plug_cur = plug_top = 0;
    plugins_dirty = 0;
    discard_armed = 0;
    set_status(nplug ? "Plugins loaded" : "No entries in PLUGINS.TXT");
    enter(S_PLUGINS);
}

static void load_apps(void)
{
    napps = apps_scan(apps, 64);
    app_cur = app_top = 0;
    set_status(napps ? "Pick an app and press X" : "No apps found in ms0:/PSP/GAME");
    enter(S_APPS);
}

/* ---------- input handlers ---------- */

static void handle_home(unsigned int p)
{
    if ((p & PSP_CTRL_LEFT) && home_sel > 0)
        home_sel--;
    if ((p & PSP_CTRL_RIGHT) && home_sel < HOME_ITEMS - 1)
        home_sel++;
    if (p & (PSP_CTRL_START | PSP_CTRL_CIRCLE))
        sceKernelExitGame();
    if (p & PSP_CTRL_CROSS) {
        switch (home_sel) {
        case 0: open_dir(PATH_ROOT); set_status("Ready"); enter(S_FILES); break;
        case 1: load_apps();    break;
        case 2: load_plugins(); break;
        case 3: enter(S_MENU);  break;
        }
    }
}

static void handle_menu(unsigned int p)
{
    if (p & PSP_CTRL_CIRCLE) { enter(S_HOME); return; }
    if ((p & PSP_CTRL_UP) && menu_cur > 0)
        menu_cur--;
    if ((p & PSP_CTRL_DOWN) && menu_cur < MENU_N - 1)
        menu_cur++;
    if (p & PSP_CTRL_START)
        sceKernelExitGame();
    if (p & PSP_CTRL_CROSS) {
        switch (menu_cur) {
        case 0: open_dir(PATH_ROOT); set_status("Ready"); enter(S_FILES); break;
        case 1: load_plugins();                                           break;
        case 2: load_apps();                                              break;
        case 3: sceKernelExitGame();                                      break;
        }
    }
}

static void handle_files(unsigned int p)
{
    char full[MAX_PATH_LEN];
    entry_t *e;

    if (p & PSP_CTRL_UP)   move_cursor(&files.cursor, &files.top, files.count, -1);
    if (p & PSP_CTRL_DOWN) move_cursor(&files.cursor, &files.top, files.count, 1);
    if (p & PSP_CTRL_START) { enter(S_MENU); return; }
    if (p & PSP_CTRL_LTRIGGER) { refresh_files(); set_status("Refreshed"); }
    if (p & PSP_CTRL_RTRIGGER) start_prompt(P_NEWDIR, "New folder name", "");

    if (p & PSP_CTRL_CIRCLE) {
        strcpy(full, files.path);
        if (fs_parent(full) == 0)
            open_dir(full);
        else
            enter(S_HOME);
    }

    if (p & PSP_CTRL_SELECT)
        paste_here();

    if ((p & PSP_CTRL_CROSS) && files.count > 0) {
        e = &files.entries[files.cursor];
        fs_join(full, files.path, e->name);
        if (e->is_dir) {
            open_dir(full);
            set_status("Ready");
        } else {
            editor_open(full);
            enter(S_EDITOR);
        }
    }

    if ((p & PSP_CTRL_TRIANGLE) && files.count > 0)
        open_actions();
}

static void handle_actions(unsigned int p)
{
    if ((p & PSP_CTRL_UP) && act_cur > 0)
        act_cur--;
    if ((p & PSP_CTRL_DOWN) && act_cur < ACT_N - 1)
        act_cur++;
    if (p & PSP_CTRL_CIRCLE) { enter(S_FILES); return; }
    if (p & PSP_CTRL_CROSS)
        do_action(act_cur);
}

static void handle_confirm(unsigned int p)
{
    char m[128];

    if (p & PSP_CTRL_UP)   confirm_cur = 0;
    if (p & PSP_CTRL_DOWN) confirm_cur = 1;
    if (p & PSP_CTRL_CIRCLE) { enter(S_FILES); return; }
    if (p & PSP_CTRL_CROSS) {
        if (confirm_cur == 0) {
            int rc = fs_delete(target, target_is_dir);
            if (rc >= 0) {
                snprintf(m, sizeof(m), "Deleted %.40s", target_name);
                set_status(m);
            } else {
                snprintf(m, sizeof(m), "Delete failed (%d)%s", rc,
                         target_is_dir ? ": folder not empty?" : "");
                set_status(m);
            }
            refresh_files();
        } else {
            set_status("Delete cancelled");
        }
        enter(S_FILES);
    }
}

static void handle_prompt(unsigned int p)
{
    int r = prompt_handle(&prompt, p);

    if (r == 2) {
        set_status("Cancelled");
        enter(S_FILES);
    } else if (r == 1) {
        finish_prompt();
    }
}

static void handle_info(unsigned int p)
{
    if ((p & PSP_CTRL_CROSS) || (p & PSP_CTRL_CIRCLE))
        enter(S_FILES);
}

static void handle_plugins(unsigned int p)
{
    char m[96];

    if (p & PSP_CTRL_UP)   move_cursor(&plug_cur, &plug_top, nplug, -1);
    if (p & PSP_CTRL_DOWN) move_cursor(&plug_cur, &plug_top, nplug, 1);

    if ((p & PSP_CTRL_CROSS) && nplug > 0) {
        plugins[plug_cur].enabled = !plugins[plug_cur].enabled;
        plugins_dirty = 1;
        set_status("Changed. SQUARE to save");
    }
    if (p & PSP_CTRL_SQUARE) {
        if (nplug == 0) {
            set_status("Nothing to save");
        } else if (plugins_save(plugins, nplug) == 0) {
            plugins_dirty = 0;
            snprintf(m, sizeof(m), "Saved. Previous file kept as PLUGINS.BAK");
            set_status(m);
        } else {
            set_status("Save failed, file unchanged");
        }
    }

    if (p & ~PSP_CTRL_CIRCLE)
        discard_armed = 0;
    if (p & PSP_CTRL_CIRCLE) {
        if (plugins_dirty && !discard_armed) {
            discard_armed = 1;
            set_status("Unsaved changes. O again to discard, or SQUARE to save");
        } else {
            discard_armed = 0;
            plugins_dirty = 0;
            enter(S_HOME);
        }
    }
}

static void handle_apps(unsigned int p)
{
    char eboot[MAX_PATH_LEN], m[160];
    int rc;

    if (p & PSP_CTRL_UP)   move_cursor(&app_cur, &app_top, napps, -1);
    if (p & PSP_CTRL_DOWN) move_cursor(&app_cur, &app_top, napps, 1);
    if (p & PSP_CTRL_CIRCLE) { enter(S_HOME); return; }

    if ((p & PSP_CTRL_CROSS) && napps > 0) {
        fs_join(eboot, PATH_GAMES, apps[app_cur].name);
        strncat(eboot, "/EBOOT.PBP", MAX_PATH_LEN - strlen(eboot) - 1);
        set_status("Launching...");
        rc = apps_launch(eboot);   /* returns only on failure */
        snprintf(m, sizeof(m), "Launch failed (0x%08X). See ms0:/IriumXE.log", rc);
        set_status(m);
    }
}

static void handle_editor(unsigned int p)
{
    if (editor_handle(p)) {
        refresh_files();
        enter(S_FILES);
        set_status("Back to files");
    }
}

int main(void)
{
    SceCtrlData pad;
    SceCtrlData prev;
    unsigned int pressed;
    int frame = 0;

    memset(&prev, 0, sizeof(prev));
    ui_init();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    while (1) {
        sceCtrlReadBufferPositive(&pad, 1);
        pressed = pad.Buttons & ~prev.Buttons;
        prev = pad;

        switch (scr) {
        case S_HOME:    handle_home(pressed);    break;
        case S_MENU:    handle_menu(pressed);    break;
        case S_FILES:   handle_files(pressed);   break;
        case S_PLUGINS: handle_plugins(pressed); break;
        case S_APPS:    handle_apps(pressed);    break;
        case S_EDITOR:  handle_editor(pressed);  break;
        case S_ACTIONS: handle_actions(pressed); break;
        case S_CONFIRM: handle_confirm(pressed); break;
        case S_PROMPT:  handle_prompt(pressed);  break;
        case S_INFO:    handle_info(pressed);    break;
        }

        {
            int reveal_anim = reveal < VISIBLE_ROWS;
            int home_moving = 0;
            if (reveal_anim)
                reveal += 2;
            if (scr == S_HOME) {
                float target = (float)home_slot_x(home_sel);
                sel_x += (target - sel_x) * 0.3f;
                if (sel_x > target - 0.5f && sel_x < target + 0.5f)
                    sel_x = target;
                home_moving = sel_x != target;
            }
            int animating = reveal_anim || home_moving;

            /* Redraw only when something changes; idle frames just wait. */
            if (frame == 0 || pressed || animating || scr == S_EDITOR) {
                ui_begin();
                draw_current(frame);
                ui_end();
            } else {
                sceKernelDelayThread(16000);
            }
            frame++;
        }
    }
    return 0;
}
