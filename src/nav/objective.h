// SPDX-License-Identifier: GPL-3.0-only
// From the game's objective to the next place to walk to: across areas and through locked doors. No Windows and no game in here.
#pragma once
#include <array>
#include <functional>
#include <map>
#include <memory>

#include "walk_map.h"

namespace re2a::nav {

using Id = std::array<uint8_t, 16>;
// Some ids are no flag of the game but stand for "this item was picked up once" (make_goals.py writes them): "taken", then the number. 0: a flag.
inline int taken_item(const Id& id) {
    constexpr uint8_t kMark[] = {'t', 'a', 'k', 'e', 'n', 0};
    for (int i = 0; i < 6; ++i) if (id[i] != kMark[i]) return 0;
    return id[14] | id[15] << 8;
}

// Something about flags and items held: true if every term of one of the groups is true. Empty: never true.
struct Term { bool item = false, negated = false; Id flag{}; int id = 0; };
using Condition = std::vector<std::vector<Term>>;

struct Target { std::string area; char who; Spot at; Id until; std::string words = {}; std::vector<int> needs = {}; };  // who: L, C or *; counts until this flag is on (all zero: always)
// What has to be done first, one after the other. Without an area there is no place to lead to: then `words` are said, or nothing.
struct Task { std::string area; char who; Spot at; Condition until; std::string words; std::vector<int> needs = {}; };  // needs: one of these items is used there
struct Part { Id done; std::vector<Target> targets; std::vector<Task> tasks = {}; };
struct Objective { Id text, start; std::vector<Part> parts; std::vector<Id> titles = {}; };      // the last part ends it
struct KeyPlace { std::string area; char who; int item; Spot at; Id taken; };

struct Step {
    enum Kind { None, Goal, Passage, Key, Door } kind = None;       // Passage: where the way goes over into another area
    std::string area;                                              // the map to walk on
    Spot at;
    int door = kNone;                                              // the locked door it is about, in that map
    int item = 0;                                                  // Key: what to fetch
    bool ride = false;                                             // Passage: a lift or a scene takes the player over; something has to be done there
    bool by_hand = false;                                          // Door: opens by hand, without an item
    std::string words = {};                                        // Goal: what is there, if known
    bool for_key = false;                                          // Passage: on the way to an item for a locked door
};

class Story {
public:
    using IsOn = std::function<bool(const Id&)>;
    using Held = std::function<bool(int)>;                         // is this item carried?
    static bool met(const Condition& condition, const IsOn& on, const Held& held);
    bool read_goals(const std::string& text);                      // goals.txt of tools/make_goals.py
    void add_map(std::shared_ptr<const WalkMap> map) { maps_[map->name()] = std::move(map); }
    int settle();                                                  // once all is read: from things to places to stand; how many moved
    // Where a lift or a scene at this place takes the player to; nothing for an ordinary way over. For trials.
    std::optional<std::pair<std::string, Spot>> ride(const std::string& area, const Spot& at, char who) const;
    const std::map<std::string, std::shared_ptr<const WalkMap>>& maps() const { return maps_; }
    std::vector<Id> flags() const;                                 // every flag that is asked for
    const std::vector<Objective>& objectives() const { return objectives_; }

    const Objective* find(const Id& text, const IsOn& on) const;
    // Places of the parts that are still open; those of the last part only when nothing else is left.
    // Of a part with tasks only the first open task counts. A task without a place in any open part means no places at all;
    // `hint` then gets its words.
    static std::vector<Target> open_targets(const Objective& o, char who, const IsOn& on, const Held& held, std::string* hint = nullptr);

    // Doors with a lock that was not opened yet, as the flags say. Doors without a flag count as open until they are met.
    std::vector<uint8_t> locked(const WalkMap& map, const IsOn& on, const Held& held) const;
    // The flag of the door's lock says it was opened. False for doors without a flag.
    bool unlocked(const WalkMap& map, int door, const IsOn& on, const Held& held) const;
    // Is it a condition that opens and shuts this door, so that it can shut again?
    bool has_gate(const WalkMap& map, int door) const { return gates_.count({map.name(), map.doors()[door].name}) != 0; }
    // Does the player stand on the side of a door from which it cannot be opened?
    bool wrong_side(const std::string& area, int door, const Spot& feet) const;
    // Where to go first. `here`: the areas the player can be in. `closed`: locked doors of each area.
    // `item_held`: the player carries it. Takes some milliseconds: not for every picture.
    Step next(const std::vector<std::string>& here, const Spot& feet, const std::vector<Target>& targets, char who,
              const std::map<std::string, std::vector<uint8_t>>& closed, const std::function<bool(int)>& item_held, const IsOn& on, bool look_for_keys = true) const;

private:
    // The first step towards an item without which no way leads to the targets.
    std::optional<Step> key_first(const std::vector<std::string>& here, const Spot& feet, const std::vector<Target>& targets, char who,
                                  const std::map<std::string, std::vector<uint8_t>>& closed, const Held& item_held, const IsOn& on) const;
    struct Passage { std::string from; Spot leave, arrive; char who; Condition open = {}; };  // by the area one arrives in
    std::map<std::string, std::shared_ptr<const WalkMap>> maps_;
    std::vector<Objective> objectives_;
    std::multimap<std::string, Passage> passages_;
    std::map<std::pair<std::string, std::string>, Id> door_flags_;
    std::map<std::pair<std::string, std::string>, Condition> gates_;  // shutters and the like: open while this is true
    std::vector<KeyPlace> keys_;
    // Where a door has to be opened from, if its two sides differ.
    std::optional<Spot> opens_from(const std::string& area, int door) const;
    std::map<std::pair<std::string, std::string>, std::array<Spot, 2>> sides_;  // places beside such doors, side A and side B
};

}  // namespace re2a::nav
