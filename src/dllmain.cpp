#include <windows.h>
#include <cstdio>

#include "config.hpp"
#include "hooks/gl_hook.hpp"
#include "sdk/game.hpp"
#include "util/log.hpp"

namespace {

DWORD WINAPI bootstrap(LPVOID) {
    // Wait for the module to be mapped (DllMain runs before the exe is ready).
    for (int i = 0; i < 600 && !ac::game::base(); ++i) Sleep(100);

    acl::log::init();
    if (!ac::game::base()) {
        acl::log::info("ac_client.exe not found; giving up");
        return 0;
    }

    acl::log::info("ac_client.exe base = 0x%p",
                   reinterpret_cast<void*>(ac::game::base()));

    const ac::Player local = ac::game::localPlayer();
    if (local.valid()) {
        acl::log::info("player1 = 0x%p  health %d  team %d  yaw %.2f",
                       reinterpret_cast<void*>(local.p), local.health(),
                       static_cast<int>(local.team()), local.yaw());
    } else {
        acl::log::info("player1 not valid yet (menu / loading?)");
    }

    if (!acl::installOverlay()) {
        acl::log::info("overlay hook failed; nothing will be drawn");
        return 0;
    }

    acl::log::info("F1 = ESP %s | F2 = aimbot %s | F3 = enemies only %s",
                   cfg::esp ? "on" : "off", cfg::aimbot ? "on" : "off",
                   cfg::enemiesOnly ? "on" : "off");
    acl::log::info("hold aim key 0x%X to aim (config.hpp: cfg::aimKey)",
                   cfg::aimKey);
    return 0;
}

} // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        HANDLE thread =
            CreateThread(nullptr, 0, bootstrap, nullptr, 0, nullptr);
        if (thread) CloseHandle(thread);
    }
    return TRUE;
}
