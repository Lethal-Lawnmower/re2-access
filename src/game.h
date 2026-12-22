// SPDX-License-Identifier: GPL-3.0-only
// Small safe wrappers around REFramework. A failed read is false or null, never a made-up value.
#pragma once
#include <string>
#include <vector>

#include <reframework/API.hpp>

namespace re2a::game {
using Object = reframework::API::ManagedObject;

bool call(Object* object, const char* method, reframework::InvokeRet& out);
Object* get(Object* object, const char* method);
bool get_bool(Object* object, const char* method, bool otherwise);
bool get_int(Object* object, const char* method, int& out);
std::string get_text(Object* object, const char* method);
// What a via.gui.Text shows: the message behind its id when it is static, its own text when it is dynamic.
struct ShownText { std::string text; std::string how; };
ShownText shown_text(Object* text);
std::string message(const void* guid);  // empty when there is none
bool call(Object* object, const char* method, const std::vector<void*>& arguments, reframework::InvokeRet& out);
bool get_float(Object* object, const char* method, float lowest, float highest, float& out);  // false outside the range
// A text ready to be spoken: buttons by name, the game's own tags filled in.
// "80 percent left" for a thing in an inventory slot that wears down, as its gauge shows it; empty for anything else.
std::string wear(Object* slot);
std::string spoken(const std::string& text);
void use_settings(const std::wstring& file);
Object* component(Object* game_object, const char* type);
struct Vec3 { float x = 0, y = 0, z = 0; };
bool get_vec3(Object* object, const char* method, Vec3& out);
float as_float(const reframework::InvokeRet& value);
float get_number(Object* object, const char* method);  // a Single; NaN when it cannot be read
bool position(Object* game_object, Vec3& out);
bool flag_on(const char* hex);  // one of the game's flags, by its id as 32 hex digits in memory order
Object* singleton(const char* type);
Object* static_object(const char* type, const char* field);
// Lists and arrays of the game.
int count(Object* list);
Object* item(Object* list, int index);
Object* object_field(Object* object, const char* field);
int int_field(Object* object, const char* field, int otherwise);  // also for enums of 32 bits
std::string to_text(Object* string);  // of a System.String
Object* all_of(const char* component);  // every one in the loaded scene, as an array
std::string type_name(reframework::API::TypeDefinition* type);
// Remembers the answer per type.
bool is_a(Object* object, const char* type);
}
