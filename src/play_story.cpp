// SPDX-License-Identifier: GPL-3.0-only
#include "play_story.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include <vector>

#include "game.h"
#include "log.h"
#include "play_file.h"

namespace re2a::play_story {
using game::Object;
using game::Vec3;
using play_file::changed;
using play_file::line;
using reframework::API;
namespace {
using Guid = std::array<uint8_t, 16>;

std::mutex g_mutex;  // the hooks run on any thread
std::map<Guid, std::string> g_names;
bool g_names_complete = false;

int value(Object* o, const char* method) { int v = -1; game::get_int(o, method, v); return v; }

double now_ms() {
    static const double per_ms = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f.QuadPart / 1000.0; }();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart / per_ms;
}

// A flag by name, a message by its text, anything else by its number. Empty for the empty id.
std::string id_text(const Guid& id) {
    if (id == Guid{}) return {};
    {
        std::lock_guard lock(g_mutex);
        if (const auto at = g_names.find(id); at != g_names.end()) return at->second;
    }
    if (const std::string words = game::message(id.data()); !words.empty()) return "\"" + words + "\"";
    char hex[40] = "id:";
    for (int i = 0; i < 16; ++i) snprintf(hex + 3 + i * 2, 3, "%02x", id[i]);
    return hex;
}

// ---- flags -----------------------------------------------------------------------------------------------------

// The engine's own classes: their methods are called by type, as these objects may carry no type of their own.
struct Engine {
    API::Method *hub, *lists, *list, *size, *variable, *name, *guid, *kind, *truth, *whole, *single;
    int boolean, number_from, number_to, real;
    bool ok = false;
};
const Engine& engine() {
    static const Engine found = [] {
        auto* tdb = API::get()->tdb();
        const auto kind = [&](const char* name) {
            auto* field = tdb->find_field("via.userdata.TypeKind", name);
            const void* at = field ? field->get_init_data() : nullptr;
            return at ? *(const int*)at : -1;
        };
        Engine e{tdb->find_method("via.userdata.GlobalUserData", "get_VariablesHub"), tdb->find_method("via.userdata.UserVariablesHub", "getUserVariablesCount"),
                 tdb->find_method("via.userdata.UserVariablesHub", "getUserVariables(System.UInt32)"), tdb->find_method("via.userdata.UserVariables", "getVariableCount"),
                 tdb->find_method("via.userdata.UserVariables", "getVariable(System.UInt32)"), tdb->find_method("via.userdata.Variable", "get_Name"),
                 tdb->find_method("via.userdata.Variable", "get_Guid"), tdb->find_method("via.userdata.Variable", "get_TypeKind"), tdb->find_method("via.userdata.Variable", "get_Bool"),
                 tdb->find_method("via.userdata.Variable", "get_CastS32"), tdb->find_method("via.userdata.Variable", "get_F32"), kind("Boolean"), kind("Int8"), kind("Uint64"), kind("Single")};
        e.ok = e.hub && e.lists && e.list && e.size && e.variable && e.name && e.guid && e.kind && e.truth && e.whole && e.single && e.boolean >= 0;
        log_write("play log: flags of the game %s", e.ok ? "found" : "NOT FOUND");
        return e;
    }();
    return found;
}
reframework::InvokeRet ask(API::Method* method, void* object, int argument = -1) {
    auto out = argument < 0 ? method->invoke((Object*)object, std::vector<void*>{}) : method->invoke((Object*)object, std::vector<void*>{(void*)(intptr_t)argument});
    if (out.exception_thrown) out = {};
    return out;
}

struct Flag { void* at = nullptr; std::string name; int kind = -1; float last = 0; bool known = false; int changes = 0; };
std::vector<std::vector<Flag>> g_flags;

void read_flag(void* variable, Flag& flag) {
    const Engine& e = engine();
    if (flag.at != variable) {
        flag = {};
        flag.at = variable;
        flag.name = game::to_text((Object*)ask(e.name, variable).ptr);
        flag.kind = (int)ask(e.kind, variable).dword;
        Guid id;
        const auto raw = ask(e.guid, variable);
        memcpy(id.data(), raw.bytes.data(), id.size());
        std::lock_guard lock(g_mutex);
        g_names[id] = flag.name;
    }
    float now = 0;
    if (flag.kind == e.boolean) now = ask(e.truth, variable).byte != 0;
    else if (flag.kind >= e.number_from && flag.kind <= e.number_to) now = (float)(int)ask(e.whole, variable).dword;
    else if (flag.kind == e.real) now = game::as_float(ask(e.single, variable));
    else return;
    if (flag.known && now == flag.last) return;
    if (!flag.known) { if (now != 0) line("FLAG", "%s at first %g", flag.name.c_str(), now); }
    else if (++flag.changes <= 300) line("FLAG", "%s %g -> %g%s", flag.name.c_str(), flag.last, now, flag.changes == 300 ? " (no more of this one)" : "");
    flag.known = true;
    flag.last = now;
}

// ---- what objects ask for -----------------------------------------------------------------------------------------

enum class Kind { truth, number, real, id, text, list, object };
struct Part { API::Field* field; std::string name; Kind kind; unsigned size; };
struct Shape { std::vector<Part> all, rules; };

bool is_rule(const std::string& type) {
    for (const char* word : {"gimmick.CheckCondition", "ropeway.CheckFlag", "FlagSettings.Param", "FlagSettings.FlagSetParam", "ropeway.WaitCondition"}) if (type.find(word) != std::string::npos) return true;
    return false;
}
bool kind_of(API::TypeDefinition* type, Kind& kind, unsigned& size) {
    if (!type) return false;
    const std::string name = type->get_full_name();
    size = type->is_valuetype() ? type->get_valuetype_size() : 8;
    if (name == "System.Boolean") kind = Kind::truth;
    else if (name == "System.Single") kind = Kind::real;
    else if (name == "System.Guid") kind = Kind::id;
    else if (name == "System.String") kind = Kind::text;
    else if (name.ends_with("[]") || name.starts_with("System.Collections.Generic.List`1")) kind = Kind::list;
    else if (type->is_enum() || (type->is_valuetype() && type->is_primitive())) { if (size != 1 && size != 2 && size != 4) return false; kind = Kind::number; }
    else if (type->is_valuetype() || name.starts_with("System.") || name.starts_with("via.") || type->is_derived_from(std::string_view("via.Component"))) return false;  // no way round through other objects
    else kind = Kind::object;
    return true;
}
const Shape& shape_of(API::TypeDefinition* type) {  // only used on the game's main thread
    static std::map<API::TypeDefinition*, Shape> known;
    const auto [at, added] = known.try_emplace(type);
    if (!added) return at->second;
    for (auto* t = type; t; t = t->get_parent_type())
        for (auto* field : t->get_fields()) {
            if (!field || field->is_static()) continue;
            Part part{field, field->get_name(), Kind::number, 0};
            auto* own = field->get_type();
            if (!kind_of(own, part.kind, part.size)) continue;
            const bool rule = is_rule(own->get_full_name());
            if (rule || part.name == "AssignMapID" || part.name == "AdditionalMapID" || part.name == "Scenario") at->second.rules.push_back(part);
            if (part.name.starts_with("_") ? rule || part.name == "_IsEnabled" || part.name == "_DoneSucceed" : part.name != "KeyNameHash") at->second.all.push_back(part);
        }
    return at->second;
}

constexpr size_t longest = 4000;
void describe(Object* object, bool only_rules, int depth, std::string& out);

void describe_list(Object* list, int depth, std::string& out) {
    std::string element = game::type_name(list->get_type_definition());
    if (element.ends_with("[]")) element.resize(element.size() - 2);
    else if (const size_t open = element.find('<'); open != std::string::npos && element.ends_with(">")) element = element.substr(open + 1, element.size() - open - 2);
    Kind kind;
    unsigned size;
    if (!kind_of(API::get()->tdb()->find_type(element), kind, size)) return;
    out += "[";
    for (int i = 0, n = std::min(game::count(list), 64); i < n && out.size() < longest; ++i) {
        reframework::InvokeRet item;
        if (i) out += ", ";
        if (!game::call(list, "get_Item", {(void*)(intptr_t)i}, item) && !game::call(list, "Get", {(void*)(intptr_t)i}, item)) { out += "?"; continue; }
        if (kind == Kind::object) describe((Object*)item.ptr, false, depth + 1, out);
        else if (kind == Kind::text) out += game::to_text((Object*)item.ptr);
        else if (kind == Kind::id) { Guid id; memcpy(id.data(), item.bytes.data(), 16); out += id_text(id); }
        else if (kind == Kind::truth) out += item.byte ? "1" : "0";
        else if (kind == Kind::number) out += std::to_string(size == 1 ? (int)item.byte : size == 2 ? (int)item.word : (int)item.dword);
        else out += "?";
    }
    out += "]";
}

void describe(Object* object, bool only_rules, int depth, std::string& out) {
    auto* type = object ? object->get_type_definition() : nullptr;
    if (!type || depth > 7 || out.size() > longest) { out += "-"; return; }
    if (depth) out += type->get_name() + std::string("{");
    bool first = true;
    const Shape& shape = shape_of(type);
    for (const Part& part : only_rules ? shape.rules : shape.all) {
        const void* at = part.field->get_data_raw(object, false);
        if (!at) continue;
        std::string text;
        switch (part.kind) {
        case Kind::truth: text = *(const uint8_t*)at ? "1" : "0"; break;
        case Kind::number: text = std::to_string(part.size == 1 ? (int)*(const uint8_t*)at : part.size == 2 ? (int)*(const uint16_t*)at : *(const int*)at); break;
        case Kind::real: { char number[32]; snprintf(number, sizeof number, "%g", *(const float*)at); text = number; break; }
        case Kind::id: { Guid id; memcpy(id.data(), at, 16); text = id_text(id); break; }
        case Kind::text: text = game::to_text(*(Object* const*)at); break;
        case Kind::list: if (Object* list = *(Object* const*)at; list && game::count(list)) describe_list(list, depth, text); break;
        case Kind::object: if (Object* inner = *(Object* const*)at) describe(inner, false, depth + 1, text); break;
        }
        if (text.empty()) continue;
        out += (first ? "" : " ") + part.name + "=" + text;
        first = false;
        if (out.size() > longest) { out += " ..."; break; }
    }
    if (depth) out += "}";
}

// The box around an object's collision shapes: where a story trigger goes off.
std::string area_of(Object* game_object) {
    reframework::InvokeRet box;
    Object* colliders = game::component(game_object, "via.physics.Colliders");
    if (!colliders || !game::call(colliders, "get_BoundingAabb", box)) return {};
    float f[8];  // via.AABB: lowest and highest corner, 16 bytes each
    memcpy(f, box.bytes.data(), sizeof f);
    for (const int i : {0, 1, 2, 4, 5, 6}) if (!std::isfinite(f[i]) || std::abs(f[i]) > 100000) return {};
    char text[160];
    snprintf(text, sizeof text, " area %.1f %.1f %.1f to %.1f %.1f %.1f", f[0], f[1], f[2], f[4], f[5], f[6]);
    return text;
}

bool worth_it(const std::string& type) {  // settings that cannot say anything about the way
    for (const char* word : {"Sound", "Wwise", "Wwrise", "Material", "Motion", "Vibration", "Camera", "Light", "Illumination", "Probe", "MeshParts", "Costume"}) if (type.find(word) != std::string::npos) return false;
    return true;
}

// ---- hooks ---------------------------------------------------------------------------------------------------------

constexpr int go_on = REFRAMEWORK_HOOK_CALL_ORIGINAL;
int set_flag(int argc, void** argv, REFrameworkTypeDefinitionHandle*, unsigned long long) {
    if (argc < 4 || !argv[2]) return go_on;
    Guid id;
    memcpy(id.data(), argv[2], id.size());  // a Guid is handed over by address
    line("SETFLAG", "%s = %d", id_text(id).c_str(), ((intptr_t)argv[3] & 0xff) != 0);
    return go_on;
}
int scenario_changes(int argc, void** argv, REFrameworkTypeDefinitionHandle*, unsigned long long) {
    if (argc > 2) line("STORY", "scenario changes to %d", (int)(intptr_t)argv[2]);
    return go_on;
}
int scene_ordered(int argc, void** argv, REFrameworkTypeDefinitionHandle*, unsigned long long) {
    if (argc > 3) line("EVENT", "%d ordered %d", (int)(intptr_t)argv[2], (int)(intptr_t)argv[3]);
    return go_on;
}
int trigger_fires(int argc, void** argv, REFrameworkTypeDefinitionHandle*, unsigned long long) {
    Object* trigger = argc > 1 ? (Object*)argv[1] : nullptr;
    Object* owner = game::get(trigger, "get_Owner");
    Vec3 at;
    game::position(owner, at);
    line("TRIGGER", "%s@%.1f,%.1f,%.1f type %d", game::get_text(owner, "get_Name").c_str(), at.x, at.y, at.z, value(trigger, "get_TriggerType"));
    return go_on;
}
void hook(const char* type, const char* method, REFPreHookFn before) {
    auto* at = API::get()->tdb()->find_method(type, method);
    static const REFPostHookFn nothing = [](void**, REFrameworkTypeDefinitionHandle, unsigned long long) {};
    const bool ok = at && at->get_function_raw();
    if (ok) at->add_hook(before, nothing, false);
    log_write("play log: hook %s.%s %s", type, method, ok ? "set" : "NOT FOUND");
}
}  // namespace

