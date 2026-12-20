// SPDX-License-Identifier: GPL-3.0-only
#include "settings.h"
#include "screen_reader.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <map>
#include <mutex>
#include <vector>

#include "announcer.h"
#include "line_reader.h"
#include "game.h"
#include "log.h"
#include "option_page.h"
#include "puzzle_words.h"
#include "speech.h"
#include "surroundings.h"
#include "watch.h"
#include "startup_pictures.h"
#include "subtitles.h"

namespace re2a::screen_reader {
namespace {
using game::Object;

constexpr uint64_t look_every_ms = 50;
constexpr int max_nodes = 4000;

std::mutex g_mutex;
Announcer g_announcer;
// The page that can be gone through by line: titles and raw texts as drawn last.
struct Reading { std::string gui; std::vector<std::string> lines; uint64_t seen = 0; };
Reading g_reading;
Announcer g_hud;         // ammunition; never cuts anything off
Subtitles g_subtitles;   // apart, so that spoken lines never mix with menus and never cut anything off
std::vector<std::string> g_subtitle_lines;
std::atomic<uint64_t> g_question_at = 0;  // a dialog without rows was drawn: its buttons stand only in the bottom line
bool g_starting = true;      // until the title: the start-up pictures may be read to the end
std::map<std::string, uint64_t> g_fight_seen;  // prompts of a fight, when last drawn
std::string g_fight_prompt;  // a new one; goes before everything else
std::string g_use_on;        // the device in front of the player
std::map<void*, uint64_t> g_looked;
std::map<std::string, std::string> g_dumped;
FILE* g_dump = nullptr;

std::string lower(std::string s) {
    for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32;
    return s;
}
bool contains(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }

struct Walk {
    Screen screen;
    std::string dump;  // raw, for study: every visible text with its place
    bool dialog = false, pictures = false;
    std::vector<ScreenText> row_texts;            // of the row being walked, with their places
    std::map<std::string, std::vector<ScreenText>> rows;  // the chosen row of every list
    int nodes = 0;
    struct RawText { std::string place, raw; int page; };
    std::vector<RawText> raws;                    // subtitles keep their times
    bool subtitles = false;

