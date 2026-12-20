// SPDX-License-Identifier: GPL-3.0-only
// Says on a thread of its own that the game is still loading, or that it has stopped. Works while the game stands still.
#pragma once
#include <string>
namespace re2a::watch {
void start(const std::wstring& settings);  // [watch] freeze=1 in settings.ini: also says when the game has stopped; off by default, not in the options
void picture();              // the game made one
void loading(int percent);   // its loading screen is shown; -1: without a number
}
