#pragma once
#include "swing.hpp"
#include <algorithm>
#include <cmath>
#include <optional>

// Hands go through nothing (the player, December 23: "I want everything in the
// world solid and grabbable hands pass through nothing"). The hand to be seen
// follows the real one through the world as a ball on a string would: from
// where it was, not from his eyes, so that it neither enters a thing from the
// side nor jumps to the span side of one; along a surface it slides. Engine
// independent; world space, metres.
namespace spidy {
class SolidHand {
  public:
    static constexpr float round = .032f, farthest = .8f, stuckFrom = .3f, stuckFor = .35f;
    // palm: the real one; reach: from it to the fingertips; root: his shoulder,
    // which is in nothing; travel: the player's own way since the last time;
    // ray(from, way, distance): what a hand stops at. Where the palm is to be,
    // from where it is.
    template <class Ray>
    Vec3 update(float dt, bool active, Vec3 palm, Vec3 reach, Vec3 root, Vec3 travel, Ray&& ray) {
        if (!active || !finite(palm) || !finite(reach) || !finite(root) || !finite(travel)) {
            known_ = false;
            return {};
        }
        const auto meets = [&](Vec3 from, Vec3 way, float span) -> std::optional<RayHit> {
            if (!(span > .011f))
                return {};
            const auto hit = ray(from, way, span);
            if (!hit || !finite(hit->point) || !finite(hit->normal) || dot(hit->normal, way) > -.02f)
                return {};
            return hit;
        };
        const Vec3 out = palm - root;
        const float arm = length(out);
        if (!known_ || length(palm - at_ - travel) > farthest) {
            at_ = palm;
            if (arm > .05f)
                if (const auto hit = meets(root, out / arm, arm + round))
                    at_ = hit->point + hit->normal * round;
            known_ = true;
            stuck_ = 0;
        } else
            at_ += go(travel, reach, meets);
        for (int pass = 0; pass < 3; ++pass) {
            const Vec3 left = palm - at_;
            if (length(left) < .002f)
                break;
            const Vec3 went = go(left, reach, meets);
            at_ += went;
            if (!blocked_)
                break;
            // Along the surface, what is left of the way.
            Vec3 along = palm - at_;
            along -= normal_ * std::min(0.f, dot(along, normal_));
            if (length(along) < .003f)
                break;
            at_ += go(along, reach, meets);
            if (!blocked_)
                break;
        }
        // The fingers, where the palm has room and they have not.
        if (const float l = length(reach); l > .02f)
            if (const auto hit = meets(at_, reach / l, l)) {
                const float in = l - length(hit->point - at_);
                at_ += hit->normal * std::clamp(in * -dot(hit->normal, reach / l), 0.f, .12f);
            }
        // Behind something his arm is not behind: it comes free.
        const bool clear = length(palm - at_) > stuckFrom && arm > .05f && !meets(root, out / arm, arm);
        stuck_ = clear ? stuck_ + std::clamp(dt, 0.f, .1f) : 0.f;
        if (stuck_ > stuckFor) {
            at_ = palm;
            stuck_ = 0;
        }
        return at_ - palm;
    }

  private:
    // As span that way as it goes. Three feelers: the palm, the fingertips, and
    // half way to them.
    template <class Meets> Vec3 go(Vec3 by, Vec3 reach, Meets&& meets) {
        blocked_ = false;
        const float span = length(by);
        if (span < 1e-4f)
            return {};
        const Vec3 way = by / span;
        float best = span;
        for (const float along : {0.f, .5f, 1.f})
            if (const auto hit = meets(at_ + reach * along, way, span + round)) {
                const float room = std::max(0.f, length(hit->point - at_ - reach * along) - round / std::max(.35f, -dot(hit->normal, way)));
                if (room < best) {
                    best = room;
                    normal_ = hit->normal;
                    blocked_ = true;
                }
            }
        return way * best;
    }
    Vec3 at_{}, normal_{};
    float stuck_{};
    bool known_{}, blocked_{};
};
} // namespace spidy
