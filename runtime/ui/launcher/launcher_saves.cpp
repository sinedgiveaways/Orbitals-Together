// The Profiles page's save sections (launcher_players.cpp), one per profile, the one that plays next open: the player's
// folder opened in the file manager (to copy the saves to another PC), and the three saves the game keeps before the
// current one (sdk/fs/fs_host.c save-backup), each with Restore. Restore only writes <profile>/save-restore with the backup's name: the next game start does the swap
// with the save code's own durable steps (fs_host.c save_restore), after its recovery, the current save then becoming
// a backup itself. Nothing here touches the save folders while a game could be writing them.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "imgui.h"
#include "ui/launcher/launcher_look.h"
#include "ui/launcher/launcher_saves.h"

extern "C" {
#include "platform/platform.h"
#include "ui_text.h"
void rt_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
}

enum { MAX_BACKUPS = 8 };

typedef struct {
    char dir[PLAT_PATH_MAX * 2];      // the player's folder the list was made for
    char names[MAX_BACKUPS][48];      // save-backup's folders, newest first
    int n;
    char pending[48];                 // the name save-restore holds, "" when none
    char asking[48];                  // the backup the confirmation asks about
    int failed;
} Saves;
static Saves caches[16];   // one per profile row (PLAYERS_MAX)

// "20261223-104512-123[-NNN]" (fs_host.c rotate_backup, UTC) as the local date and time; the name itself otherwise.
static void when(const char *name, char *out, size_t cap) {
    struct tm t = {};
    if (sscanf(name, "%4d%2d%2d-%2d%2d%2d", &t.tm_year, &t.tm_mon, &t.tm_mday, &t.tm_hour, &t.tm_min, &t.tm_sec) != 6) {
        snprintf(out, cap, "%s", name);
        return;
    }
    t.tm_year -= 1900, t.tm_mon -= 1;
#ifdef _WIN32
    time_t utc = _mkgmtime(&t);
#else
    time_t utc = timegm(&t);
#endif
    struct tm local = {};
#ifdef _WIN32
    if (utc == (time_t)-1 || localtime_s(&local, &utc)) {
#else
    if (utc == (time_t)-1 || !localtime_r(&utc, &local)) {
#endif
        snprintf(out, cap, "%s", name);
        return;
    }
    strftime(out, cap, "%d/%m/%Y %H:%M:%S", &local);
}

// The row's label: the time, and the name's milliseconds when the row above shows the same second (saves made at once,
// as the three of 13/12/2026 00:00:55 on the owner's first profile).
static void label(const Saves &S, int i, char *out, size_t cap) {
    when(S.names[i], out, cap);
    char prev[64] = "";
    if (i > 0) when(S.names[i - 1], prev, sizeof prev);
    char next[64] = "";
    if (i + 1 < S.n) when(S.names[i + 1], next, sizeof next);
    if ((!strcmp(prev, out) || !strcmp(next, out)) && strlen(S.names[i]) >= 19)
        snprintf(out + strlen(out), cap - strlen(out), ".%.3s", S.names[i] + 16);
}

static int listed(const char *name, int kind, uint64_t size, void *ctx) {
    (void)size;
    Saves &S = *(Saves *)ctx;
    // plat_fs_list stops at a 0: every entry must return 1 (0 here listed only the first backup, 23/12/2026)
    if (kind != PLAT_FS_DIR || strlen(name) < 15 || strlen(name) >= sizeof S.names[0] || name[0] < '0' || name[0] > '9')
        return 1;
    if (S.n < MAX_BACKUPS) snprintf(S.names[S.n++], sizeof S.names[0], "%s", name);
    return 1;
}

static int newest_first(const void *a, const void *b) { return strcmp((const char *)b, (const char *)a); }

static void path(const Saves &S, char *out, size_t cap, const char *leaf) { snprintf(out, cap, "%s/%s", S.dir, leaf); }

static void refresh(Saves &S, const char *dir) {
    snprintf(S.dir, sizeof S.dir, "%s", dir);
    S.n = 0;
    char p[PLAT_PATH_MAX * 2 + 32];
    path(S, p, sizeof p, "save-backup");
    plat_fs_list(p, listed, &S);
    qsort(S.names, (size_t)S.n, sizeof S.names[0], newest_first);
    S.pending[0] = 0;
    path(S, p, sizeof p, "save-restore");
    uint64_t size = 0;
    uint8_t *t = plat_file_exists(p) ? plat_file_read(p, &size) : NULL;
    if (t) {
        size_t k = 0;
        while (k < size && k + 1 < sizeof S.pending && t[k] > ' ') S.pending[k] = (char)t[k], k++;
        S.pending[k] = 0;
        free(t);
    }
}

static void confirm_modal(Saves &S) {
    if (!ImGui::BeginPopupModal("##save_restore", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    char date[64], text[700];
    when(S.asking, date, sizeof date);
    snprintf(text, sizeof text, menu_text(UI_SAVES_CONFIRM), date);
    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    if (ImGui::Button(menu_text(UI_SAVES_RESTORE))) {
        char p[PLAT_PATH_MAX * 2 + 32];
        path(S, p, sizeof p, "save-restore");
        S.failed = !plat_file_write(p, S.asking, strlen(S.asking));
        if (!S.failed) rt_log("saves: backup %s restored at the next game start", S.asking);
        refresh(S, S.dir);
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button(menu_text(UI_LAUNCH_BACK))) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void launcher_saves_section(float scale, int row, const char *name, const char *dir, int open) {
    if (!dir || !dir[0] || row < 0 || row >= (int)(sizeof caches / sizeof *caches)) return;
    Saves &S = caches[row];
    if (strcmp(dir, S.dir) || ImGui::IsWindowAppearing()) refresh(S, dir);   // another player there, or the page opened
    ImVec4 dim = ImGui::ColorConvertU32ToFloat4(LOOK_DIM);
    ImGui::PushID(row);
    char title[200];
    snprintf(title, sizeof title, menu_text(UI_SAVES_TITLE), name);
    snprintf(title + strlen(title), sizeof title - strlen(title), "##saves");
    if (row == 0) ImGui::Dummy(ImVec2(0, 16 * scale));
    ImGui::SetNextItemOpen(open != 0, ImGuiCond_Appearing);
    if (!ImGui::CollapsingHeader(title)) {
        ImGui::PopID();
        return;
    }
    ImGui::Indent(12 * scale);
    ImGui::PushTextWrapPos(0);
    ImGui::TextColored(dim, "%s", menu_text(UI_SAVES_NOTE));
    ImGui::PopTextWrapPos();
    if (ImGui::Button(menu_text(UI_SAVES_OPEN))) S.failed = !plat_open_folder(S.dir);
    char date[64], text[400];
    if (S.pending[0]) {
        when(S.pending, date, sizeof date);
        snprintf(text, sizeof text, menu_text(UI_SAVES_PENDING), date);
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(LOOK_OK), "%s", text);
        ImGui::SameLine();
        if (ImGui::Button(menu_text(UI_SAVES_CANCEL))) {
            char p[PLAT_PATH_MAX * 2 + 32];
            path(S, p, sizeof p, "save-restore");
            plat_file_delete(p);
            rt_log("saves: restore cancelled");
            refresh(S, S.dir);
        }
    }
    if (!S.n) ImGui::TextColored(dim, "%s", menu_text(UI_SAVES_NONE));
    for (int i = 0; i < S.n; i++) {
        ImGui::PushID(i);
        label(S, i, date, sizeof date);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(date);
        ImGui::SameLine(ImGui::GetFontSize() * 11);
        ImGui::BeginDisabled(!strcmp(S.pending, S.names[i]));
        if (ImGui::Button(menu_text(UI_SAVES_RESTORE))) {
            snprintf(S.asking, sizeof S.asking, "%s", S.names[i]);
            ImGui::OpenPopup("##save_restore");
        }
        ImGui::EndDisabled();
        confirm_modal(S);
        ImGui::PopID();
    }
    if (S.failed) ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(LOOK_BAD), "%s", menu_text(UI_MENU_ACTION_FAILED));
    ImGui::Unindent(12 * scale);
    ImGui::PopID();
}
