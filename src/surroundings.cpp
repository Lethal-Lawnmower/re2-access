// SPDX-License-Identifier: GPL-3.0-only
#include "surroundings.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

#include "game.h"
#include "log.h"
#include "puzzle_words.h"
#include "rays.h"

namespace re2a::surroundings {
using game::Object;
using game::Vec3;
using nav::Group;
namespace {
constexpr float kFar = 25;        // as far as small things can be told apart
constexpr float kSmall = 12;      // documents and figures
constexpr float kNearIcon = 6;    // the game marks things to use only close by
constexpr float kSight = 0.77f;   // cosine of 40 degrees off the middle of the picture
constexpr int kRays = 4;          // a picture

struct Thing { Group group; std::string name; Vec3 at; bool seen = false, here = false, tried = false, ladder = false; };
std::map<std::string, Thing> g_things;

float apart(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z); }

void note(Group group, const std::string& fixed, const std::string& name, const Vec3& at, const Vec3& root, bool ladder = false) {
    if (name.empty() || std::abs(at.x) + std::abs(at.y) + std::abs(at.z) < 0.01f) return;  // without a place of its own
    char id[200];
    snprintf(id, sizeof id, "%d %s@%.0f,%.0f,%.0f", static_cast<int>(group), fixed.c_str(), root.x, root.y, root.z);  // the middle of a door moves when it opens, its root does not
    Thing& t = g_things[id];
    t.group = group, t.name = name, t.at = at, t.here = true, t.ladder = ladder;
}

std::string item_name(Object* item) {
    Object* manager = game::singleton("app.ropeway.gamemastering.ItemManager");
    const int id = game::int_field(item, "Type", 0), weapon = game::int_field(item, "WeaponType", -1);
    reframework::InvokeRet out;
    if (id > 0 && game::call(manager, "getItemName", {(void*)(intptr_t)id}, out)) return game::spoken(game::to_text((Object*)out.ptr));
    if (weapon > 0 && game::call(manager, "getWeaponName", {(void*)(intptr_t)weapon, (void*)0}, out)) return game::spoken(game::to_text((Object*)out.ptr));
    return {};
}

void find_items() {
    Object* all = game::all_of("app.ropeway.gimmick.action.SetItem");
    for (int i = 0, n = std::min(game::count(all), 2000); i < n; ++i) {
        Object* item = game::item(all, i);
        Object* body = game::get(item, "get_GameObject");
        Vec3 at;
        if (!body || !game::get_bool(body, "get_Draw", false) || game::get_bool(item, "get_DisableInteract", false)) continue;
        if (!game::get_vec3(item, "get_Position", at) && !game::position(body, at)) continue;
        const std::string name = item_name(item);
        note(Group::Items, game::get_text(body, "get_Name"), name.empty() ? "Item" : name, at, at);
    }
}

void find_doors(const nav::Spot& feet, bool pushing) {
    Object* all = game::all_of("app.ropeway.gimmick.action.GimmickDoorBase");
    for (int i = 0, n = std::min(game::count(all), 500); i < n; ++i) {
        Object* door = game::item(all, i);
        Object* body = game::get(door, "get_GameObject");
        Vec3 at, root;
        if (!body || !game::get_bool(body, "get_Draw", false) || !game::get_vec3(door, "get_Center", at) || !game::position(body, root)) continue;
        note(Group::Doors, game::get_text(body, "get_Name"), "Door", at, root);
        // Whether a door is locked is only known after trying it.
        char id[200];
        snprintf(id, sizeof id, "%d %s@%.0f,%.0f,%.0f", static_cast<int>(Group::Doors), game::get_text(body, "get_Name").c_str(), root.x, root.y, root.z);
        if (const auto t = g_things.find(id); t != g_things.end()) {
            // The game's own sign of contact stayed off in front of a locked door (test 13), so walking against it counts too.
            t->second.tried |= game::get_bool(door, "get_IsContactingPl", false) || (pushing && apart(at, {feet.x, feet.y, feet.z}) < 0.8f);
            if (t->second.tried && game::get_bool(door, "get_IsLocked", false)) t->second.name = "Locked door";
        }
    }
}

// What a thing is, where its fixed name says so beyond doubt.
std::string word_for(const std::string& fixed) {
    struct Word { const char* part; const char* word; };
    for (const Word& w : {Word{"TypeWriter", "Typewriter"}, {"Typewriter", "Typewriter"}, {"ItemBox", "Item box"}, {"ItemLocker", "Item box"}, {"Ladder", "Ladder"}, {"Elevator", "Lift"}, {"Locker", "Locker"}, {"Drawer", "Drawer"},
                          {"Switch", "Switch"}, {"Lever", "Lever"}, {"File", "Document"}, {"DialLock", "Dial lock"}, {"Door", "Door"}, {"Window", "Window"}, {"PlugPlace", "Socket"}, {"MoveShelf", "Shelf"}, {"RickerShelf", "Shelf"}, {"NotePc", "Laptop"}, {"Shutter", "Shutter"}})
        if (fixed.find(w.part) != std::string::npos) return w.word;
    return "Object";
}

// The name the game's own map gives a device, such as "Fuse Box".
std::string map_name(Object* owner, Object* body) {
    Object* messenger = game::component(owner, "app.ropeway.gimmick.GimmickIconMessenger");
    if (!messenger && body != owner) messenger = game::component(body, "app.ropeway.gimmick.GimmickIconMessenger");
    const std::string key = game::to_text(game::object_field(messenger, "GimmickDispKey"));
    // This one is the name of a person lying there, which is not for the mod to tell beforehand.
    if (key.empty() || key == "Mes_Sys_MapGimmick_JanitorRoomBed") return {};
    // The numbered ones are doors and say which key they need; the map shows that only after the door was tried.
    if (const std::string last = key.substr(key.find_last_of('_') + 1); !last.empty() && last[0] >= '0' && last[0] <= '9') return {};
    static std::map<std::string, std::string> known;  // one entry a key of the game
    if (const auto at = known.find(key); at != known.end()) return at->second;
    std::string name = message_named(key);
    if (name.find("#Rejected#") != std::string::npos) name.clear();  // left unused by the makers
    name = game::spoken(name);
    log_write("surroundings: map name %s = %s", key.c_str(), name.c_str());
    return known[key] = name;
}

// What can be seen of a device beside its name. Which of several things is in it stays unsaid: the game shows no name for it.
std::string look_of(Object* owner, Object* body) {
    const auto part = [&](const char* type) {
        Object* found = game::component(body, type);
        return found || body == owner ? found : game::component(owner, type);
    };
    if (Object* toggle = part("app.ropeway.gimmick.action.GimmickToggleSwitch")) {
        reframework::InvokeRet on;
        return game::call(toggle, "get_IsToggle", on) ? on.byte ? "on" : "off" : "";
    }
    if (Object* socket = part("app.ropeway.gimmick.action.GimmickPlugPlaceControl")) {
        const int plug = game::int_field(game::object_field(socket, "_SaveData"), "nowPlug", -1);
        return plug < 0 ? "" : plug ? "plug in it" : "empty";
    }
    if (Object* statue = part("app.ropeway.gimmick.action.GimmickGoddessStatue")) {
        int medallions = 0;
        return game::get_int(statue, "countMedal", medallions) && medallions >= 0 && medallions <= 3 ? std::to_string(medallions) + " of 3 medallions in it" : "";
    }
    if (Object* box = part("app.ropeway.gimmick.action.GimmickClockGearControl")) {
        static constexpr const char* kGears[] = {"empty", "small gear", "large gear", "small gear", "large gear"};  // GearPattern
        Object* gears = game::object_field(box, "_SaveData");
        const int top = game::int_field(gears, "nowTop", -1), bottom = game::int_field(gears, "nowBottom", -1);
        if (top >= 0 && top < 5 && bottom >= 0 && bottom < 5) return std::string("upper axle ") + kGears[top] + ", lower axle " + kGears[bottom];
    }
    return {};
}
std::string with(const std::string& name, const std::string& more) { return more.empty() ? name : name + ", " + more; }

std::string device_name(const std::string& fixed, Object* owner, Object* body) {
    const std::string name = map_name(owner, body);
    return name.empty() ? word_for(fixed) : name;
}

std::string place_of(const std::string& fixed, const Vec3& at) {
    char id[200];
    snprintf(id, sizeof id, "%s@%.0f,%.0f,%.0f", fixed.c_str(), at.x, at.y, at.z);
    return id;
}

// How the signs on the screen want their button pressed, by the thing they belong to.
const std::map<std::string, std::string>& prompts() {
    static std::map<std::string, std::string> shown;
    static ULONGLONG next = 0;
    const ULONGLONG now = GetTickCount64();
    if (now < next) return shown;
    next = now + 250;
    shown.clear();
    Object* all = game::all_of("app.ropeway.gui.FloatIconBehavior");
    for (int i = 0, n = std::min(game::count(all), 64); i < n; ++i) {
        Object* icon = game::item(all, i);
        Object* thing = game::get(icon, "get_ParentObject");
        int type = 0;
        Vec3 at;
        if (!thing || !game::get_bool(icon, "get_IsDraw", false) || !game::get_int(icon, "get_ButtonTypeValue", type) || !game::position(thing, at)) continue;
        const puzzle_words::Prompt prompt = puzzle_words::prompt_of(type);
        if (prompt.icon.empty()) continue;
        if (const std::string words = puzzle_words::prompt_words(prompt, game::spoken("<ICON " + prompt.icon + ">")); !words.empty())
            shown[place_of(game::get_text(thing, "get_Name"), at)] = words;
    }
    return shown;
}

// Both ends of every ladder. Many are part of the level and have no picture of their own, so the general search leaves them out.
void find_ladders() {
    Object* all = game::all_of("app.ropeway.gimmick.action.GimmickLadder");
    for (int i = 0, n = std::min(game::count(all), 100); i < n; ++i) {
        Object* ladder = game::item(all, i);
        if (!ladder) continue;
        const std::string fixed = game::get_text(game::get(ladder, "get_GameObject"), "get_Name");
        const bool usable = game::get_bool(ladder, "checkUsable", false);
        static std::map<std::string, bool> told;
        if (const auto [at, made] = told.try_emplace(fixed, usable); made || at->second != usable) at->second = usable, log_write("surroundings: ladder %s %s", fixed.c_str(), usable ? "usable" : "not usable now");
        if (!usable) continue;  // such as one that is still pulled up
        for (const bool up : {true, false}) {
            Object* end = game::object_field(ladder, up ? "_PosLow" : "_PosHigh");
            Vec3 at;
            if (end && game::position(end, at)) note(Group::Objects, fixed + (up ? " low" : " high"), up ? "Ladder up" : "Ladder down", at, at, true);
        }
    }
}

// Little figures to break. Nothing on the screen marks them, so they are noted only once they were in view, like all the rest.
void find_figures() {
    Object* all = game::all_of("app.ropeway.gimmick.action.GimmickRaccoonFigure");
    for (int i = 0, n = std::min(game::count(all), 50); i < n; ++i) {
        Object* figure = game::item(all, i);
        Object* body = game::get(figure, "get_GameObject");
        Vec3 at;
        if (!body || !game::get_bool(body, "get_Draw", false) || game::get_bool(figure, "get_IsBroken", true) || !game::position(body, at)) continue;
        note(Group::Collectibles, game::get_text(body, "get_Name"), "Raccoon Figure", at, at);
    }
}

// Most devices are two things: "X_control" with the trigger, which stands at 0, 0, 0, and "X_gimmick", the one to be seen.
std::map<std::string, Vec3> g_bodies;
void find_bodies() {
    g_bodies.clear();
    Object* all = game::all_of("app.ropeway.gimmick.action.GimmickBody");
    for (int i = 0, n = std::min(game::count(all), 2000); i < n; ++i) {
        Object* body = game::get(game::item(all, i), "get_GameObject");
        // The game stops drawing what is far off, so for the two landmarks it does not matter.
        const std::string name = game::get_text(body, "get_Name");
        if (Vec3 at; body && (game::get_bool(body, "get_Draw", false) || name.find("Typewriter") == 0 || name.find("ItemLocker") == 0) && game::position(body, at)) g_bodies[name] = at;
    }
}
const Vec3* seen_body(std::string fixed) {
    const size_t at = fixed.find("_control");
    if (at == std::string::npos) return nullptr;
    const auto body = g_bodies.find(fixed.replace(at, 8, "_gimmick"));
    return body == g_bodies.end() ? nullptr : &body->second;
}
bool at_origin(const Vec3& v) { return std::abs(v.x) + std::abs(v.y) + std::abs(v.z) < 0.01f; }

// Typewriters and item boxes are of use all through the game, so they count from afar and whether or not they can be used now.
bool landmark(const std::string& name) {
    std::string low = name;  // the game writes "Item Box" on its map, the mod "Item box"
    std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return low == "typewriter" || low == "item box";
}

// Would the game show its sign at this trigger? Not the same as "active", which is only true while the player touches it.
bool offers(Object* trigger, const std::string& fixed) {
    reframework::InvokeRet valid;
    const bool asked = game::call(trigger, "checkValid", {(void*)1}, valid), yes = asked && valid.byte;
    static std::map<std::string, int> told;
    const int state = asked ? yes : 2;
    if (const auto was = told.find(fixed); was == told.end() || was->second != state) told[fixed] = state, log_write("surroundings: %s %s", fixed.c_str(), state == 2 ? "cannot be asked" : yes ? "offers itself" : "offers nothing");
    return yes;
}

void find_objects() {
    find_bodies();
    find_ladders();
    find_figures();
    constexpr int key = 1, use_item = 3;  // Trigger.TriggerBootType
    Object* all = game::all_of("app.ropeway.gimmick.action.InteractBehavior");
    for (int i = 0, n = std::min(game::count(all), 3000); i < n; ++i) {
        Object* triggers = game::object_field(game::object_field(game::item(all, i), "MyInteract"), "Triggers");
        for (int t = 0, m = std::min(game::count(triggers), 12); t < m; ++t) {
            Object* trigger = game::item(triggers, t);
            int type = -1;
            if (!trigger || !game::get_int(trigger, "get_TriggerType", type) || (type != key && type != use_item)) continue;
            if (!game::get_bool(trigger, "get_IsEnabled", false)) continue;
            Object* owner = game::get(trigger, "get_Owner");
            Object* body = game::get(trigger, "get_ActionObject");
            if (!owner) continue;
            if (!body) body = owner;
            const std::string fixed = game::get_text(owner, "get_Name");
            if (fixed.find("Door") != std::string::npos || fixed.find("Window") != std::string::npos || game::component(body, "app.ropeway.gimmick.action.SetItem") || game::component(body, "app.ropeway.gimmick.action.GimmickDoorBase") || game::component(body, "app.ropeway.gimmick.action.GimmickLadder")) continue;
            if (fixed.find("File") != std::string::npos) {  // a document to read; its paper may belong to the level
                if (Vec3 at; game::position(body, at)) note(Group::Collectibles, fixed, "Document", at, at);
                break;
            }
            const Vec3* drawn = seen_body(fixed);
            // Without a picture it is an invisible trigger, such as the one that starts a scene at a door.
            if (!drawn && !game::component(body, "via.render.Mesh") && !game::component(owner, "via.render.Mesh")) {
                static std::set<std::string> told;
                if (told.insert(fixed).second) log_write("surroundings: %s has no picture, left out", fixed.c_str());
                break;
            }
            Vec3 at;
            if (drawn) at = *drawn;
            else if (!game::position(body, at) || at_origin(at)) break;
            const std::string name = device_name(fixed, owner, body);
            if (!landmark(name) && !offers(trigger, fixed)) continue;
            note(Group::Objects, fixed, with(name, look_of(owner, body)), at, at);
            break;
        }
    }
}

// Looks at things not seen yet that stand in the picture, a few each time.
void look(const Vec3& eye, const Vec3& ahead) {
    static std::string last;
    const float length = std::hypot(ahead.x, ahead.y, ahead.z);
    if (length < 0.01f || g_things.empty()) return;
    auto at = g_things.upper_bound(last);
    int rays = 0;
    for (size_t i = 0; i < g_things.size() && rays < kRays; ++i) {
        if (at == g_things.end()) at = g_things.begin();
        last = at->first;
        Thing& t = (at++)->second;
        if (t.seen || !t.here) continue;
        const Vec3 to{t.at.x - eye.x, t.at.y + 0.1f - eye.y, t.at.z - eye.z};
        const float away = std::hypot(to.x, to.y, to.z);
        if (away > (t.group == Group::Objects ? landmark(t.name) ? kFar : kNearIcon + 3 : t.group == Group::Collectibles ? kSmall : kFar) || away < 0.01f) continue;
        if ((to.x * ahead.x + to.y * ahead.y + to.z * ahead.z) / (away * length) < kSight) continue;
        std::vector<rays::Hit> hits;
        ++rays;
        if (!rays::cast(eye, {t.at.x, t.at.y + 0.1f, t.at.z}, rays::Filter::walls, false, hits)) continue;
        t.seen = hits.empty() || hits[0].distance > away - 0.4f;
        // A typewriter stands behind things on a desk (test 23: never noticed). Its place is in view when the air above it is.
        if (!t.seen && landmark(t.name) && rays::cast(eye, {t.at.x, t.at.y + 1.0f, t.at.z}, rays::Filter::walls, false, hits)) t.seen = hits.empty() || hits[0].distance > away - 0.4f;
        if (t.seen) log_write("seen: %s, %s", t.name.c_str(), last.c_str());
    }
}
}  // namespace

