#pragma once
#include "math.hpp"
#include <algorithm>
#include <cmath>

// How the player's hands feel, on the controllers' own poses before anything
// reads them, so that what is seen and what takes hold are one hand:
//
// AIM HELP. A hand that points holds still: the small shake of a slow hand is
// taken out of its turn, and none of a fast one's (a filter whose cutoff rises
// with how fast the hand turns), so a flick is as quick as before.
//
// Weight. A hand that has somebody hangs back a little from the controller, and
// less with both hands on him (the player, December 22: like Blade and Sorcery).
namespace spidy {
class HandFeel {
  public:
    static constexpr float hangs = .09f, mostBehind = .15f;
    // `head`: in the space of `grip`, so that walking and turning lag nothing.
    // `help`: 0 to 3. `weight`: 0 an empty hand, 1 a grown man in one hand.
    Pose update(float seconds, Pose grip, Vec3 head, int help, float weight) {
        const float dt = std::isfinite(seconds) ? std::clamp(seconds, 0.f, .1f) : 0.f;
        const Vec3 from = grip.position - head;
        if (!primed_ || !(dt > 0) || !finite(from)) {
            primed_ = dt > 0 && finite(from);
            raw_ = turn_ = grip.orientation;
            at_ = from;
            weight_ = 0;
            return grip;
        }
        const float speed = angle(raw_, grip.orientation) / dt;
        raw_ = grip.orientation;
        if (help > 0) {
            constexpr float still[]{9.f, 4.5f, 2.2f};
            const float cutoff = still[std::clamp(help, 1, 3) - 1] + 7 * speed;
            turn_ = toward(turn_, grip.orientation, 1 - std::exp(-6.2831853f * cutoff * dt));
            grip.orientation = turn_;
        } else
            turn_ = grip.orientation;
        weight_ += (std::clamp(std::isfinite(weight) ? weight : 0.f, 0.f, 1.f) - weight_) * (1 - std::exp(-10 * dt));
        if (weight_ > .02f) {
            at_ += (from - at_) * (1 - std::exp(-dt / (hangs * weight_)));
            at_ = from + limited(at_ - from, mostBehind);
            grip.position = head + at_;
        } else
            at_ = from;
        return grip;
    }
    void reset() {
        primed_ = false;
    }

  private:
    static Quat toward(Quat a, Quat b, float t) {
        const float side = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0 ? -1.f : 1.f;
        Quat q{a.x + (b.x * side - a.x) * t, a.y + (b.y * side - a.y) * t, a.z + (b.z * side - a.z) * t,
               a.w + (b.w * side - a.w) * t};
        const float n = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
        return n > 1e-4f ? Quat{q.x / n, q.y / n, q.z / n, q.w / n} : b;
    }
    static float angle(Quat a, Quat b) {
        const float d = std::abs(a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w);
        return 2 * std::acos(std::min(1.f, d));
    }
    Quat raw_{}, turn_{};
    Vec3 at_{};
    float weight_{};
    bool primed_{};
};
} // namespace spidy
