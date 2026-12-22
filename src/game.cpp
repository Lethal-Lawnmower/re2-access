// SPDX-License-Identifier: GPL-3.0-only
#include "game.h"

#include <cstdio>
#include <windows.h>

#include <cmath>
#include <map>
#include <mutex>
#include <string_view>
#include <utility>

#include "button_names.h"
#include "log.h"
#include "option_page.h"
#include "pad_kind.h"

namespace re2a::game {
using reframework::API;
namespace {
std::mutex g_mutex;  // screens are drawn on several threads

API::Method* method_of(API::TypeDefinition* type, const char* name) {
    static std::map<std::pair<API::TypeDefinition*, std::string_view>, API::Method*> known;  // names are literals
    {
        std::lock_guard lock(g_mutex);
        if (const auto at = known.find({type, name}); at != known.end()) return at->second;
    }
    // Not under the lock: a fault in here would keep it, and the whole game would wait for ever (test 16).
    API::Method* found = type->find_method(name);
    std::lock_guard lock(g_mutex);
    return known.try_emplace({type, name}, found).first->second;
}

// Where the letters start, as REFramework's own C# layer finds it. The text ends with a zero.
std::string text_of(Object* string) {
    if (!string) return {};
    static const auto* type = API::get()->tdb()->find_type("System.String");
    static const auto* first = type ? type->find_field("_firstChar") : nullptr;
    const uint32_t offset = first ? first->get_offset_from_base() : *(const uint32_t*)(*(const uintptr_t*)string - sizeof(void*)) + 4;
    const auto* letters = (const wchar_t*)((const char*)string + offset);
    return to_utf8(std::wstring(letters, wcsnlen(letters, 20000)));
}
}  // namespace

bool call(Object* object, const char* name, const std::vector<void*>& arguments, reframework::InvokeRet& out) {
    if (!object) return false;
    auto* type = object->get_type_definition();
    auto* method = type ? method_of(type, name) : nullptr;
    if (!method) return false;
    out = method->invoke(object, arguments);
    return !out.exception_thrown;
}
bool call(Object* object, const char* name, reframework::InvokeRet& out) { return call(object, name, {}, out); }
std::string message(const void* guid) {
    if (std::string ours = option_page::text_of(guid); !ours.empty()) return ours;
    static auto* resolve = API::get()->tdb()->find_method("via.gui.message", "get(System.Guid)");
    bool any = false;
    for (int i = 0; i < 16; ++i) any |= ((const char*)guid)[i] != 0;
    if (!any || !resolve) return {};
    const auto found = resolve->invoke(nullptr, std::vector<void*>{const_cast<void*>(guid)});
    return found.exception_thrown ? std::string() : text_of((Object*)found.ptr);
}
Object* get(Object* object, const char* name) {
    reframework::InvokeRet out;
    return call(object, name, out) ? (Object*)out.ptr : nullptr;
}
bool get_bool(Object* object, const char* name, bool otherwise) {
    reframework::InvokeRet out;
    return call(object, name, out) ? out.byte != 0 : otherwise;
}
bool get_int(Object* object, const char* name, int& value) {
    reframework::InvokeRet out;
    if (!call(object, name, out)) return false;
    value = (int)out.dword;
    return true;
}
bool get_float(Object* object, const char* name, float lowest, float highest, float& value) {
    reframework::InvokeRet out;
    if (!call(object, name, out)) return false;
    for (const float f : {out.f, (float)out.d})  // the call wrapper hands a Single back as a double in some versions
        if (f > lowest && f <= highest) { value = f; return true; }
    return false;
}
std::string get_text(Object* object, const char* name) { return text_of(get(object, name)); }

ShownText shown_text(Object* node) {
    ShownText out;
    const std::string own = get_text(node, "get_Message");
    int type = -1;  // via.gui.MessageType: 0 dynamic, 1 static. Only the engine's own property list has it.
    if (auto* property = node->get_reflection_property_descriptor("MessageType")) {
        alignas(16) char value[64]{};
        if (const auto getter = property->get_getter()) {
            getter(*property, *node, value);
            type = *(const int*)value;
        }
    }
    reframework::InvokeRet id;
    std::string found;
    if (type != 0 && call(node, "get_MessageId", id)) found = message(id.bytes.data());
    out.text = found.empty() && type != 1 ? own : found;
    out.how = type == 0 ? "dynamic" : type == 1 ? "static" : "type " + std::to_string(type);
    if (type == 1 && found.empty()) out.how += ", no message";
    return out;
}

Object* component(Object* game_object, const char* type) {
    if (!game_object) return nullptr;
    auto* holder = game_object->get_type_definition();
    auto* method = holder ? method_of(holder, "getComponent(System.Type)") : nullptr;
    auto* wanted = API::get()->typeof(type);
    if (!method || !wanted) return nullptr;
    const auto found = method->invoke(game_object, std::vector<void*>{wanted});
    return found.exception_thrown ? nullptr : (Object*)found.ptr;
}

bool get_vec3(Object* object, const char* name, Vec3& out) {
    reframework::InvokeRet value;
    if (!call(object, name, value)) return false;
    memcpy(&out, value.bytes.data(), sizeof out);
    return std::isfinite(out.x) && std::isfinite(out.y) && std::isfinite(out.z);
}
// A Single comes back as a float or widened to a double, depending on the framework. A plain float leaves the upper half empty.
float as_float(const reframework::InvokeRet& value) { return value.qword >> 32 ? (float)value.d : value.f; }
float get_number(Object* object, const char* name) {
    reframework::InvokeRet value;
    return call(object, name, value) ? as_float(value) : NAN;
}
bool position(Object* game_object, Vec3& out) { return get_vec3(get(game_object, "get_Transform"), "get_Position", out); }
Object* singleton(const char* type) { return API::get()->get_managed_singleton(type); }
Object* static_object(const char* type, const char* name) {
    auto* holder = API::get()->tdb()->find_type(type);
    auto* field = holder ? holder->find_field(name) : nullptr;
    auto* at = field && field->is_static() ? (Object**)field->get_data_raw(nullptr) : nullptr;
    return at ? *at : nullptr;
}
bool flag_on(const char* hex) {
    static auto* ask = reframework::API::get()->tdb()->find_method("app.ropeway.gamemastering.GlobalUserDataManager", "isOnBoolFlag(System.Guid)");
    Object* flags = singleton("app.ropeway.gamemastering.GlobalUserDataManager");
    unsigned char id[16];
    for (int i = 0; i < 16; ++i) { unsigned byte = 0; if (sscanf(hex + 2 * i, "%2x", &byte) != 1) return false; id[i] = static_cast<unsigned char>(byte); }
    if (!ask || !flags) return false;
    const auto out = ask->invoke(flags, std::vector<void*>{id});
    return !out.exception_thrown && out.byte;
}
int count(Object* list) {
    int n = 0;
    if (!list) return 0;
    if (!get_int(list, "get_Count", n) && !get_int(list, "get_Length", n)) return 0;
    return n < 0 || n > 100000 ? 0 : n;
}
Object* item(Object* list, int index) {
    reframework::InvokeRet out;
    return call(list, "get_Item", {(void*)(intptr_t)index}, out) || call(list, "Get", {(void*)(intptr_t)index}, out) ? (Object*)out.ptr : nullptr;
}
Object* object_field(Object* object, const char* name) {
    auto** at = object ? object->get_field<Object*>(name) : nullptr;
    return at ? *at : nullptr;
}
int int_field(Object* object, const char* name, int otherwise) {
    const auto* at = object ? object->get_field<int>(name) : nullptr;
    return at ? *at : otherwise;
}

std::string to_text(Object* string) { return text_of(string); }
Object* all_of(const char* type) {
    static void* scenes = API::get()->get_native_singleton("via.SceneManager");
    static auto* current = API::get()->tdb()->find_method("via.SceneManager", "get_CurrentScene");
    Object* wanted = API::get()->typeof(type);
    if (!scenes || !current || !wanted) return nullptr;
    const auto scene = current->invoke((Object*)scenes, std::vector<void*>{});
    reframework::InvokeRet found;
    if (scene.exception_thrown || !call((Object*)scene.ptr, "findComponents(System.Type)", {wanted}, found)) return nullptr;
    return (Object*)found.ptr;
}

std::string type_name(API::TypeDefinition* type) { return type ? type->get_full_name() : "?"; }

bool is_a(Object* object, const char* name) {
    static std::map<std::pair<API::TypeDefinition*, std::string_view>, bool> known;
    auto* type = object ? object->get_type_definition() : nullptr;
    if (!type) return false;
    {
        std::lock_guard lock(g_mutex);
        if (const auto at = known.find({type, name}); at != known.end()) return at->second;
    }
    const bool found = type->is_derived_from(std::string_view(name));  // not under the lock either
    std::lock_guard lock(g_mutex);
    return known.try_emplace({type, name}, found).first->second;
}

namespace {
int g_button_style = 0;  // 0: as the pad, 1: Xbox, 2: PlayStation

std::string replace_tag(const std::string& tag, const std::string& argument) {
    Object* messages = API::get()->get_managed_singleton("app.ropeway.gamemastering.MessageManager");
    const auto string = [](const std::string& s) { return (void*)API::get()->create_managed_string(std::wstring(s.begin(), s.end()).c_str()); };
    reframework::InvokeRet out;
    const bool icon = tag == "ICON";
    const bool ok = messages && (icon ? call(messages, "replaceIconTag", {string(argument)}, out) : call(messages, "replaceMessageTag", {string(tag), string(argument)}, out));
    const std::string result = ok ? text_of((Object*)out.ptr) : std::string();
    static std::map<std::string, std::string> logged;
    std::lock_guard lock(g_mutex);
    if (std::string& before = logged[tag + " " + argument]; before != result || !ok) {
        if (before.empty() || ok) log_write("tag: <%s %s> is \"%s\"%s", tag.c_str(), argument.c_str(), result.c_str(), ok ? "" : " (call failed)");
        before = ok ? result : "?";
    }
    return result;
}

bool playstation_pad() {
    if (g_button_style) return g_button_style == 2;
    static uint64_t asked = 0;
    static int known = -1;
    {
        std::lock_guard lock(g_mutex);
        if (known >= 0 && GetTickCount64() - asked < 5000) return known != 0;
        asked = GetTickCount64();
    }
    int kind = 0;
    get_int(get(API::get()->get_managed_singleton("app.ropeway.InputSystem"), "get_LastInputDevice"), "get_DeviceKindDetails", kind);
    const PadKind plugged = connected_pad();
    const bool playstation = (kind >= 5 && kind <= 9) || plugged == PadKind::playstation;  // via.hid.DeviceKindDetails: Dualshock4 to DualSenseRemotePlay
    std::lock_guard lock(g_mutex);
    if (known != (int)playstation) log_write("pad: the game says kind %d, plugged in %s, button names %s", kind, plugged == PadKind::playstation ? "PlayStation" : plugged == PadKind::other ? "other" : "none", playstation ? "PlayStation" : "Xbox");
    known = playstation;
    return playstation;
}
}  // namespace

void use_settings(const std::wstring& file) {
    wchar_t style[32]{};
    GetPrivateProfileStringW(L"speech", L"buttons", L"auto", style, 32, file.c_str());
    g_button_style = !_wcsicmp(style, L"xbox") ? 1 : !_wcsicmp(style, L"playstation") ? 2 : 0;
}

std::string wear(Object* slot) {
    // Only knives among the sub-weapons count so high (1000 when new); grenades are counted one by one.
    int most = 0;
    float ratio = 0;
    if (!get_bool(slot, "get_IsSubWeapon", false) || !get_int(slot, "get_MaxNumber", most) || most < 100 || !get_float(slot, "get_RemainingRatio", 0, 1, ratio)) return {};
    // A gauge, not a number: steps of five, and never 0 while something is left.
    return std::to_string(std::max(5, static_cast<int>(ratio * 20 + 0.5f) * 5)) + " percent left";
}

std::string spoken(const std::string& text) {
    if (text.find('<') == std::string::npos) return speakable(text, false, nullptr);
    // Asking the game costs time and every screen is looked at 20 times a second. Not kept for long: keys can be rebound.
    struct Known { std::string result; uint64_t at; };
    static std::map<std::string, Known> known;
    const uint64_t now = GetTickCount64();
    {
        std::lock_guard lock(g_mutex);
        if (known.size() > 300) known.clear();
        if (const auto at = known.find(text); at != known.end() && now - at->second.at < 2000) return at->second.result;
    }
    std::string result = speakable(text, playstation_pad(), replace_tag);
    std::lock_guard lock(g_mutex);
    known[text] = {result, now};
    return result;
}
}
