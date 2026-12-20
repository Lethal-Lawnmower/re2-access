// SPDX-License-Identifier: GPL-3.0-only
// The sound of enemies: where the nearest one is, and while aiming, how near the sights are to it.
// Only for enemies the player has in view, had a moment ago, or that are close enough to be heard; one that is
// dead makes no sound, one that lies on the floor alive does, unless the player has switched that off. Only from the game's own thread.
#pragma once
#include <cstdint>
#include <optional>
#include <vector>
#include "aim_feel.h"
#include "heartbeat.h"
#include "nav/walk_map.h"
namespace re2a::enemies {
struct Beep { nav::Spot at; uint32_t pause; };  // sound there now; the next one after so many ms
// Ask in every picture. `aiming`: the weapon is raised.
std::optional<Beep> on_frame(const nav::Spot& feet, bool aiming, uint32_t now);
// While aiming: all enemies in view, as they are in this moment. Call after on_frame, in the same picture.
std::vector<aim_feel::Target> sights(uint32_t now);
// The way from the sights to the part of that enemy the player has chosen (settings::Target), or to the nearest part of it
// that can be hit when that one is hidden. In the same picture as sights().
std::optional<heartbeat::Aim> aim(const aim_feel::Target& enemy, int part);
// Something leads the aim now: the sound of the nearest enemy waits.
void hush(uint32_t now);
// An enemy in view has just dropped to the floor, or is getting up from it. right: degrees off the middle of the picture, right positive.
struct Change { float away, right; };
std::optional<Change> take_fall();
std::optional<Change> take_rise();
void forget();
}
