// SPDX-License-Identifier: GPL-3.0-only
#include "taken_items.h"

#include <sstream>

namespace re2a {

bool TakenItems::now(int scenario, uint64_t clock, const std::set<int>& carried) {
    bool changed = scenario != scenario_;
    if (changed) scenario_ = scenario, since_.clear();
    changed |= std::erase_if(since_, [&](const auto& t) { return t.second > clock; }) > 0;  // an earlier save was loaded
    for (const int item : carried) changed |= since_.try_emplace(item, clock).second;
    return changed;
}

std::string TakenItems::text() const {
    std::ostringstream out;
    out << "scenario " << scenario_ << "\n";
    for (const auto& [item, clock] : since_) out << item << " " << clock << "\n";
    return out.str();
}

void TakenItems::read(const std::string& text) {
    std::istringstream lines(text);
    std::string word;
    int scenario = -1;
    std::map<int, uint64_t> since;
    if (!(lines >> word >> scenario) || word != "scenario") return;
    int item = 0;
    uint64_t clock = 0;
    while (lines >> item >> clock) if (item > 0) since[item] = clock;
    scenario_ = scenario, since_ = std::move(since);
}
}
