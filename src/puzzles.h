// SPDX-License-Identifier: GPL-3.0-only
// Speaks locks, panels and other things to operate that the game shows only as models and lights.
// Reads only what a player can see; see docs/puzzles.md. Only from the game's own thread.
#pragma once
namespace re2a::puzzles {
void on_frame();
bool in_use();  // a puzzle takes the buttons now
bool charge_ticks();  // an explosive is about to go off: nobody should be led to it
}
