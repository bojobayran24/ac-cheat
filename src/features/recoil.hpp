#pragma once

namespace recoil {

// Cancels AssaultCube's view kick by holding player1->pitchvel at zero.
// weapon::attackphysics() writes pitchvel on every shot, and the physics step
// turns it into the upward camera kick -- so it is re-zeroed after every frame.
void tick();

} // namespace recoil
