// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <string>
namespace re2a {
void log_open(const std::wstring& path);
void log_write(const char* format, ...) __attribute__((format(printf, 1, 2)));
std::string to_utf8(const std::wstring& text);
}
