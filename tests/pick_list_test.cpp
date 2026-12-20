// SPDX-License-Identifier: GPL-3.0-only
// g++ -std=c++20 -Isrc tests/pick_list_test.cpp src/nav/pick_list.cpp -o build/pick_list_test && build/pick_list_test
#include <cstdio>

#include "nav/pick_list.h"
using namespace re2a::nav;
int main() {
    int failed = 0;
    std::string said;
    const auto is = [&](const std::string& want) { if (said != want) ++failed, std::printf("FAIL \"%s\", not \"%s\"\n", said.c_str(), want.c_str()); };
    PickList list([&](const std::string& s) { said = s; }, [](const Seen&) { return std::string("ahead"); });
    list.open(); is("Nothing seen yet");
    list.step(1); is("Nothing seen yet");
    list.change_group(1); is("Nothing seen yet");
    list.set({{"d", Group::Doors, "Door", {}, 7.2f}});
    list.open(); is("Doors. Door, 7 metres, ahead, 1 of 1");
    list.set({{"d", Group::Doors, "Door", {}, 7.2f}, {"a", Group::Items, "Far", {}, 30}, {"b", Group::Items, "Near", {}, 1}, {"c", Group::Items, "Lost", {}}});
    list.change_group(1); is("Items. Near, 1 metre, ahead, 1 of 3");
    list.step(1); is("Far, 30 metres, ahead, 2 of 3");
    list.step(1); is("Lost, ahead, no way known, 3 of 3");
    list.step(1); is("Near, 1 metre, ahead, 1 of 3");
    list.step(-1); is("Lost, ahead, no way known, 3 of 3");
    list.step(-1);
    list.set({{"a", Group::Items, "Far", {}, 2}, {"b", Group::Items, "Near", {}, 5}});  // the order changed, the choice did not
    if (!list.chosen() || list.chosen()->id != "a") ++failed, std::puts("FAIL choice lost");
    list.set({{"b", Group::Items, "Near", {}, 5}});                                     // taken meanwhile
    list.step(1); is("Near, 5 metres, ahead, 1 of 1");
    list.set({{"b", Group::Items, "Near", {}, 5}, {"objective", Group::Objectives, "Find it", {}, 40}});
    list.change_group(-1); is("Objectives. Find it, 40 metres, ahead, 1 of 1");
    list.set({{"objective", Group::Objectives, "Find it", {}, 48, false}});
    list.open(); is("Objectives. Find it, place not known, 1 of 1");
    using H = PickList::Holding;
    H h;
    const auto ev = [&](bool down, bool used, uint32_t now, H::Event want) { if (h.tick(down, used, now) != want) ++failed, std::printf("FAIL hold at %u\n", now); };
    ev(false, false, 0, H::Event::None), ev(true, false, 10, H::Event::None), ev(true, false, 200, H::Event::None), ev(false, false, 210, H::Event::ShortPress), ev(false, false, 220, H::Event::None);
    ev(true, false, 1000, H::Event::None), ev(true, false, 1250, H::Event::Open), ev(true, false, 1300, H::Event::None), ev(false, false, 1400, H::Event::Close);
    ev(true, false, 2000, H::Event::None), ev(true, true, 2020, H::Event::Open), ev(false, false, 2040, H::Event::Close);
    std::puts(failed ? "pick_list_test: FAILED" : "pick_list_test: all passed");
    return failed != 0;
}
