/*
 * vellum_dialogs.c — Cross-Platform Native OS File Open/Save/Folder Dialogs
 *                    + Built-In Zero-Dep C99 In-Window File Browser Modal
 *
 *  - Windows: comdlg32 GetOpenFileNameW / GetSaveFileNameW + shell32 SHBrowseForFolderW
 *  - Linux:   zenity / kdialog / qarma native portal dialog (fork+exec, zero shell injection!)
 *  - macOS:   Implemented natively in vellum_macos.m via NSOpenPanel / NSSavePanel
 *  - Any OS:  ui_file_dialog() pure C99 Vellum modal directory & file browser
 */

#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include "vellum_platform.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* ============================================================================
 * 1. NATIVE OS FILE DIALOGS (Win32 + Linux POSIX)
 * ========================================================================= */

#if defined(_WIN32)

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <shlobj.h>

static void vl_utf8_to_w(const char *s, wchar_t *out, int cap) {
    if (!out || cap <= 0) return;
    out[0] = 0;
    if (!s || !s[0]) return;
    MultiByteToWideChar(CP_UTF8, 0, s, -1, out, cap);
}

static void vl_w_to_utf8(const wchar_t *w, char *out, size_t cap) {
    if (!out || cap == 0) return;
    out[0] = '\0';
    if (!w || !w[0]) return;
    WideCharToMultiByte(CP_UTF8, 0, w, -1, out, (int)cap, NULL, NULL);
}

static size_t vl_build_win_filter(const vl_file_dialog_desc *d, wchar_t *buf, size_t cap) {
    size_t pos = 0;
    if (d && d->filters && d->filter_count > 0) {
        for (int i = 0; i < d->filter_count && pos + 128 < cap; i++) {
            wchar_t nm[96], pt[128];
            vl_utf8_to_w(d->filters[i].name ? d->filters[i].name : "Files", nm, 96);
            vl_utf8_to_w(d->filters[i].patterns ? d->filters[i].patterns : "*.*", pt, 128);
            size_t ln = wcslen(nm) + 1, lp = wcslen(pt) + 1;
            if (pos + ln + lp + 2 >= cap) break;
            memcpy(buf + pos, nm, ln * sizeof(wchar_t)); pos += ln;
            memcpy(buf + pos, pt, lp * sizeof(wchar_t)); pos += lp;
        }
    }
    const wchar_t all[] = L"All Files (*.*)\0*.*\0\0";
    if (pos + 24 < cap) { memcpy(buf + pos, all, sizeof(all)); pos += 21; }
    else buf[pos] = 0;
    return pos;
}

static bool vl_win_file_dlg(const vl_file_dialog_desc *d, bool save, char *out, size_t cap) {
    if (!out || cap < 4) return false;
    out[0] = '\0';
    wchar_t file[MAX_PATH] = { 0 };
    wchar_t title[128] = { 0 };
    wchar_t filter[1024] = { 0 };
    if (d && d->default_path) vl_utf8_to_w(d->default_path, file, MAX_PATH);
    if (d && d->title)        vl_utf8_to_w(d->title, title, 128);
    vl_build_win_filter(d, filter, 1024);

    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = GetActiveWindow();
    ofn.lpstrFilter = filter;
    ofn.lpstrFile   = file;
    ofn.nMaxFile    = MAX_PATH;
    ofn.lpstrTitle  = title[0] ? title : NULL;
    ofn.Flags       = OFN_EXPLORER | OFN_NOCHANGEDIR |
                      (save ? (OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST)
                            : (OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST));
    BOOL ok = save ? GetSaveFileNameW(&ofn) : GetOpenFileNameW(&ofn);
    if (!ok) return false;
    vl_w_to_utf8(file, out, cap);
    return out[0] != '\0';
}

bool vl_dialog_open_file(const vl_file_dialog_desc *d, char *out, size_t cap) {
    return vl_win_file_dlg(d, false, out, cap);
}

