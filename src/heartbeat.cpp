// SPDX-License-Identifier: GPL-3.0-only
#include "heartbeat.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace re2a::heartbeat {
Beat beat(const Aim& aim) {
    constexpr float kCold = 35;            // degrees off; colder than this it gets no slower
    constexpr float kFullSide = 8;         // degrees until it is in one hand only
    constexpr float kLevel = 95, kOctave = 12;  // Hz when level; degrees up or down for one octave
    const float off = std::hypot(aim.right, aim.up);
    if (off <= aim.reach) return {1.0f, 0.5f, kLevel, 210, true};
    // A steady quick beat of its own, so that "this would hit" is never mistaken for "nearly there".
    constexpr uint32_t kBody = 330, kWarmest = 560, kColdest = 1150;
    const float near_by = 1 - std::clamp((off - aim.reach) / (kCold - aim.reach), 0.0f, 1.0f);
    const float warm = near_by * near_by;  // most of the change close to the point, where it is needed
    // Within reach to one side there is nothing to correct there, so that side stays quiet about it.
    const auto beyond = [&](float v) { return v > aim.reach * 0.7f ? v - aim.reach * 0.7f : v < -aim.reach * 0.7f ? v + aim.reach * 0.7f : 0; };
    const float side = std::clamp(0.5f + beyond(aim.right) / (2 * kFullSide), 0.0f, 1.0f);
    const float hz = std::clamp(kLevel * std::pow(2.0f, beyond(aim.up) / kOctave), 55.0f, 220.0f);
    if (aim.body) return {0.92f, side, hz, kBody, false};
    return {0.35f + 0.5f * warm, side, hz, static_cast<uint32_t>(kColdest - (kColdest - kWarmest) * warm), false};
}

float stick_limit(float edge, bool on_point, int strength) {
    // How fast the view turns for a push, as a share of the full 112 degrees a second; from the play logs. Far from even,
    // so the strength is reckoned in speed, which is what the player feels.
    struct Step { float push, speed; };
    constexpr Step kCurve[] = {{0.4f, 0.09f}, {0.5f, 0.13f}, {0.7f, 0.21f}, {0.8f, 0.34f}, {0.9f, 0.61f}, {1, 1}};
    constexpr float kPoint = 0.1f, kBody = 0.13f, kFrom = 10;  // speed on the chosen part and on the body at full strength
    const float full = edge <= 0 ? (on_point ? kPoint : kBody) : kBody + (1 - kBody) * std::clamp(edge / kFrom, 0.0f, 1.0f);
    const float speed = 1 - (1 - full) * std::clamp(strength, 0, 100) / 100.0f;
    for (size_t i = 1; i < std::size(kCurve); ++i) {
        const Step &a = kCurve[i - 1], &b = kCurve[i];
        if (speed < b.speed) return a.push + (b.push - a.push) * std::max(0.0f, speed - a.speed) / (b.speed - a.speed);
    }
    return 1;
}
}  // namespace re2a::heartbeat
