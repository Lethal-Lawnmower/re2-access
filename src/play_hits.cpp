// SPDX-License-Identifier: GPL-3.0-only
#include "play_hits.h"

#include <windows.h>

#include <algorithm>
#include <map>
#include <mutex>
#include <vector>

#include "log.h"
#include "play_file.h"

namespace re2a::play_hits {
using reframework::API;
using game::Object;
using game::Vec3;
namespace {
std::mutex g_mutex;
std::map<Object*, int> g_enemies;
int g_next = 1;

int value(Object* o, const char* method) { int v = -1; game::get_int(o, method, v); return v; }
std::string place(Object* o, const char* method) {
    Vec3 v;
    char text[64] = "? ? ?";
    if (game::get_vec3(o, method, v)) snprintf(text, sizeof text, "%.3f %.3f %.3f", v.x, v.y, v.z);
    return text;
}

// app.Collision.HitController.DamageInfo
void write_hit(const char* source, Object* receiver, Object* info) {
    if (!info) return;
    Object* victim = game::get(info, "get_DamageGameObject");
    Object* attacker = game::get(info, "get_AttackOwnerObject");
    Object* body = game::get(info, "get_EnemyDamageUserData");
    Object* attack = game::get(info, "get_AttackUserData");
    Object* to_enemy = game::get(info, "get_AttackUserDataToEnemy");
    Object* health = game::get(receiver, "get_HitPointController");
    if (!health) health = game::get(receiver, "get_HitPoint");
    play_file::line("HIT", "%s part %d side %d priority %d damage %d original %d ratio %.3f wince %d break %d kill %d armored %d attack %d weapon %d category %d health %d of %d at %s normal %s from %s direction %s | %s | %s",
                    source, game::int_field(body, "Parts", -1), game::int_field(body, "PartsSide", -1), game::int_field(body, "Priority", -1),
                    value(info, "get_Damage"), value(info, "get_OriginalDamage"), game::get_number(info, "get_DamageRatio"), value(info, "get_Wince"), value(info, "get_Break"),
                    game::get_bool(info, "get_IsKill", false), game::get_bool(info, "get_IsArmored", false), game::int_field(attack, "AttackType", -1),
                    value(to_enemy, "get_Weapon"), value(to_enemy, "get_WeaponCategory"), value(health, "get_CurrentHitPoint"), value(health, "get_DefaultHitPoint"),
                    place(info, "get_Position").c_str(), place(info, "get_Normal").c_str(), place(game::get(attacker, "get_Transform"), "get_Position").c_str(),
                    place(info, "get_DamageDir").c_str(), subject(victim).c_str(), subject(attacker).c_str());
}

Object* self(void** argv) { return (Object*)argv[1]; }
Object* first(int argc, void** argv) { return argc > 2 ? (Object*)argv[2] : nullptr; }
int number(int argc, void** argv, int i) { return argc > i ? (int)(intptr_t)argv[i] : -1; }
#define HOOK(name) int name([[maybe_unused]] int argc, void** argv, REFrameworkTypeDefinitionHandle*, unsigned long long)
constexpr int go_on = REFRAMEWORK_HOOK_CALL_ORIGINAL;

HOOK(any_damage) { write_hit("any", self(argv), first(argc, argv)); return go_on; }
HOOK(enemy_damage) { write_hit("enemy", self(argv), first(argc, argv)); return go_on; }
HOOK(player_damage) { write_hit("player", self(argv), first(argc, argv)); return go_on; }
HOOK(attack_hit) { write_hit("attack", self(argv), first(argc, argv)); return go_on; }
HOOK(health_loss) {
    Object* o = self(argv);
    play_file::line("LOSS", "%d health %d of %d | %s", number(argc, argv, 2), value(o, "get_CurrentHitPoint"), value(o, "get_DefaultHitPoint"), subject(game::get(o, "get_GameObject")).c_str());
    return go_on;
}
HOOK(dead) { play_file::line("DEAD", "%s", enemy_name(self(argv)).c_str()); return go_on; }
HOOK(grab) { play_file::line("GRAB", "start %s | %s", enemy_name(self(argv)).c_str(), subject(first(argc, argv)).c_str()); return go_on; }
HOOK(grab_end) { play_file::line("GRAB", "end %s", enemy_name(self(argv)).c_str()); return go_on; }
HOOK(sees) {  // called again every picture while it sees someone
    static std::map<Object*, ULONGLONG> before;
    static std::mutex mutex;
    const ULONGLONG now = GetTickCount64();
    std::lock_guard lock(mutex);
    ULONGLONG& last = before[self(argv)];
    if (now - last > 1000) play_file::line("SENSE", "sight %s", enemy_name(self(argv)).c_str());
    last = now;
    return go_on;
}
HOOK(hears) { play_file::line("SENSE", "sound %s", enemy_name(self(argv)).c_str()); return go_on; }
HOOK(touches) { play_file::line("SENSE", "touch %s", enemy_name(self(argv)).c_str()); return go_on; }
HOOK(part_breaks) {
    Object* info = first(argc, argv);
    play_file::line("BREAK", "%s part %d side %d category %d points %d", enemy_name(game::get(self(argv), "get_EnemyController")).c_str(), value(info, "get_Parts"), value(info, "get_Side"),
                    value(info, "get_Category"), value(info, "get_BreakPoint"));
    return go_on;
}
HOOK(limb) {
    play_file::line("LIMB", "%s kind %d level %d", enemy_name(game::get(self(argv), "get_EnemyController")).c_str(), number(argc, argv, 2), number(argc, argv, 3));
    return go_on;
}
HOOK(fires) {
    Object* gun = self(argv);
    play_file::line("FIRE", "%d weapon %d bullet %d left %d muzzle %s", number(argc, argv, 2), value(gun, "get_WeaponType"), value(gun, "get_BulletType"), value(gun, "getBulletNumber"),
                    place(gun, "get_LaserSightTipPosition").c_str());
    return go_on;
}
HOOK(reloads) { play_file::line("RELOAD", "%d weapon %d left %d", number(argc, argv, 2), value(self(argv), "get_WeaponType"), value(self(argv), "getBulletNumber")); return go_on; }

// The reaction is only known afterwards, and the calls can be nested or on several threads.
thread_local std::vector<std::pair<Object*, Object*>> t_reactions;
HOOK(reaction_before) { t_reactions.emplace_back(self(argv), first(argc, argv)); return go_on; }
void reaction_after(void** result, REFrameworkTypeDefinitionHandle, unsigned long long) {
    if (t_reactions.empty()) return;
    const auto [controller, info] = t_reactions.back();
    t_reactions.pop_back();
    Object* list = result ? (Object*)*result : nullptr;
    std::string kinds;
    for (int i = 0, n = std::min(game::count(list), 16); i < n; ++i) {
        reframework::InvokeRet kind;
        if (game::call(list, "Get", {(void*)(intptr_t)i}, kind)) kinds += (i ? "," : "") + std::to_string((int)kind.dword);
    }
    play_file::line("REACT", "%s reactions [%s] damage %d part %d side %d category %d critical %d kill %d direction %d", enemy_name(game::get(controller, "get_EnemyController")).c_str(), kinds.c_str(),
                    value(info, "get_Damage"), value(info, "get_Parts"), value(info, "get_PartsSide"), value(info, "get_PartsCategory"), game::get_bool(info, "get_IsCritical", false),
                    game::get_bool(info, "get_IsKill", false), value(info, "get_Direction"));
}

void hook(const char* type, const char* method, REFPreHookFn before, REFPostHookFn after = nullptr) {
    auto* at = API::get()->tdb()->find_method(type, method);
    // Null functions are not allowed everywhere, so there is always one.
    static const REFPostHookFn nothing = [](void**, REFrameworkTypeDefinitionHandle, unsigned long long) {};
    const bool ok = at && at->get_function_raw();
    if (ok) at->add_hook(before, after ? after : nothing, false);
    log_write("play log: hook %s.%s %s", type, method, ok ? "set" : "NOT FOUND");
}
}  // namespace

std::string enemy_name(Object* controller) {
    if (!controller) return "E?";
    std::lock_guard lock(g_mutex);
    const auto [at, added] = g_enemies.try_emplace(controller, g_next);
    if (added) ++g_next;
    return "E" + std::to_string(at->second);
}
void forget_enemy(Object* controller) {
    std::lock_guard lock(g_mutex);
    g_enemies.erase(controller);
}

std::string subject(Object* game_object) {
    if (!game_object) return "-";
    if (Object* enemy = game::component(game_object, "app.ropeway.EnemyController")) return enemy_name(enemy);
    return game::get_text(game_object, "get_Name");
}

std::string volume_kind(Object* data) {
    if (!data) return "-";
    if (game::is_a(data, "app.ropeway.EnemyDamageUserData"))
        return "D " + std::to_string(game::int_field(data, "Parts", -1)) + " " + std::to_string(game::int_field(data, "PartsSide", -1)) + " " + std::to_string(game::int_field(data, "Priority", -1));
    if (game::is_a(data, "app.ropeway.DamageUserData")) return "D -1 -1 " + std::to_string(game::int_field(data, "Priority", -1));
    if (game::is_a(data, "app.ropeway.AttackUserData")) return "A";
    return "-";
}

void start() {
    hook("app.Collision.HitController", "callbackDamageHit", any_damage);
    hook("app.Collision.HitController", "callbackAttackHit", attack_hit);
    hook("app.ropeway.EnemyController", "HitController_OnHitDamage", enemy_damage);
    hook("app.ropeway.survivor.player.PlayerCondition", "onHitDamage", player_damage);
    hook("app.ropeway.HitPointController", "addDamage", health_loss);
    hook("app.ropeway.EnemyReactionController", "makeReactions", reaction_before, reaction_after);
    hook("app.ropeway.EnemyReactionController", "execPartsBreak", part_breaks);
    hook("app.ropeway.enemy.em0000.Em0000BreakPartsController", "setBreakLevel", limb);
    hook("app.ropeway.EnemyController", "dead", dead);
    hook("app.ropeway.EnemyController", "onGrappleStart", grab);
    hook("app.ropeway.EnemyController", "onGrappleEnd", grab_end);
    hook("app.ropeway.EnemyController", "Sensor_OnSighting", sees);
    hook("app.ropeway.EnemyController", "Sensor_OnHearSound", hears);
    hook("app.ropeway.EnemyController", "Sensor_OnTouch", touches);
    hook("app.ropeway.implement.Gun", "executeFire", fires);
    hook("app.ropeway.implement.Gun", "executeReload", reloads);
}
}  // namespace re2a::play_hits
