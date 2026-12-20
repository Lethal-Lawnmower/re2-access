// SPDX-License-Identifier: GPL-3.0-only
#include "button_names.h"

#include <map>

#include "announcer.h"

namespace re2a {
namespace {
struct Names { const char* xbox; const char* playstation; };

const std::map<std::string, Names>& pad_names() {
    static const std::map<std::string, Names> names{
        {"R_D", {"A", "Cross"}}, {"R_R", {"B", "Circle"}}, {"R_L", {"X", "Square"}}, {"R_U", {"Y", "Triangle"}},
        {"R_DF", {"A", "Cross"}}, {"R_RF", {"B", "Circle"}}, {"R_LF", {"X", "Square"}}, {"R_UF", {"Y", "Triangle"}},
        {"LT_T", {"LB", "L1"}}, {"RT_T", {"RB", "R1"}}, {"LT_B", {"LT", "L2"}}, {"RT_B", {"RT", "R2"}}, {"RT_TF", {"RB", "R1"}}, {"LT_BF", {"LT", "L2"}},
        {"C_R", {"Menu", "Options"}}, {"C_L", {"View", "Create"}}, {"C_C", {"", "Touchpad"}},
        {"POV", {"D-pad", "D-pad"}}, {"POV_ALL", {"D-pad", "D-pad"}}, {"POV_U", {"D-pad up", "D-pad up"}}, {"POV_D", {"D-pad down", "D-pad down"}},
        {"POV_L", {"D-pad left", "D-pad left"}}, {"POV_R", {"D-pad right", "D-pad right"}}, {"POV_LR", {"D-pad left or right", "D-pad left or right"}},
        {"POV_UD", {"D-pad up or down", "D-pad up or down"}},
        {"LS", {"left stick", "left stick"}}, {"RS", {"right stick", "right stick"}}, {"LS_F", {"left stick", "left stick"}},
        {"LS_P", {"left stick click", "L3"}}, {"RS_P", {"right stick click", "R3"}},
        {"LS_LR", {"left stick left or right", "left stick left or right"}}, {"LS_UD", {"left stick up or down", "left stick up or down"}},
        {"LS_U", {"left stick up", "left stick up"}}, {"LS_D", {"left stick down", "left stick down"}},
        {"LS_L", {"left stick left", "left stick left"}}, {"LS_R", {"left stick right", "left stick right"}},
        {"RS_LR", {"right stick left or right", "right stick left or right"}}, {"RS_UD", {"right stick up or down", "right stick up or down"}},
        {"RS_U", {"right stick up", "right stick up"}}, {"RS_D", {"right stick down", "right stick down"}},
        {"PLUS", {"plus", "plus"}},
        {"DF_STN", {"knife", "knife"}}, {"DF_GRN", {"hand grenade", "hand grenade"}}, {"DF_FGRN", {"flash grenade", "flash grenade"}},
    };
    return names;
}

std::string mouse_name(const std::string& icon) {
    static const std::map<std::string, std::string> names{
        {"MOUSE", "mouse"}, {"MOUSE_SCR_U", "mouse wheel up"}, {"MOUSE_SCR_D", "mouse wheel down"}, {"MOUSE_C", "mouse wheel"}, {"MOUSE_C_CLICK", "middle mouse button"},
        {"MOUSE_L", "left mouse button"}, {"MOUSE_R", "right mouse button"}, {"MOUSE_L_DRUG", "left mouse button and drag"}, {"MOUSE_R_DRUG", "right mouse button and drag"}};
    if (const auto at = names.find(icon); at != names.end()) return at->second;
    // The pictures of the extra buttons show a number that does not follow from the tag, so only the tag's own number is given.
    if (icon.rfind("MOUSE_EX0", 0) == 0) return "extra mouse button " + icon.substr(9);
    return {};
}

std::string key_name(const std::string& icon) {  // "KEY_..." without the KEY_
    static const std::map<std::string, std::string> names{
        {"CARET", "Caret"}, {"AT", "At"}, {"ESC", "Escape"}, {"BS", "Backspace"}, {"END", "End"}, {"HOME", "Home"}, {"COLON", "Colon"}, {"SEMICOLON", "Semicolon"},
        {"COMMA", "Comma"}, {"TAB", "Tab"}, {"ARROW_U", "Up arrow"}, {"ARROW_L", "Left arrow"}, {"ARROW_D", "Down arrow"}, {"ARROW_R", "Right arrow"},
        {"ASTERISK", "Numpad asterisk"}, {"PLUS", "Numpad plus"}, {"SHIFT_L", "Left Shift"}, {"SHIFT_R", "Right Shift"}, {"CTRL_L", "Left Control"}, {"CTRL_R", "Right Control"},
        {"ALT_L", "Left Alt"}, {"ALT_R", "Right Alt"}, {"ENTER_L", "Enter"}, {"ENTER_R", "Numpad Enter"}, {"SLASH_L", "Slash"}, {"SLASH_R", "Numpad slash"},
        {"HYPHEN_L", "Hyphen"}, {"HYPHEN_R", "Numpad minus"}, {"PERIOD_L", "Period"}, {"PERIOD_R", "Numpad period"}, {"INS", "Insert"}, {"DEL", "Delete"}, {"SPACE", "Space"},
        {"PAGE_U", "Page up"}, {"PAGE_D", "Page down"}, {"BRACKET_L", "Left bracket"}, {"BRACKET_R", "Right bracket"}, {"YEN", "Backslash"}, {"UNDERSCORE", "Underscore"}};
    if (const auto at = names.find(icon); at != names.end()) return at->second;
    if (icon.size() == 1 && icon[0] >= 'A' && icon[0] <= 'Z') return icon;
    if (icon.size() >= 2 && icon.size() <= 3 && icon[0] == 'F' && icon.find_first_not_of("0123456789", 1) == std::string::npos) return icon;
    if (icon.size() == 3 && icon[0] >= '0' && icon[0] <= '9') {
        if (icon.ends_with("_L")) return icon.substr(0, 1);
        if (icon.ends_with("_R")) return "Numpad " + icon.substr(0, 1);
    }
    return {};
}

// "★★☆☆☆" is a picture for the eye.
std::string count_stars(const std::string& text) {
    const std::string full = "\xE2\x98\x85", open = "\xE2\x98\x86";
    std::string out;
    for (size_t i = 0; i < text.size();) {
        int filled = 0, all = 0;
        for (; text.compare(i, 3, full) == 0 || text.compare(i, 3, open) == 0; i += 3, ++all) filled += text.compare(i, 3, full) == 0;
        if (all > 1) out += std::to_string(filled) + " of " + std::to_string(all) + " stars";
        else if (all) out += text.substr(i - 3, 3);
        else out += text[i++];
    }
    return out;
}

std::string fill(const std::string& text, bool playstation, const TagResolver& resolve, int depth) {
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        const size_t end = text[i] == '<' ? text.find('>', i) : std::string::npos;
        if (end == std::string::npos) { out += text[i]; continue; }
        const std::string inside = text.substr(i + 1, end - i - 1);
        const size_t gap = inside.find(' ');
        const std::string tag = inside.substr(0, gap), argument = gap == std::string::npos ? "" : inside.substr(gap + 1);
        i = end;
        if (tag.empty() || tag[0] == '/' || tag.rfind("COL", 0) == 0) continue;
        if (tag == "ICON")
            if (const std::string name = button_name(argument, playstation); !name.empty()) { out += name; continue; }
        if (depth < 3 && resolve) {
            const std::string better = resolve(tag, argument);
            if (better.empty() || better == text.substr(i - inside.size() - 1, inside.size() + 2)) continue;
            const std::string name = tag == "ICON" ? button_name(better, playstation) : "";  // the bare name of a picture
            out += name.empty() ? fill(better, playstation, resolve, depth + 1) : name;
        }
    }
    return out;
}
}  // namespace

std::string button_name(const std::string& icon, bool playstation) {
    if (const auto at = pad_names().find(icon); at != pad_names().end()) return playstation ? at->second.playstation : at->second.xbox;
    if (icon.rfind("MOUSE", 0) == 0) return mouse_name(icon);
    if (icon.rfind("KEY_", 0) == 0) return key_name(icon.substr(4));
    return {};
}

std::string speakable(const std::string& text, bool playstation, const TagResolver& resolve) {
    const std::string full = plain(count_stars(fill(text, playstation, resolve, 0)));
    const std::string bullet = "\xE3\x83\xBB";  // the game's list points
    std::string out;
    for (size_t i = 0; i < full.size();) {
        if (full.compare(i, 3, bullet) != 0) { out += full[i++]; continue; }
        i += 3;
        while (!out.empty() && out.back() == ' ') out.pop_back();
        if (!out.empty()) out += std::string(".!?:,").find(out.back()) == std::string::npos ? ", " : " ";
    }
    return out;
}

}  // namespace re2a
