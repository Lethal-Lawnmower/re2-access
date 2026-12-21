// SPDX-License-Identifier: GPL-3.0-only
// g++ -std=c++20 -Wall -Wextra -Isrc tests/puzzle_words_test.cpp src/puzzle_words.cpp -o build/puzzle_words_test && build/puzzle_words_test
// All states are invented; none is the solution of a lock of the game.
#include <cstdio>

#include "puzzle_words.h"
using namespace re2a::puzzle_words;

static int failed = 0;
static void is(const char* what, const std::string& got, const std::string& want) {
    if (got != want) ++failed, std::printf("FAIL %s\n  got:  %s\n  want: %s\n", what, got.c_str(), want.c_str());
}

int main() {
    Teller teller;
    const auto tell = [&](const auto& state) { return teller.tell(view(state)); };

    Wheels lock{0, {0, 1, 2}, {0, 0, 0}, false, LockState::turning};
    is("lock, arriving", tell(lock), "Letter lock, A, wheel 1 of 3");
    is("lock, nothing new", tell(lock), "");
    lock.turned[0] = 5;
    is("lock, turned", tell(lock), "F");
    lock.chosen = 1;
    is("lock, next wheel", tell(lock), "F, wheel 2 of 3");
    lock.state = LockState::refused;
    is("lock, refused", tell(lock), "Does not open");
    lock.state = LockState::turning;
    is("lock, again", tell(lock), "");
    lock.state = LockState::opened;
    is("lock, opened", tell(lock), "Opened");
    is("last letter", wheel_sign(4, 5, false), "Z");
    is("symbol", wheel_sign(2, 1, true), "lion");
    is("no such sign", wheel_sign(5, 0, true) + wheel_sign(0, 6, false) + wheel_sign(-1, 0, true), "");
    lock.sets = {0}, lock.turned = {9}, lock.chosen = 0;
    is("a sign that does not exist is not guessed", view(lock).value, "");

    teller.reset();
    Dial dial{3, false, false, false};
    is("dial", tell(dial), "Safe dial, 3");
    dial.number = 4;
    is("dial, turned", tell(dial), "4");
    dial.resetting = true;
    is("dial, reset", tell(dial), "Dial reset");

    teller.reset();
    Keypad pad{9, false, {2}, {}, false, false};
    is("keys", tell(pad), "Number keys. On a paper beside them: lockers 101 to 109 and 201 to 209. This key is missing: 2., 0, nothing entered");
    pad.key = 10;
    is("keys, the same wide key", tell(pad), "");
    pad.key = 6, pad.key_missing = true;
    is("keys, missing", tell(pad), "1, key missing");
    pad.entered = {4, 4};
    is("keys, entered", tell(pad), "entered 4 4");
    pad.refused = true, pad.entered.clear();
    is("keys, refused", tell(pad), "Wrong, nothing entered");

    teller.reset();
    SignPad signs{7, {}, false, false};
    is("signs", tell(signs), "Keys with drawn signs, 4 rows of 3, solid upright block, row 3, column 1, nothing entered");
    signs.entered = {7};
    is("signs, pressed", tell(signs), "1 entered, last solid upright block");
    signs.key = 0;
    is("signs, moved", tell(signs), "one short bar, row 4, column 2");

    is("straight", tile_words(Tile::straight, 1, {}), "right and left, dark");
    is("corner", tile_words(Tile::corner, 0, {4, 0, 0, 0}), "down and left, lit dimly");
    is("corner, turned", tile_words(Tile::corner, 1, {0, 5, 0, 0}), "up and left, lit amber");
    is("branch", tile_words(Tile::branch, 0, {5, 1, 0, 0}), "up dark, down lit amber, left lit dimly");
    is("two corners", tile_words(Tile::two_corners, 0, {0, 0, 7, 7}), "down and left, dark; up and right, lit bright orange");
    is("crossing", tile_words(Tile::cross, 1, {1, 1, 0, 0}), "right and left, lit dimly; up and down, dark");
    is("lamp tile", tile_words(Tile::generator, 1, {1, 5, 0, 0}), "right lit dimly, left lit amber");
    teller.reset();
    Circuit panel;
    panel.tile = Tile::straight, panel.goal_rows = {0}, panel.goal_lamps = 3;
    is("panel", tell(panel), "Power panel, 4 rows of 4 tiles. A red cable comes in on the left at row 1, a blue one at row 4. A purple cable with 3 lamps goes out on the right at row 1., "
                              "Straight, up and down, dark, row 1, column 1, lamps lit 0 of 3");
    panel.turned = 1;
    is("panel, turned", tell(panel), "right and left, dark");
    panel.cursor = 6, panel.tile = Tile::corner, panel.turned = 0;
    is("panel, moved", tell(panel), "Corner, down and left, dark, row 2, column 3");
    panel.goal_lights = 2;
    is("panel, lights", tell(panel), "lamps lit 2 of 3");
    panel.goal_lights = 3;
    is("panel, done", tell(panel), "All lamps on, lamps lit 3 of 3");

    teller.reset();
    Switchboard board{0, {}, 0, 0, false};
    is("switches", tell(board), "Switchboard with two gauges from 0 to 10. Amperes: red zone from 5 to 7. Volts: red zone from 7 to 9., Switch, off, 1 of 4, amperes 0, volts 0");
    board.on[0] = true, board.amperes = 2.5f, board.volts = 14;
    is("switches, the hand stops at the end", tell(board), "on, amperes 2.5, volts 10");
    board.cursor = 1;
    is("switches, the next one is off too", tell(board), "Switch, off, 2 of 4");
    board.amperes = 5, board.volts = 9.5f;
    is("switches, in the red", tell(board), "amperes 5 in the red, volts 9.5");

    teller.reset();
    Dispenser machine{0, {3, 0, 1}, {5, 5, 5}, 2};
    is("dispenser", tell(machine), "Solution dispenser, Green button, sign for pouring, a green line joins it to the left and the middle tube, 1 of 3, left tube 3 of 5, middle tube 0 of 5, right tube 1 of 5, line on the glass at 2");
    machine.level = {0, 3, 1};
    is("dispenser, tubes", tell(machine), "left tube 0 of 5, middle tube 3 of 5");

    teller.reset();
    Blocks blocks{1, false, {}, false};
    blocks.blocks[1] = {2, 1};
    is("blocks", tell(blocks), "Four places for picture blocks in a row, their tops and fronts can be seen. On the box, left of the row: top half square, front half circle. "
                                "Right of the row: top half triangle, front half star., top half circle left, half square right; front half star left, half triangle right, 2 of 4");
    blocks.blocks[1].turned = 2;
    is("blocks, turned", tell(blocks), "top half triangle left, half square right; front half circle left, half square right");
    blocks.held = true;
    is("blocks, held", tell(blocks), "holding");
    blocks.place = 0;
    is("blocks, empty place", tell(blocks), "empty, 1 of 4");

    teller.reset();
    Shelves shelves{1, {0, 2, 3}};
    is("shelves", tell(shelves), "3 bookshelves on a rail with 7 places, place 1 at the left. The walkway above is broken over places 4 to 6., Holding bookshelf 2, place 3 of 7, bookshelf 1 at place 1, bookshelf 3 at place 4");
    shelves.places[1] = 1;
    is("shelves, pushed", tell(shelves), "place 2 of 7");

    teller.reset();
    ButtonBox box{0, 8, 4, std::vector<bool>(8), {}, false, false};
    is("box", tell(box), "Box with 8 buttons and a ring of 8 lamps. Arrows lead round the ring from lamp 1 to lamp 8 and on to lamp 1., Button 1, row 1, column 1, no lamp lit");
    box.pressed[0] = true, box.lamps_lit = {2};
    is("box, pressed", tell(box), "pressed, lamp 3 lit");
    box.button = 5;
    is("box, moved", tell(box), "Button 6, row 2, column 2");

    teller.reset();
    Signal signal{0, {4, 0}, {20, 10}, {false, true}, false};
    is("signal", tell(signal), "Signal Modulator, OSS, 1 of 5, left dial 5 of 20, right dial 1 of 10, wave fits");
    signal.dial[0] = 5;
    is("signal, turned", tell(signal), "left dial 6 of 20");

    Countdown timer;
    is("timer, begins", timer.tick(600), "10 minutes left");
    is("timer, runs", timer.tick(590), "");
    is("timer, a minute gone", timer.tick(539.9f), "9 minutes left");
    timer.tick(31);
    is("timer, 30", timer.tick(29.9f), "30 seconds left");
    is("timer, cannot be read", timer.tick(-1), "");
    is("timer, again", timer.tick(90), "1 minute 30 seconds left");

    is("prompt", prompt_of(7).icon + prompt_words(prompt_of(7), "Cross"), "R_Dhold Cross");
    is("prompt, plain", prompt_words(prompt_of(6), "Cross"), "");
    is("prompt, off", prompt_words(prompt_of(9), "Cross"), "cannot be used now");
    is("prompt, unknown", prompt_of(1).icon + prompt_of(26).icon + prompt_of(-3).icon, "");
    is("nearby", nearby("Switch box", "left", 0.6f), "Switch box, left, 1 metre");
    is("a document with text", file_picture(1, 1) + file_picture(11, 0), "");
    if (file_picture(58, 1).empty() || trophy_plate(0).empty() || !trophy_plate(2).empty()) ++failed, std::puts("FAIL pictures");

    std::puts(failed ? "puzzle_words_test: FAILED" : "puzzle_words_test: all passed");
    return failed != 0;
}
