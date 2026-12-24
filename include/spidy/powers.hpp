#pragma once
#include "gadget_wheel.hpp"
#include "math.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

// Miles and the symbiote (the player, December 22: Miles "only has web shooter
// and the lightning"; "give him a gadget wheel to make switch easier"; "a
// symbiote feature for peter pressing all buttons b,x,y,a"). Who he is comes
// from the suit he wears; what the wheel has chosen goes off by the trigger of
// a hand with no web of its own, so that he swings and shoots webs as ever.
//
// Engine independent (tests/core_tests.cpp); game_grab.cpp strikes with them.
namespace spidy::powers {
enum class Form : std::uint32_t { spider, miles, symbiote, cat };
enum class Power : std::uint32_t { webs, fist, blast, chain, cloak, tendrils, slam, count };
// Miles has two and no wheel (the player, December 23: "remove lightning fist
// since he only has 2 abilities no wheel needed just tap x to alternate"); his
// camouflage is the four buttons, as the black suit is Peter's. His plain webs
// come first and between (the player, December 24: "lightning on all the time").
// His wheel (the player, December 24: "give a gear wheel to miles , which consists
// of webs , Spiderman ally that's named Pete ,and electric webs which has a 10
// second cooldown"): by its places, clockwise from the top.
constexpr float chainRest = 10;
constexpr int milesPete = 3, milesChain = 5;
constexpr Gadget milesWheel(int place) {
    return place == 0 ? Gadget::webShooter : place == milesPete ? Gadget::pete : place == milesChain ? Gadget::shockWeb : Gadget::none;
}
constexpr Power other(Power p) {
    return p == Power::webs ? Power::chain : p == Power::chain ? Power::blast : Power::webs;
}
// The black suit has nothing on the wheel: its tendrils and its slam are his own
// limbs' (the player, December 23: "What if we don't make tendril a gadget",
// "So does slam"), and the wheel has Spider-Man's gadgets.
// X with Miles: a tap has the other ability, at once; two quick ones are the
// lock's (the ability is then as it was). Held it is the pull's.
class TapX {
  public:
    static constexpr float held = .25f, twice = .3f;
    struct Does {
        bool other{}, lock{};
    };
    Does update(float dt, bool down, bool may) {
        dt = std::isfinite(dt) ? std::clamp(dt, 0.f, .1f) : 0.f;
        since_ += dt;
        Does out;
        if (!may) {
            spent_ = true;
        } else if (down && !down_) {
            for_ = 0;
        } else if (down) {
            for_ += dt;
        } else if (down_ && !spent_ && for_ < held) {
            out.other = true;
            out.lock = since_ < twice + held;
            since_ = out.lock ? 9.f : 0.f;
        }
        if (!down && may)
            spent_ = false;
        down_ = down;
        return out;
    }

  private:
    bool down_{}, spent_{};
    float for_{}, since_ = 9;
};
constexpr Gadget pictured(Power p) {
    switch (p) {
    case Power::fist:
        return Gadget::shockFist;
    case Power::blast:
        return Gadget::shockBlast;
    case Power::chain:
        return Gadget::shockWeb;
    case Power::cloak:
        return Gadget::camouflage;
    case Power::tendrils:
        return Gadget::tendrils;
    case Power::slam:
        return Gadget::symbioteSlam;
    default:
        return Gadget::webShooter;
    }
}
// Miles by the suit: the Spider-Verse one (which the Leap of Faith mod dresses)
// or one with his name.
inline bool milesSuit(const char* loadout) {
    if (!loadout)
        return false;
    char low[96]{};
    for (unsigned i = 0; loadout[i] && i + 1 < sizeof(low); ++i)
        low[i] = loadout[i] >= 'A' && loadout[i] <= 'Z' ? static_cast<char>(loadout[i] + 32) : loadout[i];
    return std::strstr(low, "spiderverse") || std::strstr(low, "miles");
}

// The four buttons held together. Two thumbs never come down in one frame: from
// the third on, none of them is anything else until all are let go of.
class FourButtons {
  public:
    static constexpr float held = .45f;
    // buttons: how many of the four are down. True: change, once a press.
    bool update(float dt, int buttons) {
        if (buttons == 0)
            taken_ = done_ = false;
        taken_ = taken_ || buttons >= 3;
        for_ = buttons == 4 ? for_ + std::max(dt, 0.f) : 0;
        if (done_ || for_ < held)
            return false;
        return done_ = true;
    }
    bool taken() const {
        return taken_;
    }
    float share() const {
        return done_ ? 0 : std::min(1.f, for_ / held);
    }

