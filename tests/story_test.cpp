// SPDX-License-Identifier: GPL-3.0-only
// Tasks and conditions of an invented story: g++ -std=c++20 -Isrc tests/story_test.cpp src/nav/objective.cpp src/nav/walk_map.cpp -o build/story_test && build/story_test
#include <cstdio>
#include <set>

#include "nav/objective.h"
using namespace re2a::nav;

static int failed = 0;
#define CHECK(x) do { if (!(x)) { ++failed; std::printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

static std::string hex(int n) { char text[33]; std::snprintf(text, sizeof text, "%032x", n); return text; }
static Id id(int n) { Id i{}; i[15] = static_cast<uint8_t>(n); return i; }

int main() {
    std::set<Id> flags;
    std::set<int> items;
    const auto on = [&](const Id& i) { return flags.count(i) != 0; };
    const auto held = [&](int i) { return items.count(i) != 0; };
    const std::string goals = "O\t" + hex(1) + "\t" + hex(2) + "\nA\t" + hex(77) + "\nP\t" + hex(3) +
        "\nN\thall\tL\t1\t0\t0\ti80|" + hex(4) + "\tlever"           // carried, or used since
        "\nN\t-\t*\t0\t0\t0\t" + hex(5) + "\tlook at your items"
        "\nN\t-\t*\t0\t0\t0\t" + hex(6) + "+!" + hex(7) + "\t-"
        "\nT\thall\t*\t9\t0\t0\t-\n";
    Story story;
    CHECK(story.read_goals(goals));
    const Objective& o = story.objectives().at(0);
    std::string hint;
    auto now = [&](char who) { hint.clear(); return Story::open_targets(o, who, on, held, &hint); };
    CHECK(now('L').size() == 1 && now('L')[0].words == "lever" && hint.empty());
    CHECK(now('C').empty() && hint == "look at your items");          // the first task is not for this character
    items.insert(80);
    CHECK(now('L').empty() && hint == "look at your items");
    items.clear(), flags.insert(id(4));
    CHECK(now('L').empty());
    flags.insert(id(5));
    CHECK(now('L').empty() && hint.empty());                          // silent wait, not yet the ordinary place
    flags.insert(id(6));
    CHECK(now('L').size() == 1 && now('L')[0].at.x == 9);
    flags.insert(id(7));
    CHECK(now('L').empty());
    CHECK(story.find(id(77), on) == &o && !story.find(id(78), on));      // a later title is the same objective
    CHECK(story.flags().size() == 6);                                 // all that have to be asked for: 2 to 7
    {   // two parts open at once: while one waits in the items, the other one leads nowhere either (test 32: 256 m away, into a hole)
        Story two;
        CHECK(two.read_goals("O\t" + hex(10) + "\t" + hex(11) + "\nP\t" + hex(12) + "\nN\t-\t*\t0\t0\t0\t" + hex(12) + "\tlook at your items"
                             "\nT\thall\t*\t1\t0\t0\t-\nP\t" + hex(13) + "\nT\thall\t*\t50\t0\t0\t-\nP\t" + hex(14) + "\nT\thall\t*\t90\t0\t0\t-\n"));
        const Objective& w = two.objectives().at(0);
        flags.clear();
        hint.clear();
        CHECK(Story::open_targets(w, 'L', on, held, &hint).empty() && hint == "look at your items");
        flags.insert(id(12));
        hint.clear();
        const auto after = Story::open_targets(w, 'L', on, held, &hint);
        CHECK(after.size() == 1 && after[0].at.x == 50 && hint.empty());
    }
    for (const char* bad : {"i", "i0", "xyz", "+", "a|"}) {
        Story other;
        CHECK(!other.read_goals("O\t" + hex(1) + "\t" + hex(2) + "\nP\t" + hex(3) + "\nN\thall\tL\t1\t0\t0\t" + bad + "\tlever\n"));
    }
    std::printf(failed ? "story_test: %d failed\n" : "story_test: all passed\n", failed);
    return failed != 0;
}
