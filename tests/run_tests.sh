#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# All tests that need neither Windows nor the game. Needs g++ and python3 with numpy.
cd "$(dirname "$0")/.." || exit 1
out=build/tests; mkdir -p "$out"; failed=0
run() { name=$1; shift; if g++ -std=c++20 -Isrc "tests/$name.cpp" "$@" -o "$out/$name" && "$out/$name"; then :; else echo "FAILED: $name"; failed=1; fi; }
run announcer_test src/announcer.cpp src/button_names.cpp src/startup_pictures.cpp src/subtitles.cpp src/pad_kind.cpp
run aim_feel_test src/aim_feel.cpp src/sound/height_hum.cpp
run guide_test src/nav/guide.cpp src/nav/walk_map.cpp
run heartbeat_test src/heartbeat.cpp
run line_reader_test src/line_reader.cpp src/announcer.cpp src/puzzle_words.cpp
run pick_list_test src/nav/pick_list.cpp
run puzzle_words_test src/puzzle_words.cpp
run story_test src/nav/objective.cpp src/nav/walk_map.cpp
run taken_items_test src/taken_items.cpp
run wait_words_test src/wait_words.cpp
run writing_test src/writing.cpp
run walk_map_test src/nav/walk_map.cpp src/nav/guide.cpp src/nav/objective.cpp
for name in nav_map_test pad_motion_test play_log_test re_files_test; do python3 "tests/$name.py" || { echo "FAILED: $name"; failed=1; }; done
[ $failed = 0 ] && echo "All tests passed."
exit $failed
