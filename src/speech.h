// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <string>
// Speech through Prism only, on its own thread so the game never waits for it.
namespace re2a::speech {
void start(const std::wstring& mod_directory);
void say(const std::string& text, bool interrupt);
// Silence at once; also drops what waits to be spoken.
void stop();
// Account names are spoken but must not reach the log.
void hide_in_log(const std::string& name);
}
