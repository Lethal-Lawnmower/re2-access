// SPDX-License-Identifier: GPL-3.0-only
// order_trial MAP...   Doors in the right order on the real maps (private), with invented keys in invented places.
// Every plan is then carried out step by step; "no way" is checked by opening everything that can be opened.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <random>

#include "nav/walk_map.h"
using namespace re2a::nav;

int main(int argc, char** argv) {
    int wrong = 0;
    for (int i = 1; i < argc; ++i) {
        std::ifstream file(argv[i], std::ios::binary);
        const auto map = WalkMap::read({std::istreambuf_iterator<char>(file), {}});
        if (!map) return 1;
        std::mt19937 random(5);
        const auto& cells = map->cells();
        const size_t doors = map->doors().size();
        const auto place = [&] { return cells[random() % cells.size()].middle; };
        int plans = 0, open = 0, none = 0, skipped = 0;
        size_t longest = 0;
        double slow = 0;
        for (int n = 0; n < 150; ++n) {
            const Spot start = place(), goal = place();
            WalkMap::Closed closed, through;
            closed.doors.assign(doors, 0);
            Keys keys{std::vector<uint8_t>(doors, 0), std::vector<std::vector<Spot>>(doors)};
            for (size_t d = 0; d < doors; ++d) {
                closed.doors[d] = random() % 3 != 0 && !map->doors()[d].cells.empty();
                if (random() % 4 == 0) keys.openable[d] = 1; else if (random() % 8) keys.key_places[d] = {place()};
            }
            through = closed, through.through = true;
            const auto reach = [&](const Spot& to, const WalkMap::Closed& now) { return map->metres(map->field(to, now), start) < kNoWay; };
            if (!reach(goal, through)) { ++skipped; continue; }
            const auto t0 = std::chrono::steady_clock::now();
            const auto plan = order_of_doors(*map, start, goal, closed, keys);
            slow = std::max(slow, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
            auto now = closed;
            const auto at_door = [&](size_t d) { auto ajar = now; ajar.doors[d] = 0; return std::any_of(map->doors()[d].cells.begin(), map->doors()[d].cells.end(), [&](int c) { return reach(cells[c].middle, ajar); }); };
            bool good = true;
            if (plan) {
                for (const Stage& s : *plan) {
                    good = good && now.doors[s.door] && at_door(s.door) && (s.fetch ? reach(*s.fetch, now) : keys.openable[s.door] != 0);
                    now.doors[s.door] = 0;
                }
                good = good && reach(goal, now);
                ++(plan->empty() ? open : plans);
                longest = std::max(longest, plan->size());
            } else {
                ++none;
                for (bool more = true; more;) {
                    more = false;
                    for (size_t d = 0; d < doors; ++d)
                        if (now.doors[d] && at_door(d) && (keys.openable[d] || std::any_of(keys.key_places[d].begin(), keys.key_places[d].end(), [&](const Spot& k) { return reach(k, now); }))) now.doors[d] = 0, more = true;
                }
                good = !reach(goal, now);
            }
            wrong += !good;
        }
        std::printf("%s: %d plans with up to %zu doors, %d open anyway, %d rightly without a way, %d not joined; slowest %.1f ms\n", map->name().c_str(), plans, longest, open, none, skipped, slow);
    }
    std::printf("order_trial: %d wrong\n", wrong);
    return wrong != 0;
}
