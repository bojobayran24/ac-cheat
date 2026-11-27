#pragma once
#include <windows.h>
#include <cmath>
#include <cstdint>

#include "math.hpp"
#include "offsets.hpp"

namespace ac {

template <typename T>
inline T rd(uintptr_t addr) {
    return *reinterpret_cast<T*>(addr);
}

template <typename T>
inline void wr(uintptr_t addr, T value) {
    *reinterpret_cast<T*>(addr) = value;
}

// Reads a 32-bit pointer only if the address is mapped, so a stale/garbage
// list entry can never turn into an access violation.
inline bool safePtr(uintptr_t addr, uintptr_t& out) {
    if (!addr || IsBadReadPtr(reinterpret_cast<void*>(addr), sizeof(uint32_t)))
        return false;
    out = rd<uint32_t>(addr);
    return true;
}

// ---------------------------------------------------------------------------
// playerent
// ---------------------------------------------------------------------------
struct Player {
    uintptr_t p = 0;

    bool readable() const {
        return p != 0 && !IsBadReadPtr(reinterpret_cast<void*>(p), 0x320);
    }

    int health() const { return rd<int>(p + off::ent::health); }
    int armor() const { return rd<int>(p + off::ent::armor); }
    int ammo() const { return rd<int>(p + off::ent::ammo); }
    // 0 = CLA, 1 = RVSF. Stored as an int; reading the byte at 0x30D always
    // gives 0 because that is the high byte.
    int team() const {
        const int t = rd<int>(p + off::ent::team);
        return (t == 1) ? 1 : 0;
    }

    float yaw() const { return rd<float>(p + off::ent::yaw); }
    float pitch() const { return rd<float>(p + off::ent::pitch); }
    float pitchVel() const { return rd<float>(p + off::ent::pitchvel); }

    // Recoil kick. weapon::attackphysics() sets it on every shot.
    void setPitchVel(float v) const { wr<float>(p + off::ent::pitchvel, v); }

    void setAngles(float y, float pr) const {
        wr<float>(p + off::ent::yaw, y);
        wr<float>(p + off::ent::pitch, pr);
    }

    Vec3 origin() const {
        return Vec3{rd<float>(p + off::ent::origin + 0x00),
                    rd<float>(p + off::ent::origin + 0x04),
                    rd<float>(p + off::ent::origin + 0x08)};
    }

    Vec3 head() const {
        return Vec3{rd<float>(p + off::ent::head + 0x00),
                    rd<float>(p + off::ent::head + 0x04),
                    rd<float>(p + off::ent::head + 0x08)};
    }

    // Copies the NUL-terminated name into `out` (ASCII, capped).
    void name(char* out, int capacity) const {
        if (!out || capacity < 2) return;
        out[0] = '\0';
        if (!readable()) return;
        for (int i = 0; i < capacity - 1; ++i) {
            const char c = rd<char>(p + off::ent::name + i);
            if (!c) break;
            out[i] = c;
            out[i + 1] = '\0';
        }
    }

    // Readable, sane health, finite position inside the map bounds AC uses.
    bool valid() const {
        if (!readable()) return false;
        const int hp = health();
        if (hp < 0 || hp > 1000) return false;
        const Vec3 o = origin();
        if (!finite(o)) return false;
        if (std::fabs(o.x) > 1000.0f || std::fabs(o.y) > 1000.0f ||
            std::fabs(o.z) > 1000.0f)
            return false;
        return true;
    }
};

// ---------------------------------------------------------------------------
// global accessors
// ---------------------------------------------------------------------------
namespace game {

// Module handle, cached. 0 until ac_client.exe is mapped.
inline uintptr_t base() {
    static uintptr_t cached = 0;
    if (!cached) {
        cached = reinterpret_cast<uintptr_t>(GetModuleHandleA("ac_client.exe"));
    }
    return cached;
}

inline Player localPlayer() {
    const uintptr_t b = base();
    if (!b) return Player{};
    return Player{rd<uintptr_t>(b + off::dwLocalPlayer)};
}

inline uintptr_t playerList() {
    const uintptr_t b = base();
    if (!b) return 0;
    return rd<uintptr_t>(b + off::dwPlayerList);
}

// Layout verified on 1.3.0.2 by reading it live in a populated match:
//   dwPlayerList  (0x18AC04) -> playerent*[]   (slot 0 is normally null)
//   dwPlayerCount (0x18AC0C) -> int            (real player count, 26 -> 4)
//   dwPlayerListEnd (0x18AC08) is NOT the size; reading it gave 8.
inline int playerCount(uintptr_t begin) {
    const uintptr_t b = base();
    if (!b || !begin) return 0;
    const int n = rd<int>(b + off::dwPlayerCount);
    if (n <= 0 || n > 32) return 0;
    return n;
}

inline const float* viewMatrix() {
    return reinterpret_cast<const float*>(base() + off::dwViewMatrix);
}

// AC 1.3.0.2 stores the camera modelview in OpenGL column-major order.
// Verified: the local head point maps to clip (0, 0, w) -- the crosshair.
inline bool worldToScreen(const Vec3& w, float& sx, float& sy, int sw, int sh) {
    const float* m = viewMatrix();
    const float cx = m[0] * w.x + m[4] * w.y + m[8] * w.z + m[12];
    const float cy = m[1] * w.x + m[5] * w.y + m[9] * w.z + m[13];
    const float cw = m[3] * w.x + m[7] * w.y + m[11] * w.z + m[15];
    if (cw < 0.01f) return false; // at or behind the camera plane
    sx = (sw * 0.5f) * (1.0f + cx / cw);
    sy = (sh * 0.5f) * (1.0f - cy / cw);
    return true;
}

inline bool focused() {
    const HWND fg = GetForegroundWindow();
    if (!fg) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}

} // namespace game

// ---- teams ---------------------------------------------------------------
// CLA is team 0, RVSF is team 1 (AC's own convention, see the `curteam`
// command). The scoreboard draws CLA in red and RVSF in blue, and the ESP
// uses the same colours.
inline const char* teamName(int team) { return team == 1 ? "RVSF" : "CLA"; }

inline void teamColour(int team, float& r, float& g, float& b) {
    if (team == 1) { // RVSF
        r = 0.25f;
        g = 0.55f;
        b = 1.00f;
    } else { // CLA
        r = 1.00f;
        g = 0.25f;
        b = 0.25f;
    }
}

} // namespace ac
