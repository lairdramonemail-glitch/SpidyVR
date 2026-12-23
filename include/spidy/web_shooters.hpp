#pragma once
#include "phone.hpp"
// Peter's web shooters (the player, December 23): chosen from the suits he has
// bare wrists. A hand drawn from his left side, as the phone is from a back
// pocket, has one of them; put to the other wrist it is on, and that hand has
// its webs. Out of the suit by the mask he keeps them on, and with a wrist bare
// the mask does not go on. Nobody but Peter draws any.
namespace spidy::web_shooters {
class Wrists {
  public:
    static constexpr float near_ = .13f; // the hand with it from the other's wrist, m
    static constexpr float back = .1f;   // that wrist behind its grip, along the hand
    enum class Event { none, drawn, on, dropped };
    // peter: he is Peter now; bare: his latest shirt was chosen from the suits.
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
    // seconds ... squeezes: PocketDraw::update's.
    Event update(float seconds, bool play, const Pose& head, const Pose grips[2], const bool tracked[2], const float squeezes[2]) {
        const bool wants = play && peter_ && on_ != 3;
        draw_.leftSide(true);
        const bool out = draw_.update(seconds, wants, head, grips, tracked, squeezes);
        if (!peter_ || on_ == 3) {
            held_ = -1;
            return Event::none;
        }
        if (out) {
            // The one for the other wrist, if that is bare.
            const int hand = draw_.drewWith();
            if (!(on_ & (1u << (1 - hand)))) {
                held_ = hand;
                return Event::drawn;
            }
        }
        if (held_ < 0)
            return Event::none;
        if (!(draw_.hands() & (1u << held_))) {
            held_ = -1; // let go of: back at his side
            return Event::dropped;
        }
        const int other = 1 - held_;
        if (!tracked[held_] || !tracked[other])
            return Event::none;
        const Vec3 wrist = grips[other].position + grips[other].orientation.rotate({0, 0, back});
        if (length(grips[held_].position - wrist) > near_ && length(grips[held_].position - grips[other].position) > near_)
            return Event::none;
        on_ |= 1u << other;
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
        return draw_.hands();
    }
    void seated(bool on) {
        draw_.seated(on);
    }

  private:
    PocketDraw draw_;
    std::uint32_t on_ = 3, chosen_{};
    int held_ = -1;
    bool peter_{};
};
} // namespace spidy::web_shooters
