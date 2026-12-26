// The Internet LAN helper (internet/game-peer.cjs) behind the launcher's pairing page: started hidden with its stdin and
// stdout on pipes and ORBITALS_INTERNET_UI=1, it reports each step as an "OTUI <what> [text]" line (read here on a
// thread of its own) and takes the friend's code on stdin. Once it says "started" the game runs as its child and the
// launcher quits; the helper stays, it carries the game's packets. No shell, no console window, no installation.
#include <windows.h>
#include <shellapi.h>

#include <stdio.h>
#include <string.h>
#include <string>

#include "launcher_internet.h"

static std::wstring quote(const std::wstring &s) {
    std::wstring out = L"\"";
    unsigned slashes = 0;
    for (wchar_t c : s) {
        if (c == L'\\') {
            ++slashes;
            continue;
        }
        if (c == L'\"') {
            out.append(slashes * 2 + 1, L'\\');
            out += c;
        } else {
            out.append(slashes, L'\\');
            out += c;
        }
        slashes = 0;
    }
    out.append(slashes * 2, L'\\');
    out += L'\"';
    return out;
}

// A name the helper gives in hex ("-": none) as UTF-8 text; the helper cleaned it (lan_lobby.cjs cleanName)
static void hex_text(const char *hex, char *out, size_t cap) {
    size_t n = 0, len = strlen(hex);
    out[0] = 0;
    if (len % 2 || strspn(hex, "0123456789abcdef") != len) return;
    for (size_t i = 0; i + 1 < len && n + 1 < cap; i += 2) {
        unsigned v = 0;
        sscanf(hex + i, "%2x", &v);
        if (v < 0x20) return;   // no control character
        out[n++] = (char)v;
    }
    out[n] = 0;
}

static std::string hex_of(const char *text) {   // ASCII: as wide text too, by widening each character
    static const char d[] = "0123456789abcdef";
    std::string out;
    for (const unsigned char *c = (const unsigned char *)text; c && *c; c++) out += d[*c >> 4], out += d[*c & 15];
    return out;
}

