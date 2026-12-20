// SPDX-License-Identifier: GPL-3.0-only
#include "option_page.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <iterator>

#include "log.h"
#include "settings.h"

namespace re2a::option_page {
using game::Object;
using reframework::API;
namespace {
constexpr const char* kBehavior = "app.ropeway.gui.OptionBehavior";
constexpr const char* kNode = "app.ropeway.gui.OptionBehavior.Node";
constexpr const char* kIds = "app.ropeway.OptionManager.ID";
constexpr const char* kModes = "app.ropeway.gui.OptionBehavior.ItemMode";

struct Row { const char* id; const char* name; const char* help; };  // id: a number of the game's list that it does not use itself
constexpr Row kRows[settings::Count] = {
    {"PC_3", "Objective Beacon", "A sound leads you to the current objective."},
    {"PC_4", "Beacon Volume", "Volume of the sound that leads the way."},
    {"PC_5", "Arrival Volume", "Volume of the sound when you have arrived."},
    {"PC_6", "Item Volume", "Volume of the sound of items, documents and collectibles nearby."},
    {"PC_9", "Door and Object Volume", "Volume of the sounds of doors, ladders and things to use nearby, once you have seen them."},
    {"PC_7", "Enemy Volume", "Volume of the sound of the nearest enemy, faster as it comes closer. Also of the height hum and the clicks while you aim."},
    {"PC_8", "Sound for Enemies on the Floor", "On: an enemy that lies on the floor but is still alive keeps its sound. Off: it is silent until it crawls or gets up."},
    {"_PC_DEL_2", "Announce Health Changes", "Says your health by itself when it changes, such as Caution or Danger. R1 and Triangle says it at any time."},
    {"TMP_0", "Haptic Vision", "Feel the game in the motors of a DualSense controller. It has to be connected by USB cable."},
    {"TMP_1", "Haptic Strength", "How strong everything from Haptic Vision feels."},
    {"TMP_2", "Aiming Feel", "What your hands feel while you aim. Textures: air as the sights pass near an enemy, on the side to turn to. A click and sand: a shot would hit. A double tick and ticking: on the part you chose. Heartbeat: faster is warmer, quick and steady would hit, racing is on the part you chose."},
    {"TMP_3", "Aiming Target", "The part of the enemy you are led to while you aim. If it is hidden, the nearest part you can hit is used."},
    {"_PC_DEL_3", "Sticky Sights", "While you aim, the sights move more slowly on an enemy, so that you can notice it and stop. You still do all the aiming."},
    {"TMP_4", "Height Hum", "While you aim near an enemy, a hum tells the height. Higher: aim higher. Lower: aim lower. Silent: a shot would hit. 3D comes from where the enemy is, Plain only leans to its side."},
    {"_PC_DEL_0", "Enemy Down Thud", "A thud in your hands when an enemy drops to the floor, on its side and stronger the nearer it is. It does not tell whether the enemy is dead."},
    {"_PC_DEL_1", "Enemy Getting Up", "A scrape and rising ticks in your hands when an enemy gets up from the floor, on its side and stronger the nearer it is."},
    {"TMP_5", "Game Rumble While Playing", "The game's own rumble, such as gunshots. It can drown Haptic Vision. Rumble in cutscenes always stays on."},
    {"TMP_6", "Gyro Aiming", "While you aim, turning or tilting the controller moves the sights."},
    {"TMP_7", "Gyro Speed", "How far the sights move when you turn the controller."},
};
// Words in place of numbers, in the order of settings::Target, Feel and Hum.
struct Words { settings::Which row; const char* word[3]; };
constexpr Words kWords[] = {{settings::AimTarget, {"Chest", "Head", "Legs"}}, {settings::AimFeel, {"Off", "Textures", "Heartbeat"}}, {settings::HeightHum, {"Off", "Plain", "3D"}}};
struct Page { const char* title; const char* help; int first, end; };
constexpr int kPages = 2;
constexpr Page kPage[kPages] = {{"Accessibility", "Sounds and guidance for blind players.", 0, settings::kFirstHaptic}, {"Haptic Vision", "Feel the game in your hands, with a DualSense controller on a USB cable.", settings::kFirstHaptic, settings::Count}};
constexpr int kFirstRow = 100;  // numbers of our texts: 0 and 1 for the first page, 2 and 3 for the second; then rows

void (*g_changed)(int) = nullptr;
std::atomic<bool> g_ready = false;
std::atomic<int> g_ours = -1;   // the page of ours the cursor is on
int g_ids[settings::Count];
Object* g_list = nullptr;       // our list of nodes, with the rows of the page g_filled
bool g_made[kPages] = {};
int g_filled = -1;
Object* g_nodes[settings::Count];
Object* g_game_rows = nullptr;  // the audio page's own list
Object* g_options = nullptr;    // the options screen last seen
Object* g_redraw = nullptr;     // options whose rows were exchanged but not drawn again yet

// Our ids: 12 fixed bytes and a number, see kFirstRow.
std::array<uint8_t, 16> guid(int number) {
    std::array<uint8_t, 16> id{'R', 'E', '2', 'A', 0x6b, 0x1d, 0x4c, 0x5e, 0x9a, 0x31, 0x77, 0xc2, 0, 0, 0, 0};
    memcpy(id.data() + 12, &number, 4);
    return id;
}
int number_of(const void* id) {
    if (!id || memcmp(id, guid(0).data(), 12)) return -1;
    int n;
    memcpy(&n, static_cast<const char*>(id) + 12, 4);
    return n;
}
int constant(const char* type, const char* name) {
    auto* field = API::get()->tdb()->find_field(type, name);
    const void* at = field ? field->get_init_data() : nullptr;
    return at ? *static_cast<const int*>(at) : -1;
}
int which(int id) {
    if (g_ready) for (int i = 0; i < settings::Count; ++i) if (g_ids[i] == id) return i;
    return -1;
}

// A second node with everything the first one has.
Object* copy(Object* node) {
    auto* type = node->get_type_definition();
    auto* made = type->create_instance(0);
    if (!made) made = type->create_instance(1);
    if (!made) { log_write("options: the game makes no new row"); return nullptr; }
    made->add_ref();
    for (auto* field : type->get_fields()) {
        if (!field || field->is_static() || !field->get_type()) continue;
        void* from = field->get_data_raw(node, false);
        void* to = field->get_data_raw(made, false);
        if (!from || !to) return nullptr;
        if (field->get_type()->is_valuetype()) memcpy(to, from, field->get_type()->get_valuetype_size());
        else {
            Object* held = *static_cast<Object**>(from);
            if (held) held->add_ref();
            *static_cast<Object**>(to) = held;
        }
    }
    return made;
}
template <class T> bool put(Object* node, const char* field, const T& value) {
    auto* at = node->get_field<T>(field);
    if (at) *at = value;
    return at != nullptr;
}
// The row for on and off counts the place in its list, and "On" comes first there (test 15: the labels were the wrong way round).
int shown_value(int row, int value) { return settings::most(static_cast<settings::Which>(row)) == 1 ? 1 - value : value; }
bool name_node(Object* node, int name, int help) { return put(node, "CommandGuid", guid(name)) && put(node, "GuideGuid", guid(help)) && put(node, "SubCommandGuid", std::array<uint8_t, 16>{}); }

Object* node_where(Object* list, const char* field, int value) {
    for (int i = 0, n = game::count(list); i < n; ++i) if (Object* node = game::item(list, i); node && game::int_field(node, field, -1) == value) return node;
    return nullptr;
}
bool add(Object* list, Object* node) { reframework::InvokeRet out; return game::call(list, "Add", {node}, out); }

// An empty list of the right kind. The framework cannot make every kind itself (test 11), so the game's list is asked first.
Object* new_list(Object* options) {
    Object* pattern = game::object_field(options, "AudioCommandList");
    reframework::InvokeRet out;
    if (game::call(pattern, "GetRange", {(void*)0, (void*)0}, out) && out.ptr && out.ptr != pattern) { log_write("options: list made by GetRange"); return static_cast<Object*>(out.ptr); }
    for (const int simple : {0, 1}) {
        Object* made = pattern ? pattern->get_type_definition()->create_instance(simple) : nullptr;
        if (made && game::call(made, ".ctor", out) && game::count(made) == 0) { log_write("options: list made new, way %d", simple); return made; }
    }
    // The page for moving saves between consoles does not exist on PC; its list lies idle.
    Object* idle = game::object_field(options, "CrossSaveCommandList");
    if (idle && game::call(idle, "Clear", out)) { log_write("options: idle list used"); return idle; }
    return nullptr;
}

bool make_page(Object* options, int page) {
    const int slider = constant(kModes, "SLIDER");
    Object* slider_row = node_where(game::object_field(options, "AudioCommandList"), "ItemModeValue", slider);
    Object* switch_row = node_where(game::object_field(options, "ControlsCommandList"), "Id", constant(kIds, "ControllerVibration"));
    if (slider_row && switch_row && !g_list && (g_list = new_list(options))) g_list->add_ref();
    if (!slider_row || !switch_row || !g_list) { log_write("options: no pattern for our rows (slider %d, switch %d, list %d)", slider_row != nullptr, switch_row != nullptr, g_list != nullptr); return false; }
    for (int i = kPage[page].first; i < kPage[page].end; ++i) {
        const int most = settings::most(static_cast<settings::Which>(i));
        g_ids[i] = constant(kIds, kRows[i].id);
        Object* row = copy(most > 1 ? slider_row : switch_row);
        if (g_ids[i] < 0 || !row || !name_node(row, kFirstRow + 2 * i, kFirstRow + 1 + 2 * i) || !put(row, "Id", g_ids[i]) || !put(row, "Index", i - kPage[page].first) || (most > 1 && !put(row, "SliderMax", most))) { log_write("options: row %d could not be made", i); return false; }
        g_nodes[i] = row;
    }
    g_made[page] = true;
    return true;
}

// Both pages use one list: the game has only one to spare (test 21: both pages showed the rows of the second).
bool fill(int page) {
    const int wanted = kPage[page].end - kPage[page].first;
    if (g_filled == page && game::count(g_list) == wanted) return false;
    reframework::InvokeRet out;
    game::call(g_list, "Clear", out);
    for (int i = kPage[page].first; i < kPage[page].end; ++i) add(g_list, g_nodes[i]);
    g_filled = page;
    log_write("options: rows of %s put in, now %d", kPage[page].title, game::count(g_list));
    return true;
}

// Adds our entry behind the game's own ones, whenever the game has made its lists anew.
void extend(Object* options) {
    Object* main = game::object_field(options, "MainCommandList");
    const int n = game::count(main);
    if (n <= 0) return;
    for (int i = 0; i < n; ++i) if (number_of(game::item(main, i) ? game::item(main, i)->get_field<char>("CommandGuid") : nullptr) == 0) return;
    Object* audio = node_where(main, "ListModeValue", constant("app.ropeway.gui.OptionBehavior.ListMode", "AUDIO"));
    static bool gave_up[kPages] = {};
    for (int page = 0, at = n; page < kPages; ++page) {  // a page that cannot be made does not cost the other
        if (gave_up[page]) continue;
        if (!g_made[page] && !make_page(options, page)) { gave_up[page] = true; continue; }
        Object* entry = audio ? copy(audio) : nullptr;
        if (!entry || !name_node(entry, 2 * page, 2 * page + 1) || !put(entry, "Index", at) || !add(main, entry)) { log_write("options: our entry could not be added (audio page %s)", audio ? "found" : "not found"); return; }
        ++at;
        g_ready = true;
        log_write("options: %s added as %d", kPage[page].title, at);
    }
}

bool is_ours(Object* list) { return list && list == g_list; }

// The audio page shows our rows exactly while the main cursor is on our entry.
void choose_rows(Object* options) {
    if (!g_ready || !options) return;
    if (g_options != options) {  // kept alive: the game may write a value after it has closed the screen
        options->add_ref();
        if (g_options) g_options->release();
        g_options = options;
    }
    if (game::get_bool(options, "get_IsCurrentSelectorMain", false)) {
        Object* list = game::get(options, "get_CurrentCommandList");
        int cursor = -1;
        if (!list || !game::get_int(options, "get_Cursor", cursor) || cursor < 0 || cursor >= game::count(list)) return;
        Object* node = game::item(list, cursor);
        const int number = node ? number_of(node->get_field<char>("CommandGuid")) : -1;
        g_ours = number >= 0 && number < 2 * kPages && g_made[number / 2] ? number / 2 : -1;
    }
    auto** field = options->get_field<Object*>("AudioCommandList");
    if (!field) return;
    if (*field && !is_ours(*field) && *field != g_game_rows) { g_game_rows = *field; g_game_rows->add_ref(); }  // the game made a new one
    Object* wanted = g_ours >= 0 ? g_list : g_game_rows;
    if (g_ours >= 0 && fill(g_ours)) g_redraw = options;
    if (wanted && *field != wanted) { wanted->add_ref(); *field = wanted; g_redraw = options; }
}

constexpr int go_on = REFRAMEWORK_HOOK_CALL_ORIGINAL, skip = REFRAMEWORK_HOOK_SKIP_ORIGINAL;
thread_local Object* t_options = nullptr;
thread_local int t_asked = -1;

int before_page(int argc, void** argv, REFrameworkTypeDefinitionHandle*, unsigned long long) { if (argc > 1) choose_rows(static_cast<Object*>(argv[1])); return go_on; }
int before_lists(int argc, void** argv, REFrameworkTypeDefinitionHandle*, unsigned long long) {
    t_options = argc > 1 ? static_cast<Object*>(argv[1]) : nullptr;
    // The game may clear and refill its lists: it must find its own one.
    if (auto** field = t_options ? t_options->get_field<Object*>("AudioCommandList") : nullptr; field && is_ours(*field) && g_game_rows) g_game_rows->add_ref(), *field = g_game_rows;
    g_ours = -1;
    return go_on;
}
void after_lists(void**, REFrameworkTypeDefinitionHandle, unsigned long long) { if (t_options) extend(t_options); t_options = nullptr; }
int before_get(int argc, void** argv, REFrameworkTypeDefinitionHandle*, unsigned long long) {
    t_asked = argc > 2 ? which(static_cast<int>(reinterpret_cast<intptr_t>(argv[2]))) : -1;
    return t_asked >= 0 ? skip : go_on;
}
void after_get(void** result, REFrameworkTypeDefinitionHandle, unsigned long long) {
    if (t_asked >= 0 && result) *result = reinterpret_cast<void*>(static_cast<intptr_t>(shown_value(t_asked, settings::get(static_cast<settings::Which>(t_asked)))));
    t_asked = -1;
}
int before_set(int argc, void** argv, REFrameworkTypeDefinitionHandle*, unsigned long long) {
    const int row = argc > 3 ? which(static_cast<int>(reinterpret_cast<intptr_t>(argv[2]))) : -1;
    if (row < 0) return go_on;
    const int value = shown_value(row, static_cast<int>(reinterpret_cast<intptr_t>(argv[3])));
    const int had = settings::get(static_cast<settings::Which>(row));
    if (value == had) return skip;
    // Only a change made on our page counts: not "Default", not loading, not what the game may write while its page closes.
    constexpr int circle = 128 | 262144;
    int buttons = 0;
    game::get_int(game::get(game::singleton("app.ropeway.InputSystem"), "get_ActiveUserDevice"), "get_Button", buttons);
    const bool main = game::get_bool(g_options, "get_IsCurrentSelectorMain", false), wanted = g_ours >= 0 && !main && !(buttons & circle);
    log_write("options: %s from %d to %d, %s (ours %d, main list %d, buttons %x)", kRows[row].name, had, value, wanted ? "taken" : "ignored", g_ours.load(), main, buttons);
    if (wanted) {
        settings::set(static_cast<settings::Which>(row), value);
        if (g_changed) g_changed(row);
    }
    return skip;
}
// The game fills the rows on the screen once, when the options open (test 13: our page kept the audio page's names and length).
void after_update(void**, REFrameworkTypeDefinitionHandle, unsigned long long) {
    Object* options = g_redraw;
    g_redraw = nullptr;
    if (!options || options != g_options) return;  // of a screen that is closed
    reframework::InvokeRet out;
    const bool ok = game::call(options, "initListSub", out);
    Object* shown = game::object_field(options, "SelectorAudio");
    int drawn = -1, most = -1;
    game::get_int(shown, "get_ItemCount", drawn);
    game::get_int(shown, "get_ItemMax", most);
    log_write("options: rows drawn again for %s: %s, %d drawn, %d in all, %d wanted", g_ours >= 0 ? kPage[g_ours].title : "Audio", ok ? "done" : "FAILED", drawn, most, game::count(game::object_field(options, "AudioCommandList")));
}
void nothing(void**, REFrameworkTypeDefinitionHandle, unsigned long long) {}

bool hook(const char* type, const char* method, REFPreHookFn before, REFPostHookFn after) {
    auto* at = API::get()->tdb()->find_method(type, method);
    const bool ok = at && at->get_function_raw();
    if (ok) at->add_hook(before, after, false);
    log_write("options: hook %s %s", method, ok ? "set" : "NOT FOUND");
    return ok;
}
}  // namespace

void start(void (*changed)(int)) {
    g_changed = changed;
    // First the values: without them our rows must not appear, or they would end up in the game's save.
    if (!hook("app.ropeway.OptionManager", "getOptionData", before_get, after_get) || !hook("app.ropeway.OptionManager", "setOptionData", before_set, nothing)) return;
    for (const char* method : {"selectionChangedEventMain", "initListSub", "toAudio"}) hook(kBehavior, method, before_page, nothing);
    hook(kBehavior, "update", before_page, after_update);
    hook(kBehavior, "initCommand", before_lists, after_lists);
}

std::string text_of(const void* id) {
    const int n = number_of(id);
    if (n < 0) return {};
    if (n < 2 * kPages) return n % 2 ? kPage[n / 2].help : kPage[n / 2].title;
    if (const int row = (n - kFirstRow) / 2; n >= kFirstRow && row < settings::Count) return (n - kFirstRow) % 2 ? kRows[row].help : kRows[row].name;
    return {};
}

std::string value_text(int id, int value) {
    const int row = which(id);
    for (const Words& w : kWords) if (w.row == row && value >= 0 && value < static_cast<int>(std::size(w.word))) return w.word[value];
    return {};
}

void write_texts(Object* text) {
    reframework::InvokeRet id, out;
    if (!g_ready || !game::call(text, "get_MessageId", id)) return;
    const std::string words = text_of(id.bytes.data());
    if (words.empty() || game::get_text(text, "get_Message") == words) return;
    game::call(text, "set_Message", {API::get()->create_managed_string(std::wstring(words.begin(), words.end()).c_str())}, out);
}
}  // namespace re2a::option_page
