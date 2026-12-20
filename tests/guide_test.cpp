// SPDX-License-Identifier: GPL-3.0-only
// g++ -std=c++20 -Isrc tests/guide_test.cpp src/nav/guide.cpp src/nav/walk_map.cpp -o build/guide_test && build/guide_test
#include <cstdio>

#include "nav/guide.h"
using namespace re2a::nav;
int main() {
    int failed = 0;
    const auto is = [&](float yaw, Spot to, const std::string& want) {
        const std::string got = Guide::direction({true, {}, yaw, false}, to);
        if (got != want) ++failed, std::printf("FAIL yaw %.2f: %s, not %s\n", yaw, got.c_str(), want.c_str());
    };
    is(0, {0, 0, 1}, "ahead"), is(0, {-1, 0, 0}, "right"), is(0, {1, 0, 0}, "left"), is(0, {0, 0, -1}, "behind");
    is(0, {-1, 0, 1}, "ahead right"), is(1.5708f, {0, 0, 1}, "right"), is(1.5708f, {1, 0, 0}, "ahead"), is(3.1416f, {1, 0, 0}, "right");
    if (Guide::pause(40) != 800 || Guide::pause(0.5f) != 110 || Guide::pause(5) >= Guide::pause(10) || Guide::pause(10) >= Guide::pause(20)) ++failed, std::puts("FAIL pause");
    std::puts(failed ? "guide_test: FAILED" : "guide_test: all passed");
    return failed != 0;
}