  private:
    float for_{};
    bool taken_{}, done_{};
};

// Miles's lightning and the black suit's strength, and what each trigger does.
struct Fire {
    Power power{}; // webs: nothing
    int hand = -1;
};
class Source {
  public:
    static constexpr float back = .16f; // of it a second
    static constexpr float costs(Power p) {
        switch (p) {
        case Power::fist:
            return .16f;
        case Power::blast:
            return .3f;
        case Power::chain:
            return .24f;
        case Power::slam:
            return .12f; // the black suit is there at any time
        default:
            return 0;
        }
    }
    static constexpr float cloakDrain = .055f, charging = .45f;
    float left() const {
        return left_;
    }
    bool cloaked() const {
        return cloaked_;
    }
    // How far each fist is charged, 0..1; at 1 its next blow has the lightning.
    float charge(int hand) const {
        return charge_[hand];
    }
    // The blow a charged fist lands: its lightning is spent.
    bool spend(int hand) {
        if (hand < 0 || hand > 1 || charge_[hand] < 1)
            return false;
        charge_[hand] = 0;
        return true;
    }
    void uncover() {
        cloaked_ = false;
    }
    // The camouflage, on or off.
    void cover() {
        cloaked_ = !cloaked_ && left_ > .15f;
    }
    // What the triggers do: with too little left for that ability, web balls.
    Power ready(Power p) const {
        return (p == Power::blast || p == Power::chain) && left_ < costs(p) ? Power::webs : p;
    }
    void reset() {
        const float left = left_;
        *this = {};
        left_ = left;
    }
    // free: that hand's trigger is not a web's, a grab's or a wall's.
    Fire update(float dt, Power power, const float (&trigger)[2], const bool (&free)[2]) {
        Fire out;
        dt = std::isfinite(dt) ? std::clamp(dt, 0.f, .1f) : 0.f;
        if (power != power_) {
            power_ = power;
            charge_[0] = charge_[1] = 0;
            down_[0] = down_[1] = true; // a trigger held through the change is no press
        }
        left_ = std::clamp(left_ + (cloaked_ ? -cloakDrain : back) * dt, 0.f, 1.f);
        if (left_ <= 0)
            cloaked_ = false;
        for (int i = 0; i < 2; ++i) {
            const bool now = free[i] && std::isfinite(trigger[i]) && trigger[i] > (down_[i] ? .35f : .6f);
            const bool pressed = now && !down_[i];
            down_[i] = now;
            if (power == Power::fist) {
                if (now && charge_[i] < 1) {
                    const float before = charge_[i];
                    if (before > 0 || left_ >= costs(power)) {
                        if (before <= 0)
                            left_ -= costs(power);
                        charge_[i] = std::min(1.f, charge_[i] + dt / charging);
                    }
                } else if (!now && charge_[i] < 1) {
                    charge_[i] = 0;
                }
                continue;
            }
            if (!pressed || out.hand >= 0)
                continue;
            if (power == Power::cloak) {
                if (cloaked_ || left_ > .15f)
                    cloaked_ = !cloaked_;
                out = {power, i};
            } else if (power != Power::webs && left_ >= costs(power)) {
                left_ -= costs(power);
                out = {power, i};
            }
        }
        return out;
    }

