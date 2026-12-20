// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <vector>

namespace re2a { constexpr int kSampleRate = 44100; }

// Plays short stereo sounds next to the game's own. Speech never goes through here.
namespace re2a::audio {

// Interleaved stereo samples at kSampleRate. Returns at once; sounds mix.
void play(std::vector<float> samples);
// Ends all sounds now.
void stop();
// A second source, asked for each block of 441 stereo frames: adds its samples, or returns false if it has none.
void set_stream(bool (*stream)(float* out));
// The second source has something again.
void wake();

}
