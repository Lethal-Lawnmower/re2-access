// SPDX-License-Identifier: GPL-3.0-only
// Words for the pictures inside the game's texts ("<ICON R_D>"). No game in here, so it can be tested alone.
#pragma once
#include <functional>
#include <string>

namespace re2a {

// Empty: not a button the game has a picture for. The names are those of the game's icon font (ui0000.ift), compared with its pictures.
std::string button_name(const std::string& icon, bool playstation);

// What the game puts in place of a tag: "ICON", "DECIDE" gives "<ICON R_D>". Empty when it knows nothing.
using TagResolver = std::function<std::string(const std::string& tag, const std::string& argument)>;

// A text as it should be spoken: pictures named, other tags filled in by the game, colours and line breaks dropped, stars counted.
std::string speakable(const std::string& text, bool playstation, const TagResolver& resolve);

}  // namespace re2a
