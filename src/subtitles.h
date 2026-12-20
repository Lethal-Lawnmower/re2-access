// SPDX-License-Identifier: GPL-3.0-only
// The game hands over a whole conversation as one text with times: "<TIME 1.5, 3.0><TIME 3.2, 5.0>Hello.<PAGE>Who is there?".
// This says each page when it appears. No game and no Windows in here, so it can be tested alone.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace re2a {

struct SubtitlePage {
    float start = 0;  // seconds after the text was set
    std::string text;
};
// Pages with their tags (except TIME and PAGE) left in.
std::vector<SubtitlePage> subtitle_pages(const std::string& raw);

class Subtitles {
public:
    // One subtitle line of the screen, at every look while it is drawn. game_page: the page the game says it shows.
    // Returns the pages that came up since the last look.
    std::vector<std::string> see(const std::string& place, const std::string& raw, int game_page, uint64_t now);
    // A menu lies over the game: what is gone meanwhile comes back unchanged and is not said again.
    void paused(uint64_t now) { paused_at_ = now; }

private:
    struct Place {
        std::string raw;
        std::vector<SubtitlePage> pages;
        size_t next = 0;
        uint64_t seen = 0, shown_ms = 0;  // time only runs while the line is drawn, so a pause stops it
    };
    std::map<std::string, Place> places_;
    uint64_t paused_at_ = 0;
};

}  // namespace re2a
