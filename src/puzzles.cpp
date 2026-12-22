// SPDX-License-Identifier: GPL-3.0-only
#include "puzzles.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "game.h"
#include "log.h"
#include "nav/guide.h"
#include "puzzle_words.h"
#include "speech.h"
#include "surroundings.h"

namespace re2a::puzzles {
namespace {
using game::Object;
using game::Vec3;
using puzzle_words::View;
using puzzle_words::view;

constexpr ULONGLONG kIdle = 100;      // between two searches while nothing is in use
constexpr ULONGLONG kInUse = 50;      // between two looks at the puzzle in use
constexpr ULONGLONG kAbsent = 3000;   // a kind that is not in the loaded part of the world is searched this seldom
constexpr ULONGLONG kEnding = 1500;   // after letting go: the result may still come
constexpr float kReadable = 4;        // metres to a small screen on the wall

// ---- Reading -------------------------------------------------------------------------------------------------------

// One line for each thing that cannot be read. Always false, so that a reader can return it.
bool missing(const char* puzzle, const char* member) {
    static std::set<std::string> told;
    if (told.insert(std::string(puzzle) + "." + member).second) log_write("puzzle: %s: cannot read %s", puzzle, member);
    return false;
}

// Figures whose meaning only a real run can settle. Only when they change; never figures that give a solution away.
void raw(const char* puzzle, const std::string& figures) {
    static std::map<std::string, std::string> last;  // one entry a puzzle
    std::string& before = last[puzzle];
    if (before == figures) return;
    before = figures;
    log_write("puzzle raw: %s: %s", puzzle, figures.c_str());
}
std::string text(const std::vector<int>& numbers) {
    std::string all;
    for (const int i : numbers) all += " " + std::to_string(i);
    return all;
}

void* number(int value) { return (void*)(intptr_t)value; }

bool flag(Object* object, const char* field, bool otherwise = false) {
    const auto* at = object ? object->get_field<bool>(field) : nullptr;
    return at ? *at : otherwise;
}

// The elements of an array of plain values. The framework has no call for them that keeps small values apart from
// objects, so they are read where the game's own code reads them: the length at 0x1c, the elements from 0x20 on. The
// length has to agree with the one the array itself gives.
const char* elements(Object* array, int& count) {
    count = game::count(array);
    if (count <= 0 || count > 256) return nullptr;
    int stored = 0;
    std::memcpy(&stored, (const char*)array + 0x1c, sizeof stored);
    return stored == count ? (const char*)array + 0x20 : nullptr;
}
bool integers(Object* array, std::vector<int>& out) {  // also for enums
    int count = 0;
    const char* at = elements(array, count);
    if (!at) return false;
    out.resize(count);
    std::memcpy(out.data(), at, count * sizeof(int));
    return true;
}
bool list_integers(Object* list, int most, std::vector<int>& out) {  // of a List<Int32>
    out.clear();
    if (!list) return false;
    for (int i = 0, n = std::min(game::count(list), most); i < n; ++i) {
        reframework::InvokeRet value;
        if (!game::call(list, "get_Item", {number(i)}, value)) return false;
        out.push_back((int)value.dword);
    }
    return true;
}
bool digits(const std::vector<int>& values) { return std::all_of(values.begin(), values.end(), [](int d) { return d >= 0 && d <= 9; }); }

std::string name_of(Object* component) { return game::get_text(game::get(component, "get_GameObject"), "get_Name"); }

// ---- Locks and key pads: windows of the game laid over a thing ------------------------------------------------------

namespace result { constexpr int thinking = 1, incorrect = 2, satisfied = 3; }  // RopewayGimmickAttachmentGUI.ResultState

bool read_wheels(Object* lock, int result, View& out) {
    constexpr int success = 5, failure = 6;  // GimmickDialLockBehavior.State
    puzzle_words::Wheels wheels;
    int state = 0;
    if (!integers(game::object_field(lock, "_Input"), wheels.turned)) return missing("wheel lock", "_Input");
    if (!integers(game::object_field(lock, "_CharTypes"), wheels.sets)) return missing("wheel lock", "_CharTypes");
    wheels.chosen = game::int_field(lock, "_CurCylinder", -1);
    if (wheels.chosen < 0) return false;  // put away after opening
    game::get_int(lock, "get_CurState", state);
    wheels.symbols = name_of(lock).find("Hieroglyphic") != std::string::npos;
    wheels.state = state == success || result == result::satisfied  ? puzzle_words::LockState::opened
                   : state == failure || result == result::incorrect ? puzzle_words::LockState::refused
                                                                     : puzzle_words::LockState::turning;
    raw("wheel lock", name_of(lock) + ", sets" + text(wheels.sets) + ", state " + std::to_string(state));
    out = view(wheels);
    return true;
}

bool read_dial(Object* safe, int result, View& out) {
    constexpr int reset = 4;  // GimmickSafeBoxDialBehavior.State
    puzzle_words::Dial dial;
    int state = 0;
    if (!game::get_int(safe, "get_NowNumber", dial.number)) return missing("safe dial", "get_NowNumber");
    if (!game::get_int(safe, "get_DialState", state)) return missing("safe dial", "get_DialState");
    dial.resetting = state == reset, dial.opened = result == result::satisfied, dial.refused = result == result::incorrect;
    out = view(dial);
    return true;
}

bool read_keypad(Object* keys, int result, View& out) {
    constexpr int satisfied = 2, wrong = 3;  // GimmickNumberLockGuiBehavior.State
    puzzle_words::Keypad pad;
    pad.key = game::int_field(keys, "_Cursor", -1);
    if (pad.key < 0) return false;
    const int entered = game::int_field(keys, "UserInputCount", -1), state = game::int_field(keys, "NumberLockState", -1);
    if (entered < 0 || !list_integers(game::object_field(keys, "_UserInput"), entered, pad.entered)) return missing("number keys", "_UserInput");
    if (!digits(pad.entered)) return raw("number keys", "entered" + text(pad.entered)), missing("number keys", "digits of _UserInput");
    reframework::InvokeRet can;
    constexpr int digit_of[] = {7, 8, 9, 4, 5, 6, 1, 2, 3, 0, 0};  // KeyPositionEnum
    for (int key = 0; key < 10; ++key) if (game::call(keys, "canPushKey", {number(key)}, can) && !can.byte) pad.gone.push_back(digit_of[key]);
    if (pad.gone.size() > 3) pad.gone.clear();  // then it only means that no key can be pressed now
    if (pad.key < 11) pad.key_missing = std::count(pad.gone.begin(), pad.gone.end(), digit_of[pad.key]) != 0;
    pad.opened = state == satisfied || result == result::satisfied, pad.refused = state == wrong || result == result::incorrect;
    out = view(pad);
    return true;
}

bool read_signs(Object* keys, int result, View& out) {
    constexpr int failure = 2, success = 3, no_key = 13;  // RoutineType, ButtonType
    puzzle_words::SignPad pad;
    int routine = 0;
    if (!game::get_int(keys, "getCurButton", pad.key)) return missing("keys with signs", "getCurButton");
    if (pad.key >= no_key) pad.key = -1;
    if (!integers(game::object_field(keys, "_NumInputed"), pad.entered)) return missing("keys with signs", "_NumInputed");
    const int entered = game::int_field(keys, "_NumCur", -1);
    if (entered < 0 || entered > (int)pad.entered.size()) return missing("keys with signs", "_NumCur");
    pad.entered.resize(entered);
    if (!digits(pad.entered)) return missing("keys with signs", "digits of _NumInputed");
    game::get_int(keys, "get_Routine", routine);
    pad.accepted = routine == success || result == result::satisfied, pad.refused = routine == failure || result == result::incorrect;
    out = view(pad);
    return true;
}

bool read_attachment(Object* window, View& out) {
    int result = -1;
    if (!game::get_int(window, "get_Result", result)) return missing("lock", "get_Result");
    if (game::is_a(window, "app.ropeway.gimmick.action.GimmickDialLockBehavior")) return read_wheels(window, result, out);
    if (game::is_a(window, "app.ropeway.gui.GimmickSafeBoxDialBehavior")) return read_dial(window, result, out);
    if (game::is_a(window, "app.ropeway.gui.GimmickNumberLockGuiBehavior")) return read_keypad(window, result, out);
    if (game::is_a(window, "app.ropeway.gui.GimmickNumberLockHothouseGuiBehavior2")) return read_signs(window, result, out);
    return missing("lock", game::type_name(window->get_type_definition()).c_str());
}
// A solved lock goes on "executing" for good (lion statue, test 21: the guidance stayed silent after it).
bool attachment_in_use(Object* window, Object*) {
    int result = -1;
    return game::get_bool(window, "get_IsExecuting", false) && !(game::get_int(window, "get_Result", result) && result == result::satisfied);
}

// ---- Things operated where they stand -------------------------------------------------------------------------------

bool body_in_use(Object* body, Object* player) {
    if (game::get_bool(body, "get_IsOccupied", false)) return true;
    reframework::InvokeRet held;
    return player && game::call(body, "checkJackedByThis", {player}, held) && held.byte;
}

// Each of these also counts while the game itself says that the player is at it; how long that lasts is not settled.
bool switchboard_in_use(Object* body, Object* player) {
    constexpr int operate = 1;  // RoutineType
    int state = 0;
    return (game::get_int(body, "get_Rno", state) && state == operate) || body_in_use(body, player);
}
bool shelves_in_use(Object* body, Object* player) { return game::int_field(body, "PlayerHoldID", -1) >= 0 || body_in_use(body, player); }
bool dispenser_in_use(Object* body, Object* player) { return flag(body, "_IsSelecting") || body_in_use(body, player); }

bool read_circuit(Object* body, View& out) {
    constexpr int goal_rows[] = {0, 3};
    puzzle_words::Circuit panel;
    panel.cursor = game::int_field(body, "_CursorPos", -1);
    if (panel.cursor < 0 || panel.cursor > 15) return missing("power panel", "_CursorPos");
    reframework::InvokeRet found;
    if (!game::call(game::object_field(body, "Panels"), "Get", {number(panel.cursor % 4), number(panel.cursor / 4)}, found)) return missing("power panel", "Panels");
    auto* tile = (Object*)found.ptr;
    if (tile) {
        int type = 0;
        if (!game::get_int(tile, "get_Type", type) || type < 0 || type > 6) return missing("power panel", "get_Type");
        if (!game::get_int(tile, "get_TurnLevel", panel.turned)) return missing("power panel", "get_TurnLevel");
        panel.tile = (puzzle_words::Tile)type;
        Object* colours = game::object_field(tile, "Colors");
        for (int i = 0, n = std::min(game::count(colours), 4); i < n; ++i) {
            Object* line = game::item(colours, i);
            panel.lit[i] = game::int_field(line, "Col", 0);  // the game draws by this; "Power" stays 0 up to the first branch
        }
    }
    panel.goal_lights = game::int_field(body, "_GoalLightPow", 0);
    Object* goals = game::object_field(body, "Goals");
    std::string unsettled;
    for (int i = 0, n = std::min(game::count(goals), 2); i < n; ++i) {
        Object* goal = game::item(goals, i);
        if (!flag(goal, "isEnable")) continue;
        panel.goal_rows.push_back(goal_rows[i]);
        panel.goal_lamps = game::int_field(goal, "Color", 0) == 7 ? 3 : 2;  // as many lamps are drawn at the outlet
        unsettled += " row " + std::to_string(goal_rows[i] + 1) + " colour " + std::to_string(game::int_field(goal, "Color", -1));
    }
    raw("power panel goals", unsettled);
    out = view(panel);
    return true;
}

bool read_switchboard(Object* body, View& out) {
    constexpr int correct = 2;  // RoutineType
    puzzle_words::Switchboard board;
    board.cursor = game::int_field(body, "_Cursor", -1);
    Object* values = game::object_field(body, "SwitchParam");
    const char* getters[] = {"get_Switch0", "get_Switch1", "get_Switch2", "get_Switch3"};
    for (int i = 0; i < 4; ++i) {
        reframework::InvokeRet on;
        if (!game::call(body, getters[i], on)) return missing("switchboard", getters[i]);
        board.on[i] = on.byte != 0;
        Object* value = game::item(values, i);
        const auto* amperes = value ? value->get_field<float>("Ampere") : nullptr;
        const auto* volts = value ? value->get_field<float>("Volt") : nullptr;
        if (!amperes || !volts) return missing("switchboard", "SwitchParam");
        // The hands show the sum of the switches that are on, in the game's own code.
        if (board.on[i]) board.amperes += *amperes, board.volts += *volts;
    }
    int state = 0;
    board.works = game::get_int(body, "get_Rno", state) && state == correct;
    raw("switchboard", "state " + std::to_string(state) + ", cursor " + std::to_string(board.cursor));
    // The view is still moving there. Speaking now, the first switch would cut off the words about the gauges.
    if (board.cursor < 0 && !board.works) return false;
    out = view(board);
    return true;
}

bool read_dispenser(Object* body, View& out) {
    // While it pours and turns the figures run; they are said when it stands still.
    if (flag(body, "_IsPouring") || flag(body, "_IsRotating")) return false;
    puzzle_words::Dispenser machine;
    machine.button = game::int_field(body, "_CurCursor", -1);
    if (machine.button < 0) return false;
    std::vector<int> points, levels, most;
    if (!integers(game::get(body, "get_Points"), points) || points.size() < 3) return missing("dispenser", "get_Points");
    if (!integers(game::get(body, "get_SolutionLevel"), levels) || levels.size() < 3) return missing("dispenser", "get_SolutionLevel");
    if (!integers(game::object_field(body, "_MaxLevel"), most) || most.size() < 3) return missing("dispenser", "_MaxLevel");
    int count = 0;
    const char* places = elements(game::object_field(body, "_CylinderPos"), count);  // a vector takes 16 bytes
    if (!places || count < 3) return missing("dispenser", "_CylinderPos");
    float x[3];
    for (int i = 0; i < 3; ++i) {
        if (points[i] < 0 || points[i] > 2) return missing("dispenser", "points");
        std::memcpy(&x[i], places + 16 * points[i], sizeof(float));
    }
    for (int i = 0; i < 3; ++i) {
        const int from_left = (int)std::count_if(x, x + 3, [&](float other) { return other < x[i]; });
        machine.level[from_left] = levels[i], machine.most[from_left] = most[i];
    }
    if (const int line = game::int_field(body, "_CorrectLevel", 0); line > 0) machine.mark = line;  // a line drawn on the glass
    char places_text[80];
    snprintf(places_text, sizeof places_text, "x %.3f %.3f %.3f, points%s", x[0], x[1], x[2], text(points).c_str());
    raw("dispenser", places_text);
    out = view(machine);
    return true;
}

bool read_blocks(Object* body, View& out) {
    puzzle_words::Blocks blocks;
    blocks.place = game::int_field(body, "_CurrentIndex", -1);
    if (blocks.place < 0 || blocks.place > 3) return missing("picture blocks", "_CurrentIndex");
    Object* in_hand = game::object_field(body, "_HaveBlock");
    blocks.held = in_hand != nullptr;
    std::string turns;
    for (int i = 0; i < 4; ++i) {
        reframework::InvokeRet found, kind;
        if (!game::call(body, "getBlockByIndex", {number(i)}, found)) return missing("picture blocks", "getBlockByIndex");
        auto* block = (Object*)found.ptr;
        if (!block && i == blocks.place) block = in_hand;
        if (!block || !flag(block, "IsSet", true)) continue;
        if (!game::call(body, "getBlockTypeByWork", {block}, kind)) return missing("picture blocks", "getBlockTypeByWork");
        blocks.blocks[i] = {(int)kind.dword, game::int_field(block, "Rotate", -1)};
        turns += " " + std::to_string((int)kind.dword) + "/" + std::to_string(blocks.blocks[i].turned);
    }
    raw("picture blocks", turns);
    blocks.solved = flag(game::object_field(body, "_SaveData"), "IsCorrect");
    out = view(blocks);
    return true;
}

bool read_shelves(Object* body, View& out) {
    puzzle_words::Shelves shelves;
    shelves.held = game::int_field(body, "PlayerHoldID", -1);
    Object* all = game::object_field(body, "Shelves");
    const int count = std::min(game::count(all), 8);
    if (!count) return missing("bookshelves", "Shelves");
    for (int i = 0; i < count; ++i) {
        const int place = game::int_field(game::item(all, i), "PositionNum", -1);
        if (place < 0) return missing("bookshelves", "PositionNum");
        shelves.places.push_back(place);
        shelves.no_handle.push_back(flag(game::item(all, i), "isLock"));
    }
    raw("bookshelves", "held " + std::to_string(shelves.held) + ", places" + text(shelves.places));
    if (shelves.held < 0) return false;  // else the shelf taken hold of would cut off the heading
    out = view(shelves);
    return true;
}

// Where the key without a figure goes, when two are missing.
bool spare_key_in_use(Object* body, Object*) {
    constexpr int select = 1;  // RoutineType
    int state = 0;
    return game::get_int(body, "get_Routine", state) && state == select;
}
bool read_spare_key(Object* body, View& out) {
    Object* places = game::object_field(body, "_KeyDatas");
    const int count = game::count(places), chosen = game::int_field(body, "_Cur", -1);
    int digit = -1;
    if (chosen < 0 || chosen >= count || !game::get_int(game::item(places, chosen), "get_Number", digit)) return missing("spare key", "_KeyDatas");
    out = {"Spare key without a figure", std::to_string(chosen), "over the place of key " + std::to_string(digit), "", std::to_string(chosen + 1) + " of " + std::to_string(count), {}, ""};
    return true;
}

// ---- Which puzzle is in use -----------------------------------------------------------------------------------------

struct Kind {
    const char* type;
    bool (*in_use)(Object*, Object* player);
    bool (*read)(Object*, View&);
    ULONGLONG next = 0;
};
Kind g_kinds[] = {{"app.ropeway.gui.RopewayGimmickAttachmentGUI", attachment_in_use, read_attachment},
                  {"app.ropeway.gimmick.action.GimmickCircuitPuzzle", body_in_use, read_circuit},
                  {"app.ropeway.gimmick.action.GimmickMobileBookShelf", shelves_in_use, read_shelves},
                  {"app.ropeway.gimmick.action.GimmickElectricTransformer", switchboard_in_use, read_switchboard},
                  {"app.ropeway.gimmick.action.GimmickWordBlock", body_in_use, read_blocks},
                  {"app.ropeway.gimmick.action.GimmickMedicineMachine", dispenser_in_use, read_dispenser},
                  {"app.ropeway.gimmick.action.GimmickNumberLockSeized", spare_key_in_use, read_spare_key}};

Kind* g_active = nullptr;        // of the table above, never an object of the game
std::string g_active_name;
ULONGLONG g_last_in_use = 0;
game::Vec3 g_begun_at;           // where the player stood then
std::string g_walked_off;        // still "in use" although the player has walked away: does not count until it ends
bool g_in_use = false;
puzzle_words::Teller g_teller;

void say(const std::string& words, bool interrupt) {
    if (!words.empty()) speech::say(words, interrupt);
}

void let_go() {
    g_active = nullptr, g_in_use = false;
    g_teller.reset();
}

// Searches one kind, and speaks the one of it that is in use.
void look(Kind& kind, ULONGLONG now) {
    Object* player = game::get(game::singleton("app.ropeway.PlayerManager"), "get_CurrentPlayerCondition");
    Object* all = game::all_of(kind.type);
    const int count = std::min(game::count(all), 200);
    Object *used = nullptr, *last = nullptr;
    for (int i = 0; i < count && !used; ++i) {
        Object* one = game::item(all, i);
        if (!one) continue;
        if (kind.in_use(one, player)) { if (g_walked_off.empty() || name_of(one) != g_walked_off) used = one; }
        else if (!g_walked_off.empty() && name_of(one) == g_walked_off) g_walked_off.clear();
        else if (g_active == &kind && name_of(one) == g_active_name) last = one;
    }
    kind.next = count ? 0 : now + kAbsent;
    if (used) {
        const std::string name = name_of(used);
        if (g_active != &kind || g_active_name != name) {
            g_teller.reset();
            g_active = &kind, g_active_name = name;
            g_last_in_use = now;
            game::position(game::get(player, "get_GameObject"), g_begun_at);
            log_write("puzzle: %s, %s", game::type_name(used->get_type_definition()).c_str(), name.c_str());
        }
        g_in_use = true;
        // Nobody walks while turning a lock in its own window. Whatever it says, the player is free again.
        if (game::Vec3 at; &kind == &g_kinds[0] && game::position(game::get(player, "get_GameObject"), at) && std::hypot(at.x - g_begun_at.x, at.z - g_begun_at.z) > 1.2f) {
            log_write("puzzle: %s left by walking away", name.c_str());
            g_walked_off = name;
            let_go();
            return;
        }
    } else if (g_active == &kind) {
        g_in_use = false;
        if (!last || now - g_last_in_use > kEnding) { let_go(); return; }
        used = last;  // let go a moment ago: the result may still be shown
    } else return;
    View seen;
    if (!kind.read(used, seen)) return;  // and after 1.5 s of that it no longer counts as in use
    if (g_in_use) g_last_in_use = now;
    if (!g_in_use && seen.outcome.empty()) return;  // the wheels spring back, the cursor goes out: not worth a word
    say(g_teller.tell(seen), true);
}

// ---- In the inventory: things with buttons of their own, and the plate under the trophy ------------------------------

puzzle_words::Teller g_hand_teller;
std::string g_plate;

int columns() {  // the game's own constant for moving up and down; 0 when it cannot be read
    auto* type = reframework::API::get()->tdb()->find_type("app.ropeway.gui.ItemPortableSafeBehavior");
    auto* field = type ? type->find_field("ButtonColumnNum") : nullptr;
    const auto* at = field && field->is_static() ? (const int*)field->get_data_raw(nullptr) : nullptr;
    return at && *at > 0 && *at < 17 ? *at : 0;
}

bool read_button_box(Object* box, View& out) {
    puzzle_words::ButtonBox buttons;
    buttons.button = game::int_field(box, "SelectedCursor", -1);
    if (buttons.button < 0) return missing("button box", "SelectedCursor");
    const auto pressed = [&](int button) {
        reframework::InvokeRet yes;
        return game::call(box, "IsSelectedNumber", {number(button)}, yes) && yes.byte;
    };
    // Each lamp belongs to one button and burns from the moment that button is pressed in its turn. Which lamp burns is
    // all a player sees, so the list is asked only about buttons that are down already; the rest is neither said nor logged.
    std::vector<int> order;
    if (!list_integers(game::get(box, "get_CorrectAnswers"), 16, order) || order.empty()) return missing("button box", "lamps");
    buttons.buttons = (int)order.size(), buttons.columns = columns();
    for (int i = 0; i < buttons.buttons; ++i) buttons.pressed.push_back(pressed(i));
    for (int lamp = 0; lamp < buttons.buttons; ++lamp)
        if (order[lamp] >= 0 && order[lamp] < buttons.buttons && buttons.pressed[order[lamp]]) buttons.lamps_lit.push_back(lamp);
    buttons.opened = flag(box, "IsSatisfy"), buttons.refused = flag(box, "IsIncorrect");
    out = view(buttons);
    return true;
}

bool read_signal(Object* box, View& out) {
    puzzle_words::Signal signal;
    signal.tab = game::int_field(box, "_CorrectIndex", -1);
    if (signal.tab < 0 || signal.tab > 4) return missing("signal box", "_CorrectIndex");
    const char* units[] = {"_UnitA", "_UnitB"};
    // As given to the drawing: own A and B, then the two to reach. get_CurPhaseA is folded, so it also fits where the waves do not.
    int count = 0;
    float phase[4];
    const char* phases = elements(game::object_field(box, "_CurPhase"), count);
    if (!phases || count < 4) return missing("signal box", "_CurPhase");
    std::memcpy(phase, phases, sizeof phase);
    for (int i = 0; i < 2; ++i) {
        Object* unit = game::object_field(box, units[i]);
        signal.steps[i] = game::int_field(unit, "Level", 0), signal.dial[i] = game::int_field(unit, "Phase", -1);
        if (signal.steps[i] <= 0 || signal.dial[i] < 0) return missing("signal box", units[i]);
        // The wave to reach is drawn beside the own one, so whether they lie on each other is seen.
        const float apart = std::fmod(std::abs(phase[i] - phase[i + 2]), 2.0f);  // the waves repeat every 2
        signal.fits[i] = std::isfinite(apart) && std::min(apart, 2 - apart) < 0.02f;
    }
    signal.done = flag(box, "_CurCorrected");
    out = view(signal);
    return true;
}

// Which of the two plates is built into the trophy, when its underside is looked at.
void read_trophy(Object* detail) {
    Object* stock = game::get(detail, "get_SelectStockItem");
    static const std::string trophy = surroundings::message_named("ITEM_NAME_73_426");
    if (trophy.empty()) { missing("trophy", "its name"); return; }
    if (!stock || game::get_text(stock, "getName") != trophy) { g_plate.clear(); return; }
    Object* mesh = game::component(game::get(game::get(detail, "get_ItemModel"), "get_MeshObject"), "via.render.Mesh");
    Object* parts = game::get(mesh, "get_PartsEnable");
    reframework::InvokeRet first, second;
    if (!game::call(parts, "get_Item", {number(1)}, first) || !game::call(parts, "get_Item", {number(2)}, second)) { missing("trophy", "get_PartsEnable"); return; }
    const bool underside = game::get(detail, "get_HitDetailCollision") != nullptr;
    raw("trophy", "parts " + std::to_string(first.byte) + " " + std::to_string(second.byte) + ", at a spot " + std::to_string(underside));
    const std::string words = underside && !first.byte != !second.byte ? puzzle_words::trophy_plate(first.byte ? 0 : 1) : "";
    if (words != g_plate) say(words, false);  // behind the game's own text on it
    g_plate = words;
}

void look_at_hand() {
    Object* all = game::all_of("app.ropeway.gui.NewInventoryDetailBehavior");
    Object* detail = game::count(all) ? game::item(all, 0) : nullptr;
    if (!detail) return;
    read_trophy(detail);
    Object* box = game::get_bool(detail, "get_IsPuzzleMode", false) ? game::object_field(detail, "ItemPuzzle") : nullptr;
    View seen;
    if (box && game::is_a(box, "app.ropeway.gui.ItemPortableSafeBehavior") ? read_button_box(box, seen)
        : box && game::is_a(box, "app.ropeway.gui.ItemCurvePuzzleBehavior") && read_signal(box, seen))
        say(g_hand_teller.tell(seen), true);
    else if (!box) g_hand_teller.reset();
}

// ---- Seen while walking: timers, small screens on the wall, what the EMF Visualizer shows ----------------------------

puzzle_words::Countdown g_escape, g_charge;
static ULONGLONG g_charge_seen = 0;
std::map<std::string, int> g_screens;       // last state of the screens near the player
std::map<std::string, std::string> g_nodes; // cables and motors shown by the visualizer

bool look_at_escape(const Vec3&) {
    Object* all = game::all_of("app.ropeway.gui.CountDownBehavior");
    Object* timer = game::count(all) ? game::item(all, 0) : nullptr;
    if (!timer || !game::get(timer, "get_CurrentData") || game::get_bool(timer, "get_IsTimeUp", true)) { g_escape.reset(); return timer; }
    const float seconds = game::get_number(timer, "get_CurrentTimerSeconds");
    if (!std::isfinite(seconds)) return missing("escape timer", "get_CurrentTimerSeconds"), true;
    if (seconds > 0) say(g_escape.tick(seconds), false);
    return true;
}

bool look_at_charge(const Vec3&) {
    Object* all = game::all_of("app.ropeway.gui.GimmickC4NumGuiBehavior");
    Object* timer = game::count(all) ? game::item(all, 0) : nullptr;
    if (!timer || !game::get_bool(timer, "get_IsCountDown", false)) { g_charge.reset(); return timer; }
    g_charge_seen = GetTickCount64();
    const float seconds = game::get_number(timer, "get_CountTimer");
    raw("charge timer", std::to_string((int)seconds));
    if (std::isfinite(seconds) && seconds > 0) say(g_charge.tick(seconds), false);
    return true;
}

// Screens that show only a colour or a sign, when that changes before the player's eyes.
bool look_at_screens(const char* type, const char* const* words, int states, const Vec3& feet, std::string (*first)(Object* body) = nullptr) {
    Object* all = game::all_of(type);
    const int count = std::min(game::count(all), 60);
    for (int i = 0; i < count; ++i) {
        Object* screen = game::item(all, i);
        Object* body = game::get(screen, "get_GameObject");
        Vec3 at;
        int state = -1;
        if (!game::position(body, at) || std::hypot(at.x - feet.x, at.y - feet.y, at.z - feet.z) > kReadable || !game::get_int(screen, "get_State", state)) continue;
        char id[200];
        snprintf(id, sizeof id, "%s@%.1f,%.1f,%.1f", game::get_text(body, "get_Name").c_str(), at.x, at.y, at.z);
        if (g_screens.size() > 100) g_screens.clear();
        const auto [before, is_new] = g_screens.try_emplace(id, state);
        if (is_new && first) if (const std::string seen = first(body); !seen.empty()) say(seen, false);
        if (!is_new && before->second != state && state >= 0 && state < states) say(words[state], false);
        before->second = state;
    }
    return count > 0;
}
// The level a wristband needs stands large on the screen. The four kinds of screen are told apart by their name, ...01A to ...04A.
std::string reader_level(Object* body) {
    static constexpr const char* kLevels[] = {"level 1, Visitor", "level 2, General Staff", "level 3, Senior Staff", "level 4, Administrator"};
    const std::string name = game::get_text(body, "get_Name");
    const size_t at = name.find("WristTagMachine0");
    const int level = at == std::string::npos || at + 16 >= name.size() ? 0 : name[at + 16] - '0';
    return level >= 1 && level <= 4 ? std::string("Reader, ") + kLevels[level - 1] : "";
}
bool look_at_readers(const Vec3& feet) {
    static constexpr const char* kWords[] = {"", "", "Reader: accepted", "Reader: refused", "Reader: locked", "Reader: no power"};  // StateType
    return look_at_screens("app.ropeway.gui.GimmickWristTagReaderGuiBehavior", kWords, 6, feet, reader_level);
}
bool look_at_sprinkler(const Vec3& feet) {
    static constexpr const char* kWords[] = {"", "", "", "Sprinkler: working", "Sprinkler: error, empty", "Sprinkler: error, temperature"};  // StateType
    return look_at_screens("app.ropeway.gui.GimmickSprayingMachineGuiBehavior", kWords, 6, feet);
}

bool look_at_wiring(const Vec3& feet) {
    Object* all = game::all_of("app.ropeway.gimmick.action.GimmickWiringNodeBase");
    const int count = std::min(game::count(all), 200);
    if (!count) { g_nodes.clear(); return false; }
    Vec3 ahead;
    if (!game::get_vec3(game::singleton("app.ropeway.camera.CameraSystem"), "get_CameraDirection", ahead)) return true;
    std::map<std::string, std::string> shown;
    std::string nearest, change;
    float nearest_away = 1e9f;
    for (int i = 0; i < count; ++i) {
        static constexpr const char* kWords[] = {nullptr, "Power source", "Switch box", "Motor"};  // NodeType; the cables between them would be too many
        Object* node = game::item(all, i);
        Object* body = game::get(node, "get_GameObject");
        const int type = game::int_field(node, "Type", 0);
        Vec3 at;
        if (type < 1 || type > 3 || !flag(node, "_OldDisp") || !game::position(body, at)) continue;
        const float rate = game::get_number(node, "calcCapacityRate");  // the ring that fills while the tool is held on it
        const int quarter = std::isfinite(rate) ? std::clamp((int)(rate * 4), 0, 4) : 0;
        const std::string state = game::get_bool(node, "get_IsFinishState", false) ? "done" : quarter ? std::to_string(quarter * 25) + " percent" : flag(node, "_CurPower") ? "has power" : "no power";  // shown by its colour
        const std::string id = game::get_text(body, "get_Name");
        const auto before = g_nodes.find(id);
        if (before != g_nodes.end() && before->second != state && !state.empty()) change = std::string(kWords[type]) + ", " + state;
        const float away = std::hypot(at.x - feet.x, at.y - feet.y, at.z - feet.z);
        if (before == g_nodes.end() && away < nearest_away) {
            const nav::Live live{true, {feet.x, feet.y, feet.z}, std::atan2(ahead.x, ahead.z), false};
            nearest_away = away, nearest = puzzle_words::nearby(std::string(kWords[type]) + ", " + state, nav::Guide::direction(live, {at.x, at.y, at.z}), away);
        }
        shown.emplace(id, state);
    }
    raw("wiring", std::to_string(count) + " nodes, " + std::to_string(shown.size()) + " shown");
    g_nodes.swap(shown);
    say(change.empty() ? nearest : change, true);
    return true;
}

// Things that move or change before the player's eyes and have a flag of their own. Only near them, and only when it changes.
struct Moving { const char* flag; const char* on; const char* off; Vec3 at; float within; int state = -1; };
Moving g_moving[] = {
    {"2efc38ac381a204eab3b3820d83db8d5", "Under the table", "Out from under the table", {52.7f, 4.7f, -207.5f}, 6},
    {"a2eb94942104114ab87fb80c6c7a28ae", "Container moves away", "Container stands off to the side", {-72, -54.8f, -11}, 22},
    {"2e22a9219bbc634fa935807e9d76810d", "Container swings in", "Container is back", {-72, -54.8f, -11}, 22},
    {"c8003f9ca46ea7489ef1dfeaaf641174", "Bridge lies across", nullptr, {-38, -49.2f, -39}, 15},
    {"801ffb4d7f2e9645ac51722b07bf3579", "Bridge goes up", "Bridge comes down", {11.8f, -43, -31.3f}, 12},
    {"9edb65bef46f414bafc777a196b813ef", "A shutter opens", "A shutter closes", {-97, -59.8f, -28}, 12},
    {"48cea0ee3ccf114ca3ec5a6dd09f6478", "A shutter opens", "A shutter closes", {-101.2f, -59.8f, -24.7f}, 12},
    {"0dce0c4bb8167748a9f92e31d97a7dba", "A shutter opens", "A shutter closes", {-103.3f, -59.8f, -31}, 12},
    {"2855a446a9a4724aa3954b0d3195f9b7", "A shutter opens", "A shutter closes", {-101.2f, -57, -22.8f}, 12},
    {"1760e5597346444fa098b13d24f69edf", "A shutter opens", "A shutter closes", {-91.6f, -59.8f, -25.9f}, 12},
    {"55732eb3573cc34583cb237d344eafeb", "On the map of the panel the lock at the ladder opens", nullptr, {58.5f, 0, 7.6f}, 6},
    {"01e08ae899a44d4dbd1c198c5c53e01b", "On the map of the panel the lock at the solution dispenser opens", nullptr, {58.5f, 0, 7.6f}, 6}};
bool look_at_moving(const Vec3& feet) {
    for (Moving& m : g_moving) {
        if (std::hypot(m.at.x - feet.x, m.at.y - feet.y, m.at.z - feet.z) > m.within) { m.state = -1; continue; }
        const int state = game::flag_on(m.flag);
        if (m.state >= 0 && state != m.state) if (const char* words = state ? m.on : m.off) say(words, false);
        m.state = state;
    }
    return true;
}

struct Watch { bool (*look)(const Vec3& feet); ULONGLONG every; ULONGLONG next = 0; };
Watch g_watches[] = {{look_at_escape, 500}, {look_at_charge, 300}, {look_at_readers, 500}, {look_at_sprinkler, 500}, {look_at_wiring, 400}, {look_at_moving, 300}};

bool g_known = false;  // there is something to forget
void forget() {
    let_go();
    g_hand_teller.reset(), g_plate.clear();
    g_escape.reset(), g_charge.reset(), g_screens.clear(), g_nodes.clear();
    for (Moving& moving : g_moving) moving.state = -1;
    for (Kind& kind : g_kinds) kind.next = 0;
    for (Watch& watch : g_watches) watch.next = 0;
}

// At most one search. Locks and panels take turns with the rest, because there every moment counts.
void search(ULONGLONG now) {
    static size_t kind_turn = 0, watch_turn = 0;
    static bool watch_next = false;
    watch_next = !watch_next;
    if (watch_next) {
        for (size_t i = 0; i < std::size(g_watches); ++i) {
            Watch& watch = g_watches[watch_turn++ % std::size(g_watches)];
            if (now < watch.next) continue;
            Vec3 feet;
            if (!game::position(game::get(game::singleton("app.ropeway.PlayerManager"), "get_CurrentPlayer"), feet)) return;
            watch.next = now + (watch.look(feet) ? watch.every : kAbsent);
            return;
        }
    }
    for (size_t i = 0; i < std::size(g_kinds); ++i) {
        Kind& kind = g_kinds[kind_turn++ % std::size(g_kinds)];
        if (now < kind.next) continue;
        look(kind, now);
        return;
    }
}
}  // namespace

// Runs out by itself, so that a fault in here cannot keep the guidance silent.
bool charge_ticks() { return g_charge_seen && GetTickCount64() - g_charge_seen < 2000; }
bool in_use() { return g_in_use && GetTickCount64() - g_last_in_use < 1500; }

void on_frame() {
    static ULONGLONG next = 0;
    const ULONGLONG now = GetTickCount64();
    if (now < next) return;
    next = now + kIdle;  // first, so that a fault in here does not come again with the next picture
    Object* flow = game::singleton("app.ropeway.gamemastering.MainFlowManager");
    const bool paused = game::get_bool(flow, "get_IsInPause", false);
    if ((!game::get_bool(flow, "get_IsInGame", false) && !paused) || game::get_bool(flow, "get_IsInGameOver", false) || game::get_bool(flow, "get_IsInLoadGameData", false)) {
        if (g_known) forget();
        g_known = false;
        next = now + 250;
        return;
    }
    g_known = true;
    LARGE_INTEGER start, end, frequency;
    QueryPerformanceCounter(&start);
    if (game::get_bool(game::singleton("app.ropeway.gui.GUIMaster"), "get_IsOpenInventory", false)) {
        g_in_use = false;
        look_at_hand();
    } else {
        g_hand_teller.reset(), g_plate.clear();
        if (paused || !game::get_bool(flow, "get_IsInGameNotPause", false)) return;  // everything stays as it was
        if (g_active) look(*g_active, now);
        else search(now);
    }
    QueryPerformanceCounter(&end);
    QueryPerformanceFrequency(&frequency);
    // A search that takes long is made less often: at most a twentieth of the time.
    const double ms = 1000.0 * double(end.QuadPart - start.QuadPart) / double(frequency.QuadPart);
    static double slowest = 2;
    if (ms > slowest) slowest = ms * 1.5, log_write("puzzle: a look took %.1f ms", ms);
    next = now + std::max<ULONGLONG>(g_active ? kInUse : kIdle, std::min<ULONGLONG>((ULONGLONG)(ms * 20), 1000));
}
}  // namespace re2a::puzzles
