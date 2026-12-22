// SPDX-License-Identifier: GPL-3.0-only
#include "objective.h"

#include <algorithm>
#include <cstdlib>
#include <set>
#include <sstream>

namespace re2a::nav {
namespace {

bool id_of(const std::string& hex, Id& id) {
    id = {};
    if (hex == "-") return true;
    if (hex.size() != 32 || hex.find_first_not_of("0123456789abcdef") != std::string::npos) return false;
    for (int i = 0; i < 16; ++i) id[i] = static_cast<uint8_t>(std::stoi(hex.substr(i * 2, 2), nullptr, 16));
    return true;
}
// "flag", "!flag", "i80" (item 80 is carried), joined by + (and) and | (or). "-": never.
bool condition_of(const std::string& text, Condition& condition) {
    condition.clear();
    if (text == "-") return true;
    std::istringstream groups(text);
    for (std::string group; std::getline(groups, group, '|');) {
        condition.emplace_back();
        std::istringstream terms(group);
        for (std::string term; std::getline(terms, term, '+');) {
            Term t;
            if (term.starts_with('!')) t.negated = true, term.erase(0, 1);
            if (term.starts_with('i')) t.item = true, t.id = std::atoi(term.c_str() + 1);
            if (t.item ? t.id <= 0 : !id_of(term, t.flag) || t.flag == Id{}) return false;
            condition.back().push_back(t);
        }
        if (condition.back().empty()) return false;
    }
    return !condition.empty();
}
std::vector<int> numbers(const std::string& text) {  // "80,81"; "-": none
    std::vector<int> all;
    std::istringstream in(text);
    for (std::string one; std::getline(in, one, ',');) if (const int n = std::atoi(one.c_str()); n > 0) all.push_back(n);
    return all;
}
void flags_of(const Condition& condition, std::set<Id>& all) { for (const auto& group : condition) for (const Term& t : group) if (!t.item) all.insert(t.flag); }
bool fits(char who, char player) { return who == '*' || player == '*' || who == player; }

}  // namespace

bool Story::read_goals(const std::string& text) {
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);) {
        std::vector<std::string> f;
        std::istringstream fields(line);
        for (std::string part; std::getline(fields, part, '\t');) f.push_back(part);
        if (f.empty()) continue;
        const auto spot = [&](size_t i) { return Spot{std::strtof(f[i].c_str(), nullptr), std::strtof(f[i + 1].c_str(), nullptr), std::strtof(f[i + 2].c_str(), nullptr)}; };
        Id a, b;
        Condition when;
        if (f[0] == "O" && f.size() == 3 && id_of(f[1], a) && id_of(f[2], b)) objectives_.push_back({a, b, {}});
        else if (f[0] == "A" && f.size() == 2 && !objectives_.empty() && id_of(f[1], a)) objectives_.back().titles.push_back(a);
        else if (f[0] == "P" && f.size() == 2 && !objectives_.empty() && id_of(f[1], a)) objectives_.back().parts.push_back({a, {}});
        else if (f[0] == "T" && f.size() == 7 && !objectives_.empty() && !objectives_.back().parts.empty() && id_of(f[6], a)) objectives_.back().parts.back().targets.push_back({f[1], f[2][0], spot(3), a});
        else if (f[0] == "N" && (f.size() == 8 || f.size() == 9) && !objectives_.empty() && !objectives_.back().parts.empty() && condition_of(f[6], when)) objectives_.back().parts.back().tasks.push_back({f[1] == "-" ? "" : f[1], f[2][0], spot(3), when, f[7] == "-" ? "" : f[7], f.size() == 9 ? numbers(f[8]) : std::vector<int>{}});
        else if (f[0] == "G" && f.size() == 4 && condition_of(f[3], when)) gates_[{f[1], f[2]}] = when;
        else if (f[0] == "S" && f.size() == 6) passages_.emplace(f[2], Passage{f[1], spot(3), spot(3), '*'});
        else if (f[0] == "R" && f.size() == 11 && condition_of(f[10], when)) passages_.emplace(f[6], Passage{f[1], spot(3), spot(7), f[2][0], when});
        else if (f[0] == "H" && f.size() == 9) sides_[{f[1], f[2]}] = {spot(3), spot(6)};
        else if (f[0] == "D" && f.size() == 4 && id_of(f[3], a)) door_flags_[{f[1], f[2]}] = a;
        else if (f[0] == "K" && f.size() == 8 && id_of(f[7], a)) keys_.push_back({f[1], f[2][0], std::atoi(f[3].c_str()), spot(4), a});
        else return false;
    }
    return !objectives_.empty();
}

