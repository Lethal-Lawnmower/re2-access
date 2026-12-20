// SPDX-License-Identifier: GPL-3.0-only
#include <cstdio>
#include "../src/announcer.h"
#include "../src/button_names.h"
#include "../src/pad_kind.h"
#include "../src/startup_pictures.h"
#include "../src/subtitles.h"
using namespace re2a;
static int failed = 0;
static void is(const char* what, const std::string& got, const std::string& want) {
    if (got != want) { ++failed; std::printf("FAIL %s\n  got  '%s'\n  want '%s'\n", what, got.c_str(), want.c_str()); }
}
int main() {
    Announcer a;
    uint64_t t = 1000;
    auto settle = [&](const char* gui, const Screen& s) {
        std::string said;
        for (int i = 0; i < 10; ++i, t += 50) { a.see(gui, s, t); const Line l = a.tick(t); said += l.text; }
        return said;
    };
    Screen s{{{"title", "OPTIONS", true}, {"caption", "Adjust the camera."}}, {{"list", {"Camera"}, 0, 4}}};
    is("opening", settle("opt", s), "OPTIONS, Camera, Adjust the camera. 1 of 4");
    s.texts[1].text = "Adjust the sound."; s.selections[0] = {"list", {"Audio"}, 1, 4};
    is("row, description, position", settle("opt", s), "Audio, Adjust the sound. 2 of 4");
    is("no repeat", settle("opt", s), "");
    s.selections[0].texts = {"Audio", "On"}; settle("opt", s);
    s.selections[0].texts = {"Audio", "Off"};
    is("value only", settle("opt", s), "Off");
    t += 1000;
    is("opened again", settle("opt", s), "OPTIONS, Audio, Off, Adjust the sound. 2 of 4");
    // A counter that never stands still must not be read and must not block.
    std::string said;
    for (int i = 0; i < 40; ++i, t += 50) {
        a.see("timer", {{{"x", "Time " + std::to_string(i), false}}, {}}, t);
        Screen o = s; if (i > 10) o.selections[0] = {"list", {"Back"}, 3, 4};
        a.see("opt", o, t);
        said += a.tick(t).text;
    }
    is("restless neighbour", said, "Back, 4 of 4");
    {
        Announcer b; uint64_t u = 5000; Line l;
        auto run = [&](const Screen& x) { Line all; for (int i = 0; i < 10; ++i, u += 50) { b.see("g", x, u); const Line y = b.tick(u); if (!y.text.empty()) all = y; } return all; };
        l = run({{{"m", "Wait.", true}}, {}});
        is("new screen interrupts", l.text + (l.interrupt ? "!" : ""), "Wait.!");
        l = run({{{"m", "Wait.", true}, {"n", "Saved.", false}}, {}});
        is("plain text waits its turn", l.text + (l.interrupt ? "!" : ""), "Saved.");
        // The description is drawn by another screen, a moment later: still one line, position last.
        Announcer c; Line got; std::string lines; u += 1000;
        for (int i = 0; i < 20; ++i, u += 20) {
            c.see("options", {{}, {{"list", {"Camera Inversion", "When Aiming", "None"}, 1, 8}}}, u);
            if (i > 1) c.see("guide", {{{"d", "Flip the camera.", false}}, {}}, u);
            got = c.tick(u); if (!got.text.empty()) lines += got.text + "|";
        }
        is("one call", lines, "Camera Inversion, When Aiming, None, Flip the camera. 2 of 8|");
    }
    {
        Announcer b; uint64_t u = 9000;
        auto run = [&](const Screen& x) { Line all; for (int i = 0; i < 10; ++i, u += 50) { b.see("g", x, u); const Line y = b.tick(u); if (!y.text.empty()) all = y; } return all; };
        const Selection main{"main", {"Camera"}, 1, 9}, sub{"sub", {"Wobble", "On"}, 7, 8};
        run({{}, {main}});
        is("sub list", run({{}, {sub, main}}).text, "Wobble, On, 8 of 8");
        const Line back = run({{}, {main}});
        is("back to the list", back.text + (back.interrupt ? "!" : ""), "Camera, 2 of 9!");
    }
    {
        const TagResolver game = [](const std::string& tag, const std::string& arg) -> std::string {
            if (tag == "ICON" && arg == "DECIDE") return "<ICON R_D>";
            if (tag == "ICON" && arg == "CANCEL") return "R_R";
            if (tag == "ICON" && arg == "LOOP") return "<ICON LOOP>";
            return tag == "ITEM" ? "Green <ICON R_U>" : "";
        };
        is("icon", speakable("Press <ICON DECIDE> or <ICON CANCEL>.", true, game), "Press Cross or Circle.");
        is("icon xbox", speakable("<ICON LT_T> <ICON KEY_SHIFT_L> <ICON KEY_7_R> <ICON KEY_F11> <ICON MOUSE_EX03>", false, game), "LB Left Shift Numpad 7 F11 extra mouse button 3");
        is("tag in tag", speakable("<ITEM 3>, <COLOR FF0000>red</COLOR><ICON LOOP>", false, game), "Green Y, red");
        is("stars", speakable("Level \xE2\x98\x85\xE2\x98\x85\xE2\x98\x86", false, nullptr), "Level 2 of 3 stars");
        is("points", speakable("For fans.\n\xE3\x83\xBBNo autosave\n\xE3\x83\xBBHarder", false, nullptr), "For fans. No autosave, Harder");
        is("broken tag", speakable("a < b", false, game), "a < b");
        is("picture", startup_picture("SectionRoot/UI/Title/StartFlow/tex/startflow_000_IM.tex"), "Capcom");
        is("unknown picture", startup_picture("x/y.tex"), "");
    }
    {
        Subtitles s; uint64_t u = 50000; std::string said;
        const std::string talk = "<TIME 1.0, 2.0>\n<TIME 2.5, 3.0><TIME 4.0, 5.0>One.<PAGE>\nTwo.<PAGE>Three.";
        auto run = [&](const std::string& raw, int ms, int page) {
            for (const uint64_t end = u + ms; u < end; u += 50) for (const auto& line : s.see("a", raw, page, u)) said += plain(line) + "@" + std::to_string((u - 50000) / 100) + " ";
        };
        run(talk, 3000, 0);
        is("pages in time", said, "One.@10 Two.@25 ");
        for (int i = 0; i < 100; ++i, u += 50) s.paused(u);  // 5 seconds of pause menu
        said.clear(); run(talk, 2000, 0);
        is("pause stops the clock", said, "Three.@90 ");
        said.clear(); run("Hey!", 300, 0);
        for (int i = 0; i < 100; ++i, u += 50) s.paused(u);
        run("Hey!", 300, 0);
        is("no repeat after a pause", said.substr(0, 5) + std::to_string(said.find("Hey", 1) == std::string::npos), "Hey!@1");
        said.clear(); u += 2000; run("Hey!", 300, 0);
        is("said again later", said.substr(0, 4), "Hey!");
        said.clear(); run(talk, 100, 1);
        is("the game is ahead", said.substr(0, 4) + std::to_string(said.find("Two.") != std::string::npos) + std::to_string(said.find("Three.") != std::string::npos), "One.10");
        is("pages", std::to_string(subtitle_pages("<TIME 1,2><TIME 3,4>a<PAGE><PAGE>b").size()), "3");
    }
    {
        const std::string sony = "I: Bus=0003 Vendor=054c Product=0ce6\nH: Handlers=event20 js0 \n\n", steam = "I: Bus=0003 Vendor=28de Product=11ff\nH: Handlers=event9 js1 \n\n",
                          xbox = "I: Bus=0003 Vendor=045e Product=0b12\nH: Handlers=event8 js2 \n\n", mouse = "I: Bus=0003 Vendor=046d Product=c08b\nH: Handlers=mouse0 event3 \n\n";
        is("pad sony", std::to_string((int)pad_from_linux(mouse + sony + steam)), "1");
        is("pad xbox", std::to_string((int)pad_from_linux(xbox + steam)), "2");
        is("two pads", std::to_string((int)pad_from_linux(sony + xbox)), "2");
        is("no pad", std::to_string((int)pad_from_linux(mouse)), "0");
    }
    is("markup", plain("<COLOR FF0000>Yes</COLOR>\r\n now "), "Yes now");
    is("markup, open bracket", plain("a < b"), "a < b");
    std::puts(failed ? "FAILED" : "announcer_test: all passed");
    return failed;
}
