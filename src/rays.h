// SPDX-License-Identifier: GPL-3.0-only
// Straight lines through the game's collision world, as its own code casts them. Only from the game's own thread.
#pragma once
#include <vector>
#include "game.h"
namespace re2a::rays {
enum class Filter { walls, doors, aim, damage };
struct Hit { game::Vec3 at, normal; float distance = 0; game::Object* collidable = nullptr; };  // the object only lives for this picture
// False when the ray could not be cast at all; an empty list means nothing is in the way. Nearest first.
bool cast(const game::Vec3& from, const game::Vec3& to, Filter filter, bool all, std::vector<Hit>& hits);
}
