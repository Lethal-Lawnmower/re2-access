// SPDX-License-Identifier: GPL-3.0-only
#include "touch.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <utility>

#include "log.h"
#include "settings.h"
// The library is loaded while the game runs, so only its types are wanted here.
#include "haptic_vision.h"

namespace re2a::touch {
namespace {
HMODULE g_library = nullptr;
bool g_started = false;
ULONGLONG g_started_at = 0;
struct { decltype(&hv_start) start; decltype(&hv_ready) ready; decltype(&hv_status) status; decltype(&hv_master) master; decltype(&hv_tap) tap; decltype(&hv_grains) grains; decltype(&hv_live) live; decltype(&hv_set) set; decltype(&hv_end) end; decltype(&hv_delay) delay; decltype(&hv_hold) hold; decltype(&hv_end_all) end_all; decltype(&hv_read) read; decltype(&hv_trigger_off) trigger_off; } g_hv;
hv_voice g_texture = 0, g_brush = 0;
ULONGLONG g_brush_until = 0;
bool g_known = false, g_readable = false;
double g_heading = 0, g_nose = 0;

// Inside Proton the library cannot see the pad's movement: Steam hides the real pad. tools/pad_motion.py reads it outside.
struct Shared { uint32_t magic, number; double right, nose; uint32_t wake, spare; };
volatile Shared* g_shared = nullptr;
ULONGLONG g_fresh_at = 0;
bool read_shared(double& right, double& nose) {
    static uint32_t last = 0;
    if (!g_shared || g_shared->magic != 0x4D324552) return false;
    for (int i = 0; i < 5; ++i) {
        const uint32_t number = g_shared->number;
        right = g_shared->right, nose = g_shared->nose;
        MemoryBarrier();
        if ((number & 1) || number != g_shared->number) continue;
        if (number != last) last = number, g_fresh_at = GetTickCount64();
        return g_fresh_at && GetTickCount64() - g_fresh_at < 300 && std::isfinite(right) && std::isfinite(nose);
    }
    return false;
}

// Ordinary rumble, also Steam's own, switches the fine motors off until the pad is told otherwise. The library cannot tell
// it inside Proton, the helper can. Asked before everything that is to be felt, for nobody says when a rumble came between.
void ask_to_wake() {
    static ULONGLONG last = 0;
    const ULONGLONG now = GetTickCount64();
    if (!g_shared || now - last < 100) return;
    last = now, g_shared->wake = g_shared->wake + 1;
}

template <class T> bool find(T& function, const char* name) { return (function = reinterpret_cast<T>(reinterpret_cast<void*>(GetProcAddress(g_library, name)))) != nullptr; }
}  // namespace

void start(const std::wstring& directory) {
    const HANDLE file = CreateFileW((directory + L"\\pad_motion.bin").c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        LARGE_INTEGER size = {};
        const HANDLE map = GetFileSizeEx(file, &size) && size.QuadPart >= static_cast<LONGLONG>(sizeof(Shared)) ? CreateFileMappingW(file, nullptr, PAGE_READWRITE, 0, 0, nullptr) : nullptr;
        if (map) g_shared = static_cast<volatile Shared*>(MapViewOfFile(map, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0, sizeof(Shared)));  // open as long as the game
    }
    log_write("touch: helper for the movement of the pad %s", g_shared ? "found" : "not found");
    g_library = LoadLibraryW((directory + L"\\haptic_vision.dll").c_str());
    if (!g_library) { log_write("touch: haptic_vision.dll not loaded, error %lu", GetLastError()); return; }
    if (!find(g_hv.start, "hv_start") || !find(g_hv.ready, "hv_ready") || !find(g_hv.status, "hv_status") || !find(g_hv.master, "hv_master") || !find(g_hv.tap, "hv_tap") || !find(g_hv.grains, "hv_grains") || !find(g_hv.live, "hv_live") || !find(g_hv.set, "hv_set") || !find(g_hv.end, "hv_end") || !find(g_hv.delay, "hv_delay") || !find(g_hv.hold, "hv_hold") || !find(g_hv.end_all, "hv_end_all") || !find(g_hv.read, "hv_read") || !find(g_hv.trigger_off, "hv_trigger_off")) {
        log_write("touch: haptic_vision.dll is another version");
        g_library = nullptr;
    }
}

void on_frame() {
    if (!g_library) return;
    const bool wanted = settings::get(settings::HapticVision);
    static bool was_wanted = false;
    if (wanted && !g_started) g_hv.start(), g_started = true, g_started_at = GetTickCount64(), log_write("touch: started");
    if (!wanted && was_wanted) g_hv.end_all(0.02f);
    was_wanted = wanted;
    if (!g_started) return;
    if (g_brush && GetTickCount64() >= g_brush_until) g_hv.end(g_brush, 0.13f), g_brush = 0;
    g_hv.master(std::sqrt(settings::get(settings::HapticStrength) / 10.0f));  // the hands feel the first steps least
    static ULONGLONG next = 0;
    if (GetTickCount64() < next) return;
    next = GetTickCount64() + 1000;
    static std::string before;
    char text[400] = {};
    g_hv.status(text, sizeof text);
    if (const std::string news = std::string(g_hv.ready() ? "ready, " : "not ready, ") + text; news != before) before = news, log_write("touch: %s", news.c_str());
}

bool on() { return g_started && settings::get(settings::HapticVision) && g_hv.ready(); }

void beat(float strength, float side, float hz, bool quick) {
    if (!on()) return;
    ask_to_wake();
    // The two sounds of a heart, the second softer.
    const float gap = quick ? 0.075f : 0.15f, fade = quick ? 0.022f : 0.04f;
    g_hv.hold(1);
    g_hv.tap(hz, fade, strength, side);
    g_hv.delay(g_hv.tap(hz * 0.85f, fade, strength * 0.6f, side), gap);
    g_hv.hold(0);
}

void texture(const Texture& t) {
    const bool wanted = on() && (t.air > 0.003f || t.grit > 0 || t.ticks > 0);
    static ULONGLONG quiet_since = 0, woken = 0;
    const ULONGLONG now = GetTickCount64();
    if (wanted) quiet_since = now;
    if (!g_texture) {
        if (!wanted) return;
        g_hv.hold(1);
        g_texture = g_hv.live("air", 1, 0.5f);
        for (const auto& [setting, value] : std::initializer_list<std::pair<int, float>>{{HV_AIR, 0}, {HV_WOBBLE_DEPTH, 0}, {HV_GRIT, 0}, {HV_GRIT_DENSITY, 450}, {HV_GRIT_LOW_HZ, 150}, {HV_GRIT_HIGH_HZ, 300}, {HV_GRIT_SHORT, 0.002f}, {HV_GRIT_LONG, 0.006f},
                 {HV_KNOCK, 0}, {HV_KNOCK_HZ, 320}, {HV_KNOCK_FADE, 0.005f}, {HV_KNOCK_RATE, 18}, {HV_KNOCK_UNEVEN, 0}, {HV_KNOCK_RANDOM, 0}}) g_hv.set(g_texture, setting, value, 0);
        g_hv.hold(0);
    } else if (!on() || now - quiet_since > 400) { g_hv.end(g_texture, 0.05f), g_texture = 0; return; }
    if (wanted && now - woken > 500) woken = now, ask_to_wake();
    constexpr float kGlide = 0.06f, kAir = 1.25f, kGrit = 0.7f;  // so that all is as strong as in the tests the user tuned it with (tests/aim_render.cpp)
    g_hv.hold(1);
    g_hv.set(g_texture, HV_AIR, t.air * kAir, kGlide);
    if (t.air > 0.003f) g_hv.set(g_texture, HV_AIR_HZ, t.air_hz, kGlide), g_hv.set(g_texture, HV_AIR_BREADTH, t.breadth, kGlide);
    g_hv.set(g_texture, HV_GRIT, t.grit * kGrit, kGlide), g_hv.set(g_texture, HV_KNOCK, t.ticks * kGrit, kGlide);
    g_hv.set(g_texture, HV_SIDE, t.side, kGlide);
    g_hv.hold(0);
}

namespace {
// Two taps, the second so many seconds after the first.
void two(float hz, float fade, float strength, float gap, float hz2, float fade2, float strength2) {
    if (!on()) return;
    ask_to_wake();
    g_hv.hold(1);
    g_hv.tap(hz, fade, strength, 0.5f);
    g_hv.delay(g_hv.tap(hz2, fade2, strength2, 0.5f), gap);
    g_hv.hold(0);
}
}  // namespace
void click() { two(330, 0.004f, 0.9f, 0.012f, 110, 0.022f, 1); }
void unclick() { two(110, 0.012f, 0.45f, 0.072f, 300, 0.004f, 0.35f); }
void double_tick() { two(330, 0.004f, 0.8f, 0.11f, 330, 0.004f, 0.8f); }
void double_knock() { two(140, 0.02f, 0.9f, 0.15f, 110, 0.02f, 0.8f); }

void brush(float side) {
    if (!on()) return;
    ask_to_wake();
    const hv_voice v = g_hv.live("air", 0, side);
    g_hv.set(v, HV_AIR_HZ, 140, 0), g_hv.set(v, HV_AIR_BREADTH, 40, 0), g_hv.set(v, HV_STRENGTH, 0.55f, 0.1f);
    if (g_brush) g_hv.end(g_brush, 0.03f);
    g_brush = v, g_brush_until = GetTickCount64() + 120;
}

void thud(float strength, float side) {
    if (!on()) return;
    ask_to_wake();
    // Far lower and longer than any heartbeat, then a small second bump as the rest of the body lands.
    g_hv.hold(1);
    g_hv.tap(58, 0.13f, strength, side);
    g_hv.tap(120, 0.02f, strength * 0.5f, side);
    g_hv.delay(g_hv.tap(50, 0.09f, strength * 0.5f, side), 0.17f);
    g_hv.hold(0);
}

void scrape(float strength, float side) {
    if (!on()) return;
    ask_to_wake();
    g_hv.hold(1);
    g_hv.grains(0.4f, 260, 90, 240, strength * 0.7f, side);
    int step = 0;
    for (const float hz : {110.0f, 165.0f, 245.0f}) g_hv.delay(g_hv.tap(hz, 0.02f, strength, side), 0.12f + 0.13f * step++);
    g_hv.hold(0);
}

bool turned(float& right, float& up) {
    double heading = 0, nose = 0;
    bool read = read_shared(heading, nose);
    if (hv_pad pad = {}; !read && g_started) {
        pad.size = sizeof pad;
        read = g_hv.read(&pad);
        heading = pad.heading, nose = pad.nose_up;
    }
    g_readable = read;
    static int told = -1;
    static ULONGLONG asked = GetTickCount64();  // the first reading needs a moment
    if (told != read && (read || GetTickCount64() - asked > 3000)) told = read, log_write("touch: movement of the pad %s", read ? "is read" : "cannot be read");
    if (!read) { g_known = false; return false; }
    right = static_cast<float>(std::remainder(heading - g_heading, 360.0)), up = static_cast<float>(std::remainder(nose - g_nose, 360.0));
    const bool known = g_known && std::abs(right) < 25 && std::abs(up) < 25;
    g_known = true, g_heading = heading, g_nose = nose;
    return known;
}
bool turning_known() { double a, b; return read_shared(a, b) || g_readable; }
void forget_turn() { g_known = false; }

void wake_motors() { ask_to_wake(); if (g_started) g_hv.trigger_off(HV_BOTH); }

std::string trouble() {
    if (!g_library) return "The Haptic Vision library is missing";
    if (on() || !settings::get(settings::HapticVision) || !g_started || GetTickCount64() - g_started_at < 4000) return {};
    return "No DualSense controller found on a USB cable";
}
}  // namespace re2a::touch
