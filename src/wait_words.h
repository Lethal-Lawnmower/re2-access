// SPDX-License-Identifier: GPL-3.0-only
// What to say while the game loads or stands still. No game and no Windows in here.
#pragma once
#include <cstdint>
#include <string>
namespace re2a {
class WaitWords {
public:
    // Times in ms. picture: the last one the game made; loading: when its loading screen was last seen; 0: never. percent: -1 without one.
    // Returns what is to be said now, or nothing.
    std::string tick(uint64_t now, uint64_t picture, uint64_t loading, int percent);
private:
    uint64_t checked_ = 0, loading_since_ = 0, next_loading_ = 0, next_still_ = 0;
    bool still_ = false;
};
}
