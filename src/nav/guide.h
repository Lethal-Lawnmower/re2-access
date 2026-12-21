// SPDX-License-Identifier: GPL-3.0-only
// Leads the player along the way to a goal: where the beacon sounds and what is said. No Windows and no game in here.
#pragma once
#include <functional>
#include <memory>

#include "walk_map.h"

namespace re2a::nav {

// What the game says now.
struct Live {
    bool free = false;     // the player can walk
    Spot feet;
    float yaw = 0;         // where the camera looks, radians: 0 = +z, a quarter turn = +x, which is to the left
    bool pushing = false;  // the stick is pushed
};

struct Goal {
    std::string id;        // the same goal is not announced twice
    std::string name;
    Spot at;
    bool close = false;    // something to pick up: lead right up to it, within reach of the hand
    bool quiet = false;    // only a stop on the way: nothing is said or heard on arrival
    bool again = false;    // strayed from it after arriving: the sound alone leads back, words only after a long way round
};

enum class Noise { Way, Arrived };

class Guide {
public:
    using Say = std::function<void(const std::string&, bool interrupt)>;
    using Play = std::function<void(Noise, const Spot&)>;
    // What to say of a door in the way, for example "Door, needs a key". Empty: only "Door".
    using DoorWords = std::function<std::string(int door)>;
    Guide(Say say, Play play) : say_(std::move(say)), play_(std::move(play)) {}

    void set_map(std::shared_ptr<const WalkMap> map);          // none: away from any map; a goal stays and goes on when its map is back
    void set_closed(std::vector<uint8_t> doors);               // in the map's order
    void set_door_words(DoorWords words) { words_ = std::move(words); }

    void start(Goal goal, uint32_t now);
    void move_goal(const Spot& at);                            // a goal that walks: no new announcement
    void stop() { on_ = false; }
    bool on() const { return on_; }
    bool lost() const { return on_ && told_none_; }            // no way has been known for some seconds
    void tick(const Live& live, uint32_t now);
    bool crossing() const { return on_ && crossing_.has_value(); }
    float left() const { return way_.found ? way_.length : kNoWay; }
    const WalkMap::Way& way() const { return way_; }

    static Spot along(const WalkMap::Way& way, float metres, size_t* turn = nullptr);  // the place so far down the way
    static std::string direction(const Live& live, const Spot& to);
    static uint32_t pause(float left);                         // between two beacon sounds, ms

private:
    void plan();
    bool follow();
    Spot start_of_way();                                       // the player, or where they stepped into a closed doorway
    Spot beacon() const;
    void announce(bool first);
    void notice_ahead();
    void watch_stick(uint32_t now);
    void arrive();
    std::string door_text(int door) const;

    Say say_;
    Play play_;
    DoorWords words_;
    std::shared_ptr<const WalkMap> map_;
    WalkMap::Closed closed_;
    WalkMap::Field field_;
    WalkMap::Way way_;
    Goal goal_;
    Live live_;
    float strayed_ = 0;                                        // the longest way back since then, metres
    bool on_ = false, stale_ = true, told_ = false, told_none_ = false, behind_ = false;
    int said_door_ = kNone;
    Spot said_climb_;
    uint32_t beep_at_ = 0, still_since_ = 0, lost_since_ = 0, blocked_at_ = 0;
    std::string said_blocked_;
    Spot still_at_;
    std::optional<Spot> clear_;                                // last place outside closed doors
    std::optional<Spot> crossing_;                             // the far end of a passage without floor in the map that begins here
};

}  // namespace re2a::nav
