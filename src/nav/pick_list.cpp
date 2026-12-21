// SPDX-License-Identifier: GPL-3.0-only
#include "pick_list.h"

#include <algorithm>

namespace re2a::nav {
namespace {
constexpr const char* kNames[] = {"Objectives", "Items", "Collectibles", "Doors", "Objects", "Signs"};
constexpr int kGroups = static_cast<int>(Group::Count);
constexpr uint32_t kHold = 250;  // ms
}  // namespace

PickList::Holding::Event PickList::Holding::tick(bool down, bool used, uint32_t now) {
    if (down && !down_) { down_ = true, opened_ = false, since_ = now; return Event::None; }
    if (down && !opened_ && (used || now - since_ >= kHold)) { opened_ = true; return Event::Open; }
    if (!down && down_) { down_ = false; return opened_ ? Event::Close : Event::ShortPress; }
    return Event::None;
}

void PickList::set(std::vector<Seen> things) {
    things_ = std::move(things);
    std::stable_sort(things_.begin(), things_.end(), [](const Seen& a, const Seen& b) { return a.metres < b.metres; });
}

std::vector<const Seen*> PickList::of(Group g) const {
    std::vector<const Seen*> all;
    for (const Seen& s : things_) if (s.group == g) all.push_back(&s);
    return all;
}

const Seen* PickList::chosen() const {
    const auto all = of(group_);
    if (all.empty()) return nullptr;
    const auto id = at_.find(group_);
    for (const Seen* s : all) if (id != at_.end() && s->id == id->second) return s;
    return all[0];
}

void PickList::speak(bool with_group) {
    const auto all = of(group_);
    const Seen* s = chosen();
    if (!s) { say_("Nothing seen yet"); return; }
    at_[group_] = s->id;
    std::string text = with_group ? std::string(kNames[static_cast<int>(group_)]) + ". " : "";
    text += s->name + ", ";
    if (s->placed && s->metres < kNoWay) { const int m = std::max(1, static_cast<int>(std::lround(s->metres))); text += std::to_string(m) + (m == 1 ? " metre, " : " metres, "); }
    text += s->placed ? where_(*s) : "place not known";
    if (s->placed && s->metres >= kNoWay) text += ", no way known";
    const auto index = std::find(all.begin(), all.end(), s) - all.begin();
    say_(text + ", " + std::to_string(index + 1) + " of " + std::to_string(all.size()));
}

void PickList::open() {
    open_ = true;
    at_.clear();  // each time from the nearest
    if (of(group_).empty()) for (int g = 0; g < kGroups; ++g) if (!of(static_cast<Group>(g)).empty()) { group_ = static_cast<Group>(g); break; }
    speak(true);
}

void PickList::change_group(int by) {
    for (int i = 1; i <= kGroups; ++i) {
        const auto g = static_cast<Group>(((static_cast<int>(group_) + by * i) % kGroups + kGroups) % kGroups);
        if (!of(g).empty()) { group_ = g; break; }
    }
    speak(true);
}

void PickList::step(int by) {
    const auto all = of(group_);
    const Seen* s = chosen();
    if (s) {
        const int n = static_cast<int>(all.size()), at = static_cast<int>(std::find(all.begin(), all.end(), s) - all.begin());
        at_[group_] = all[((at + by) % n + n) % n]->id;
    }
    speak(false);
}

}  // namespace re2a::nav
