// SPDX-License-Identifier: GPL-3.0-only
// Free aim by feel, tuned by the user with Haptic Vision's idea 51 on 2026-12-20: air while the sights pass near an enemy,
// grit on its body, ticks on the chosen part, a click on every edge, and a hum for the height. Only information: nothing
// here turns, picks or shoots. No game in here.
#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

#include "heartbeat.h"
namespace re2a::aim_feel {
// An enemy in view, in degrees from the sights; right and up positive when the player has to go there.
struct Target {
    const void* id = nullptr;
    float right = 0, up = 0;   // its middle
    float gap = 0;             // to its outline, 0 inside
    float half = 3;            // how far it reaches around its middle line, so a measure of how big it looks
    bool hit = false;          // a shot now would hit it
};
enum class Edge { none, body, off_body, point, other };  // other: straight from one enemy onto another
struct Feel {
    const void* id = nullptr;  // the enemy nearest to the sights; none: nothing within reach
    float air = 0, air_hz = 120, breadth = 100, grit = 0, ticks = 0, side = 0.5f;
    float hum = 0, hum_hz = 220, right = 0, up = 0;  // loudness 0 to 1, pitch, and where it comes from
    float gap = 180;           // to the nearest outline, also out of reach
    bool on_body = false, on_point = false;
    Edge edge = Edge::none;
    std::optional<float> brush;  // another enemy has come near, on this side
};
float reach(const Target& target);  // degrees from the outline up to which it can be felt

class Feeler {
public:
    // First which enemy it is about, then, with the way to the chosen part of that one, what to feel.
    const Target* choose(const std::vector<Target>& targets);
    Feel step(const std::vector<Target>& targets, const Target* chosen, const std::optional<heartbeat::Aim>& point, uint32_t now);
    void forget() { *this = {}; }
private:
    struct Known { uint32_t clicked_at = 0; bool clicked = false, near_by = false; };
    std::map<const void*, Known> known_;
    const void* focus_ = nullptr;
    bool on_body_ = false, on_point_ = false, moved_ = false;
    uint32_t hit_at_ = 0, before_ = 0;
    float right_ = 0, up_ = 0, speed_ = 0;
};
}
