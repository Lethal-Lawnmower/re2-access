// SPDX-License-Identifier: GPL-3.0-only
// The file behind the play log: lines are collected in memory and written by a thread of their own.
#pragma once
#include <cstdint>
#include <string>
namespace re2a::play_file {
bool open(const std::wstring& folder);  // keeps the newest 20 files
bool is_open();
// "<ms> TYPE fields". Safe from every thread. Line breaks in the text become blanks.
void line(const char* type, const char* format, ...) __attribute__((format(printf, 2, 3)));
// The same line again is left out; key tells the subjects of one type apart.
void changed(const char* type, const std::string& key, const std::string& text);
void forget(const char* type, const std::string& key);
uint64_t bytes();
}
