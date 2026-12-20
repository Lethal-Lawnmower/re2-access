// SPDX-License-Identifier: GPL-3.0-only
// A detailed record of play for building navigation and fight cues: docs/play-log.md.
// It only reads the game. The files stay in <game>\re2_access\playlogs and hold game data: never publish them.
#pragma once
#include <string>
namespace re2a::play_log {
void start(const std::wstring& mod_directory);  // also hooks the game's hit code
void on_frame();                                // once per picture, on the game's own thread
}
