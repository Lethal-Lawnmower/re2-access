// SPDX-License-Identifier: GPL-3.0-only
// Is there a way from one place to others, all doors open? As auto_nav does it for a thing of the list.
// reach_trial MAP X Y Z < "name x y z" lines
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>

#include "nav/walk_map.h"
using namespace re2a::nav;
int main(int, char** argv) {
    std::ifstream file(argv[1], std::ios::binary);
    const auto map = WalkMap::read({std::istreambuf_iterator<char>(file), {}});
    if (!map) return std::puts("map not read"), 1;
    const Spot from = map->beside({strtof(argv[2], nullptr), strtof(argv[3], nullptr), strtof(argv[4], nullptr)});
    WalkMap::Closed open;
    open.doors.assign(map->doors().size(), 0);
    const auto field = map->field(from, open);
    std::string name;
    for (Spot at; std::cin >> name >> at.x >> at.y >> at.z;) {
        const Spot thing = at;
        Spot stand = map->beside(at);
        for (int down = 0; down < 3 && map->cell_at(stand) == kNone; ++down) at.y -= 1, stand = map->beside(at);
        const bool floor = map->cell_at(stand) != kNone;
        std::printf("%-36s %s, stands %.1f metres from it, %.0f metres on foot\n", name.c_str(), floor ? "floor" : "NO FLOOR", std::hypot(stand.x - thing.x, stand.z - thing.z), floor ? std::min(map->metres(field, stand), kNoWay) : -1.f);
    }
}
