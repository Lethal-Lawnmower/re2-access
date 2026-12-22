// SPDX-License-Identifier: GPL-3.0-only
#include "enemies.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>

#include "game.h"
#include "log.h"
#include "rays.h"
#include "settings.h"
#include "speech.h"

namespace re2a::enemies {
using game::Object;
using game::Vec3;
namespace {
constexpr float kFar = 25, kHeard = 4;           // metres: in view up to here; without a look only this near
constexpr float kInPicture = 0.77f;              // cosine of 40 degrees off the middle
constexpr float kLow = 0.6f, kWalked = 0.25f;     // a chest this near the floor lies there; one that crawls gets on
constexpr float kStands = 0.95f, kDown = 0.5f, kRises = 0.75f;    // height of the chest; in the play logs about 1.35 standing, 0.2 to 0.5 down
constexpr uint32_t kBounces = 1800;  // one that is shot bounces while it falls (test 20); getting up came about 5 s after the fall
constexpr uint32_t kRemember = 4000;             // ms behind a wall

struct Enemy { Vec3 chest, walked_from; const Object* body = nullptr; uint32_t seen_at = 0, walked_at = 0, lay_since = 0, low_at = 0; float height = 1; bool pipe = false, seen = false, here = false, dead = false, stood = false, lay = false, tall = false; float angle = 180, away = 0; };
std::map<Object*, Enemy> g_enemies;  // only to tell them apart: the game may have removed one since, so they are never asked anything
uint32_t g_next = 0;
bool g_was_aiming = false;
Vec3 g_eye, g_look;                  // of this picture
uint32_t g_looked_at = 0;
std::optional<Change> g_fall, g_rise;
uint32_t g_hushed = 0;

float apart(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z); }

bool joint_of(Object* body, const wchar_t* which, Vec3& at) {
    static std::map<std::wstring, Object*> names;
    Object*& name = names[which];
    if (!name && (name = reframework::API::get()->create_managed_string(which))) name->add_ref();
    reframework::InvokeRet joint;
    return name && game::call(game::get(body, "get_Transform"), "getJointByName", {name}, joint) && joint.ptr && game::get_vec3((Object*)joint.ptr, "get_Position", at);
}

// Enemies come with two sets of bone names (game files and test 29: with only the first set the heartbeat stayed silent for the others).
// Those further back in a list stand in where the first are missing.
using Names = std::initializer_list<const wchar_t*>;
constexpr const wchar_t* kHuman = L"spine_2";
const Names kHeadBones{L"head", L"Head", L"Neck"}, kChestBones{kHuman, L"Chest", L"Stomach", L"COG"},
    kLeftBones{L"l_leg_tibia", L"L_Shin"}, kRightBones{L"r_leg_tibia", L"R_Shin"};
bool bone_of(Object* body, const Names& names, Vec3& at) {
    return std::any_of(names.begin(), names.end(), [&](const wchar_t* name) { return joint_of(body, name, at); });
}

// Not an enemy, but there to be shot at: the gas pipe of the tunnel. It hangs whole, so its middle counts.
constexpr const char* kPipe = "app.ropeway.gimmick.action.GimmickGasPipe";
Object* pipe() {  // as long as it is whole
    Object* all = game::all_of(kPipe);
    for (int i = 0, n = std::min(game::count(all), 8); i < n; ++i) {
        Object* one = game::item(all, i);
        const auto* gone = one ? one->get_field<bool>("isblasted") : nullptr;
        if (gone && !*gone) return one;
    }
    return nullptr;
}

bool chest_of(Object* body, Vec3& at) {
    if (game::component(body, kPipe)) return game::position(body, at);
    if (bone_of(body, kChestBones, at)) return true;
    if (!game::position(body, at)) return false;
    at.y += 1;
    return true;
}

// The body the sights touch before they touch a wall. Only compared.
const Object* touched(const Vec3& eye, const Vec3& look) {
    const Vec3 end{eye.x + look.x * 40, eye.y + look.y * 40, eye.z + look.z * 40};
    std::vector<rays::Hit> bodies, wall;
    if (!rays::cast(eye, end, rays::Filter::damage, false, bodies) || bodies.empty() || !rays::cast(eye, end, rays::Filter::walls, false, wall)) return nullptr;
    if (!wall.empty() && wall[0].distance < bodies[0].distance) return nullptr;
    return game::get(bodies[0].collidable, "get_GameObject");
}
}  // namespace

