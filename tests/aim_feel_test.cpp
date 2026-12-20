// SPDX-License-Identifier: GPL-3.0-only
// g++ -std=c++20 -Isrc tests/aim_feel_test.cpp src/aim_feel.cpp src/sound/height_hum.cpp -o build/aim_feel_test && build/aim_feel_test
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "aim_feel.h"
#include "sound/height_hum.h"
using namespace re2a;
using namespace re2a::aim_feel;
int main() {
    int failed = 0;
#define CHECK(x) ((x) ? (void)0 : (void)(++failed, std::printf("FAIL line %d: %s\n", __LINE__, #x)))
    int a = 0, b = 0;
    uint32_t now = 1000;
    Feeler feeler;
    const auto look = [&](std::vector<Target> t, std::optional<heartbeat::Aim> point = {}) { now += 33; return feeler.step(t, feeler.choose(t), point, now); };
    const auto at = [](const void* id, float right, float up, float gap, bool hit = false) { return Target{id, right, up, gap, 3, hit}; };
    CHECK(!look({}).id);
    // Passing by: air on the side to turn to. Holding still: none, but the hum stays.
    look({at(&a, 14, 0, 11)});
    auto f = look({at(&a, 10, 4, 7)});
    CHECK(f.id == &a && f.air > 0.2f && f.side > 0.7f && f.edge == Edge::none && f.grit == 0 && f.hum > 0 && f.hum_hz > 230);
    const float narrow = f.breadth;
    for (int i = 0; i < 20; ++i) f = look({at(&a, 10, -4, 7)});
    CHECK(f.air < 0.02f && f.hum > 0.2f && f.hum_hz < 210);
    // It moves while the player holds still.
    f = look({at(&a, 7, -4, 4)});
    CHECK(f.air > 0.3f && f.breadth < narrow);
    // Onto the body, the point, off it, off the body.
    f = look({at(&a, 2, 0, 0, true)});
    CHECK(f.edge == Edge::body && f.on_body && f.grit > 0.3f && f.air == 0 && f.hum == 0 && f.side == 0.5f && f.ticks == 0);
    for (int i = 0; i < 6; ++i) f = look({at(&a, 2, 0, 0, true)}), CHECK(f.edge == Edge::none);
    f = look({at(&a, 0, 0, 0, true)}, heartbeat::Aim{0.5f, 0, 2});
    CHECK(f.edge == Edge::point && f.on_point && f.ticks > 0.3f);
    f = look({at(&a, 0, 0, 0, true)}, heartbeat::Aim{2.4f, 0, 2});
    CHECK(f.on_point);  // harder to leave
    f = look({at(&a, 0, 0, 0, true)}, heartbeat::Aim{3, 0, 2});
    CHECK(!f.on_point && f.on_body);
    for (int i = 0; i < 6; ++i) look({at(&a, 2, 0, 0, true)});
    f = look({at(&a, 4, 0, 1)});
    CHECK(f.on_body && f.edge == Edge::none);  // a slip
    look({at(&a, 4, 0, 1)}), f = look({at(&a, 4, 0, 1)});
    CHECK(!f.on_body && f.edge == Edge::off_body);
    // One that twitches at the edge must not spray clicks.
    int clicks = 0;
    for (int i = 0; i < 90; ++i) clicks += look({at(&a, 3, 0, i % 8 < 4 ? 0.0f : 1.0f, i % 8 < 4)}).edge != Edge::none;
    CHECK(clicks <= 20);
    // A second one comes near, then straight from the first onto it.
    for (int i = 0; i < 6; ++i) f = look({at(&a, 0, 0, 0, true), at(&b, -60, 0, 50)}), CHECK(!f.brush);
    f = look({at(&a, 0, 0, 0, true), at(&b, -12, 0, 9)});
    CHECK(f.brush && *f.brush < 0.2f && f.id == &a);
    CHECK(!look({at(&a, 0, 0, 0, true), at(&b, -12, 0, 9)}).brush);
    f = look({at(&a, 3, 0, 0), at(&b, 0, 0, 0, true)});
    CHECK(f.id == &b && f.edge == Edge::other);
    // Dead or gone: silent, no click.
    f = look({});
    CHECK(!f.id && f.edge == Edge::none && f.grit == 0 && f.air == 0);
    // Out of reach: nothing, and a far one has the smaller reach.
    f = look({at(&a, 70, 0, 60)});
    CHECK(!f.id && f.hum == 0 && f.gap == 60);
    CHECK(reach({nullptr, 0, 0, 0, 1}) < reach({nullptr, 0, 0, 0, 4}));
    // Two equally near do not take turns.
    feeler.forget();
    look({at(&a, 5, 0, 3), at(&b, -5, 0, 3.2f)});
    CHECK(look({at(&a, 5, 0, 3.4f), at(&b, -5, 0, 3)}).id == &a);

    // The hum: no jumps, right pitch, silent afterwards.
    HeightHum hum;
    std::vector<float> sound;
    const auto blocks = [&](int n) { for (int i = 0; i < n; ++i) { float s[441]; hum.rich(s, 441); sound.insert(sound.end(), s, s + 441); } };
    CHECK(hum.silent());
    hum.set(330, 0.5f, 0.5f), blocks(60);
    double power = 0;
    float peak = 0;
    for (size_t i = sound.size() / 2; i < sound.size(); ++i) power += sound[i] * sound[i], peak = std::max(peak, std::fabs(sound[i]));
    std::printf("hum at 0.5: level %.3f, peak %.3f\n", std::sqrt(power / (sound.size() / 2)), peak);
    CHECK(peak < 0.8f && power > 0);
    hum.set(330, 0, 0.5f), blocks(60);
    CHECK(hum.silent() && sound.back() == 0);
    float plain[882] = {}, jump = 0, last = 0;
    for (int i = 0; i < 40; ++i) {
        std::fill(std::begin(plain), std::end(plain), 0.0f);
        hum.set(i % 10 < 5 ? 150.0f : 330.0f, i < 30 ? 0.5f : 0.0f, i % 2 ? 0.2f : 0.8f), hum.plain(plain, 441);
        for (int s = 0; s < 441; ++s) jump = std::max(jump, std::fabs(plain[2 * s] - last)), last = plain[2 * s];
    }
    CHECK(jump < 0.05f);
    std::puts(failed ? "aim_feel_test: FAILED" : "aim_feel_test: all passed");
    return failed != 0;
}
