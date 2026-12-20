// SPDX-License-Identifier: GPL-3.0-only
#include "play_log.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <set>
#include <vector>

#include "game.h"
#include "log.h"
#include "play_file.h"
#include "play_hits.h"
#include "play_story.h"
#include "rays.h"

namespace re2a::play_log {
using reframework::API;
using game::Object;
using game::Vec3;
using play_file::changed;
using play_file::line;
namespace {
constexpr float degrees = 57.29578f;
constexpr float enemy_range = 30, body_range = 18, thing_range = 25;

int value(Object* o, const char* method) { int v = -1; game::get_int(o, method, v); return v; }
float distance(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z); }
float heading(const Vec3& direction) { return std::atan2(direction.x, direction.z) * degrees; }  // 0: +z, 90: +x
std::string text(const char* format, auto... values) {
    char out[1024];
    snprintf(out, sizeof out, format, values...);
    return out;
}
std::string place(const Vec3& v) { return text("%.2f %.2f %.2f", v.x, v.y, v.z); }

// What the rest of a picture's work needs to know.
struct View {
    Object* condition = nullptr;  // app.ropeway.survivor.player.PlayerCondition
    Vec3 player, camera, look;
    bool has_player = false, has_camera = false, aiming = false;
} g_view;

// ---- the start of a file -------------------------------------------------------------------------------------

constexpr const char* g_flags[] = {  // bits of S, in this order
    "IsIdle", "IsWalk", "IsJog", "IsTurn", "IsWheel", "IsStep", "IsHoldStart", "IsHold", "IsFocusHold", "IsAttack", "IsReload", "IsChangeWeapon", "IsChangeBullet", "IsKnifeAction", "IsTouchDoor", "DoorWalk",
    "DoorJog", "DoorLockedStop", "IsReaction", "IsAttacked", "IsJack", "IsJackFromEnemy", "IsJackFromGimmick", "IsJackKilling", "IsCover", "IsCreeping", "IsEvent", "IsCombat", "IsTension", "IsPoison", "IsBurn",
    "IsUnderwater", "OnFlashLight", "InLightArea", "InOperableGimmick", "IsSupport", "HasAimPoint", "EnabledReticleFit", "IsForbidAim", "IsDead"};

void write_head() {
    line("#", "play log 1: format in docs/play-log.md. Metres, degrees (0 = +z, 90 = +x), -1 = could not be read");
    std::string names;
    for (const char* flag : g_flags) names += std::string(names.empty() ? "" : ",") + flag;
    line("#flags", "%s", names.c_str());
    // Numbers in the log are the game's own; this says what they mean.
    for (const char* type : {"app.ropeway.EnemyDefine.BodyParts", "app.ropeway.EnemyDefine.BodyPartsSide", "app.ropeway.EnemyDefine.BodyPartsCategory", "app.ropeway.EnemyDefine.DamageReaction",
                             "app.ropeway.EnemyDefine.KindID", "app.ropeway.EnemyDefine.ENEMY_GROUND_STATE", "app.ropeway.EnemyDefine.ACTION_CATEGORY", "app.ropeway.EnemyDefine.ConditionStateBitFlag",
                             "app.ropeway.enemy.HateTargetInfo.FindStateType", "app.ropeway.enemy.em0000.BreakablePartsKind", "app.ropeway.enemy.em0000.BreakLevel", "app.ropeway.CollisionDefine.AttackTypes",
                             "app.ropeway.CollisionDefine.HitPriority", "app.Collision.HitManager.Direction", "app.ropeway.EquipmentDefine.WeaponType", "app.ropeway.EquipmentDefine.WeaponCategory",
                             "app.ropeway.EquipmentDefine.Bullet", "app.ropeway.SurvivorDefine.Vital", "app.ropeway.SurvivorDefine.Situation", "app.ropeway.SurvivorDefine.SurvivorType",
                             "app.ropeway.gamemastering.Map.ID", "app.ropeway.gamemastering.Map.Area", "app.ropeway.gamemastering.Location.ID", "app.ropeway.gamemastering.MapParts.ID", "app.ropeway.gamemastering.Floor.ID",
                             "app.ropeway.gamemastering.Item.ID", "app.ropeway.gamemastering.UIMapManager.DoorState", "app.ropeway.gimmick.action.GimmickBody.GimmickClass", "app.ropeway.gimmick.action.Trigger.TriggerBootType",
                             "app.ropeway.ScenarioDefine.ScenarioNo", "app.ropeway.gamemastering.MainFlowManager.MainState", "app.ropeway.gamemastering.MainFlowManager.ScenarioType",
                             "app.ropeway.gamemastering.PurposeManager.PurposeState", "app.ropeway.timeline.TimelineDefine.EventID", "app.ropeway.timeline.TimelineContents.ProcessState", "app.ropeway.gamemastering.TimelineEventManager.EventOrder",
                             "app.ropeway.gimmick.CheckCondition.CheckLogic", "app.ropeway.CheckFlag.CheckLogic", "app.ropeway.GimmickOptionDoorSettings.DoorSetParam.Unlock.KeyType", "app.ropeway.GimmickOptionDoorSettings.UnlockSettingType",
                             "app.ropeway.gimmick.action.GimmickDoorBase.DoorType", "app.ropeway.gimmick.action.GimmickDoorBase.SideType", "app.ropeway.camera.CameraControlType", "via.hid.GamePadButton", "via.physics.ShapeType"}) {
        auto* definition = API::get()->tdb()->find_type(type);
        if (!definition) { line("#enum", "%s missing", type); continue; }
        std::string all;
        for (auto* field : definition->get_fields()) {
            if (!field || !field->is_static() || !field->is_literal()) continue;
            const void* at = field->get_init_data();
            if (at) all += " " + std::to_string(*(const int*)at) + "=" + field->get_name();
        }
        line("#enum", "%s%s", type, all.c_str());
    }
}

// ---- the player ----------------------------------------------------------------------------------------------

void look_around() {
    g_view = {};
    g_view.condition = game::get(game::singleton("app.ropeway.PlayerManager"), "get_CurrentPlayerCondition");
    g_view.has_player = game::position(game::get(g_view.condition, "get_GameObject"), g_view.player);
    Object* cameras = game::singleton("app.ropeway.camera.CameraSystem");
    g_view.has_camera = game::get_vec3(cameras, "get_CameraPosition", g_view.camera) && game::get_vec3(cameras, "get_CameraDirection", g_view.look);
    g_view.aiming = game::get_bool(g_view.condition, "get_IsHold", false) || game::get_bool(g_view.condition, "get_IsHoldStart", false);
}

void write_player() {
    if (!g_view.has_player) return;
    Object* c = g_view.condition;
    Vec3 facing;
    game::get_vec3(game::get(game::get(c, "get_GameObject"), "get_Transform"), "get_AxisZ", facing);
    uint64_t flags = 0;
    for (size_t i = 0; i < std::size(g_flags); ++i) {
        static std::vector<std::string> methods = [] { std::vector<std::string> m; for (const char* f : g_flags) m.push_back(std::string("get_") + f); return m; }();
        if (game::get_bool(c, methods[i].c_str(), false)) flags |= 1ull << i;
    }
    float stick[4]{};
    Object* pad = game::get(game::singleton("app.ropeway.InputSystem"), "get_ActiveUserDevice");
    reframework::InvokeRet axis;
    if (game::call(pad, "get_AxisL", axis)) memcpy(stick, axis.bytes.data(), 8);
    if (game::call(pad, "get_AxisR", axis)) memcpy(stick + 2, axis.bytes.data(), 8);
    changed("PAD", "buttons", text("%08x", value(pad, "get_Button")));
    line("S", "%s facing %.1f camera %s look %.3f %.3f %.3f sticks %.2f %.2f %.2f %.2f flags %llx", place(g_view.player).c_str(), heading(facing), place(g_view.camera).c_str(), g_view.look.x, g_view.look.y, g_view.look.z,
         stick[0], stick[1], stick[2], stick[3], (unsigned long long)flags);

    // Pushed forward and standing: a wall the player does not know of, or a place where the game holds them.
    static Vec3 from;
    static ULONGLONG since = 0;
    static bool told = false;
    const ULONGLONG now = GetTickCount64();
    if (std::hypot(stick[0], stick[1]) < 0.5f || distance(from, g_view.player) > 0.15f) {
        if (told) line("STUCK", "end after %llu ms at %s", now - since, place(g_view.player).c_str());
        from = g_view.player; since = now; told = false;
    } else if (!told && now - since > 700) {
        told = true;
        line("STUCK", "start at %s camera heading %.1f stick %.2f %.2f", place(g_view.player).c_str(), heading(g_view.look), stick[0], stick[1]);
    }
}

void write_state() {
    Object* c = g_view.condition;
    if (!c) { changed("STATE", "player", "none"); return; }
    changed("STATE", "room", text("scene %d area %d space %d", value(c, "get_StaySceneAreaID"), value(c, "get_StaySceneMapArea"), value(c, "get_StaySpaceAreaID")));
    Object* map = game::singleton("app.ropeway.gamemastering.UIMapManager");
    changed("STATE", "map", text("part %d floor %d", value(map, "get_MiniMapId"), value(map, "get_MiniMapFloorId")));
    changed("STATE", "player", text("type %d", value(c, "get_SurvivorType")));
    changed("STATE", "health", text("%d vital %d", value(c, "get_CurrentHitPoint"), value(c, "get_DisplayVital")));
    changed("STATE", "situation", std::to_string(value(c, "get_Situation")));
    changed("STATE", "ground", std::to_string(value(c, "get_GroundAttribute")));
    Object* slot = game::get(game::get(c, "get_Inventory"), "get_MainSlot");
    changed("STATE", "weapon", text("%d bullet %d loaded %d of %d", value(c, "get_EquipWeaponType"), value(slot, "get_BulletID"), value(slot, "get_Number"), value(slot, "get_MaxNumber")));
    Object* body = game::get(game::get(c, "get_CharacterController"), "get_CharacterController");
    changed("STATE", "size", text("radius %.3f height %.3f slope %.3f", game::get_number(body, "get_Radius"), game::get_number(body, "get_Height"), game::get_number(body, "get_SlopeLimit")));
    Object* wall = game::get(c, "get_WallHitChecker");
    changed("STATE", "wall", text("contact %d corner %d walk %d jog %d", game::get_bool(wall, "get_IsContact", false), game::get_bool(wall, "get_IsCorner", false), game::get_bool(wall, "get_PermitWalk", false),
                                  game::get_bool(wall, "get_PermitJog", false)));
    Object* cameras = game::singleton("app.ropeway.camera.CameraSystem");
    changed("STATE", "camera", text("type %d fov %.1f event %d", value(cameras, "get_BusyCameraType"), game::get_number(cameras, "get_FOV"), game::get_bool(cameras, "get_IsEvent", false)));
}

// ---- walls and floor -----------------------------------------------------------------------------------------

constexpr int wall_directions = 48;
constexpr float wall_length = 12;

// Distances around the player in fixed directions, so that lines from different places fit together into a map.
// Spread over four pictures: three heights, then the floor.
void write_walls() {
    static Vec3 last{1e9f, 0, 0};
    static ULONGLONG next = 0, again = 0;
    static int stage = 0;
    const ULONGLONG now = GetTickCount64();
    const Vec3& p = g_view.player;
    if (stage == 0) {
        if (now < next || (distance(last, p) < 0.08f && now < again)) return;  // again after a while: a door may have opened
        last = p;
        next = now + 200;
        again = now + 5000;
    }
    std::vector<rays::Hit> hits;
    if (stage < 3) {
        constexpr float heights[] = {0.25f, 0.95f, 1.6f};
        const Vec3 from{p.x, p.y + heights[stage], p.z};
        std::string distances, objects;
        std::map<std::string, int> names;
        for (int i = 0; i < wall_directions; ++i) {
            const float angle = i * 2 * 3.14159265f / wall_directions;
            if (!rays::cast(from, {from.x + std::sin(angle) * wall_length, from.y, from.z + std::cos(angle) * wall_length}, rays::Filter::walls, false, hits)) return;
            distances += (i ? "," : "") + (hits.empty() ? std::string("-") : std::to_string((int)std::lround(hits[0].distance * 100)));
            if (stage == 1 && !hits.empty() && hits[0].collidable) ++names[game::get_text(game::get(hits[0].collidable, "get_GameObject"), "get_Name")];
        }
        for (const auto& [name, n] : names) objects += " " + std::to_string(n) + "x" + name;
        line("WALL", "%s height %.2f cm %s%s%s", place(p).c_str(), heights[stage], distances.c_str(), objects.empty() ? "" : " |", objects.c_str());
        ++stage;
        return;
    }
    stage = 0;
    std::string floor;
    for (const float out : {0.0f, 0.5f, 1.0f, 2.0f})
        for (int i = 0; i < (out ? 8 : 1); ++i) {
            const float angle = i * 2 * 3.14159265f / 8;
            const Vec3 from{p.x + std::sin(angle) * out, p.y + 1.0f, p.z + std::cos(angle) * out};
            if (!rays::cast(from, {from.x, from.y - 5, from.z}, rays::Filter::walls, false, hits)) return;
            floor += (floor.empty() ? "" : ",") + (hits.empty() ? std::string("-") : std::to_string((int)std::lround((1.0f - hits[0].distance) * 100)));
        }
    line("FLOOR", "%s cm %s", place(p).c_str(), floor.c_str());
}

// Would a sighted player have it in view? angle: off the middle of the picture. clear: no wall between.
std::string in_view(const Vec3& target) {
    if (!g_view.has_camera) return "angle -1 clear -1";
    const Vec3 to{target.x - g_view.camera.x, target.y - g_view.camera.y, target.z - g_view.camera.z};
    const float far_away = std::hypot(to.x, to.y, to.z), length = std::hypot(g_view.look.x, g_view.look.y, g_view.look.z);
    if (far_away < 0.01f || length < 0.01f) return "angle 0 clear 1";
    const float cosine = (to.x * g_view.look.x + to.y * g_view.look.y + to.z * g_view.look.z) / (far_away * length);
    std::vector<rays::Hit> hits;
    const bool ok = rays::cast(g_view.camera, target, rays::Filter::walls, false, hits);
    const int clear = !ok ? -1 : hits.empty() || hits[0].distance > far_away - 0.4f;
    return text("angle %.0f clear %d", std::acos(std::clamp(cosine, -1.0f, 1.0f)) * degrees, clear);
}

// ---- enemies -------------------------------------------------------------------------------------------------

struct Enemy { Object* controller; std::string name; Vec3 at; float away; };
std::vector<Enemy> g_near;  // of this picture only: a moment later the game may have removed them (test 16: asked one that was gone, and the game stood still)

void find_enemies() {
    static std::map<Object*, std::string> before;
    g_near.clear();
    Object* list = game::get(game::singleton("app.ropeway.EnemyManager"), "get_ActiveEnemyList");
    std::map<Object*, std::string> present;
    for (int i = 0, n = std::min(game::count(list), 64); i < n; ++i) {
        Object* e = game::item(list, i);
        if (!e) continue;
        Enemy enemy{e, play_hits::enemy_name(e), {}, 0};
        present[e] = enemy.name;
        if (!game::position(game::get(e, "get_GameObject"), enemy.at)) continue;
        enemy.away = distance(enemy.at, g_view.player);
        if (enemy.away <= enemy_range) g_near.push_back(enemy);
    }
    for (const auto& [object, name] : before)
        if (!present.contains(object)) { line("GONE", "%s", name.c_str()); play_hits::forget_enemy(object); }
    before = present;
}

void write_enemy(const Enemy& e) {
    Object* health = game::get(e.controller, "get_HitPoint");
    Object* think = game::get(e.controller, "get_Think");
    Object* condition = game::get(e.controller, "get_ConditionController");
    Vec3 facing;
    game::get_vec3(game::get(game::get(e.controller, "get_GameObject"), "get_Transform"), "get_AxisZ", facing);
    int ills = 0, bit = 0;
    for (const char* ill : {"get_IsBurn", "get_IsAcid", "get_IsElectric", "get_IsBlind", "get_IsBiteGrenade"}) ills |= (int)game::get_bool(condition, ill, false) << bit++;
    line("E", "%s kind %d at %s facing %.1f away %.2f %s health %d of %d wince %d live %d find %d sees-player %d ground %d action %d category %d bits %x ills %x", e.name.c_str(), value(e.controller, "get_KindID"), place(e.at).c_str(),
         heading(facing), e.away, in_view({e.at.x, e.at.y + 1.2f, e.at.z}).c_str(), value(health, "get_CurrentHitPoint"), value(health, "get_DefaultHitPoint"), value(health, "get_CurrentWincePoint"),
         game::get_bool(e.controller, "get_IsLive", false), value(e.controller, "get_TargetFindState"), game::get_bool(e.controller, "get_IsInSight", false), value(e.controller, "get_GroundState"), value(think, "get_ActionID"),
         value(think, "get_ActionCategory"), value(e.controller, "get_ConditionBits"), ills);
    if (Object* limbs = game::component(game::get(e.controller, "get_GameObject"), "app.ropeway.enemy.em0000.Em0000BreakPartsController"))
        changed("PARTS", e.name, text("head %d body %d arms %d %d legs %d %d hat %d", value(limbs, "get_HeadBreakLevel"), value(limbs, "get_BodyBreakLevel"), value(limbs, "get_ArmLBreakLevel"), value(limbs, "get_ArmRBreakLevel"),
                                      value(limbs, "get_LegLBreakLevel"), value(limbs, "get_LegRBreakLevel"), value(limbs, "get_HatBreakLevel")));
}

// Every volume of the body that can be hit, where it is now.
void write_body(const Enemy& e) {
    Object* body = game::get(e.controller, "get_RequestSetCollider");
    const int sets = std::min(value(body, "get_NumRegisteredRequestSetIds"), 64);
    std::string volumes;
    int n = 0;
    for (int s = 0; s < sets && n < 80; ++s) {
        reframework::InvokeRet id, size;
        if (!game::call(body, "getRegisteredRequestSetId", {(void*)(intptr_t)s}, id) || !game::call(body, "getNumCollidables(System.UInt32)", {(void*)(uintptr_t)id.dword}, size)) continue;
        for (uint32_t i = 0; i < std::min(size.dword, 64u) && n < 80; ++i) {
            reframework::InvokeRet found;
            if (!game::call(body, "getCollidable(System.UInt32, System.UInt32)", {(void*)(uintptr_t)id.dword, (void*)(uintptr_t)i}, found) || !found.ptr) continue;
            auto* volume = (Object*)found.ptr;
            const std::string kind = play_hits::volume_kind(game::get(volume, "get_UserData"));
            if (kind == "-") continue;
            Object* shape = game::get(volume, "get_TransformedShape");
            const int type = value(shape, "get_ShapeType");
            Vec3 a, b;
            std::string where = "?";
            reframework::InvokeRet capsule;
            if (type == 3 && game::get_vec3(shape, "get_PosA", a) && game::get_vec3(shape, "get_PosB", b)) where = place(a) + " " + place(b) + text(" %.3f", game::get_number(shape, "get_Radius"));
            else if (type == 1 && game::get_vec3(shape, "get_Center", a)) where = place(a) + text(" %.3f", game::get_number(shape, "get_Radius"));
            else if (type == 4 && game::call(shape, "get_Capsule", capsule)) {  // via.Capsule: two places, 16 bytes each, and the radius
                float radius;
                memcpy(&a, capsule.bytes.data(), sizeof a); memcpy(&b, capsule.bytes.data() + 16, sizeof b); memcpy(&radius, capsule.bytes.data() + 32, 4);
                where = place(a) + " " + place(b) + text(" %.3f", radius);
            }
            volumes += text(" [%u.%u %s on %d shape %d %s]", id.dword, i, kind.c_str(), game::get_bool(volume, "get_Enabled", false), type, where.c_str());
            ++n;
        }
    }
    line("BODY", "%s %d%s", e.name.c_str(), n, volumes.c_str());
}

// All joints of the skeleton once, then now and then: says which volume belongs to which limb, and what else could be aimed at.
void write_skeleton(const Enemy& e) {
    Object* joints = game::get(game::get(game::get(e.controller, "get_GameObject"), "get_Transform"), "get_Joints");
    const int n = std::min(game::count(joints), 400);
    std::string all;
    for (int i = 0; i < n; ++i) {
        Object* joint = game::item(joints, i);
        Vec3 at;
        if (game::get_vec3(joint, "get_Position", at)) all += " " + game::get_text(joint, "get_Name") + "=" + text("%.2f,%.2f,%.2f", at.x, at.y, at.z);
    }
    line("SKELETON", "%s %d%s", e.name.c_str(), n, all.c_str());
}

// ---- what the sights point at --------------------------------------------------------------------------------

std::string owner_of(Object* collidable) { return play_hits::subject(game::get(collidable, "get_GameObject")); }

void write_aim() {
    if (!g_view.has_camera || !g_view.has_player) return;
    Object* cameras = game::singleton("app.ropeway.camera.CameraSystem");
    changed("SIGHT", "game", "aim " + play_hits::subject(game::get(cameras, "get_HitViewAimObject")) + " | character " + play_hits::subject(game::get(cameras, "get_HitViewCharacterObject")) + " | candidate " +
                                 play_hits::subject(game::get(g_view.condition, "get_HitCandidateObject")));
    const float length = std::hypot(g_view.look.x, g_view.look.y, g_view.look.z);
    if (length < 0.01f) return;
    const float reach = 60 / length;
    const Vec3 end{g_view.camera.x + g_view.look.x * reach, g_view.camera.y + g_view.look.y * reach, g_view.camera.z + g_view.look.z * reach};
    std::vector<rays::Hit> hits, wall;
    const bool ok = rays::cast(g_view.camera, end, rays::Filter::damage, true, hits);
    rays::cast(g_view.camera, end, rays::Filter::walls, false, wall);
    std::string all;
    for (size_t i = 0; i < std::min<size_t>(hits.size(), 12); ++i)
        all += text(" [%.2f %s %s]", hits[i].distance, owner_of(hits[i].collidable).c_str(), play_hits::volume_kind(game::get(hits[i].collidable, "get_UserData")).c_str());
    static bool empty = false;
    if (hits.empty() && empty && !g_view.aiming) return;
    empty = hits.empty();
    line("AIM", "hold %d cast %d wall %.2f%s", g_view.aiming, ok, wall.empty() ? -1.0f : wall[0].distance, all.c_str());
}

// ---- people, doors, items and other things -------------------------------------------------------------------

void write_person(const char* role, Object* condition) {
    Vec3 at, facing;
    Object* body = game::get(condition, "get_GameObject");
    if (!body || !game::position(body, at)) return;
    const float away = distance(at, g_view.player);
    if (away > 40) return;
    game::get_vec3(game::get(body, "get_Transform"), "get_AxisZ", facing);
    changed("N", std::string(role) + " " + game::get_text(body, "get_Name"), text("type %d at %s facing %.0f away %.1f %s health %d dead %d event %d", value(condition, "get_SurvivorType"), place(at).c_str(), heading(facing), away,
                                                                                   in_view({at.x, at.y + 1.4f, at.z}).c_str(), value(condition, "get_CurrentHitPoint"), game::get_bool(condition, "get_IsDead", false),
                                                                                   game::get_bool(condition, "get_IsEvent", false)));
}

void write_people() {
    Object* survivors = game::singleton("app.ropeway.SurvivorManager");
    write_person("npc", game::get(survivors, "get_Npc"));
    Object* actors = game::get(survivors, "get_ActorsForm");
    for (int i = 0, n = std::min(game::count(actors), 16); i < n; ++i) write_person("actor", game::item(actors, i));
}

// The name alone is not unique, the place is: things do not walk.
using Describe = std::function<std::string(Object* thing, const Vec3& at)>;
void write_things(const char* type, const char* component, const Describe& describe) {
    LARGE_INTEGER a, b, f;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&a);
    Object* found = game::all_of(component);
    const int n = std::min(game::count(found), 5000);
    for (int i = 0; i < n; ++i) {
        Object* thing = game::item(found, i);
        Object* body = game::get(thing, "get_GameObject");
        Vec3 at;
        if (!body || !game::position(body, at) || distance(at, g_view.player) > thing_range) continue;
        changed(type, game::get_text(body, "get_Name") + "@" + text("%.1f,%.1f,%.1f", at.x, at.y, at.z), describe(thing, at));
    }
    QueryPerformanceCounter(&b);
    changed("COUNT", type, std::to_string(n));
    const double ms = (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart;
    static std::map<std::string, double> worst;
    if (ms > worst[type] + 0.2) { worst[type] = ms; line("PERF", "search %s %.2f ms for %d", type, ms, n); }
}

std::string seen(const Vec3& at) {  // coarse, so that a still thing is not written again for every turn of the head
    const std::string view = in_view(at);
    const int angle = std::atoi(view.c_str() + 6);
    return std::string(view.ends_with("clear 1") && angle >= 0 && angle < 40 ? "in view" : "not in view");
}

void write_doors() {
    write_things("DOOR", "app.ropeway.gimmick.action.GimmickDoorBase", [](Object* d, const Vec3& at) {
        Vec3 facing, middle = at;
        game::get_vec3(game::get(game::get(d, "get_GameObject"), "get_Transform"), "get_AxisZ", facing);
        game::get_vec3(d, "get_Center", middle);
        return text("type %d middle %s facing %.0f locked %d key %d opened %d side %d peek %d touched %d enemy-locked %d %s", value(d, "get_MyDoorType"), place(middle).c_str(), heading(facing), game::get_bool(d, "get_IsLocked", false),
                    game::get_bool(d, "get_IsLockedByKey", false), game::get_bool(d, "get_IsOpened", false), value(d, "get_OpenedSide"), value(d, "get_PeekedRno"), game::get_bool(d, "get_IsContactingPl", false),
                    game::get_bool(d, "get_IsLockedForEnemy", false), seen({middle.x, middle.y + 0.3f, middle.z}).c_str());
    });
}
void write_items() {
    write_things("ITEM", "app.ropeway.gimmick.action.SetItem", [](Object* i, const Vec3& at) {
        Vec3 own = at;
        game::get_vec3(i, "get_Position", own);
        return text("item %d weapon %d count %d extra %d x %d map %d at %s drawn %d asleep %d %s", game::int_field(i, "Type", -1), game::int_field(i, "WeaponType", -1), game::int_field(i, "Count", -1),
                    game::int_field(i, "AdditionalItemId", -1), game::int_field(i, "AdditionalItemCount", -1), game::int_field(i, "Map", -1), place(own).c_str(), game::get_bool(game::get(i, "get_GameObject"), "get_Draw", false),
                    game::get_bool(i, "get_DisableInteract", false), seen({own.x, own.y + 0.1f, own.z}).c_str());
    });
}
void write_gimmicks() {
    write_things("THING", "app.ropeway.gimmick.action.GimmickBody", [](Object* g, const Vec3& at) {
        return game::type_name(g->get_type_definition()) + text(" class %d usable %d busy %d drawn %d %s", value(g, "get_Class"), game::get_bool(g, "get_Interactable", false), game::get_bool(g, "get_IsOccupied", false),
                                                                game::get_bool(game::get(g, "get_GameObject"), "get_Draw", false), seen({at.x, at.y + 0.5f, at.z}).c_str());
    });
}

// What the player could use right now.
void write_prompts() {
    static std::set<std::string> before;
    Object* list = game::object_field(game::singleton("app.ropeway.gimmick.action.InteractManager"), "_TrgWks_Activated");
    std::set<std::string> present;
    for (int i = 0, n = std::min(game::count(list), 32); i < n; ++i) {
        Object* trigger = game::object_field(game::item(list, i), "Tr");
        Object* owner = game::get(trigger, "get_Owner");
        Vec3 at;
        if (!trigger) continue;
        game::position(owner, at);
        present.insert(text("%s type %d at %s", game::get_text(owner, "get_Name").c_str(), value(trigger, "get_TriggerType"), place(at).c_str()) + " | " + game::get_text(trigger, "get_DisplayName"));
    }
    for (const std::string& p : present) if (!before.contains(p)) line("PROMPT", "+ %s", p.c_str());
    for (const std::string& p : before) if (!present.contains(p)) line("PROMPT", "- %s", p.c_str());
    before = present;
}

// The player's own map: what the game says they know about each door and place.
void write_map() {
    Object* map = game::singleton("app.ropeway.gamemastering.UIMapManager");
    Object* doors = game::get(map, "get_getDoorData");
    for (int i = 0, n = std::min(game::count(doors), 1000); i < n; ++i) {
        Object* d = game::item(doors, i);
        reframework::InvokeRet id;
        const std::string words = game::call(d, "get_MsgId", id) ? game::message(id.bytes.data()) : "";
        changed("MAPDOOR", text("%u", (unsigned)value(d, "get_Hash")), text("part %d state %d | %s", value(d, "get_MapId"), value(d, "get_State"), words.c_str()));
    }
    for (const char* kind : {"get_getMapData", "get_getGimmickData"}) {
        Object* places = game::get(map, kind);
        for (int i = 0, n = std::min(game::count(places), 1000); i < n; ++i) {
            Object* p = game::item(places, i);
            reframework::InvokeRet id;
            Vec3 at;
            game::get_vec3(p, "get_Position", at);
            const std::string words = game::call(p, "get_MsgId", id) ? game::message(id.bytes.data()) : "";
            changed("MAPPLACE", text("%s %u", kind + 7, (unsigned)value(p, "get_Hash")), text("part %d at %s | %s", value(p, "get_MapId"), place(at).c_str(), words.c_str()));
        }
    }
}

// ---- when -----------------------------------------------------------------------------------------------------

struct Task { const char* name; unsigned every_ms; void (*run)(); ULONGLONG next = 0; double worst = 0, sum = 0; int runs = 0; };

void write_enemies() { for (const Enemy& e : g_near) write_enemy(e); }
// One body a picture, the one that waits longest: many enemies must not make one picture late.
void write_bodies() {
    static std::map<std::string, ULONGLONG> body_at, bones_at;
    const ULONGLONG now = GetTickCount64();
    const Enemy* next = nullptr;
    for (const Enemy& e : g_near)
        if (e.away <= body_range && now - body_at[e.name] >= 100 && (!next || body_at[e.name] < body_at[next->name])) next = &e;
    if (!next) return;
    body_at[next->name] = now;
    write_body(*next);
    if (now - bones_at[next->name] >= 10000) { bones_at[next->name] = now; write_skeleton(*next); }
}

Task g_tasks[] = {{"player", 50, write_player}, {"state", 200, write_state},   {"walls", 0, write_walls},   {"find", 0, find_enemies},   {"enemies", 100, write_enemies}, {"bodies", 0, write_bodies}, {"aim", 50, write_aim},
                  {"prompts", 100, write_prompts}, {"people", 200, write_people}, {"doors", 1000, write_doors}, {"items", 2000, write_items}, {"things", 3000, write_gimmicks}, {"map", 5000, write_map},
                  {"flags", 0, play_story::read_flags}, {"rules", 200, play_story::write_rules}, {"story", 500, play_story::write_story}};
}  // namespace

