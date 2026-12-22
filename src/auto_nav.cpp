// SPDX-License-Identifier: GPL-3.0-only
#include "auto_nav.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <optional>
#include <set>
#include <thread>

#include "enemies.h"
#include "aim_touch.h"
#include "game.h"
#include "log.h"
#include "nav/guide.h"
#include "nav/objective.h"
#include "nav/pick_list.h"
#include "pad_input.h"
#include "puzzles.h"
#include "settings.h"
#include "sound/audio.h"
#include "sound/spatial_sound.h"
#include "sound/wav.h"
#include "speech.h"
#include "surroundings.h"
#include "taken_items.h"
#include "test_mode.h"

namespace re2a::auto_nav {
using game::Object;
using nav::Id;
using nav::Spot;
namespace {

constexpr uint32_t kPlanEvery = 2000;
constexpr float kStrayed = 2.5f;       // so far from a goal after arriving, the beacon comes back; arriving itself happens within 2 m
constexpr float kEarHeight = 1.6f;

nav::Story g_story;                      // not changed any more once g_loaded is set
std::atomic<bool> g_loaded = false;
std::vector<float> g_way, g_arrived, g_item, g_thing, g_ladder, g_enemy, g_enemy_near;  // g_enemy: while aiming
bool g_aiming = false;                   // then only the enemy sounds
std::vector<Id> g_flags;                 // all flags the story asks for

struct Question {
    std::vector<std::string> here;
    Spot feet;
    std::vector<nav::Target> targets;
    char who = '*';
    std::map<std::string, std::vector<uint8_t>> closed;
    std::set<int> held;
    std::set<Id> on;
};
std::mutex g_mutex;  // guards the next three
std::condition_variable g_asked;
std::optional<Question> g_question;
std::optional<nav::Step> g_answer;

std::vector<uint8_t> load(const std::wstring& path) {
    std::vector<uint8_t> data;
    if (FILE* f = _wfopen(path.c_str(), L"rb")) {
        uint8_t part[65536];
        for (size_t n; (n = fread(part, 1, sizeof part, f)) > 0;) data.insert(data.end(), part, part + n);
        fclose(f);
    }
    return data;
}

TakenItems g_taken;                      // on the thread of the game, once g_loaded
std::wstring g_taken_file;

void work(std::wstring directory) {
    const auto taken = load(g_taken_file = directory + L"\\taken.txt");
    g_taken.read({taken.begin(), taken.end()});
    const auto goals = load(directory + L"\\maps\\goals.txt");
    if (!g_story.read_goals({goals.begin(), goals.end()})) { log_write("auto nav: no list of objectives, stays off"); return; }
    WIN32_FIND_DATAW found;
    const HANDLE search = FindFirstFileW((directory + L"\\maps\\*.map").c_str(), &found);
    for (BOOL more = search != INVALID_HANDLE_VALUE; more; more = FindNextFileW(search, &found)) {
        if (auto map = nav::WalkMap::read(load(directory + L"\\maps\\" + found.cFileName))) g_story.add_map(std::make_shared<const nav::WalkMap>(std::move(*map)));
        else log_write("auto nav: a map could not be read");
    }
    if (search != INVALID_HANDLE_VALUE) FindClose(search);
    g_way = read_wav(load(directory + L"\\sounds\\way.wav"));
    g_arrived = read_wav(load(directory + L"\\sounds\\arrived.wav"));
    g_item = read_wav(load(directory + L"\\sounds\\item.wav"));
    for (float& s : g_item) s = std::clamp(s * 1.5f, -1.0f, 1.0f);  // made quieter than the others
    g_thing = read_wav(load(directory + L"\\sounds\\key-object.wav"));
    g_ladder = read_wav(load(directory + L"\\sounds\\ladder.wav"));
    if (g_item.empty() || g_thing.empty() || g_ladder.empty()) log_write("auto nav: sound of %s MISSING", g_item.empty() ? "items" : g_thing.empty() ? "doors and objects" : "ladders");
    g_enemy = read_wav(load(directory + L"\\sounds\\enemy.wav"));
    g_enemy_near = read_wav(load(directory + L"\\sounds\\enemy_digimon.wav"));
    for (float& s : g_enemy_near) s *= 0.4f;  // made much louder than the others
    if (g_enemy_near.empty()) g_enemy_near = g_enemy, log_write("auto nav: sound of enemies nearby MISSING, the other one is used");
    const bool sound = spatial::start(directory);
    if (sound) audio::set_stream(spatial::render);
    g_story.settle();
    g_flags = g_story.flags();
    log_write("auto nav: %d maps, %d objectives, %d flags, 3D sound %s, beacon sound %s", (int)g_story.maps().size(), (int)g_story.objectives().size(), (int)g_flags.size(), sound ? "ready" : "FAILED", g_way.empty() ? "MISSING" : "ready");
    if (g_story.maps().empty() || !sound || g_way.empty()) return;
    g_loaded = true;
    for (;;) {
        Question q;
        {
            std::unique_lock lock(g_mutex);
            g_asked.wait(lock, [] { return g_question.has_value(); });
            q = std::move(*g_question);
            g_question.reset();
        }
        const uint64_t begin = GetTickCount64();
        const nav::Step step = g_story.next(q.here, q.feet, q.targets, q.who, q.closed, [&](int item) { return q.held.count(item) != 0; }, [&](const Id& id) { return q.on.count(id) != 0; });
        if (const auto ms = GetTickCount64() - begin; ms > 300) log_write("auto nav: planning took %d ms", (int)ms);
        std::lock_guard lock(g_mutex);
        g_answer = step;
    }
}

void sound_at(const std::vector<float>& sound, const Spot& at, settings::Which volume) {
    const int v = settings::get(volume);
    if (!v || sound.empty()) return;
    if (spatial::play({sound, at, v / 10.0f, 3, false})) audio::wake();
}

// ---- reading the game, on its own thread ---------------------------------------------------------------------

bool flag_on(const Id& id) {
    static auto* ask = reframework::API::get()->tdb()->find_method("app.ropeway.gamemastering.GlobalUserDataManager", "isOnBoolFlag(System.Guid)");
    Object* flags = game::singleton("app.ropeway.gamemastering.GlobalUserDataManager");
    if (!ask || !flags) return false;
    const auto out = ask->invoke(flags, std::vector<void*>{const_cast<uint8_t*>(id.data())});
    return !out.exception_thrown && out.byte;
}

std::set<int> held_items() {
    std::set<int> held;
    Object* slots = game::get(game::get(game::singleton("app.ropeway.gamemastering.InventoryManager"), "get_CurrentInventory"), "get_Slots");
    for (int i = 0, n = std::min(game::count(slots), 32); i < n; ++i) {
        Object* slot = game::item(slots, i);
        int id = 0;
        if (!game::get_bool(slot, "get_IsBlank", true) && game::get_int(slot, "get_ItemID", id) && id > 0) held.insert(id);
    }
    return held;
}

// What was seen of doors that are loaded: area and door to locked or not. Kept when they are unloaded.
struct SeenDoor { bool locked, loaded; };  // loaded: looked at just now, not only remembered
std::map<std::pair<std::string, int>, SeenDoor> g_seen_doors;
// "Locked" is always true. "Not locked" also comes from every door of a part of the house that is asleep, 5 to 25 metres away
// (all playlogs up to test 24), so it counts only close by or once the door has been opened.
constexpr float kSurelyOpen = 2.5f;
void look_at_doors(const std::vector<std::string>& here, const Spot& feet) {
    for (auto& [door, seen] : g_seen_doors) seen.loaded = false;
    Object* doors = game::all_of("app.ropeway.gimmick.action.GimmickDoorBase");
    struct Found { std::string name; Spot at; bool drawn, locked, opened; };
    std::vector<Found> all;
    for (int i = 0, n = std::min(game::count(doors), 400); i < n; ++i) {
        Object* door = game::item(doors, i);
        Object* body = game::get(door, "get_GameObject");
        game::Vec3 at;
        if (body && game::position(body, at)) all.push_back({game::get_text(body, "get_Name"), {at.x, at.y, at.z}, game::get_bool(body, "get_Draw", false), game::get_bool(door, "get_IsLocked", false), game::get_bool(door, "get_IsOpened", false)});
    }
    for (const Found& f : all) {
        // Two doors can share a place, one for before and one for after a scene; only the drawn one is there. Without a drawn one nothing is known.
        bool twin = false, other_drawn = false;
        for (const Found& o : all) if (&o != &f && distance(o.at, f.at) < 1.5f) twin = true, other_drawn |= o.drawn;
        const bool gone = twin && !f.drawn && other_drawn;
        if (twin && !f.drawn && !other_drawn) continue;
        if (!gone && !f.locked && !f.opened && distance(f.at, feet) > kSurelyOpen) continue;
        for (const std::string& area : here) {
            const auto& known = g_story.maps().at(area)->doors();
            for (size_t d = 0; d < known.size(); ++d) {
                if (known[d].name == f.name && distance(known[d].at, f.at) < 1.5f) g_seen_doors[{area, static_cast<int>(d)}] = {!gone && f.locked, true};
            }
        }
    }
}

void log_changed(const std::string& text) {
    static std::string before;
    if (text != before) log_write("auto nav: %s", text.c_str());
    before = text;
}

nav::Live g_live;

std::string door_words(const nav::WalkMap& map, int d) {
    if (const std::string& name = map.doors()[d].name; name.starts_with("gate:")) return name.substr(5, name.find(':', 5) - 5) + ", closed";
    bool item = false, hand = false;
    for (const auto& o : map.doors()[d].openers) item |= o.key == 1, hand |= o.key == 2;
    if (g_story.wrong_side(map.name(), d, g_live.feet)) return "Locked door, opens from the other side only";
    return item ? "Locked door, needs a key item" : hand ? "Locked door, opens by hand from this side" : "Locked door";
}

std::string name_of(const nav::Step& step) {
    switch (step.kind) {
    case nav::Step::Passage: return step.for_key ? "Item for a locked door, next area" : step.ride ? "Way on to the next area" : "Objective, next area";
    case nav::Step::Key: return "Item for a locked door";
    case nav::Step::Door:
        if (const auto at = g_story.maps().find(step.area); step.door != nav::kNone && at != g_story.maps().end())
            if (const std::string& name = at->second->doors()[step.door].name; name.starts_with("gate:")) return name.substr(5, name.find(':', 5) - 5) + " that can be opened";
        return step.by_hand ? "Locked door, opens by hand from this side" : "Locked door that can be opened";
    default: return step.words.empty() ? "Objective" : "Objective, " + step.words;
    }
}

// The areas below the streets share one set of coordinates; the others use the same numbers for other places.
bool below(const std::string& area) { return area.starts_with("rpd") || area.starts_with("orphan") || area == "crocodiliaarea" || area == "wastewater"; }
// Can the player be in `area` when the objective lies in `target`? The laboratory shares numbers with the station, but not with the sewers before it.
bool joined(const std::string& target, const std::string& area) {
    if (target == area) return true;
    if (target.starts_with("laboratory")) return area.starts_with("laboratory") || area == "wastewater";
    return below(target) && (below(area) || area == "opening3");
}

nav::Guide& guide() {
    static nav::Guide made([](const std::string& text, bool) { speech::say(text, false); },
                           [](nav::Noise noise, const Spot& at) { if (g_aiming && noise == nav::Noise::Way) return; noise == nav::Noise::Way ? sound_at(g_way, at, settings::BeaconVolume) : sound_at(g_arrived, {at.x, at.y + 1.2f, at.z}, settings::ArrivalVolume); });
    return made;
}

nav::Step g_step;
Spot g_arrived_at;
std::vector<nav::Target> g_targets;     // of the question being worked on
std::vector<std::string> g_here;         // its areas
bool g_told_no_way = false;
Spot g_told_no_way_at;                   // said again after some metres: silence would look like a fault
int g_off_map = 0;                       // plans in a row without a floor under the player
std::map<std::string, std::vector<uint8_t>> g_closed;
bool g_waiting = false;
bool g_late_answer = false;              // the plan being made is from before a pause, a loading or a death
uint32_t g_next_plan = 0;

void forget() { guide().stop(); g_step = {}; }

// The last place outside closed doors. Kept in every picture: from one plan to the next the player walks several metres.
std::optional<Spot> g_clear;
void keep_clear(const Spot& feet) {
    static Spot before;
    if (distance(before, feet) > 3) g_clear.reset();  // a scene or a loading
    before = feet;
    for (const std::string& area : g_here) {
        const auto map = g_story.maps().find(area);
        const auto closed = g_closed.find(area);
        if (map != g_story.maps().end() && closed != g_closed.end() && map->second->in_closed_door(feet, closed->second) != nav::kNone) return;
    }
    g_clear = feet;
}

// The objective for the list, and whether the player wants to be led to it: the setting, unless chosen otherwise in the list.
struct Shown { std::string text; nav::Step step; std::optional<nav::Target> nearest; } g_shown;
std::optional<bool> g_wish;
std::string g_hint;                      // something to do without a place, such as in the inventory
bool following() { return g_wish.value_or(settings::get(settings::ObjectiveBeacon) != 0); }

// Remembers what was picked up, see taken_items.h.
void note_taken(const std::set<int>& held) {
    static uint64_t before = 0;
    reframework::InvokeRet clock;
    int scenario = -1;
    if (!game::call(game::singleton("app.ropeway.GameClock"), "get_ActualPlayingTime", clock) || !clock.qword || !game::get_int(game::singleton("app.ropeway.gamemastering.MainFlowManager"), "get_CurrentScenarioType", scenario)) {
        static bool told = false;
        if (!told) told = true, log_write("taken items: the play clock cannot be read");
        return;
    }
    const bool back = clock.qword < before;  // a save was loaded; look again before anything is forgotten
    before = clock.qword;
    if (back || !g_taken.now(scenario, clock.qword, held)) return;
    const std::string text = g_taken.text();
    std::string line;
    for (const auto& [item, since] : g_taken.all()) line += " " + std::to_string(item);
    log_write("taken items: clock %llu, scenario %d:%s", (unsigned long long)clock.qword, scenario, line.c_str());
    if (FILE* f = _wfopen(g_taken_file.c_str(), L"wb")) fwrite(text.data(), 1, text.size(), f), fclose(f);
}

void ask(const Spot& feet) {
    static Id shown_before{};
    Id shown{};
    reframework::InvokeRet message;
    if (game::call(game::singleton("app.ropeway.gamemastering.PurposeManager"), "getCurrentPurposeMessageId", message)) memcpy(shown.data(), message.bytes.data(), 16);
    Question q;
    q.held = held_items();
    note_taken(q.held);
    for (const Id& id : g_flags) if (const int item = nav::taken_item(id); item ? g_taken.has(item) : flag_on(id)) q.on.insert(id);
    const auto on = [&](const Id& id) { return q.on.count(id) != 0; };
    if (shown != shown_before) { shown_before = shown; g_told_no_way = false; g_wish.reset(); g_shown = {}; forget(); }
    g_shown.text = game::spoken(game::message(shown.data()));
    const nav::Objective* objective = g_story.find(shown, on);
    Object* flow = game::singleton("app.ropeway.gamemastering.MainFlowManager");
    q.who = game::get_bool(flow, "get_IsLeon", false) ? 'L' : game::get_bool(flow, "get_IsClaire", false) ? 'C' : '*';
    const auto held = [&](int item) { return q.held.count(item) != 0; };
    std::string hint;
    if (objective) q.targets = nav::Story::open_targets(*objective, q.who, on, held, &hint);
    if (hint != g_hint) {
        g_hint = hint;
        if (!hint.empty() && following()) speech::say("Objective, " + hint, false);
    }
    // What is used at the next place was picked up, but is not in the inventory.
    static std::string missed;
    std::string lacks;
    for (const nav::Target& t : q.targets)
        if (std::any_of(t.needs.begin(), t.needs.end(), [&](int i) { return g_taken.has(i); }) && std::none_of(t.needs.begin(), t.needs.end(), held)) lacks = t.words;
    static ULONGLONG since = 0;  // just used, the item is gone a moment before the game notes what it did
    if (lacks != missed) missed = lacks, since = GetTickCount64();
    else if (since && !lacks.empty() && GetTickCount64() - since > 6000 && following()) since = 0, speech::say("Objective, " + lacks + ". The item for it is not in your inventory, it may be in an item box", false);
    if (q.targets.empty()) { log_changed(objective ? "objective without a known place" : "no objective shown, or one that is not in the list"); g_shown.step = {}; g_shown.nearest.reset(); forget(); return; }
    for (const auto& [name, map] : g_story.maps()) {
        const bool possible = std::any_of(q.targets.begin(), q.targets.end(), [&, &area = name](const nav::Target& t) { return joined(t.area, area); });
        if (possible && map->cell_at(feet, 1.0f, nullptr, 0.7f) != nav::kNone) q.here.push_back(name);
    }
    if (q.here.empty())  // a step beside the floor: as generous as the guide itself
        for (const auto& [name, map] : g_story.maps())
            if (std::any_of(q.targets.begin(), q.targets.end(), [&, &area = name](const nav::Target& t) { return joined(t.area, area); }) && map->cell_under(feet) != nav::kNone) q.here.push_back(name);
    q.feet = feet;
    if (q.here.empty()) {  // some metres beside the map, where a lift or a scene has put the player: lead to the nearest floor
        float least = 15;
        for (const auto& [name, map] : g_story.maps()) {
            if (std::none_of(q.targets.begin(), q.targets.end(), [&, &area = name](const nav::Target& t) { return joined(t.area, area); })) continue;
            if (const auto floor = map->nearest_floor(feet, least)) least = distance(*floor, feet), q.here = {name}, q.feet = *floor;
        }
    }
    if (q.here.empty()) {
        log_changed("the player is outside the maps for this objective");
        if (guide().crossing() || ++g_off_map < 3) return;  // a lift or a jump: the guide goes on when there is floor again
        if (g_off_map == 3 && following()) speech::say("Objective, this place is not on the map", false);
        g_shown.step = {};
        forget();
        return;
    }
    g_off_map = 0;
    look_at_doors(q.here, feet);
    for (const auto& [name, map] : g_story.maps()) q.closed[name] = g_story.locked(*map, on, held);
    // What was seen of a door counts, unless it is out of sight and its flag says it was opened since.
    for (const auto& [door, seen] : g_seen_doors) if (seen.loaded || seen.locked || !g_story.has_gate(*g_story.maps().at(door.first), door.second)) q.closed[door.first][door.second] = seen.locked && (seen.loaded || !g_story.unlocked(*g_story.maps().at(door.first), door.second, on, held));
    // In the doorway of a locked door both of its sides look open: plan from where the player came.
    if (g_clear && distance(*g_clear, q.feet) < 6 && std::any_of(q.here.begin(), q.here.end(), [&](const std::string& area) { return g_story.maps().at(area)->in_closed_door(q.feet, q.closed[area]) != nav::kNone; })) q.feet = *g_clear;
    g_targets = q.targets;
    g_here = q.here;
    g_closed = q.closed;
    std::string shut;
    for (const std::string& area : q.here) for (size_t d = 0; d < q.closed[area].size(); ++d) if (q.closed[area][d]) shut += " " + g_story.maps().at(area)->doors()[d].name;
    static std::string shut_before;
    if (shut != shut_before) log_write("auto nav: locked now:%s", shut.c_str());
    shut_before = shut;
    if (g_step.kind != nav::Step::None) guide().set_closed(g_closed[g_step.area]);
    g_waiting = true;
    std::lock_guard lock(g_mutex);
    g_question = std::move(q);
    g_asked.notify_one();
}

void take_answer(uint32_t now, const nav::Live& live) {
    const Spot& feet = live.feet;
    nav::Step step;
    {
        std::lock_guard lock(g_mutex);
        if (!g_answer) return;
        step = *g_answer;
        g_answer.reset();
    }
    g_waiting = false;
    if (g_late_answer || !live.free) { g_late_answer = false, g_next_plan = now; return; }
    char text[160];
    snprintf(text, sizeof text, "step kind %d in %s to %.1f %.1f %.1f, door %d", (int)step.kind, step.area.c_str(), step.at.x, step.at.y, step.at.z, step.door);
    log_changed(text);
    g_shown.step = step;
    g_shown.nearest.reset();
    const auto& here = g_here;
    for (const nav::Target& t : g_targets) if (std::any_of(here.begin(), here.end(), [&](const std::string& a) { return joined(t.area, a); }) && (!g_shown.nearest || distance(t.at, feet) < distance(g_shown.nearest->at, feet))) g_shown.nearest = t;
    if (!following()) return;
    if (step.kind == nav::Step::None) {
        // Once for each objective: at least where it is, in a straight line.
        static uint32_t none_before = 0;  // one answer alone may come from the moment a scene begins
        const bool twice = now - none_before < 2 * kPlanEvery + 1000;
        none_before = now;
        if (!twice) return;
        if (!g_told_no_way || distance(feet, g_told_no_way_at) > 15) {
            g_told_no_way_at = feet;
            const auto& nearest = g_shown.nearest;
            std::string text = "Objective, no way on foot known from here";
            if (nearest) {
                const int up = static_cast<int>(std::lround(nearest->at.y - feet.y));
                text += ". In a straight line " + std::to_string(std::max(1, static_cast<int>(std::lround(flat(nearest->at, feet))))) + " metres, " + nav::Guide::direction(live, nearest->at);
                if (std::abs(up) > 1) text += ", " + std::to_string(std::abs(up)) + (up > 0 ? " metres higher" : " metres lower");
            }
            speech::say(text, false);
        }
        g_told_no_way = true;
        forget();
        return;
    }
    const bool same = step.kind == g_step.kind && step.area == g_step.area && distance(step.at, g_step.at) < 0.1f;
    if (same && guide().on()) return;  // under way
    const bool again = same && g_arrived_at.x < 1e5f;
    if (again && flat(feet, step.at) < kStrayed && std::abs(feet.y - step.at.y) < kStrayed) return;  // arrived and still there
    if (!again) g_arrived_at = {1e6f, 0, 0};
    g_step = step;
    const auto map = g_story.maps().at(step.area);
    guide().set_map(map);
    guide().set_closed(g_closed[step.area]);
    guide().set_door_words([map](int d) { return door_words(*map, d); });
    const std::string id = std::to_string(step.kind) + step.area + std::to_string(step.at.x) + "," + std::to_string(step.at.y) + "," + std::to_string(step.at.z);
    guide().start({id, name_of(step), step.at, step.kind != nav::Step::Passage && surroundings::item_at(step.at), step.kind == nav::Step::Passage && !step.ride, again}, now);
    if (again) log_write("auto nav: strayed, %.1f metres from the goal", distance(feet, step.at));
}

}  // namespace

void start(const std::wstring& directory) { std::thread(work, directory).detach(); }

void preview(int setting) {
    if (setting >= settings::kFirstHaptic) { aim_touch::preview(setting); return; }
    const auto& sound = setting == settings::BeaconVolume ? g_way : setting == settings::ItemVolume ? g_item : setting == settings::ThingVolume ? g_thing : setting == settings::EnemyVolume ? g_enemy_near : g_arrived;
    if (!g_loaded || settings::most(static_cast<settings::Which>(setting)) == 1) return;
    const float volume = settings::get(static_cast<settings::Which>(setting)) / 10.0f;
    std::vector<float> both;
    for (const float s : sound) both.push_back(s * volume), both.push_back(s * volume);
    audio::play(std::move(both));
}

namespace {

// The map the player stands on. Areas share numbers, so the doors loaded around decide between them.
std::string g_area;
void locate(const Spot& feet) {
    std::vector<std::string> here;
    for (const auto& [name, map] : g_story.maps()) if (map->cell_at(feet, 1.0f, nullptr, 0.7f) != nav::kNone) here.push_back(name);
    if (here.empty()) { g_area.clear(); return; }
    std::map<std::string, int> votes;
    Object* doors = game::all_of("app.ropeway.gimmick.action.GimmickDoorBase");
    for (int i = 0, n = std::min(game::count(doors), 400); i < n; ++i) {
        Object* body = game::get(game::item(doors, i), "get_GameObject");
        game::Vec3 at;
        if (!body || !game::position(body, at)) continue;
        const std::string name = game::get_text(body, "get_Name");
        for (const std::string& area : here) for (const auto& d : g_story.maps().at(area)->doors()) votes[area] += d.name == name && distance(d.at, {at.x, at.y, at.z}) < 1.5f;
    }
    const std::string before = g_area;
    g_area = *std::max_element(here.begin(), here.end(), [&](const auto& a, const auto& b) { return std::pair(votes[a], a == before) < std::pair(votes[b], b == before); });
    if (g_area != before) log_write("list: area %s, %d doors agree", g_area.c_str(), votes[g_area]);
}

std::optional<nav::Seen> g_manual;  // chosen from the list; goes before the objective
uint32_t g_lost_since = 0;

nav::PickList& list() {
    static nav::PickList made([](const std::string& text) { speech::say(text, true); }, [](const nav::Seen& s) { return nav::Guide::direction(g_live, s.at); });
    return made;
}

constexpr const char* kObjective = "objective";

// Where to stand for a thing; for one high up on a shelf or a wall, the floor below it.
Spot stand_for(const nav::WalkMap& map, Spot at) {
    const Spot first = map.beside(at);
    if (map.cell_at(first) != nav::kNone) return first;
    for (int down = 0; down < 3; ++down) {
        at.y -= 1;
        if (const Spot below = map.beside(at); map.cell_at(below) != nav::kNone) return below;
    }
    return first;
}

void fill_list() {
    auto things = surroundings::seen();
    if (!g_shown.text.empty()) {  // only the one the game shows now: later ones would give the story away
        nav::Seen o{kObjective, nav::Group::Objectives, g_shown.text, {}};
        using nav::Step;
        const Step::Kind kind = g_shown.step.kind;
        if (kind != Step::None) o.at = g_shown.step.at;
        else if (g_shown.nearest) o.at = g_shown.nearest->at;
        else o.placed = false;
        if (kind == Step::Passage) o.name += ", next area";
        if (kind == Step::Goal && !g_shown.step.words.empty()) o.name += ", first: " + g_shown.step.words;
        if (g_shown.step.kind == Step::None && !g_hint.empty()) o.name += ", " + g_hint;
        if (kind == Step::Key) o.name += ", first an item for a locked door";
        if (kind == Step::Door) o.name += ", first a locked door that can be opened";
        things.push_back(std::move(o));
    }
    if (const auto at = g_story.maps().find(g_area); at != g_story.maps().end()) {
        // One search from the player outwards gives all distances; whether one gets there is asked in the walking direction, as ledges only lead down.
        const nav::WalkMap& map = *at->second;
        nav::WalkMap::Closed none;
        none.through = true;
        const auto field = map.field(g_live.feet, none);
        // As the guide would lead: round what is locked. Through it only where there is no other way.
        nav::WalkMap::Closed real;
        real.doors = g_closed[g_area];
        const auto walk = map.field(g_live.feet, real);
        const auto reach = map.reach(g_live.feet, none);
        for (nav::Seen& s : things) {
            if (!s.placed) continue;
            const Spot stand = stand_for(map, s.at);
            const int cell = map.cell_at(stand);
            if (cell != nav::kNone && reach.cells[cell]) {
                s.metres = std::min(map.metres(walk, stand), nav::kNoWay);
                if (s.metres >= nav::kNoWay) s.metres = std::min(map.metres(field, stand), nav::kNoWay);
            }
        }
    }
    list().set(std::move(things));
}

void drop_choice(uint32_t now) {
    g_manual.reset();
    guide().stop();
    g_step = {};
    g_next_plan = now + 1500;
}

void lead_to(const nav::Seen& s, uint32_t now) {
    g_manual = s;
    const auto map = g_story.maps().at(g_area);
    guide().stop();
    guide().set_map(map);
    guide().set_closed(g_closed[g_area]);
    guide().set_door_words([map](int d) { return door_words(*map, d); });
    guide().start({"list " + s.id, s.name, stand_for(*map, s.at), s.group == nav::Group::Items || s.group == nav::Group::Collectibles}, now);
}

// What can be taken or used now. The game shows a sign for it; here it is spoken.
std::vector<surroundings::Reach> g_in_reach;
void tell_reach(uint32_t now) {
    static std::map<std::string, uint32_t> last;  // when it was offered last: turning about must not repeat it
    g_in_reach = g_live.free ? surroundings::within_reach() : std::vector<surroundings::Reach>{};
    for (const auto& r : g_in_reach) {
        const auto before = last.find(r.id);
        const bool again = before != last.end() && now - before->second < 1500;
        last[r.id] = now;
        if (again) continue;
        speech::say(r.name + ", " + (r.prompt.empty() ? game::spoken("<ICON R_D>") : r.prompt), false);
        log_write("reach: %s, %s", r.name.c_str(), r.id.c_str());
        if (r.item && g_manual && g_manual->group == nav::Group::Items && distance(g_manual->at, r.at) < 1.2f) drop_choice(now), g_next_plan = now + 3000;
        else if (r.item && !g_manual && guide().on() && std::hypot(g_step.at.x - r.at.x, g_step.at.z - r.at.z) < 1) guide().stop(), g_arrived_at = g_live.feet;
    }
}

// Things seen nearby, the nearest in turn. Each kind has its own sound, rhythm and volume.
struct Cue { const std::vector<float>& sound; settings::Which volume; float within; size_t most; uint32_t round; enum Kind { Items, Ladders, Others } kind; uint32_t next = 0; size_t turn = 0; };
void sound_near(Cue& cue, const std::vector<nav::Seen>& seen, uint32_t now) {
    if (static_cast<int32_t>(now - cue.next) < 0 || !settings::get(cue.volume)) return;
    std::vector<nav::Seen> near_things;
    for (nav::Seen s : seen) {
        s.metres = distance(s.at, g_live.feet);
        const Cue::Kind kind = s.group == nav::Group::Items || s.group == nav::Group::Collectibles ? Cue::Items : s.ladder ? Cue::Ladders : Cue::Others;
        if (kind == cue.kind && s.group != nav::Group::Objectives && s.group != nav::Group::Signs && s.metres < cue.within && std::abs(s.at.y - g_live.feet.y) < 2.5f) near_things.push_back(std::move(s));
    }
    cue.next = now + 700;
    if (near_things.empty()) return;
    std::sort(near_things.begin(), near_things.end(), [](const auto& a, const auto& b) { return a.metres < b.metres; });
    const size_t n = std::min(near_things.size(), cue.most);
    sound_at(cue.sound, near_things[cue.turn++ % n].at, cue.volume);
    cue.next = now + static_cast<uint32_t>(cue.round / n);
}
void sound_things(uint32_t now) {
    // Doors and devices stay where they are, unlike items that get taken: fewer of them and more rarely, or they would never be quiet.
    // A ladder sounds without a gap: its sound is 1.3 seconds long.
    static Cue items{g_item, settings::ItemVolume, 8, 3, 2100, Cue::Items}, things{g_thing, settings::ThingVolume, 6, 2, 3000, Cue::Others}, ladders{g_ladder, settings::ThingVolume, 8, 1, 1300, Cue::Ladders};
    if (!g_live.free || g_aiming) return;
    if (static_cast<int32_t>(now - items.next) < 0 && static_cast<int32_t>(now - things.next) < 0 && static_cast<int32_t>(now - ladders.next) < 0) return;
    const auto seen = surroundings::seen();
    sound_near(items, seen, now);
    sound_near(things, seen, now);
    sound_near(ladders, seen, now);
}

// The pickup button: takes what is within reach, otherwise leads to the nearest item seen.
void pick_up(uint32_t now) {
    if (!g_in_reach.empty()) { pad_input::press_pick(); log_write("reach: pickup button"); return; }
    locate(g_live.feet);
    fill_list();
    const nav::Seen* item = list().nearest(nav::Group::Items);
    if (!item) speech::say("No item seen nearby", true);
    else if (item->metres >= nav::kNoWay || g_area.empty()) speech::say(item->name + ", no way known", true);
    else lead_to(nav::Seen(*item), now);
}

constexpr const char* kStates[] = {"Fine", "Caution", "Danger", "Poison", "Dead"};  // SurvivorDefine.Vital

// Also while grabbed, aiming or at a puzzle: that is when nobody can press a button for it.
void watch_health(uint32_t now) {
    static Object* who = nullptr;  // only compared: another person or a loaded game starts anew
    static int said = -1, seen = -1;
    static uint32_t since = 0;
    if (!game::get_bool(game::singleton("app.ropeway.gamemastering.MainFlowManager"), "get_IsInGameNotPause", false)) { seen = -1; return; }
    Object* player = game::get(game::singleton("app.ropeway.PlayerManager"), "get_CurrentPlayerCondition");
    int state = -1;
    if (!game::get_int(player, "get_DisplayVital", state) || state < 0 || state >= static_cast<int>(std::size(kStates))) { seen = -1; return; }
    if (player != who) who = player, said = seen = -1;
    if (state != seen) seen = state, since = now;
    if (now - since < 250 || state == said) return;
    const bool first = said < 0;
    said = state;
    if ((first && state == 0) || state == 4) return;  // the game shows a death itself
    log_write("health: changed to %d", state);
    if (settings::get(settings::HealthCalls)) speech::say(std::string("Health, ") + kStates[state], false);
}

// What the picture of the heart rate in the inventory shows, never the number behind it.
void say_health() {
    Object* player = game::get(game::singleton("app.ropeway.PlayerManager"), "get_CurrentPlayerCondition");
    int state = -1;
    const bool known = game::get_int(player, "get_DisplayVital", state) && state >= 0 && state < static_cast<int>(std::size(kStates));
    log_write("health: state %d", state);
    speech::say(known ? std::string("Health, ") + kStates[state] : "Health not known", true);
}

// The weapon in hand with its ammunition, and the sub-weapon: a knife with what is left of it, or the number of grenades.
void say_weapons() {
    Object* inventory = game::get(game::singleton("app.ropeway.gamemastering.InventoryManager"), "get_CurrentInventory");
    std::string line;
    const auto add = [&](const std::string& part) { line += (line.empty() ? "" : ", ") + part; };
    const auto name_of = [](Object* slot) { return !slot || game::get_bool(slot, "get_IsBlank", true) ? std::string() : game::spoken(game::get_text(game::get(slot, "get_Stock"), "getName")); };
    int number = 0;
    Object* hand = game::get(inventory, "get_MainSlot");
    if (const std::string name = name_of(hand); !name.empty()) {
        add(name);
        if (game::get_int(hand, "get_Number", number)) add(std::to_string(number) + " loaded");
        if (game::get_int(inventory, "get_MainSlotSurplusBulletNumber", number) && number >= 0) add(std::to_string(number) + " in reserve");
    }
    Object* sub = game::get(inventory, "get_SubSlot");
    if (const std::string name = name_of(sub); !name.empty()) {
        if (!line.empty()) line += ". ";
        line += name;
        const std::string wear = game::wear(sub);
        if (!wear.empty()) add(wear);
        else if (game::get_int(sub, "get_Number", number)) add(std::to_string(number));
    }
    float ratio = -1;
    int most = -1;
    game::get_float(sub, "get_RemainingRatio", 0, 1, ratio), game::get_int(sub, "get_MaxNumber", most);
    log_write("weapons: sub-weapon ratio %.2f of %d", ratio, most);
    speech::say(inventory ? line.empty() ? "No weapon equipped" : line : "Weapons not known", true);
}

// A typewriter or an item box within a short walk is in the list without having been looked at. On foot, so not through a wall or a locked door.
constexpr float kShortWalk = 30;
void notice_landmarks(uint32_t now) {
    static uint32_t next = 0;
    if (static_cast<int32_t>(now - next) < 0) return;
    next = now + 1500;
    const auto near_by = surroundings::landmarks_near(g_live.feet);
    if (near_by.empty()) return;
    locate(g_live.feet);
    const auto at = g_story.maps().find(g_area);
    if (at == g_story.maps().end()) return;
    nav::WalkMap::Closed shut;
    shut.doors = g_closed[g_area];
    const auto field = at->second->field(g_live.feet, shut);
    for (const nav::Seen& s : near_by) if (at->second->metres(field, stand_for(*at->second, s.at)) < kShortWalk) surroundings::reveal(s.id);
}

void use_list(uint32_t now) {
    const auto p = pad_input::take();
    if (p.pick) pick_up(now);
    if (p.health) say_health();
    if (p.weapon) say_weapons();
    if (p.opened) { locate(g_live.feet); fill_list(); list().open(); }
    if (list().is_open()) {
        static uint32_t next = 0;
        if (static_cast<int32_t>(now - next) >= 0) next = now + 1000, fill_list();
        if (p.up) list().change_group(-1);
        if (p.down) list().change_group(1);
        if (p.left) list().step(-1);
        if (p.right) list().step(1);
        if (p.stick) {
            const nav::Seen* s = list().chosen();
            if (!s) speech::say("Nothing seen yet", true);
            else if (s->id == kObjective) {
                const bool stop = following() && !g_manual;
                g_manual.reset();
                g_wish = !stop;
                g_told_no_way = false;
                forget();
                g_arrived_at = {1e6f, 0, 0};
                g_next_plan = now;
                if (stop) speech::say("Stopped", true);
                else if (!s->placed) speech::say(s->name + ", place not known", true);
            }
            else if (g_manual && g_manual->id == s->id) { speech::say("Stopped", true); drop_choice(now); }
            else if (s->metres >= nav::kNoWay || g_area.empty()) speech::say(s->name + ", no way known", true);
            else {
                lead_to(*s, now);
            }
        }
    }
    if (p.closed) list().close();
}

// Reads the game. False when there is nothing to guide.
bool look_at_player() {
    Object* flow = game::singleton("app.ropeway.gamemastering.MainFlowManager");
    Object* player = game::get(game::singleton("app.ropeway.PlayerManager"), "get_CurrentPlayerCondition");
    Object* cameras = game::singleton("app.ropeway.camera.CameraSystem");
    if (!game::get_bool(flow, "get_IsInGame", false) && !game::get_bool(flow, "get_IsInPause", false)) { surroundings::forget(); enemies::forget(); g_seen_doors.clear(); g_clear.reset(); g_hint.clear(); g_told_no_way = false; g_manual.reset(); forget(); return false; }
    game::Vec3 at, look;
    if (!game::get_bool(flow, "get_IsInGameNotPause", false) || !game::position(game::get(player, "get_GameObject"), at) || !game::get_vec3(cameras, "get_CameraDirection", look)) return false;
    if (std::abs(at.x) + std::abs(at.y) + std::abs(at.z) < 0.01f) return false;  // exactly 0: still loading
    nav::Live live;
    live.free = !game::get_bool(player, "get_IsEvent", false) && !game::get_bool(player, "get_IsJack", false);
    live.feet = {at.x, at.y, at.z};
    live.yaw = std::atan2(look.x, look.z);
    reframework::InvokeRet axis;
    if (game::call(game::get(game::singleton("app.ropeway.InputSystem"), "get_ActiveUserDevice"), "get_AxisL", axis)) {
        float stick[2];
        memcpy(stick, axis.bytes.data(), sizeof stick);
        live.pushing = std::hypot(stick[0], stick[1]) > 0.5f && !game::get_bool(player, "get_InOperableGimmick", false);  // at a lever or a puzzle the stick does not walk
    }
    g_live = live;
    g_aiming = game::get_bool(player, "get_IsHold", false) || game::get_bool(player, "get_IsHoldStart", false);
    pad_input::allow(live.free && !g_aiming);
    return true;
}

}  // namespace

void on_frame() {
    if (!g_loaded) return;
    const uint32_t now = GetTickCount();
    watch_health(now);
    test_mode::on_frame(now);
    if (!look_at_player() || puzzles::in_use()) { g_late_answer |= g_waiting; pad_input::allow(false); pad_input::take(); list().close(); return; }
    keep_clear(g_live.feet);
    spatial::set_listener({g_live.feet.x, g_live.feet.y + kEarHeight, g_live.feet.z}, g_live.yaw);
    surroundings::on_frame(g_live.feet, g_live.pushing, g_area, g_live.free);
    if (g_live.free) notice_landmarks(now);
    tell_reach(now);
    use_list(now);
    sound_things(now);
    if (g_live.free && (settings::get(settings::EnemyVolume) || settings::get(settings::HapticVision) || settings::get(settings::StickySights)))  // sound_at keeps quiet at volume 0
        if (const auto beep = enemies::on_frame(g_live.feet, g_aiming, now)) sound_at(g_aiming ? g_enemy : g_enemy_near, beep->at, settings::EnemyVolume);

    static bool was_on = false;
    static int setting = -1;
    if (const int s = settings::get(settings::ObjectiveBeacon); s != setting) setting = s, g_wish.reset();  // the setting was changed: it counts again
    const bool on = following();
    if (on && !was_on) g_hint.clear(), g_told_no_way = false, g_step = {}, g_arrived_at = {1e6f, 0, 0}, g_next_plan = now;
    if (!on && was_on && !g_manual) forget();
    was_on = on;
    static bool charge = false;  // test 25: "barricade, 1 metre, ahead" while the explosive on it was counting down
    if (puzzles::charge_ticks()) {
        if (!charge) g_late_answer = g_waiting, forget();
        charge = true, g_next_plan = now + 1500;
        return;
    }
    charge = false;
    if (g_manual) {
        std::lock_guard lock(g_mutex);
        if (g_answer) g_answer.reset(), g_waiting = g_late_answer = false;  // too late, something else was chosen
    } else {  // without the beacon too: the list shows where the objective is
        take_answer(now, g_live);
        if (g_live.free && !g_waiting && static_cast<int32_t>(now - g_next_plan) >= 0) { g_next_plan = now + kPlanEvery; ask(g_live.feet); }
    }
    const bool before = guide().on();
    guide().tick(g_live, now);
    // A chosen place must not keep the objective silent for ever once its way is lost, for example after going over into another area.
    if (!g_manual || !g_live.free || !guide().lost()) g_lost_since = now;
    else if (now - g_lost_since > 6000) { drop_choice(now); return; }
    if (!before || guide().on()) return;
    g_arrived_at = g_live.feet;  // arrived
    if (g_manual) { drop_choice(now); g_next_plan = now + 3000; }
    else if (g_step.kind == nav::Step::Passage) g_next_plan = now;
}
}  // namespace re2a::auto_nav
