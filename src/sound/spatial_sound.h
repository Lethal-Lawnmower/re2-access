// SPDX-License-Identifier: GPL-3.0-only
// 3D sound with Steam Audio (phonon.dll): direction through a head-related transfer function, distance,
// and walls that muffle. Positions are the game's, in metres.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "../nav/walk_map.h"

namespace re2a::spatial {

using nav::Spot;
constexpr int kFrames = 441;  // 10 ms, one block of audio.cpp

// Loads the library. False, with a line in the log, if it is missing or refuses.
bool start(const std::wstring& folder);
bool ready();
// The fixed walls, nine floats for each triangle. Takes a moment: not for the game's thread. None: forgets them.
bool set_walls(const std::vector<float>& triangles);
// Ears at `at`; `yaw` in radians, the way the camera looks: 0 = +z, a quarter turn = +x, which is to the LEFT in this game.
void set_listener(Spot at, float yaw);

struct Sound {
    std::vector<float> samples;   // one channel
    Spot at;
    float volume = 1;             // 0 to 1
    float near_to = 2;          // full volume up to here; half at twice the distance
    bool muffled = true;          // quieter and duller behind walls
};
// False if too many are playing.
bool play(Sound sound);
// The height hum: goes on, gliding to each new value, until strength is 0 or nothing was set for a moment. right and up:
// degrees off the middle of the picture. in_3d: placed there; otherwise a plain tone that leans a little to `side`.
void set_hum(float hz, float strength, float right, float up, float side, bool in_3d);
void stop();
// Adds kFrames stereo frames to `out`. False when nothing is playing.
bool render(float* out);

}  // namespace re2a::spatial
