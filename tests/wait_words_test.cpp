// SPDX-License-Identifier: GPL-3.0-only
#include <cstdio>
#include <vector>
#include "wait_words.h"
using re2a::WaitWords;
static int failed = 0;
static void expect(const std::vector<std::string>& got, const std::vector<std::string>& wanted, const char* what) {
    if (got == wanted) return;
    ++failed;
    std::printf("FAILED %s\n", what);
    for (const auto& g : got) std::printf("  got: %s\n", g.c_str());
}
int main() {
    constexpr uint64_t s = 1000;
    const auto run = [](auto picture, auto loading, uint64_t from, uint64_t to, uint64_t step = 500) {
        WaitWords w; std::vector<std::string> all;
        for (uint64_t t = from; t <= to; t += step) if (auto text = w.tick(t, picture(t), loading(t), 20); !text.empty()) all.push_back(std::to_string((t - from) / 1000) + " " + text);
        return all;
    };
    const auto now = [](uint64_t t) { return t; };
    const auto never = [](uint64_t) { return uint64_t(0); };
    expect(run(now, never, 100 * s, 400 * s), {}, "play is silent");
    expect(run(never, never, 100 * s, 400 * s), {}, "before the first picture");
    expect(run(now, now, 100 * s, 200 * s), {"45 Still loading, 20 percent", "90 Still loading, 20 percent"}, "every 45 seconds");
    expect(run(now, [](uint64_t t) { return t < 130 * s ? t : 130 * s; }, 100 * s, 300 * s), {}, "short loading");
    // Two short ones in a row do not add up.
    expect(run(now, [](uint64_t t) { return t < 130 * s ? t : t < 140 * s ? 130 * s : t < 170 * s ? t : 170 * s; }, 100 * s, 300 * s), {}, "two short ones");
    const auto stops = [](uint64_t t) { return t < 110 * s ? t : 110 * s; };
    expect(run(stops, never, 100 * s, 190 * s), {"30 No picture from the game for 20 seconds. It may have crashed.", "75 Still no picture, 65 seconds."}, "standing still");
    expect(run(stops, stops, 100 * s, 140 * s), {"30 No picture from the game for 20 seconds. It may have crashed."}, "stops while loading");
    expect(run([](uint64_t t) { return t < 110 * s || t > 135 * s ? t : 110 * s; }, never, 100 * s, 200 * s), {"30 No picture from the game for 20 seconds. It may have crashed.", "35 The game is running again."}, "comes back");
    WaitWords w;
    w.tick(100 * s, 100 * s, 0, -1);
    if (!w.tick(5000 * s, 100 * s, 0, -1).empty()) ++failed, std::puts("FAILED after sleep");
    std::puts(failed ? "wait_words_test: FAILED" : "wait_words_test: all passed");
    return failed != 0;
}
