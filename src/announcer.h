// SPDX-License-Identifier: GPL-3.0-only
// Decides what to say when the screen changes. No game and no Windows in here, so it can be tested alone.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace re2a {

struct ScreenText {
    std::string path, text;
    bool lead = false;  // titles and questions come before the chosen row, descriptions after it
    bool operator==(const ScreenText&) const = default;
};
// The chosen row of one list.
struct Selection {
    std::string list;
    std::vector<std::string> texts;  // label first, then value
    int index = -1, count = 0;       // index from 0; -1 unknown
    bool operator==(const Selection&) const = default;
};
struct Screen {
    std::vector<ScreenText> texts;  // outside lists
    std::vector<Selection> selections;
    bool operator==(const Screen&) const = default;
};
struct Line {
    std::string text;
    bool interrupt = false;
};

// Takes the game's markup out: "<COLOR FF0000>Yes</COLOR>" is "Yes".
std::string plain(const std::string& text);

class Announcer {
public:
    void see(const std::string& gui, Screen screen, uint64_t now);
    // At most one line per change of the screen. Empty text: nothing to say.
    Line tick(uint64_t now);

private:
    struct Gui {
        Screen current, spoken;
        uint64_t seen = 0, changed = 0, dirty_since = 0;
    };
    std::map<std::string, Gui> guis_;
};

}  // namespace re2a
