#include "recoil.hpp"

#include <windows.h>
#include <cmath>

#include "../config.hpp"
#include "../sdk/game.hpp"
#include "../util/log.hpp"

namespace recoil {

void tick() {
    if (!cfg::noRecoil) return;
    if (!ac::game::base()) return;

    const ac::Player me = ac::game::localPlayer();
    if (!me.readable()) return;

    // AC writes pitchvel in weapon::attackphysics():
    //   owner->pitchvel = min(powf(shots/g.recoilincrease, 2) + g.recoilbase/10,
    //                         g.maxrecoil/10);
    // and the physics step decays it into a pitch kick. Clearing it every frame
    // removes that kick without touching the spread of the bullet itself.
    me.setPitchVel(0.0f);

    static bool logged = false;
    if (!logged) {
        logged = true;
        acl::log::info("no recoil: on (player1->pitchvel @0x%X held at 0)",
                       static_cast<unsigned>(ac::off::ent::pitchvel));
    }
}

} // namespace recoil
