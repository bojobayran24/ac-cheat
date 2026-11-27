#include "aimbot.hpp"

#include <windows.h>
#include <cmath>

#include "../config.hpp"
#include "../sdk/game.hpp"
#include "../util/log.hpp"

namespace {

// View direction in AC 1.3.0.2:
//   forward = ( sin(yaw)cos(pitch), -cos(yaw)cos(pitch), sin(pitch) )
// so the inverse is:
void anglesTo(const ac::Vec3& eye, const ac::Vec3& target, float& yaw,
              float& pitch) {
    const ac::Vec3 d = target - eye;
    yaw = std::atan2(d.x, -d.y) * ac::kRadToDeg;
    pitch = std::atan2(d.z, std::sqrt(d.x * d.x + d.y * d.y)) * ac::kRadToDeg;
}

uintptr_t g_target = 0; // only used when cfg::aimSticky

// An entity we are allowed to shoot at.
bool isEnemy(const ac::Player& e, const ac::Player& me) {
    if (!e.valid() || e.health() <= 0) return false;
    if (e.p == me.p) return false;
    if (cfg::enemiesOnly && e.team() == me.team()) return false;
    return true;
}

// Angle (degrees) between the current view and a world point = distance from
// the crosshair, which is exactly what "closest to the crosshair" means.
float crosshairAngle(const ac::Player& me, const ac::Vec3& eye,
                     const ac::Vec3& target) {
    float yaw, pitch;
    anglesTo(eye, target, yaw, pitch);
    const float dy = ac::angleDelta(yaw, me.yaw());
    const float dp = pitch - me.pitch();
    return std::sqrt(dy * dy + dp * dp);
}

} // namespace

namespace aimbot {

void tick() {
    static DWORD lastTick = 0;
    const DWORD now = GetTickCount();
    float dt = (now - lastTick) / 1000.0f;
    lastTick = now;
    if (dt <= 0.0f || dt > 0.25f) dt = 1.0f / 60.0f;

    if (!cfg::aimbot) {
        g_target = 0;
        return;
    }
    if (!(GetAsyncKeyState(cfg::aimKey) & 0x8000)) return;
    if (!ac::game::base() || !ac::game::focused()) return;

    ac::Player me = ac::game::localPlayer();
    if (!me.valid() || me.health() <= 0) return;

    const uintptr_t begin = ac::game::playerList();
    const int count = ac::game::playerCount(begin);
    if (count <= 0) return;

    const ac::Vec3 eye = me.head();

    // ---------------------------------------------------------------- target
    // Sticky mode only wins when it is still a valid, near target; otherwise
    // the winner is always the enemy with the smallest angle to the crosshair.
    ac::Vec3 target{};
    bool haveTarget = false;
    float targetAngle = 0.0f;

    if (cfg::aimSticky && g_target) {
        const ac::Player e{g_target};
        if (isEnemy(e, me) && ac::length3d(e.head() - eye) <= cfg::aimDistance) {
            const float angle = crosshairAngle(me, eye, e.head());
            if (angle <= cfg::aimFov * 1.5f) {
                target = e.head();
                targetAngle = angle;
                haveTarget = true;
            }
        }
        if (!haveTarget) g_target = 0;
    }

    if (!haveTarget) {
        float bestAngle = cfg::aimFov;
        float bestDist = 0.0f;
        uintptr_t bestAddr = 0;
        for (int i = 0; i < count; ++i) {
            uintptr_t addr = 0;
            if (!ac::safePtr(begin + 4 * i, addr)) break;
            if (!addr) continue;

            const ac::Player e{addr};
            if (!isEnemy(e, me)) continue;

            const ac::Vec3 head = e.head();
            const float dist = ac::length3d(head - eye);
            if (dist > cfg::aimDistance) continue;

            const float angle = crosshairAngle(me, eye, head);
            if (angle < bestAngle) {
                bestAngle = angle;
                bestDist = dist;
                bestAddr = addr;
                target = head;
                targetAngle = angle;
                haveTarget = true;
            }
        }
        if (haveTarget && cfg::aimSticky) g_target = bestAddr;
    }

    if (!haveTarget) {
        g_target = 0;
        return;
    }

    // ------------------------------------------------------------- smooth
    float wantYaw, wantPitch;
    anglesTo(eye, target, wantYaw, wantPitch);
    const float dy = ac::angleDelta(wantYaw, me.yaw());
    const float dp = wantPitch - me.pitch();
    const float total = std::sqrt(dy * dy + dp * dp);

    // Close enough: stop nudging so the view does not micro-jitter.
    if (total < 0.22f) return;

    float k;
    if (cfg::aimMode == 1) {
        k = 1.0f; // snap
    } else {
        const float smooth = cfg::aimSmooth < 1.0f ? 1.0f : cfg::aimSmooth;
        // aimSmooth = frames needed at 60 fps; independent of the real fps.
        k = 1.0f - std::exp(-dt * (60.0f / smooth));
        if (cfg::aimAdaptive) {
            // Far off the crosshair -> pull fast. Almost on target -> settle
            // gently, which is what makes it look human.
            if (total > 10.0f)
                k *= 2.4f;
            else if (total > 4.0f)
                k *= 1.6f;
            else if (total < 1.5f)
                k *= 0.55f;
        }
    }
    if (k > 1.0f) k = 1.0f;
    if (k < 0.02f) k = 0.02f;

    float stepYaw = dy * k;
    float stepPitch = dp * k;

    // Cap the turn *rate*, not just the per-frame step: at 180 fps a 0.37
    // factor on a 24-degree target would otherwise snap in ~30 ms. Smooth mode
    // turns at most aimMaxSpeed deg/s, which keeps the pull readable.
    const float maxDeg =
        (cfg::aimMode == 1 ? 900.0f : cfg::aimMaxSpeed) * dt;
    const float stepLen = std::sqrt(stepYaw * stepYaw + stepPitch * stepPitch);
    if (stepLen > maxDeg && stepLen > 1e-4f) {
        const float scale = maxDeg / stepLen;
        stepYaw *= scale;
        stepPitch *= scale;
    }

    float newPitch = me.pitch() + stepPitch;
    if (newPitch > 89.0f) newPitch = 89.0f;
    if (newPitch < -89.0f) newPitch = -89.0f;

    me.setAngles(me.yaw() + stepYaw, newPitch);

    // Proof that the lock is working, at most every 3 s.
    static DWORD lastLog = 0;
    if (now - lastLog > 3000) {
        lastLog = now;
        const float remaining = std::sqrt(
            std::pow(ac::angleDelta(wantYaw, me.yaw()), 2) +
            std::pow(wantPitch - me.pitch(), 2));
        acl::log::info(
            "aim lock | angle %.2f deg | left %.2f | k %.2f | smooth %.1f | "
            "fov %.0f | %s",
            targetAngle, remaining, k, cfg::aimSmooth, cfg::aimFov,
            cfg::aimMode == 1 ? "snap" : "smooth");
    }
}

} // namespace aimbot