namespace {
// The man in the orphanage finds the child with the lamp in his hand, so what decides is which way he is turned. Everybody sees that.
constexpr const char* kSearcher = "app.ropeway.enemy.em9000.Em9000Think";
constexpr float kTowards = 40, kAway = 75, kSearchHeard = 15;  // degrees, metres
int g_turned = 0;                    // last said: 1 towards the player, 2 away
uint32_t g_turned_at = 0, g_turning_since = 0;
Object* searcher_body() {
    Object* all = game::all_of(kSearcher);
    return game::count(all) ? game::get(game::item(all, 0), "get_GameObject") : nullptr;
}
void watch_searcher(Object* body, const Vec3& at, const nav::Spot& feet, bool seen, uint32_t now) {
    Vec3 front;
    if (!seen || apart(at, {feet.x, at.y, feet.z}) > kSearchHeard || !game::get_vec3(game::get(body, "get_Transform"), "get_AxisZ", front)) { g_turning_since = 0; return; }
    const float x = feet.x - at.x, z = feet.z - at.z, flat = std::hypot(x, z) * std::hypot(front.x, front.z);
    if (flat < 0.01f) return;
    const float off = std::acos(std::clamp((x * front.x + z * front.z) / flat, -1.0f, 1.0f)) * 57.29578f;
    const int turned = off < kTowards ? 1 : off > kAway ? 2 : 0;
    if (!turned || turned == g_turned) { g_turning_since = 0; return; }
    if (!g_turning_since) g_turning_since = now;
    if (now - g_turning_since < 200 || now - g_turned_at < 900) return;
    g_turned = turned, g_turned_at = now, g_turning_since = 0;
    speech::say(turned == 1 ? "Turned towards you" : "Turned away", turned == 1);
    log_write("searcher: %s, %.0f degrees, %.0f metres", turned == 1 ? "towards" : "away", off, std::hypot(x, z));
}
}  // namespace

void forget() { g_turned = 0; g_enemies.clear(); g_fall.reset(), g_rise.reset(); }

std::optional<Change> take_fall() { return std::exchange(g_fall, std::nullopt); }
std::optional<Change> take_rise() { return std::exchange(g_rise, std::nullopt); }

namespace {
// From the sights to a place, degrees, right and up positive. Yaw grows to the left in this game. Sideways degrees shrink
// when looking steeply up or down.
struct Way { float right, up, away; };
Way way_to(const Vec3& at) {
    const float yaw = std::atan2(g_look.x, g_look.z), pitch = std::asin(std::clamp(g_look.y, -1.0f, 1.0f));
    const Vec3 to{at.x - g_eye.x, at.y - g_eye.y, at.z - g_eye.z};
    const float flat = std::hypot(to.x, to.z), away = std::max(0.05f, std::hypot(to.x, to.y, to.z));
    return {std::remainder(yaw - std::atan2(to.x, to.z), 6.2831853f) * 57.29578f * flat / away, (std::atan2(to.y, flat) - pitch) * 57.29578f, away};
}
// Degrees from the sights to the line between two places in the picture.
float beside(const Way& a, const Way& b) {
    const float x = b.right - a.right, y = b.up - a.up, length = x * x + y * y;
    const float part = length > 0 ? std::clamp(-(a.right * x + a.up * y) / length, 0.0f, 1.0f) : 0;
    return std::hypot(a.right + part * x, a.up + part * y);
}
// The body of an enemy that is still in the game's list: what was remembered may be gone since the last search.
Object* body_of(const void* enemy) {
    Object* list = game::get(game::singleton("app.ropeway.EnemyManager"), "get_ActiveEnemyList");
    for (int i = 0, n = std::min(game::count(list), 64); i < n; ++i) if (Object* object = game::item(list, i); object && object == enemy) return game::get(object, "get_GameObject");
    if (const auto known = g_enemies.find((Object*)enemy); known != g_enemies.end() && known->second.pipe)
        if (Object* object = pipe(); object == enemy) return game::get(object, "get_GameObject");
    return nullptr;
}
}  // namespace

void hush(uint32_t now) { g_hushed = now; }

