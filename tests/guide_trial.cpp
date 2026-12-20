// SPDX-License-Identifier: GPL-3.0-only
// Walks behind the beacon through the real maps (private): guide_trial MAP...   A walker turns to the last sound and goes there.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <random>

#include "nav/guide.h"
using namespace re2a::nav;

int main(int argc, char** argv) {
    bool bad = false;
    int shown = 0;
    for (int i = 1; i < argc; ++i) {
        std::ifstream file(argv[i], std::ios::binary);
        auto read = WalkMap::read({std::istreambuf_iterator<char>(file), {}});
        if (!read) return 1;
        const auto map = std::make_shared<const WalkMap>(std::move(*read));
        std::mt19937 random(2);
        std::uniform_int_distribution<size_t> pick(0, map->cells().size() - 1);
        int walks = 0, arrived = 0, off = 0, blocked = 0, lines = 0, shut = 0, at_door = 0;
        double walked = 0, best = 0, slow = 0;
        for (int w = 0; w < 200; ++w) {
            WalkMap::Closed closed;
            closed.doors.assign(map->doors().size(), 0);
            if (w % 2) for (auto& d : closed.doors) d = random() % 4 == 0;
            const int from = pick(random), to = pick(random);
            const auto in_closed = [&](int c) { const int d = map->door_of(c); return d != kNone && closed.doors[d]; };
            if (in_closed(from) || in_closed(to)) continue;
            const Spot goal = map->cells()[to].middle;
            auto through = closed;
            through.through = true;
            if (!map->way(map->field(goal, through), map->cells()[from].middle).found) continue;
            const auto direct = map->way(map->field(goal, closed), map->cells()[from].middle);
            ++walks;
            shut += !direct.found;
            Spot beacon = map->cells()[from].middle;
            bool done = false;
            std::string last;
            Guide guide([&](const std::string& s, bool) { ++lines, last = s; blocked += s.starts_with("Blocked"); }, [&](Noise n, const Spot& at) { if (n == Noise::Arrived) done = true; else beacon = at; });
            guide.set_map(map);
            guide.set_closed(closed.doors);
            guide.start({"x", "Goal", goal}, 0);
            Live live{true, map->cells()[from].middle, 0, true};
            float run = 0;
            for (uint32_t now = 0; now < 200000 && !done; now += 50) {
                const auto t0 = std::chrono::steady_clock::now();
                guide.tick(live, now);
                slow = std::max(slow, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
                if (done) break;
                const Spot before = live.feet;
                // A ladder or a drop is taken by the game.
                const auto& t = guide.way().turns;
                if (t.size() > 1 && flat(t[0].at, t[1].at) < 0.3f && t.size() > 2 && t[2].how != How::Walk) { live.feet = t[2].at; run += distance(before, live.feet); continue; }
                if (t.size() > 1 && t[1].how != How::Walk) { live.feet = t[1].at; run += distance(before, live.feet); continue; }
                const float d = flat(live.feet, beacon), step = std::min(d, 0.15f);  // 3 m a second
                live.yaw = std::atan2(beacon.x - live.feet.x, beacon.z - live.feet.z);
                if (d < 0.01f) continue;
                Spot next{live.feet.x + (beacon.x - live.feet.x) / d * step, live.feet.y, live.feet.z + (beacon.z - live.feet.z) / d * step};
                float away;
                const int cell = map->cell_at(next, 0.3f, &away, 0.7f);
                if (cell == kNone || in_closed(cell)) continue;  // a wall
                off += away > 0.05f;
                next.y = map->height(cell, next);
                run += flat(before, next);
                live.feet = next;
                if (!direct.found && last.find("in the way") != last.npos && now > 60000) break;
            }
            if (direct.found) { arrived += done, walked += run, best += direct.length; if (!done && shown++ < 6) std::printf("  did not arrive: cell %d to %d, %.1f m left, last said: %s\n", from, to, guide.left(), last.c_str()); bad |= !done; }
            else at_door += last.find("Door") != last.npos;
        }
        std::printf("%s: %d walks, open %d, arrived %d, %.1f%% longer than the best way, beside the floor %d steps, \"Blocked\" %d; behind a closed door %d, told so %d; slowest step %.2f ms\n", map->name().c_str(), walks, walks - shut, arrived, best > 0 ? 100 * (walked / best - 1) : 0, off, blocked, shut, at_door, slow);
    }
    return bad;
}
