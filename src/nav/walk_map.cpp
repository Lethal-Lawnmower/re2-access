// SPDX-License-Identifier: GPL-3.0-only
#include "walk_map.h"

#include <algorithm>
#include <cstring>
#include <queue>

namespace re2a::nav {
namespace {

constexpr uint32_t kFormat = 2;
constexpr float kThroughDoor = 1000, kAtBump = 25, kBumpSize = 0.7f;
constexpr float kBelow = 0.6f;                      // a thing belongs to a cell up to this far over it
constexpr float kOffEdge = 0.12f;                   // the way keeps this far from the ends of an edge where there is room

int64_t square(int x, int z) { return static_cast<int64_t>(x) << 32 | static_cast<uint32_t>(z); }
float cross(const Spot& o, const Spot& a, const Spot& b) { return (a.x - o.x) * (b.z - o.z) - (a.z - o.z) * (b.x - o.x); }
Spot between(const Spot& a, const Spot& b, float t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t}; }

Spot nearest_on(const Spot& p, const Spot& a, const Spot& b) {
    const float dx = b.x - a.x, dz = b.z - a.z, length = dx * dx + dz * dz;
    return between(a, b, length > 0 ? std::clamp(((p.x - a.x) * dx + (p.z - a.z) * dz) / length, 0.0f, 1.0f) : 0);
}

class Reader {
public:
    explicit Reader(const std::vector<uint8_t>& data) : data_(data) {}
    template <class T> T get() {
        T value{};
        if (at_ + sizeof(T) > data_.size()) { good_ = false; return value; }
        std::memcpy(&value, data_.data() + at_, sizeof(T));
        at_ += sizeof(T);
        return value;
    }
    std::string text() {
        const size_t n = get<uint16_t>();
        if (at_ + n > data_.size()) { good_ = false; return {}; }
        std::string s(data_.begin() + at_, data_.begin() + at_ + n);
        at_ += n;
        return s;
    }
    uint32_t count(size_t each) {  // of things that need at least `each` bytes: a damaged file must not fill the memory
        const uint32_t n = get<uint32_t>();
        if (n > (data_.size() - at_) / each) good_ = false;
        return good_ ? n : 0;
    }
    Spot spot() { const float x = get<float>(), y = get<float>(), z = get<float>(); good_ = good_ && std::isfinite(x + y + z); return {x, y, z}; }
    bool good() const { return good_; }
    bool done() const { return good_ && at_ == data_.size(); }

private:
    const std::vector<uint8_t>& data_;
    size_t at_ = 0;
    bool good_ = true;
};

}  // namespace

