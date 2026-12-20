// SPDX-License-Identifier: GPL-3.0-only
// The tone of the height hum, made while it plays. Every change glides, so it never clicks.
#pragma once
#include <cstdint>
#include <random>
namespace re2a {
class HeightHum {
public:
    void set(float hz, float strength, float side) { hz_ = hz, strength_ = strength, side_ = side; }
    bool silent() const { return strength_ <= 0 && now_strength_ < 0.0005f; }
    // Rich in overtones and breath: a plain tone gives 3D sound nothing to show above and below with. One channel.
    void rich(float* out, int frames);
    // A plain tone that leans a little to its side. Adds to left and right in turns.
    void plain(float* out, int frames);
private:
    void glide(int frames);
    float hz_ = 220, strength_ = 0, side_ = 0.5f, now_hz_ = 220, now_strength_ = 0, now_side_ = 0.5f, from_hz_ = 220, from_strength_ = 0, from_side_ = 0.5f;
    double phase_ = 0;
    std::minstd_rand random_{20261220};
    std::normal_distribution<float> breath_{0, 0.12f};
};
}