// The helper's public-game version (lan_lobby.cjs: only the same one is listed): the program's, as game-peer.cjs's
// ORBITALS_INTERNET_GAME takes it (letters, digits and . _ + - only)
extern "C" const char rt_port_version[];
static std::wstring game_id(void) {
    std::wstring out;
    for (const char *c = rt_port_version; *c && out.size() < 40; c++)
        out += (*c >= 'A' && *c <= 'Z') || (*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '.' ||
                       *c == '_' || *c == '+' || *c == '-'
                   ? (wchar_t)*c
                   : L'_';
    return out.empty() ? L"unknown" : out;
}

static struct {
    CRITICAL_SECTION lock;
    bool lock_init;
    HANDLE proc, in_w, out_r, reader;
    InetView v;   // under lock
} I;

// One line of the helper. Anything not "OTUI ..." (the helper's own messages) is left out.
static void on_line(char *l) {
    size_t n = strlen(l);
    while (n && (l[n - 1] == '\r' || l[n - 1] == ' ')) l[--n] = 0;
    if (strncmp(l, "OTUI ", 5)) return;
    char *what = l + 5, *text = strchr(what, ' ');
    if (text) *text++ = 0;
    else text = what + strlen(what);
    EnterCriticalSection(&I.lock);
    if (!strcmp(what, "invitation") || !strcmp(what, "response")) {
        snprintf(I.v.code, sizeof I.v.code, "%s", text);
        I.v.code_ready = 1;
        if (I.v.status < INET_WAIT_CODE) I.v.status = INET_WAIT_CODE;
    } else if (!strcmp(what, "need")) {
        I.v.need = 1;
        if (I.v.status < INET_WAIT_CODE) I.v.status = INET_WAIT_CODE;
    } else if (!strcmp(what, "bad-code")) {
        I.v.bad_code = 1;
    } else if (!strcmp(what, "status")) {
        int s = !strcmp(text, "connecting") ? INET_CONNECTING : !strcmp(text, "waiting-host") ? INET_WAIT_HOST : -1;
        if (s > I.v.status && I.v.status < INET_STARTED) I.v.status = s, I.v.need = 0, I.v.bad_code = 0;
    } else if (!strcmp(what, "public")) {
        I.v.pub_on = !strcmp(text, "on");
    } else if (!strcmp(what, "public-asked")) {
        hex_text(text, I.v.asked, sizeof I.v.asked);
    } else if (!strcmp(what, "lobby")) {   // <id> <name hex|-> <locked>
        char id[24] = "", name[200] = "";
        int locked = 0;
        if (sscanf(text, "%23s %199s %d", id, name, &locked) == 3 && strlen(id) == 16) {
            int i = 0;
            while (i < I.v.ngames && strcmp(I.v.games[i].id, id)) i++;
            if (i == I.v.ngames && I.v.ngames < INET_GAMES) snprintf(I.v.games[I.v.ngames++].id, 17, "%s", id);
            if (i < I.v.ngames) hex_text(name, I.v.games[i].name, INET_NAME), I.v.games[i].locked = locked == 1;
        }
    } else if (!strcmp(what, "lobby-gone")) {
        for (int i = 0; i < I.v.ngames; i++)
            if (!strcmp(I.v.games[i].id, text)) {
                I.v.games[i] = I.v.games[--I.v.ngames];
                break;
            }
    } else if (!strcmp(what, "lobby-asked")) {
        I.v.asking = 1, I.v.lobby_error[0] = 0;
    } else if (!strcmp(what, "lobby-error")) {
        I.v.asking = 0;
        snprintf(I.v.lobby_error, sizeof I.v.lobby_error, "%s", text);
    } else if (!strcmp(what, "started")) {
        I.v.status = INET_STARTED;
    } else if (!strcmp(what, "error")) {
        snprintf(I.v.error, sizeof I.v.error, "%s", text);
        I.v.no_direct = !strcmp(text, "no-direct");
        I.v.status = INET_FAILED;
    }
    LeaveCriticalSection(&I.lock);
}

static DWORD WINAPI reader_main(void *arg) {
    (void)arg;
    static char line[40000];
    size_t n = 0;
    char buf[4096];
    DWORD got;
    while (ReadFile(I.out_r, buf, sizeof buf, &got, NULL) && got) {
        for (DWORD i = 0; i < got; i++) {
            if (buf[i] == '\n') {
                line[n] = 0, on_line(line), n = 0;
            } else if (n + 1 < sizeof line) line[n++] = buf[i];
        }
    }
    return 0;
}

extern "C" void inet_stop(void) {
    if (I.proc) {
        bool started;
        EnterCriticalSection(&I.lock);
        started = I.v.status == INET_STARTED;
        LeaveCriticalSection(&I.lock);
        if (!started) TerminateProcess(I.proc, 1);   // not paired yet: nothing runs behind it
        CloseHandle(I.proc), I.proc = NULL;
    }
    if (I.in_w) CloseHandle(I.in_w), I.in_w = NULL;
    if (I.out_r) CloseHandle(I.out_r), I.out_r = NULL;   // ends the reader's ReadFile
    if (I.reader) WaitForSingleObject(I.reader, 2000), CloseHandle(I.reader), I.reader = NULL;
    if (I.lock_init) {
        EnterCriticalSection(&I.lock);
        memset(&I.v, 0, sizeof I.v);
        LeaveCriticalSection(&I.lock);
    }
}

extern "C" int inet_start(int host, int pub, const char *name, const char *password) {
    if (!I.lock_init) InitializeCriticalSection(&I.lock), I.lock_init = true;
    inet_stop();
    wchar_t path[32768];
    DWORD n = GetModuleFileNameW(NULL, path, 32768);
    if (!n || n >= 32768) return -1;
    std::wstring game(path, n), dir = game.substr(0, game.find_last_of(L"\\/")),
                                node = dir + L"\\internet\\runtime\\node.exe",
                                script = dir + L"\\internet\\game-peer.cjs";
    if (GetFileAttributesW(node.c_str()) == INVALID_FILE_ATTRIBUTES ||
        GetFileAttributesW(script.c_str()) == INVALID_FILE_ATTRIBUTES)
        return 0;   // the package's internet folder (tools/build/dist.py internet_helper)
    std::wstring cmd = quote(node) + L" " + quote(script) + L" " + (host ? L"host" : L"guest") + L" " + quote(game);
    int argc = 0;
    wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv) {
        for (int i = 1; i + 1 < argc; i++)
            if (!wcscmp(argv[i], L"--profile") || !wcscmp(argv[i], L"--exefs") || !wcscmp(argv[i], L"--romfs") ||
                !wcscmp(argv[i], L"--nup")) {
                cmd += L" " + quote(argv[i]);
                cmd += L" " + quote(argv[++i]);
            }
        LocalFree(argv);
    }
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE};
    HANDLE in_r = NULL, out_w = NULL;
    if (!CreatePipe(&in_r, &I.in_w, &sa, 0) || !CreatePipe(&I.out_r, &out_w, &sa, 0)) {
        if (in_r) CloseHandle(in_r);
        inet_stop();
        return -1;
    }
    SetHandleInformation(I.in_w, HANDLE_FLAG_INHERIT, 0);   // the helper inherits only its own ends
    SetHandleInformation(I.out_r, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si = {};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = in_r, si.hStdOutput = out_w, si.hStdError = out_w;
    PROCESS_INFORMATION pi = {};
    // the helper's settings, in its environment only (set around CreateProcess, then removed: the game it starts gets
    // none of them, game-peer.cjs drops them too)
    static const wchar_t *const kVars[] = {L"ORBITALS_INTERNET_UI", L"ORBITALS_INTERNET_PUBLIC", L"ORBITALS_INTERNET_GAME",
                                           L"ORBITALS_INTERNET_NAME", L"ORBITALS_INTERNET_PASSWORD"};
    std::string n8 = hex_of(name), p8 = host && pub ? hex_of(password) : std::string();
    std::wstring hname(n8.begin(), n8.end()), hpass(p8.begin(), p8.end());
    SecureZeroMemory(p8.data(), p8.size());
    SetEnvironmentVariableW(kVars[0], L"1");
    if (pub) SetEnvironmentVariableW(kVars[1], L"1"), SetEnvironmentVariableW(kVars[2], game_id().c_str());
    if (!hname.empty()) SetEnvironmentVariableW(kVars[3], hname.c_str());
    if (!hpass.empty()) SetEnvironmentVariableW(kVars[4], hpass.c_str());
    BOOL ok = CreateProcessW(node.c_str(), cmd.data(), NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, dir.c_str(), &si, &pi);
    for (const wchar_t *v : kVars) SetEnvironmentVariableW(v, NULL);
    SecureZeroMemory(hpass.data(), hpass.size() * sizeof(wchar_t));
    CloseHandle(in_r), CloseHandle(out_w);
    if (!ok) {
        inet_stop();
        return -1;
    }
    CloseHandle(pi.hThread);
    I.proc = pi.hProcess;
    EnterCriticalSection(&I.lock);
    memset(&I.v, 0, sizeof I.v);
    I.v.active = 1, I.v.host = host, I.v.pub = pub, I.v.status = INET_PREPARING;
    LeaveCriticalSection(&I.lock);
    I.reader = CreateThread(NULL, 0, reader_main, NULL, 0, NULL);
    if (!I.reader) {
        inet_stop();
        return -1;
    }
    return 1;
}

