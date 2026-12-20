// SPDX-License-Identifier: GPL-3.0-only
// g++ -std=c++20 -Isrc tests/heartbeat_test.cpp src/heartbeat.cpp -o build/heartbeat_test && build/heartbeat_test
#include <cstdio>
#include <initializer_list>

#include "heartbeat.h"
using re2a::heartbeat::beat;
int main() {
    int failed = 0;
#define CHECK(x) do { if (!(x)) ++failed, std::printf("FAIL line %d: %s\n", __LINE__, #x); } while (0)
    const auto on = beat({0.5f, -0.5f, 1});
    CHECK(on.locked && on.side == 0.5f && on.pause < 250);
    uint32_t before = 0;
    float strength = 2;
    for (float off = 1.5f; off < 60; off += 0.5f) {
        const auto b = beat({off, 0, 1});
        CHECK(!b.locked && b.pause > on.pause && b.pause >= before && b.strength <= strength && b.strength < on.strength);
        before = b.pause, strength = b.strength;
    }
    CHECK(beat({20, 0, 1}).side == 1 && beat({-20, 0, 1}).side == 0 && beat({0, 20, 1}).side == 0.5f);
    CHECK(beat({0, 10, 1}).hz > 150 && beat({0, -10, 1}).hz < 65 && beat({10, 0, 1}).hz == on.hz);
    CHECK(beat({90, 90, 1}).pause == beat({180, 0, 1}).pause);
    // Between warm and racing: the body.
    const auto body = beat({4, 0, 1, true});
    CHECK(!body.locked && body.pause > on.pause + 80 && body.pause < beat({1.1f, 0, 1}).pause - 150 && body.side > 0.5f);
    using re2a::heartbeat::stick_limit;
    for (const int strength : {25, 60, 100}) {
        CHECK(stick_limit(0, true, strength) < stick_limit(0, false, strength) && stick_limit(0, false, strength) <= stick_limit(1, false, strength));
        CHECK(stick_limit(10, false, strength) == 1 && stick_limit(90, false, strength) == 1);
    }
    CHECK(stick_limit(0, true, 0) == 1 && stick_limit(0, false, 25) > stick_limit(0, false, 100));
    std::printf("stick on the body: %.3f at 100, %.3f at 25\n", stick_limit(0, false, 100), stick_limit(0, false, 25));
    std::puts(failed ? "heartbeat_test: FAILED" : "heartbeat_test: all passed");
    return failed != 0;
}