void on_frame(const nav::Spot& feet, bool pushing) {
    static ULONGLONG next = 0;
    static int turn = 0;
    const ULONGLONG now = GetTickCount64();
    if (now >= next) {
        next = now + 400;
        constexpr Group kinds[] = {Group::Items, Group::Doors, Group::Objects};
        const Group group = kinds[turn];
        turn = (turn + 1) % 3;
        const auto searched = [&](const Thing& t) { return t.group == group || (group == Group::Objects && t.group == Group::Collectibles); };
        for (auto& [id, t] : g_things) if (searched(t)) t.here = false;
        if (group == Group::Items) find_items(); else if (group == Group::Doors) find_doors(feet, pushing); else find_objects();
        // Gone although the player stands near: taken or used up. Far away it may only be unloaded.
        std::erase_if(g_things, [&](const auto& t) { return searched(t.second) && !t.second.here && (!t.second.seen || apart(t.second.at, {feet.x, feet.y, feet.z}) < 8); });
        if (const ULONGLONG ms = GetTickCount64() - now; ms > 8) log_write("surroundings: search %d took %d ms", turn, (int)ms);
    }
    Vec3 eye, ahead;
    Object* cameras = game::singleton("app.ropeway.camera.CameraSystem");
    if (game::get_vec3(cameras, "get_CameraPosition", eye) && game::get_vec3(cameras, "get_CameraDirection", ahead)) look(eye, ahead);
}

