// SPDX-License-Identifier: GPL-3.0-only
#include "height_hum.h"

#include <cmath>

#include "audio.h"

namespace re2a {
namespace { constexpr float kGlide = 0.06f, kTurn = 6.2831853f; }

void HeightHum::glide(int frames) {
    from_hz_ = now_hz_, from_strength_ = now_strength_, from_side_ = now_side_;
    if (now_strength_ < 0.0005f) from_hz_ = now_hz_ = hz_, from_side_ = now_side_ = side_;  // nothing to glide from
    const float mix = 1 - std::exp(-static_cast<float>(frames) / (kGlide * kSampleRate));
    now_hz_ += mix * (hz_ - now_hz_), now_strength_ += mix * (strength_ - now_strength_), now_side_ += mix * (side_ - now_side_);
    if (strength_ <= 0 && now_strength_ < 0.0005f) now_strength_ = 0;
}

void HeightHum::rich(float* out, int frames) {
    glide(frames);
    constexpr int kOvertones = 12;
    static const auto weights = [] {
        struct { float of[kOvertones]; } w;
        float sum = 0;
        for (int i = 0; i < kOvertones; ++i) sum += w.of[i] = std::pow(i + 1.0f, -1.3f);
        for (float& v : w.of) v /= sum;
        return w;
    }();
    for (int i = 0; i < frames; ++i) {
        const float part = (i + 1.0f) / frames;
        phase_ = std::fmod(phase_ + (from_hz_ + (now_hz_ - from_hz_) * part) / kSampleRate, 1.0);
        float tone = breath_(random_);
        for (int n = 0; n < kOvertones; ++n) tone += weights.of[n] * std::sin(kTurn * (n + 1) * static_cast<float>(phase_));
        out[i] = tone * (from_strength_ + (now_strength_ - from_strength_) * part);
    }
}

void HeightHum::plain(float* out, int frames) {
    glide(frames);
    for (int i = 0; i < frames; ++i) {
        const float part = (i + 1.0f) / frames, where = (from_side_ + (now_side_ - from_side_) * part) * kTurn / 4;
        phase_ = std::fmod(phase_ + (from_hz_ + (now_hz_ - from_hz_) * part) / kSampleRate, 1.0);
        const float at = kTurn * static_cast<float>(phase_);
        const float tone = (std::sin(at) + 0.2f * std::sin(2 * at)) / 1.2f * (from_strength_ + (now_strength_ - from_strength_) * part);
        out[2 * i] += tone * std::cos(where), out[2 * i + 1] += tone * std::sin(where);
    }
}
}  // namespace re2a
