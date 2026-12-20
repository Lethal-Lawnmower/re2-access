// SPDX-License-Identifier: GPL-3.0-only
// Who hit whom, where and what came of it, taken from the game's own hit code.
#pragma once
#include <string>
#include "game.h"
namespace re2a::play_hits {
void start();
// A short name for an enemy that stays the same while it is loaded: "E3". Other objects: their own name.
std::string enemy_name(game::Object* controller);
std::string subject(game::Object* game_object);
void forget_enemy(game::Object* controller);
// The part a hit volume stands for: "D <part> <side> <priority>" for a place that can be hit, "A" for an attack, "-" otherwise.
std::string volume_kind(game::Object* user_data);
}
