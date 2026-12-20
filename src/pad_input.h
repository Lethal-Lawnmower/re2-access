// SPDX-License-Identifier: GPL-3.0-only
// The list button. While R1 is held the game does not see it, the directional buttons or the left stick's click;
// a short press of R1 is handed to the game afterwards. Cross while R1 is held is the pickup button,
// Triangle the health button, Square the weapon button.
#pragma once
namespace re2a::pad_input {
struct Presses { bool opened = false, closed = false, up = false, down = false, left = false, right = false, stick = false, pick = false, health = false, weapon = false; };
void start();
void allow(bool yes);   // false in menus, scenes and while aiming: every button is the game's
Presses take();         // since the last call
void limit_look(float most);  // the right stick goes no further than this for the next moment, 0 to 1
void press_pick();      // the game gets one press of its own button for taking and using
}
