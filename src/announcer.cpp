// SPDX-License-Identifier: GPL-3.0-only
#include "announcer.h"

#include <algorithm>

namespace re2a {
namespace {
constexpr uint64_t settle_ms = 80;    // a change must stand still this long
constexpr uint64_t patience_ms = 300; // but one restless screen does not hold up the others longer than this
constexpr uint64_t gone_ms = 400;     // not drawn for this long: closed

bool has_word(const std::string& s) {
    return std::any_of(s.begin(), s.end(), [](unsigned char c) { return c >= 0x80 || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); });
}
void add(std::vector<std::string>& parts, const std::string& text) {
    if (!text.empty() && std::find(parts.begin(), parts.end(), text) == parts.end()) parts.push_back(text);
}
}  // namespace

std::string plain(const std::string& text) {
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '<') {
            const size_t end = text.find('>', i);
            if (end != std::string::npos) { i = end; continue; }
        }
        const char c = text[i] == '\n' || text[i] == '\r' || text[i] == '\t' ? ' ' : text[i];
        if (c == ' ' && (out.empty() || out.back() == ' ')) continue;
        out += c;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

void Announcer::see(const std::string& name, Screen screen, uint64_t now) {
    Gui& gui = guis_[name];
    if (now - gui.seen > gone_ms) gui = {};
    gui.seen = now;
    if (screen != gui.current) {
        if (gui.current == gui.spoken) gui.dirty_since = now;
        gui.current = std::move(screen);
        gui.changed = now;
    }
}

Line Announcer::tick(uint64_t now) {
    std::erase_if(guis_, [&](const auto& g) { return now - g.second.seen > gone_ms; });
    bool ready = false;
    for (const auto& [name, gui] : guis_) {
        if (gui.current == gui.spoken) continue;
        if (now - gui.changed >= settle_ms) ready = true;
        else if (now - gui.dirty_since < patience_ms) return {};
    }
    if (!ready) return {};

    std::vector<std::string> opening, focus, details;
    std::string position;
    bool focus_moved = false;
    for (auto& [name, gui] : guis_) {
        if (gui.current == gui.spoken || now - gui.changed < settle_ms) continue;
        for (const ScreenText& text : gui.current.texts) {
            const bool known = std::any_of(gui.spoken.texts.begin(), gui.spoken.texts.end(), [&](const ScreenText& t) { return t.text == text.text; });
            if (!known && has_word(text.text)) add(text.lead ? opening : details, text.text);
        }
        // A list closed over another one that stayed as it was: the focus is back on that row, so it is said again.
        const auto has = [](const Screen& screen, const std::string& list) {
            return std::any_of(screen.selections.begin(), screen.selections.end(), [&](const Selection& s) { return s.list == list; });
        };
        const bool closed = std::any_of(gui.spoken.selections.begin(), gui.spoken.selections.end(), [&](const Selection& s) { return !has(gui.current, s.list); });
        const bool opened = std::any_of(gui.current.selections.begin(), gui.current.selections.end(), [&](const Selection& s) { return !has(gui.spoken, s.list); });
        if (closed && !opened && !gui.current.selections.empty())
            std::erase_if(gui.spoken.selections, [&](const Selection& s) { return s.list == gui.current.selections.back().list; });
        for (const Selection& now_on : gui.current.selections) {
            const auto before = std::find_if(gui.spoken.selections.begin(), gui.spoken.selections.end(), [&](const Selection& s) { return s.list == now_on.list; });
            if (before != gui.spoken.selections.end() && *before == now_on) continue;
            focus_moved = true;
            const bool same_row = before != gui.spoken.selections.end() && before->index == now_on.index && !before->texts.empty() && !now_on.texts.empty() &&
                                  before->texts[0] == now_on.texts[0];
            for (size_t i = 0; i < now_on.texts.size(); ++i)
                if (!same_row || i >= before->texts.size() || before->texts[i] != now_on.texts[i]) add(focus, now_on.texts[i]);
            if (!same_row && now_on.index >= 0 && now_on.count > 0 && now_on.index < now_on.count && !now_on.texts.empty())
                position = std::to_string(now_on.index + 1) + " of " + std::to_string(now_on.count);
        }
        gui.spoken = gui.current;
    }
    Line line;
    line.interrupt = focus_moved || !opening.empty();  // a new screen also ends what was said before
    std::vector<std::string> parts;
    for (const auto* group : {&opening, &focus, &details})
        for (const std::string& part : *group) add(parts, part);
    if (!position.empty()) parts.push_back(position);
    for (const std::string& part : parts) {
        if (!line.text.empty()) line.text += std::string(".!?:,").find(line.text.back()) != std::string::npos ? " " : ", ";
        line.text += part;
    }
    return line;
}

}  // namespace re2a
