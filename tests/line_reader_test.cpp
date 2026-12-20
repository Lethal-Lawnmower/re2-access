// SPDX-License-Identifier: GPL-3.0-only
// g++ -std=c++20 -Isrc tests/line_reader_test.cpp src/line_reader.cpp src/announcer.cpp -o build/line_reader_test && build/line_reader_test
#include <cstdio>

#include "line_reader.h"
#include "puzzle_words.h"
using namespace re2a;
static int failed = 0;
static void lines(const char* what, const std::string& raw, const std::vector<std::string>& want) {
    const auto got = text_lines(raw);
    if (got == want) return;
    ++failed;
    std::printf("FAIL %s:\n", what);
    for (const auto& l : got) std::printf("  [%s]\n", l.c_str());
}
static void is(const char* what, const std::string& got, const std::string& want) { if (got != want) ++failed, std::printf("FAIL %s: [%s]\n", what, got.c_str()); }
int main() {
    lines("the three statues", puzzle_words::file_picture(13, 2), {"Drawing of three statues with symbols under them.", "Lion statue: lion, branch, eagle.", "Unicorn statue: two fish, scorpion, water jug.", "Maiden statue: woman's head, bow and arrow, snake."});
    lines("wrapped by the page", "As you walk, the lamp in\nthe hall will go from <COL FINE>bright</COLOR> to dim\nto <COL DANGER>dark</COLOR>. When dark, quickly find\nyourself another lamp.", {"As you walk, the lamp in the hall will go from <COL FINE>bright</COLOR> to dim to <COL DANGER>dark</COLOR>.", "When dark, quickly find yourself another lamp."});
    lines("buttons", "Equip on the screen to use.\n\n<ICON A>: Ready\n<ICON B>: Slash\n\nCan be used (<ICON A>) when\nyou are ready.", {"Equip on the screen to use.", "<ICON A>: Ready", "<ICON B>: Slash", "Can be used (<ICON A>) when you are ready."});
    lines("a date above its text", "May 3rd\nToday Mr. Smith and John S. Doe came at 5 p.m. to see\nthe garden. \"Nice!\" they said. Then it rained all day.", {"May 3rd", "Today Mr. Smith and John S. Doe came at 5 p.m. to see the garden.", "\"Nice!\" they said.", "Then it rained all day."});
    lines("nothing", "", {});
    LineReader r;
    is("empty", r.move(1), "");
    r.set({"One.", "Two"});
    is("first", r.move(1), "One. 1 of 2");
    is("second", r.move(1), "Two, 2 of 2");
    is("stays at the end", r.move(1), "Two, 2 of 2");
    r.set({"One.", "Two"});
    is("same text goes on", r.move(-1), "One. 1 of 2");
    is("all", r.all(), "One. Two");
    r.set({"Three"});
    is("new text begins anew", r.move(-1), "Three, 1 of 1");
    std::puts(failed ? "line_reader_test: FAILED" : "line_reader_test: all passed");
    return failed != 0;
}
