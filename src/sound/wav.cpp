// SPDX-License-Identifier: GPL-3.0-only
#include "wav.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "audio.h"

namespace re2a {
namespace {

// Read `step` times as fast.
std::vector<float> stretched(const std::vector<float>& in, double step) {
    std::vector<float> out(static_cast<size_t>(in.size() / step));
    for (size_t i = 0; i < out.size(); ++i) {
        const double at = i * step;
        const size_t k = std::min(static_cast<size_t>(at), in.size() - 1);
        const float next = k + 1 < in.size() ? in[k + 1] : 0;
        out[i] = in[k] + (next - in[k]) * static_cast<float>(at - k);
    }
    return out;
}

}  // namespace

std::vector<float> read_wav(const std::vector<uint8_t>& d) {
    const auto u16 = [&](size_t at) { return static_cast<uint32_t>(d[at] | d[at + 1] << 8); };
    const auto u32 = [&](size_t at) { return u16(at) | u16(at + 2) << 16; };
    if (d.size() < 12 || std::memcmp(&d[0], "RIFF", 4) || std::memcmp(&d[8], "WAVE", 4)) return {};
    uint32_t kind = 0, channels = 0, rate = 0, bits = 0;
    for (size_t at = 12; at + 8 <= d.size();) {
        const size_t body = at + 8, size = std::min<size_t>(u32(at + 4), d.size() - body);
        if (!std::memcmp(&d[at], "fmt ", 4) && size >= 16) {
            kind = u16(body), channels = u16(body + 2), rate = u32(body + 4), bits = u16(body + 14);
            if (kind == 0xFFFE && size >= 26) kind = u16(body + 24);
        } else if (!std::memcmp(&d[at], "data", 4)) {
            const bool whole = kind == 1 && (bits == 16 || bits == 24 || bits == 32), real = kind == 3 && bits == 32;
            if ((!whole && !real) || channels < 1 || channels > 8 || rate < 8000 || rate > 192000) return {};
            const size_t step = bits / 8, frames = std::min<size_t>(size / (step * channels), size_t{3} * rate);
            std::vector<float> out(frames);
            for (size_t i = 0; i < frames; ++i)
                for (uint32_t c = 0; c < channels; ++c) {
                    const size_t p = body + (i * channels + c) * step;
                    float v;
                    if (real) {
                        std::memcpy(&v, &d[p], 4);
                        if (!std::isfinite(v)) v = 0;
                    } else {
                        uint32_t raw = 0;
                        for (size_t b = 0; b < step; ++b) raw |= static_cast<uint32_t>(d[p + b]) << (8 * (4 - step + b));
                        v = static_cast<float>(static_cast<int32_t>(raw) / 2147483648.0);
                    }
                    out[i] += std::clamp(v, -1.0f, 1.0f) / channels;
                }
            return out.empty() || rate == kSampleRate ? out : stretched(out, static_cast<double>(rate) / kSampleRate);
        }
        at = body + size + (size & 1);
    }
    return {};
}

}  // namespace re2a