std::vector<aim_feel::Target> sights(uint32_t now) {
    std::vector<aim_feel::Target> found;
    if (!g_was_aiming || now - g_looked_at > 100) return found;
    const bool floor = settings::get(settings::EnemyOnFloor);
    const Object* hit = touched(g_eye, g_look);
    for (const auto& [object, e] : g_enemies) {
        if (!e.here || e.dead || !e.seen || now - e.seen_at > 500 || (!floor && e.tall && e.height < kLow && now - e.walked_at > 1000)) continue;
        Object* body = body_of(object);
        Vec3 chest, head, leg;
        if (!body || !chest_of(body, chest)) continue;
        // Its outline is lines along its bones with some flesh around them: so it fits any size, also lying or on all fours.
        const Way middle = way_to(chest);
        const bool has_head = bone_of(body, kHeadBones, head);
        const float thick = has_head ? std::clamp(0.5f * apart(head, chest), 0.12f, 0.4f) : 0.25f, half = std::atan(thick / middle.away) * 57.29578f;
        float off = has_head ? beside(middle, way_to(head)) : std::hypot(middle.right, middle.up);
        for (const Names* side : {&kLeftBones, &kRightBones}) if (bone_of(body, *side, leg)) off = std::min(off, beside(middle, way_to(leg)) + 0.3f * half);  // legs are thinner
        found.push_back({object, middle.right, middle.up, std::max(0.0f, off - half), half, hit && hit == body});
    }
    return found;
}

std::optional<heartbeat::Aim> aim(const aim_feel::Target& enemy, int part) {
    Object* body = body_of(enemy.id);
    if (!body) return {};
    struct Part { const Names& bones; float up, size; };  // size: of the volume that can be hit, metres
    static const Part kHead{kHeadBones, 0.08f, 0.14f}, kChest{kChestBones, 0, 0.19f}, kLeft{kLeftBones, 0, 0.11f}, kRight{kRightBones, 0, 0.11f};
    const bool whole = game::component(body, kPipe) != nullptr;
    const auto look_for = [&](const Part& p) -> std::optional<heartbeat::Aim> {
        Vec3 at;
        if (whole ? !game::position(body, at) : !bone_of(body, p.bones, at)) return {};
        at.y += p.up;
        const Way way = way_to(at);
        std::vector<rays::Hit> hits;
        if (way.away < 0.2f || !rays::cast(g_eye, at, rays::Filter::walls, false, hits) || (!hits.empty() && hits[0].distance < way.away - 0.3f)) return {};
        return heartbeat::Aim{way.right, way.up, std::atan(p.size / way.away) * 57.29578f, enemy.hit};
    };
    const auto legs = [&]() -> std::optional<heartbeat::Aim> {
        const auto a = look_for(kLeft), b = look_for(kRight);
        if (!a || !b) return a ? a : b;
        return std::hypot(a->right, a->up) < std::hypot(b->right, b->up) ? a : b;
    };
    const auto head = [&] { return look_for(kHead); };
    const auto chest = [&] { return look_for(kChest); };
    std::optional<heartbeat::Aim> found;
    switch (part) {
    case settings::Head: (found = head()) || (found = chest()) || (found = legs()); break;
    case settings::Legs: (found = legs()) || (found = chest()) || (found = head()); break;
    default: (found = chest()) || (found = head()) || (found = legs()); break;
    }
    return found;
}

