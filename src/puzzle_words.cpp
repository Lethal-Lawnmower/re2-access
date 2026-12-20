// SPDX-License-Identifier: GPL-3.0-only
#include "puzzle_words.h"

#include <algorithm>
#include <cmath>

namespace re2a::puzzle_words {
namespace {
std::string n(int number) { return std::to_string(number); }
std::string of(int index, int count) { return n(index + 1) + " of " + n(count); }
bool within(int value, int count) { return value >= 0 && value < count; }

std::string joined(const std::vector<std::string>& parts, const char* between = ", ") {
    std::string all;
    for (const std::string& part : parts) if (!part.empty()) all += (all.empty() ? "" : between) + part;
    return all;
}
std::string listed(const std::vector<std::string>& parts) {  // "up, down and left"
    std::string all;
    for (size_t i = 0; i < parts.size(); ++i) all += (i == 0 ? "" : i + 1 == parts.size() ? " and " : ", ") + parts[i];
    return all;
}
std::string figure(float value) {  // "5", "5.5"
    const int tenths = (int)std::lround(value * 10);
    return n(tenths / 10) + (tenths % 10 ? "." + n(std::abs(tenths % 10)) : "");
}
std::string sides(std::vector<int> open, int turned) {
    static constexpr const char* kSides[] = {"up", "right", "down", "left"};
    for (int& side : open) side = ((side + turned) % 4 + 4) % 4;
    std::sort(open.begin(), open.end());
    std::vector<std::string> words;
    for (const int side : open) words.push_back(kSides[side]);
    return listed(words);
}
std::string lit_words(const std::string& a, const std::string& b) {
    const std::string& colour = a.empty() ? b : a;
    return colour.empty() ? "dark" : colour == kLit ? "lit" : "lit " + colour;
}
}  // namespace

std::string Teller::tell(const View& now) {
    std::vector<std::string> parts;
    const bool arriving = !known_, moved = arriving || now.focus != last_.focus || now.item != last_.item;
    if (arriving) parts.push_back(now.heading);
    else if (now.outcome != last_.outcome) parts.push_back(now.outcome);
    if (moved) parts.insert(parts.end(), {now.item, now.value, now.place});
    else if (now.value != last_.value) parts.push_back(now.value);
    for (size_t i = 0; i < now.around.size(); ++i)
        if (arriving || i >= last_.around.size() || now.around[i] != last_.around[i]) parts.push_back(now.around[i]);
    last_ = now;
    known_ = true;
    return joined(parts);
}

std::string wheel_sign(int set, int turned, bool symbols) {
    // Compared with the pictures on the wheels. The same picture is on more than one wheel.
    static constexpr const char* kSymbols[5][6] = {
        {"eagle", "ram", "two fish", "bow and arrow", "branch", "snake"},
        {"snake", "altar with fire", "twins", "branch", "creature with a hooked head", "two fish"},
        {"two fish", "lion", "bird", "water jug", "woman's head", "lyre"},
        {"lyre", "crown", "scorpion", "scales", "shield", "dove with a branch"},
        {"dove with a branch", "snake", "dove with a branch", "two fish", "branch", "shield"}};
    if (!within(set, 5) || !within(turned, 6)) return {};
    // ABCDEF, FGHIJK, KLMNOP, PQRSTU, UVWXYZ: each set of letters begins with the last one of the set before.
    return symbols ? kSymbols[set][turned] : std::string(1, (char)('A' + set * 5 + turned));
}

View view(const Wheels& lock) {
    View out;
    const int count = (int)std::min(lock.sets.size(), lock.turned.size());
    out.heading = lock.symbols ? "Symbol lock" : "Letter lock";
    if (within(lock.chosen, count)) {
        out.focus = n(lock.chosen);
        out.value = wheel_sign(lock.sets[lock.chosen], lock.turned[lock.chosen], lock.symbols);
        out.place = "wheel " + of(lock.chosen, count);
    }
    out.outcome = lock.state == LockState::opened ? "Opened" : lock.state == LockState::refused ? "Does not open" : "";
    return out;
}

View view(const Dial& dial) {
    View out{"Safe dial", "dial", "", n(dial.number), "", {}, ""};
    out.outcome = dial.opened ? "Opened" : dial.refused ? "Does not open" : dial.resetting ? "Dial reset" : "";
    return out;
}

View view(const Keypad& pad) {
    static constexpr const char* kKeys[] = {"", "7", "8", "9", "4", "5", "6", "1", "2", "3", "0", "0", "Back", "Enter", "Enter", "Enter"};
    View out;
    out.heading = "Number keys";
    if (pad.key > 0 && pad.key < 16) {
        out.focus = out.item = kKeys[pad.key];  // the halves of a wide key are one key
        if (pad.key_missing) out.value = "key missing";
    }
    std::string entered;
    for (const int digit : pad.entered) entered += " " + n(digit);
    out.around = {entered.empty() ? "nothing entered" : "entered" + entered};
    out.outcome = pad.opened ? "Accepted" : pad.refused ? "Wrong" : "";
    return out;
}

std::string key_sign(int key) {
    static constexpr const char* kSigns[] = {"one short bar", "two tall bars side by side", "two L shapes, upper left and lower right", "tall bar with two teeth to the right",
                                             "small bar above a big square", "L shape upper right, flat bar lower left", "big square above a small square", "solid upright block",
                                             "two small squares, one above the other", "small square above a big square", "Back", "Enter"};
    return within(key, 12) ? kSigns[key] : "";
}

View view(const SignPad& pad) {
    static constexpr int kRow[] = {4, 1, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4}, kColumn[] = {2, 1, 2, 3, 1, 2, 3, 1, 2, 3, 1, 3};
    View out;
    out.heading = "Keys with drawn signs, 4 rows of 3";
    if (within(pad.key, 12)) {
        out.focus = n(pad.key);
        out.item = key_sign(pad.key);
        out.place = "row " + n(kRow[pad.key]) + ", column " + n(kColumn[pad.key]);
    }
    const size_t count = pad.entered.size();
    out.around = {count == 0 ? "nothing entered" : n((int)count) + " entered, last " + key_sign(pad.entered.back())};
    out.outcome = pad.accepted ? "Accepted" : pad.refused ? "Error" : "";
    return out;
}

std::string tile_words(Tile tile, int turned, const std::array<std::string, 4>& lit) {
    // The lines at turn 0 and the order of their colours are the game's own rule for where the current goes on.
    switch (tile) {
        case Tile::straight:
        case Tile::generator: return sides({0, 2}, turned) + ", " + lit_words(lit[0], lit[1]);
        case Tile::corner: return sides({2, 3}, turned) + ", " + lit_words(lit[0], lit[1]);
        case Tile::branch: return sides({0, 2, 3}, turned) + ", " + lit_words(lit[0].empty() ? lit[1] : lit[0], lit[2]);
        case Tile::two_corners: return sides({2, 3}, turned) + ", " + lit_words(lit[0], lit[1]) + "; " + sides({0, 1}, turned) + ", " + lit_words(lit[2], lit[3]);
        case Tile::cross: return sides({0, 2}, turned) + ", " + lit_words(lit[0], lit[1]) + "; " + sides({1, 3}, turned) + ", " + lit_words(lit[2], lit[3]);
        case Tile::none: break;
    }
    return {};
}

std::string colour_word(int red, int green, int blue) {
    const int most = std::max({red, green, blue});
    if (most < 25) return {};
    // Only which of the three take part; a dim lamp has the same colour as a bright one.
    const int parts = (red * 2 > most ? 4 : 0) | (green * 2 > most ? 2 : 0) | (blue * 2 > most ? 1 : 0);
    static constexpr const char* kColours[] = {"", "blue", "green", "light blue", "red", "purple", "yellow", "white"};
    return kColours[parts];
}

View view(const Circuit& panel) {
    static constexpr const char* kTiles[] = {"Empty", "Straight", "Corner", "Two corners", "Crossing", "Branch", "Special straight"};
    View out;
    out.heading = "Power panel, 4 rows of 4 tiles. Current comes in from the left at rows 1 and 4";
    if (!panel.goal_rows.empty()) {
        std::vector<std::string> rows;
        for (const int row : panel.goal_rows) rows.push_back(n(row + 1));
        out.heading += " and has to go out on the right at row " + listed(rows);
    }
    out.heading += ".";
    if (within(panel.cursor, 16)) {
        out.focus = n(panel.cursor);
        out.item = kTiles[(int)panel.tile];
        out.value = tile_words(panel.tile, panel.turned, panel.lit);
        out.place = "row " + n(panel.cursor / 4 + 1) + ", column " + n(panel.cursor % 4 + 1);
    }
    out.around = {panel.goal_lights == 0 ? "goal lights off" : n(panel.goal_lights) + (panel.goal_lights == 1 ? " goal light on" : " goal lights on")};
    return out;
}

View view(const Switchboard& board) {
    View out;
    out.heading = "Switchboard";
    if (within(board.cursor, 4)) {
        out.focus = n(board.cursor);
        out.item = "Switch";
        out.value = board.on[board.cursor] ? "on" : "off";
        out.place = of(board.cursor, 4);
    }
    // The hands stop at 10, the end of the scale.
    out.around = {"amperes " + figure(std::min(board.amperes, 10.0f)), "volts " + figure(std::min(board.volts, 10.0f))};
    if (board.works) out.outcome = "Power on";
    return out;
}

View view(const Dispenser& machine) {
    static constexpr const char* kButtons[] = {"Green button, sign for pouring", "Red button, turning arrows", "Blue button, turning arrows"};
    static constexpr const char* kTubes[] = {"left tube ", "middle tube ", "right tube "};
    View out;
    out.heading = "Solution dispenser";
    if (within(machine.button, 3)) {
        out.focus = n(machine.button);
        out.item = kButtons[machine.button];
        out.place = of(machine.button, 3);
    }
    for (int i = 0; i < 3; ++i) out.around.push_back(kTubes[i] + (machine.most[i] > 0 ? n(machine.level[i]) + " of " + n(machine.most[i]) : n(machine.level[i])));
    out.around.push_back(machine.mark >= 0 ? "line at " + n(machine.mark) : "");
    return out;
}

std::string block_edges(const Block& block) {
    enum Half { circle, star, square, triangle };
    static constexpr const char* kHalves[] = {"half circle", "half star", "half square", "half triangle"};
    // From the models of the four blocks, each turned in quarters: what stands at the left and at the right edge.
    static constexpr Half kEdges[4][4][2] = {
        {{circle, star}, {square, triangle}, {star, circle}, {star, square}},
        {{triangle, circle}, {star, triangle}, {triangle, square}, {square, star}},
        {{star, triangle}, {circle, square}, {triangle, square}, {square, star}},
        {{square, triangle}, {triangle, circle}, {star, star}, {circle, square}}};
    if (!within(block.kind, 4) || !within(block.turned, 4)) return {};
    const auto& edges = kEdges[block.kind][block.turned];
    return std::string("left edge ") + kHalves[edges[0]] + ", right edge " + kHalves[edges[1]];
}

View view(const Blocks& blocks) {
    View out;
    out.heading = "Picture blocks in a row";
    if (within(blocks.place, 4)) {
        const std::string edges = block_edges(blocks.blocks[blocks.place]);
        out.focus = n(blocks.place);
        out.value = edges.empty() ? "empty" : edges;
        out.place = of(blocks.place, 4);
    }
    out.around = {blocks.held ? "holding" : ""};
    if (blocks.solved) out.outcome = "The pictures fit";
    return out;
}

View view(const Shelves& shelves) {
    View out;
    for (size_t i = 0; i < shelves.places.size(); ++i) {
        const std::string place = "place " + n(shelves.places[i] + 1);
        if ((int)i == shelves.held) {
            out.focus = n(shelves.held);
            out.item = "Holding bookshelf " + n((int)i + 1);
            out.value = place;
            out.around.push_back("");
        } else out.around.push_back("bookshelf " + n((int)i + 1) + " at " + place);
    }
    return out;
}

View view(const ButtonBox& box) {
    View out;
    out.heading = "Box with buttons and lamps";
    if (within(box.button, box.buttons)) {
        out.focus = n(box.button);
        out.item = "Button " + n(box.button + 1);
        if (within(box.button, (int)box.pressed.size()) && box.pressed[box.button]) out.value = "pressed";
        if (box.columns > 0) out.place = "row " + n(box.button / box.columns + 1) + ", column " + n(box.button % box.columns + 1);
    }
    std::vector<std::string> lamps;
    for (const int lamp : box.lamps_lit) lamps.push_back(n(lamp + 1));
    out.around = {lamps.empty() ? "no lamp lit" : (lamps.size() == 1 ? "lamp " : "lamps ") + listed(lamps) + " lit"};
    out.outcome = box.opened ? "Opened" : box.refused ? "Wrong" : "";
    return out;
}

View view(const Signal& signal) {
    static constexpr const char* kTabs[] = {"OSS", "MUF", "AWS", "URF", "MURF"};
    static constexpr const char* kDials[] = {"left dial ", "right dial "};
    View out;
    out.heading = "Signal Modulator";
    if (within(signal.tab, 5)) {
        out.focus = out.item = kTabs[signal.tab];
        out.place = of(signal.tab, 5);
    }
    for (int i = 0; i < 2; ++i)
        out.around.push_back(signal.steps[i] > 0 ? kDials[i] + of(signal.dial[i], signal.steps[i]) + (signal.fits[i] ? ", wave fits" : "") : "");
    if (signal.done) out.outcome = "Both waves fit";
    return out;
}

std::string trophy_plate(int plate) {
    static constexpr const char* kPlates[] = {"two L shapes; one short bar; big square and small square; solid block", "two L shapes; one short bar; big square and small bar; two small squares"};
    return within(plate, 2) ? std::string("On the plate under it four signs, one after the other: ") + kPlates[plate] : "";
}

std::string file_picture(int file, int page) {
    struct Picture { int file, page; const char* words; };
    static constexpr Picture kPictures[] = {
        {11, 1, "Drawing on a torn page with blood: a lion statue with a shield and a red jewel, the plate under it covered by blood. Below, a unicorn statue with a shield, its plate torn off."},
        {11, 2, "Drawing: the word PARKING, and a passage to a circled WAY OUT."},
        {12, 1, "Drawing: GODDESS STATUE, with a panel of three round slots, 3 MEDALLIONS, stairs under the statue and a question mark."},
        {12, 2, "Drawing: statue of a maiden with a jug. Symbols under it: ram, lyre, bird."},
        {13, 1, "Drawing: GODDESS STATUE, with a panel of three round slots, 3 MEDALLIONS, stairs under the statue; PARKING, with an arrow to WAY OUT."},
        {13, 2, "Drawing of three statues with symbols under them. Lion statue: lion, branch, eagle. Unicorn statue: two fish, scorpion, water jug. Maiden statue: woman's head, bow and arrow, snake."},
        {50, 4, "Picture: a scrap of paper in a bag. On it: arrow left, 6; arrow right, 2; arrow left, 11."},
        {55, 1, "Two photos: a desk with drawers, a telephone and a cup; the edge of a desk with a radio-cassette player."},
        {56, 1, "Photo: a woman in a green R.P.D. outfit, sitting with a basketball."},
        {57, 1, "Photo: statue of a crowned, bearded king with a book in the left arm. The right hand is empty, a scepter with a red jewel is beside it."},
        {58, 1, "Photo: a padlock with three wheels showing D, C, M."},
        {59, 1, "Photo: three wheels showing a crown, an altar with fire and a dove with a branch."},
        {87, 1, "Poster: September 19th to 20th, Saturday and Sunday, 10 AM to 5 PM, Raccoon Park, RACCOON CITY JAZZ FESTIVAL, $10 admission, free for children under ten. A man at a piano. Red circles around the S of September, the second Z of JAZZ and the F of Free."}};
    for (const Picture& p : kPictures) if (p.file == file && p.page == page) return p.words;
    return {};
}

std::string nearby(const std::string& what, const std::string& direction, float metres) {
    const int whole = std::max(1, (int)std::lround(metres));
    return what + ", " + direction + ", " + n(whole) + (whole == 1 ? " metre" : " metres");
}

std::string Countdown::tick(float seconds) {
    if (!(seconds >= 0) || seconds > 36000) { last_ = -1; return {}; }
    const float before = last_;
    last_ = seconds;
    bool say = before < 0 || seconds > before + 2;  // begun, or begun again
    for (const float mark : {30.0f, 10.0f, 5.0f}) say |= before > mark && seconds <= mark;
    say |= before > 0 && seconds > 1 && std::ceil(before / 60) > std::ceil(seconds / 60);
    if (!say) return {};
    const int left = (int)std::lround(std::ceil(seconds)), minutes = left / 60, rest = left % 60;
    return joined({minutes ? n(minutes) + (minutes == 1 ? " minute" : " minutes") : "", rest || !minutes ? n(rest) + (rest == 1 ? " second" : " seconds") : ""}, " ") + " left";
}

Prompt prompt_of(int type) {
    // FloatIconBehavior.ButtonType: 0 nothing, 1 the plain sign of a thing, then four kinds for each button.
    static constexpr const char* kIcons[] = {"R_L", "R_D", "R_R", "R_U", "RT_T", "RT_B"};
    if (type < 2 || type >= 26) return {};
    return {kIcons[(type - 2) / 4], (Press)((type - 2) % 4)};
}

std::string prompt_words(const Prompt& prompt, const std::string& button) {
    if (prompt.icon.empty()) return {};
    switch (prompt.press) {
        case Press::hold:
        case Press::long_hold: return button.empty() ? "" : "hold " + button;
        case Press::off: return "cannot be used now";
        case Press::plain: break;
    }
    return {};  // the usual case, not worth a word each time
}
}  // namespace re2a::puzzle_words
