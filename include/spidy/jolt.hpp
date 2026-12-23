#pragma once
#include "math.hpp"
#include <algorithm>
#include <array>
#include <cmath>

// Where a blow lands on somebody, and what that part of him does (the player,
// December 23: "Anything interact with should be based on physics"): his head
// snaps away and he is dazed, his belly folds him, his shoulder is turned, his
// arm is knocked aside, his knee gives. Each is a weight on a spring, struck as
// hard as the fist was fast. Engine independent; world space.
namespace spidy::jolt {
enum Part : unsigned { none, head, chest, gut, leftArm, rightArm, leftLeg, rightLeg };
constexpr const char* names[] = {"nothing", "head", "chest", "gut", "left arm", "right arm", "left leg", "right leg"};
struct Spring {
    Vec3 x{}, v{};
    void step(float dt, float stiffness, float damping, float most) {
        // Small steps: the stiffest is quick.
        for (float left = dt; left > 1e-6f;) {
            const float h = std::min(left, .004f);
            v += (x * -stiffness - v * damping) * h;
            x += v * h;
            left -= h;
        }
        x = limited(x, most);
    }
    bool still() const {
        return length(x) < 1e-3f && length(v) < .02f;
    }
};
// What the pose takes: how far each part is off its place, metres; the knees
// 0..1 of the way down.
struct Pose {
    Vec3 head{}, chest{}, gut{};
    std::array<Vec3, 2> arm{};
    std::array<float, 2> knee{};
    bool any{};
};
// Where he is, for the finding of the part: any of them may be unknown.
struct Body {
    Vec3 head{}, chest{}, pelvis{};
    std::array<Vec3, 2> elbow{}, hand{}, shoulder{}, hip{}, knee{}, foot{};
};
inline float toLine(Vec3 p, Vec3 a, Vec3 b) {
    const Vec3 way = b - a;
    const float n = dot(way, way);
    return length(p - a - way * (n > 1e-8f ? std::clamp(dot(p - a, way) / n, 0.f, 1.f) : 0.f));
}
// The part nearest the blow, each by its own thickness.
inline Part partAt(const Body& b, Vec3 p) {
    if (!finite(p))
        return none;
    Part best = none;
    float least = .5f; // further off than this it says nothing
    const auto take = [&](Part part, float d) {
        if (std::isfinite(d) && d < least) {
            least = d;
            best = part;
        }
    };
    const Vec3 middle = (b.chest + b.pelvis) * .5f;
    take(head, length(p - b.head) - .11f);
    take(chest, toLine(p, b.chest + (b.head - b.chest) * .35f, middle) - .15f);
    take(gut, toLine(p, middle, b.pelvis) - .15f);
    for (unsigned i = 0; i < 2; ++i) {
        // The upper arm lies along the chest: there it is his shoulder.
        take(i ? rightArm : leftArm, std::min(toLine(p, b.shoulder[i] + (b.elbow[i] - b.shoulder[i]) * .5f, b.elbow[i]),
                                              toLine(p, b.elbow[i], b.hand[i])) - .045f);
        take(i ? rightLeg : leftLeg, std::min(toLine(p, b.hip[i] + (b.knee[i] - b.hip[i]) * .35f, b.knee[i]),
                                              toLine(p, b.knee[i], b.foot[i])) - .07f);
    }
    return best;
}
struct Struck {
    Vec3 push{};       // for his balance, m/s
    bool interrupts{}; // what he was doing ends
    bool drops{};      // his leg does not hold him any more
};
class Jolts {
  public:
    // `way`: the blow's, one long; `hard`: 1 for a good punch.
    Struck strike(Part part, Vec3 way, float hard, float sturdy = 1) {
        Struck out;
        if (part == none || !finite(way) || length(way) < .1f || !std::isfinite(hard))
            return out;
        way = normalized(way);
        hard = std::clamp(hard, .2f, 2.2f) / std::sqrt(std::clamp(sturdy, .5f, 4.f));
        const Vec3 level{way.x, 0, way.z};
        switch (part) {
        case head:
            head_.v += way * (3.4f * hard);
            chest_.v += level * (.5f * hard);
            out.push = level * (.65f * hard);
            if (hard > .8f)
                daze_ = std::max(daze_, .9f * hard);
            out.interrupts = hard > .7f;
            break;
        case chest:
            chest_.v += level * (1.7f * hard);
            head_.v -= level * (.9f * hard); // it stays behind
            out.push = level * (1.05f * hard);
            out.interrupts = hard > .9f;
            break;
        case gut:
            gut_.v += level * (2.1f * hard);
            head_.v -= level * (.6f * hard);
            wind_ = std::max(wind_, .7f * hard);
            out.push = level * (.8f * hard);
            out.interrupts = hard > .6f;
            break;
        case leftArm:
        case rightArm:
            arm_[part - leftArm].v += way * (4.2f * hard);
            chest_.v += level * (.4f * hard);
            out.push = level * (.35f * hard);
            out.interrupts = hard > 1.1f;
            break;
        case leftLeg:
        case rightLeg: {
            const unsigned i = part - leftLeg;
            knee_[i] = std::min(1.f, knee_[i] + .55f * hard);
            hurt_[i] = 2.5f;
            // The same leg again before it is steady: he goes down.
            out.drops = (legs_[i] += hard) > 1.9f;
            out.push = level * (.45f * hard);
            out.interrupts = hard > .8f;
            break;
        }
        default:
            break;
        }
        return out;
    }
    Pose update(float dt) {
        dt = std::isfinite(dt) ? std::clamp(dt, 0.f, .05f) : 0.f;
        head_.step(dt, 170, 15, .2f);
        chest_.step(dt, 130, 15, .16f);
        gut_.step(dt, 95, 13, .2f);
        Pose p;
        for (unsigned i = 0; i < 2; ++i) {
            arm_[i].step(dt, 90, 13, .45f);
            hurt_[i] = std::max(0.f, hurt_[i] - dt);
            // Down at once and up again slowly.
            sink_[i] += (knee_[i] - sink_[i]) * (1 - std::exp(-22 * dt));
            knee_[i] = std::max(0.f, knee_[i] - dt * 1.1f);
            if (hurt_[i] <= 0)
                legs_[i] = 0;
            p.arm[i] = arm_[i].x;
            p.knee[i] = sink_[i];
            p.any |= !arm_[i].still() || sink_[i] > .01f;
        }
        daze_ = std::max(0.f, daze_ - dt);
        wind_ = std::max(0.f, wind_ - dt);
        p.head = head_.x;
        p.chest = chest_.x;
        p.gut = gut_.x;
        p.any |= !head_.still() || !chest_.still() || !gut_.still();
        return p;
    }
    // Dazed, or out of breath: he starts nothing. How easily he is moved.
    bool dazed() const {
        return daze_ > 0 || wind_ > 0;
    }
    float steadiness() const {
        return (daze_ > 0 ? .75f : 1.f) * (hurt_[0] > 0 || hurt_[1] > 0 ? .7f : 1.f);
    }

  private:
    Spring head_, chest_, gut_;
    std::array<Spring, 2> arm_;
    std::array<float, 2> knee_{}, sink_{}, hurt_{}, legs_{};
    float daze_{}, wind_{};
};
} // namespace spidy::jolt
