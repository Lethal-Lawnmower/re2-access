// SPDX-License-Identifier: GPL-3.0-only
// The list of places that opens while its button is held: what is said and what is chosen. No Windows and no game in here.
#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "walk_map.h"

namespace re2a::nav {

enum class Group { Objectives, Items, Collectibles, Doors, Objects, Signs, Count };
struct Seen { std::string id; Group group; std::string name; Spot at; float metres = kNoWay; bool placed = true; bool ladder = false; };  // metres on foot; kNoWay: none known. Not placed: nobody knows where

class PickList {
public:
    using Say = std::function<void(const std::string&)>;          // always cuts off the last
    using Where = std::function<std::string(const Seen&)>;        // "ahead left"
    PickList(Say say, Where where) : say_(std::move(say)), where_(std::move(where)) {}

    // Nearest first. The chosen entry stays chosen while the list is open.
    void set(std::vector<Seen> things);
    void open();
    void close() { open_ = false; }
    bool is_open() const { return open_; }
    void change_group(int by);                                     // skips empty groups
    void step(int by);
    const Seen* chosen() const;
    const Seen* nearest(Group g) const { const auto all = of(g); return all.empty() ? nullptr : all[0]; }

    // The right button as seen by the game: a short press stays the game's, holding opens the list.
    class Holding {
    public:
        enum class Event { None, Open, Close, ShortPress };
        Event tick(bool down, bool used, uint32_t now);            // used: a direction or the stick was pressed meanwhile
        bool hiding() const { return down_; }
    private:
        bool down_ = false, opened_ = false;
        uint32_t since_ = 0;
    };

private:
    std::vector<const Seen*> of(Group g) const;
    void speak(bool with_group);

    Say say_;
    Where where_;
    std::vector<Seen> things_;
    std::map<Group, std::string> at_;                              // chosen id of each group
    Group group_ = Group::Items;
    bool open_ = false;
};

}  // namespace re2a::nav
