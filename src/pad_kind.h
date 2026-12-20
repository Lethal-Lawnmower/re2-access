// SPDX-License-Identifier: GPL-3.0-only
// Which pad is really plugged in. Steam Input shows every pad to the game as an Xbox pad, so the game cannot tell.
#pragma once
#include <string>
namespace re2a {
enum class PadKind { none, playstation, other };
// linux_devices: the text of /proc/bus/input/devices. A PlayStation pad beside another real pad counts as "other":
// nothing tells which one is in the player's hands, and the game's own pictures are Xbox ones.
PadKind pad_from_linux(const std::string& linux_devices);
PadKind connected_pad();  // asks the system
}
