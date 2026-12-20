// SPDX-License-Identifier: GPL-3.0-only
#include "watch.h"

#include <windows.h>

#include <atomic>
#include <thread>

#include "speech.h"
#include "wait_words.h"

namespace re2a::watch {
namespace {
std::atomic<uint64_t> g_picture = 0, g_loading = 0;
std::atomic<int> g_percent = -1;
bool g_freeze = false;

void run() {
    WaitWords words;
    for (;; Sleep(500)) {
        const uint64_t loading = g_loading, picture = g_freeze ? g_picture.load() : GetTickCount64();  // without the check the game counts as running
        if (const std::string text = words.tick(GetTickCount64(), picture, loading, g_percent); !text.empty()) speech::say(text, false);
    }
}
}  // namespace

void start(const std::wstring& settings) {
    g_freeze = GetPrivateProfileIntW(L"watch", L"freeze", 0, settings.c_str()) != 0;
    std::thread(run).detach();
}
void picture() { g_picture = GetTickCount64(); }
void loading(int percent) { g_percent = percent; g_loading = GetTickCount64(); }
}  // namespace re2a::watch
