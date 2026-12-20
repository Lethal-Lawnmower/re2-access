// SPDX-License-Identifier: GPL-3.0-only
#include "pad_input.h"

#include <windows.h>

#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>

#include "game.h"
#include "log.h"
#include "nav/pick_list.h"

namespace re2a::pad_input {
using game::Object;
using reframework::API;
namespace {
// via.hid.GamePadButton
constexpr uint32_t kUp = 1, kDown = 2, kLeft = 4, kRight = 8, kR1 = 1024, kL3 = 4096, kTriangle = 16, kSquare = 64, kCross = 32 | 131072, kMine = kUp | kDown | kLeft | kRight | kL3;
// The game's actions on these buttons, by name.
constexpr const char* kHidden[] = {"CHANGE_BULLET", "WALK", "SHORTCUT_UP", "SHORTCUT_DOWN", "SHORTCUT_LEFT", "SHORTCUT_RIGHT", "JOG0", "JOG1", "ITEM", "DECIDE", "INVENTORY", "RELOAD"};

std::atomic<bool> g_allowed = false;
std::mutex g_mutex;  // guards g_presses
Presses g_presses;
uint64_t g_hidden = 0, g_ammunition = 0, g_take = 0;
std::atomic<float> g_look_most = 1;
std::atomic<uint32_t> g_look_until = 0;
std::atomic<int> g_pick = 0;  // 2: press, 1: let go
thread_local Object* t_unit = nullptr;

int before(int argc, void** argv, REFrameworkTypeDefinitionHandle*, unsigned long long) { t_unit = argc > 1 ? static_cast<Object*>(argv[1]) : nullptr; return REFRAMEWORK_HOOK_CALL_ORIGINAL; }

void after(void**, REFrameworkTypeDefinitionHandle, unsigned long long) {
    Object* unit = t_unit;
    t_unit = nullptr;
    static nav::PickList::Holding holding;
    static uint32_t was = 0, kept = 0;
    static int hand_over = 0;
    static bool picked = false;  // R1 was only held for the pickup, health or weapon button: no list, no ammunition
    static Object* pad_unit = nullptr;
    int buttons = 0;
    // There are several of these units; only the one in use counts.
    Object* active = game::get(game::singleton("app.ropeway.InputSystem"), "getActiveUserInputUnit");
    if (!unit || (active && unit != active) || !game::get_int(game::get(unit, "get_Device"), "get_Button", buttons)) return;
    if (pad_unit != unit) pad_unit = unit, was = 0, log_write("list: pad in use");
    if (const float most = g_look_most; most < 1 && static_cast<int32_t>(g_look_until - GetTickCount()) > 0) {
        Object* stick = game::object_field(unit, "<_RStick>k__BackingField");
        auto* axis = stick ? stick->get_field<float>("<Axis>k__BackingField") : nullptr;  // a vec2
        auto* raw = stick ? stick->get_field<float>("<RawAxis>k__BackingField") : nullptr;
        auto* size = stick ? stick->get_field<float>("<Magnitude>k__BackingField") : nullptr;
        static bool told = false;
        if (!told) told = true, log_write("sticky sights: right stick %s", axis && raw && size ? "found" : "NOT FOUND");
        for (float* v : {axis, raw}) if (v) if (const float far_out = std::hypot(v[0], v[1]); far_out > most) v[0] *= most / far_out, v[1] *= most / far_out;
        if (size && *size > most) *size = most;
    }
    auto* bits = game::object_field(unit, "<_ButtonBits>k__BackingField");
    auto* down = bits ? bits->get_field<uint64_t>("Down") : nullptr;
    auto* on = bits ? bits->get_field<uint64_t>("On") : nullptr;
    auto* up = bits ? bits->get_field<uint64_t>("Up") : nullptr;
    if (!down || !on || !up) return;

    const uint32_t now = static_cast<uint32_t>(buttons), fresh = now & ~was;
    was = now;
    // Holding that began in the game stays the game's until it is let go.
    const bool r1 = (now & kR1) && (holding.hiding() || ((fresh & kR1) && g_allowed));
    if (!holding.hiding()) picked = false;
    const auto event = holding.tick(r1 && g_allowed, r1 && (fresh & kMine), GetTickCount());
    using Event = nav::PickList::Holding::Event;
    const bool pick = holding.hiding() && (fresh & kCross), health = holding.hiding() && (fresh & kTriangle), weapon = holding.hiding() && (fresh & kSquare);
    picked |= pick || health || weapon;
    {
        std::lock_guard lock(g_mutex);
        g_presses.pick |= pick, g_presses.health |= health, g_presses.weapon |= weapon;
        if (event == Event::Open && !picked) g_presses.opened = true;
        if (event == Event::Close) g_presses.closed = true;
        if (holding.hiding()) {
            g_presses.up |= (fresh & kUp) != 0, g_presses.down |= (fresh & kDown) != 0, g_presses.left |= (fresh & kLeft) != 0;
            g_presses.right |= (fresh & kRight) != 0, g_presses.stick |= (fresh & kL3) != 0;
        }
    }
    if (holding.hiding()) kept |= now & (kMine | kCross | kTriangle | kSquare);
    kept &= now;  // buttons pressed for the list stay hidden until they are let go
    if (holding.hiding() || kept) *down &= ~g_hidden, *on &= ~g_hidden, *up &= ~g_hidden;
    if (event == Event::ShortPress && g_allowed && !picked) hand_over = 2;
    if (hand_over == 2) *down |= g_ammunition, *on |= g_ammunition;
    else if (hand_over == 1) *up |= g_ammunition;
    if (hand_over) --hand_over;
    if (const int step = g_pick; step == 2) *down |= g_take, *on |= g_take, g_pick = 1;
    else if (step == 1) *up |= g_take, g_pick = 0;
}
}  // namespace

void start() {
    auto* tdb = API::get()->tdb();
    for (const char* name : kHidden) {
        auto* field = tdb->find_field("app.ropeway.InputDefine.Kind", name);
        const void* at = field ? field->get_init_data() : nullptr;
        if (!at) { log_write("list: action %s not found, the list stays off", name); return; }
        uint64_t bit;
        memcpy(&bit, at, sizeof bit);
        g_hidden |= bit;
        if (name == kHidden[0]) g_ammunition = bit;
        if (!strcmp(name, "ITEM")) g_take = bit;
    }
    auto* update = tdb->find_method("app.ropeway.InputUnit", "update");
    const bool ok = update && update->get_function_raw();
    if (ok) update->add_hook(before, after, false);
    log_write("list: buttons %s, actions %llx, ammunition %llx", ok ? "ready" : "NOT FOUND", (unsigned long long)g_hidden, (unsigned long long)g_ammunition);
}

void limit_look(float most) { g_look_most = most, g_look_until = GetTickCount() + 100; }
void press_pick() { g_pick = 2; }
void allow(bool yes) { g_allowed = yes; }

Presses take() {
    std::lock_guard lock(g_mutex);
    const Presses p = g_presses;
    g_presses = {};
    return p;
}
}  // namespace re2a::pad_input
