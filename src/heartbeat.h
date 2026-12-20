// SPDX-License-Identifier: GPL-3.0-only
// The heartbeat that leads the aim, the user's design of 2026-12-19: slow and soft while cold, faster and stronger while
// warmer, racing on the point. Side: which way to turn. Pitch: high to aim higher, low to aim lower. No game in here.
#pragma once
#include <cstdint>
namespace re2a::heartbeat {
// Where the sights are off the point, degrees: right and up positive when the player has to go there. reach: how far
// off still hits, degrees.
struct Aim { float right = 0, up = 0, reach = 1; bool body = false; };  // body: a shot now would hit the enemy, if not the chosen part
struct Beat { float strength, side, hz; uint32_t pause; bool locked; };  // side 0 left, 1 right. pause: until the next beat, ms
Beat beat(const Aim& aim);
// Sticky sights: how far the stick may go, 0 to 1, when the sights are `edge` degrees beside an enemy (0: on it).
// The player still does all the turning; it only gets slow enough to notice the enemy and stop.
// strength: percent of the slowing in test 30, which the user found far too much; 0 is none.
float stick_limit(float edge, bool on_point, int strength);
}
