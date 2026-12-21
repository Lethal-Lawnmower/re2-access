// SPDX-License-Identifier: GPL-3.0-only
// An invented floor: g++ -std=c++20 -Isrc tests/walk_map_test.cpp src/nav/walk_map.cpp src/nav/guide.cpp -o build/walk_map_test && build/walk_map_test
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <map>

#include "nav/guide.h"
#include "nav/objective.h"
#include "nav/walk_map.h"
using namespace re2a::nav;

static int failed = 0;
#define CHECK(x) do { if (!(x)) { ++failed; std::printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

struct Bytes {
    std::vector<uint8_t> data;
    template <class T> Bytes& put(T v) { const auto* p = reinterpret_cast<const uint8_t*>(&v); data.insert(data.end(), p, p + sizeof v); return *this; }
    Bytes& text(const std::string& s) { put<uint16_t>(s.size()); data.insert(data.end(), s.begin(), s.end()); return *this; }
};

// One metre squares from a drawing, two cells each. '#' wall, '.' floor, 'a'.. doors. Links of every pair that shares an edge.
static std::vector<uint8_t> drawn(const std::vector<std::string>& rows, const std::vector<std::array<int, 5>>& extra = {}) {
    std::vector<Spot> points;
    std::map<std::pair<int, int>, int> number;
    const auto point = [&](int x, int z) { auto [it, made] = number.try_emplace({x, z}, points.size()); if (made) points.push_back({float(x), 0, float(z)}); return it->second; };
    std::vector<std::array<int, 3>> cells;
    std::map<char, std::vector<int>> doors;
    for (size_t z = 0; z < rows.size(); ++z)
        for (size_t x = 0; x < rows[z].size(); ++x) {
            const char c = rows[z][x];
            if (c == '#') continue;
            const int a = point(x, z), b = point(x + 1, z), d = point(x, z + 1), e = point(x + 1, z + 1);
            if (c != '.') doors[c].insert(doors[c].end(), {int(cells.size()), int(cells.size()) + 1});
            cells.push_back({a, b, d}), cells.push_back({b, e, d});
        }
    Bytes out;
    out.put<uint32_t>(0x4D324552).put<uint32_t>(2).text("test").put<uint32_t>(points.size());
    for (const Spot& p : points) out.put(p);
    out.put<uint32_t>(1).text("room").put<uint32_t>(cells.size());
    for (const auto& c : cells) out.put(c).put<uint32_t>(0);
    std::vector<std::array<int, 5>> links = extra;
    for (int a = 0; a < int(cells.size()); ++a)
        for (int b = 0; b < int(cells.size()); ++b) {
            std::vector<int> shared;
            for (int p : cells[a]) for (int q : cells[b]) if (p == q) shared.push_back(p);
            if (a != b && shared.size() == 2) links.push_back({a, b, 0, shared[0], shared[1]});
        }
    out.put<uint32_t>(links.size());
    for (const auto& l : links) out.put(l).put<int>(-1);
    out.put<uint32_t>(doors.size());
    for (const auto& [name, in] : doors) {
        out.text(std::string(1, name)).put(points[cells[in[0]][0]]).put<uint32_t>(in.size());
        for (int c : in) out.put(c);
        out.put<uint32_t>(1).put('*').put<uint8_t>(1).put<uint16_t>(1).put<int>(7);
    }
    return out.data;
}

