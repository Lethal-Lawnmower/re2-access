// SPDX-License-Identifier: GPL-3.0-only
#include "log.h"

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <mutex>

namespace re2a {
namespace {
std::mutex g_mutex;
FILE* g_file = nullptr;
}

void log_open(const std::wstring& path) {
    std::lock_guard lock(g_mutex);
    if (!g_file) g_file = _wfopen(path.c_str(), L"wb");
}

void log_write(const char* format, ...) {
    std::lock_guard lock(g_mutex);
    if (!g_file) return;
    std::fprintf(g_file, "%10lu ", GetTickCount());
    va_list args;
    va_start(args, format);
    std::vfprintf(g_file, format, args);
    va_end(args);
    std::fputc('\n', g_file);
    std::fflush(g_file);
}

std::string to_utf8(const std::wstring& text) {
    if (text.empty()) return {};
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), (int)text.size(), nullptr, 0, nullptr, nullptr);
    std::string out(size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), (int)text.size(), out.data(), size, nullptr, nullptr);
    return out;
}
}
