#pragma once
#include "guard_pose.hpp"
#include "tendril_rig.hpp"
#include "vertex.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

// The black suit taking him over (the player, December 23: "Can we add a
// animation for the symbiote suit taking over his body"): black strands climb
// him from the ground, wind down both arms to the fingertips and close at the
// edge of his sight; under them the suit changes, and they sink into it. Off,
// they come out of it once more and run back into his chest. Engine
// independent; world space, metres.
namespace spidy::takeover {
constexpr float creepSeconds = 2.1f, leaveSeconds = .9f, sinkSeconds = 1.1f;
constexpr float changesAt = .88f;     // how far they are when the suit is asked for
constexpr float leastHeld = .35f, mostHeld = 5; // covered, till the suit is on him
struct View {
    bool on{};
    float grown{};   // 0..1: how far they have come
    float sunk{};    // 0..1: gone into the suit, or back
    bool leaving{};  // the suit comes off
    float seconds{};
};
class Takeover {
  public:
    // False while one is under way.
    bool start(bool on) {
        if (view_.on)
            return false;
        view_ = {};
        view_.on = true;
        view_.leaving = !on;
        held_ = 0;
        asked_ = false;
        return true;
    }
    // `ready`: the suit asked for is on him. True once: ask for it now.
    bool update(float dt, bool ready) {
        if (!view_.on)
            return false;
        dt = std::isfinite(dt) ? std::clamp(dt, 0.f, .1f) : 0.f;
        view_.seconds += dt;
        if (view_.grown < 1) {
            view_.grown = std::min(1.f, view_.grown + dt / (view_.leaving ? leaveSeconds : creepSeconds));
        } else if (view_.sunk <= 0 && ((held_ += dt) < leastHeld || (!ready && held_ < mostHeld))) {
            // Covered.
        } else {
            view_.sunk = std::min(1.f, view_.sunk + dt / sinkSeconds);
            if (view_.sunk >= 1)
                view_ = {};
        }
        if (!asked_ && view_.on && view_.grown >= changesAt)
            return asked_ = true;
        return false;
    }
    void stop() {
        view_ = {};
    }
    const View& view() const {
        return view_;
    }

