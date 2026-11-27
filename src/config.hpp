#pragma once

namespace cfg {

// ---- toggles -------------------------------------------------------------
inline bool esp = true;
inline bool espBox = true;
inline bool espHealthBar = true;
inline bool espNames = true;
inline bool espTeamLabel = true;
inline bool espSnaplines = false;
inline bool enemiesOnly = true; // draw/lock only the opposite team (F3)
inline bool uiVisible = true;

inline bool aimbot = false;
inline bool noRecoil = true; // F5: hold player1->pitchvel at 0

// ---- aim ----------------------------------------------------------------
inline int aimKey = VK_LCONTROL; // hold to aim
inline float aimFov = 25.0f;     // degrees around the crosshair (F9/F10)
inline float aimSmooth = 6.0f;   // 1 = instant, higher = slower (F6/F7)
inline float aimDistance = 250.0f;
inline float aimMaxSpeed = 180.0f; // max turn rate in smooth mode (deg/s)

// 0 = smooth (adaptive, looks human), 1 = snap (instant on target)
inline int aimMode = 0;
inline bool aimSticky = false;   // false = always the closest to the crosshair
inline bool aimAdaptive = true;  // acquire fast, track gently

// ---- hotkeys ------------------------------------------------------------
inline int hotkeyEsp = VK_F1;
inline int hotkeyAim = VK_F2;
inline int hotkeyTeam = VK_F3;
inline int hotkeyUi = VK_F4;
inline int hotkeyRecoil = VK_F5;
inline int hotkeySmoothDown = VK_F6; // smoother
inline int hotkeySmoothUp = VK_F7;   // snappier
inline int hotkeyMode = VK_F8;       // smooth / snap
inline int hotkeyFovDown = VK_F9;
inline int hotkeyFovUp = VK_F10;

} // namespace cfg