std::optional<WalkMap> WalkMap::read(const std::vector<uint8_t>& data) {
    Reader in(data);
    if (in.get<uint32_t>() != 0x4D324552 || in.get<uint32_t>() != kFormat) return std::nullopt;  // "RE2M"
    WalkMap map;
    map.name_ = in.text();
    for (uint32_t i = 0, n = in.count(12); i < n; ++i) map.points_.push_back(in.spot());
    for (uint32_t i = 0, n = in.count(2); i < n; ++i) map.rooms_.push_back(in.text());
    const auto inside = [](int i, size_t n) { return i >= 0 && static_cast<size_t>(i) < n; };
    for (uint32_t i = 0, n = in.count(16); i < n; ++i) {
        Cell c{};
        for (int& p : c.point) if (p = in.get<int>(); !inside(p, map.points_.size())) return std::nullopt;
        c.room = in.get<uint16_t>(), c.kind = in.get<uint16_t>();
        if (c.room >= map.rooms_.size()) return std::nullopt;
        for (int k : {1, 2}) if (distance(map.points_[c.point[0]], map.points_[c.point[k]]) > 500) return std::nullopt;  // no floor is that large
        map.cells_.push_back(c);
    }
    std::vector<std::pair<int, int>> edges;
    for (uint32_t i = 0, n = in.count(24); i < n; ++i) {
        Link l{};
        l.from = in.get<int>(), l.to = in.get<int>(), l.how = static_cast<How>(in.get<int>());
        const int a = in.get<int>(), b = in.get<int>();
        l.gate = in.get<int>();
        if (!inside(l.from, map.cells_.size()) || !inside(l.to, map.cells_.size()) || l.how > How::Cross) return std::nullopt;
        if (l.how == How::Walk && (!inside(a, map.points_.size()) || !inside(b, map.points_.size()))) return std::nullopt;
        map.links_.push_back(l);
        edges.emplace_back(a, b);
    }
    for (uint32_t i = 0, n = in.count(22); i < n; ++i) {
        Door d;
        d.name = in.text(), d.at = in.spot();
        for (uint32_t k = 0, m = in.count(4); k < m; ++k) if (d.cells.push_back(in.get<int>()); !inside(d.cells.back(), map.cells_.size())) return std::nullopt;
        for (uint32_t k = 0, m = in.count(4); k < m; ++k) {
            Opener o{in.get<char>(), in.get<uint8_t>(), {}};
            for (int j = in.get<uint16_t>(); j > 0 && in.good(); --j) o.items.push_back(in.get<int>());
            d.openers.push_back(std::move(o));
        }
        map.doors_.push_back(std::move(d));
    }
    if (!in.done() || map.cells_.empty()) return std::nullopt;
    for (const Link& l : map.links_) if (l.gate != kNone && !inside(l.gate, map.doors_.size())) return std::nullopt;
    for (Cell& c : map.cells_) {
        const Spot &a = map.points_[c.point[0]], &b = map.points_[c.point[1]], &d = map.points_[c.point[2]];
        c.middle = {(a.x + b.x + d.x) / 3, (a.y + b.y + d.y) / 3, (a.z + b.z + d.z) / 3};
    }
    for (size_t i = 0; i < map.links_.size(); ++i) {
        Link& l = map.links_[i];
        if (l.how == How::Walk) {
            l.a = map.points_[edges[i].first], l.b = map.points_[edges[i].second];
            // Left end first, seen in the direction of the walk: the pulling of the way needs to know which is which.
            if (cross(l.a, l.b, map.cells_[l.from].middle) > 0) std::swap(l.a, l.b);
            l.out = l.in = between(l.a, l.b, 0.5f);
        } else {
            l.a = l.out = map.cells_[l.from].middle, l.b = l.in = map.cells_[l.to].middle;
        }
    }
    map.finish();
    return map;
}

void WalkMap::finish() {
    out_.resize(cells_.size()), in_.resize(cells_.size());
    for (size_t i = 0; i < links_.size(); ++i) out_[links_[i].from].push_back(static_cast<int>(i)), in_[links_[i].to].push_back(static_cast<int>(i));
    part_.assign(cells_.size(), kNone);
    for (size_t i = 0; i < cells_.size(); ++i) {
        if (part_[i] != kNone) continue;
        const int part = static_cast<int>(part_size_.size());
        part_size_.push_back(0);
        part_[i] = part;
        for (std::vector<int> todo{static_cast<int>(i)}; !todo.empty();) {
            const int cell = todo.back();
            todo.pop_back();
            ++part_size_[part];
            const auto take = [&](int c) { if (part_[c] == kNone) part_[c] = part, todo.push_back(c); };
            for (int l : out_[cell]) take(links_[l].to);
            for (int l : in_[cell]) take(links_[l].from);
        }
    }
    door_of_.assign(cells_.size(), kNone);
    for (size_t d = 0; d < doors_.size(); ++d) for (int c : doors_[d].cells) door_of_[c] = static_cast<int>(d);
    for (size_t i = 0; i < cells_.size(); ++i) {
        const Spot a = corner(i, 0), b = corner(i, 1), c = corner(i, 2);
        const auto low = [](float u, float v, float w) { return static_cast<int>(std::floor(std::min({u, v, w}) - 2)); };
        const auto high = [](float u, float v, float w) { return static_cast<int>(std::floor(std::max({u, v, w}) + 2)); };
        for (int x = low(a.x, b.x, c.x); x <= high(a.x, b.x, c.x); ++x)
            for (int z = low(a.z, b.z, c.z); z <= high(a.z, b.z, c.z); ++z) grid_[square(x, z)].push_back(static_cast<int>(i));
    }
}

