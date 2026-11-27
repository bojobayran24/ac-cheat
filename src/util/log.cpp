#include "log.hpp"

#include <windows.h>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <share.h>

namespace acl::log {
namespace {

bool g_console = false;
FILE* g_file = nullptr;

// ac_cheat.log is written next to the DLL, so injection results can be checked
// from outside without reading the console window.
const char* logPath() {
    static char path[MAX_PATH] = {0};
    if (path[0]) return path;

    HMODULE self = nullptr;
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCSTR>(&logPath), &self))
        return nullptr;

    char full[MAX_PATH] = {0};
    if (!GetModuleFileNameA(self, full, MAX_PATH)) return nullptr;
    char* slash = std::strrchr(full, '\\');
    if (!slash) return nullptr;
    slash[1] = '\0';
    std::snprintf(path, MAX_PATH, "%sac_cheat.log", full);
    return path;
}

void openFile() {
    if (g_file) return;
    const char* path = logPath();
    if (!path) return;
    // _SH_DENYNO: another process (a checker) may read the log while we write.
    g_file = _fsopen(path, "w", _SH_DENYNO);
}

} // namespace

void init() {
    if (!g_console && AllocConsole()) {
        FILE* out = nullptr;
        freopen_s(&out, "CONOUT$", "w", stdout);
        freopen_s(&out, "CONOUT$", "w", stderr);
        SetConsoleTitleA("ac_cheat");
        g_console = true;
    }
    openFile();
    const char* path = logPath();
    info("ac_cheat log -> %s", path ? path : "(no file)");
}

void info(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    if (g_console) {
        std::vprintf(fmt, ap);
        std::printf("\n");
        std::fflush(stdout);
    }
    va_end(ap);

    if (g_file) {
        va_start(ap, fmt);
        std::vfprintf(g_file, fmt, ap);
        std::fputc('\n', g_file);
        std::fflush(g_file);
        va_end(ap);
    }
}

} // namespace acl::log