void start() {
    hook("app.ropeway.gamemastering.GlobalUserDataManager", "setFlag(System.Guid, System.Boolean)", set_flag);
    hook("app.ropeway.gamemastering.ScenarioSequenceManager", "changeScenarioNo", scenario_changes);
    hook("app.ropeway.gamemastering.TimelineEventManager", "requestOrder", scene_ordered);
    hook("app.ropeway.gimmick.action.Trigger", "callFeedback", trigger_fires);
}

// About 4,200 flags: a part of them every picture, so that a change is seen within a second or two.
void read_flags() {
    const Engine& e = engine();
    if (!e.ok) return;
    static size_t group = 0, index = 0;
    void* hub = ask(e.hub, nullptr).ptr;
    const size_t groups = hub ? std::min(ask(e.lists, hub).dword, 4096u) : 0;
    if (!groups) return;
    if (group >= groups) group = index = 0;
    g_flags.resize(std::max(g_flags.size(), groups));
    void* list = ask(e.list, hub, (int)group).ptr;
    const size_t size = list ? std::min(ask(e.size, list).dword, 20000u) : 0;
    if (g_flags[group].size() != size) g_flags[group].resize(size);
    const double begin = now_ms();
    for (int n = 0; index < size; ++index, ++n) {
        if (n % 16 == 15 && now_ms() - begin > 0.3) return;
        if (void* variable = ask(e.variable, list, (int)index).ptr) read_flag(variable, g_flags[group][index]);
    }
    index = 0;
    if (++group < groups) return;
    group = 0;
    if (g_names_complete) return;
    g_names_complete = true;
    std::lock_guard lock(g_mutex);
    line("FLAGS", "%d in %d lists", (int)g_names.size(), (int)groups);
}

