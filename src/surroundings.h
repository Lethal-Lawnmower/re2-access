// SPDX-License-Identifier: GPL-3.0-only
// What the player has seen: doors, items and things to use. Like a sighted player, it remembers what was in view once,
// and knows nothing of what was not. Only from the game's own thread.
#pragma once
#include <string>
#include <vector>
#include "nav/pick_list.h"
namespace re2a::surroundings {
// A small part each time. area: the map the player is on, empty: unknown. free: not in a scene or a menu.
void on_frame(const nav::Spot& feet, bool pushing, const std::string& area, bool free);
void forget();                          // another game was loaded
std::vector<nav::Seen> landmarks_near(const nav::Spot& feet);  // typewriters and item boxes close by that were not seen yet
void reveal(const std::string& id);
std::vector<nav::Seen> seen();          // without distances
bool item_at(const nav::Spot& at);      // does something to pick up lie there? For the guide, not to be said
// The id changes with what is seen of the thing, such as a switch turned on. prompt: how its sign wants the button
// pressed when that is not a plain press, such as "hold Cross"; said in place of the button.
struct Reach { std::string id, name; nav::Spot at; bool item = false; std::string prompt; };
std::vector<Reach> within_reach();      // what the game offers to take or use right now, with its sign on the screen
std::string message_named(const std::string& name);  // a text of the game by its name; empty when there is none
}
