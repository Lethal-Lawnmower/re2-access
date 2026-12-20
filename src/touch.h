// SPDX-License-Identifier: GPL-3.0-only
// The player's DualSense through Haptic Vision (third_party/haptic-vision): beats in the hands, and how the pad is turned.
// Needs a USB cable. Without the library or the pad everything here does nothing.
#pragma once
#include <string>
namespace re2a::touch {
void start(const std::wstring& directory);
void on_frame();                                    // keeps up with the settings and writes news to the log
bool on();                                          // switched on and the motors can be felt now
void beat(float strength, float side, float hz, bool quick);  // one heartbeat; strength before the player's own setting
struct Texture { float air = 0, air_hz = 120, breadth = 100, grit = 0, ticks = 0, side = 0.5f; };
void texture(const Texture& now);                   // one lasting feel that glides to each new value; every frame, all 0 ends it
void click(), unclick(), double_tick(), double_knock();  // onto the body, off it, onto the chosen part, onto another enemy
void brush(float side);                             // a short breath of air: another enemy has come near
void thud(float strength, float side);              // something heavy hits the floor
void scrape(float strength, float side);            // something gets up from it
bool turned(float& right, float& up);               // degrees the pad was turned since the last call; false: nothing known
bool turning_known();                               // the movement of the pad can be read
void forget_turn();                                 // the next call of turned() starts anew
void wake_motors();                                 // after ordinary rumble, which silences them
std::string trouble();                              // why nothing can be felt, for the player; empty when all is well
}
