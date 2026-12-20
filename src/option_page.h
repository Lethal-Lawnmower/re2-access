// SPDX-License-Identifier: GPL-3.0-only
// "Accessibility" and "Haptic Vision" among the game's own options. They borrow the audio page: while the cursor is on an entry of ours, that page shows our rows.
// Nothing of it goes into the game's save: our values are answered and kept by the mod.
#pragma once
#include <string>
#include "game.h"
namespace re2a::option_page {
void start(void (*changed)(int which));          // hooks; `changed` is called when the player changes a value
std::string text_of(const void* guid);          // our words behind one of our ids, else empty
std::string value_text(int id, int value);        // the word for a value of one of our rows, else empty: the number will do
void write_texts(game::Object* text);           // puts our words into a text of the screen that carries one of our ids
}
