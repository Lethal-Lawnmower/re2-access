// SPDX-License-Identifier: GPL-3.0-only
// Does a Windows program under Proton see what tools/pad_motion.py writes?  motion_check.exe pad_motion.bin
// At the end it asks for the motors to be woken. Writes motion_check.txt, because Proton shows no output.
#include <windows.h>
#include <cstdint>
#include <cstdio>
struct Shared { uint32_t magic, number; double right, nose; uint32_t wake, spare; };
int main(int count, char** words) {
    FILE* out = std::fopen("motion_check.txt", "w");
    if (!out || count < 2) return 1;
    HANDLE file = CreateFileA(words[1], GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    HANDLE map = file != INVALID_HANDLE_VALUE ? CreateFileMappingW(file, nullptr, PAGE_READWRITE, 0, 0, nullptr) : nullptr;
    auto* s = map ? static_cast<volatile Shared*>(MapViewOfFile(map, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0, sizeof(Shared))) : nullptr;
    if (!s) std::fprintf(out, "not mapped, error %lu\n", GetLastError());
    for (int i = 0; s && i < 6; ++i, Sleep(250)) std::fprintf(out, "magic %s number %u right %.2f nose %.2f\n", s->magic == 0x4D324552 ? "ok" : "WRONG", s->number, s->right, s->nose);
    if (s) s->wake = s->wake + 1;  // the motors are to wake up now
    Sleep(500);
    std::fclose(out);
}
