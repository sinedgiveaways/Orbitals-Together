// The Profiles page's save section (launcher_players.cpp): the player's folder opened in the file manager (to copy the
// saves to another PC), and the three saves the game keeps before the current one (sdk/fs/fs_host.c save-backup), each
// with Restore. Restore only writes <profile>/save-restore with the backup's name: the next game start does the swap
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

static struct {
    char dir[PLAT_PATH_MAX * 2];      // the player's folder the list was made for
    char names[MAX_BACKUPS][48];      // save-backup's folders, newest first
    int n;
    char pending[48];                 // the name save-restore holds, "" when none
    char asking[48];                  // the backup the confirmation asks about
    int failed;
} S = {};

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
    strftime(out, cap, "%d/%m/%Y %H:%M", &local);
}

static int listed(const char *name, int kind, uint64_t size, void *ctx) {
    (void)size, (void)ctx;
    if (kind != PLAT_FS_DIR || strlen(name) < 15 || strlen(name) >= sizeof S.names[0] || name[0] < '0' || name[0] > '9')
        return 0;
    if (S.n < MAX_BACKUPS) snprintf(S.names[S.n++], sizeof S.names[0], "%s", name);
    return 0;
}

static int newest_first(const void *a, const void *b) { return strcmp((const char *)b, (const char *)a); }

static void path(char *out, size_t cap, const char *leaf) { snprintf(out, cap, "%s/%s", S.dir, leaf); }

static void refresh(const char *dir) {
    snprintf(S.dir, sizeof S.dir, "%s", dir);
    S.n = 0;
    char p[PLAT_PATH_MAX * 2 + 32];
    path(p, sizeof p, "save-backup");
    plat_fs_list(p, listed, NULL);
    qsort(S.names, (size_t)S.n, sizeof S.names[0], newest_first);
    S.pending[0] = 0;
    path(p, sizeof p, "save-restore");
    uint64_t size = 0;
    uint8_t *t = plat_file_exists(p) ? plat_file_read(p, &size) : NULL;
    if (t) {
        size_t k = 0;
        while (k < size && k + 1 < sizeof S.pending && t[k] > ' ') S.pending[k] = (char)t[k], k++;
        S.pending[k] = 0;
        free(t);
    }
}

static void confirm_modal(void) {
    if (!ImGui::BeginPopupModal("##save_restore", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    char date[64], text[700];
    when(S.asking, date, sizeof date);
    snprintf(text, sizeof text, menu_text(UI_SAVES_CONFIRM), date);
    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    if (ImGui::Button(menu_text(UI_SAVES_RESTORE))) {
        char p[PLAT_PATH_MAX * 2 + 32];
        path(p, sizeof p, "save-restore");
        S.failed = !plat_file_write(p, S.asking, strlen(S.asking));
        if (!S.failed) rt_log("saves: backup %s restored at the next game start", S.asking);
        refresh(S.dir);
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button(menu_text(UI_LAUNCH_BACK))) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void launcher_saves_section(float scale, const char *dir) {
    if (!dir || !dir[0]) return;
    if (strcmp(dir, S.dir) || ImGui::IsWindowAppearing()) refresh(dir);   // another player, or the page just opened
    ImVec4 dim = ImGui::ColorConvertU32ToFloat4(LOOK_DIM);
    ImGui::Dummy(ImVec2(0, 16 * scale));
    ImGui::SeparatorText(menu_text(UI_SAVES_TITLE));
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
            path(p, sizeof p, "save-restore");
            plat_file_delete(p);
            rt_log("saves: restore cancelled");
            refresh(S.dir);
        }
    }
    if (!S.n) ImGui::TextColored(dim, "%s", menu_text(UI_SAVES_NONE));
    for (int i = 0; i < S.n; i++) {
        ImGui::PushID(i);
        when(S.names[i], date, sizeof date);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(date);
        ImGui::SameLine(ImGui::GetFontSize() * 9);
        ImGui::BeginDisabled(!strcmp(S.pending, S.names[i]));
        if (ImGui::Button(menu_text(UI_SAVES_RESTORE))) {
            snprintf(S.asking, sizeof S.asking, "%s", S.names[i]);
            ImGui::OpenPopup("##save_restore");
        }
        ImGui::EndDisabled();
        confirm_modal();
        ImGui::PopID();
    }
    if (S.failed) ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(LOOK_BAD), "%s", menu_text(UI_MENU_ACTION_FAILED));
}
