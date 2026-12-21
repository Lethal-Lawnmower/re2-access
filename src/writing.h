// SPDX-License-Identifier: GPL-3.0-only
// What is written or painted in the rooms and no screen of the game shows. Said as it stands there; what it means is left to the player.
#pragma once
#include <string>

#include "nav/walk_map.h"

namespace re2a::writing {
constexpr int kUp = 1000;                 // lies on a table: can be read from every side
struct Line {
    bool hint;                            // helps with a lock or warns: said when it comes into view. The rest goes into the list only
    const char* area;
    nav::Spot at;
    int facing;                           // degrees, the side the reader stands on: 0 = +z, 90 = +x
    float metres, slack;                  // from how far; how much of the thing itself may be in the way of the look
    const char* words;
};
const Line* lines(int& count);
bool same_place(const std::string& area, const char* line);
bool readable(const Line& line, const nav::Spot& eye, const nav::Spot& ahead);  // side, distance and direction; walls are not looked at here
}
