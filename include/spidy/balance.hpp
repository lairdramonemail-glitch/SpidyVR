#pragma once
#include "math.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

// An enemy's balance (the player, December 23: "Any thing I interact with
// should be based on physics", "maybe even a brain for the enemies"). The game
// has him animated until he is knocked off his feet; this is what is between.
// He is a weight on two feet: a push moves the weight, his ankles bring it
// back, past what they can he takes a step under it, and past what a step can
// he falls, and the game's own body takes over. Engine independent.
namespace spidy::balance {
constexpr float height = .95f;         // the weight over the ground, m
constexpr float stiffness = 30, damping = 7.5f; // the ankles: per second squared, per second
constexpr float ankles = .13f;         // how far they can hold it, m
constexpr float pendulum = 3.2f;       // sqrt(g / height): where it is going, x + v / this
constexpr float longest = .62f, shortest = .22f; // a step, m
constexpr float stepSeconds = .27f, gatherSeconds = .24f;
constexpr float fallsAt = .85f;        // going further than this he cannot step under
constexpr unsigned mostSteps = 4;      // in a row, within restSeconds of each other
constexpr float restSeconds = .9f;
constexpr float strongest = 9;         // a hand's pull, m/s2
constexpr float shyAfter = 3, shySeconds = 1.1f, shyPace = 1.1f;

struct Input {
    float dt{};
    std::array<Vec3, 2> feet{};  // where the game has his ankles now, world: left, right
    Vec3 at{};                   // his place on the ground, world
    Vec3 from{};                 // the player's
    Vec3 pull{};                 // what the hands do to him all along, m/s2
    float sturdy = 1;            // a brute: more than one
    bool held{};                 // in a hand
};
struct Output {
    bool active{};
    Vec3 lean{};                 // how far his weight is off his feet, m, level
    Vec3 travel{};               // the pace his place goes at, for the step
    std::array<Vec3, 2> foot{};  // where his ankles are, world
    float feet{};                // how much of that, 0..1
    float unsteady{};            // 0..1: arms out, no blow of his own
    bool interrupts{};           // once, as he loses it: what he was doing ends
    bool falls{};                // once: he goes over, at `fall`
    Vec3 fall{};
    bool shy{};                  // he keeps away for a moment
};
class Balance {
  public:
    // A blow or a shove: what it adds to his weight's velocity, m/s.
    void push(Vec3 change) {
        if (!finite(change))
            return;
        change.y = 0;
        kick_ += limited(change, 4);
    }
    Output update(const Input& in) {
        Output out;
        const float dt = std::isfinite(in.dt) ? std::clamp(in.dt, 0.f, .05f) : 0.f;
        if (!(dt > 0) || !finite(in.at) || !finite(in.feet[0]) || !finite(in.feet[1]))
            return out;
        const float sturdy = std::clamp(in.sturdy, .5f, 4.f);
        const Vec3 kick = kick_ * (1 / sturdy);
        kick_ = {};
        Vec3 pull{in.pull.x, 0, in.pull.z};
        pull = finite(pull) ? limited(pull, strongest) * (1 / sturdy) : Vec3{};
        const bool disturbed = length(kick) > .05f || length(pull) > .4f;
        rest_ += dt;
        pushes_ = std::max(0.f, pushes_ - dt * .35f);
        shy_ = std::max(0.f, shy_ - dt);
        if (length(kick) > .5f && (pushes_ += 1) >= shyAfter)
            shy_ = shySeconds;
        if (!on_ && !disturbed && shy_ <= 0)
            return out;
        if (!on_) {
            on_ = true;
            x_ = v_ = {};
            weight_ = 0;
            step_ = {};
            stand_ = in.feet;
            steps_ = 0;
        }
        quiet_ = disturbed || step_.on || length(x_) > .012f || length(v_) > .05f || shy_ > 0 ? 0 : quiet_ + dt;
        v_ += kick;
        // The ankles hold, as far as they reach; past that he topples.
        const float far = length(x_);
        const Vec3 topple = x_ * (pendulum * pendulum * std::clamp((far - ankles) / ankles, 0.f, 1.f));
        // On one foot they hold little.
        const float hold = (1 - .85f * std::clamp((far - ankles) / ankles, 0.f, 1.f)) * (step_.on ? .3f : 1.f);
        v_ += (pull + topple - x_ * (stiffness * hold) - v_ * (damping * hold)) * dt;
        x_ += v_ * dt;
        const Vec3 going = x_ + v_ / pendulum;
        const float reach = length(going);
        const bool wanted = reach > ankles * 1.35f;
        // Shy: he goes back from the player.
        Vec3 back{};
        if (shy_ > 0 && !in.held) {
            back = Vec3{in.at.x - in.from.x, 0, in.at.z - in.from.z};
            back = length(back) > .1f && length(back) < 2.6f ? normalized(back) : Vec3{};
        }
        if (reach > fallsAt * std::sqrt(sturdy) || (wanted && !step_.on && steps_ >= mostSteps && rest_ < restSeconds && reach > .3f)) {
            out.falls = true;
            out.fall = limited(v_ + x_ * pendulum, 5) + Vec3{0, .6f, 0};
            *this = {};
            return out;
        }
        if (!step_.on) {
            if (rest_ > restSeconds)
                steps_ = 0;
            Vec3 way = wanted ? normalized(going) * std::clamp(reach * 1.1f, shortest, longest) : back * .38f;
            if (length(way) > 0) {
                // The foot further back along the way goes; that is the one with
                // room to. It lands where it belongs under him there.
                const unsigned f = dot(stand_[0] - stand_[1], way) < 0 ? 0u : 1u;
                begin(f, stand_[f] + way + (length(way) > 0 ? spread(f, way) : Vec3{}), way, stepSeconds);
                out.interrupts = wanted;
                ++steps_;
                rest_ = 0;
            } else if (length(level(stand_[0] - stand_[1])) > .62f && length(v_) < .5f) {
                // Too wide to stand in: the other one comes after.
                const unsigned f = last_ == 0 ? 1u : 0u;
                const Vec3 mid = level(stand_[1 - f] - stand_[f]);
                begin(f, stand_[f] + mid * (1 - .32f / std::max(length(mid), .4f)), {}, gatherSeconds);
            }
        }
        Vec3 travel{};
        if (step_.on) {
            const float before = step_.t / step_.length;
            step_.t = std::min(step_.t + dt, step_.length);
            const float now = step_.t / step_.length;
            // His place goes with it, and so the weight is over his feet again.
            const Vec3 gone = step_.way * (ease(now) - ease(before));
            travel = gone / dt;
            x_ -= gone;
            stand_[step_.foot] = step_.from + (step_.to - step_.from) * ease(now) +
                                 Vec3{0, .11f * std::sin(3.1415927f * now) * std::min(1.f, length(step_.to - step_.from) / .3f), 0};
            if (now >= 1) {
                stand_[step_.foot] = step_.to;
                last_ = static_cast<int>(step_.foot);
                step_.on = false;
                v_ = v_ * .55f; // the foot that lands takes some of it
                rest_ = 0;
            }
        }
        // The ground may rise or fall under him: his feet go with the game's.
        const float ground = std::min(in.feet[0].y, in.feet[1].y);
        for (unsigned i = 0; i < 2; ++i) {
            const float lift = step_.on && step_.foot == i ? stand_[i].y - std::min(step_.from.y, step_.to.y) : 0.f;
            stand_[i].y += (ground + std::max(lift, 0.f) - stand_[i].y) * std::min(1.f, dt * 12);
            // Moved by something else, further than he could stand: from there.
            if (length(level(stand_[i] - in.at)) > 1.3f) {
                stand_ = in.feet;
                step_.on = false;
            }
        }
        const bool ends = quiet_ > .35f;
        weight_ = std::clamp(weight_ + (ends ? -dt / .3f : dt / .07f), 0.f, 1.f);
        if (ends && weight_ <= 0) {
            const auto shy = shy_, pushes = pushes_;
            *this = {};
            shy_ = shy;
            pushes_ = pushes;
            return out;
        }
        out.active = true;
        out.lean = limited(x_, .5f);
        out.travel = limited(travel, 4);
        out.foot = stand_;
        out.feet = weight_;
        out.unsteady = std::clamp((reach - .06f) / .35f, 0.f, 1.f);
        out.shy = shy_ > 0;
        return out;
    }
    bool on() const {
        return on_;
    }

  private:
    static Vec3 level(Vec3 v) {
        return {v.x, 0, v.z};
    }
    static float ease(float u) {
        return u * u * (3 - 2 * u);
    }
    // Steps to the side do not cross: the foot keeps a hand's width from the other.
    Vec3 spread(unsigned f, Vec3 way) const {
        const Vec3 to = level(stand_[f] + way - stand_[1 - f]);
        if (length(to) > .17f)
            return {};
        const Vec3 own = level(stand_[f] - stand_[1 - f]);
        return length(own) > .02f ? normalized(own) * .17f - to : Vec3{};
    }
    void begin(unsigned f, Vec3 to, Vec3 way, float seconds) {
        step_ = {true, f, stand_[f], to, way, 0, seconds};
    }
    struct Step {
        bool on{};
        unsigned foot{};
        Vec3 from{}, to{}, way{};
        float t{}, length = 1;
    };
    Vec3 kick_{}, x_{}, v_{};
    std::array<Vec3, 2> stand_{};
    Step step_;
    int last_ = 1;
    unsigned steps_{};
    float weight_{}, quiet_{}, rest_ = 10, pushes_{}, shy_{};
    bool on_{};
};
} // namespace spidy::balance
