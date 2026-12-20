// SPDX-License-Identifier: GPL-3.0-only
#include "aim_feel.h"

#include <algorithm>
#include <cmath>

namespace re2a::aim_feel {
namespace {
constexpr float kFast = 120, kStill = 0.5f;     // degrees a second for the full strength; share of it while holding still
constexpr uint32_t kSlip = 70, kClickEvery = 150;  // ms: a shorter slip off the body does not count; one enemy clicks no oftener
constexpr float kFullSide = 15, kFullHeight = 8;   // degrees until it is in one hand only; until the hum is a fifth higher or lower
float share(float v, float full) { return std::clamp(v / full, -1.0f, 1.0f); }
float side_of(float right) { return 0.5f + 0.5f * share(right, kFullSide); }
}  // namespace

// A small one far away must not be felt from as far off as a big one close by.
float reach(const Target& t) { return std::clamp(12 + 5 * t.half, 15.0f, 35.0f); }

const Target* Feeler::choose(const std::vector<Target>& targets) {
    const Target* best = nullptr;
    const Target* before = nullptr;
    for (const Target& t : targets) {
        if (t.id == focus_) before = &t;
        if (!best || t.hit > best->hit || (t.hit == best->hit && t.gap < best->gap)) best = &t;
    }
    // Two that are equally near would take turns.
    if (before && best != before && !best->hit && before->gap < best->gap + 1) return before;
    return best;
}

Feel Feeler::step(const std::vector<Target>& targets, const Target* chosen, const std::optional<heartbeat::Aim>& point, uint32_t now) {
    Feel f;
    std::erase_if(known_, [&](const auto& k) { return std::none_of(targets.begin(), targets.end(), [&](const Target& t) { return t.id == k.first; }); });
    if (!chosen) { focus_ = nullptr, on_body_ = on_point_ = moved_ = false, speed_ = 0; return f; }
    const Target& t = *chosen;
    const bool switched = focus_ && focus_ != t.id && known_.count(focus_);  // the other one is still there
    const bool same = focus_ == t.id, was_body = on_body_ && (same || switched), was_point = on_point_ && same;
    if (!same) moved_ = false, speed_ = 0;

    // How the sights and the enemy move against each other, whoever of the two moves.
    if (moved_ && now != before_) {
        const float seen = std::hypot(std::remainder(t.right - right_, 360.0f), t.up - up_) * 1000 / static_cast<float>(now - before_);
        speed_ += 0.6f * (seen - speed_);
    }
    focus_ = t.id, moved_ = true, right_ = t.right, up_ = t.up, before_ = now;

    // A little harder to leave than to enter, so that the edge does not flicker.
    const float off = point ? std::hypot(point->right, point->up) : 180;
    on_point_ = point && off <= point->reach * (was_point ? 1.3f : 1.0f);
    if (t.hit || on_point_) hit_at_ = now, on_body_ = true;
    else on_body_ = same && was_body && now - hit_at_ < kSlip;

    f.id = t.id, f.gap = on_body_ ? 0 : t.gap, f.on_body = on_body_, f.on_point = on_point_;
    Known& k = known_[t.id];
    if (!k.clicked || now - k.clicked_at >= kClickEvery) {
        if (switched && was_body && on_body_) f.edge = Edge::other;
        else if (on_point_ && !was_point) f.edge = Edge::point;
        else if (on_body_ && !(was_body && same)) f.edge = Edge::body;
        else if (same && was_body && !on_body_) f.edge = Edge::off_body;
        if (f.edge != Edge::none) k.clicked = true, k.clicked_at = now;
    }
    for (const Target& other : targets) {
        Known& o = known_[other.id];
        const bool close = other.gap < reach(other) * (o.near_by ? 0.75f : 0.6f);
        if (close && !o.near_by && other.id != t.id) f.brush = side_of(other.right);
        o.near_by = close;
    }

    const float moving = std::pow(std::min(1.0f, speed_ / kFast), 0.6f);
    if (on_body_) {
        const float feel = kStill + (1 - kStill) * moving;
        f.grit = 0.8f * feel, f.ticks = on_point_ ? 0.7f * feel : 0;
        return f;
    }
    const float near_by = 1 - std::min(1.0f, t.gap / reach(t));
    if (near_by <= 0) { f.id = nullptr; return f; }
    f.air = std::pow(near_by, 1.3f) * moving, f.air_hz = 80 + 170 * near_by, f.breadth = 12 + 110 * (1 - near_by);
    // Both lead to the chosen part where that is known, not to the middle: that is where the player wants to go.
    f.right = point ? point->right : t.right, f.up = point ? point->up : t.up;
    f.side = side_of(f.right);
    f.hum = near_by * near_by, f.hum_hz = 220 * std::pow(2.0f, 7 / 12.0f * share(f.up, kFullHeight));
    return f;
}
}  // namespace re2a::aim_feel