void start(const std::wstring& directory) {
    wchar_t wanted[8]{};
    GetPrivateProfileStringW(L"log", L"play", L"1", wanted, 8, (directory + L"\\settings.ini").c_str());
    if (wanted[0] == L'0' || !play_file::open(directory + L"\\playlogs")) return;
    write_head();
    play_hits::start();
    play_story::start();
}

void on_frame() {
    if (!play_file::is_open()) return;
    static LARGE_INTEGER frequency{};
    if (!frequency.QuadPart) QueryPerformanceFrequency(&frequency);
    const auto ms = [](const LARGE_INTEGER& a, const LARGE_INTEGER& b) { return (b.QuadPart - a.QuadPart) * 1000.0 / frequency.QuadPart; };
    const ULONGLONG now = GetTickCount64();
    static ULONGLONG before = 0, report = now + 10000;
    if (before && now - before > 100) line("LATE", "picture took %llu ms", now - before);
    before = now;
    LARGE_INTEGER begin, at, after;
    QueryPerformanceCounter(&begin);
    look_around();
    for (Task& task : g_tasks) {
        if (!g_view.has_player && task.run != write_state && task.run != play_story::read_flags && task.run != play_story::write_story) continue;
        if (now < task.next) continue;
        QueryPerformanceCounter(&at);
        if (ms(begin, at) > 2.0 && task.every_ms > 100) continue;  // the slow tasks wait for a lighter picture
        task.next = now + task.every_ms;
        task.run();
        QueryPerformanceCounter(&after);
        const double took = ms(at, after);
        task.worst = std::max(task.worst, took); task.sum += took; ++task.runs;
    }
    if (now < report) return;
    report = now + 10000;
    std::string all;
    for (Task& task : g_tasks) {
        if (task.runs) all += text(" %s %.3f/%.2f", task.name, task.sum / task.runs, task.worst);
        task.worst = task.sum = 0; task.runs = 0;
    }
    line("PERF", "mean/worst ms:%s bytes %llu", all.c_str(), (unsigned long long)play_file::bytes());
}
}  // namespace re2a::play_log
