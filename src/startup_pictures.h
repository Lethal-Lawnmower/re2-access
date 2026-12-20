// SPDX-License-Identifier: GPL-3.0-only
// The pictures shown while the game starts. They hold no text the game could give us, so what stands on them is written here.
#pragma once
#include <string>
namespace re2a {
// path: the texture, as the game names it. Empty for an unknown picture.
std::string startup_picture(const std::string& path);
}
