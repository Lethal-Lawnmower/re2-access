// SPDX-License-Identifier: GPL-3.0-only
// First test plugin: does REFramework give us speech, the type list, the camera and the player?
// It only reads. Everything goes to <game>\re2_access\ (probe.log, types.txt).
#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <string>

#include <reframework/API.hpp>

#include "aim_touch.h"
#include "auto_nav.h"
#include "game.h"
#include "log.h"
#include "option_page.h"
#include "pad_input.h"
#include "play_log.h"
#include "puzzles.h"
#include "screen_reader.h"
#include "settings.h"
#include "speech.h"
#include "test_mode.h"
#include "touch.h"
#include "watch.h"

using reframework::API;
using re2a::game::call;
using re2a::game::get;
using re2a::game::type_name;

namespace {

struct Vec3 { float x, y, z; };

std::wstring g_directory;

std::wstring mod_directory() {
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    const std::wstring exe = path;
    return exe.substr(0, exe.find_last_of(L'\\')) + L"\\re2_access";
}

// Names and signatures only; needs no running level.
void write_types() {
    if (GetFileAttributesW((g_directory + L"\\types.txt").c_str()) != INVALID_FILE_ATTRIBUTES) return;
    FILE* file = _wfopen((g_directory + L"\\types.txt").c_str(), L"wb");
    if (!file) { re2a::log_write("types: cannot write types.txt"); return; }
    const auto tdb = API::get()->tdb();
    const uint32_t count = tdb->get_num_types();
    uint32_t written = 0;
    for (uint32_t i = 0; i < count; ++i) {
        auto* type = tdb->get_type(i);
        if (!type) continue;
        const std::string name = type->get_full_name();
        if (name.rfind("app.", 0) != 0 && name.rfind("via.", 0) != 0) continue;
        ++written;
        std::fprintf(file, "T %s : %s\n", name.c_str(), type_name(type->get_parent_type()).c_str());
        for (auto* field : type->get_fields())
            if (field) std::fprintf(file, "  F %s%s %s\n", field->is_static() ? "static " : "", type_name(field->get_type()).c_str(), field->get_name());
        for (auto* method : type->get_methods()) {
            if (!method) continue;
            std::fprintf(file, "  M %s%s %s(", method->is_static() ? "static " : "", type_name(method->get_return_type()).c_str(), method->get_name());
            const char* comma = "";
            for (const auto& p : method->get_params()) {
                std::fprintf(file, "%s%s %s", comma, type_name((API::TypeDefinition*)p.t).c_str(), p.name ? p.name : "?");
                comma = ", ";
            }
            std::fputs(")\n", file);
        }
    }
    std::fclose(file);
    re2a::log_write("types: %u of %u written", written, count);
}

void log_singletons() {
    for (const auto& s : API::get()->get_managed_singletons())
        re2a::log_write("singleton: %s", type_name((API::TypeDefinition*)s.t).c_str());
}

bool position_of(API::ManagedObject* game_object, Vec3& out) {
    reframework::InvokeRet value;
    if (!call(get(game_object, "get_Transform"), "get_Position", value)) return false;
    memcpy(&out, value.bytes.data(), sizeof out);
    return true;
}

API::ManagedObject* camera_object() {
    const auto& api = API::get();
    void* scenes = api->get_native_singleton("via.SceneManager");
    auto* main_view = api->tdb()->find_method("via.SceneManager", "get_MainView");
    if (!scenes || !main_view) return nullptr;
    const auto view = main_view->invoke((API::ManagedObject*)scenes, std::vector<void*>{});
    if (view.exception_thrown) return nullptr;
    return get(get((API::ManagedObject*)view.ptr, "get_PrimaryCamera"), "get_GameObject");
}

// The name of this class is a guess until types.txt confirms it.
API::ManagedObject* player_object() {
    return get(API::get()->get_managed_singleton("app.ropeway.PlayerManager"), "get_CurrentPlayer");
}

// The framework catches a fault in here and goes on with the next picture. Says which part it was; the play log is only
// for study, so after a fault it stays off.
void on_frame() {
    re2a::watch::picture();
    // A part with a fault rests, longer each time, so that the parts behind it still get their turn.
    struct Part { const char* name; const char* spoken; void (*run)(); int faults; ULONGLONG rest_until; };
    static Part parts[] = {{"screen reader", "Reading the screen", re2a::screen_reader::on_frame, 0, 0}, {"puzzles", "Reading puzzles", re2a::puzzles::on_frame, 0, 0}, {"play log", nullptr, re2a::play_log::on_frame, 0, 0}, {"auto nav", "Guidance", re2a::auto_nav::on_frame, 0, 0}, {"aim touch", "Touch", re2a::aim_touch::on_frame, 0, 0}};
    static Part* inside = nullptr;
    static int faults = 0;
    const ULONGLONG picture = GetTickCount64();
    if (Part* part = inside) {
        inside = nullptr;
        ++part->faults;
        if (++faults <= 100) re2a::log_write("FAULT in %s in the last picture", part->name);
        re2a::pad_input::allow(false);
        part->rest_until = part->spoken ? picture + std::min(100ull << std::min(part->faults, 8), 20000ull) : ~0ull;
        if (part->faults == 4 && part->spoken) re2a::speech::say(std::string(part->spoken) + " has a fault in the mod. It is tried again.", false);
    }
    for (Part& part : parts) {
        if (picture < part.rest_until) continue;
        inside = &part;
        part.run();
        inside = nullptr;
        if (part.faults && picture > part.rest_until + 30000) part.faults = 0;  // well again for half a minute
    }
    static ULONGLONG next = 0;
    static bool first = true;
    static bool had_player = false;
    const ULONGLONG now = GetTickCount64();
    if (now < next) return;
    next = now + 1000;
    if (first) {
        first = false;
        log_singletons();
    }
    Vec3 camera{}, player{};
    const bool has_camera = position_of(camera_object(), camera);
    const bool has_player = position_of(player_object(), player);
    if (has_camera) re2a::log_write("camera: %.2f %.2f %.2f", camera.x, camera.y, camera.z);
    if (has_player) re2a::log_write("player: %.2f %.2f %.2f", player.x, player.y, player.z);
    if (has_player && !had_player) {
        log_singletons();
        re2a::log_write("player: found");
    }
    had_player = has_player;
}

}  // namespace

