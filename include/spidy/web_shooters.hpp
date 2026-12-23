#pragma once
#include "phone.hpp"
// Peter's web shooters (the player, December 23): chosen from the suits he has
// bare wrists. A hand closed anywhere at his left side has one of them, at once;
// brought to the other hand's wrist it is on. Either hand can take both: with
// the other wrist done, the next goes on the wrist of the hand that has it.
// ("a little hard to grab": the phone's narrow pocket behind the hip was, and
// drew the phone instead.) Out of the suit by the mask he keeps them on, and
// with a wrist bare the mask does not go on. Nobody but Peter takes any.
namespace spidy::web_shooters {
class Wrists {
  public:
    static constexpr float near_ = .2f; // the hand with it from the other's wrist, m
    static constexpr float back = .08f; // that wrist behind its grip, along the hand
    // His left side, from the neck in the body's level axes: x right, y up, z ahead.
    static constexpr float sideFrom = .02f, sideTo = .65f, low = 1.15f, high = .22f, highSeated = .1f, behind = .5f,
                           ahead = .34f, closed = .5f, open = .25f;
    enum class Event { none, drawn, on, dropped };
    // peter: he is Peter now; chosen: how often he was chosen from the suits.
    void who(bool peter, std::uint32_t chosen) {
        if (!peter) {
            on_ = 3;
            held_ = -1;
        } else if (!peter_ || chosen != chosen_) {
            on_ = chosen != chosen_ ? 0u : 3u;
            held_ = -1;
        }
        // One choice counts once, whenever he is seen in the shirt for it.
        if (peter)
            chosen_ = chosen;
        peter_ = peter;
    }
    // Whether a hand there is at his left side.
    static bool atSide(const Pose& head, float yaw, Vec3 grip, bool seated) {
        const Vec3 forward{-std::sin(yaw), 0, -std::cos(yaw)}, right = cross(forward, {0, 1, 0});
        const Vec3 neck = head.position - head.orientation.rotate({0, PocketDraw::neckUp, -PocketDraw::neckAhead});
        const Vec3 n = grip - neck;
        const float x = dot(n, right), z = dot(n, forward);
        return x < -sideFrom && x > -sideTo && -n.y > (seated ? highSeated : high) && -n.y < low && z > -behind && z < ahead;
    }
    // As PocketDraw::update; squeezes: how far each hand is closed.
    Event update(float seconds, bool play, const Pose& head, const Pose grips[2], const bool tracked[2], const float squeezes[2]) {
        // The way his body faces, as the phone's pocket has it; it draws nothing.
        constexpr float none[2]{};
        body_.update(seconds, false, head, grips, tracked, none);
        Event out = Event::none;
        for (int i = 0; i < 2; ++i) {
            const float s = std::isfinite(squeezes[i]) ? squeezes[i] : 0.f;
            const bool down = s > (down_[i] ? open : closed), press = down && !down_[i];
            down_[i] = down;
            if (!down) {
                hands_ &= ~(1u << i);
                if (held_ == i) {
                    held_ = -1; // let go of: back at his side
                    out = Event::dropped;
                }
            }
            // A hand the headset has lost behind him is where it was seen last.
            if (tracked[i] && finite(grips[i].position))
                seen_[i] = grips[i].position;
            if (press && play && peter_ && on_ != 3 && held_ < 0 && validTrackedPose(head) &&
                atSide(head, body_.yaw(), seen_[i], seated_)) {
                held_ = i;
                apart_ = false;
                hands_ |= 1u << i;
                out = Event::drawn;
            }
        }
        if (!peter_ || on_ == 3) {
            held_ = -1;
            return out == Event::drawn ? Event::none : out;
        }
        if (held_ < 0 || out == Event::drawn || !tracked[held_] || !tracked[1 - held_])
            return out;
        const int other = 1 - held_;
        const Vec3 wrist = grips[other].position + grips[other].orientation.rotate({0, 0, back});
        const float far_ = std::min(length(grips[held_].position - wrist), length(grips[held_].position - grips[other].position));
        // Out of the pocket first, should the other hand be there too.
        apart_ = apart_ || far_ > near_ + .04f;
        if (!apart_ || far_ > near_)
            return out;
        on_ |= on_ & (1u << other) ? 1u << held_ : 1u << other;
        held_ = -1;
        return Event::on;
    }
    // A bit per wrist with its shooter on.
    std::uint32_t on() const {
        return on_;
    }
    bool ready() const {
        return on_ == 3;
    }
    // The hand with one of them in it, -1 none.
    int held() const {
        return held_;
    }
    // The hands whose grips are the draw's.
    unsigned hands() const {
        return hands_;
    }
    void seated(bool on) {
        seated_ = on;
    }

  private:
    PocketDraw body_;
    std::uint32_t on_ = 3, chosen_{};
    unsigned hands_{};
    int held_ = -1;
    bool peter_{}, seated_{}, down_[2]{}, apart_{};
    Vec3 seen_[2]{};
};
} // namespace spidy::web_shooters