std::optional<std::pair<std::string, Spot>> Story::ride(const std::string& area, const Spot& at, char who) const {
    for (const auto& [to, p] : passages_)
        if (p.from == area && fits(p.who, who) && distance(p.leave, at) < 0.01f && distance(p.leave, p.arrive) > 0.01f) return std::pair(to, p.arrive);
    return std::nullopt;
}

int Story::settle() {
    int moved = 0;
    const auto place = [&](const std::string& area, Spot& at) {
        const auto map = maps_.find(area);
        if (map == maps_.end()) return;
        const Spot beside = map->second->beside(at);
        moved += distance(beside, at) > 0.01f;
        at = beside;
    };
    for (Objective& o : objectives_) for (Part& p : o.parts) { for (Target& t : p.targets) place(t.area, t.at); for (Task& s : p.tasks) place(s.area, s.at); }
    for (KeyPlace& k : keys_) place(k.area, k.at);
    return moved;
}

std::vector<Id> Story::flags() const {
    std::set<Id> all;
    for (const Objective& o : objectives_) {
        all.insert(o.start);
        for (const Part& p : o.parts) { all.insert(p.done); for (const Target& t : p.targets) all.insert(t.until); for (const Task& s : p.tasks) flags_of(s.until, all); }
    }
    for (const auto& [door, flag] : door_flags_) all.insert(flag);
    for (const KeyPlace& k : keys_) all.insert(k.taken);
    for (const auto& [door, open] : gates_) flags_of(open, all);
    for (const auto& [to, p] : passages_) flags_of(p.open, all);
    all.erase(Id{});
    return {all.begin(), all.end()};
}

const Objective* Story::find(const Id& text, const IsOn& on) const {
    const Objective* found = nullptr;
    for (const Objective& o : objectives_) if ((o.text == text || std::find(o.titles.begin(), o.titles.end(), text) != o.titles.end()) && (!found || on(o.start))) found = &o;  // the same words can serve twice: the later one that has begun
    return found;
}

bool Story::met(const Condition& condition, const IsOn& on, const Held& held) {
    return std::any_of(condition.begin(), condition.end(), [&](const auto& group) {
        return std::all_of(group.begin(), group.end(), [&](const Term& t) { return (t.item ? held(t.id) : on(t.flag)) != t.negated; });
    });
}

std::vector<Target> Story::open_targets(const Objective& o, char who, const IsOn& on, const Held& held, std::string* hint) {
    std::vector<Target> all;
    bool waits = false;
    const auto take = [&](const Part& p) {
        for (const Task& s : p.tasks) {
            if (!fits(s.who, who) || met(s.until, on, held)) continue;
            if (!s.area.empty()) { all.push_back({s.area, s.who, s.at, Id{}, s.words, s.needs}); return; }
            waits = true;
            if (hint && hint->empty()) *hint = s.words;
            return;
        }
        for (const Target& t : p.targets) if (fits(t.who, who) && (t.until == Id{} || !on(t.until))) all.push_back(t);
    };
    for (size_t i = 0; i + 1 < o.parts.size(); ++i) if (!on(o.parts[i].done)) take(o.parts[i]);
    // Something to do without a place (in the items, a fight, a scene) comes first: leading to another part meanwhile took a player
    // who had just been told to look at the items 256 m away, into a floor that had given way (test 32).
    if (waits) return {};
    if (all.empty() && !o.parts.empty()) take(o.parts.back());

    return all;
}

std::vector<uint8_t> Story::locked(const WalkMap& map, const IsOn& on, const Held& held) const {
    std::vector<uint8_t> closed(map.doors().size(), 0);
    for (size_t d = 0; d < closed.size(); ++d)
        if (const auto f = door_flags_.find({map.name(), map.doors()[d].name}); f != door_flags_.end()) closed[d] = !on(f->second);
        else if (const auto g = gates_.find({map.name(), map.doors()[d].name}); g != gates_.end()) closed[d] = !met(g->second, on, held);
    return closed;
}

bool Story::unlocked(const WalkMap& map, int door, const IsOn& on, const Held& held) const {
    if (const auto g = gates_.find({map.name(), map.doors()[door].name}); g != gates_.end()) return met(g->second, on, held);
    const auto f = door_flags_.find({map.name(), map.doors()[door].name});
    return f != door_flags_.end() && on(f->second);
}

