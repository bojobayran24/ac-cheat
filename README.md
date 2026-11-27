# ac-cheat

An internal overlay for **AssaultCube 1.3.0.2** (32-bit `ac_client.exe`) with an
in-game panel, a team-aware ESP, a smoothed aimbot and a no-recoil module.

Everything is a single 32-bit DLL that is injected into the client. The overlay
is installed by **patching Import Address Table entries only** — no code is
overwritten, so there is no trampoline to fault in.

> Scope: offline, single-player and your own private servers. No anti-cheat
> bypass, no kernel driver, no packed loader. See [Scope & disclaimer](#scope--disclaimer).

---

## Contents

- [Features](#features)
- [Hotkeys](#hotkeys)
- [Architecture](#architecture)
- [Build](#build)
- [Inject and run](#inject-and-run)
- [How the overlay is hooked](#how-the-overlay-is-hooked)
- [Offsets](#offsets)
- [Verification](#verification)
- [Tools](#tools)
- [Known limitations](#known-limitations)
- [Scope and disclaimer](#scope--disclaimer)

---

## Features

| Module | What it does |
|---|---|
| **ESP** | Draws **enemies only** (local team filtered out), coloured by team — `CLA` red, `RVSF` blue — with a full box plus solid corner brackets, a health bar, `NAME [hp]` and a team label above every target. Optional snaplines. |
| **Aimbot** | Targets the enemy **closest to the crosshair** (smallest view angle, ties broken by distance), with adaptive smoothing, a turn-rate cap, a `snap` mode and live FOV/smoothing keys. Enemy-only by default. |
| **No recoil** | Holds `player1->pitchvel` at `0` every frame, so AC's upward camera kick never reaches the view. Bullet spread is untouched. |
| **In-game panel** | Top-left status panel: toggles, your team, per-team enemy counts, live `players` / `drawn` counters, health, aim settings. |
| **Logging** | Console window plus `build/ac_cheat.log` (opened shared), so an injection can be confirmed without looking at the screen. |

## Hotkeys

| Key | Action |
|---|---|
| `F1` | ESP on/off |
| `F2` | Aimbot on/off |
| `F3` | Enemies-only on/off |
| `F4` | Show/hide the in-game panel |
| `F5` | No recoil on/off |
| `F6` / `F7` | Aim smoothing slower / faster (1–20) |
| `F8` | Aim mode: `smooth` ↔ `snap` |
| `F9` / `F10` | Aim FOV −/+ 5° |
| hold `Left Ctrl` | Aim at the locked target |

All defaults live in [`src/config.hpp`](src/config.hpp).

## Architecture

```
ac_cheat/
├─ build.bat                MSVC x86 build -> build/ac_cheat.dll + build/inject.exe
├─ src/
│  ├─ dllmain.cpp           DllMain, bootstrap thread, console + log, first hook install
│  ├─ config.hpp            every toggle, aim setting and hotkey
│  ├─ sdk/
│  │  ├─ offsets.hpp        all RVAs and struct field offsets, one place to update
│  │  ├─ game.hpp           module base, playerent reader, W2S, team helpers
│  │  └─ math.hpp           Vec3, angle helpers
│  ├─ hooks/
│  │  └─ gl_hook.cpp        IAT hook of SDL_GL_SwapWindow (+ fallbacks), frame pump
│  ├─ features/
│  │  ├─ esp.cpp            entity pass, boxes, bars, labels, panel, hotkeys
│  │  ├─ aimbot.cpp         target selection, adaptive smoothing, angle write
│  │  └─ recoil.cpp         no recoil (pitchvel)
│  ├─ ui/
│  │  ├─ font.cpp           GDI font baked into GL display lists
│  │  └─ menu.cpp           status panel
│  └─ util/
│     └─ log.cpp            AllocConsole + shared file logger
├─ tools/
│  ├─ inject.cpp            minimal 32-bit LoadLibrary injector
│  ├─ shot.ps1              capture the game window to a PNG
│  └─ dev/                  offline probes (aim / recoil A-B tests)
└─ build/                   build output (git-ignored)
```

The frame pump runs from the hooked swap call: `recoil::tick()` → `esp::tick()` →
`aimbot::tick()`, once per rendered frame, guarded against re-entry.

## Build

Requirements: **Visual Studio 2022** (or any MSVC with the x86 toolset). No
external libraries beyond `opengl32`, `gdi32`, `user32`.

```bat
build.bat
```

The script locates VS (via `vswhere`, with a fallback path), calls
`vcvarsall.bat x86` and compiles:

- `build\ac_cheat.dll` — the overlay (x86, matching the 32-bit client)
- `build\inject.exe` — a small injector

Close the game before rebuilding: a loaded DLL is locked and the link fails with
`LNK1104`.

## Inject and run

```bat
build\inject.exe ac_client.exe build\ac_cheat.dll
```

Then join an offline match and add bots. A console titled `ac_cheat` appears and
`build\ac_cheat.log` records status. AssaultCube stops rendering while its window
is in the background, so the overlay only updates when the game has focus.

## How the overlay is hooked

Only IAT entries are patched. Target order: `SDL_GL_SwapWindow`,
`SDL_GL_SwapBuffers`, `wglSwapBuffers`, `SwapBuffers`.

- SDL resolves `wglSwapBuffers` through `GetProcAddress`, so the OpenGL entry is
  only visible in the IAT of `opengl32.dll` / `SDL2.dll`; `ac_client.exe` imports
  `SDL_GL_SwapWindow` directly, and that is the hit that actually fires.
- A watcher thread rescans every 2 s for modules that load later.
- Drawing is skipped when `wglGetCurrentContext()` is null, and every entity slot
  is validated with `IsBadReadPtr` before it is dereferenced.

The earlier revision patched a 5-byte prologue jump into `wglSwapBuffers`. That
splits an instruction when the prologue is shorter than the jump, which faulted
inside the trampoline with `0xC0000005`. IAT hooking removed that failure mode.

## Offsets

All values are RVAs from `ac_client.exe` (base `0x400000`) and were read live
from build `1.3.0.2`.

| Symbol | RVA | Type |
|---|---|---|
| `dwLocalPlayer` (`player1`) | `0x17E0A8` | `playerent*` |
| `dwLocalPlayer2` | `0x18AC00` | `playerent*` (same object) |
| `dwPlayerList` | `0x18AC04` | `playerent**` (slot 0 is normally null) |
| `dwPlayerCount` | `0x18AC0C` | `int` — real player count |
| `dwViewMatrix` | `0x17DFD0` | `float[16]`, column-major |
| `dwFov` | `0x18A7CC` | `float` |

`playerent` fields:

| Field | Offset | Type / notes |
|---|---|---|
| head (eye / aim point) | `0x004` | vec3, z up |
| origin (feet) | `0x028` | vec3, z up |
| yaw | `0x034` | float, degrees |
| pitch | `0x038` | float, degrees |
| roll | `0x03C` | float |
| pitchvel (recoil kick) | `0x040` | float, written by `weapon::attackphysics()` |
| health | `0x0EC` | int32 |
| armour | `0x0F0` | int32 |
| magazine | `0x140` | int32 |
| name | `0x205` | char[16] |
| team | `0x30C` | int32: `0` = CLA, `1` = RVSF |

Notes from the live checks:

- `0x18AC08` is **not** the vector size (it held `8` in a 4-player match); the
  size is the plain `int` at `0x18AC0C`.
- `0x30D` is the high byte of the team `int`, which is why reading it as a
  `uint8` always returned `0`.
- World-to-screen uses `dwViewMatrix` directly: feeding it the local head point
  returns clip `(0, 0, w)`, i.e. the crosshair.

## Verification

Measured on the running client, not assumed:

| Check | Evidence |
|---|---|
| Injection | `LoadLibraryA -> 0x64A50000`, module listed, game stays alive |
| Overlay hook | `patched ac_client.exe!SDL_GL_SwapWindow`, `hook tick | gl ctx 00030000` |
| Entity list | `overlay 1920x1080 | players 12 | drawn 6 | you RVSF | enemies CLA 6 RVSF 0` |
| Team field | 24-player match: 12 players at `0x30C == 0`, 12 at `1`, local shares its teammates' value |
| ESP on screen | red `CLA` box on the only enemy while the local player was RVSF; teammates not drawn |
| Panel text | `ui panel drawn | text font ok` |
| No recoil | write test: `pitchvel = 40` → `0.000` after 120 ms with the feature on, `1.623` with it off |
| Aimbot smoothing | log: `angle 10.33 | k 0.33` on acquisition, `angle 0.45 | k 0.08` while locked |

## Tools

| Path | Purpose |
|---|---|
| `tools/inject.cpp` | `inject.exe <process.exe> <dll>` — 32-bit `LoadLibraryA` injector |
| `tools/shot.ps1` | capture the game window to a PNG for visual checks |
| `tools/dev/aim_test.py` | holds the aim key and samples yaw/pitch to show the lock converging |
| `tools/dev/recoil_write_test.py` | A/B proof that the no-recoil writer zeroes `pitchvel` |
| `tools/dev/recoil_probe.py` | diffs every `playerent` float while the trigger is held |
| `tools/dev/recoil_test.py` | fires with the feature on/off and reports `pitchvel` / pitch ranges |

The `tools/dev` scripts read process memory through a separate memory library and
are development aids, not part of the DLL.

## Known limitations

- The aimbot's angle math is verified from the log (angle, smoothing factor,
  convergence), but it has **not** been validated against hit registration on
  real opponents.
- No silent aim: the shot ray is derived from the camera view, so the crosshair
  always follows the target. Redirecting the outgoing `SV_SHOOT` message would
  be a separate, riskier feature.
- Bullet spread is not reduced; only the camera kick is removed.
- Offsets are tied to build `1.3.0.2`. After a game update, re-dump and edit
  `src/sdk/offsets.hpp` only.

## Scope and disclaimer

This project is for offline play, single-player bot matches and servers you own,
and for learning about IAT hooking and game structures. It contains no
anti-cheat bypass and no code that hides itself. Using it on public servers
breaks their rules — do not do that.