float WalkMap::off(int cell, const Spot& p, Spot* nearest) const {
    const Spot a = corner(cell, 0), b = corner(cell, 1), c = corner(cell, 2);
    const float u = cross(a, b, p), v = cross(b, c, p), w = cross(c, a, p);
    constexpr float kEdge = 1e-5f;
    if ((u >= -kEdge && v >= -kEdge && w >= -kEdge) || (u <= kEdge && v <= kEdge && w <= kEdge)) {
        if (nearest) *nearest = {p.x, height(cell, p), p.z};
        return 0;
    }
    float best = kNoWay;
    for (const auto& [from, to] : {std::pair{a, b}, {b, c}, {c, a}}) {
        const Spot n = nearest_on(p, from, to);
        if (const float d = flat(n, p); d < best) { best = d; if (nearest) *nearest = n; }
    }
    return best;
}

Spot WalkMap::beside(const Spot& thing, float reach) const {
    const int own = cell_at(thing);
    const auto found = grid_.find(square(static_cast<int>(std::floor(thing.x)), static_cast<int>(std::floor(thing.z))));
    if (found == grid_.end()) return thing;
    Spot best = thing;
    float least = reach;
    for (int c : found->second) {
        if (own != kNone && (part_[c] == part_[own] || part_size_[part_[c]] < 4 * part_size_[part_[own]])) continue;
        if (own == kNone && part_size_[part_[c]] < 40) continue;
        Spot at;
        const float d = off(c, thing, &at);
        at.y = height(c, at);
        if (d < least && at.y > thing.y - 2.2f && at.y < thing.y + kBelow) least = d, best = at;
    }
    return best;
}

std::optional<Spot> WalkMap::nearest_floor(const Spot& p, float reach) const {
    std::optional<Spot> best;
    for (size_t i = 0; i < cells_.size(); ++i) {
        if (part_size_[part_[i]] < 40 || std::abs(cells_[i].middle.y - p.y) > 2 || flat(cells_[i].middle, p) > reach + 10) continue;
        Spot at;
        const float d = off(static_cast<int>(i), p, &at);
        if (d < reach) reach = d, at.y = height(static_cast<int>(i), at), best = at;
    }
    return best;
}

int WalkMap::cell_under(const Spot& feet, float reach) const {
    const int c = cell_at(feet, reach, nullptr, 0.7f);
    return c != kNone ? c : cell_at(feet, reach);
}

int WalkMap::cell_at(const Spot& p, float reach, float* away, float above) const {
    const auto found = grid_.find(square(static_cast<int>(std::floor(p.x)), static_cast<int>(std::floor(p.z))));
    int best = kNone;
    float least = kNoWay;
    if (found != grid_.end())
        for (int i : found->second) {
            const float ya = corner(i, 0).y, yb = corner(i, 1).y, yc = corner(i, 2).y;
            if (p.y < std::min({ya, yb, yc}) - kBelow || p.y > std::max({ya, yb, yc}) + above) continue;
            const float d = off(i, p);
            if (d > reach) continue;
            const float rank = d + std::abs(height(i, p) - p.y) * 0.001f;  // two floors in reach: the nearer one
            if (rank < least) least = rank, best = i;
        }
    if (away) *away = best == kNone ? kNoWay : off(best, p);
    return best;
}

// Not straight back, and not up a ladder only to climb down again: such ways exist in the mesh, not for the player.
static bool turns_back(const WalkMap::Link& l, const WalkMap::Link& after) {
    return l.from == after.to || (l.how == How::Ladder && after.how == How::Ladder && (l.in.y > l.out.y) != (after.in.y > after.out.y));
}

