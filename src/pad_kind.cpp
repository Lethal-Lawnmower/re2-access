// SPDX-License-Identifier: GPL-3.0-only
#include "pad_kind.h"

#include <sstream>

namespace re2a {
PadKind pad_from_linux(const std::string& devices) {
    std::istringstream lines(devices);
    std::string line, vendor;
    bool sony = false, other = false;
    while (std::getline(lines, line)) {
        if (line.rfind("I:", 0) == 0) {
            const size_t at = line.find("Vendor=");
            vendor = at == std::string::npos ? "" : line.substr(at + 7, 4);
        }
        // "js0" marks a joystick; a pad's touchpad has none, its motion sensors are no second pad.
        if (line.rfind("H:", 0) != 0 || (line.find(" js") == std::string::npos && line.find("=js") == std::string::npos)) continue;
        if (vendor == "054c") sony = true;
        else if (vendor != "28de") other = true;  // 28de: Steam's stand-in for the pad already counted
    }
    return other ? PadKind::other : sony ? PadKind::playstation : PadKind::none;
}
}  // namespace re2a

#ifdef _WIN32
#include <windows.h>

#include <vector>

namespace re2a {
PadKind connected_pad() {
    const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (ntdll && GetProcAddress(ntdll, "wine_get_version")) {
        const HANDLE file = CreateFileW(L"Z:\\proc\\bus\\input\\devices", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (file == INVALID_HANDLE_VALUE) return PadKind::none;
        std::string text;
        char part[4096];
        for (DWORD got = 0; text.size() < 200000 && ReadFile(file, part, sizeof part, &got, nullptr) && got;) text.append(part, got);
        CloseHandle(file);
        return pad_from_linux(text);
    }
    UINT count = 0;
    if (GetRawInputDeviceList(nullptr, &count, sizeof(RAWINPUTDEVICELIST)) != 0 || !count) return PadKind::none;
    std::vector<RAWINPUTDEVICELIST> list(count);
    count = GetRawInputDeviceList(list.data(), &count, sizeof(RAWINPUTDEVICELIST));
    if (count == (UINT)-1) return PadKind::none;
    bool sony = false, other = false;
    for (UINT i = 0; i < count; ++i) {
        RID_DEVICE_INFO info{};
        UINT size = info.cbSize = sizeof info;
        if (list[i].dwType != RIM_TYPEHID || GetRawInputDeviceInfoW(list[i].hDevice, RIDI_DEVICEINFO, &info, &size) == (UINT)-1) continue;
        if (info.hid.usUsagePage != 1 || (info.hid.usUsage != 4 && info.hid.usUsage != 5)) continue;
        if (info.hid.dwVendorId == 0x054C) sony = true;
        else if (info.hid.dwVendorId != 0x28DE && !(info.hid.dwVendorId == 0x045E && info.hid.dwProductId == 0x028E)) other = true;  // 045E:028E: Steam's stand-in
    }
    return other ? PadKind::other : sony ? PadKind::playstation : PadKind::none;
}
}  // namespace re2a
#endif
