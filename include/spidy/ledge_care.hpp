#pragma once
#include "swing.hpp"
#include <algorithm>
#include <cmath>

// A drop ahead of a player on foot (December 22: "native run makes me move too
// fast at times I over shot my target I'm at a ledge a fall off the building
// trying to move a little closer"). Coming to one he slows to a walk and stands
// before it, and the game's run is off, unless the stick is pushed all the way:
// then he means to go over it, and nothing holds him.
namespace spidy::ledge_care {
constexpr float none = 99, meant = .95f;
// How far along `way` the ground he stands on ends, metres; none: it goes on, or
// something stands in the way. `hero`: the middle of him.
inline float ahead(const WorldQueries& world, Vec3 hero, Vec3 way) {
    way.y = 0;
    if (!finite(hero) || !finite(way) || length(way) < .1f)
        return none;
    way = normalized(way);
    const auto under = world.cityRaycast(hero, {0, -1, 0}, 2);
    if (!under || under->normal.y < .5f)
        return none;
    float ground = under->point.y;
    for (float far = .5f; far < 7; far += far < 3 ? .35f : .7f) {
        if (world.cityRaycast(hero, way, far + .3f))
            return none;
        const Vec3 from = hero + way * far;
        // A step or a kerb is no drop; more than a man's height is.
        const auto floor = world.cityRaycast(from, {0, -1, 0}, hero.y - ground + 2.2f);
        if (!floor)
            return far;
        ground = floor->point.y;
        hero.y = std::min(hero.y, ground + 1.1f);
    }
    return none;
}
// The stick the game gets with a drop `ledge` ahead at `speed`; true: no run.
inline bool slows(float ledge, float speed, float& right, float& forward) {
    const float tilt = std::hypot(right, forward);
    if (!std::isfinite(ledge) || !std::isfinite(tilt) || tilt >= meant || ledge >= 1.4f + std::max(0.f, speed) * .5f)
        return false;
    const float most = .5f * std::clamp((ledge - .55f) / 1.6f, 0.f, 1.f);
    if (tilt > most && tilt > 1e-4f) {
        right *= most / tilt;
        forward *= most / tilt;
    }
    return true;
}
} // namespace spidy::ledge_care
