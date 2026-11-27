#include "gl_hook.hpp"

#include <windows.h>
#include <GL/gl.h>
#include <tlhelp32.h>
#include <cstring>

#include "../features/aimbot.hpp"
#include "../features/esp.hpp"
#include "../features/recoil.hpp"
#include "../util/log.hpp"

// The overlay is installed by patching Import Address Table entries, never
// code. Two reasons:
//   * a 5-byte prologue jump can split an instruction and fault in the
//     trampoline (Win32 Exception 0xC0000005),
//   * AC reaches OpenGL through SDL, which resolves wglSwapBuffers with
//     GetProcAddress - an IAT scan cannot see that, but the exe does import
//     SDL_GL_SwapWindow directly.
//
// Hooked imports (first match wins per module): SDL_GL_SwapWindow,
// SDL_GL_SwapBuffers, wglSwapBuffers, SwapBuffers.

namespace {

using Fn1 = uintptr_t(WINAPI*)(void*);

Fn1 g_origSdlWindow = nullptr;
Fn1 g_origSdlBuffers = nullptr;
Fn1 g_origWgl = nullptr;
Fn1 g_origGdi = nullptr;

bool g_inFrame = false;
int g_hooked = 0;

void frame() {
    if (g_inFrame) return;
    g_inFrame = true;
    recoil::tick();
    esp::tick();
    aimbot::tick();
    g_inFrame = false;

    // Heartbeat: proves the hook is reached even in the menu (no local player).
    static DWORD last = 0;
    const DWORD now = GetTickCount();
    if (now - last > 5000) {
        last = now;
        acl::log::info("hook tick | gl ctx %p",
                       reinterpret_cast<void*>(wglGetCurrentContext()));
    }
}

uintptr_t WINAPI detSdlWindow(void* a) {
    frame();
    return g_origSdlWindow ? g_origSdlWindow(a) : 0;
}
uintptr_t WINAPI detSdlBuffers(void* a) {
    frame();
    return g_origSdlBuffers ? g_origSdlBuffers(a) : 0;
}
uintptr_t WINAPI detWgl(void* a) {
    frame();
    return g_origWgl ? g_origWgl(a) : 0;
}
uintptr_t WINAPI detGdi(void* a) {
    frame();
    return g_origGdi ? g_origGdi(a) : 0;
}

struct Target {
    const char* name;
    void* detour;
    void** original;
};

Target g_targets[] = {
    {"SDL_GL_SwapWindow", reinterpret_cast<void*>(&detSdlWindow),
     reinterpret_cast<void**>(&g_origSdlWindow)},
    {"SDL_GL_SwapBuffers", reinterpret_cast<void*>(&detSdlBuffers),
     reinterpret_cast<void**>(&g_origSdlBuffers)},
    {"wglSwapBuffers", reinterpret_cast<void*>(&detWgl),
     reinterpret_cast<void**>(&g_origWgl)},
    {"SwapBuffers", reinterpret_cast<void*>(&detGdi),
     reinterpret_cast<void**>(&g_origGdi)},
};

const Target* findTarget(const char* name) {
    for (const Target& t : g_targets) {
        if (std::strcmp(t.name, name) == 0) return &t;
    }
    return nullptr;
}

bool patchEntry(IMAGE_THUNK_DATA* slot, const Target& target) {
    void* current = reinterpret_cast<void*>(slot->u1.Function);
    if (!current || current == target.detour) return false;
    DWORD oldProtect = 0;
    if (!VirtualProtect(&slot->u1.Function, sizeof(void*), PAGE_READWRITE,
                        &oldProtect))
        return false;
    *target.original = current;
    slot->u1.Function = reinterpret_cast<ULONG_PTR>(target.detour);
    VirtualProtect(&slot->u1.Function, sizeof(void*), oldProtect, &oldProtect);
    return true;
}

const char* importName(BYTE* base, IMAGE_THUNK_DATA* thunk) {
    if (thunk->u1.Ordinal & IMAGE_ORDINAL_FLAG) return nullptr;
    auto* byName = reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(
        base + thunk->u1.AddressOfData);
    return reinterpret_cast<const char*>(byName->Name);
}

int hookModule(HMODULE module, const char* moduleName) {
    BYTE* base = reinterpret_cast<BYTE*>(module);
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return 0;

    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return 0;

    const IMAGE_DATA_DIRECTORY& dir =
        nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress || !dir.Size) return 0;

    int hooked = 0;
    auto* desc =
        reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress);
    for (; desc->Name; ++desc) {
        if (!desc->OriginalFirstThunk) continue;

        auto* names = reinterpret_cast<IMAGE_THUNK_DATA*>(
            base + desc->OriginalFirstThunk);
        auto* iat = reinterpret_cast<IMAGE_THUNK_DATA*>(base + desc->FirstThunk);

        for (; names->u1.AddressOfData; ++names, ++iat) {
            const char* name = importName(base, names);
            if (!name) continue;
            const Target* target = findTarget(name);
            if (!target) continue;
            if (patchEntry(iat, *target)) {
                acl::log::info("patched %s!%s", moduleName, name);
                ++hooked;
            }
        }
    }
    return hooked;
}

int scanAllModules(HMODULE self) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32,
                                           GetCurrentProcessId());
    if (snap == INVALID_HANDLE_VALUE) return 0;

    int hooked = 0;
    MODULEENTRY32 me{};
    me.dwSize = sizeof(me);
    if (Module32First(snap, &me)) {
        do {
            if (me.hModule == self) continue;
            hooked += hookModule(me.hModule, me.szModule);
        } while (Module32Next(snap, &me));
    }
    CloseHandle(snap);
    return hooked;
}

DWORD WINAPI watchThread(LPVOID self) {
    for (;;) {
        Sleep(2000);
        const int added = scanAllModules(static_cast<HMODULE>(self));
        if (added > 0) acl::log::info("late IAT hooks: %d", added);
    }
    return 0;
}

} // namespace

namespace acl {

bool installOverlay() {
    HMODULE self = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                           GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCSTR>(&installOverlay), &self);

    g_hooked = scanAllModules(self);
    log::info("IAT hooks: %d (sdlWin=%p sdlBuf=%p wgl=%p gdi=%p)", g_hooked,
              reinterpret_cast<void*>(g_origSdlWindow),
              reinterpret_cast<void*>(g_origSdlBuffers),
              reinterpret_cast<void*>(g_origWgl),
              reinterpret_cast<void*>(g_origGdi));

    // Modules can be loaded after us (video init); keep looking.
    HANDLE thread = CreateThread(nullptr, 0, watchThread, self, 0, nullptr);
    if (thread) CloseHandle(thread);

    return g_hooked > 0;
}

} // namespace acl
