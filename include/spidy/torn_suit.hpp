#pragma once
// The classic suit tears (the player, December 23: "SpiderMan is hard to hit so
// damage over time or huge damage does this"): what he takes adds up while he
// wears it whole, and one huge hit is enough. Health he gets back mends nothing.
#include <algorithm>
#include <cmath>
namespace spidy::torn_suit {
constexpr float inAll = 1.f; // all he took, as a share of his full health
constexpr float huge = .25f; // and what at one go is a rocket's
constexpr float oneGo = .4f; // s: what comes this close together is one hit
class Wear {
  public:
    // whole: he wears the suit untorn; share: what he has left of his full
    // health (below 0: not known). True once, as it tears.
    bool update(float dt, bool whole, float share) {
        if (!whole) {
            *this = {};
            return false;
        }
        dt = std::isfinite(dt) ? std::clamp(dt, 0.f, .1f) : 0.f;
        if (torn_ || !std::isfinite(share) || share < 0)
            return false;
        const float lost = left_ >= 0 ? std::max(0.f, left_ - share) : 0.f;
        left_ = share;
        since_ += dt;
        if (lost > .002f) {
            hit_ = since_ < oneGo ? hit_ + lost : lost;
            since_ = 0;
            all_ += lost;
        }
        return torn_ = hit_ >= huge || all_ >= inAll;
    }

  private:
    float left_ = -1, all_{}, hit_{}, since_ = 1;
    bool torn_{};
};
// Torn, it is whole again only as he puts it on at home (the player, December
// 23: "the suit recovers once he's home and he selects it from the closet or in
// the gear menu"); put on elsewhere it is still the torn one.
class Mend {
  public:
    enum class Now { nothing, mended, stillTorn };
    bool torn() const {
        return torn_;
    }
    void tear() {
        torn_ = true;
        tries_ = 0;
    }
    Now puts(bool home) {
        if (!torn_)
            return Now::nothing;
        if (home) {
            torn_ = false;
            return Now::mended;
        }
        // The game will not give the torn one: then not without end.
        return tries_++ < 5 ? Now::stillTorn : Now::nothing;
    }

  private:
    bool torn_{};
    unsigned tries_{};
};
} // namespace spidy::torn_suit
