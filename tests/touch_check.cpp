// SPDX-License-Identifier: GPL-3.0-only
// Is the DualSense found, and can its movement be read? Plays nothing unless "beat" is given. Runs under Wine or Proton.
// touch_check.exe haptic_vision.dll [beat]
#include <windows.h>

#include <cstdio>
#include <cstring>

#include "haptic_vision.h"
int main(int argc, char** argv) {
    HMODULE lib = LoadLibraryA(argc > 1 ? argv[1] : "haptic_vision.dll");
    if (!lib) return std::printf("library not loaded\n"), 1;
#define GET(f) const auto f##_ = reinterpret_cast<decltype(&f)>(reinterpret_cast<void*>(GetProcAddress(lib, #f)))
    GET(hv_start); GET(hv_stop); GET(hv_ready); GET(hv_status); GET(hv_read); GET(hv_tap);
    hv_start_();
    hv_pad pad = {};
    pad.size = sizeof pad;
    int read = 0;
    for (int i = 0; i < 40; ++i) Sleep(100), read = hv_read_(&pad);
    char text[400] = {};
    hv_status_(text, sizeof text);
    if (FILE* f = std::fopen("touch_check.txt", "w")) std::fprintf(f, "motors %s; %s\nmovement %s: nose up %.1f, heading %.1f\n", hv_ready_() ? "ready" : "NOT ready", text, read ? "read" : "NOT read", pad.nose_up, pad.heading), std::fclose(f);  // Proton shows no output
    std::printf("motors %s; %s\nmovement %s: nose up %.1f, heading %.1f\n", hv_ready_() ? "ready" : "NOT ready", text, read ? "read" : "NOT read", pad.nose_up, pad.heading);
    if (argc > 2 && !std::strcmp(argv[2], "beat")) for (int i = 0; i < 4; ++i) hv_tap_(95, 0.04f, 0.8f, 0.5f), Sleep(150), hv_tap_(80, 0.04f, 0.5f, 0.5f), Sleep(700);
    hv_stop_();
}