extern "C" int inet_send(const char *code) {
    if (!I.in_w || !code) return 0;
    std::string l(code);
    while (!l.empty() && (l.back() == '\n' || l.back() == '\r' || l.back() == ' ')) l.pop_back();
    size_t a = l.find_first_not_of(" \t\r\n");
    l = a == std::string::npos ? std::string() : l.substr(a);
    if (l.empty() || l.size() > 32768) return 0;
    l += '\n';
    DWORD put = 0;
    EnterCriticalSection(&I.lock);
    I.v.need = 0, I.v.bad_code = 0;
    LeaveCriticalSection(&I.lock);
    return WriteFile(I.in_w, l.data(), (DWORD)l.size(), &put, NULL) && put == l.size();
}

extern "C" int inet_pick(int i, const char *password) {
    char line[700];
    EnterCriticalSection(&I.lock);
    bool ok = I.in_w && i >= 0 && i < I.v.ngames && !I.v.asking;
    if (ok) {
        std::string h = password && *password ? hex_of(password) : std::string();
        snprintf(line, sizeof line, "pick %s%s%s\n", I.v.games[i].id, h.empty() ? "" : " ", h.c_str());
        SecureZeroMemory(h.data(), h.size());
        I.v.asking = 1, I.v.lobby_error[0] = 0;
    }
    LeaveCriticalSection(&I.lock);
    if (!ok) return 0;
    DWORD put = 0;
    size_t n = strlen(line);
    ok = WriteFile(I.in_w, line, (DWORD)n, &put, NULL) && put == n;
    SecureZeroMemory(line, sizeof line);
    return ok;
}

extern "C" void inet_state(InetView *out) {
    if (!I.lock_init) {
        memset(out, 0, sizeof *out);
        return;
    }
    if (I.proc && WaitForSingleObject(I.proc, 0) == WAIT_OBJECT_0) {   // the helper ended before the game started
        EnterCriticalSection(&I.lock);
        if (I.v.status < INET_STARTED) I.v.status = INET_FAILED;
        LeaveCriticalSection(&I.lock);
    }
    EnterCriticalSection(&I.lock);
    *out = I.v;
    LeaveCriticalSection(&I.lock);
}
