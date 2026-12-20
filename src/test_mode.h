// SPDX-License-Identifier: GPL-3.0-only
// For trying out the mod only: refills health and ammunition. Off unless settings.ini says test_mode=1 under [testing].
#pragma once
#include <cstdint>
#include <string>
namespace re2a::test_mode {
void open(const std::wstring& file);
bool on();
void on_frame(uint32_t now);  // only while the game itself runs, from its own thread
}
