// SPDX-License-Identifier: GPL-3.0-only
#include "rays.h"

#include <algorithm>
#include <cmath>

#include "log.h"

namespace re2a::rays {
using reframework::API;
using game::Object;
namespace {
struct alignas(16) Vec4 { float x, y, z, w; };

Object* create(const char* type) {
    auto* definition = API::get()->tdb()->find_type(type);
    Object* made = definition ? definition->create_instance() : nullptr;
    if (made) made->add_ref();
    return made;
}

// Read afresh: the game may replace them when it loads its collision settings.
Object* filter_object(Filter filter) {
    constexpr const char* holder = "app.Collision.CollisionSystem.Filter";
    switch (filter) {
        case Filter::walls: return game::static_object(holder, "TerrainAll");
        case Filter::doors: return game::static_object(holder, "TerrainDoorHit");
        case Filter::aim: return game::static_object(holder, "AimTargetCheck");
        case Filter::damage: return game::static_object(holder, "DamageHitEnemy");
    }
    return nullptr;
}
}  // namespace

bool cast(const game::Vec3& from, const game::Vec3& to, Filter filter, bool all, std::vector<Hit>& hits) {
    hits.clear();
    static Object* query = create("via.physics.CastRayQuery");
    static Object* result = create("via.physics.CastRayResult");
    static auto* run = API::get()->tdb()->find_method("via.physics.System", "castRay(via.physics.CastRayQuery, via.physics.CastRayResult)");
    static bool told = false;
    Object* mask = filter_object(filter);
    if (!query || !result || !run || !mask) {
        if (!told) log_write("rays: not possible (query %d, result %d, method %d, filter %d)", query != nullptr, result != nullptr, run != nullptr, mask != nullptr);
        told = true;
        return false;
    }
    Vec4 start{from.x, from.y, from.z, 1}, end{to.x, to.y, to.z, 1};
    reframework::InvokeRet out;
    if (!game::call(query, "clearOptions", out) || !game::call(result, "clear", out)) return false;
    game::call(query, "enableNearSort", out);
    if (all) game::call(query, "enableAllHits", out);
    if (!game::call(query, "set_FilterInfo", {mask}, out) || !game::call(query, "setRay(via.vec3, via.vec3)", {&start, &end}, out)) return false;
    if (run->invoke(nullptr, std::vector<void*>{query, result}).exception_thrown) return false;
    int n = 0;
    if (!game::get_int(result, "get_NumContactPoints", n)) return false;
    for (int i = 0; i < std::min(n, 32); ++i) {
        reframework::InvokeRet point, what;
        if (!game::call(result, "getContactPoint", {(void*)(intptr_t)i}, point)) continue;
        Hit hit;
        memcpy(&hit.at, point.bytes.data(), sizeof hit.at);  // via.physics.ContactPoint: Position, Normal
        memcpy(&hit.normal, point.bytes.data() + 16, sizeof hit.normal);
        hit.distance = std::hypot(hit.at.x - from.x, hit.at.y - from.y, hit.at.z - from.z);
        if (!std::isfinite(hit.distance)) continue;
        if (game::call(result, "getContactCollidable", {(void*)(intptr_t)i}, what)) hit.collidable = (Object*)what.ptr;
        hits.push_back(hit);
    }
    std::sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.distance < b.distance; });
    return true;
}
}  // namespace re2a::rays
