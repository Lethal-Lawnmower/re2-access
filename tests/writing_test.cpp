// SPDX-License-Identifier: GPL-3.0-only
#include <cstdio>
#include "writing.h"
using namespace re2a::writing;
static int failed = 0;
#define CHECK(x) do { if (!(x)) ++failed, std::printf("FAIL line %d: %s\n", __LINE__, #x); } while (0)
int main() {
    const Line wall{true, "hall", {0, 1.5f, 0}, 0, 4, 0.4f, "words"};      // on a wall, read from +z
    CHECK(readable(wall, {0, 1.6f, 3}, {0, 0, -1}));
    CHECK(!readable(wall, {0, 1.6f, 3}, {0, 0, 1}));                       // looking away
    CHECK(!readable(wall, {0, 1.6f, -3}, {0, 0, 1}));                      // from behind
    CHECK(!readable(wall, {0, 1.6f, 5}, {0, 0, -1}));                      // too far
    CHECK(!readable(wall, {3, 1.6f, 0.5f}, {-1, 0, -0.1f}));               // from the side
    const Line table{true, "hall", {0, 0.9f, 0}, kUp, 3, 0.4f, "words"};
    CHECK(readable(table, {0, 1.6f, -1}, {0, -0.6f, 1}));
    CHECK(same_place("rpd_b1", "rpd") && same_place("rpd", "rpd") && !same_place("gasstation2", "rpd") && !same_place("", "rpd"));
    int count = 0;
    const Line* all = lines(count);
    CHECK(count > 40);
    for (int i = 0; i < count; ++i) CHECK(all[i].metres > 1 && all[i].metres <= 20 && all[i].slack >= 0.4f && *all[i].words && (all[i].facing == kUp || (all[i].facing > -181 && all[i].facing < 361)));
    std::puts(failed ? "writing_test: FAILED" : "writing_test: all passed");
    return failed != 0;
}
