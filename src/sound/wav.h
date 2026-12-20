// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>
#include <vector>

namespace re2a {
// A .wav file as one channel at kSampleRate, at most three seconds. Empty if it cannot be used.
std::vector<float> read_wav(const std::vector<uint8_t>& file);
}
