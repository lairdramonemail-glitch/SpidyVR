#pragma once
#include "spider_sense.hpp"
#include <algorithm>
#include <cmath>
#include <span>

// AUTO DODGE (the player, December 22: "when Spidey's weak an auto dodge
// mechanic kicks in", "weak as in almost dead, flashing red"): below a
// quarter of his health the game's own dodge goes out by itself at a blow
// the game has warned of, just before it lands, across the attacker's line.
//
// In the black suit it is on whatever his health (the player, December 24:
// "symbiote has a auto dodge gun shot and rockets", "when about to get punched he
// auto dodge even when I'm not looking at them"): every attack the game warns of,
// from any side.
//
// Engine independent (tests/core_tests.cpp).
namespace spidy {
struct NearBlow {
    Vec3 at{};     // the attacker's head
    float left{};  // 1..0 of the warning's time
    float age{};   // seconds since it showed
    bool timed{};
};
class AutoDodge {
  public:
    // It comes on below `weak` of his health and goes off above `well`.
    static constexpr float weak = .27f, well = .36f, press = .12f, rest = .75f, suitRest = .4f;
    // One headset frame. allowed: the game's B may go out. True while it is
    // to be held.
    bool update(float seconds, bool allowed, float health, Vec3 head, std::span<const NearBlow> blows,
                bool suit = false) {
        const float dt = std::isfinite(seconds) ? std::clamp(seconds, 0.f, .1f) : 0.f;
        weak_ = std::isfinite(health) && health > 0 && health < (weak_ ? well : weak);
        on_ = weak_ || suit;
        press_ = std::max(0.f, press_ - dt);
        rest_ = std::max(0.f, rest_ - dt);
        if (!on_ || !allowed)
            press_ = 0;
        else if (press_ <= 0 && rest_ <= 0)
            for (const auto& b : blows) {
                if (b.timed ? !(b.left < .5f) : b.age < .18f)
                    continue;
                Vec3 to = b.at - head;
                to.y = 0;
                if (!finite(to))
                    continue;
                to = length(to) > .1f ? normalized(to) : Vec3{0, 0, -1};
                side_ = -side_;
                way_ = normalized(Vec3{to.z, 0, -to.x} * side_ - to * .35f);
                press_ = press;
                rest_ = suit ? suitRest : rest;
                ++dodges_;
                break;
            }
        return press_ > 0;
    }
    bool on() const {
        return on_;
    }
    Vec3 way() const {
        return way_;
    }
    unsigned dodges() const {
        return dodges_;
    }

  private:
    bool on_{}, weak_{};
    float press_{}, rest_{}, side_ = 1;
    Vec3 way_{};
    unsigned dodges_{};
};
} // namespace spidy