extern "C" __declspec(dllexport) void reframework_plugin_required_version(REFrameworkPluginVersion* version) {
    version->major = REFRAMEWORK_PLUGIN_VERSION_MAJOR;
    version->minor = REFRAMEWORK_PLUGIN_VERSION_MINOR;
    version->patch = REFRAMEWORK_PLUGIN_VERSION_PATCH;
    version->game_name = "RE2";
}

extern "C" __declspec(dllexport) bool reframework_plugin_initialize(const REFrameworkPluginInitializeParam* param) {
    API::initialize(param);
    g_directory = mod_directory();
    CreateDirectoryW(g_directory.c_str(), nullptr);
    re2a::log_open(g_directory + L"\\probe.log");
    re2a::log_write("start: game %s, REFramework plugin API %d.%d.%d", param->version->game_name, param->version->major, param->version->minor, param->version->patch);
    re2a::test_mode::open(g_directory + L"\\settings.ini");  // before the greeting, which names it
    re2a::speech::start(g_directory);
    re2a::watch::start(g_directory + L"\\settings.ini");
    write_types();
    re2a::game::use_settings(g_directory + L"\\settings.ini");
    re2a::settings::open(g_directory + L"\\settings.ini");
    re2a::option_page::start(re2a::auto_nav::preview);
    re2a::pad_input::start();
    re2a::touch::start(g_directory);
    re2a::aim_touch::start();
    re2a::auto_nav::start(g_directory);
    re2a::screen_reader::start(g_directory);
    re2a::play_log::start(g_directory);
    return param->functions->on_pre_gui_draw_element(re2a::screen_reader::on_draw) &&
           param->functions->on_post_application_entry("UpdateBehavior", on_frame);
}
