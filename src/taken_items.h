// SPDX-License-Identifier: GPL-3.0-only
// Which items were ever picked up in this playthrough. The game's own "has item" flags only say what is carried now: they go off when
// an item is used, combined or stored (InventoryManager.updateInventoryFlags, and seen in the play logs).
// Kept with the game's play clock, so that loading an earlier save also takes back what was picked up after it. No game in here.
#pragma once
#include <cstdint>
#include <map>
#include <set>
#include <string>

namespace re2a {
class TakenItems {
public:
    // What is carried at this moment of the play clock. True if something changed and should be written down.
    bool now(int scenario, uint64_t clock, const std::set<int>& carried);
    bool has(int item) const { return since_.count(item) != 0; }
    const std::map<int, uint64_t>& all() const { return since_; }
    std::string text() const;
    void read(const std::string& text);  // damaged lines are left out
private:
    int scenario_ = -1;
    std::map<int, uint64_t> since_;      // item: clock at which it was first carried
};
}
