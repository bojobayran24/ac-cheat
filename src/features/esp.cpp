#include "esp.hpp"

#include <windows.h>
#include <GL/gl.h>
#include <cmath>
#include <cstring>

#include "../config.hpp"
#include "../sdk/game.hpp"
#include "../ui/font.hpp"
#include "../ui/menu.hpp"
#include "../util/log.hpp"

namespace {

// --- hotkeys ---------------------------------------------------------------
void handleHotkeys() {
    static bool lastEsp = false, lastAim = false, lastTeam = false,
                lastUi = false, lastRecoil = false, lastSmoothDown = false,
                lastSmoothUp = false, lastMode = false, lastFovDown = false,
                lastFovUp = false;
    const bool espDown = (GetAsyncKeyState(cfg::hotkeyEsp) & 0x8000) != 0;
    const bool aimDown = (GetAsyncKeyState(cfg::hotkeyAim) & 0x8000) != 0;
    const bool teamDown = (GetAsyncKeyState(cfg::hotkeyTeam) & 0x8000) != 0;
    const bool uiDown = (GetAsyncKeyState(cfg::hotkeyUi) & 0x8000) != 0;
    const bool recoilDown =
        (GetAsyncKeyState(cfg::hotkeyRecoil) & 0x8000) != 0;
    const bool smoothDown =
        (GetAsyncKeyState(cfg::hotkeySmoothDown) & 0x8000) != 0;
    const bool smoothUp = (GetAsyncKeyState(cfg::hotkeySmoothUp) & 0x8000) != 0;
    const bool modeDown = (GetAsyncKeyState(cfg::hotkeyMode) & 0x8000) != 0;
    const bool fovDown = (GetAsyncKeyState(cfg::hotkeyFovDown) & 0x8000) != 0;
    const bool fovUp = (GetAsyncKeyState(cfg::hotkeyFovUp) & 0x8000) != 0;

    if (espDown && !lastEsp) {
        cfg::esp = !cfg::esp;
        acl::log::info("ESP: %s", cfg::esp ? "on" : "off");
    }
    if (aimDown && !lastAim) {
        cfg::aimbot = !cfg::aimbot;
        acl::log::info("aimbot: %s (hold key 0x%X to aim)",
                       cfg::aimbot ? "on" : "off", cfg::aimKey);
    }
    if (teamDown && !lastTeam) {
        cfg::enemiesOnly = !cfg::enemiesOnly;
        acl::log::info("enemies only: %s", cfg::enemiesOnly ? "on" : "off");
    }
    if (uiDown && !lastUi) {
        cfg::uiVisible = !cfg::uiVisible;
        acl::log::info("ui: %s", cfg::uiVisible ? "on" : "off");
    }
    if (recoilDown && !lastRecoil) {
        cfg::noRecoil = !cfg::noRecoil;
        acl::log::info("no recoil: %s", cfg::noRecoil ? "on" : "off");
    }
    if (smoothDown && !lastSmoothDown) {
        cfg::aimSmooth += 1.0f;
        if (cfg::aimSmooth > 20.0f) cfg::aimSmooth = 20.0f;
        acl::log::info("aim smooth: %.0f (higher = slower)", cfg::aimSmooth);
    }
    if (smoothUp && !lastSmoothUp) {
        cfg::aimSmooth -= 1.0f;
        if (cfg::aimSmooth < 1.0f) cfg::aimSmooth = 1.0f;
        acl::log::info("aim smooth: %.0f (higher = slower)", cfg::aimSmooth);
    }
    if (modeDown && !lastMode) {
        cfg::aimMode = cfg::aimMode == 0 ? 1 : 0;
        acl::log::info("aim mode: %s", cfg::aimMode == 1 ? "snap" : "smooth");
    }
    if (fovDown && !lastFovDown) {
        cfg::aimFov -= 5.0f;
        if (cfg::aimFov < 2.0f) cfg::aimFov = 2.0f;
        acl::log::info("aim fov: %.0f deg", cfg::aimFov);
    }
    if (fovUp && !lastFovUp) {
        cfg::aimFov += 5.0f;
        if (cfg::aimFov > 90.0f) cfg::aimFov = 90.0f;
        acl::log::info("aim fov: %.0f deg", cfg::aimFov);
    }
    lastEsp = espDown;
    lastAim = aimDown;
    lastTeam = teamDown;
    lastUi = uiDown;
    lastRecoil = recoilDown;
    lastSmoothDown = smoothDown;
    lastSmoothUp = smoothUp;
    lastMode = modeDown;
    lastFovDown = fovDown;
    lastFovUp = fovUp;
}

// --- primitives ------------------------------------------------------------
struct Box {
    float hx, hy, left, top, width, height;
    int health;
    int team;
    char name[24];
};

void line(float x1, float y1, float x2, float y2) {
    glVertex2f(x1, y1);
    glVertex2f(x2, y2);
}

void healthBar(float x, float y, float h, float fraction) {
    if (fraction < 0.0f) fraction = 0.0f;
    if (fraction > 1.0f) fraction = 1.0f;
    const float barH = h * fraction;

    glColor4f(0.05f, 0.05f, 0.05f, 0.65f);
    glVertex2f(x - 1.0f, y - 1.0f);
    glVertex2f(x + 4.0f, y - 1.0f);
    glVertex2f(x + 4.0f, y - 1.0f);
    glVertex2f(x + 4.0f, y + h + 1.0f);
    glVertex2f(x + 4.0f, y + h + 1.0f);
    glVertex2f(x - 1.0f, y + h + 1.0f);
    glVertex2f(x - 1.0f, y + h + 1.0f);
    glVertex2f(x - 1.0f, y - 1.0f);

    glColor4f(1.0f - fraction, fraction, 0.1f, 1.0f);
    glVertex2f(x, y + h - barH);
    glVertex2f(x + 3.0f, y + h - barH);
    glVertex2f(x + 3.0f, y + h - barH);
    glVertex2f(x + 3.0f, y + h);
    glVertex2f(x + 3.0f, y + h);
    glVertex2f(x, y + h);
    glVertex2f(x, y + h);
    glVertex2f(x, y + h - barH);
}

// --- entity pass -----------------------------------------------------------
// Collects only live enemies (team != local team, unless enemies-only is off).
int collect(const ac::Player& me, uintptr_t begin, int count, int sw, int sh,
            Box* out, int capacity, int& cla, int& rvsf) {
    int n = 0;
    cla = 0;
    rvsf = 0;
    for (int i = 0; i < count && n < capacity; ++i) {
        uintptr_t addr = 0;
        if (!ac::safePtr(begin + 4 * i, addr)) break;
        if (!addr || addr == me.p) continue;

        const ac::Player e{addr};
        if (!e.valid() || e.health() <= 0) continue;
        if (cfg::enemiesOnly && e.team() == me.team()) continue;

        float fx, fy, hx, hy;
        if (!ac::game::worldToScreen(e.origin(), fx, fy, sw, sh)) continue;
        if (!ac::game::worldToScreen(e.head(), hx, hy, sw, sh)) continue;

        float height = fy - hy;
        if (height < 4.0f || height > sh * 1.5f) {
            height = 60.0f;
            fy = hy + height;
        }
        if (fx < -400.0f || fx > sw + 400.0f || fy < -400.0f ||
            fy > sh + 400.0f)
            continue;

        Box& b = out[n++];
        b.hx = hx;
        b.hy = hy;
        b.width = height * 0.45f;
        b.height = height;
        b.left = hx - b.width * 0.5f;
        b.top = hy;
        b.health = e.health();
        b.team = e.team();
        e.name(b.name, sizeof(b.name));

        if (b.team == 1)
            ++rvsf;
        else
            ++cla;
    }
    return n;
}

} // namespace