bool vl_dialog_save_file(const vl_file_dialog_desc *d, char *out, size_t cap) {
    return vl_win_file_dlg(d, true, out, cap);
}

bool vl_dialog_pick_folder(const char *title, const char *default_path, char *out, size_t cap) {
    (void)default_path;
    if (!out || cap < 4) return false;
    out[0] = '\0';
    wchar_t wtitle[128] = { 0 }, wpath[MAX_PATH] = { 0 };
    vl_utf8_to_w(title ? title : "Select Folder", wtitle, 128);
    BROWSEINFOW bi;
    memset(&bi, 0, sizeof(bi));
    bi.hwndOwner = GetActiveWindow();
    bi.lpszTitle = wtitle;
    bi.ulFlags   = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return false;
    BOOL ok = SHGetPathFromIDListW(pidl, wpath);
    CoTaskMemFree(pidl);
    if (!ok) return false;
    vl_w_to_utf8(wpath, out, cap);
    return out[0] != '\0';
}

#elif !defined(__APPLE__)

#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <dirent.h>

/* Safe fork+execvp pipe reader (zero shell escaping hazards!) */
static bool vl_exec_capture(char *const argv[], char *out, size_t cap) {
    int pfd[2];
    if (pipe(pfd) != 0) return false;
    pid_t pid = fork();
    if (pid < 0) { close(pfd[0]); close(pfd[1]); return false; }
    if (pid == 0) {
        close(pfd[0]);
        dup2(pfd[1], STDOUT_FILENO);
        close(pfd[1]);
        /* Silence GTK/Qt stderr chatter */
        freopen("/dev/null", "w", stderr);
        execvp(argv[0], argv);
        _exit(127);
    }
    close(pfd[1]);
    size_t total = 0;
    while (total + 1 < cap) {
        ssize_t n = read(pfd[0], out + total, cap - 1 - total);
        if (n <= 0) break;
        total += (size_t)n;
    }
    close(pfd[0]);
    out[total] = '\0';
    while (total > 0 && (out[total-1] == '\n' || out[total-1] == '\r')) out[--total] = '\0';
    int status = 0;
    waitpid(pid, &status, 0);
    return WIFEXITED(status) && WEXITSTATUS(status) == 0 && total > 0;
}

static bool vl_has_prog(const char *name) {
    const char *path = getenv("PATH");
    if (!path) return false;
    char cand[512];
    const char *p = path;
    while (*p) {
        const char *sep = strchr(p, ':');
        size_t len = sep ? (size_t)(sep - p) : strlen(p);
        if (len > 0 && len + strlen(name) + 2 < sizeof(cand)) {
            memcpy(cand, p, len);
            cand[len] = '/';
            strcpy(cand + len + 1, name);
            if (access(cand, X_OK) == 0) return true;
        }
        if (!sep) break;
        p = sep + 1;
    }
    return false;
}