// The closed door that forbids this link, if any. Standing in a closed door, one may step out of it.
int WalkMap::shut_by(const Link& l, const Closed& closed) const {
    const auto is = [&](int d) { return d != kNone && static_cast<size_t>(d) < closed.doors.size() && closed.doors[d]; };
    if (is(l.gate)) return l.gate;
    return is(door_of_[l.to]) && door_of_[l.from] != door_of_[l.to] ? door_of_[l.to] : kNone;
}

int WalkMap::in_closed_door(const Spot& feet, const std::vector<uint8_t>& closed) const {
    const int cell = cell_under(feet), door = cell == kNone ? kNone : door_of_[cell];
    return door != kNone && static_cast<size_t>(door) < closed.size() && closed[door] ? door : kNone;
}

WalkMap::Reach WalkMap::reach(const Spot& start, const Closed& closed) const {
    Reach r{std::vector<uint8_t>(cells_.size(), 0), std::vector<uint8_t>(doors_.size(), 0)};
    const int first = cell_under(start);
    if (first == kNone) return r;
    r.cells[first] = 1;
    std::vector<uint8_t> taken(links_.size(), 0);
    std::vector<int> todo;
    const auto take = [&](int link) {
        const Link& l = links_[link];
        if (taken[link]) return;
        if (const int d = shut_by(l, closed); d != kNone) { r.doors[d] = 1; return; }
        taken[link] = 1, r.cells[l.to] = 1;
        todo.push_back(link);
    };
    for (int l : out_[first]) take(l);
    while (!todo.empty()) {
        const int link = todo.back();
        todo.pop_back();
        for (int l : out_[links_[link].to]) if (!turns_back(links_[link], links_[l])) take(l);
    }
    return r;
}

WalkMap::Field WalkMap::field(const Spot& goal, const Closed& closed, float reach) const {
    Field f;
    f.goal = goal;
    f.goal_cell = cell_at(goal, reach);
    f.left.assign(links_.size(), kNoWay);
    f.next.assign(links_.size(), kNone);
    if (f.goal_cell == kNone) return f;
    // What it costs to take a link: nothing for a walk, kNoWay if it cannot be taken. Standing in a closed door, one may step out of it.
    const auto price = [&](const Link& l) {
        float cost = l.how == How::Walk ? 0 : distance(l.out, l.in) * (l.how == How::Ladder ? 1.5f : 1.0f);
        if (shut_by(l, closed) != kNone) { if (!closed.through) return kNoWay; cost += kThroughDoor; }
        for (const Spot& b : closed.bumps) if (std::abs(b.y - l.in.y) < 1.5f && flat(nearest_on(b, l.a, l.b), b) < kBumpSize) cost += kAtBump;
        return cost;
    };
    using Entry = std::pair<float, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> todo;
    const auto offer = [&](int link, float from_here, int next) {
        const float cost = price(links_[link]);
        if (cost >= kNoWay || from_here + cost >= f.left[link]) return;
        f.left[link] = from_here + cost, f.next[link] = next;
        todo.emplace(f.left[link], link);
    };
    for (int l : in_[f.goal_cell]) offer(l, flat(links_[l].in, goal), kNone);
    while (!todo.empty()) {
        const auto [metres, link] = todo.top();
        todo.pop();
        if (metres > f.left[link]) continue;
        const Link& after = links_[link];
        for (int l : in_[after.from]) if (!turns_back(links_[l], after)) offer(l, metres + distance(links_[l].in, links_[link].out), link);
    }
    return f;
}

int WalkMap::first_link(const Field& f, int cell, const Spot& start, float* metres) const {
    int best = kNone;
    float least = kNoWay;
    for (int l : out_[cell]) if (const float d = f.left[l] + flat(start, links_[l].out); f.left[l] < kNoWay && d < least) least = d, best = l;
    if (metres) *metres = least;
    return best;
}