  private:
    float left_ = 1, charge_[2]{};
    bool cloaked_{}, down_[2]{true, true};
    Power power_{};
};

// Whom one of them reaches, the nearest first.
struct Mark {
    std::uint64_t id{};
    Vec3 chest{};
};
// Within `reach` and `narrow` (a cosine) of the way it points; for the slam
// (narrow -1) all round. How many, up to `most`.
inline unsigned reached(Vec3 from, Vec3 way, float reach, float narrow, const Mark* marks, unsigned count, unsigned* out,
                        unsigned most) {
    unsigned n{};
    float far[16]{};
    most = std::min(most, 16u);
    if (!finite(from) || !finite(way) || length(way) < .1f)
        return 0;
    way = normalized(way);
    for (unsigned i = 0; i < count; ++i) {
        const Vec3 to = marks[i].chest - from;
        const float d = length(to);
        if (!finite(to) || d > reach)
            continue;
        // Close by, whichever way he is roughly pointed at.
        if (d > .6f && dot(to / d, way) < (d < 2.5f ? std::min(narrow, .5f) : narrow))
            continue;
        unsigned at = n;
        while (at > 0 && far[at - 1] > d)
            --at;
        if (at >= most)
            continue;
        for (unsigned k = std::min(n, most - 1); k > at; --k) {
            far[k] = far[k - 1];
            out[k] = out[k - 1];
        }
        far[at] = d;
        out[at] = i;
        n = std::min(n + 1, most);
    }
    return n;
}
// The black suit's tendrils (the player, December 22: "control the tendrils
// instead of hands ... with a toggle", "act as regular hands but stronger").
// Close to him one is where the hand is; reached out, it goes on far beyond.
// arm: the hand from the head, in the world. How much further than the hand.
constexpr float tendrilFrom = .3f, tendrilTimes = 6, tendrilMost = 3;
constexpr Vec3 tendrilRoot{0, -.3f, 0}; // the chest, from the head
inline Vec3 tendrilBeyond(Vec3 arm, float out) {
    const Vec3 way = arm - tendrilRoot;
    const float d = length(way);
    if (!finite(arm) || !(d > .05f))
        return {};
    return way * (std::clamp((d - tendrilFrom) * tendrilTimes, 0.f, tendrilMost) * std::clamp(out, 0.f, 1.f) / d);
}
// They are out while he stands on something and has no web, and in while he
// swings: neither for one step.
class TendrilsOut {
  public:
    bool update(float dt, bool suit, bool stands, bool webs) {
        dt = std::isfinite(dt) ? std::clamp(dt, 0.f, .1f) : 0.f;
        const bool want = suit && stands && !webs;
        since_ = want == out_ ? 0.f : since_ + dt;
        if (!suit || since_ > (want ? .3f : .15f)) {
            out_ = want;
            since_ = 0;
        }
        return out_;
    }

  private:
    bool out_{};
    float since_{};
};
// His own arms or the tendrils (the player, December 23: "in symbiote mode you
// do a t pose and the tendrils come out, switch controls from hands to
// tendrils", "revert back t pose again or switch back to Spidey"): both arms
// straight out to the sides, open, held a moment. The arms down again before
// the next. Hands from the head and the way he looks, level; metres.
class TPose {
  public:
    static constexpr float out = .5f, held = .45f;
    // The share of the hold that is done.
    float share() const {
        return std::clamp(for_ / held, 0.f, 1.f);
    }
    bool update(float dt, bool may, const Vec3 (&hands)[2], const bool (&tracked)[2], const bool (&squeezed)[2]) {
        dt = std::isfinite(dt) ? std::clamp(dt, 0.f, .1f) : 0.f;
        bool pose = may && tracked[0] && tracked[1] && !squeezed[0] && !squeezed[1] && finite(hands[0]) && finite(hands[1]);
        if (pose) {
            const Vec3 a{hands[0].x, 0, hands[0].z}, b{hands[1].x, 0, hands[1].z};
            const float la = length(a), lb = length(b);
            pose = la > out && lb > out && dot(a, b) < -.88f * la * lb && std::abs(hands[0].y - hands[1].y) < .22f &&
                   hands[0].y > -.45f && hands[0].y < .12f && hands[1].y > -.45f && hands[1].y < .12f;
        }
        if (!pose) {
            for_ = 0;
            done_ = false;
            return false;
        }
        if (done_)
            return false;
        for_ += dt;
        if (for_ < held)
            return false;
        for_ = 0;
        return done_ = true;
    }

