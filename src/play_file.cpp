// SPDX-License-Identifier: GPL-3.0-only
#include "play_file.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

#include "log.h"

namespace re2a::play_file {
namespace {
constexpr uint64_t largest = 512ull << 20;
constexpr size_t kept_files = 20;
std::mutex g_mutex, g_known_mutex;
std::string g_waiting;
std::map<std::string, std::string> g_known;
std::atomic<uint64_t> g_bytes = 0;
std::atomic<bool> g_open = false;
FILE* g_file = nullptr;
ULONGLONG g_start = 0;

void write_forever() {
    for (;;) {
        Sleep(1000);
        std::string part;
        {
            std::lock_guard lock(g_mutex);
            part.swap(g_waiting);
        }
        if (part.empty()) continue;
        std::fwrite(part.data(), 1, part.size(), g_file);
        std::fflush(g_file);  // a crash loses one second at most
        if ((g_bytes += part.size()) > largest) {
            g_open = false;
            std::fputs("# full: nothing more is written\n", g_file);
            std::fflush(g_file);
            return;
        }
    }
}

void delete_old(const std::wstring& folder) {
    std::vector<std::wstring> names;
    WIN32_FIND_DATAW found;
    const HANDLE search = FindFirstFileW((folder + L"\\playlog-*.txt").c_str(), &found);
    if (search == INVALID_HANDLE_VALUE) return;
    do names.push_back(found.cFileName); while (FindNextFileW(search, &found));
    FindClose(search);
    std::sort(names.begin(), names.end());
    for (size_t i = 0; i + kept_files - 1 < names.size(); ++i) DeleteFileW((folder + L"\\" + names[i]).c_str());
}
}  // namespace

bool open(const std::wstring& folder) {
    CreateDirectoryW(folder.c_str(), nullptr);
    delete_old(folder);
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t name[64];
    swprintf(name, 64, L"\\playlog-%04d%02d%02d-%02d%02d%02d.txt", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    g_file = _wfopen((folder + name).c_str(), L"wb");
    if (!g_file) { log_write("play log: cannot write a file"); return false; }
    g_start = GetTickCount64();
    g_open = true;
    std::thread(write_forever).detach();
    return true;
}

bool is_open() { return g_open; }
uint64_t bytes() { return g_bytes; }

void line(const char* type, const char* format, ...) {
    if (!g_open) return;
    char fixed[2048];
    va_list args, again;
    va_start(args, format);
    va_copy(again, args);
    const int size = std::vsnprintf(fixed, sizeof fixed, format, args);
    va_end(args);
    std::string text;
    if (size >= (int)sizeof fixed) {
        text.resize(size + 1);
        std::vsnprintf(text.data(), text.size(), format, again);
        text.resize(size);
    } else if (size > 0) text.assign(fixed, size);
    va_end(again);
    for (char& c : text) if (c == '\n' || c == '\r') c = ' ';
    const std::string head = std::to_string(GetTickCount64() - g_start) + " " + type + " ";
    std::lock_guard lock(g_mutex);
    g_waiting += head + text + "\n";
}

void changed(const char* type, const std::string& key, const std::string& text) {
    if (!g_open) return;
    {
        std::lock_guard lock(g_known_mutex);
        std::string& before = g_known[std::string(type) + " " + key];
        if (before == text) return;
        before = text;
    }
    line(type, "%s %s", key.c_str(), text.c_str());
}

void forget(const char* type, const std::string& key) {
    std::lock_guard lock(g_known_mutex);
    g_known.erase(std::string(type) + " " + key);
}
}  // namespace re2a::play_file