float WalkMap::metres(const Field& f, const Spot& start) const {
    const int cell = cell_under(start);
    if (cell == kNone || f.goal_cell == kNone) return kNoWay;
    if (cell == f.goal_cell) return flat(start, f.goal);
    float m;
    first_link(f, cell, start, &m);
    return m;
}

WalkMap::Way WalkMap::way(const Field& f, const Spot& start) const {
    Way way;
    const int cell = cell_under(start);
    if (cell == kNone || f.goal_cell == kNone) return way;
    Spot here = start, goal = f.goal;
    off(cell, start, &here), off(f.goal_cell, f.goal, &goal);
    std::vector<int> chain;
    if (cell != f.goal_cell) {
        for (int l = first_link(f, cell, start, nullptr); l != kNone; l = f.next[l]) {
            chain.push_back(l);
            if (chain.size() > links_.size()) return way;
        }
        if (chain.empty()) return way;
    }
    const auto pass = [&](int d) { if (d != kNone && (way.doors.empty() || way.doors.back() != d)) way.doors.push_back(d); };
    pass(door_of_[cell]);
    for (int l : chain) pass(links_[l].gate), pass(door_of_[links_[l].to]);

    way.turns.push_back({here, How::Walk});
    // Each stretch on foot is pulled tight like a string through its edges ("funnel"); ladders and drops stand between stretches.
    const auto pull = [&](size_t first, size_t last, const Spot& to) {
        struct Edge { Spot left, right; };
        std::vector<Edge> edges;
        for (size_t i = first; i < last; ++i) {
            const Link& l = links_[chain[i]];
            const float width = flat(l.a, l.b), t = width > 0 ? std::min(kOffEdge / width, 0.45f) : 0;
            edges.push_back({between(l.a, l.b, t), between(l.b, l.a, t)});
        }
        edges.push_back({to, to});
        Spot apex = way.turns.back().at, left = apex, right = apex;
        size_t left_at = 0, right_at = 0;
        const auto same = [](const Spot& a, const Spot& b) { return flat(a, b) < 1e-4f; };
        const auto add = [&](const Spot& p) { if (!same(way.turns.back().at, p)) way.turns.push_back({p, How::Walk}); };
        for (size_t i = 0; i < edges.size(); ++i) {
            // `cross` grows to the left of the walk with this map's axes.
            if (cross(apex, right, edges[i].right) >= 0) {
                if (same(apex, right) || cross(apex, left, edges[i].right) < 0) right = edges[i].right, right_at = i;
                else { add(left); apex = left; i = left_at; left = right = apex; right_at = left_at; continue; }
            }
            if (cross(apex, left, edges[i].left) <= 0) {
                if (same(apex, left) || cross(apex, right, edges[i].left) > 0) left = edges[i].left, left_at = i;
                else { add(right); apex = right; i = right_at; left = right = apex; left_at = right_at; continue; }
            }
        }
        add(to);
    };
    size_t from = 0;
    for (size_t i = 0; i < chain.size(); ++i) {
        const Link& l = links_[chain[i]];
        if (l.how == How::Walk) continue;
        pull(from, i, l.out);
        way.turns.push_back({l.in, l.how});
        from = i + 1;
    }
    pull(from, chain.size(), goal);
    // Bends that hardly are any, near the player: farther on they do not matter yet, and looking costs time.
    float run = 0;
    for (size_t i = 1; i + 1 < way.turns.size() && run < 15;) {
        const Turn &before = way.turns[i - 1], &here = way.turns[i], &after = way.turns[i + 1];
        const bool small = here.how == How::Walk && after.how == How::Walk && flat(before.at, after.at) < 15 && flat(nearest_on(here.at, before.at, after.at), here.at) < 0.15f;
        if (small && clear(before.at, after.at, {})) way.turns.erase(way.turns.begin() + static_cast<long>(i)); else run += distance(before.at, here.at), ++i;
    }
    for (size_t i = 1; i < way.turns.size(); ++i) way.length += distance(way.turns[i - 1].at, way.turns[i].at);
    way.found = true;
    return way;
}