// Objects can vanish between two pictures, so the search is made anew for every slice.
void write_rules() {
    if (!g_names_complete) return;
    struct Search { const char* type; bool only_rules; };
    static constexpr Search searches[] = {{"app.ropeway.gimmick.action.InteractBehavior", false}, {"app.ropeway.RopewaySettingBehaviorRoot", false}, {"app.ropeway.gimmick.action.GimmickAction", true},
                                          {"app.ropeway.item.ItemPositions", false},              {"app.ropeway.EnemySpawnController", true}};
    static size_t search = 0;
    static int index = 0;
    struct Done { size_t name; double at; };
    static std::map<Object*, Done> done;
    if (done.size() > 20000) done.clear();
    const Search& s = searches[search];
    const double begin = now_ms();
    Object* found = game::all_of(s.type);
    const int n = game::count(found);
    for (; index < n; ++index) {
        if (now_ms() - begin > 2.0) return;
        Object* thing = game::item(found, index);
        Object* body = game::get(thing, "get_GameObject");
        Vec3 at;
        if (!body || !game::position(body, at)) continue;
        char where[64];
        snprintf(where, sizeof where, "@%.1f,%.1f,%.1f", at.x, at.y, at.z);
        const std::string type = game::type_name(thing->get_type_definition());
        if (!worth_it(type)) continue;
        const std::string name = game::get_text(body, "get_Name") + where;
        const size_t hash = std::hash<std::string>{}(name);
        Done& before = done[thing];
        if (before.at && before.name == hash && begin - before.at < (search == 0 ? 10000 : 60000)) continue;
        before = {hash, begin};
        std::string rules;
        describe(thing, s.only_rules, 0, rules);
        if (rules.empty() || (s.only_rules && rules.find('{') == std::string::npos)) continue;
        changed("RULE", type + " " + name, (search == 0 || s.only_rules ? area_of(body) : std::string()) + " | " + rules);
    }
    changed("COUNT", s.type, std::to_string(n));
    index = 0;
    search = (search + 1) % std::size(searches);
}

