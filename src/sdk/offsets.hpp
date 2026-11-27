#pragma once
#include <cstdint>

// AssaultCube 1.3.0.2 -- ac_client.exe (32-bit, default base 0x400000, ASLR on)
//
// Every RVA below was read live in the running client and cross-checked against
// the game state:
//   player1     -> health 100, armour 0, ammo 15 (pistol mag), name "unarmed",
//                  yaw 75.64 / pitch -1.61, origin z (height) == 0.00
//   view matrix -> the local head point transforms to the crosshair (0,0,w)
//   team        -> 24-player match: 12 players at 0x30C == 0, 12 at 1, local
//                  player and its own teammates share the same value
//
namespace ac::off {

// ---- module globals ------------------------------------------------------
constexpr uintptr_t dwLocalPlayer   = 0x17E0A8; // playerent*   (player1)
constexpr uintptr_t dwLocalPlayer2  = 0x18AC00; // playerent*   (second copy of player1)
constexpr uintptr_t dwPlayerList    = 0x18AC04; // playerent**  player array (slot 0 null)
constexpr uintptr_t dwPlayerCount   = 0x18AC0C; // int          real player count
constexpr uintptr_t dwPlayerListEnd = 0x18AC08; // int          unknown, held 8 -- NOT the size
constexpr uintptr_t dwViewMatrix    = 0x17DFD0; // float[16]    modelview matrix (column-major)
constexpr uintptr_t dwFov           = 0x18A7CC; // float        current fov

// ---- playerent fields ----------------------------------------------------
namespace ent {
constexpr uintptr_t head   = 0x004;  // vec3 (x, y, z-up) eye / aim point
constexpr uintptr_t origin = 0x028;  // vec3 (x, y, z-up) feet
constexpr uintptr_t yaw    = 0x034;  // float, degrees
constexpr uintptr_t pitch  = 0x038;  // float, degrees
constexpr uintptr_t roll   = 0x03C;  // float
constexpr uintptr_t pitchvel = 0x040; // float  recoil kick (physent::pitchvel)
                                      // zeroed by the no-recoil feature
constexpr uintptr_t health = 0x0EC;  // int32
constexpr uintptr_t armor  = 0x0F0;  // int32
constexpr uintptr_t ammo   = 0x140;  // int32, current magazine
constexpr uintptr_t name   = 0x205;  // char[16]
constexpr uintptr_t team   = 0x30C;  // int32: 0 = CLA, 1 = RVSF
                                     // (0x30D is the high byte of this int,
                                     //  which is why byte reads always gave 0)
} // namespace ent

} // namespace ac::off
