// SPDX-License-Identifier: GPL-3.0-only
#include "settings.h"

#include <windows.h>

#include <atomic>

#include "log.h"

namespace re2a::settings {
namespace {
struct Entry { const wchar_t* name; int most, start; };
constexpr Entry kEntries[Count] = {{L"objective_beacon", 1, 1}, {L"beacon_volume", 10, 7}, {L"arrival_volume", 10, 7}, {L"item_volume", 10, 5}, {L"thing_volume", 10, 4}, {L"enemy_volume", 10, 7}, {L"enemy_on_floor", 1, 1}, {L"health_calls", 1, 1},
    {L"haptic_vision", 1, 1}, {L"haptic_strength", 10, 7}, {L"aim_feel", 2, Textures}, {L"heartbeat_target", 2, Chest}, {L"sticky_sights", 1, 1}, {L"height_hum", 2, Hum3D}, {L"fall_thud", 1, 1}, {L"rise_scrape", 1, 1}, {L"game_rumble", 1, 0}, {L"gyro_aiming", 1, 0}, {L"gyro_speed", 10, 5}};
std::atomic<int> g_values[Count];
std::wstring g_file;
constexpr int kSticky = 25;  // the user's wish after test 30: 75 percent less
int g_sticky = kSticky;
}  // namespace

void open(const std::wstring& file) {
    g_file = file;
    for (int i = 0; i < Count; ++i) {
        const int value = static_cast<int>(GetPrivateProfileIntW(L"navigation", kEntries[i].name, kEntries[i].start, file.c_str()));
        g_values[i] = value >= 0 && value <= kEntries[i].most ? value : kEntries[i].start;
    }
    const int sticky = static_cast<int>(GetPrivateProfileIntW(L"navigation", L"sticky_strength", -1, file.c_str()));
    g_sticky = sticky >= 0 && sticky <= 100 ? sticky : kSticky;
    if (sticky < 0) WritePrivateProfileStringW(L"navigation", L"sticky_strength", std::to_wstring(kSticky).c_str(), file.c_str());  // so that it can be found there
}
int sticky_strength() { return g_sticky; }
int get(Which which) { return g_values[which]; }
int most(Which which) { return kEntries[which].most; }
void set(Which which, int value) {
    if (value < 0 || value > kEntries[which].most || value == g_values[which]) return;
    g_values[which] = value;
    if (!WritePrivateProfileStringW(L"navigation", kEntries[which].name, std::to_wstring(value).c_str(), g_file.c_str())) log_write("settings: could not be saved");
}
}  // namespace re2a::settings