std::optional<Spot> Story::opens_from(const std::string& area, int door) const {
    const auto& d = maps_.at(area)->doors()[door];
    const auto sides = sides_.find({area, d.name});
    if (sides == sides_.end()) return std::nullopt;
    for (const auto& o : d.openers) if (o.key == 2 || !o.items.empty()) return sides->second[o.side == 'B'];
    return std::nullopt;
}

bool Story::wrong_side(const std::string& area, int door, const Spot& feet) const {
    const auto from = opens_from(area, door);
    if (!from) return false;
    const auto& both = sides_.at({area, maps_.at(area)->doors()[door].name});
    const Spot& other = both[distance(both[0], *from) < 0.01f];
    return distance(other, feet) < distance(*from, feet);
}

// Items for locked doors in all areas: takes in whatever can be reached until the goal can be, then drops what was not needed.
std::optional<Step> Story::key_first(const std::vector<std::string>& here, const Spot& feet, const std::vector<Target>& targets, char who,
                                     const std::map<std::string, std::vector<uint8_t>>& closed, const Held& item_held, const IsOn& on) const {
    std::set<int> wanted;
    for (const auto& [area, shut] : closed) if (const auto map = maps_.find(area); map != maps_.end())
        for (size_t d = 0; d < shut.size(); ++d) if (shut[d]) for (const auto& o : map->second->doors()[d].openers) for (const int item : o.items) if (!item_held(item)) wanted.insert(item);
    std::map<int, std::vector<Target>> places;
    for (const KeyPlace& k : keys_) if (wanted.count(k.item) && fits(k.who, who) && !on(k.taken)) places[k.item].push_back({k.area, k.who, k.at, Id{}});
    const auto plan = [&](const std::vector<Target>& to, const std::vector<int>& extra) -> std::optional<Step> {
        const Step s = next(here, feet, to, who, closed, [&](int item) { return item_held(item) || std::find(extra.begin(), extra.end(), item) != extra.end(); }, on, false);
        const bool locked = s.kind == Step::None || (s.door != kNone && s.kind != Step::Door && s.kind != Step::Key);
        return locked ? std::nullopt : std::optional(s);
    };
    std::vector<int> taken;
    while (!plan(targets, taken)) {
        const auto more = std::find_if(places.begin(), places.end(), [&](const auto& p) { return std::find(taken.begin(), taken.end(), p.first) == taken.end() && plan(p.second, taken); });
        if (more == places.end()) return std::nullopt;
        taken.push_back(more->first);
    }
    // What the goal needs, and what that needs in turn, latest first.
    std::vector<int> needed = taken;
    for (size_t i = needed.size(); i-- > 0;) {
        std::vector<int> without = needed;
        without.erase(without.begin() + static_cast<int>(i));
        bool enough = plan(targets, without).has_value();
        for (size_t k = i; enough && k < without.size(); ++k) enough = plan(places[without[k]], {without.begin(), without.begin() + static_cast<int>(k)}).has_value();
        if (enough) needed = std::move(without);
    }
    if (needed.empty()) return std::nullopt;
    auto fetch = plan(places[needed[0]], {});
    if (!fetch) return std::nullopt;
    fetch->for_key = true;
    if (fetch->kind == Step::Goal) fetch->kind = Step::Key, fetch->item = needed[0];
    return fetch;
}

