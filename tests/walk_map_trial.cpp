// SPDX-License-Identifier: GPL-3.0-only
// Thousands of ways between random places of the real maps (private, made by tools/make_maps.py):
// walk_map_trial OUT_FILE MAP...     OUT_FILE gets some of the ways, for tools/check_ways.py
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <random>

#include "nav/walk_map.h"
using namespace re2a::nav;
using Clock = std::chrono::steady_clock;

int main(int argc, char** argv) {
    std::ofstream out(argv[1]);
    bool bad = false;
    for (int i = 2; i < argc; ++i) {
        std::ifstream file(argv[i], std::ios::binary);
        const auto begin = Clock::now();
        const auto map = WalkMap::read({std::istreambuf_iterator<char>(file), {}});
        if (!map) { std::printf("%s cannot be read\n", argv[i]); return 1; }
        const double load = std::chrono::duration<double, std::milli>(Clock::now() - begin).count();
        std::mt19937 random(1);
        std::uniform_int_distribution<size_t> pick(0, map->cells().size() - 1);
        int found = 0, none = 0, leaves = 0, longer = 0, blocked = 0, jumps = 0;
        double worst = 0, sum = 0, way_worst = 0, length = 0, over = 0;
        WalkMap::Closed closed;
        closed.doors.assign(map->doors().size(), 0);
        for (int g = 0; g < 150; ++g) {
            if (g >= 75) for (auto& d : closed.doors) d = random() % 2;
            const Spot goal = map->cells()[pick(random)].middle;
            auto t = Clock::now();
            const auto f = map->field(goal, closed);
            const double took = std::chrono::duration<double, std::milli>(Clock::now() - t).count();
            worst = std::max(worst, took), sum += took;
            for (int s = 0; s < 20; ++s) {
                const int from = static_cast<int>(pick(random));
                if (const int d = map->door_of(from); d != kNone && closed.doors[d]) continue;
                const Spot start = map->cells()[from].middle;
                t = Clock::now();
                const auto w = map->way(f, start);
                way_worst = std::max(way_worst, std::chrono::duration<double, std::milli>(Clock::now() - t).count());
                if (!w.found) { ++none; continue; }
                ++found, length += w.length;
                for (int d : w.doors) blocked += closed.doors[d] && map->door_of(map->cell_at(goal)) != d;
                const float rough = map->metres(f, start);
                over += rough - w.length;
                longer += w.length > rough + 0.5f;
                for (size_t k = 1; k < w.turns.size(); ++k) {
                    if (w.turns[k].how != How::Walk) { ++jumps; continue; }
                    if (!map->clear(w.turns[k - 1].at, w.turns[k].at, {})) {
                        if (++leaves <= 3) std::printf("  leaves the floor: %.2f %.2f %.2f to %.2f %.2f %.2f\n", w.turns[k - 1].at.x, w.turns[k - 1].at.y, w.turns[k - 1].at.z, w.turns[k].at.x, w.turns[k].at.y, w.turns[k].at.z);
                    }
                    if (found % 5 == 0) out << map->name() << ' ' << w.turns[k - 1].at.x << ' ' << w.turns[k - 1].at.y << ' ' << w.turns[k - 1].at.z << ' ' << w.turns[k].at.x << ' ' << w.turns[k].at.y << ' ' << w.turns[k].at.z << '\n';
                }
            }
        }
        std::printf("%s: load %.1f ms, search %.2f ms, at most %.2f, way at most %.3f ms. %d ways of %.0f m on average, %d without; leaves the floor %d, through closed doors %d, longer than the search said %d, ladders and drops %d, saved by pulling %.1f m each\n",
                    map->name().c_str(), load, sum / 150, worst, way_worst, found, length / std::max(found, 1), none, leaves, blocked, longer, jumps, over / std::max(found, 1));
        bad |= leaves || blocked;
    }
    return bad;
}