static bool vl_linux_dialog(const char *title, const char *def_path,
                            const vl_file_filter *filters, int nfilters,
                            int mode /* 0=open, 1=save, 2=dir */, char *out, size_t cap) {
    if (!out || cap < 4) return false;
    out[0] = '\0';
    const char *zen = vl_has_prog("zenity") ? "zenity" : (vl_has_prog("qarma") ? "qarma" : NULL);
    if (zen) {
        char t_arg[160], f_arg[600], flt[4][192];
        char *argv[16];
        int ac = 0;
        argv[ac++] = (char *)(uintptr_t)zen;
        argv[ac++] = "--file-selection";
        if (mode == 1) { argv[ac++] = "--save"; argv[ac++] = "--confirm-overwrite"; }
        if (mode == 2) { argv[ac++] = "--directory"; }
        if (title && title[0]) {
            snprintf(t_arg, sizeof(t_arg), "--title=%s", title);
            argv[ac++] = t_arg;
        }
        if (def_path && def_path[0]) {
            snprintf(f_arg, sizeof(f_arg), "--filename=%s", def_path);
            argv[ac++] = f_arg;
        }
        for (int i = 0; i < nfilters && i < 4; i++) {
            /* Convert "*.png;*.jpg" -> "*.png *.jpg" for zenity */
            char pats[128];
            strncpy(pats, filters[i].patterns ? filters[i].patterns : "*", sizeof(pats) - 1);
            pats[sizeof(pats) - 1] = '\0';
            for (char *s = pats; *s; s++) if (*s == ';') *s = ' ';
            snprintf(flt[i], sizeof(flt[i]), "--file-filter=%s | %s",
                     filters[i].name ? filters[i].name : "Files", pats);
            argv[ac++] = flt[i];
        }
        argv[ac] = NULL;
        return vl_exec_capture(argv, out, cap);
    }
    if (vl_has_prog("kdialog")) {
        const char *flag = (mode == 1) ? "--getsavefilename"
                         : (mode == 2) ? "--getexistingdirectory" : "--getopenfilename";
        const char *start = (def_path && def_path[0]) ? def_path : ".";
        char *argv[8] = { "kdialog", (char *)(uintptr_t)flag, (char *)(uintptr_t)start,
                          "--title", (char *)(uintptr_t)(title ? title : "Vellum"), NULL };
        return vl_exec_capture(argv, out, cap);
    }
    return false;
}

bool vl_dialog_open_file(const vl_file_dialog_desc *d, char *out, size_t cap) {
    return vl_linux_dialog(d ? d->title : "Open File", d ? d->default_path : NULL,
                           d ? d->filters : NULL, d ? d->filter_count : 0, 0, out, cap);
}

bool vl_dialog_save_file(const vl_file_dialog_desc *d, char *out, size_t cap) {
    return vl_linux_dialog(d ? d->title : "Save File", d ? d->default_path : NULL,
                           d ? d->filters : NULL, d ? d->filter_count : 0, 1, out, cap);
}

bool vl_dialog_pick_folder(const char *title, const char *default_path, char *out, size_t cap) {
    return vl_linux_dialog(title ? title : "Select Folder", default_path, NULL, 0, 2, out, cap);
}

#endif /* OS native dialogs */

/* ============================================================================
 * 2. BUILT-IN ZERO-DEP C99 IN-WINDOW VELLUM FILE BROWSER MODAL
 * ========================================================================= */

typedef struct vl_dir_item {
    char   name[128];
    bool   is_dir;
    size_t size;
} vl_dir_item;

static bool vl_ext_matches(const char *name, const char *exts) {
    if (!exts || !exts[0]) return true;
    const char *dot = strrchr(name, '.');
    if (!dot) return false;
    char low[32];
    size_t i = 0;
    for (; dot[i] && i + 1 < sizeof(low); i++) low[i] = (char)tolower((unsigned char)dot[i]);
    low[i] = '\0';
    return strstr(exts, low) != NULL;
}

static int vl_cmp_dir_item(const void *a, const void *b) {
    const vl_dir_item *x = (const vl_dir_item *)a, *y = (const vl_dir_item *)b;
    if (x->is_dir != y->is_dir) return x->is_dir ? -1 : 1;
    return strcmp(x->name, y->name);
}