std::optional<Beep> on_frame(const nav::Spot& feet, bool aiming, uint32_t now) {
    Vec3 eye, look;
    Object* cameras = game::singleton("app.ropeway.camera.CameraSystem");
    if (!game::get_vec3(cameras, "get_CameraPosition", eye) || !game::get_vec3(cameras, "get_CameraDirection", look)) return {};
    const float length = std::hypot(look.x, look.y, look.z);
    if (length < 0.01f) return {};
    look = {look.x / length, look.y / length, look.z / length};
    const bool raised = aiming && !g_was_aiming;
    g_was_aiming = aiming;
    g_eye = eye, g_look = look, g_looked_at = now;
    if (raised) g_next = now + 100;  // at once, unless something else leads the aim

    static uint32_t look_at = 0;
    if (static_cast<int32_t>(now - look_at) >= 0 || raised) {
        look_at = now + 50;
        for (auto& [object, e] : g_enemies) e.here = false;
        Object* list = game::get(game::singleton("app.ropeway.EnemyManager"), "get_ActiveEnemyList");
        static uint32_t pipe_at = 0;
        static bool pipe_near = false;
        if (static_cast<int32_t>(now - pipe_at) >= 0 || pipe_near) pipe_at = now + 2000, pipe_near = pipe() != nullptr;
        static uint32_t searcher_at = 0;
        static bool searcher_near = false;
        if (static_cast<int32_t>(now - searcher_at) >= 0) searcher_at = now + 2000, searcher_near = searcher_body() != nullptr;
        Object* searcher = searcher_near ? searcher_body() : nullptr;
        bool searcher_listed = false;
        const int in_list = std::min(game::count(list), 64);
        for (int i = pipe_near ? -1 : 0, n = in_list + (searcher != nullptr); i < n; ++i) {
            if (i == in_list && searcher_listed) break;
            // He is asked for by himself in case the game does not count him among its active enemies.
            Object* object = i < 0 ? pipe() : i == in_list ? game::component(searcher, kSearcher) : game::item(list, i);
            Object* body = game::get(object, "get_GameObject");
            Vec3 root, at;
            if (!body || !game::position(body, root) || apart(root, {feet.x, feet.y, feet.z}) > kFar || !chest_of(body, at)) continue;
            if (searcher && body == searcher) searcher_listed = true;
            Enemy& e = g_enemies[object];
            if (!e.body || apart(root, e.walked_from) > kWalked) e.walked_from = root, e.walked_at = now;
            e.pipe = i < 0;
            e.here = true, e.chest = at, e.body = body, e.height = i < 0 ? 1 : at.y - root.y;
            if (Vec3 spine; !e.tall) e.tall = e.height > kStands || joint_of(body, kHuman, spine);  // only for these does low mean lying
            e.away = apart(at, {feet.x, feet.y + 1.2f, feet.z});
            e.dead = game::get_bool(game::get(object, "get_HitPoint"), "get_IsDead", false);
            const Vec3 to{at.x - eye.x, at.y - eye.y, at.z - eye.z};
            const float far_off = std::hypot(to.x, to.y, to.z), cosine = far_off > 0.01f ? (to.x * look.x + to.y * look.y + to.z * look.z) / far_off : 1;
            e.angle = std::acos(std::clamp(cosine, -1.0f, 1.0f)) * 57.29578f;
            std::vector<rays::Hit> hits;
            const bool may_see = cosine > kInPicture;
            if ((may_see || e.seen || e.away < kHeard) && rays::cast(eye, at, rays::Filter::walls, false, hits) && (hits.empty() || hits[0].distance > far_off - 0.4f)) {
                if (!e.seen) log_write("enemy: first noticed, %.0f metres", e.away);
                e.seen = true, e.seen_at = now;
            }
            if (searcher && body == searcher) watch_searcher(body, at, feet, e.seen && now - e.seen_at < 1500, now);
            const auto changed = [&](std::optional<Change>& what, const char* word) {
                if (!e.seen || now - e.seen_at > 1500) return;
                const Change change{e.away, std::remainder(std::atan2(look.x, look.z) - std::atan2(to.x, to.z), 6.2831853f) * 57.29578f};
                if (!what || change.away < what->away) what = change;
                log_write("enemy: %s, %.0f metres", word, e.away);
            };
            if (e.height < kDown) {
                if (e.stood) changed(g_fall, "down");  // not those that lie there from the start
                if (!e.lay) e.lay_since = now;
                e.stood = false, e.lay = true, e.low_at = now;
            } else if (e.lay && e.height > kRises && now - e.lay_since > kBounces) {
                if (e.tall) changed(g_rise, "getting up");
                e.lay = false;
            }
            if (e.height > kStands && now - e.low_at > 800) e.stood = true;
        }
        std::erase_if(g_enemies, [](const auto& e) { return !e.second.here; });
    }
    if (static_cast<int32_t>(now - g_next) < 0 || (aiming && now - g_hushed < 200)) return {};

    // While aiming the one nearest to the sights, otherwise the one nearest to the player.
    const bool floor = settings::get(settings::EnemyOnFloor);
    const Enemy* chosen = nullptr;
    for (const auto& [object, e] : g_enemies) {
        if (!floor && e.tall && e.height < kLow && now - e.walked_at > 1000) continue;  // the user's choice in the options
        if (e.dead || !e.seen || now - e.seen_at > kRemember || (e.pipe && !aiming)) continue;
        if (!chosen || (aiming ? e.angle < chosen->angle : e.away < chosen->away)) chosen = &e;
    }
    if (!chosen) return {};
    uint32_t pause;
    if (!aiming) pause = 500 + static_cast<uint32_t>(500 * std::clamp((chosen->away - 2) / 13, 0.0f, 1.0f));
    else pause = 180 + static_cast<uint32_t>(320 * std::clamp(chosen->angle / 60, 0.0f, 1.0f));
    g_next = now + pause;
    return Beep{{chosen->chest.x, chosen->chest.y, chosen->chest.z}, pause};
}
}  // namespace re2a::enemies
