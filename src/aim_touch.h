// SPDX-License-Identifier: GPL-3.0-only
// Aiming by touch: the heartbeat, aiming by turning the pad, and the game's own rumble kept out of the way while playing.
#pragma once
namespace re2a::aim_touch {
void start();      // hooks of the rumble
void on_frame();   // after the guidance, which looks at the enemies
void preview(int setting);  // it was changed: one beat to feel it, or the thud
}