int main() {
    {   // strayed after arriving: sound without words, and words again after a long way round
        const std::shared_ptr<const WalkMap> map = std::make_shared<const WalkMap>(*WalkMap::read(drawn({"............"})));
        std::vector<std::string> said;
        int ways = 0, arrivals = 0;
        Guide guide([&](const std::string& t, bool) { said.push_back(t); }, [&](Noise n, const Spot&) { ++(n == Noise::Way ? ways : arrivals); });
        guide.set_map(map);
        uint32_t now = 1000;
        const auto walk = [&](float from, float to) { for (float x = from; guide.on() && std::abs(x - to) > 0.05f; x += from < to ? 0.1f : -0.1f) guide.tick({true, {x, 0, 0.5f}, 0, true}, now += 50); };
        Goal goal{"g", "Statue", {1, 0, 0.5f}};
        guide.start(goal, now);
        walk(5, 1);
        CHECK(!guide.on() && arrivals == 1 && said.size() == 2 && said.back().starts_with("Arrived, Statue"));
        goal.again = true, ways = 0;
        guide.start(goal, now);
        walk(3.6f, 1);
        CHECK(!guide.on() && ways > 0 && arrivals == 2 && said.size() == 2);
        guide.start(goal, now);
        walk(3.6f, 9), walk(9, 1);
        CHECK(!guide.on() && arrivals == 3 && said.size() == 3 && said.back().starts_with("Arrived, Statue"));
    }
    {   // around a wall: the string is pulled tight at its end
        const auto map = WalkMap::read(drawn({".....", "####.", "....."}));
        CHECK(map);
        const auto f = map->field({0.5f, 0, 2.5f}, {});
        const auto w = map->way(f, {0.5f, 0, 0.5f});
        CHECK(w.found && w.turns.size() == 4);
        if (w.turns.size() != 4) for (const auto& t : w.turns) std::printf("  %.2f %.2f %.2f\n", t.at.x, t.at.y, t.at.z);
        CHECK(w.length > 8 && w.length < 8.4f);  // 3.5 + 1 + 3.5 at least
        for (size_t i = 1; i < w.turns.size(); ++i) CHECK(map->clear(w.turns[i - 1].at, w.turns[i].at, {}));
        CHECK(!map->clear({0.5f, 0, 0.5f}, {0.5f, 0, 2.5f}, {}));
        const auto straight = map->way(map->field({4.5f, 0, 0.3f}, {}), {0.2f, 0, 0.7f});
        CHECK(straight.turns.size() == 2);
        CHECK(map->metres(f, {0.5f, 0, 0.5f}) >= w.length - 0.01f);
    }
    {   // doors
        const auto map = WalkMap::read(drawn({"...a...", "##.####", "##b####", "##....."}));
        CHECK(map && map->doors().size() == 2);
        const Spot start{0.5f, 0, 0.5f}, right{6.5f, 0, 0.5f}, below{6.5f, 0, 3.5f};
        WalkMap::Closed both{{1, 1}, {}, false};
        CHECK(!map->way(map->field(right, both), start).found);
        auto through = both;
        through.through = true;
        const auto w = map->way(map->field(right, through), start);
        CHECK(w.found && w.doors == std::vector<int>{0});
        // The key of a lies behind b, which can be opened.
        Keys keys{{0, 1}, {{below}, {}}};
        auto order = order_of_doors(*map, start, right, both, keys);
        CHECK(order && order->size() == 2 && (*order)[0].door == 1 && !(*order)[0].fetch && (*order)[1].door == 0 && (*order)[1].fetch);
        // b is not needed when a opens by itself.
        order = order_of_doors(*map, start, right, both, {{1, 1}, {}});
        CHECK(order && order->size() == 1 && (*order)[0].door == 0);
        CHECK(!order_of_doors(*map, start, right, both, {{0, 0}, {}}));
        order = order_of_doors(*map, start, right, {{0, 1}, {}, false}, {});
        CHECK(order && order->empty());
        CHECK(map->way(map->field(start, both), {3.5f, 0, 0.5f}).found);  // out of a closed door one may walk
        CHECK(map->in_closed_door({3.5f, 0, 0.5f}, both.doors) == 0 && map->in_closed_door(start, both.doors) == kNone && map->in_closed_door({3.5f, 0, 0.5f}, {0, 1}) == kNone);
        {   // but standing in its doorway, the guide does not lead out on the far side
            Guide guide([](const std::string&, bool) {}, [](Noise, const Spot&) {});
            guide.set_map(std::make_shared<const WalkMap>(*map));
            guide.set_closed({1, 1});
            guide.start({"g", "Statue", right}, 1000);
            guide.tick({true, {2.5f, 0, 0.5f}, 0, false}, 1050);
            guide.tick({true, {3.4f, 0, 0.5f}, 0, false}, 1100);
            CHECK(guide.on() && guide.way().doors == std::vector<int>{0});
        }
        {   // the same in the plan: with its key, door a is led to from side A; from side B it stays locked
            const auto id = [](char c) { return std::string(32, c); };
            const auto goals = "O\t" + id('1') + "\t" + id('2') + "\nP\t" + id('3') + "\nT\ttest\t*\t6.5\t0\t0.5\t-\nG\ttest\ta\t-\nH\ttest\ta\t2.5\t0\t0.5\t4.5\t0\t0.5\n";
            Story story;
            CHECK(story.read_goals(goals));
            story.add_map(std::make_shared<const WalkMap>(*map));
            const auto held = [](int item) { return item == 7; };
            const auto on = [](const Id&) { return false; };
            const std::map<std::string, std::vector<uint8_t>> closed{{"test", {1, 0}}};
            const Step there = story.next({"test"}, start, {{"test", '*', right, Id{}}}, 'L', closed, held, on);
            CHECK(there.kind == Step::Door && there.door == 0 && !story.wrong_side("test", 0, start));
            const Step back = story.next({"test"}, right, {{"test", '*', start, Id{}}}, 'L', closed, held, on);
            CHECK(back.kind == Step::Goal && back.door == 0 && story.wrong_side("test", 0, right));
        }
        // A door that opens from its far side only cannot be opened from here, even if its bolt could be moved.
        CHECK(!order_of_doors(*map, start, right, both, {{1, 0}, {}, {Spot{4.5f, 0, 0.5f}, std::nullopt}}));
        CHECK(order_of_doors(*map, start, right, both, {{1, 0}, {}, {Spot{2.5f, 0, 0.5f}, std::nullopt}}));
    }
    {   // a drop goes one way, a bump makes the other way better
        const auto map = WalkMap::read(drawn({"..#.."}, {{3, 4, 2, -1, -1}}));
        const auto down = map->way(map->field({4.5f, 0, 0.5f}, {}), {0.5f, 0, 0.5f});
        CHECK(down.found && std::any_of(down.turns.begin(), down.turns.end(), [](auto& t) { return t.how == How::Drop; }));
        CHECK(!map->way(map->field({0.5f, 0, 0.5f}, {}), {4.5f, 0, 0.5f}).found);
        const auto ring = WalkMap::read(drawn({"...", ".#.", ".#.", "..."}));
        const Spot a{1.5f, 0, 0.5f}, b{1.5f, 0, 3.5f};
        const auto one = ring->way(ring->field(b, {}), a);
        const bool left = one.turns[1].at.x < 1.5f;
        const auto other = ring->way(ring->field(b, {{}, {{left ? 0.5f : 2.5f, 0, 2}}, false}), a);
        CHECK(other.found && (other.turns[1].at.x < 1.5f) != left);
    }
    {   // damaged files
        const auto good = drawn({"...a..."});
        for (size_t n = 0; n < good.size(); ++n) CHECK(!WalkMap::read({good.begin(), good.begin() + n}));
        auto wrong = good;
        wrong[4] = 9;
        CHECK(!WalkMap::read(wrong));
        for (size_t i = 8; i < good.size(); ++i) { auto d = good; d[i] ^= 0xFF; if (const auto m = WalkMap::read(d)) m->way(m->field({5.5f, 0, 0.5f}, {}), {0.5f, 0, 0.5f}); }
    }
    std::puts(failed ? "walk_map_test: FAILED" : "walk_map_test: all passed");
    return failed != 0;
}
