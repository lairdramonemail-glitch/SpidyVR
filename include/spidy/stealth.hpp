#pragma once
#include "swing.hpp"
#include <algorithm>
#include <cmath>
#include <optional>
// The other two Spider-Men keep quiet with him (the player, December 23): till
// somebody notices they fight nobody; on a perch of his they perch near by; and
// called, one of them has the enemy up to him on a web, as Spidey does for Mary
// Jane at Grand Central. Seen, it is the fight they always had.
namespace spidy::stealth {
// Whether they know. Some enemies show no sign of it: one of them hurt will do.
class Alarm {
  public:
    static constexpr float after = 7;
    bool update(float dt, bool noticed, bool hurt) {
        left_ = noticed || hurt ? after : std::max(0.f, left_ - (std::isfinite(dt) ? std::clamp(dt, 0.f, .1f) : 0.f));
        return left_ > 0;
    }

  private:
    float left_{};
};
// Where one of them waits: on something, or hanging by a web from `anchor`.
struct Post {
    Vec3 at{}, look{0, 0, 1}, anchor{};
    bool hangs{}, pulls{}; // pulls: his web is on the one at `anchor`
};
inline std::optional<Vec3> edgeOf(Vec3 at, Vec3 look, const WorldQueries& world) {
    std::optional<Vec3> best;
    float most = -2;
    for (int i = 0; i < 8; ++i) {
        const float a = .785398f * static_cast<float>(i);
        const Vec3 way{std::sin(a), 0, std::cos(a)};
        if (world.cityRaycast(at + Vec3{0, .5f, 0}, way, 1.1f) || world.cityRaycast(at + way * 1.f + Vec3{0, .5f, 0}, {0, -1, 0}, 3.2f))
            continue;
        if (const float by = dot(way, look); by > most) {
            most = by;
            best = way;
        }
    }
    return best;
}
// Up to two places to perch round `centre`, seen from `eyes`, no lower than
// `least`: at an edge, near his own height, apart.
inline unsigned perches(Vec3 centre, Vec3 eyes, Vec3 look, float least, const WorldQueries& world, Post (&out)[2]) {
    look.y = 0;
    look = length(look) > .1f ? normalized(look) : Vec3{0, 0, 1};
    struct Found {
        Post post;
        float cost;
    } found[48];
    unsigned n{};
    for (const float r : {2.5f, 4.f, 6.f, 8.5f})
        for (int i = 0; i < 12; ++i) {
            const float a = .523599f * static_cast<float>(i);
            const Vec3 from = centre + Vec3{std::sin(a) * r, 4.5f, std::cos(a) * r};
            const auto hit = world.cityRaycast(from, {0, -1, 0}, 9);
            if (!hit || !finite(hit->point) || hit->normal.y < .6f || hit->point.y < least)
                continue;
            const Vec3 at = hit->point, chest = at + Vec3{0, 1, 0}, to = chest - eyes;
            const float far_ = length(to);
            if (world.cityRaycast(at + Vec3{0, .2f, 0}, {0, 1, 0}, 1.5f) ||
                (far_ > .5f && world.cityRaycast(eyes, to / far_, far_ - .3f)))
                continue;
            const auto edge = edgeOf(at, look, world);
            const float dy = std::abs(at.y - centre.y);
            if (!edge && dy > 1.5f)
                continue;
            found[n++] = {{at, edge.value_or(look), {}, false, false}, dy + std::abs(r - 4) * .3f + (edge ? 0.f : 5.f)};
        }
    std::sort(found, found + n, [](const Found& a, const Found& b) { return a.cost < b.cost; });
    unsigned got{};
    for (unsigned i = 0; i < n && got < 2; ++i)
        if (!got || length(found[i].post.at - out[0].at) > 2.5f)
            out[got++] = found[i].post;
    return got;
}
// From where he can have that one up to him, and what the web hangs from.
struct Haul {
    Post stand;
    Vec3 anchor{}, normal{0, -1, 0};
};
constexpr float overMost = 13, overLeast = 2.6f;
inline std::optional<Haul> fromPerch(const Post& post, Vec3 chest, const WorldQueries& world) {
    const Vec3 eyes = post.at + Vec3{0, 1, 0}, to = chest - eyes;
    const float across = std::hypot(to.x, to.z), far_ = length(to);
    if (post.hangs || post.at.y - chest.y < overLeast || across > overMost || far_ > 28 || !(across > .1f))
        return {};
    const Vec3 way{to.x / across, 0, to.z / across}, lip = eyes + way * 1.1f;
    // Past the edge he is on, and from there straight to him.
    const Vec3 on = chest - lip;
    if (world.cityRaycast(eyes, way, 1.3f) || world.cityRaycast(lip, on / length(on), std::max(.1f, length(on) - .6f)) ||
        world.cityRaycast(lip, {0, -1, 0}, 3.6f))
        return {};
    Haul out{post, lip};
    out.stand.look = way;
    return out;
}
inline std::optional<Haul> haul(Vec3 ally, const Post* post, Vec3 chest, const WorldQueries& world) {
    if (!finite(ally) || !finite(chest))
        return {};
    if (post)
        if (const auto here = fromPerch(*post, chest, world))
            return here;
    // A ceiling, a beam or a crane over him: beside where his web will hang.
    const Vec3 flat{ally.x - chest.x, 0, ally.z - chest.z};
    const Vec3 side = length(flat) > .1f ? normalized(flat) : Vec3{1, 0, 0};
    if (const auto roof = world.cityRaycast(chest + Vec3{0, .9f, 0}, {0, 1, 0}, 26);
        roof && finite(roof->normal) && roof->normal.y < -.4f && roof->point.y - chest.y > 3.8f)
        for (const float turn : {0.f, 1.571f, -1.571f, 3.1416f}) {
            const Vec3 way{side.x * std::cos(turn) + side.z * std::sin(turn), 0, side.z * std::cos(turn) - side.x * std::sin(turn)};
            const auto over = world.cityRaycast(chest + way * 1.3f + Vec3{0, .9f, 0}, {0, 1, 0}, 27);
            if (!over || over->normal.y > -.4f || over->point.y - chest.y < 3.4f)
                continue;
            Haul out;
            out.stand = {over->point - Vec3{0, 2.35f, 0}, way * -1.f, over->point, true, false};
            out.anchor = roof->point;
            out.normal = normalized(roof->normal);
            return out;
        }
    // Else something near by that is high enough to do it from.
    Post near_[2];
    const Vec3 high = chest + Vec3{0, 5, 0};
    const unsigned n = perches(high, chest + Vec3{0, .3f, 0}, chest - ally, chest.y + overLeast, world, near_);
    for (unsigned i = 0; i < n; ++i)
        if (const auto there = fromPerch(near_[i], chest, world))
            return there;
    return {};
}
} // namespace spidy::stealth