  private:
    View view_;
    float held_{};
    bool asked_{};
};
struct Body {
    Pose head{};                // his eyes
    Vec3 forward{}, right{};    // level
    std::array<Pose, 2> grip{}; // left, right
    std::array<bool, 2> tracked{};
};
namespace detail {
inline float wave(float v) { // 0..1, any number's own
    const float s = std::sin(v * 12.9898f) * 43758.547f;
    return s - std::floor(s);
}
// A strand along points, facing the eye: matte black with a wet line on it.
inline void ribbon(std::vector<Vertex>& out, const Vec3* p, const float* radius, int count, Vec3 eye, float shine) {
    Vertex before[5]{};
    bool have{};
    for (int i = 0; i < count; ++i) {
        const Vec3 along = p[std::min(i + 1, count - 1)] - p[std::max(i - 1, 0)];
        const Vec3 to = eye - p[i];
        Vec3 side = cross(along, to);
        if (length(along) < 1e-5f || length(to) < 1e-3f || length(side) < 1e-7f || !finite(p[i])) {
            have = false;
            continue;
        }
        side = normalized(side);
        Vertex now[5];
        constexpr float columns[] = {-1, -.55f, 0, .55f, 1};
        const float line = .25f + .3f * std::sin(i * .7f + shine);
        for (int c = 0; c < 5; ++c) {
            const float x = columns[c], round = std::sqrt(std::max(0.f, 1 - x * x));
            const float wet = .3f * std::exp(-(x - line) * (x - line) / .02f);
            const float body = .004f + .009f * round;
            now[c] = {p[i] + side * (radius[i] * x) + normalized(to) * (radius[i] * .7f * round),
                      Vec3{body + wet, body + wet, body * 1.3f + wet * 1.1f}, 1};
        }
        if (have)
            for (int c = 0; c < 4; ++c)
                for (const auto& v : {before[c], now[c], now[c + 1], before[c], now[c + 1], before[c + 1]})
                    out.push_back(v);
        std::copy(std::begin(now), std::end(now), std::begin(before));
        have = true;
    }
}
// Down his arm: 0 the shoulder, 1 the fingertips; and the way it goes there.
inline auto armOf(const Body& body, unsigned h) {
    constexpr Vec3 up{0, 1, 0};
    const float hand = h ? 1.f : -1.f;
    const Vec3 neck = body.head.position - up * .2f - body.forward * .06f;
    const Vec3 shoulder = neck + body.right * (hand * .18f) - up * .03f;
    const Vec3 wrist = body.grip[h].position + body.grip[h].orientation.rotate({0, .02f, .09f});
    const Vec3 fingers = body.grip[h].position + body.grip[h].orientation.rotate({0, -.03f, -.1f});
    const Vec3 elbow = guard_pose::elbowFor(shoulder, wrist, .29f, .27f, up * -1.f + body.right * (hand * .35f) - body.forward * .2f);
    return [=](float u, Vec3& way) {
        const Vec3 a = u < .42f ? shoulder : u < .8f ? elbow : wrist, b = u < .42f ? elbow : u < .8f ? wrist : fingers;
        const float w = u < .42f ? u / .42f : u < .8f ? (u - .42f) / .38f : (u - .8f) / .2f;
        way = normalized(b - a);
        return a + (b - a) * w;
    };
}
} // namespace detail
// The strands of this moment, for an eye there.
inline void append(std::vector<Vertex>& out, const View& view, const Body& body, Vec3 eye) {
    if (!view.on || !finite(body.head.position) || !finite(eye) || !finite(body.forward) || !finite(body.right))
        return;
    using detail::wave;
    const float t = view.seconds;
    constexpr Vec3 up{0, 1, 0};
    // Going, they run back the way they came; staying, they thin into the suit.
    const float reach = view.leaving ? view.grown * (1 - view.sunk) : view.grown;
    const float thick = view.leaving ? 1.f : 1 - guard_pose::smooth01(view.sunk);
    if (thick <= .01f || reach <= .001f)
        return;
    constexpr int points = 34;
    std::array<Vec3, points> line;
    std::array<float, points> radius;
    const Vec3 neck = body.head.position - up * .2f - body.forward * .06f;
    // Down each arm, round and round, and along the fingers.
    for (unsigned h = 0; h < 2; ++h) {
        if (!body.tracked[h] || !finite(body.grip[h].position))
            continue;
        const auto on = detail::armOf(body, h);
        constexpr int strands = 13;
        for (int s = 0; s < strands; ++s) {
            const float own = wave(s * 3.1f + h * 17.f);
            const float tip = std::clamp(reach * 1.55f - .3f - .25f * own, 0.f, 1.f);
            if (tip <= .02f)
                continue;
            const float turns = (s % 2 ? 1.f : -1.f) * (1.1f + 1.3f * own);
            for (int i = 0; i < points; ++i) {
                const float u = tip * i / (points - 1);
                Vec3 way;
                const Vec3 centre = on(u, way);
                Vec3 a = cross(way, std::abs(way.y) < .9f ? up : body.right);
                a = normalized(a);
                const Vec3 b = cross(way, a);
                const float angle = 6.2831853f * (static_cast<float>(s) / strands + turns * u) + .25f * std::sin(t * 5 + s + u * 9);
                // The arm's own thickness; the very tip feels its way ahead, off the skin.
                const float arm = .055f - .022f * std::min(u / .8f, 1.f) + (u > .8f ? .006f : 0.f);
                const float free_ = std::clamp((u - tip + .1f) / .1f, 0.f, 1.f) * (tip < 1 ? 1.f : 0.f);
                line[i] = centre + (a * std::cos(angle) + b * std::sin(angle)) * (arm + .03f * free_ * (.6f + .4f * std::sin(t * 13 + s * 2)));
                const float taper = std::min(1.f, (tip - u) / .09f + (tip >= 1 ? 1.f : .06f));
                // All there, they swell shut over the arm.
                radius[i] = (.012f + .008f * own + .007f * guard_pose::smooth01((reach - .8f) * 5) + .0025f * std::sin(t * 7 + i * .8f + s)) * taper * thick;
            }
            detail::ribbon(out, line.data(), radius.data(), points, eye, t * 3 + s);
        }
    }
    // Up his legs and body to the neck, for who looks down.
    constexpr int climbing = 12;
    const Vec3 ground = Vec3{neck.x, body.head.position.y - 1.55f, neck.z} - body.forward * .02f;
    for (int s = 0; s < climbing; ++s) {
        const float own = wave(s * 7.7f + 3);
        const float tip = std::clamp(reach * 1.9f - .35f * own, 0.f, 1.f);
        if (tip <= .02f)
            continue;
        for (int i = 0; i < points; ++i) {
            const float u = tip * i / (points - 1);
            const float angle = 6.2831853f * (s + .5f) / climbing + (own - .5f) * 2.6f * u + .12f * std::sin(t * 4 + s + u * 7);
            // Out at the hips and the chest; two legs below.
            const float wide = u < .5f ? .1f + .06f * u : .13f + .05f * std::sin((u - .5f) * 6.28f);
            const Vec3 leg = body.right * ((std::cos(angle) > 0 ? .1f : -.1f) * std::clamp((.5f - u) * 4, 0.f, 1.f));
            line[i] = ground + (neck - ground) * u + leg + body.right * (std::cos(angle) * wide * 1.15f) + body.forward * (std::sin(angle) * wide * .85f);
            const float taper = std::min(1.f, (tip - u) / .1f + (tip >= 1 ? 1.f : .06f));
            radius[i] = (.017f + .012f * own) * taper * thick;
        }
        detail::ribbon(out, line.data(), radius.data(), points, eye, t * 2 + s);
    }
    // Last, in from the edge of his sight, and away again: never across the
    // middle, so that he keeps seeing where he is.
    const float close = std::clamp((reach - .62f) / .38f, 0.f, 1.f) * (view.leaving ? .4f : 1.f);
    const float shut = guard_pose::smooth01(close) * (view.leaving ? 1.f : 1 - guard_pose::smooth01(std::min(1.f, view.sunk * 1.6f)));
    if (shut > .01f) {
        constexpr int round = 18, steps = 12;
        for (int s = 0; s < round; ++s) {
            const float own = wave(s * 5.3f + 1);
            const float angle = 6.2831853f * (s + .4f * own) / round;
            const float from = .46f, to = from - (.12f + .15f * own) * shut;
            for (int i = 0; i < steps; ++i) {
                const float u = static_cast<float>(i) / (steps - 1);
                const float r = from + (to - from) * u, a = angle + .22f * std::sin(u * 3 + t * 3 + s) * u;
                line[i] = body.head.position + body.head.orientation.rotate({std::cos(a) * r, std::sin(a) * r * .92f, -.3f});
                radius[i] = (.03f + .016f * own) * (1 - .92f * u) * std::min(1.f, shut * 1.5f);
            }
            detail::ribbon(out, line.data(), radius.data(), steps, eye, t * 4 + s);
        }
    }
}
// The same with the player's own mod's tendrils (tendril_rig.hpp; December 23:
// "you're using your assets, I wanted all the assets from the symbiote file"):
// three wind down each arm, six climb his legs and his body. From `anchor`.
inline void lay(tendril_rig::Sets& out, const View& view, const Body& body, Vec3 anchor) {
    const float t = view.seconds;
    constexpr Vec3 up{0, 1, 0};
    const float reach = view.leaving ? view.grown * (1 - view.sunk) : view.grown;
    const float thick = std::max(.001f, view.leaving ? 1.f : 1 - guard_pose::smooth01(view.sunk));
    const Vec3 neck = body.head.position - up * .22f - body.forward * .06f;
    const Vec3 ground = Vec3{neck.x, body.head.position.y - 1.55f, neck.z};
    for (unsigned n = 0; n < tendril_rig::most * tendril_rig::legs; ++n) {
        auto& line = out[n / tendril_rig::legs][n % tendril_rig::legs];
        const float own = detail::wave(n * 3.1f + 2);
        const bool arm = n < 6;
        const unsigned h = n & 1;
        const float tip = std::clamp(arm ? reach * 1.5f - .3f - .2f * own : reach * 1.6f - .3f * own, .02f, 1.f);
        const bool held = arm && body.tracked[h] && finite(body.grip[h].position);
        const auto on = detail::armOf(body, h);
        const float turn = (n / 2 % 2 ? 1.f : -1.f);
        for (unsigned k = 0; k < tendril_rig::points; ++k) {
            const float u = tip * static_cast<float>(k) / (tendril_rig::points - 1);
            if (arm) {
                Vec3 way{0, -1, 0};
                const Vec3 at = held ? on(u, way) : neck;
                const Vec3 a = normalized(cross(way, std::abs(way.y) < .9f ? up : body.right)), b = cross(way, a);
                const float angle = 6.2831853f * (static_cast<float>(n / 2) / 3 + turn * .85f * u) + .2f * std::sin(t * 5 + n);
                const float round = .05f - .02f * std::min(u / .8f, 1.f) + .02f * std::sin(t * 9 + n) * (tip < 1 && k + 1 == tendril_rig::points ? 1.f : 0.f);
                line.at[k] = at + (a * std::cos(angle) + b * std::sin(angle)) * round - anchor;
            } else {
                const float angle = 6.2831853f * ((n - 6 + .5f) / 6 + turn * .35f * u) + .1f * std::sin(t * 4 + n);
                const float wide = u < .5f ? .1f + .06f * u : .13f + .05f * std::sin((u - .5f) * 6.28f);
                const Vec3 leg = body.right * ((std::cos(angle) > 0 ? .1f : -.1f) * std::clamp((.5f - u) * 4, 0.f, 1.f));
                line.at[k] = ground + (neck - ground) * u + leg + body.right * (std::cos(angle) * wide * 1.15f) +
                             body.forward * (std::sin(angle) * wide * .85f) - anchor;
            }
        }
        line.thick = (arm ? .4f : .6f) * thick * std::min(1.f, reach * 6);
    }
}
// Out of the ground all round him and forward from there, and back: the slam.
// `age`: seconds since the fists came down; false once it is over.
constexpr float slamSeconds = .95f;
inline bool slam(tendril_rig::Sets& out, float age, Vec3 feet, Vec3 anchor) {
    if (!(age >= 0) || age > slamSeconds)
        return false;
    const float go = guard_pose::smooth01(age / .14f) * (1 - guard_pose::smooth01((age - .5f) / (slamSeconds - .5f)));
    for (unsigned n = 0; n < tendril_rig::most * tendril_rig::legs; ++n) {
        auto& line = out[n / tendril_rig::legs][n % tendril_rig::legs];
        const float own = detail::wave(n * 5.3f + 1), angle = 6.2831853f * (n + .5f * own) / 12;
        const Vec3 way{std::sin(angle), 0, std::cos(angle)};
        const float span = 3.2f + 1.6f * own;
        for (unsigned k = 0; k < tendril_rig::points; ++k) {
            const float u = static_cast<float>(k) / (tendril_rig::points - 1);
            line.at[k] = feet + way * (.45f + span * u * go) +
                         Vec3{0, -.25f + (.25f + std::sin(3.14159265f * std::min(1.f, u * .9f + .1f)) * (.7f + .7f * own)) * go +
                                     .06f * std::sin(age * 25 + n + u * 5) * go, 0} - anchor;
        }
        line.thick = std::max(.001f, go) * 1.1f;
    }
    return true;
}
// Its sound, 16-bit mono WAV: a low growl that swells, wet clicks thicker and
// thicker, and a last gulp. Made here; nothing is loaded.
inline std::vector<std::uint8_t> wave(bool on, unsigned rate) {
    const float length_ = on ? creepSeconds + 1.f : leaveSeconds + 1.f, peak = on ? creepSeconds : leaveSeconds;
    const auto count = static_cast<std::uint32_t>(length_ * rate);
    std::vector<std::uint8_t> out(44 + count * 2ull);
    const auto put = [&](size_t at, std::uint32_t v, unsigned bytes) {
        for (unsigned b = 0; b < bytes; ++b)
            out[at + b] = static_cast<std::uint8_t>(v >> (8 * b));
    };
    const char riff[] = "RIFF", fmt[] = "WAVEfmt ", data[] = "data";
    std::copy_n(riff, 4, out.begin());
    put(4, 36 + count * 2, 4);
    std::copy_n(fmt, 8, out.begin() + 8);
    put(16, 16, 4);
    put(20, 1, 2);
    put(22, 1, 2);
    put(24, rate, 4);
    put(28, rate * 2, 4);
    put(32, 2, 2);
    put(34, 16, 2);
    std::copy_n(data, 4, out.begin() + 36);
    put(40, count * 2, 4);
    std::uint32_t seed = on ? 9181u : 4177u;
    const auto noise = [&] {
        seed = seed * 1664525u + 1013904223u;
        return static_cast<float>(seed >> 8) / 8388608.f - 1;
    };
    float phase{}, low{}, click{}, clickPhase{}, clickPitch = 300, wet{};
    for (std::uint32_t i = 0; i < count; ++i) {
        const float t = static_cast<float>(i) / rate, dt = 1.f / rate;
        const float rise = std::min(t / peak, 1.f), end = std::clamp((length_ - t) / .7f, 0.f, 1.f);
        const float swell = rise * rise * end;
        phase += (38 + 26 * rise + 5 * std::sin(t * 9)) * dt;
        const float growl = std::tanh(2.6f * std::sin(6.2831853f * phase) + .8f * std::sin(12.566371f * phase + std::sin(t * 31)));
        low += (noise() - low) * .035f;
        // Bubbles: short falling notes, more of them the further it is.
        if (noise() > 1 - 2 * dt * (7 + 40 * rise)) {
            click = .5f + .5f * std::abs(noise());
            clickPitch = 170 + 420 * std::abs(noise());
        }
        click *= std::exp(-dt * 34);
        clickPitch *= std::exp(-dt * 9);
        clickPhase += clickPitch * dt;
        wet += (click * std::sin(6.2831853f * clickPhase) - wet) * .3f;
        const float gulp = std::exp(-std::max(0.f, t - peak) * 9) * (t > peak ? std::sin(6.2831853f * (95 * (t - peak) - 90 * (t - peak) * (t - peak))) : 0.f);
        const float s = std::clamp(.3f * growl * swell + 1.5f * low * swell + .42f * wet * end * (.3f + .7f * rise) + .55f * gulp, -1.f, 1.f) * .8f;
        put(44 + i * 2ull, static_cast<std::uint16_t>(static_cast<std::int16_t>(s * 32000)), 2);
    }
    return out;
}
} // namespace spidy::takeover