  private:
    float for_{};
    bool done_{};
};
// The Iron Spider's arms (the player, December 24: "the arms attack enemies when
// close"): out, they go at whoever fights him within their reach by themselves,
// one of the game's own moves for them after another, the third a heavy one.
class ArmsFight {
  public:
    static constexpr float reach = 2.9f, every = 1.15f, lands = .3f;
    static constexpr std::uint32_t heavy = 2, air = 3; // the moves: two light, the heavy, one off the ground
    struct Does {
        bool swing{}, land{};
        std::uint32_t move{};
    };
    // near_: how many are within reach now.
    Does update(float dt, bool out, unsigned near_, bool grounded) {
        dt = std::isfinite(dt) ? std::clamp(dt, 0.f, .1f) : 0.f;
        Does does;
        rest_ = std::max(0.f, rest_ - dt);
        quiet_ += dt;
        if (!out) {
            due_ = -1;
            rest_ = std::max(rest_, .8f); // they unfold first
            next_ = 0;
            return does;
        }
        if (due_ >= 0 && (due_ -= dt) < 0) {
            does.land = true;
            does.move = move_;
        }
        if (due_ < 0 && rest_ <= 0 && near_) {
            if (quiet_ > 3)
                next_ = 0;
            move_ = grounded ? next_ : air;
            next_ = grounded ? (next_ + 1) % air : next_;
            due_ = lands;
            rest_ = every;
            quiet_ = 0;
            does.swing = true;
            if (!does.land)
                does.move = move_;
        }
        return does;
    }
    std::uint32_t move() const {
        return move_;
    }

  private:
    float rest_{}, due_ = -1, quiet_ = 9;
    std::uint32_t move_{}, next_{};
};
// The slam: both fists up at his head, then both down hard together.
// Hands from the head, metres, in his own space.
class FistSlam {
  public:
    static constexpr float raised = -.12f, drop = .38f, within = .45f, again = .8f;
    bool update(float dt, bool suit, const Vec3 (&hands)[2], const bool (&tracked)[2], const bool (&fists)[2]) {
        dt = std::isfinite(dt) ? std::clamp(dt, 0.f, .1f) : 0.f;
        rest_ = std::max(0.f, rest_ - dt);
        if (!suit || !tracked[0] || !tracked[1] || !fists[0] || !fists[1] || !finite(hands[0]) || !finite(hands[1]) ||
            std::abs(hands[0].y - hands[1].y) > .3f) {
            up_ = 1e3f;
            return false;
        }
        const float y = std::max(hands[0].y, hands[1].y), low = std::min(hands[0].y, hands[1].y);
        if (low > raised) {
            up_ = 0;
            from_ = low;
            return false;
        }
        up_ += dt;
        if (up_ > within || rest_ > 0 || from_ - y < drop)
            return false;
        up_ = 1e3f;
        rest_ = again;
        return true;
    }

  private:
    float up_ = 1e3f, from_{}, rest_{};
};
// A point of one from its root at the back to its tip: out to the side and up
// first, then along the arm, and never quite still.
inline Vec3 tendrilAt(Vec3 root, Vec3 tip, Vec3 side, float u, float seconds, float own) {
    const float far = length(tip - root);
    const Vec3 bend = root + (tip - root) * .35f + side * (.18f + .12f * far) + Vec3{0, .16f + .1f * far, 0};
    const float v = 1 - u, sway = std::sin(3.14159265f * u) * std::min(.05f * far, .09f);
    return root * (v * v) + bend * (2 * u * v) + tip * (u * u) +
           (side * std::sin(seconds * 2.3f + own + u * 7) + Vec3{0, std::cos(seconds * 1.9f + own * 2 + u * 6), 0}) * sway;
}
// What is drawn: a bolt or a tendril from one place to another for a moment.
struct Strand {
    Vec3 from{}, to{};
    std::uint32_t kind{}; // 1 lightning, 2 a tendril
    float left{};         // seconds
};
constexpr unsigned mostStrands = 12;
// Lightning is never the same two moments running: the point `u` (0..1) along
// it, off the straight line by its own dice.
inline Vec3 jagged(Vec3 from, Vec3 to, float u, std::uint32_t seed) {
    const Vec3 line = to - from;
    const float far = length(line);
    if (!(far > .01f))
        return from;
    const Vec3 way = line / far;
    Vec3 side = cross(way, std::abs(way.y) < .9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0});
    side = normalized(side);
    const Vec3 up = cross(side, way);
    const auto dice = [&](std::uint32_t k) {
        std::uint32_t x = seed * 747796405u + k * 2891336453u + static_cast<std::uint32_t>(u * 997) * 277803737u;
        x ^= x >> 15;
        x *= 2246822519u;
        x ^= x >> 13;
        return static_cast<float>(x % 2001) * .001f - 1;
    };
    const float off = std::min(.12f * std::sqrt(far), .45f) * std::sin(3.14159265f * u);
    return from + line * u + (side * dice(1) + up * dice(2)) * off;
}
} // namespace spidy::powers
