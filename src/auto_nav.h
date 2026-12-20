// SPDX-License-Identifier: GPL-3.0-only
// Leads the player to the game's current objective, and to the next one as soon as the story moves on.
#pragma once
#include <string>
namespace re2a::auto_nav {
void start(const std::wstring& mod_directory);  // reads maps and sounds on a thread of its own
void on_frame();                                // the game's own thread
void preview(int setting);                      // lets the player hear a changed volume
}