static int vl_list_directory(const char *dir, const char *filter_ext, vl_dir_item *out, int cap) {
    int n = 0;
#if defined(_WIN32)
    char spec[600];
    snprintf(spec, sizeof(spec), "%s\\*", dir);
    wchar_t wspec[MAX_PATH];
    vl_utf8_to_w(spec, wspec, MAX_PATH);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(wspec, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        char nm[128]; vl_w_to_utf8(fd.cFileName, nm, sizeof(nm));
        if (nm[0] == '.') continue;
        bool is_d = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (!is_d && !vl_ext_matches(nm, filter_ext)) continue;
        if (n < cap) {
            strncpy(out[n].name, nm, sizeof(out[n].name) - 1);
            out[n].name[sizeof(out[n].name) - 1] = '\0';
            out[n].is_dir = is_d;
            out[n].size   = (size_t)fd.nFileSizeLow;
            n++;
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
#else
    DIR *dp = opendir(dir);
    if (!dp) return 0;
    struct dirent *de;
    while ((de = readdir(dp)) != NULL && n < cap) {
        if (de->d_name[0] == '.') continue;
        char full[768];
        snprintf(full, sizeof(full), "%s/%s", dir, de->d_name);
        struct stat st;
        bool is_d = false;
        size_t fsz = 0;
        if (stat(full, &st) == 0) { is_d = S_ISDIR(st.st_mode); fsz = (size_t)st.st_size; }
        if (!is_d && !vl_ext_matches(de->d_name, filter_ext)) continue;
        strncpy(out[n].name, de->d_name, sizeof(out[n].name) - 1);
        out[n].name[sizeof(out[n].name) - 1] = '\0';
        out[n].is_dir = is_d;
        out[n].size   = fsz;
        n++;
    }
    closedir(dp);
#endif
    if (n > 1) qsort(out, (size_t)n, sizeof(vl_dir_item), vl_cmp_dir_item);
    return n;
}

void vl_file_modal_open(vl_file_modal *m, bool save_mode, const char *title,
                        const char *start_dir, const char *default_name, const char *filter_ext) {
    if (!m) return;
    memset(m, 0, sizeof(*m));
    m->open = true;
    m->save_mode = save_mode;
    m->selected_idx = -1;
    strncpy(m->title, title ? title : (save_mode ? "Save File" : "Open File"), sizeof(m->title) - 1);
    if (start_dir && start_dir[0]) {
        strncpy(m->cur_dir, start_dir, sizeof(m->cur_dir) - 1);
    } else {
#if defined(_WIN32)
        strcpy(m->cur_dir, ".");
#else
        if (!getcwd(m->cur_dir, sizeof(m->cur_dir) - 1)) strcpy(m->cur_dir, ".");
#endif
    }
    if (default_name) strncpy(m->filename, default_name, sizeof(m->filename) - 1);
    if (filter_ext)   strncpy(m->filter_ext, filter_ext, sizeof(m->filter_ext) - 1);
}

bool ui_file_dialog(vl_file_modal *m, char *out_path, size_t out_cap) {
    if (!m || !m->open) return false;
    bool confirmed = false;
    const ui_theme *t = ui_get_theme();

    if (ui_modal_begin(&(ui_modal_desc){ .id = "vl_file_dlg", .open = &m->open, .title = m->title, .width = 540.0f })) {
        /* Breadcrumb / Up navigation bar */
        ui_row_begin(&(ui_box_desc){ .width = UI_FILL, .gap = 8.0f, .align = UI_ALIGN_CENTER });
            if (ui_button_ex("Up", .id = "vl_fd_up", .variant = UI_BTN_SECONDARY, .icon = UI_ICON_CHEVRON_LEFT, .size = UI_SZ_SM)) {
                char *sl = strrchr(m->cur_dir, '/');
#ifdef _WIN32
                char *bs = strrchr(m->cur_dir, '\\');
                if (bs && (!sl || bs > sl)) sl = bs;
#endif
                if (sl && sl != m->cur_dir) *sl = '\0';
                else if (sl == m->cur_dir) strcpy(m->cur_dir, "/");
                m->selected_idx = -1;
            }
            ui_box_begin(&(ui_box_desc){ .width = UI_FILL, .padding = UI_PAD(6.0f, 10.0f),
                   .bg = t->bg_subtle, .border = UI_BORDER(1.0f, t->border),
                   .radius = UI_RADIUS(t->radius_sm), .clip = true });
                ui_text_ex(m->cur_dir, .family = UI_FONT_MONO, .size = t->font_size_xs,
                           .color = t->text_secondary, .wrap = UI_WRAP_ELLIPSIS);
            ui_box_end();
        ui_box_end();

        /* Directory listing */
        vl_dir_item items[96];
        int count = vl_list_directory(m->cur_dir, m->filter_ext, items, 96);
        ui_scroll_begin("vl_fd_list", &(ui_box_desc){ .width = UI_FILL, .height = UI_PX(240.0f),
                       .bg = t->bg_subtle, .border = UI_BORDER(1.0f, t->border),
                       .radius = UI_RADIUS(t->radius_md), .padding = UI_PAD_ALL(4.0f), .gap = 2.0f });
            for (int i = 0; i < count; i++) {
                ui_push_id_int(i);
                bool sel = (m->selected_idx == i);
                ui_response r = ui_row_begin(&(ui_box_desc){
                    .id = "item", .width = UI_FILL, .padding = UI_PAD(6.0f, 10.0f), .gap = 8.0f,
                    .align = UI_ALIGN_CENTER, .radius = UI_RADIUS(t->radius_sm),
                    .bg = sel ? t->accent_soft : UI_COLOR_NONE,
                    .interactive = true, .cursor = UI_CURSOR_POINTER,
                    .hover = { .bg = sel ? t->accent_soft : t->bg_hover }
                });
                ui_icon(items[i].is_dir ? UI_ICON_FOLDER : UI_ICON_FILE, 15.0f,
                        items[i].is_dir ? t->accent : t->text_muted);
                ui_text_ex(items[i].name, .size = t->font_size_sm,
                           .color = sel ? t->accent : t->text_primary, .wrap = UI_WRAP_ELLIPSIS);
                ui_spacer();
                if (!items[i].is_dir) {
                    char szb[24];
                    if (items[i].size >= 1024u * 1024u)
                        snprintf(szb, sizeof(szb), "%.1f MB", (double)items[i].size / 1048576.0);
                    else
                        snprintf(szb, sizeof(szb), "%.1f KB", (double)items[i].size / 1024.0);
                    ui_text_ex(szb, .family = UI_FONT_MONO, .size = 11.0f, .color = t->text_muted);
                }
                ui_box_end();
                if (r.clicked) {
                    if (items[i].is_dir) {
                        size_t cl = strlen(m->cur_dir);
                        const char *sep = (cl > 0 && m->cur_dir[cl-1] == '/') ? "" : "/";
                        char next[512];
                        snprintf(next, sizeof(next), "%.380s%s%.127s", m->cur_dir, sep, items[i].name);
                        memcpy(m->cur_dir, next, sizeof(m->cur_dir));
                        m->selected_idx = -1;
                    } else {
                        m->selected_idx = i;
                        snprintf(m->filename, sizeof(m->filename), "%.127s", items[i].name);
                        if (r.double_clicked && out_path && out_cap > 2) {
                            snprintf(out_path, out_cap, "%s/%s", m->cur_dir, m->filename);
                            m->open = false; confirmed = true;
                        }
                    }
                }
                ui_pop_id();
            }
            if (count == 0) {
                ui_text_ex("No matching files in directory.", .size = t->font_size_sm, .color = t->text_muted);
            }
        ui_box_end();

        /* Filename box + Cancel / Open|Save buttons */
        ui_input("vl_fd_name", m->filename, sizeof(m->filename), "File name...");
        ui_row_begin(&(ui_box_desc){ .width = UI_FILL, .justify = UI_JUSTIFY_END, .gap = 8.0f });
            if (ui_button_ex("Cancel", .id = "vl_fd_cancel", .variant = UI_BTN_SECONDARY)) {
                m->open = false;
            }
            if (ui_button_ex(m->save_mode ? "Save" : "Open", .id = "vl_fd_ok", .variant = UI_BTN_PRIMARY)) {
                if (m->filename[0] && out_path && out_cap > 2) {
                    const char *sep = (m->cur_dir[0] && m->cur_dir[strlen(m->cur_dir)-1] == '/') ? "" : "/";
                    snprintf(out_path, out_cap, "%s%s%s", m->cur_dir, sep, m->filename);
                    m->open = false;
                    confirmed = true;
                }
            }
        ui_box_end();
        ui_modal_end();
    }
    return confirmed;
}
