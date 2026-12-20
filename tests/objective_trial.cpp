// SPDX-License-Identifier: GPL-3.0-only
// objective_trial GOALS MAP...   Plays the list of objectives on the real maps (private): from each place to the next, doors locked until opened.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>

#include "nav/objective.h"
using namespace re2a::nav;

static std::vector<uint8_t> load(const char* path) { std::ifstream f(path, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }

int main(int argc, char** argv) {
    Story story;
    const auto text = load(argv[1]);
    if (!story.read_goals({text.begin(), text.end()})) return std::puts("goals not readable"), 1;
    for (int i = 2; i < argc; ++i) { auto m = WalkMap::read(load(argv[i])); if (!m) return 1; story.add_map(std::make_shared<const WalkMap>(std::move(*m))); }
    std::printf("%d places moved to reachable floor\n", story.settle());
    double slow = 0;
    for (const char who : {'L', 'C'}) {
        std::set<Id> flags;
        std::set<std::pair<std::string, int>> opened;
        std::set<int> held;
        const auto on = [&](const Id& id) { return flags.count(id) != 0; };
        Spot feet;
        std::string area;
        int reached = 0, jumps = 0, keys = 0, doors = 0, unplaced = 0, tasks = 0, shut = 0, stuck = 0, number = 0;
        for (const Objective& o : story.objectives()) {
            ++number;
            if (o.parts.empty()) continue;  // the last one has no end
            // The game's own field "type": some objectives are for one character only.
            if (who == 'L' ? (number >= 17 && number <= 20) || number == 27 || number == 28 : (number >= 12 && number <= 16) || number == 25 || number == 26) continue;
            // Places where the story itself puts the player (PlayerWarp in the state machines). Everything else has to be walked.
            if (number == 4) area = "opening3", feet = {19.35f, 0, 81.59f};
            if (who == 'L' && number == 15) area = "wastewater", feet = {4.6f, -42.3f, 12.8f};
            if (who == 'C' && number == 17) area = "orphanasylum", feet = {41.6f, 4.64f, -215};
            if (who == 'C' && number == 18) area = "rpd", feet = {16.3f, 5.2f, -8.93f};
            // Objectives of the other character have places only for that one.
            flags.insert(o.start);
            for (size_t part = 0; part < o.parts.size() + 60 && !on(o.parts.back().done); ++part) {
                const auto in_hand = [&](int i) { return held.count(i) != 0; };
                // What doing a task brings: the flags and items of the first group of its condition.
                const auto done = [&](const Condition& until) {
                    if (until.empty()) return false;
                    for (const Term& t : until[0]) if (!t.negated) t.item ? void(held.insert(t.id)) : void(flags.insert(t.flag));
                    return Story::met(until, on, in_hand);
                };
                const auto open_task = [&](const Part& p) -> const Task* {
                    for (const Task& t : p.tasks) if ((t.who == '*' || t.who == who) && !Story::met(t.until, on, in_hand)) return &t;
                    return nullptr;
                };
                std::string hint;
                const auto targets = Story::open_targets(o, who, on, in_hand, &hint);
                if (targets.empty()) {  // something in the inventory, a fight or a ride
                    const Task* task = nullptr;
                    for (const Part& p : o.parts) if (!task && !on(p.done)) task = open_task(p);
                    if (task && done(task->until)) { ++tasks; continue; }
                }
                if (targets.empty()) { ++unplaced; std::printf("  %c objective %d part %zu: no place\n", who, number, part); break; }
                if (area.empty()) area = targets[0].area, feet = targets[0].at, ++jumps;
                bool arrived = false;
                for (int steps = 0; steps < 40 && !arrived; ++steps) {
                    std::map<std::string, std::vector<uint8_t>> closed;
                    for (const auto& [name, map] : story.maps()) { closed[name] = story.locked(*map, on, in_hand); for (auto& [a, d] : opened) if (a == name) closed[name][d] = 0; }
                    std::vector<std::string> here;
                    const auto below = [](const std::string& a) { return a.rfind("rpd", 0) == 0 || a.rfind("orphan", 0) == 0 || a == "crocodiliaarea" || a == "wastewater"; };
                    for (const auto& [name, map] : story.maps()) if (name == area || (map->cell_at(feet, 1.0f, nullptr, 0.7f) != kNone && below(name) && below(area))) here.push_back(name);
                    const auto t0 = std::chrono::steady_clock::now();
                    const Step s = story.next(here, feet, targets, who, closed, [&](int i) { return held.count(i) != 0; }, on);
                    slow = std::max(slow, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
                    if (argc < 0 || std::getenv("SHOW")) std::printf("      %d: in %s at %.1f %.1f %.1f, next kind %d in %s at %.1f %.1f %.1f door %d\n", number, area.c_str(), feet.x, feet.y, feet.z, (int)s.kind, s.area.c_str(), s.at.x, s.at.y, s.at.z, s.door);
                    if (s.kind == Step::None) break;
                    area = s.area;
                    if (s.kind == Step::Key) { held.insert(s.item), feet = s.at, ++keys; continue; }
                    if (s.door != kNone && story.maps().at(s.area)->doors()[s.door].name.starts_with("gate:")) {
                        ++shut;
                        std::printf("  %c objective %d: the way to \"%s\" %.1f %.1f %.1f is shut by %s in %s at %.1f %.1f %.1f\n", who, number, s.words.c_str(), s.at.x, s.at.y, s.at.z, story.maps().at(s.area)->doors()[s.door].name.c_str(), s.area.c_str(),
                                    story.maps().at(s.area)->doors()[s.door].at.x, story.maps().at(s.area)->doors()[s.door].at.y, story.maps().at(s.area)->doors()[s.door].at.z);
                        opened.insert({s.area, s.door});
                        continue;
                    }
                    if (s.door != kNone && s.kind != Step::Door) std::printf("  %c objective %d: no key known for %s in %s\n", who, number, story.maps().at(s.area)->doors()[s.door].name.c_str(), s.area.c_str());
                    if (s.door != kNone) { opened.insert({s.area, s.door}); if (s.kind == Step::Door) feet = s.at; else steps += 5; ++doors; continue; }
                    feet = s.at;
                    arrived = s.kind == Step::Goal;
                    if (s.kind == Step::Passage) if (const auto there = story.ride(area, feet, who)) area = there->first, feet = there->second;
                }
                if (!arrived) { ++stuck; std::printf("  %c objective %d part %zu: no way from %s to %s, for %c\n", who, number, part, area.c_str(), targets[0].area.c_str(), targets[0].who); area = targets[0].area, feet = targets[0].at; }
                ++reached;
                const Part* at = nullptr;
                bool was_task = false;
                for (const Part& p : o.parts)
                    if (const Task* t = on(p.done) || was_task ? nullptr : open_task(p); t && !t->area.empty() && distance(t->at, feet) < 0.1f) {
                        was_task = true;
                        if (!done(t->until)) { std::printf("  %c objective %d: a task without an end, \"%s\"\n", who, number, t->words.c_str()); part = 1000; }
                    }
                if (was_task) { ++tasks; continue; }
                for (const Part& p : o.parts) if (!on(p.done) && !at) for (const Target& t : p.targets) if (distance(t.at, feet) < 0.1f) at = &p;
                flags.insert(at ? at->done : o.parts.back().done);
            }
        }
        std::printf("%c: %d places reached on foot, %d new starts, %d keys fetched, %d locked doors, no way %d, no place %d, tasks %d, ways shut %d\n", who, reached - stuck, jumps, keys, doors, stuck, unplaced, tasks, shut);
    }
    std::printf("slowest plan %.1f ms\n", slow);
}
