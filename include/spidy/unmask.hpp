#pragma once
#include "math.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>

// UNMASK: both hands at the face with both grips squeezed take hold of the
// mask; pulled up together it comes off, pulled down it goes on. The grips
// shoot no web from the moment they take hold until they are let go.
namespace spidy {
class Unmask {
  public:
    static constexpr float reach = .21f, squeezed = .65f, released = .35f, pullUp = .15f, pullDown = .13f,
                           together = .35f;
    enum class Event : std::uint8_t { none, taken, off, on };
    // head and grips: the headset's and each hand's grip pose, in one space.
    Event update(bool play, const Pose& head, const Pose grips[2], const bool tracked[2], const float squeezes[2]) {
        bool all = play && finite(head.position), any{};
        Vec3 middle{};
        for (unsigned i = 0; i < 2; ++i) {
            const float s = std::isfinite(squeezes[i]) ? squeezes[i] : 0.f;
            const bool down = tracked[i] && s > (down_[i] ? released : squeezed);
            const bool press = down && !down_[i];
            down_[i] = down;
            any = any || down;
            if (!down || !finite(grips[i].position)) {
                at_[i] = false;
                all = false;
                continue;
            }
            // In front of the face and to its sides, never behind the ears.
            const Vec3 local = head.orientation.conjugate().rotate(grips[i].position - head.position);
            if (press)
                at_[i] = play && length(local - Vec3{i ? .07f : -.07f, -.07f, -.06f}) <= reach && local.z < .06f;
            all = all && at_[i];
            middle += grips[i].position * .5f;
        }
        // A hand squeezed at the face alone is not kept from its web for long:
        // only both together have the mask.
        if (!any)
            held_ = false;
        if (!all) {
            holding_ = false;
            return Event::none;
        }
        if (!holding_) {
            if (held_ || length(grips[0].position - grips[1].position) > together)
                return Event::none; // one pull a hold
            holding_ = held_ = true;
            from_ = middle.y - head.position.y;
            return Event::taken;
        }
        const float moved = middle.y - head.position.y - from_;
        if (moved > pullUp || moved < -pullDown) {
            holding_ = false;
            at_[0] = at_[1] = false;
            return moved > 0 ? Event::off : Event::on;
        }
        return Event::none;
    }
    // The hands whose grips are the mask's: no web from them.
    std::uint32_t hands() const {
        return held_ ? 3u : (at_[0] ? 1u : 0u) | (at_[1] ? 2u : 0u);
    }
    bool holding() const {
        return holding_;
    }

  private:
    bool down_[2]{}, at_[2]{}, holding_{}, held_{};
    float from_{};
};
} // namespace spidy
