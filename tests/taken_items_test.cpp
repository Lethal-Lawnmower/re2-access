// SPDX-License-Identifier: GPL-3.0-only
#include <cstdio>
#include "taken_items.h"
static int failed = 0;
#define CHECK(x) do { if (!(x)) ++failed, std::printf("FAIL line %d: %s\n", __LINE__, #x); } while (0)
int main() {
    re2a::TakenItems t;
    CHECK(t.now(0, 100, {80}) && t.has(80) && !t.has(130));
    CHECK(!t.now(0, 110, {80}));                             // nothing new
    CHECK(!t.now(0, 120, {}) && t.has(80));                  // used up or stored: was taken all the same
    CHECK(t.now(0, 200, {130}) && t.has(130));
    re2a::TakenItems again;
    again.read(t.text());
    CHECK(again.has(80) && again.has(130) && !again.now(0, 210, {}));
    CHECK(again.now(0, 150, {}) && again.has(80) && !again.has(130));  // an earlier save
    CHECK(again.now(1, 150, {}) && !again.has(80));          // the other character
    re2a::TakenItems damaged;
    damaged.read("scenario 0\n80 5\nxx 9\n");
    CHECK(damaged.has(80) && damaged.all().size() == 1);
    damaged.read("rubbish");
    CHECK(damaged.has(80));
    std::puts(failed ? "taken_items_test: FAILED" : "taken_items_test: all passed");
    return failed != 0;
}
