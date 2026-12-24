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
// What a hand touches is felt (the player, December 22: "haptic feedback for
// everything that I can touch"): a tap as hard as it was, and drawn along it a
// fine grain, a tick for each few centimetres.
struct Pulse {
    float strength{}, seconds{};
};
class TouchFeel {
  public:
    static constexpr float grain = .035f, apart = .1f;
    // speed: the hand's against the head, m/s. inReach: within reach of something
    // to take hold of, felt as a light tick once.
    Pulse update(float seconds, bool touching, float speed, bool inReach) {
        const float dt = std::isfinite(seconds) ? std::clamp(seconds, 0.f, .1f) : 0.f;
        speed = std::isfinite(speed) ? std::clamp(speed, 0.f, 6.f) : 0.f;
        fast_ = std::max(speed, fast_ * std::exp(-dt / .06f));
        Pulse out;
        off_ = touching ? 0.f : off_ + dt;
        if (touching && !on_) {
            on_ = true;
            drawn_ = 0;
            out = {std::clamp(.14f + .28f * fast_, 0.f, 1.f), .02f + .008f * fast_};
        } else if (touching) {
            if (speed > .08f && (drawn_ += speed * dt) > grain) {
                drawn_ = 0;
                out = {.05f + .06f * std::min(speed, 2.5f), .01f};
            }
        } else if (off_ > apart)
            on_ = false;
        away_ = inReach ? 0.f : away_ + dt;
        if (inReach && !near_ && !on_)
            out = {.1f, .012f};
        if (inReach)
            near_ = true;
        else if (away_ > .25f)
            near_ = false;
        return out;
    }

  private:
    float fast_{}, off_ = 1, drawn_{}, away_ = 1;
    bool on_{}, near_{};
};
// The player's own hands do not go through each other: how far each is to be
// drawn from where it is, half each.
inline Vec3 handsApart(Vec3 left, Vec3 right, float thick = .085f) {
    const Vec3 d = left - right;
    const float far = length(d);
    if (!finite(d) || far >= thick)
        return {};
    return (far > 1e-3f ? d / far : Vec3{0, 1, 0}) * ((thick - far) * .5f);
}
// The right stick's click: a tap is the lock, held it is the crouch (the player,
// December 24: "x to pull objects keeps conflicting with lock on, make lock right
// stick click"). Spoilt by whatever else has the click meanwhile, the left one's
// with it first (the pause).
class StickTap {
  public:
    static constexpr float held = .4f;
    struct Does {
        bool tap{}, hold{};
    };
    Does update(float seconds, bool down, bool may) {
        const float dt = std::isfinite(seconds) ? std::clamp(seconds, 0.f, .1f) : 0.f;
        Does out;
        if (down) {
            for_ = down_ ? for_ + dt : 0.f;
            spent_ = (down_ && spent_) || !may;
            if (!spent_ && for_ >= held)
                out.hold = spent_ = true;
        } else {
            out.tap = down_ && !spent_ && may;
            spent_ = false;
        }
        down_ = down;
        return out;
    }

  private:
    bool down_{}, spent_{};
    float for_{};
};
// CROUCH: a click of the right stick, held, takes the eyes down to a crouch, another to
// hands and knees, a third back up; a jump, a web or a fall ends it. For who
// plays sitting, or would rather not kneel on the floor.
class Crouch {
  public:
    static constexpr float low = .56f, lowest = .36f;
    // eyes: how high they are; standing: how high they are standing. How far to
    // take them down now, metres.
    float update(float seconds, bool click, bool play, bool ground, float eyes, float standing) {
        const float dt = std::isfinite(seconds) ? std::clamp(seconds, 0.f, .1f) : 0.f;
        air_ = ground ? 0.f : air_ + dt;
        if (!play || air_ > .15f)
            stage_ = 0;
        else if (click && !down_)
            stage_ = (stage_ + 1) % 3;
        down_ = click;
        const float want = !stage_ || !std::isfinite(eyes) || !(standing > .5f)
                               ? 0.f
                               : std::clamp(eyes - standing * (stage_ == 1 ? low : lowest), 0.f, 1.4f);
        now_ += (want - now_) * (1 - std::exp(-dt * 11));
        if (std::abs(now_) < .002f && want == 0)
            now_ = 0;
        return now_;
    }
    int stage() const {
        return stage_;
    }

  private:
    float now_{}, air_{};
    int stage_{};
    bool down_{};
};
} // namespace spidy