namespace esp {

void tick() {
    handleHotkeys();

    if (!cfg::esp && !cfg::uiVisible) return;
    if (!ac::game::base() || !ac::game::focused()) return;
    if (!wglGetCurrentContext()) return; // no GL context: drawing would fault

    const ac::Player me = ac::game::localPlayer();
    if (!me.valid()) return;

    const uintptr_t begin = ac::game::playerList();
    const int count = ac::game::playerCount(begin);

    GLint viewport[4] = {0, 0, 0, 0};
    glGetIntegerv(GL_VIEWPORT, viewport);
    const int sw = viewport[2];
    const int sh = viewport[3];
    if (sw <= 0 || sh <= 0) return;

    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_LINE_BIT | GL_COLOR_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, sw, sh, 0.0, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    Box boxes[32];
    int cla = 0, rvsf = 0;
    const int drawn = cfg::esp
                          ? collect(me, begin, count, sw, sh, boxes, 32, cla,
                                    rvsf)
                          : 0;

    if (drawn > 0) {
        glLineWidth(2.0f);
        glBegin(GL_LINES);
        for (int i = 0; i < drawn; ++i) {
            const Box& b = boxes[i];
            float r, g, bl;
            ac::teamColour(b.team, r, g, bl);

            if (cfg::espBox) {
                // Full box, slightly transparent, plus solid corner brackets.
                glColor4f(r, g, bl, 0.45f);
                line(b.left, b.top, b.left + b.width, b.top);
                line(b.left + b.width, b.top, b.left + b.width, b.top + b.height);
                line(b.left + b.width, b.top + b.height, b.left, b.top + b.height);
                line(b.left, b.top + b.height, b.left, b.top);

                const float cx = b.width * 0.28f;
                const float cy = b.height * 0.28f;
                glColor4f(r, g, bl, 1.0f);
                line(b.left, b.top, b.left + cx, b.top);
                line(b.left, b.top, b.left, b.top + cy);
                line(b.left + b.width, b.top, b.left + b.width - cx, b.top);
                line(b.left + b.width, b.top, b.left + b.width, b.top + cy);
                line(b.left, b.top + b.height, b.left + cx, b.top + b.height);
                line(b.left, b.top + b.height, b.left, b.top + b.height - cy);
                line(b.left + b.width, b.top + b.height, b.left + b.width - cx,
                     b.top + b.height);
                line(b.left + b.width, b.top + b.height, b.left + b.width,
                     b.top + b.height - cy);
            }
            if (cfg::espHealthBar)
                healthBar(b.left - 6.0f, b.top, b.height, b.health / 100.0f);
            if (cfg::espSnaplines) {
                glColor4f(r, g, bl, 0.35f);
                line(sw * 0.5f, sh - 1.0f, b.hx, b.top + b.height);
            }
        }
        glEnd();
        glLineWidth(1.0f);

        if (cfg::espNames) {
            for (int i = 0; i < drawn; ++i) {
                const Box& b = boxes[i];
                float r, g, bl;
                ac::teamColour(b.team, r, g, bl);
                float ly = b.top - 6.0f;
                if (cfg::espTeamLabel) {
                    ui::text(b.left, ly, r, g, bl, "%s", ac::teamName(b.team));
                    ly -= 15.0f;
                }
                if (b.name[0])
                    ui::text(b.left, ly, 0.95f, 0.95f, 0.95f, "%s [%d]", b.name,
                             b.health);
            }
        }
    }

    if (cfg::uiVisible) {
        ui::Stats stats;
        stats.players = count;
        stats.drawn = drawn;
        stats.health = me.health();
        stats.team = me.team();
        stats.cla = cla;
        stats.rvsf = rvsf;
        ui::menu(sw, sh, stats);

        static bool loggedFont = false;
        if (!loggedFont) {
            loggedFont = true;
            acl::log::info("ui panel drawn | text font %s",
                           ui::ready() ? "ok" : "FAILED (boxes only)");
        }
    }

    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glPopAttrib();

    // Status line every ~3 s so an injection can be verified from the log.
    static DWORD last = 0;
    const DWORD now = GetTickCount();
    if (now - last > 3000) {
        last = now;
        acl::log::info(
            "overlay %dx%d | players %d | drawn %d | you %s | enemies CLA %d "
            "RVSF %d | hp %d | pitchvel %.2f (norecoil %s)",
            sw, sh, count, drawn, ac::teamName(me.team()), cla, rvsf,
            me.health(), me.pitchVel(), cfg::noRecoil ? "on" : "off");
    }
}

} // namespace esp
