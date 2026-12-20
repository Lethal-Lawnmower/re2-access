// SPDX-License-Identifier: GPL-3.0-only
// The story's progress for the play log: the game's named flags, what checks and sets them, objectives, scenes, items in hand.
// A route needs this to know what opens what. The files hold spoilers; nothing of it is spoken.
#pragma once
namespace re2a::play_story {
void start();        // hooks
void read_flags();   // a slice of all flags, FLAG on change
void write_rules();  // a slice of the loaded objects, RULE: which flags and items they ask for, set or give
void write_story();  // STORY, OBJECTIVE, EVENT, INVENTORY on change
}
