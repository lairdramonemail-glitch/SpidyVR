#pragma once
#include "math.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>

// HANG: on a web that holds overhead, a tap of B turns the player upside down
// on it, and another turns him back; B held hangs him upright instead, the
// view as it was. Hanging, the left stick up and down takes him up and down
// the web, and the swing dies away. The web holds him by itself,
// his grip open or not, until A, or B again; then it is his grip's once more.
namespace spidy {
struct HangInput {
    float seconds{};
    bool playing{};  // VR play, B is the player's own to give
    bool button{};   // B is down
    bool jump{};     // A is down
    bool web{};      // a web of his holds him in the air
    Vec3 anchor{}, body{}; // where it holds, and the player
    float stickY{};  // the left stick, up is +
};
class Hang {
  public:
    static constexpr float holdSeconds = .35f, graceSeconds = .6f;
    enum class Mode : std::uint8_t { off, upsideDown, upright };
    // Whether a web from there holds from overhead: it hangs him, no more than
    // 40 degrees off the vertical, a metre and a half up at least.
    static bool overhead(Vec3 anchor, Vec3 body) {
        const Vec3 up = anchor - body;
        return finite(up) && up.y > 1.5f && std::hypot(up.x, up.z) < up.y * .84f;
    }
    void update(const HangInput& in) {
        const float dt = std::isfinite(in.seconds) ? std::clamp(in.seconds, 0.f, .1f) : 0.f;
        const bool pressed = in.button && !down_, released = !in.button && down_;
        down_ = in.button;
        climb_ = 0;
        const bool holds = in.playing && in.web;
        lost_ = holds ? 0.f : lost_ + dt;
        if (mode_ != Mode::off && (lost_ > graceSeconds || (in.jump && !jump_))) {
            why_ = in.jump && !jump_ ? "A" : in.playing ? "the web was gone" : "play stopped, or he was on the ground";
            mode_ = Mode::off;
        }
        jump_ = in.jump;
        if (!in.playing || !holds)
            armed_ = false;
        if (pressed && holds) {
            if (mode_ != Mode::off) {
                why_ = "B";
                mode_ = Mode::off;
            } else if (overhead(in.anchor, in.body)) {
                armed_ = true;
                held_ = 0;
            }
        }
        if (armed_) {
            held_ += dt;
            if (in.button && held_ >= holdSeconds) {
                mode_ = Mode::upright;
                armed_ = false;
            } else if (released) {
                mode_ = Mode::upsideDown;
                armed_ = false;
            }
        }
        if (mode_ != Mode::off && std::isfinite(in.stickY))
            climb_ = in.stickY > .4f ? 1 : in.stickY < -.4f ? -1 : 0;
    }
    Mode mode() const {
        return mode_;
    }
    bool on() const {
        return mode_ != Mode::off;
    }
    const char* why() const { // it ended last
        return why_;
    }
    int climb() const { // 1 up the web, -1 down it
        return climb_;
    }

  private:
    Mode mode_ = Mode::off;
    int climb_{};
    float held_{}, lost_{};
    bool down_{}, jump_{}, armed_{};
    const char* why_ = "";
};
} // namespace spidy