bool item_at(const nav::Spot& at) {
    for (const auto& [id, t] : g_things) if (t.group == Group::Items && t.here && std::hypot(t.at.x - at.x, t.at.z - at.z) < 1 && std::abs(t.at.y - at.y) < 2.2f) return true;
    return false;
}

std::vector<Reach> within_reach() {
    constexpr int key = 1, use_item = 3;  // Trigger.TriggerBootType
    std::vector<Reach> found;
    Object* list = game::object_field(game::singleton("app.ropeway.gimmick.action.InteractManager"), "_TrgWks_Activated");
    for (int i = 0, n = std::min(game::count(list), 32); i < n; ++i) {
        Object* trigger = game::object_field(game::item(list, i), "Tr");
        int type = -1;
        Vec3 at;
        if (!trigger || !game::get_int(trigger, "get_TriggerType", type) || (type != key && type != use_item)) continue;
        Object* owner = game::get(trigger, "get_Owner");
        if (!owner || !game::position(owner, at)) continue;
        Object* item = game::component(owner, "app.ropeway.gimmick.action.SetItem");
        const std::string fixed = game::get_text(owner, "get_Name");
        Object* body = game::get(trigger, "get_ActionObject");
        if (!body) body = owner;
        std::string name = item ? item_name(item) : device_name(fixed, owner, body);
        if (name.empty()) name = "Item";
        // Some doors are opened by an invisible thing in front of them.
        if (name == "Object") for (const auto& [door, t] : g_things) if (t.group == Group::Doors && t.here && apart(t.at, at) < 1.5f) { name = t.name; break; }
        const std::string id = place_of(fixed, at), look = item ? "" : look_of(owner, body);
        std::string prompt;
        if (const auto own = prompts().find(id); own != prompts().end()) prompt = own->second;
        else if (Vec3 spot; body != owner && game::position(body, spot))
            if (const auto other = prompts().find(place_of(game::get_text(body, "get_Name"), spot)); other != prompts().end()) prompt = other->second;
        if (const Vec3* drawn = seen_body(fixed)) at = *drawn;  // the id above keeps the place of the trigger
        found.push_back({with(id, look), with(name, look), {at.x, at.y, at.z}, item != nullptr, prompt});
    }
    return found;
}

