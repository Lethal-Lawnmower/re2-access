// SPDX-License-Identifier: GPL-3.0-only
#include "test_mode.h"

#include <windows.h>

#include "game.h"
#include "log.h"

namespace re2a::test_mode {
using game::Object;
namespace {
std::wstring g_file;
bool g_on = false;
constexpr uint32_t kHealAfter = 2000;  // late enough that a hit is still heard, felt and announced

void set_invincible(Object* player, bool yes) {
    reframework::InvokeRet out;
    if (!game::call(player, "set_Invincible", {(void*)(uintptr_t)yes}, out)) log_write("test mode: health cannot be protected");
}
// Before it is empty, so that the number of shots left is still heard going down. For a gun, and a knife that wears out.
void refill(Object* slot, const char* what) {
    int number = 0, most = 0;
    if (!slot || game::get_bool(slot, "get_IsBlank", true) || !game::get_int(slot, "get_Number", number) || !game::get_int(slot, "get_MaxNumber", most)) return;
    if (most < 1 || number > most / 5) return;
    reframework::InvokeRet out;
    const bool ok = game::call(slot, "fill", out);
    log_write("test mode: %s filled from %d of %d%s", what, number, most, ok ? "" : ", FAILED");
}
}  // namespace

void open(const std::wstring& file) { g_file = file, g_on = GetPrivateProfileIntW(L"testing", L"test_mode", 0, file.c_str()) == 1; }
bool on() { return g_on; }

void on_frame(uint32_t now) {
    static Object* who = nullptr;  // only compared
    static uint32_t next = 0, hurt_since = 0;
    if (!g_on || static_cast<int32_t>(now - next) < 0) return;
    next = now + 250;
    if (!game::get_bool(game::singleton("app.ropeway.gamemastering.MainFlowManager"), "get_IsInGameNotPause", false)) { hurt_since = 0; return; }
    Object* player = game::get(game::singleton("app.ropeway.PlayerManager"), "get_CurrentPlayerCondition");
    Object* health = game::get(player, "get_HitPointController");
    int left = 0, full = 0;
    if (!game::get_int(health, "get_CurrentHitPoint", left) || !game::get_int(health, "get_DefaultHitPoint", full) || left <= 0) return;
    if (player != who || !game::get_bool(player, "get_Invincible", true)) set_invincible(player, true);
    who = player;
    if (left >= full) hurt_since = 0;
    else if (!hurt_since) hurt_since = now | 1;
    else if (now - hurt_since > kHealAfter) {
        reframework::InvokeRet out;
        const bool ok = game::call(player, "recoveryHitPoint", {(void*)(intptr_t)(full - left)}, out);
        log_write("test mode: health filled from %d of %d%s", left, full, ok ? "" : ", FAILED");
        hurt_since = 0;
    }
    Object* bag = game::get(game::singleton("app.ropeway.gamemastering.InventoryManager"), "get_CurrentInventory");
    refill(game::get(bag, "get_MainSlot"), "weapon");
    refill(game::get(bag, "get_SubSlot"), "sub-weapon");
}
}  // namespace re2a::test_mode