Step Story::next(const std::vector<std::string>& found_here, const Spot& feet, const std::vector<Target>& targets, char who,
                 const std::map<std::string, std::vector<uint8_t>>& closed, const std::function<bool(int)>& item_held, const IsOn& on, bool look_for_keys) const {
    // Where two areas touch, the mesh of the other one may begin a step farther on: it counts as here too. Otherwise the plan turns back at the crossing.
    const auto is_ride = [](const Passage& p) { return distance(p.leave, p.arrive) > 0.01f; };
    std::vector<std::string> here = found_here;
    for (const auto& [to, p] : passages_)
        if (!is_ride(p) && maps_.count(to) && fits(p.who, who) && flat(p.leave, feet) < 1.6f && std::abs(p.leave.y - feet.y) < 1.5f && std::find(found_here.begin(), found_here.end(), p.from) != found_here.end() &&
            std::find(here.begin(), here.end(), to) == here.end() && maps_.at(to)->cell_under(feet) != kNone) here.push_back(to);
    // A door whose key is carried, or that opens by hand, is no obstacle. The step then leads to the door first, because it has to be opened
    // there. But some open from one side only: they stay shut until that side can be reached.
    const auto by_hand = [&](const std::string& area, size_t door) {
        const auto& openers = maps_.at(area)->doors()[door].openers;
        return std::any_of(openers.begin(), openers.end(), [](const auto& o) { return o.key == 2; });
    };
    std::map<std::string, std::vector<uint8_t>> opens;
    for (const auto& [area, shut_now] : closed) {
        if (!maps_.count(area)) continue;
        const WalkMap& map = *maps_.at(area);
        std::vector<uint8_t>& can = opens[area];
        can.assign(shut_now.size(), 0);
        std::vector<std::pair<size_t, int>> sided;  // door, and the cell it opens from
        const bool known = std::find(here.begin(), here.end(), area) != here.end();  // elsewhere the side is not known: hope for the best
        for (size_t d = 0; d < shut_now.size(); ++d) {
            if (!shut_now[d]) continue;
            const auto& openers = map.doors()[d].openers;
            const bool able = by_hand(area, d) || std::any_of(openers.begin(), openers.end(), [&](const auto& o) { return std::any_of(o.items.begin(), o.items.end(), item_held); });
            if (!able) continue;
            const auto from = known ? opens_from(area, static_cast<int>(d)) : std::nullopt;
            if (from) sided.emplace_back(d, map.cell_at(*from)); else can[d] = 1;
        }
        for (bool more = !sided.empty(); more;) {
            more = false;
            WalkMap::Closed now{shut_now, {}, false};
            for (size_t d = 0; d < can.size(); ++d) if (can[d]) now.doors[d] = 0;
            const auto reach = map.reach(feet, now);
            for (const auto& [d, cell] : sided) {
                if (can[d] || cell == kNone || !reach.cells[cell]) continue;
                // The shortest way must come to the side that opens first, or it would lead to the shut side.
                const auto& both = sides_.at({area, map.doors()[d].name});
                const Spot from = *opens_from(area, static_cast<int>(d)), other = both[distance(both[0], from) < 0.01f];
                if (map.metres(map.field(from, now), feet) < map.metres(map.field(other, now), feet)) can[d] = 1, more = true;
            }
        }
    }
    const auto shut = [&](const std::string& area, bool through) {
        WalkMap::Closed c;
        if (const auto at = closed.find(area); at != closed.end()) c.doors = at->second;
        for (size_t d = 0; d < c.doors.size(); ++d) if (c.doors[d] && opens.at(area)[d]) c.doors[d] = 0;
        c.through = through;
        return c;
    };
    // Where two meshes overlap, a closed door may be known to one and its barrier to the other, a step apart: a crossing between them
    // would lead round both (test 33: through door 3_1_007 below the station). Such a crossing counts as shut with them.
    const auto beside_closed = [&](const std::string& area, const Spot& at, bool through) {
        if (through) return false;
        const WalkMap& map = *maps_.at(area);
        const auto c = shut(area, false);
        for (size_t d = 0; d < c.doors.size(); ++d)
            if (c.doors[d] && flat(map.doors()[d].at, at) < 1.5f && std::abs(map.doors()[d].at.y - at.y) < 1.5f) return true;
        return false;
    };
    // Places worth walking to, with what is left from there. Spreads from the targets over the passages, area by area.
    struct Place { Spot at; float left; Step::Kind kind; bool ride = false; std::string words = {}; };
    const auto spread = [&](bool through) {
        std::map<std::string, std::vector<Place>> places;
        for (const Target& t : targets) if (maps_.count(t.area)) places[t.area].push_back({t.at, 0, Step::Goal, false, t.words});
        std::map<std::pair<std::string, std::array<float, 3>>, WalkMap::Field> fields;  // the same places come again in every round
        for (int round = 0; round < 8; ++round) {
            auto more = places;
            for (const auto& [area, known] : places) {
                const WalkMap& map = *maps_.at(area);
                for (const Place& p : known) {
                    if (p.kind == Step::Passage && round == 0) continue;
                    auto& field = fields[{area, {p.at.x, p.at.y, p.at.z}}];
                    if (field.left.empty()) field = map.field(p.at, shut(area, through));
                    for (auto [s, end] = passages_.equal_range(area); s != end; ++s) {
                        if (!maps_.count(s->second.from) || !fits(s->second.who, who) || (!through && !s->second.open.empty() && !met(s->second.open, on, item_held))) continue;
                        if (!is_ride(s->second) && (beside_closed(area, s->second.arrive, through) || beside_closed(s->second.from, s->second.leave, through))) continue;
                        const float m = map.metres(field, s->second.arrive) + p.left;
                        if (m >= kNoWay) continue;
                        auto& there = more[s->second.from];
                        const auto same = std::find_if(there.begin(), there.end(), [&](const Place& q) { return q.kind == Step::Passage && distance(q.at, s->second.leave) < 0.01f; });
                        if (same == there.end()) there.push_back({s->second.leave, m + 1, Step::Passage, is_ride(s->second)});
                        else if (m + 1 < same->left - 0.01f) same->left = m + 1;
                    }
                }
            }
            const bool same = std::all_of(more.begin(), more.end(), [&](const auto& a) {
                const auto was = places.find(a.first);
                return was != places.end() && was->second.size() == a.second.size() && std::equal(a.second.begin(), a.second.end(), was->second.begin(), [](const Place& x, const Place& y) { return x.left == y.left; });
            });
            places = std::move(more);
            if (same) break;
        }
        return places;
    };
    const auto by_its_doors = [&](Step step) {
        const auto really = closed.find(step.area);
        if (step.kind == Step::None || really == closed.end()) return step;
        const WalkMap& map = *maps_.at(step.area);
        const auto way = map.way(map.field(step.at, shut(step.area, false)), feet);
        if (way.found) for (const int d : way.doors)
            if (static_cast<size_t>(d) < really->second.size() && really->second[d] && d != step.door && opens.at(step.area)[d]) {
                Step first{Step::Door, step.area, map.doors()[d].at, d, 0};
                first.by_hand = by_hand(step.area, d);
                return first;
            }
        return step;
    };
    for (const bool through : {false, true}) {
        const auto places = spread(through);
        Step best;
        float least = kNoWay;
        for (const std::string& area : here) {
            const auto at = places.find(area);
            if (at == places.end()) continue;
            const WalkMap& map = *maps_.at(area);
            for (const Place& p : at->second) {
                const float m = map.metres(map.field(p.at, shut(area, through)), feet) + p.left;
                if (m < least) { least = m, best = {p.kind, area, p.at, kNone, 0, p.ride}; best.words = p.words; }
            }
        }
        if (best.kind == Step::None) continue;
        if (!through) return by_its_doors(best);
        // Something locked lies between. In this area: what has to be fetched and opened first?
        const WalkMap& map = *maps_.at(best.area);
        const auto doors = shut(best.area, false);
        Keys keys{std::vector<uint8_t>(map.doors().size(), 0), std::vector<std::vector<Spot>>(map.doors().size()), std::vector<std::optional<Spot>>(map.doors().size())};
        for (size_t d = 0; d < map.doors().size(); ++d) {
            keys.from[d] = opens_from(best.area, static_cast<int>(d));
            for (const auto& opener : map.doors()[d].openers) {
                if (opener.key == 2) keys.openable[d] = 1;
                for (const int item : opener.items) {
                    if (item_held(item)) keys.openable[d] = 1;
                    for (const KeyPlace& k : keys_) if (k.item == item && k.area == best.area && fits(k.who, who) && !on(k.taken)) keys.key_places[d].push_back(k.at);
                }
            }
        }
        const auto order = order_of_doors(map, feet, best.at, doors, keys);
        if (!order || order->empty()) {  // the guide leads up to the door and says what it needs
            const auto way = map.way(map.field(best.at, shut(best.area, true)), feet);
            for (const int d : way.doors) if (static_cast<size_t>(d) < doors.doors.size() && doors.doors[d]) { best.door = d; break; }
            if (look_for_keys) if (const auto fetch = key_first(found_here, feet, targets, who, closed, item_held, on)) return *fetch;
            // Nothing locked on the way to a crossing: the lock lies beyond it, in another area. Leading there as "next area" took the player
            // to a locked door (test 33); no way is the honest answer.
            if (best.door == kNone && best.kind == Step::Passage) return {};
            return best;
        }
        const Stage& first = order->front();
        best.door = first.door;
        best.ride = false;
        if (!first.fetch) { best.kind = Step::Door, best.at = map.doors()[first.door].at, best.by_hand = by_hand(best.area, first.door); return by_its_doors(best); }
        best.kind = Step::Key, best.at = *first.fetch;
        for (const KeyPlace& k : keys_) if (distance(k.at, best.at) < 0.01f) best.item = k.item;
        return by_its_doors(best);
    }
    return {};
}

}  // namespace re2a::nav
