#include "menu.hpp"

#include <windows.h>
#include <GL/gl.h>

#include "../config.hpp"
#include "../sdk/game.hpp"
#include "font.hpp"

namespace ui {
namespace {

void quad(float x, float y, float w, float h, float r, float g, float b,
          float a) {
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
}

void border(float x, float y, float w, float h, float r, float g, float b,
            float a) {
    glColor4f(r, g, b, a);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
}

void stateLine(float x, float y, const char* label, bool on, int key) {
    text(x, y, 0.75f, 0.80f, 0.85f, "%s", label);
    text(x + 160.0f, y, on ? 0.30f : 0.90f, on ? 1.00f : 0.35f,
         on ? 0.45f : 0.35f, "%s", on ? "ON" : "OFF");
    text(x + 270.0f, y, 0.45f, 0.50f, 0.55f, "[F%d]", key - VK_F1 + 1);
}

void teamChip(float x, float y, int team) {
    float r, g, b;
    ac::teamColour(team, r, g, b);
    quad(x, y - 11.0f, 8.0f, 12.0f, r, g, b, 1.0f);
    border(x, y - 11.0f, 8.0f, 12.0f, 0.9f, 0.9f, 0.9f, 0.7f);
}

} // namespace

void menu(int screenW, int screenH, const Stats& s) {
    const float x = 14.0f;
    const float y = 14.0f;
    const float w = 400.0f;
    const float h = 236.0f;

    quad(x, y, w, h, 0.03f, 0.05f, 0.07f, 0.72f);
    border(x, y, w, h, 0.20f, 0.85f, 1.00f, 0.85f);
    quad(x, y, w, 22.0f, 0.10f, 0.35f, 0.45f, 0.85f);

    text(x + 10.0f, y + 16.0f, 0.60f, 1.00f, 1.00f, "ac_cheat  |  AC 1.3.0.2");
    text(x + 320.0f, y + 16.0f, 0.55f, 0.75f, 0.80f, "F4 hide");

    float ly = y + 40.0f;
    stateLine(x + 12.0f, ly, "ESP", cfg::esp, cfg::hotkeyEsp);
    ly += 20.0f;
    stateLine(x + 12.0f, ly, "AIMBOT", cfg::aimbot, cfg::hotkeyAim);
    ly += 20.0f;
    stateLine(x + 12.0f, ly, "ENEMIES ONLY", cfg::enemiesOnly,
              cfg::hotkeyTeam);
    ly += 20.0f;
    stateLine(x + 12.0f, ly, "NO RECOIL", cfg::noRecoil, cfg::hotkeyRecoil);
    ly += 26.0f;

    // You are on <team>; the enemies on each team are counted separately.
    float tr, tg, tb;
    ac::teamColour(s.team, tr, tg, tb);
    text(x + 12.0f, ly, 0.65f, 0.70f, 0.75f, "you");
    teamChip(x + 42.0f, ly, s.team);
    text(x + 56.0f, ly, tr, tg, tb, "%s", ac::teamName(s.team));

    text(x + 210.0f, ly, 0.65f, 0.70f, 0.75f, "enemies %d", s.drawn);
    ly += 17.0f;
    text(x + 12.0f, ly, 0.70f, 0.35f, 0.35f, "CLA %d", s.cla);
    text(x + 110.0f, ly, 0.35f, 0.55f, 0.95f, "RVSF %d", s.rvsf);
    ly += 20.0f;

    text(x + 12.0f, ly, 0.65f, 0.70f, 0.75f,
         "players %d   drawn %d   screen %dx%d", s.players, s.drawn, screenW,
         screenH);
    ly += 18.0f;
    text(x + 12.0f, ly, 0.65f, 0.70f, 0.75f,
         "local hp %d   aim key 0x%02X", s.health, cfg::aimKey);
    ly += 17.0f;
    text(x + 12.0f, ly, 0.55f, 0.85f, 0.65f,
         "aim: %s  smooth %.0f  fov %.0f   [F6/F7] [F8] [F9/F10]",
         cfg::aimMode == 1 ? "snap" : "smooth", cfg::aimSmooth, cfg::aimFov);
}

} // namespace ui
