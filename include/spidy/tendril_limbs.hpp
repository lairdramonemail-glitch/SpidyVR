#pragma once
#include "tendril_rig.hpp"
#include <algorithm>
#include <array>
#include <cmath>

// The black suit's four tendrils as his limbs (the player, December 23: "full
// control of the top arms, the bottom act as legs", "disable the regular arms,
// make them tendril arms", "with motion controls", "kinda like doc oc"): the
// upper two end in his hands and turn with them, the lower two walk. Engine
// independent; world space, metres.
namespace spidy::tendril_limbs {
using Points = std::array<Vec3, tendril_rig::points>;
// Nothing of them this near his eyes: his own head is not to be seen in VR, and
// what starts at his shoulders would cross them.
constexpr float eyeRoom = .23f;
inline Vec3 clear(Vec3 p, Vec3 eyes) {
    const Vec3 off = p - eyes;
    const float d = length(off);
    if (d >= eyeRoom)
        return p;
    return d > .01f ? eyes + off * (eyeRoom / d) : eyes - Vec3{0, eyeRoom, 0};
}
// From his shoulder to the hand and into it the way the hand points.
inline Points arm(Vec3 root, Vec3 side, Vec3 tip, Vec3 points_, Vec3 eyes, float seconds, float own) {
    const float reach = length(tip - root);
    const Vec3 a = root + side * (.1f + .1f * reach) + Vec3{0, .02f + .05f * reach, 0} + (tip - root) * .22f;
    const Vec3 b = tip - points_ * std::min(.1f + .22f * reach, .8f);
    Points out;
    for (unsigned k = 0; k < tendril_rig::points; ++k) {
        const float u = static_cast<float>(k) / (tendril_rig::points - 1), v = 1 - u;
        // Alive between its ends, still at them: the hand has it.
        const float sway = std::sin(3.14159265f * u) * std::min(.012f + .02f * reach, .07f);
        const Vec3 at = root * (v * v * v) + a * (3 * u * v * v) + b * (3 * u * u * v) + tip * (u * u * u) +
                        side * (std::sin(seconds * 2.1f + own + u * 6) * sway) + Vec3{0, std::cos(seconds * 1.7f + own * 2 + u * 5) * sway, 0};
        out[k] = k && k + 1 < tendril_rig::points ? clear(at, eyes) : at;
    }
    return out;
}
// The lower two. Each foot stays where it stands until he has gone too far from
// it, then steps, one at a time; off the ground they trail after him.
class Legs {
  public:
    static constexpr float wide = .62f, behind = .18f, tooFar = .5f, stepSeconds = .24f, lift = .3f;
    struct Body {
        Vec3 back{};            // where they grow from, the small of his back
        Vec3 ahead{}, right{};  // level, unit
        Vec3 velocity{};
        float floor{};          // the ground's height
        bool stands{};
    };
    std::array<Vec3, 2> update(float dt, const Body& b) {
        dt = std::isfinite(dt) ? std::clamp(dt, 0.f, .1f) : 0.f;
        const Vec3 level{b.velocity.x, 0, b.velocity.z};
        for (unsigned i = 0; i < 2; ++i) {
            auto& f = foot_[i];
            const float side = i ? 1.f : -1.f;
            Vec3 rest = b.back + b.right * (side * wide) - b.ahead * behind + limited(level * .16f, .7f);
            rest.y = b.floor;
            if (!known_ || !finite(f.at) || length(f.at - b.back) > 6) {
                f = {};
                f.at = f.from = f.to = rest;
            }
            if (!b.stands) {
                // In the air: down and out, dragged behind by the way he goes.
                const Vec3 want = b.back + b.right * (side * .45f) - Vec3{0, 1.05f, 0} - limited(b.velocity * .05f, .8f);
                f.at += (want - f.at) * (1 - std::exp(-dt * 14)) + b.velocity * (dt * .8f);
                if (length(f.at - want) > 1.2f)
                    f.at = want + limited(f.at - want, 1.2f);
                f.step = -1;
                f.landed = false;
                continue;
            }
            if (f.step < 0 && !f.landed) { // down from the air
                f.from = f.at;
                f.to = rest;
                f.step = 0;
                f.landed = true;
            }
            if (f.step >= 0) {
                f.step += dt / (stepSeconds / std::clamp(length(level) / 3, 1.f, 2.2f));
                f.to += (rest - f.to) * std::min(1.f, dt * 12);
                const float u = std::min(f.step, 1.f), s = u * u * (3 - 2 * u);
                f.at = f.from + (f.to - f.from) * s + Vec3{0, std::sin(3.14159265f * u) * lift, 0};
                if (f.step >= 1) {
                    f.at = f.to;
                    f.step = -1;
                }
            } else if (length(Vec3{f.at.x - rest.x, 0, f.at.z - rest.z}) > tooFar || std::abs(f.at.y - rest.y) > .25f) {
                // One at a time, unless this one is left far behind.
                if (foot_[1 - i].step < 0 || foot_[1 - i].step > .6f || length(f.at - rest) > 2 * tooFar) {
                    f.from = f.at;
                    f.to = rest;
                    f.step = 0;
                }
            }
        }
        known_ = true;
        return {foot_[0].at, foot_[1].at};
    }
    void reset() {
        *this = {};
    }

  private:
    struct Foot {
        Vec3 at{}, from{}, to{};
        float step = -1; // 0..1 of a step; -1: it stands
        bool landed = true;
    };
    std::array<Foot, 2> foot_{};
    bool known_{};
};
// Out of his back, up over a knee higher than the back, and down on the foot.
inline Points leg(Vec3 root, Vec3 side, Vec3 foot, Vec3 eyes, bool stands) {
    const Vec3 a = root + side * .4f + Vec3{0, stands ? .3f : -.05f, 0};
    const Vec3 b = foot + side * .22f + Vec3{0, stands ? .75f : .4f, 0};
    Points out;
    for (unsigned k = 0; k < tendril_rig::points; ++k) {
        const float u = static_cast<float>(k) / (tendril_rig::points - 1), v = 1 - u;
        const Vec3 at = root * (v * v * v) + a * (3 * u * v * v) + b * (3 * u * u * v) + foot * (u * u * u);
        out[k] = clear(at, eyes);
    }
    return out;
}
} // namespace spidy::tendril_limbs