void forget() { g_things.clear(); }

std::string message_named(const std::string& name) {
    static auto* find = reframework::API::get()->tdb()->find_method("via.gui.message", "getGuidByName(System.String)");
    Object* text = reframework::API::get()->create_managed_string(std::wstring(name.begin(), name.end()).c_str());  // names are plain ASCII
    if (!find || !text) return {};
    const auto id = find->invoke(nullptr, std::vector<void*>{text});
    return id.exception_thrown ? std::string() : game::message(id.bytes.data());
}

// Where to save and store: the user wanted these sooner than other things (test 27: 24 seconds beside the box before it was in view).
std::vector<nav::Seen> landmarks_near(const nav::Spot& feet) {
    std::vector<nav::Seen> all;
    for (const auto& [id, t] : g_things)
        if (!t.seen && t.here && t.group == Group::Objects && landmark(t.name) && apart(t.at, {feet.x, feet.y, feet.z}) < kFar) all.push_back({id, t.group, t.name, {t.at.x, t.at.y, t.at.z}});
    return all;
}
void reveal(const std::string& id) {
    if (const auto t = g_things.find(id); t != g_things.end() && !t->second.seen) t->second.seen = true, log_write("near: %s, %s", t->second.name.c_str(), id.c_str());
}

std::vector<nav::Seen> seen() {
    std::vector<nav::Seen> all;
    for (const auto& [id, t] : g_things) if (t.seen) all.push_back({id, t.group, t.name, {t.at.x, t.at.y, t.at.z}, nav::kNoWay, true, t.ladder});
    return all;
}
}  // namespace re2a::surroundings