void write_story() {
    Object* flow = game::singleton("app.ropeway.gamemastering.MainFlowManager");
    char text[200];
    snprintf(text, sizeof text, "scenario %d main state %d story %d difficulty %d", value(game::singleton("app.ropeway.gamemastering.ScenarioSequenceManager"), "get_CurrentScenarioNo"),
             value(flow, "get_MainStateValue"), value(flow, "get_CurrentScenarioType"), value(flow, "get_CurrentDifficulty"));
    changed("STORY", "now", text);

    Object* purposes = game::singleton("app.ropeway.gamemastering.PurposeManager");
    reframework::InvokeRet message;
    changed("OBJECTIVE", "shown", game::call(purposes, "getCurrentPurposeMessageId", message) ? game::message(message.bytes.data()) : "?");
    Object* list = game::get(purposes, "get_PurposeDataList");
    const int n = std::min(game::count(list), 500);
    for (int i = 0; i < n; ++i) {
        Object* purpose = game::item(list, i);
        changed("OBJECTIVE", std::to_string(i), "state " + std::to_string(game::int_field(purpose, "State", -1)) + " title " + std::to_string(game::int_field(purpose, "TitleIndex", -1)));
    }
    static int next = 0;  // one a turn
    if (n && g_names_complete) {
        std::string rules;
        describe(game::object_field(game::item(list, next % n), "Data"), false, 0, rules);
        changed("OBJECTIVERULE", std::to_string(next % n), rules);
        next = (next + 1) % n;
    }

    Object* scenes = game::singleton("app.ropeway.gamemastering.TimelineEventManager");
    std::string playing;
    Object* contents = game::get(scenes, "get_ActivateContentsList");
    for (int i = 0, m = std::min(game::count(contents), 16); i < m; ++i) {
        Object* scene = game::item(contents, i);
        playing += " " + std::to_string(value(scene, "get_EventID")) + ":" + std::to_string(value(scene, "get_CurrentState"));
    }
    changed("EVENT", "active", "camera " + std::to_string(game::get_bool(scenes, "get_CameraEventPlay", false)) + " scenes" + playing);

    Object* bag = game::get(game::singleton("app.ropeway.gamemastering.InventoryManager"), "get_CurrentInventory");
    Object* slots = game::get(bag, "get_Slots");
    if (!slots) return;
    std::string held;
    for (int i = 0, m = std::min(game::count(slots), 32); i < m; ++i) {
        Object* slot = game::item(slots, i);
        if (game::get_bool(slot, "get_IsBlank", true)) continue;
        held += " " + std::to_string(i) + ":item " + std::to_string(value(slot, "get_ItemID")) + " weapon " + std::to_string(value(slot, "get_WeaponType")) + " x " + std::to_string(value(slot, "get_Number")) + ",";
    }
    changed("INVENTORY", "slots", std::to_string(value(bag, "get_CurrentSlotSize")) + held);
}
}  // namespace re2a::play_story
