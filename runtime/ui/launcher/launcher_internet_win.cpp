// Starts the paired-game helper in a new console. No external program installation or shell command.
// Returns 1 when it started, 0 when the internet folder (node.exe or game-peer.cjs) is missing, -1 when it could not start.
#include <windows.h>
#include <shellapi.h>
#include <string>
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
extern "C" int launcher_internet_start(int host) {
    wchar_t path[32768];
    DWORD n = GetModuleFileNameW(NULL, path, 32768);
    if (!n || n >= 32768) return 0;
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
    STARTUPINFOW si = {};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(node.c_str(), cmd.data(), NULL, NULL, FALSE, CREATE_NEW_CONSOLE, NULL, dir.c_str(), &si, &pi))
        return -1;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 1;
}
