// SPDX-License-Identifier: GPL-3.0-only
#include "wait_words.h"

namespace re2a {
namespace {
constexpr uint64_t kEvery = 45000;   // the user's wish
constexpr uint64_t kStill = 20000;   // without a picture this long: the longest seen in normal play was 0.2 s
constexpr uint64_t kGone = 1500;     // the loading screen is drawn all the time; after this long without it, loading is over
}

std::string WaitWords::tick(uint64_t now, uint64_t picture, uint64_t loading, int percent) {
    const bool slept = checked_ && now - checked_ > 5000;  // the computer was asleep, not the game
    checked_ = now;
    if (slept && !still_) { next_still_ = now + kStill; }
    if (!picture) return {};

    if (now - picture >= kStill) {
        if (now < next_still_) return {};
        const std::string seconds = std::to_string((now - picture) / 1000) + " seconds";
        const bool first = !still_;
        still_ = true;
        next_still_ = now + kEvery;
        return first ? "No picture from the game for " + seconds + ". It may have crashed." : "Still no picture, " + seconds + ".";
    }
    if (still_) {
        still_ = false, next_still_ = 0;
        return "The game is running again.";
    }

    // Measured by the last picture: while the game makes none, it cannot show its loading screen either.
    if (!loading || (picture > loading && picture - loading > kGone)) { loading_since_ = 0; return {}; }
    if (!loading_since_) { loading_since_ = now; next_loading_ = now + kEvery; return {}; }  // the start is said from the screen: "NOW LOADING"
    if (now < next_loading_) return {};
    next_loading_ = now + kEvery;
    return "Still loading" + (percent >= 0 ? ", " + std::to_string(percent) + " percent" : std::string());
}
}  // namespace re2a
