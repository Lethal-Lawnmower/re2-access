// SPDX-License-Identifier: GPL-3.0-only
#include "guide.h"

#include <algorithm>

namespace re2a::nav {
namespace {

constexpr float kPi = 3.14159265f;
constexpr float kAhead = 2.5f;            // the beacon runs this far in front
constexpr float kArrived = 1.0f;
constexpr float kNotice = 5.0f;           // doors, ladders and drops are told this far ahead
constexpr float kFarOff = 6.0f;           // strayed so far, arriving is worth words again
constexpr float kSameFloor = 1.5f;
constexpr float kDoorway = 6;             // the cells of a doorway or a barrier can be long
constexpr uint32_t kStuck = 1500;         // pushing and standing for so long
constexpr size_t kMostBumps = 6;
constexpr uint32_t kLost = 4000;          // off the map for so long before it is said: lifts and scenes pass through places without floor
constexpr uint32_t kSayAgain = 8000;      // the same "Blocked" not more often: one line every 1.5 s is more than speech can keep up with

// Right positive. In this game +x is to the left of +z: measured from stick, camera and steps of a real play.
float turn_to(const Live& live, const Spot& to) { return std::remainder(live.yaw - std::atan2(to.x - live.feet.x, to.z - live.feet.z), 2 * kPi); }

std::string metres(float m) {
    const int n = std::max(1, static_cast<int>(std::lround(m)));
    return std::to_string(n) + (n == 1 ? " metre" : " metres");
}

}  // namespace

std::string Guide::direction(const Live& live, const Spot& to) {
    static constexpr const char* kWords[] = {"ahead", "ahead right", "right", "behind right", "behind", "behind left", "left", "ahead left"};
    return kWords[(static_cast<int>(std::lround(turn_to(live, to) / (kPi / 4))) + 8) % 8];
}

uint32_t Guide::pause(float left) { 
    // Each metre quickens it by the same share, so that getting nearer is heard all the way (the user's wish after test 25).
    constexpr float kFastest = 110, kSlowest = 800;
    return static_cast<uint32_t>(std::lround(kFastest * std::pow(kSlowest / kFastest, std::clamp((left - kArrived) / (30 - kArrived), 0.0f, 1.0f))));
}

Spot Guide::along(const WalkMap::Way& way, float metres, size_t* turn) {
    if (turn) *turn = way.turns.size() - 1;
    for (size_t i = 1; i < way.turns.size(); ++i) {
        const Spot &a = way.turns[i - 1].at, &b = way.turns[i].at;
        const float d = distance(a, b);
        // Never past a bend that would put a wall between, and never down a ladder or a drop: first to its edge.
        if (d >= metres || way.turns[i].how != How::Walk) {
            if (turn) *turn = i;
            const float t = way.turns[i].how != How::Walk ? 0 : d > 0 ? metres / d : 1;
            return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
        }
        metres -= d;
    }
    return way.turns.back().at;
}

// As far ahead as the player can walk straight to: a beacon behind a corner would lead into the wall.
Spot Guide::beacon() const {
    for (float ahead = kAhead; ahead > 0.3f; ahead -= 0.3f) {
        const Spot at = along(way_, ahead);
        if (map_->clear(way_.turns[0].at, at, {})) return at;
    }
    return along(way_, 0.3f);
}

void Guide::set_map(std::shared_ptr<const WalkMap> map) {
    if (map == map_) return;
    map_ = std::move(map);
    closed_ = {};
    if (map_) closed_.doors.assign(map_->doors().size(), 0);
    way_ = {};
    stale_ = true;
}

void Guide::set_closed(std::vector<uint8_t> doors) {
    if (!map_ || doors.size() != map_->doors().size() || doors == closed_.doors) return;
    closed_.doors = std::move(doors);
    stale_ = true;
}

void Guide::start(Goal goal, uint32_t now) {
    told_ = goal.again || (on_ && goal.id == goal_.id);
    goal_ = std::move(goal);
    strayed_ = 0;
    on_ = stale_ = true;
    told_none_ = false;
    if (!goal_.again) said_door_ = kNone, said_climb_ = {kNoWay, 0, 0};
    closed_.bumps.clear();
    said_blocked_.clear();
    crossing_.reset();
    beep_at_ = now, still_since_ = now, lost_since_ = now;
}

void Guide::move_goal(const Spot& at) {
    if (distance(at, goal_.at) < 0.5f) return;
    goal_.at = at;
    stale_ = true;
}

// First the open way; without one, the way through closed doors up to the first of them.
void Guide::plan() {
    stale_ = false;
    closed_.through = false;
    field_ = map_->field(goal_.at, closed_);
    behind_ = map_->metres(field_, start_of_way()) >= kNoWay;
    if (!behind_) return;
    closed_.through = true;
    field_ = map_->field(goal_.at, closed_);
    closed_.through = false;
}

Spot Guide::start_of_way() {
    const int door = map_->in_closed_door(live_.feet, closed_.doors), goal = map_->cell_at(goal_.at);
    if (door == kNone) clear_ = live_.feet;
    else if (clear_ && distance(*clear_, live_.feet) < kDoorway && (goal == kNone || map_->door_of(goal) != door)) return *clear_;
    return live_.feet;
}

bool Guide::follow() {
    way_ = map_->way(field_, start_of_way());
    if (!way_.found && !behind_) { plan(); way_ = map_->way(field_, start_of_way()); }  // left the part of the map the plan was for
    return way_.found;
}

std::string Guide::door_text(int door) const {
    const std::string words = words_ ? words_(door) : "";
    return words.empty() ? "Door" : words;
}

void Guide::announce(bool first) {
    if (told_) return;
    told_ = true;
    std::string text = goal_.name + ", " + metres(way_.length) + ", " + direction(live_, beacon());
    if (behind_) for (int d : way_.doors) if (closed_.doors[d]) { if (distance(map_->doors()[d].at, goal_.at) > 0.5f) text += ", way closed: " + door_text(d); said_door_ = d; break; }
    say_(text, first);
}

// Closed doors, ladders and drops shortly before they are reached. Each is told once.
void Guide::notice_ahead() {
    float run = 0;
    for (size_t i = 1; i < way_.turns.size() && run < kNotice; ++i) {
        const auto& turn = way_.turns[i];
        if (turn.how != How::Walk && turn.how != How::Step) {
            const Spot& edge = way_.turns[i - 1].at;
            if (distance(edge, said_climb_) > 2) {
                said_climb_ = edge;
                const bool up = turn.at.y > edge.y;
                say_(std::string(turn.how == How::Ladder ? up ? "Ladder up, " : "Ladder down, " : turn.how == How::Lift ? up ? "Lift up, " : "Lift down, " : turn.how == How::Cross ? "Way on, " : "Drop down, ") + direction(live_, edge), false);
            }
            break;
        }
        run += distance(way_.turns[i - 1].at, turn.at);
    }
    for (int d : way_.doors) {
        if (!closed_.doors[d]) continue;
        const Spot& at = map_->doors()[d].at;
        if (d != said_door_ && flat(at, live_.feet) < kNotice && std::abs(at.y - live_.feet.y) < kSameFloor) {
            said_door_ = d;
            say_(door_text(d) + ", in the way, " + direction(live_, at), false);
        }
        break;
    }
}

// Pushing and standing: something is there that the map does not know. The place becomes dear, so another way is taken if there is one.
void Guide::watch_stick(uint32_t now) {
    if (!live_.pushing || distance(live_.feet, still_at_) > 0.3f) { still_at_ = live_.feet, still_since_ = now; return; }
    if (now - still_since_ < kStuck) return;
    still_since_ = now;
    if (goal_.close && way_.length < 1.2f) { arrive(); return; }  // the table it lies on
    if (behind_) for (int d : way_.doors) if (closed_.doors[d] && flat(map_->doors()[d].at, live_.feet) < 2) return;  // it is the closed door, and that was said
    const Spot to = along(way_, 0.8f);
    if (std::abs(turn_to(live_, to)) > kPi / 3) return;  // the player pushes elsewhere
    if (closed_.bumps.size() == kMostBumps) closed_.bumps.erase(closed_.bumps.begin());
    closed_.bumps.push_back(to);
    const float before = way_.length;
    plan();
    const bool other = follow() && way_.length > before + 1;
    const std::string text = other ? "Blocked, another way, " + metres(way_.length) + ", " + direction(live_, beacon()) : "Blocked, " + direction(live_, to);
    if (text == said_blocked_ && now - blocked_at_ < kSayAgain) return;
    said_blocked_ = text, blocked_at_ = now;
    say_(text, false);
}

void Guide::arrive() {
    on_ = false;
    if (goal_.quiet) return;
    play_(Noise::Arrived, goal_.at);
    if (goal_.again && strayed_ < kFarOff) return;
    say_("Arrived, " + goal_.name + ", " + direction(live_, goal_.at), false);
}

void Guide::tick(const Live& live, uint32_t now) {
    if (distance(live_.feet, live.feet) > 1 && live.free) beep_at_ = now;  // after a ladder, a drop or a scene the last sound points the wrong way
    live_ = live;
    if (!on_ || !map_ || !live.free) { still_since_ = lost_since_ = now; return; }
    if (stale_) plan();
    if (!follow()) {
        // On a bridge or in a passage that the map has no floor for: the sound stays at its far end.
        if (crossing_ && distance(*crossing_, live.feet) < 40) {
            lost_since_ = now;
            if (static_cast<int32_t>(now - beep_at_) < 0) return;
            const float left = flat(*crossing_, live.feet), part = left > kAhead ? kAhead / left : 1;
            play_(Noise::Way, {live.feet.x + (crossing_->x - live.feet.x) * part, live.feet.y + 1.2f, live.feet.z + (crossing_->z - live.feet.z) * part});
            beep_at_ = now + pause(left);
            return;
        }
        // Beside the map: first to its nearest floor.
        if (map_->cell_under(live.feet) == kNone)
            if (const auto floor = map_->nearest_floor(live.feet, 15); floor && map_->metres(field_, *floor) < kNoWay) {
                lost_since_ = now;
                if (static_cast<int32_t>(now - beep_at_) < 0) return;
                play_(Noise::Way, {floor->x, floor->y + 1.2f, floor->z});
                beep_at_ = now + pause(flat(*floor, live.feet) + map_->metres(field_, *floor));
                return;
            }
        if (!told_none_ && now - lost_since_ >= kLost) say_(goal_.name + ", no way known", false), told_none_ = true;
        return;
    }
    told_none_ = false, lost_since_ = now;
    strayed_ = std::max(strayed_, way_.length);
    crossing_.reset();
    for (size_t i = 1; i < way_.turns.size() && i < 4; ++i)
        if (way_.turns[i].how == How::Cross && distance(way_.turns[i - 1].at, live.feet) < kNotice) { crossing_ = way_.turns[i].at; break; }
    const float near_enough = goal_.close ? 0.35f : goal_.quiet ? 0.5f : kArrived + (way_.turns.size() > 1 ? 0.0f : 1.0f);
    if (way_.length < near_enough && std::abs(goal_.at.y - live.feet.y) < 2.5f) {
        arrive();
        return;
    }
    announce(true);
    notice_ahead();
    watch_stick(now);
    if (!on_) return;
    if (static_cast<int32_t>(now - beep_at_) < 0) return;
    // Before a closed door the beacon stands in the door, not behind it.
    Spot at = beacon();
    if (behind_)
        for (int d : way_.doors) if (closed_.doors[d]) { if (flat(map_->doors()[d].at, live.feet) < kAhead && map_->clear(live.feet, map_->doors()[d].at, {})) at = map_->doors()[d].at; break; }
    play_(Noise::Way, {at.x, at.y + 1.2f, at.z});
    beep_at_ = now + pause(way_.length);
}

}  // namespace re2a::nav