bool WalkMap::clear(const Spot& from, const Spot& to, const Closed& closed) const {
    const auto is_closed = [&](int cell) { const int d = door_of_[cell]; return d != kNone && static_cast<size_t>(d) < closed.doors.size() && closed.doors[d]; };
    const int steps = std::max(1, static_cast<int>(std::ceil(flat(from, to) / 0.1f)));
    float floor = from.y;  // the line goes up and down with the floor: stairs are not a slope from one end to the other
    for (int i = 0; i <= steps; ++i) {
        Spot p = between(from, to, static_cast<float>(i) / steps);
        p.y = floor;
        const int c = cell_at(p, 0.05f, nullptr, 0.7f);
        if (c == kNone || is_closed(c)) return false;
        floor = height(c, p);
    }
    return std::abs(floor - to.y) < 1;
}

float WalkMap::height(int cell, const Spot& p) const {
    const Spot a = corner(cell, 0), b = corner(cell, 1), c = corner(cell, 2);
    const float whole = cross(a, b, c);
    if (std::abs(whole) < 1e-6f) return cells_[cell].middle.y;
    const float u = cross(b, c, p) / whole, v = cross(c, a, p) / whole;
    return std::clamp(u * a.y + v * b.y + (1 - u - v) * c.y, std::min({a.y, b.y, c.y}), std::max({a.y, b.y, c.y}));
}

std::optional<std::vector<Stage>> order_of_doors(const WalkMap& map, const Spot& start, const Spot& goal, const WalkMap::Closed& closed, const Keys& keys) {
    const size_t n = map.doors().size();
    const int goal_cell = map.cell_at(goal);
    if (goal_cell == kNone) return std::nullopt;
    std::vector<std::vector<int>> key_cells(n);
    for (size_t d = 0; d < std::min(n, keys.key_places.size()); ++d) for (const Spot& k : keys.key_places[d]) key_cells[d].push_back(map.cell_at(k));
    // Opens, round by round, everything that can be reached, until the goal can be. `banned`: doors that must stay closed.
    const auto attempt = [&](const std::vector<uint8_t>& banned) -> std::optional<std::vector<Stage>> {
        WalkMap::Closed now = closed;
        now.through = false;
        std::vector<Stage> stages;
        for (;;) {
            const auto reach = map.reach(start, now);
            if (reach.cells[goal_cell]) return stages;
            bool opened = false;
            for (size_t d = 0; d < n; ++d) {
                if (!reach.doors[d] || banned[d]) continue;
                if (d < keys.from.size() && keys.from[d]) if (const int beside = map.cell_at(*keys.from[d]); beside != kNone && !reach.cells[beside]) continue;
                const bool ready = d < keys.openable.size() && keys.openable[d];
                std::optional<Spot> fetch;
                if (!ready) for (size_t k = 0; k < key_cells[d].size() && !fetch; ++k) if (key_cells[d][k] != kNone && reach.cells[key_cells[d][k]]) fetch = keys.key_places[d][k];
                if (!ready && !fetch) continue;
                stages.push_back({static_cast<int>(d), fetch});
                now.doors[d] = 0;
                opened = true;
            }
            if (!opened) return std::nullopt;
        }
    };
    std::vector<uint8_t> banned(n, 0);
    auto best = attempt(banned);
    if (!best) return best;
    // Drop every door that is not needed.
    for (size_t i = best->size(); i-- > 0;) {
        if (i >= best->size()) continue;
        std::vector<uint8_t> without = banned;
        without[(*best)[i].door] = 1;
        if (auto shorter = attempt(without); shorter && shorter->size() < best->size()) best = std::move(shorter), banned = std::move(without), i = best->size();
    }
    return best;
}

}  // namespace re2a::nav
