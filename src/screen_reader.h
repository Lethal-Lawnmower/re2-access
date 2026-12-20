// SPDX-License-Identifier: GPL-3.0-only
// Reads the game's drawn GUI trees and speaks what changed.
#pragma once
#include <string>
namespace re2a::screen_reader {
void start(const std::wstring& directory);
bool on_draw(void* gui, void* context);  // on the game's drawing threads
void on_frame();
}
