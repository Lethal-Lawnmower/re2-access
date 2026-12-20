// SPDX-License-Identifier: GPL-3.0-only
#include "subtitles.h"

#include <algorithm>
#include <cstdlib>

namespace re2a {
namespace {
constexpr uint64_t gone_ms = 400;
}

std::vector<SubtitlePage> subtitle_pages(const std::string& raw) {
    std::vector<float> starts;
    std::vector<SubtitlePage> pages(1);
    for (size_t i = 0; i < raw.size();) {
        if (raw.compare(i, 6, "<TIME ") == 0) {
            const size_t end = raw.find('>', i);
            if (end == std::string::npos) break;
            starts.push_back(std::strtof(raw.c_str() + i + 6, nullptr));
            i = end + 1;
        } else if (raw.compare(i, 6, "<PAGE>") == 0) {
            pages.emplace_back();
            i += 6;
        } else pages.back().text += raw[i++];
    }
    // Without a time of its own a page cannot be placed; it follows the one before.
    for (size_t i = 0; i < pages.size(); ++i) pages[i].start = i < starts.size() ? starts[i] : i ? pages[i - 1].start : 0;
    return pages;
}

std::vector<std::string> Subtitles::see(const std::string& name, const std::string& raw, int game_page, uint64_t now) {
    Place& place = places_[name];
    const bool was_gone = now - place.seen > gone_ms;
    const bool resumed = was_gone && place.raw == raw && paused_at_ && paused_at_ + gone_ms >= place.seen && now - paused_at_ < 1500;
    if (place.raw != raw || (was_gone && !resumed)) {
        place = {};
        place.raw = raw;
        place.pages = subtitle_pages(raw);
    } else if (!was_gone) place.shown_ms += now - place.seen;
    place.seen = now;
    if (game_page < 0 || game_page >= (int)place.pages.size()) game_page = 0;
    std::vector<std::string> out;
    const bool timed = raw.find("<TIME ") != std::string::npos;
    while (place.next < place.pages.size()) {
        const SubtitlePage& page = place.pages[place.next];
        const bool due = timed ? place.shown_ms >= (uint64_t)(page.start * 1000) : (int)place.next <= game_page || place.next == 0;
        // The game's own page number, when it is ahead, is proof that the page is up.
        // Page 0 is also what it says before the first line.
        if (!due && (game_page == 0 || (int)place.next > game_page)) break;
        out.push_back(page.text);
        ++place.next;
    }
    return out;
}

}  // namespace re2a
