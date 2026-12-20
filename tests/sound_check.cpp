// SPDX-License-Identifier: GPL-3.0-only
// sound_check FOLDER_WITH_PHONON WAV...   Which ear is louder for a sound on each side, how loud with distance and behind a wall. Plays nothing.
#include <windows.h>

#include <cmath>
#include <cstdio>

#include "log.h"
#include "sound/spatial_sound.h"
#include "sound/wav.h"
using namespace re2a;

static std::vector<uint8_t> load(const wchar_t* path) {
    std::vector<uint8_t> data;
    if (FILE* f = _wfopen(path, L"rb")) { uint8_t b[4096]; for (size_t n; (n = fread(b, 1, sizeof b, f)) > 0;) data.insert(data.end(), b, b + n); fclose(f); }
    return data;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 3 || !spatial::start(argv[1])) { std::puts("3D sound does not start"); return 1; }
    struct Ears { double left = 0, right = 0; int first = 0; };  // first: samples the right ear hears it earlier

    const auto hear = [](const std::vector<float>& sound, nav::Spot at, float yaw) {
        spatial::set_listener({10, 1.6f, 20}, yaw);
        spatial::play({sound, {at.x + 10, at.y + 1.6f, at.z + 20}, 1, 2, true});
        Ears e;
        std::vector<float> l, r;
        for (float block[2 * spatial::kFrames] = {}; spatial::render(block); std::fill(std::begin(block), std::end(block), 0.0f))
            for (int i = 0; i < spatial::kFrames; ++i) e.left += block[2 * i] * block[2 * i], e.right += block[2 * i + 1] * block[2 * i + 1], l.push_back(block[2 * i]), r.push_back(block[2 * i + 1]);
        double best = 0;
        for (int lag = -40; lag <= 40; ++lag) {
            double fit = 0;
            for (int i = 40; i + 40 < static_cast<int>(l.size()); ++i) fit += l[i + lag] * r[i];
            if (fit > best) best = fit, e.first = lag;
        }
        return e;
    };
    bool good = true;
    for (int i = 2; i < argc; ++i) {
        const auto sound = read_wav(load(argv[i]));
        const Ears right = hear(sound, {-3, 0, 0}, 0), left = hear(sound, {3, 0, 0}, 0), turned = hear(sound, {0, 0, 3}, 1.5708f), far_away = hear(sound, {0, 0, 12}, 0), near_by = hear(sound, {0, 0, 2}, 0);
        spatial::set_walls({7, -5, 22, 13, -5, 22, 10, 9, 22});
        const Ears walled = hear(sound, {0, 0, 4}, 0);
        spatial::set_walls({});
        const Ears open = hear(sound, {0, 0, 4}, 0);
        const bool ok = !sound.empty() && right.first > 10 && left.first < -10 && turned.first > 10 && near_by.left > 4 * far_away.left && open.left > 2 * walled.left;
        good = good && ok;
        std::printf("%ls: %zu ms, right ear earlier by %.2f ms for a sound on the right, %.2f on the left, %.2f on the right after turning; right ear louder by %.1f dB; wall muffles to %.0f%%\n", argv[i], sound.size() * 1000 / 44100, right.first / 44.1, left.first / 44.1, turned.first / 44.1, 10 * std::log10(right.right / right.left), 100 * std::sqrt(walled.left / open.left));
    }
    std::puts(good ? "sound_check: all passed" : "sound_check: FAILED");
    return !good;
}
