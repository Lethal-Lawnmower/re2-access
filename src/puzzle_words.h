// SPDX-License-Identifier: GPL-3.0-only
// The words for locks, panels and other things to operate, and when to say them. No game and no Windows in here, so it
// can be tested with invented data. Signs are described as they are drawn; nothing in here knows a solution.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace re2a::puzzle_words {

// What a sighted player sees of one puzzle at one moment.
struct View {
    std::string heading;              // said once, on arriving
    std::string focus;                // which part is chosen; compared, never said
    std::string item, value, place;   // "Switch 2", "on", "2 of 4"
    std::vector<std::string> around;  // what can change apart from the chosen part: gauges, lamps. Always in the same order
    std::string outcome;              // what was just seen to happen: "Opened"
    bool operator==(const View&) const = default;
};
// Arriving: everything. Another part: that part. The same part changed: the new value alone. One line for each change.
class Teller {
public:
    std::string tell(const View& now);  // empty: nothing to say
    void reset() { known_ = false; }
private:
    View last_;
    bool known_ = false;
};

// Wheels with symbols, letters on the rest. `sets`: the game's sets of six (0 to 4); `turned`: which of the six each wheel shows.
enum class LockState { turning, opened, refused };
struct Wheels { int chosen = 0; std::vector<int> sets, turned; bool symbols = false; LockState state = LockState::turning; };
std::string wheel_sign(int set, int turned, bool symbols);  // empty: no such sign
View view(const Wheels& lock);

// The dial of a safe.
struct Dial { int number = 0; bool resetting = false, opened = false, refused = false; };
View view(const Dial& dial);

// Keys with digits. `key`: 0 to 14, the game's order: 7 8 9, 4 5 6, 1 2 3, 0 left half, 0 right half, back, three parts of enter.
// `gone`: digits whose key is missing, which is seen at once.
struct Keypad { int key = -1; bool key_missing = false; std::vector<int> gone = {}; std::vector<int> entered; bool opened = false, refused = false; };
View view(const Keypad& pad);

// Keys with drawn signs. `key`: 0 to 9 the signs, 10 back, 11 enter.
struct SignPad { int key = -1; std::vector<int> entered; bool accepted = false, refused = false; };
std::string key_sign(int key);
View view(const SignPad& pad);

// The panel of turning tiles. Sides: 0 up, 1 right, 2 down, 3 left.
enum class Tile { none, straight, corner, two_corners, cross, branch, generator };
struct Circuit {
    int cursor = 0;                        // 0 to 15, row by row
    Tile tile = Tile::none;
    int turned = 0;                        // quarter turns clockwise
    std::array<int, 4> lit{};              // the current in each of the tile's lines, the game's ColorType; 0: dark
    int goal_lights = 0, goal_lamps = 0;   // how many of the goal's lamps burn, and how many it has
    std::vector<int> goal_rows;            // rows whose line leads out to the goal, from 0
};
std::string tile_words(Tile tile, int turned, const std::array<int, 4>& lit);
View view(const Circuit& panel);

// Switches with two gauges.
struct Switchboard { int cursor = -1; std::array<bool, 4> on{}; float amperes = 0, volts = 0; bool works = false; };
View view(const Switchboard& board);

// Three tubes with liquid and three buttons. Levels from left to right.
struct Dispenser { int button = -1; std::array<int, 3> level{}, most{}; int mark = -1; };
View view(const Dispenser& machine);

// Four places for blocks that turn. kind: 0 serpent, 1 eagle, 2 jaguar, 3 sun; -1: an empty place.
struct Block { int kind = -1, turned = 0; };
struct Blocks { int place = -1; bool held = false; std::array<Block, 4> blocks{}; bool solved = false; };
std::string block_edges(const Block& block);  // what its side to the player shows
View view(const Blocks& blocks);

// Bookshelves on a rail. place: from 0, the left end.
struct Shelves { int held = -1; std::vector<int> places; std::vector<bool> no_handle = {}; };
View view(const Shelves& shelves);

// The box with eight buttons and a ring of lamps.
struct ButtonBox { int button = 0, buttons = 0, columns = 0; std::vector<bool> pressed; std::vector<int> lamps_lit; bool opened = false, refused = false; };
View view(const ButtonBox& box);

// The signal box with two dials and five tabs.
struct Signal { int tab = -1; int dial[2]{0, 0}, steps[2]{0, 0}; bool fits[2]{false, false}, done = false; };
View view(const Signal& signal);

// The four signs on the plate under the trophy. plate 0 or 1, as built into its model.
std::string trophy_plate(int plate);
// The four signs on the closed hatch of the greenhouse. label 0 or 1, as built into its model.
std::string hatch_label(int label);
// A page of a document that is only a picture. Empty: it has text, or is not known.
std::string file_picture(int file, int page);

// Enough to find one's way to a thing that only a special sight shows: "Switch box, left, 4 metres".
std::string nearby(const std::string& what, const std::string& direction, float metres);

// Escape timers: at the start, at full minutes, at 30 and 10 seconds.
class Countdown {
public:
    std::string tick(float seconds);  // empty: nothing to say now
    void reset() { last_ = -1; }
private:
    float last_ = -1;
};

// The prompt on a thing: "hold Cross", "not now". `type` as the game counts them; button: its spoken name.
enum class Press { plain, hold, long_hold, off };
struct Prompt { std::string icon; Press press = Press::plain; };  // icon: the game's own name of the picture, empty: unknown
Prompt prompt_of(int type);
std::string prompt_words(const Prompt& prompt, const std::string& button);
}  // namespace re2a::puzzle_words
