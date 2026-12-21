// SPDX-License-Identifier: GPL-3.0-only
// WHO=L walker_trial GOALS MAP...   A walker that hears only the guide plays the whole story on the real maps (private). SHOW=1 prints each word, ONLY=8 one objective.
// Copies the planning part of auto_nav.cpp (ask / take_answer / on_frame) around the real Guide and Story, and lets a walker follow only the beacon.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include "nav/guide.h"
#include "nav/objective.h"
using namespace re2a::nav;
static std::vector<uint8_t> load(const char* p) { std::ifstream f(p, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }
static bool below(const std::string& a) { return a.starts_with("rpd") || a.starts_with("orphan") || a == "crocodiliaarea" || a == "wastewater"; }
static bool joined(const std::string& t, const std::string& a) { if (t == a) return true; if (t.starts_with("laboratory")) return a.starts_with("laboratory") || a == "wastewater"; return below(t) && (below(a) || a == "opening3"); }
static std::string name_of(const Step& s) { const auto k = s.kind; if (k == Step::Goal && !s.words.empty()) return "Objective, " + s.words; return k == Step::Passage ? "Objective, next area" : k == Step::Key ? "Item for a locked door" : k == Step::Door ? "Locked door that can be opened" : "Objective"; }
int main(int argc, char** argv) {
    const bool show = std::getenv("SHOW"); setvbuf(stdout, nullptr, _IOLBF, 0);
    Story story;
    const auto text = load(argv[1]);
    if (!story.read_goals({text.begin(), text.end()})) return 1;
    for (int i = 2; i < argc; ++i) story.add_map(std::make_shared<const WalkMap>(std::move(*WalkMap::read(load(argv[i])))));
    story.settle();
    int silent_total = 0, noway_total = 0, locked = 0, last_locked = 0;
    for (const char who : {std::getenv("WHO")[0]}) {
        std::set<Id> flags; std::set<std::pair<std::string, int>> opened; std::set<int> held;
        const auto on = [&](const Id& id) { return flags.count(id) != 0; };
        Spot feet; std::string area; int number = 0; uint32_t now = 1000;
        for (const Objective& o : story.objectives()) {
            ++number;
            if (std::getenv("ONLY") && number != atoi(std::getenv("ONLY"))) { flags.insert(o.start); for (auto& p : o.parts) flags.insert(p.done); if (!o.parts.empty() && !o.parts.back().targets.empty()) area.clear(); continue; }
            if (o.parts.empty()) continue;
            if (who == 'L' ? (number >= 17 && number <= 20) || number == 27 || number == 28 : (number >= 12 && number <= 16) || number == 25 || number == 26) continue;
            if (number == 4) area = "opening3", feet = {19.35f, 0, 81.59f};
            if (who == 'L' && number == 15) area = "wastewater", feet = {4.6f, -42.3f, 12.8f};
            if (who == 'C' && number == 17) area = "orphanasylum", feet = {41.6f, 4.64f, -215};
            if (who == 'C' && number == 18) area = "rpd", feet = {16.3f, 5.2f, -8.93f};
            flags.insert(o.start);
            for (size_t part = 0; part < o.parts.size() + 60 && !on(o.parts.back().done); ++part) {
                const auto in_hand = [&](int i) { return held.count(i) != 0; };
                const auto keyed = [&](const std::string& name, int d) { for (const auto& o : story.maps().at(name)->doors()[d].openers) for (int i : o.items) if (in_hand(i)) return true; return false; };
                const auto done = [&](const Condition& until) { if (until.empty()) return false; for (const Term& t : until[0]) if (!t.negated) t.item ? void(held.insert(t.id)) : void(flags.insert(t.flag)); return Story::met(until, on, in_hand); };
                const auto open_task = [&](const Part& p) -> const Task* { for (const Task& t : p.tasks) if ((t.who == '*' || t.who == who) && !Story::met(t.until, on, in_hand)) return &t; return nullptr; };
                const auto targets = Story::open_targets(o, who, on, in_hand);
                if (targets.empty()) { const Task* task = nullptr; for (const Part& p : o.parts) if (!task && !on(p.done)) if (const Task* t = open_task(p); t && t->area.empty()) task = t; if (task && done(task->until)) continue; std::printf("%c objective %d: no place\n", who, number); break; }
                if (area.empty()) area = targets[0].area, feet = targets[0].at;
                // ---- live
                Spot goal_at{}; Spot beacon = feet; uint32_t heard = now, next_plan = now, begin = now; bool arrived = false; std::string last; int says = 0;
                std::vector<std::string> log;
                Step g_step; Spot arrived_at{1e6f, 0, 0}; bool told = false;
                Guide guide([&](const std::string& s, bool) { last = s; heard = now; ++says; log.push_back(std::to_string(now - begin) + " " + area + " " + s); if (show) std::printf("        %7u %s [%.1f %.1f %.1f] %s\n", now - begin, area.c_str(), feet.x, feet.y, feet.z, s.c_str()); },
                            [&](Noise n, const Spot& at) { heard = now; if (n != Noise::Arrived) beacon = at; });
                std::vector<std::string> here; std::map<std::string, std::vector<uint8_t>> closed;
                int silent = 0, noway = 0, rides = 0, swings = 0; std::string from_area; uint32_t stand = 0; int same_steps = 0; Step prev, prev2;
                for (; now - begin < 400000 && !arrived; now += 50) {
                    if (static_cast<int32_t>(now - next_plan) >= 0) {
                        next_plan = now + 2000; here.clear();
                        for (const auto& [name, map] : story.maps()) if (std::any_of(targets.begin(), targets.end(), [&, &n = name](const Target& t) { return joined(t.area, n); }) && map->cell_at(feet, 1.0f, nullptr, 0.7f) != kNone) here.push_back(name);
                        for (const auto& [name, map] : story.maps()) { closed[name] = story.locked(*map, on, in_hand); for (auto& [a, d] : opened) if (a == name) closed[name][d] = 0; }
                        if (here.empty()) { if (show) std::printf("        outside\n"); guide.stop(); g_step = {}; }
                        else {
                            if (g_step.kind != Step::None) guide.set_closed(closed[g_step.area]);
                            const Step s = story.next(here, feet, targets, who, closed, in_hand, on);
                            if (s.kind == Step::Goal && s.door != kNone && last_locked != number) { last_locked = number; ++locked; std::printf("  %c objective %d: goal behind a locked door, %s\n", who, number, story.maps().at(s.area)->doors()[s.door].name.c_str()); }
                            if (s.kind == Step::None) { if (!told) { log.push_back(std::to_string(now - begin) + " " + area + " NO WAY ON FOOT KNOWN"); last = "NO WAY"; ++noway; if (show) std::printf("        no way on foot known at %.2f %.2f %.2f\n", feet.x, feet.y, feet.z); } told = true; guide.stop(); g_step = {}; }
                            else {
                                const bool same = s.kind == g_step.kind && s.area == g_step.area && distance(s.at, g_step.at) < 0.1f;
                                if (!(same && (guide.on() || distance(feet, arrived_at) < 6))) {
                                    if (prev2.kind == s.kind && prev2.area == s.area && distance(prev2.at, s.at) < .1f && distance(prev.at, s.at) > .1f) ++swings;
                                    prev2 = prev, prev = s;
                                    g_step = s; guide.set_map(story.maps().at(s.area)); guide.set_closed(closed[s.area]);
                                    if (show) { std::printf("        plan kind %d in %s at %.2f %.2f %.2f; feet %.2f %.2f %.2f here", (int)s.kind, s.area.c_str(), s.at.x, s.at.y, s.at.z, feet.x, feet.y, feet.z); for (auto& h : here) std::printf(" %s", h.c_str()); std::puts(""); }
                                    guide.start({std::to_string(s.kind) + s.area + std::to_string(s.at.x) + std::to_string(s.at.z), name_of(s), s.at, false, s.kind == Step::Passage && !s.ride}, now);
                                }
                            }
                        }
                    }
                    if (show && (now - begin) % 20000 == 0) { std::printf("        at %.2f %.2f %.2f beacon %.2f %.2f %.2f on %d left %.1f doors", feet.x, feet.y, feet.z, beacon.x, beacon.y, beacon.z, guide.on(), guide.left()); for (int d : guide.way().doors) std::printf(" %s%s", story.maps().at(g_step.area)->doors()[d].name.c_str(), closed[g_step.area][d] ? "(shut)" : ""); std::puts(""); }
                    const bool before = guide.on();
                    Live live{true, feet, std::atan2(beacon.x - feet.x, beacon.z - feet.z), flat(beacon, feet) > 0.05f};
                    guide.tick(live, now);
                    if (before && !guide.on()) {
                        arrived_at = feet;
                        if (g_step.kind == Step::Goal) { arrived = true; goal_at = g_step.at; area = g_step.area; break; }
                        if (g_step.kind == Step::Passage) next_plan = now; else if (g_step.kind != Step::None) next_plan = std::min(next_plan, now + 2000);
                        if (g_step.kind == Step::Key) { held.insert(g_step.item); }
                        if (g_step.kind == Step::Door) opened.insert({g_step.area, g_step.door});
                    }
                    // a door in the way that is closed opens when one stands before it with its key; any other stays shut, and a goal behind it is reported
                    for (const auto& [name, c] : closed) if (name == g_step.area) for (size_t d = 0; d < c.size(); ++d) if (c[d] && !story.maps().at(name)->doors()[d].name.starts_with("gate:") && flat(story.maps().at(name)->doors()[d].at, feet) < 1.2f && std::abs(story.maps().at(name)->doors()[d].at.y - feet.y) < 2 && keyed(name, (int)d)) opened.insert({name, (int)d});
                    // nothing heard for 12 s: the player is left alone
                    if (now - heard > 12000) {
                        ++silent;
                        std::printf("  %c objective %d: SILENT at %.2f %.2f %.2f, here", who, number, feet.x, feet.y, feet.z); for (auto& h : here) std::printf(" %s", h.c_str());
                        std::printf(", step kind %d in %s at %.2f %.2f %.2f (%.2f m away), last said: %s\n", (int)g_step.kind, g_step.area.c_str(), g_step.at.x, g_step.at.y, g_step.at.z, distance(g_step.at, feet), last.c_str());
                        heard = now;
                        if (const auto r = story.ride(g_step.area, g_step.at, who); r && distance(g_step.at, feet) < 2) { area = r->first, feet = r->second; beacon = feet; ++rides; continue; }
                        feet = g_step.kind != Step::None ? g_step.at : feet;  // help it on
                        if (silent > 6) break;
                        continue;
                    }
                    // rides: standing on the place for a second
                    if (g_step.kind == Step::Passage) if (const auto r = story.ride(g_step.area, g_step.at, who); r && distance(g_step.at, feet) < 0.5f) { if (++stand > 20) { stand = 0; area = r->first, feet = r->second, beacon = feet; ++rides; if (show) std::printf("        -- ride to %s\n", area.c_str()); continue; } }
                    const auto& t = guide.way().turns;
                    if (guide.on() && guide.way().found) {
                        if (t.size() > 1 && t[1].how != How::Walk) { feet = t[1].at; continue; }
                        if (t.size() > 2 && flat(t[0].at, t[1].at) < 0.3f && t[2].how != How::Walk) { feet = t[2].at; continue; }
                    }
                    const float d = flat(feet, beacon), step = std::min(d, 0.15f);
                    if (d < 0.01f) continue;
                    Spot to{feet.x + (beacon.x - feet.x) / d * step, feet.y, feet.z + (beacon.z - feet.z) / d * step};
                    std::vector<std::pair<std::string, std::shared_ptr<const WalkMap>>> order(story.maps().begin(), story.maps().end());
                    std::stable_partition(order.begin(), order.end(), [&](const auto& m) { return m.first == g_step.area; });
                    for (const auto& [name, map] : order) {
                        if (!(name == area || (below(name) && below(area)))) continue;
                        const int c = map->cell_at(to, 0.3f, nullptr, 0.7f);
                        if (c == kNone) continue;
                        to.y = map->height(c, to); feet = to; if (name == g_step.area) area = name; break;
                    }
                }
                if (!arrived) { std::printf("  %c objective %d part %zu: NOT ARRIVED, last: %s\n", who, number, part, last.c_str()); for (size_t i = log.size() > 8 ? log.size() - 8 : 0; i < log.size(); ++i) std::printf("       %s\n", log[i].c_str()); area = targets[0].area, feet = targets[0].at; }
                std::printf("%c objective %d part %zu: %s, %d s, said %d, rides %d, silent %d, no way %d, swings %d\n", who, number, part, arrived ? "arrived" : "FAILED", (now - begin) / 1000, says, rides, silent, noway, swings);
                silent_total += silent, noway_total += noway;
                if (!arrived) goal_at = feet;
                bool was_task = false;
                for (const Part& p : o.parts) if (const Task* t = on(p.done) || was_task ? nullptr : open_task(p); t && !t->area.empty() && distance(t->at, goal_at) < 0.1f) was_task = done(t->until);
                if (was_task || !arrived) { if (!was_task && targets.size()) for (const Part& p : o.parts) if (const Task* t = on(p.done) || was_task ? nullptr : open_task(p)) was_task = done(t->until); if (was_task) continue; }
                const Part* at = nullptr;
                for (const Part& p : o.parts) if (!on(p.done) && !at) for (const Target& t : p.targets) if (distance(t.at, goal_at) < 0.1f) at = &p;
                flags.insert(at ? at->done : o.parts.back().done);
            }
        }
    }
    std::printf("silent %d, no way %d, behind a locked door %d\n", silent_total, noway_total, locked);
}