    void siblings(Object* node, const std::string& path, Selection* row, int depth) {
        // The topmost drawn part comes first in the tree; the designers' order, which reads naturally, is the other way round.
        std::vector<Object*> all;
        for (; node && nodes < max_nodes && depth < 40; node = game::get(node, "get_Next"), ++nodes) all.push_back(node);
        for (auto at = all.rbegin(); at != all.rend(); ++at) {
            node = *at;
            if (!game::get_bool(node, "get_Visible", false)) continue;
            const std::string here = path + "/" + game::get_text(node, "get_Name");
            if (row && game::is_a(node, "via.gui.Control")) marks(node, here);
            if (pictures && game::is_a(node, "via.gui.Texture")) picture(node, here);
            if (game::is_a(node, "via.gui.Text")) text(node, here, row);
            else if (game::is_a(node, "via.gui.SelectItem")) {
                std::vector<ScreenText> outer = std::move(row_texts);  // a row may hold a list of its own
                item(node, path, here, depth);
                row_texts = std::move(outer);
            }
            else if (game::is_a(node, "via.gui.Control")) siblings(game::get(node, "get_Child"), here, row, depth + 1);
        }
    }
    std::vector<std::string> pages;  // the long texts of it as the game stores them
    bool options = false;
    void text(Object* node, const std::string& here, Selection* row) {
        if (options) option_page::write_texts(node);
        const auto [raw, how] = game::shown_text(node);
        dump += "  " + std::string(row ? "* " : "  ") + here + " (" + how + ") = " + raw + "\n";
        if (raw.empty()) return;
        if (subtitles) {
            int page = 0;
            game::get_int(node, "get_PageIndex", page);
            raws.push_back({here, raw, page & 0xFFFF});
            return;
        }
        // Button hints are set apart by blanks only.
        std::string apart = raw;
        if (here.ends_with("/m_btn"))
            for (size_t at = apart.find("  <ICON"); at != std::string::npos; at = apart.find("  <ICON")) apart.replace(at, 2, ", ");
        const std::string said = game::spoken(apart);
        if (said.empty()) return;
        if (row) { row->texts.push_back(said); row_texts.push_back({here, said}); return; }
        if (!here.ends_with("/m_btn")) pages.push_back(raw);
        const std::string place = lower(here), last = place.substr(place.find_last_of('/') + 1);
        const bool title = contains(last, "title") || contains(last, "header") || contains(place, "/c_header/") || contains(place, "/c_title/m_name");
        // "c_reward" explains the chosen row, its headings are no titles of the screen.
        screen.texts.push_back({here, said, dialog || (title && !contains(place, "/c_reward/"))});
    }
    void picture(Object* node, const std::string& here) {
        const std::string path = game::get_text(game::get(node, "getTexture"), "get_ResourcePath");
        dump += "    " + here + " (picture) = " + path + "\n";
        if (const std::string said = startup_picture(path); !said.empty()) screen.texts.push_back({here, said});
    }
    // Signs on a row that are drawn, not written.
    void marks(Object* node, const std::string& here) {
        const std::string name = here.substr(here.find_last_of('/') + 1);
        if (name != "c_checkbox" && name != "c_new" && name != "c_mark" && name != "c_lock") return;
        const std::string state = game::get_text(node, "get_PlayState");
        dump += "  * " + here + " state " + state + "\n";
        if (state == "CHECK") row_texts.push_back({here, "checked"});
        else if (state == "LOCKED" || state == "LOCK") row_texts.push_back({here, "locked"});
        else if (name == "c_new" && state == "NEW") row_texts.push_back({here, "new"});
    }
    // Place and number of a choice among the visible ones; the engine counts only its scrolling lists.
    static void place_in(Object* list, Object* chosen, Selection& row) {
        int index = -1, count = 0, guard = 0;
        for (Object* o = game::get(list, "get_Child"); o && guard < 200; o = game::get(o, "get_Next"), ++guard) {
            if (!game::is_a(o, "via.gui.SelectItem") || !game::get_bool(o, "get_Visible", false)) continue;
            if (o == chosen) index = count;
            ++count;
        }
        if (index < 0 || count < 2) return;
        row.index = index;
        row.count = count;
    }
    void item(Object* node, const std::string& list_path, const std::string& here, int depth) {
        const bool chosen = game::get_bool(node, "get_Selected", false);
        Object* list = game::get(node, "get_Parent");
        while (list && !game::is_a(list, "via.gui.ItemsControl")) list = game::get(list, "get_Parent");
        Selection row{list_path, {}, -1, 0};
        row_texts.clear();
        siblings(game::get(node, "get_Child"), here, &row, depth + 1);
        const bool scrolls = game::is_a(list, "via.gui.ScrollList");
        constexpr int no_cursor = 2;  // via.gui.CursorType
        if (int cursor = 0; scrolls && game::get_int(list, "get_CursorType", cursor) && cursor == no_cursor) {
            // Results and rewards: nothing can be chosen, all rows are there to be read.
            std::string line;
            for (const std::string& part : row.texts) line += (line.empty() ? "" : ", ") + part;
            if (!line.empty()) screen.texts.push_back({here, line});
            return;
        }
        if (!chosen) return;
        row.texts.clear();
        for (const ScreenText& t : row_texts) row.texts.push_back(t.text);
        const std::string state = game::get_text(node, "get_PlayState");
        if (state.rfind("DISABLE", 0) == 0 && !row.texts.empty()) row.texts.push_back("unavailable");
        int index = -1, count = 0, most = 0;
        if (scrolls) {
            // ItemCount is the number of rows drawn, ItemMax the length of the list (seen: 6 and 30 in the graphics options).
            if (game::get_int(list, "get_SelectedIndex", index)) row.index = index;
            game::get_int(list, "get_ItemCount", count);
            game::get_int(list, "get_ItemMax", most);
            row.count = std::max(count, most);
        } else if (game::is_a(list, "via.gui.SimpleList")) place_in(list, node, row);
        dump += "  row " + here + " type " + game::type_name(list ? list->get_type_definition() : nullptr) + " index " + std::to_string(row.index) + " of " +
                std::to_string(row.count) + ", ItemCount " + std::to_string(count) + ", ItemMax " + std::to_string(most) + ", state " + state + "\n";
        rows[list_path] = row_texts;
        if (!row.texts.empty()) screen.selections.push_back(row);
    }
};

// The brightness screens show their value only as a picture.
void add_slider(Object* owner, Walk& walk) {
    for (const char* type : {"app.ropeway.gui.SelectBrightnessBehavior", "app.ropeway.gui.SelectBrightnessBehaviorMax", "app.ropeway.gui.SelectBrightnessBehaviorMin",
                             "app.ropeway.gui.SelectHDRBrightnessBehavior", "app.ropeway.gui.SelectHDRBrightnessBehaviorMax"}) {
        Object* screen = game::component(owner, type);
        int step = 0;
        if (!screen || !game::get_int(screen, "get_CurrentStep", step)) continue;
        walk.screen.selections.push_back({"slider", {"Slider", std::to_string(step)}, -1, 0});
        walk.dump += "  slider " + std::to_string(step) + "\n";
        return;
    }
}

// Options: the game's own list gives the true position, the heading a row belongs to ("Camera Inversion, When Aiming") and slider values.
void refine_options(Object* owner, Walk& walk) {
    constexpr int slider_mode = 6;  // OptionBehavior.ItemMode
    Object* options = game::component(owner, "app.ropeway.gui.OptionBehavior");
    Object* list = game::get(options, "get_CurrentCommandList");
    int cursor = -1, count = 0;
    if (!list || !game::get_int(options, "get_Cursor", cursor) || !game::get_int(list, "get_Count", count) || cursor < 0 || cursor >= count) return;
    const bool main = game::get_bool(options, "get_IsCurrentSelectorMain", true);
    auto row = std::find_if(walk.screen.selections.begin(), walk.screen.selections.end(), [&](const Selection& s) { return (s.list == "/main/sl_list") == main; });
    if (row == walk.screen.selections.end()) return;
    row->index = cursor;
    row->count = count;
    if (main) return;
    const auto node_at = [&](int i) {
        reframework::InvokeRet out;
        return game::call(list, "get_Item", {(void*)(intptr_t)i}, out) ? (Object*)out.ptr : nullptr;
    };
    Object* node = node_at(cursor);
    if (!node) return;
    const auto name_of = [](Object* n) {
        const auto* id = n ? n->get_field<char>("CommandGuid") : nullptr;
        return id ? game::spoken(game::message(id)) : std::string();
    };
    if (name_of(node).empty())
        for (int i = cursor - 1; i >= 0; --i)
            if (const std::string heading = name_of(node_at(i)); !heading.empty()) { row->texts.insert(row->texts.begin(), heading); break; }
    const auto* mode = node->get_field<int>("ItemModeValue");
    const auto* most = node->get_field<int>("SliderMax");
    const auto* id = node->get_field<int>("Id");
    if (!mode || !most || !id || *mode != slider_mode) return;
    reframework::InvokeRet value;
    Object* manager = reframework::API::get()->get_managed_singleton("app.ropeway.OptionManager");
    if (!game::call(manager, "getOptionData", {(void*)(intptr_t)*id}, value)) return;
    walk.dump += "  option slider id " + std::to_string(*id) + " = " + std::to_string(value.dword) + ", most " + std::to_string(*most) + "\n";
    if (*most > 0 && value.dword <= (uint32_t)*most) {
        const std::string word = option_page::value_text(*id, static_cast<int>(value.dword));
        row->texts.push_back(word.empty() ? std::to_string(value.dword) : word);
    }
}

// Beside the graphics options: only the memory is a figure, the rest are bars.
void keep_memory_only(Screen& screen) {
    std::string used, all, label;
    for (const ScreenText& t : screen.texts) {
        if (contains(t.path, "c_memory/m_num0")) used = t.text;
        if (contains(t.path, "c_memory/m_num1")) all = t.text;
        if (contains(t.path, "c_list0/m_name")) label = t.text;
    }
    screen = {};
    if (!used.empty() && !all.empty()) screen.texts.push_back({"memory", label + " " + used + " / " + all});
}

// Name, number and "equipped" of one thing carried or stored. The game draws only its picture and the number.
std::vector<std::string> stock_texts(Object* stock) {
    if (!stock) return {};
    if (game::get_bool(stock, "isBlank", false)) return {"Empty"};
    const std::string name = game::spoken(game::get_text(stock, "getName"));
    if (name.empty()) return {};
    std::vector<std::string> texts{name};
    int count = 0;
    if (game::get_int(stock, "get_Count", count) && count > 1) texts.push_back(std::to_string(count));
    if (const auto* equipped = stock->get_field<bool>("IsWeaponEquip"); equipped && *equipped) texts.push_back("equipped");
    return texts;
}

void read_slots(Object* owner, Walk& walk) {
    Object* slots = game::component(owner, "app.ropeway.gui.NewInventorySlotBehavior");
    if (!slots) return;
    // Every slot carries the same captions and numbers; only the chosen one is said, below.
    std::erase_if(walk.screen.texts, [](const ScreenText& t) { return contains(t.path, "/c_slot_item") || contains(t.path, "/c_dup_slot"); });
    const auto* chosen = slots->get_field<int>("SelectSlotNo");
    int mode = -1, size = 0;
    game::get_int(slots, "get_SelectMode", mode);
    game::get_int(reframework::API::get()->get_managed_singleton("app.ropeway.gamemastering.InventoryManager"), "get_InventoryItemSlotCurrentSize", size);
    reframework::InvokeRet out;
    if (!chosen || *chosen < 0 || *chosen >= size || !game::call(slots, "getStock", {(void*)(intptr_t)*chosen, (void*)0}, out)) return;
    Selection row{"slots", stock_texts((Object*)out.ptr), *chosen, size};
    // A knife: its gauge instead of the number behind it.
    Object* carried = game::get(game::get(game::singleton("app.ropeway.gamemastering.InventoryManager"), "get_CurrentInventory"), "get_Slots");
    if (const std::string wear = game::wear(game::item(carried, *chosen)); !wear.empty() && !row.texts.empty()) {
        std::erase_if(row.texts, [](const std::string& t) { return t.find_first_not_of("0123456789") == std::string::npos; });
        row.texts.insert(row.texts.begin() + 1, wear);
    }
    // Picking something up: the game has chosen the slot itself, and what matters is how to answer. Test 15: left with Circle twice, so the thing stayed behind.
    constexpr int get_item = 3;  // SlotSelectMode, seen when a thing is picked up
    if (mode == get_item) row = {"taking", {game::spoken("<ICON DECIDE>") + " to take it, " + game::spoken("<ICON CANCEL>") + " to leave it"}, -1, 0};
    constexpr int combining = 1, use_item = 4;  // SlotSelectMode
    if (mode == combining) {
        const auto first = stock_texts(game::object_field(slots, "PreCombineStock"));
        walk.screen.texts.push_back({"slots mode", first.empty() || first[0] == "Empty" ? "Combine with" : "Combine " + first[0] + " with", true});
    } else if (mode == use_item) {
        std::lock_guard lock(g_mutex);
        if (!g_use_on.empty()) walk.screen.texts.push_back({"slots mode", "Use on " + g_use_on, true});
    }
    walk.dump += "  slot " + std::to_string(*chosen) + " of " + std::to_string(size) + ", mode " + std::to_string(mode) + ", " + (row.texts.empty() ? "unread" : row.texts[0]) + "\n";
    // First, so that the menu of a slot counts as opened over it.
    if (!row.texts.empty()) walk.screen.selections.insert(walk.screen.selections.begin(), row);
}

void read_item_box(Object* owner, Walk& walk) {
    Object* box = game::component(owner, "app.ropeway.gui.ItemBoxBehavior");
    Object* list = game::get(box, "get_ItemList");
    int cursor = -1, count = 0, mode = 0;
    if (!list || !game::get_int(box, "get_CursorIndex", cursor) || !game::get_int(list, "get_Count", count) || !game::get_int(box, "get_EnableInput", mode)) return;
    walk.dump += "  box " + std::to_string(cursor) + " of " + std::to_string(count) + ", mode " + std::to_string(mode) + "\n";
    walk.screen.selections.clear();
    constexpr int control = 4;  // ItemBoxBehavior.Mode: from here on the cursor is in the box
    reframework::InvokeRet out;
    if (mode < control || cursor < 0 || cursor >= count || !game::call(list, "get_Item", {(void*)(intptr_t)cursor}, out)) return;
    if (auto texts = stock_texts((Object*)out.ptr); !texts.empty()) walk.screen.selections.push_back({"item box", texts, cursor, count});
}

// The three tabs are pictures.
void read_tabs(Object* owner, Walk& walk) {
    Object* tabs = game::component(owner, "app.ropeway.gui.NewInventoryTabBehavior");
    int tab = -1;
    if (!tabs) return;
    walk.screen = {};
    if (!game::get_int(tabs, "getTabMode", tab) || tab < 0 || tab > 2) return;
    walk.dump += "  tab " + std::to_string(tab) + "\n";
    walk.screen.texts.push_back({"tab", std::vector<std::string>{"Map", "Items", "Files"}[tab], true});
}

std::string text_at(const std::vector<ScreenText>& texts, const std::string& part) {
    for (const ScreenText& t : texts) if (contains(t.path, part.c_str())) return t.text;
    return {};
}

// Key bindings: a table with two keys a row, left and right choose the column.
void read_key_bindings(Object* owner, Walk& walk) {
    Object* keys = game::component(owner, "app.ropeway.gui.KeyBindBehavior");
    if (!keys) return;
    const auto* column = keys->get_field<int>("CursorCol");
    const auto* mode = keys->get_field<int>("ListModeValue");
    const std::string headings[2]{text_at(walk.screen.texts, "/m_sub_header1"), text_at(walk.screen.texts, "/m_sub_header2")};
    std::erase_if(walk.screen.texts, [](const ScreenText& t) { return contains(t.path, "/m_sub_header"); });
    const auto row = std::find_if(walk.screen.selections.begin(), walk.screen.selections.end(), [](const Selection& s) { return s.list.ends_with("/sl_list"); });
    if (row == walk.screen.selections.end() || !column || *column < 0 || *column > 1) return;
    const auto& parts = walk.rows[row->list];
    const std::string key_panel = "/c_list_key" + std::to_string(*column) + "/";
    const std::string name = text_at(parts, "/m_list"), key = text_at(parts, key_panel + "m_list_key"), heading = headings[*column];
    constexpr int key_input = 1;  // KeyBindBehavior.ListMode
    walk.dump += "  key column " + std::to_string(*column) + ", mode " + std::to_string(mode ? *mode : -1) + "\n";
    if (name.empty()) return;
    row->texts = {name, heading.empty() ? *column ? "Secondary" : "Primary" : heading, mode && *mode == key_input ? "press a key" : key.empty() ? "Empty" : key};
    for (const ScreenText& t : parts) if (contains(t.path, key_panel.c_str()) && t.text == "locked") row->texts.push_back(t.text);
}

// Small texts that belong together: a button and what it does, a caption and its figure.
void join_pairs(Screen& screen) {
    const auto parent = [](const std::string& path) { return path.substr(0, path.find_last_of('/')); };
    const auto join = [&](const char* first, const char* second, const char* between) {
        for (ScreenText& a : screen.texts) {
            if (!a.path.ends_with(first)) continue;
            for (ScreenText& b : screen.texts)
                if (b.path.ends_with(second) && parent(a.path) == parent(b.path) && !b.text.empty()) { a.text += between + b.text; a.lead = false; b.text.clear(); }
        }
    };
    join("/m_key", "/m_name", ": ");
    join("/m_title", "/m_value", " ");
    std::erase_if(screen.texts, [](const ScreenText& t) { return t.text.empty(); });
}

void read_save_list(Object* owner, Walk& walk) {
    if (!game::component(owner, "app.ropeway.gui.SaveLoadBaseBehavior") && !game::component(owner, "app.ropeway.gui.LoadBehavior") && !game::component(owner, "app.ropeway.gui.SaveBehavior")) return;
    // The table's column captions; each row says enough without them, except the number of saves.
    std::erase_if(walk.screen.texts, [](const ScreenText& t) { return contains(t.path, "/m_header"); });
    for (Selection& row : walk.screen.selections) {
        row.texts.clear();
        for (const ScreenText& t : walk.rows[row.list]) row.texts.push_back(t.path.ends_with("/m_saves") ? "saves " + t.text : t.text);
    }
}

// The counter beside the weapon: loaded, and carried besides.
void read_ammunition(Walk& walk) {
    std::string loaded, carried;
    for (const ScreenText& t : walk.screen.texts) {
        if (contains(t.path, "_sub/")) continue;
        if (loaded.empty() && t.path.ends_with("/m_num0")) loaded = t.text;
        if (carried.empty() && t.path.ends_with("/m_num1")) carried = t.text;
    }
    walk.screen = {};
    if (loaded.empty()) return;
    Selection row{"ammunition", {"Ammo", loaded}, 0, 0};
    if (!carried.empty()) row.texts.push_back(carried + " in reserve");
    walk.screen.selections.push_back(row);
}

// Pages that are only a picture. The game's own name of the page ("Mes_File_11_01") says which one it is.
void read_file_picture(Object* file, Walk& walk) {
    static auto* name_of = reframework::API::get()->tdb()->find_method("via.gui.message", "getName(System.Guid)");
    reframework::InvokeRet id;
    if (!name_of || !game::call(file, "get_CurrentMessageId", id)) return;
    const auto found = name_of->invoke(nullptr, std::vector<void*>{id.bytes.data()});
    const std::string name = found.exception_thrown ? std::string() : game::to_text((Object*)found.ptr);
    int cursor = -1, number = 0, page = 0;
    game::get_int(file, "get_Cursor", cursor);
    const bool title = game::get_bool(file, "get_IsTitleNow", false);
    walk.dump += "  file page " + name + ", cursor " + std::to_string(cursor) + (title ? ", title\n" : "\n");
    if (title || sscanf(name.c_str(), "Mes_File_%d_%d", &number, &page) != 2) return;
    if (const std::string words = puzzle_words::file_picture(number, page); !words.empty()) walk.screen.texts.push_back({"picture", words, true}), walk.pages.push_back(words);
}

// Being grabbed: what to press. Drawn as small pictures over the fight.
std::string read_fight_prompt(Object* owner, const std::string& asset, Walk& walk) {
    const bool defend = contains(asset, "ui2005"), struggle = contains(asset, "ui2006"), finish = contains(asset, "ui2007");
    if (!defend && !struggle && !finish) return {};
    std::string words;
    for (const ScreenText& t : walk.screen.texts) if (!contains(words, t.text.c_str())) words += (words.empty() ? "" : ", ") + t.text;
    walk.screen = {};  // the announcer waits for things to settle, which is too slow here
    Object* icon = game::component(owner, defend ? "app.ropeway.gui.DefenseItemIconBehavior" : struggle ? "app.ropeway.gui.CombatIconBehavior" : "app.ropeway.gui.ZombieFinishIconBehavior");
    if (!icon || !game::get_bool(icon, "get_IsDraw", false)) return {};
    if (struggle) return "Tap " + game::spoken("<ICON R_DF>");  // the picture itself has no text
    if (!words.empty()) return words;
    if (finish) return game::spoken("<ICON R_RF>");
    static constexpr const char* kItems[] = {"", "knife", "stun gun", "hand grenade", "flash grenade"};  // ButtonType
    int item = 0;
    return game::get_int(icon, "get_ButtonTypeValue", item) && item > 0 && item < 5 ? kItems[item] : "";
}

void read_special_screens(Object* owner, const std::string& name, Walk& walk) {
    read_key_bindings(owner, walk);
    read_save_list(owner, walk);
    join_pairs(walk.screen);
    if (Object* area = game::component(owner, "app.ropeway.gui.ScreenSettingBehavior")) {
        float scale = 0;
        if (game::get_float(area, "get_ScreenScale", 0.01f, 2.0f, scale)) {
            const int percent = (int)(scale * 100 + 0.5f);
            walk.dump += "  screen scale " + std::to_string(percent) + "\n";
            walk.screen.selections.push_back({"area", {"Display area", std::to_string(percent) + " percent"}, -1, 0});
        }
    }
    // A new page of a document ends the reading of the last one.
    if (Object* file = game::component(owner, "app.ropeway.gui.FileBehavior")) {
        for (ScreenText& t : walk.screen.texts) t.lead = true;
        if (int mode = 0; game::get_int(file, "get_ViewModeValue", mode) && mode > 0) read_file_picture(file, walk);  // 0: closed
    }
    // Hints that appear while playing do not cut off someone speaking.
    if (name == "GUI_Tutorial") for (ScreenText& t : walk.screen.texts) t.lead = false;
    if (name == "GUI_TitleMenu") {
        // The name of the game is a picture. It comes first, the copyright line last.
        for (ScreenText& t : walk.screen.texts) if (contains(t.path, "copyright")) t.lead = false;
        if (!walk.screen.texts.empty() || !walk.screen.selections.empty()) walk.screen.texts.insert(walk.screen.texts.begin(), {"logo", "Resident Evil 2", true});
    }
    for (ScreenText& t : walk.screen.texts)
        if (t.path.ends_with("/c_count/m_count")) t.text = "Count " + t.text;
}
}  // namespace

void start(const std::wstring& directory) { g_dump = _wfopen((directory + L"\\screens.txt").c_str(), L"wb"); }

bool on_draw(void* component, void*) {
    auto* gui = (Object*)component;
    if (!gui || !game::is_a(gui, "via.gui.GUI")) return true;
    const uint64_t now = GetTickCount64();
    {
        std::lock_guard lock(g_mutex);
        uint64_t& looked = g_looked[component];
        if (now - looked < look_every_ms) return true;
        looked = now;
    }
    LARGE_INTEGER a, b, f;
    QueryPerformanceCounter(&a);
    Object* owner = game::get(gui, "get_GameObject");
    const std::string name = game::get_text(owner, "get_Name");
    Walk walk;
    walk.options = name == "GUI_Option" || name == "GUI_GeneralGuide";
    walk.subtitles = contains(lower(name), "subtitle");
    walk.dialog = contains(lower(name), "dialog");
    const std::string asset = game::get_text(gui, "get_AssetPath");
    walk.pictures = contains(lower(asset), "imageplane");
    walk.siblings(game::get(game::get(gui, "get_View"), "get_Child"), "", nullptr, 0);
    if (contains(name, "Brightness")) add_slider(owner, walk);
    if (name == "GUI_Option") refine_options(owner, walk);
    if (name == "GUI_GameSceneLoading" && !walk.screen.texts.empty()) {
        int percent = -1;
        for (const ScreenText& t : walk.screen.texts) if (t.path.ends_with("/m_percent")) percent = std::atoi(t.text.c_str());
        watch::loading(percent);
    }
    const std::string fight = read_fight_prompt(owner, asset, walk);
    read_slots(owner, walk);
    read_item_box(owner, walk);
    read_tabs(owner, walk);
    read_special_screens(owner, name, walk);
    if (name == "GUI_OptionResult") keep_memory_only(walk.screen);
    // The line at the bottom: the description of the chosen row is wanted, the button hints beside it are not.
    if (name == "GUI_GeneralGuide") std::erase_if(walk.screen.texts, [&](const ScreenText& t) { return !t.path.ends_with("/m_guide") && !(now - g_question_at.load() < 300); });
    if (name == "GUI_GeneralDialog" && walk.screen.selections.empty() && !walk.screen.texts.empty()) g_question_at = now;
    // A document, or a page of help that waits for a button.
    Reading reading;
    int file_mode = 0;
    const bool help = name == "GUI_Tutorial" && std::any_of(walk.screen.texts.begin(), walk.screen.texts.end(), [](const ScreenText& t) { return t.path.ends_with("/m_btn"); });
    if (help || (name == "GUI_File" && game::get_int(game::component(owner, "app.ropeway.gui.FileBehavior"), "get_ViewModeValue", file_mode) && file_mode > 0)) {
        reading.gui = name, reading.seen = now;
        for (const std::string& page : walk.pages)
            for (const std::string& line : text_lines(page)) if (const std::string said = game::spoken(line); !said.empty()) reading.lines.push_back(said);
    }
    // Monitors standing in a room come back after every window that covers them. Their words are news only when they have changed.
    if (name.starts_with("sm")) {
        struct Monitor { std::string words; uint64_t told = 0, seen = 0; bool quiet = false; };
        static std::map<std::string, Monitor> monitors;
        std::string words;
        for (const ScreenText& t : walk.screen.texts) words += t.path + "=" + t.text + "\n";
        std::lock_guard lock(g_mutex);
        if (!words.empty()) {
            Monitor& m = monitors[name];
            if (words != m.words) m = {words, now, now, false};
            else if (now - m.seen > 300) { m.quiet = now - m.told < 120000; if (!m.quiet) m.told = now; }
            m.seen = now;
            if (m.quiet) walk.screen.texts.clear();
        }
    }
    if (name == "GUI_VitalHud" && settings::get(settings::HealthCalls)) walk.screen.texts.clear();  // "Health, Danger" says it already
    const bool hud = name == "GUI_RemainingBullet";
    if (hud) read_ammunition(walk);
    QueryPerformanceCounter(&b);
    QueryPerformanceFrequency(&f);
    const double ms = 1000.0 * double(b.QuadPart - a.QuadPart) / double(f.QuadPart);

    std::lock_guard lock(g_mutex);
    if (!reading.lines.empty()) g_reading = std::move(reading);
    if (!fight.empty()) {
        uint64_t& seen = g_fight_seen[name];
        if (now - seen > 400) g_fight_prompt = fight;
        seen = now;
    }
    std::string& before = g_dumped[name];
    if (g_dump && before != walk.dump) {
        std::fprintf(g_dump, "%llu %s (%s), %d nodes, %.2f ms\n%s", (unsigned long long)now, name.c_str(), asset.c_str(), walk.nodes, ms, walk.dump.c_str());
        std::fflush(g_dump);
        before = walk.dump;
    }
    if (name != "TitleFlow" && name != "GUI_GeneralDialog" && name != "GUI_GeneralGuide" && (!walk.screen.texts.empty() || !walk.screen.selections.empty())) g_starting = false;
    if (name == "GUI_Pause" || name == "GUI_GeneralDialog" || name == "GUI_Option" || contains(name, "Inventory")) g_subtitles.paused(now);
    for (const auto& [place, raw, page] : walk.raws)
        for (const std::string& line : g_subtitles.see(name + place, raw, page, now)) {
            g_subtitle_lines.push_back(line);
            log_write("subtitle: game page %d", page);  // to compare the mod's clock with the game's
        }
    if (!walk.subtitles) (hud ? g_hud : g_announcer).see(name, std::move(walk.screen), now);
    return true;
}

// Asked on the game's thread, for the drawing threads.
void note_device(uint64_t now) {
    static uint64_t next = 0;
    if (now < next) return;
    next = now + 300;
    if (!game::get_bool(game::singleton("app.ropeway.gamemastering.MainFlowManager"), "get_IsInGameNotPause", false)) return;  // in the inventory the last one stays
    std::string name;
    for (const auto& thing : surroundings::within_reach()) if (!thing.item && thing.name != "Object") { name = thing.name.substr(0, thing.name.find(", ")); break; }
    std::lock_guard lock(g_mutex);
    g_use_on = name;
}

// Right stick down and up: next and previous line. Its click: all of it. The game keeps these inputs too; in documents and
// on pages of help it has no use for them that is known. While playing the stick turns the camera, and nothing is read.
void read_by_line(const Reading& reading, uint64_t now) {
    static LineReader reader;
    static int was = 0;
    static bool clicked = true, hinted = false;
    static uint64_t opened = 0;
    if (reading.lines.empty() || now - reading.seen > 400) { reader.set({}), was = 1, clicked = true, opened = 0; return; }
    if (!opened) opened = now;
    reader.set(reading.lines);
    Object* pad = game::get(game::singleton("app.ropeway.InputSystem"), "get_ActiveUserDevice");
    reframework::InvokeRet axis;
    float stick[2] = {};
    int buttons = 0;
    if (!pad || !game::call(pad, "get_AxisR", axis) || !game::get_int(pad, "get_Button", buttons)) return;
    memcpy(stick, axis.bytes.data(), sizeof stick);
    // Back near the middle before the next step counts.
    const float limit = was ? 0.3f : 0.6f;
    const int push = stick[1] > limit ? 1 : stick[1] < -limit ? -1 : 0;
    const bool click = (buttons & 8192) != 0;  // via.hid.GamePadButton.RStickPush
    std::string said;
    if (click && !clicked) said = reader.all();
    else if (!click && push && push != was) said = reader.move(-push);
    if (!said.empty()) hinted = true, log_write("lines: %s, %d lines", reading.gui.c_str(), static_cast<int>(reader.count())), speech::say(said, true);
    else if (!hinted && reader.count() > 2 && now - opened > 800) hinted = true, speech::say("Right stick up and down go through the text, right stick click reads all of it", false);
    was = push, clicked = click;
}

void on_frame() {
    const uint64_t now = GetTickCount64();
    static uint64_t fight_at = 0;
    std::string fight;
    Line line, hud;
    std::vector<std::string> subtitles;
    bool starting;
    Reading reading;
    {
        std::lock_guard lock(g_mutex);
        line = g_announcer.tick(now);
        hud = g_hud.tick(now);
        fight.swap(g_fight_prompt);
        subtitles.swap(g_subtitle_lines);
        starting = g_starting;
        reading = g_reading;
    }
    if (!fight.empty()) speech::say(fight, true), fight_at = now;
    if (!line.text.empty()) speech::say(line.text, line.interrupt && !starting && now - fight_at > 700);
    for (const std::string& text : subtitles) speech::say(game::spoken(text), false);
    if (!hud.text.empty()) speech::say(hud.text, false);
    read_by_line(reading, now);
    note_device(now);
}
}
