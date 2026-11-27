#pragma once

namespace ui {

struct Stats {
    int players = 0;
    int drawn = 0;
    int health = 0;
    int team = 0; // local team: 0 = CLA, 1 = RVSF
    int cla = 0;  // enemies drawn on CLA
    int rvsf = 0; // enemies drawn on RVSF
};

// Panel drawn in the top-left corner: toggles, team, live counters and hotkeys.
void menu(int screenW, int screenH, const Stats& stats);

} // namespace ui
