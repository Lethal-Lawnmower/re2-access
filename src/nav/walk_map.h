// SPDX-License-Identifier: GPL-3.0-only
// The walkable cells of one area and the search for a way. Metres, y up. No Windows and no game in here.
// The cells come from the game's own navigation mesh, which already keeps the body's width away from walls.
#pragma once
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace re2a::nav {

struct Spot { float x = 0, y = 0, z = 0; };
inline float distance(const Spot& a, const Spot& b) { return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z); }
inline float flat(const Spot& a, const Spot& b) { return std::hypot(a.x - b.x, a.z - b.z); }

constexpr int kNone = -1;
constexpr float kNoWay = 1e9f;

enum class How : uint8_t { Walk, Ladder, Drop, Step, Lift, Cross };  // Cross: a scene, a bridge or a hole takes the player over

class WalkMap {
public:
    struct Cell { int point[3]; uint16_t room, kind; Spot middle; };
    struct Link { int from, to; How how; Spot a, b, out, in; int gate = kNone; };  // a, b: the shared edge. out, in: where it is left and entered. gate: the door that shuts this link alone, such as a lift without power
    struct Opener { char side; uint8_t key; std::vector<int> items; };  // side A, B or * for both; key 0 not from here, 1 needs an item, 2 by hand
    struct Door { std::string name; Spot at; std::vector<int> cells; std::vector<Opener> openers; };

    // Nothing if the data is damaged or of another format.
    static std::optional<WalkMap> read(const std::vector<uint8_t>& data);

    // The cell under a place, or the nearest within `reach`. Things on tables belong to the floor below.
    int cell_at(const Spot& p, float reach = 1.6f, float* away = nullptr, float above = 2.2f) const;
    // The same for the player: feet are on the floor, so a floor far below does not count unless there is no other.
    int cell_under(const Spot& feet, float reach = 1.6f) const;

    // Where to stand for a thing on a shelf or a counter. The nearest floor can be a strip behind it that belongs to nothing;
    // then the nearest place on a much larger part of the floor is meant. Otherwise the thing's own place.
    Spot beside(const Spot& thing, float reach = 2) const;

    // For a place beside the map: the nearest floor on about the same height that is more than a scrap.
    std::optional<Spot> nearest_floor(const Spot& p, float reach) const;

    struct Closed {
        std::vector<uint8_t> doors;      // for each door: not 0 = closed
        std::vector<Spot> bumps;         // places where the player got stuck
        bool through = false;            // go through closed doors at a high price: to learn which ones are in the way
    };
    // The closed door the player stands in, or kNone. A doorway has cells on both sides of the door, so from there both sides look open:
    // the way then has to start where the player came from.
    int in_closed_door(const Spot& feet, const std::vector<uint8_t>& closed) const;
    // The way from everywhere to one goal.
    struct Field {
        Spot goal;
        int goal_cell = kNone;
        std::vector<float> left;         // for each link: metres to the goal after taking it
        std::vector<int> next;           // the link after it; kNone = straight to the goal
    };
    Field field(const Spot& goal, const Closed& closed, float reach = 1.6f) const;

    struct Turn { Spot at; How how = How::Walk; };  // how: the way from the turn before to this one
    struct Way {
        bool found = false;
        float length = 0;
        std::vector<Turn> turns;         // where it bends; the first is the start, the last the goal
        std::vector<int> doors;          // doors passed, in order
    };
    Way way(const Field& field, const Spot& start) const;
    float metres(const Field& field, const Spot& start) const;  // faster, a little too long; kNoWay

    // Everything the player can get to with these doors closed, and the closed doors found on the way.
    struct Reach { std::vector<uint8_t> cells, doors; };
    Reach reach(const Spot& start, const Closed& closed) const;

    const std::string& name() const { return name_; }
    const std::string& room(int cell) const { return rooms_[cells_[cell].room]; }
    const std::vector<Cell>& cells() const { return cells_; }
    const std::vector<Link>& links() const { return links_; }
    const std::vector<Door>& doors() const { return doors_; }
    float height(int cell, const Spot& p) const;                // of the floor there
    int door_of(int cell) const { return door_of_[cell]; }
    // Is the straight line between two places inside the cells, without closed doors?
    bool clear(const Spot& from, const Spot& to, const Closed& closed) const;

private:
    Spot corner(int cell, int i) const { return points_[cells_[cell].point[i]]; }
    float off(int cell, const Spot& p, Spot* nearest = nullptr) const;  // 0 inside
    int first_link(const Field& field, int cell, const Spot& start, float* metres) const;
    int shut_by(const Link& l, const Closed& closed) const;
    void finish();

    std::string name_;
    std::vector<Spot> points_;
    std::vector<std::string> rooms_;
    std::vector<Cell> cells_;
    std::vector<Link> links_;
    std::vector<Door> doors_;
    std::vector<std::vector<int>> out_, in_;  // links of each cell
    std::vector<int> door_of_;
    std::vector<int> part_, part_size_;       // cells that hang together, closed doors or not
    std::unordered_map<int64_t, std::vector<int>> grid_;
};

// Doors in the order they must be opened to reach a goal, each with what is needed first.
struct Stage { int door; std::optional<Spot> fetch; };
struct Keys {
    std::vector<uint8_t> openable;                 // for each door: can be opened now
    std::vector<std::vector<Spot>> key_places;     // for each door: places where something is that opens it, as far as the player may know
    std::vector<std::optional<Spot>> from = {};    // for each door: it opens only from here, once this place can be reached
};
// Nothing: no way is known. Empty: the way is open.
std::optional<std::vector<Stage>> order_of_doors(const WalkMap& map, const Spot& start, const Spot& goal, const WalkMap::Closed& closed, const Keys& keys);

}  // namespace re2a::nav
