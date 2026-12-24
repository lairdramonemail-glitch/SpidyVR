#pragma once
#include "math.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>

// The symbiote takes over an enemy, and the player is in him (the player,
// December 23; docs/TAKEOVER.md): X and Y with an arm out at him, and again to
// go back. Nothing of Spider-Man's works meanwhile: he stands where he was left.
//
// Engine independent (tests/core_tests.cpp).
namespace spidy::ride {
// What the headset asks, each frame.
struct Wish {
    std::uint32_t finishes{};       // X and A: how many times a finisher was called for
    Vec3 eyes{}, look{};            // and where the player looks then
    std::uint64_t who{};            // the one the player is in; 0 none
    Vec3 aim{}, way{};              // an arm that points, for the next one
    std::uint32_t aims{};
    Vec3 go{}, facing{0, 0, -1};    // how fast he walks, and the way he looks
    Vec3 hand[2]{};                 // the left, the right, where the hands are
    std::uint32_t tracked[2]{};
    // What his hands hold: the way each points, and how far a gun reaches ahead
    // of it (guns.hpp); shots fired so far, and the latest; taps of X to lock.
    Vec3 points[2]{};
    float longs[2]{};
    std::uint32_t shots{}, shotKind{}, locks{};
    // Things that move, pulled to a hand (guns::Pull), Spider-Man's hands or the
    // ones of the body the player is in. reaches: that hand is free for it;
    // pulls: 1 to him, 2 given over to the hand's own grab.
    Vec3 palm[2]{}, reach[2]{};
    std::uint32_t reaches[2]{}, pulls[2]{};
    std::uint64_t wants[2]{}; // that one, as soon as it is a thing of its own (a weapon out of a hand)
    Vec3 shotFrom{}, shotWay{};
};
// What the game's side knows.
struct Seen {
    std::uint64_t target{};         // whom that arm would take
    std::uint64_t who{};            // the one he is in, while that one lives
    Vec3 feet{}, velocity{};
    float health = 1;               // of what he had as he was taken
    std::uint32_t hurt{};           // blows he took since
    std::uint64_t flees{};          // left alive, he runs for it
    std::uint32_t hostile{};        // he struck one of the others: they are on him now
    std::uint32_t struck{};         // his fists' blows that landed
    Vec3 push[2]{};                 // how far each hand has to come back out of what is solid
    std::uint32_t shots{};          // the latest one that was seen to, and where it went
    Vec3 shotTo{};
    std::uint32_t shotHit{};
    Vec3 markAt{};                  // the one he would lunge at; marked 1, locked 2
    std::uint32_t marked{}, lunges{}, landed{};
    std::uint64_t thing[2]{};       // what each hand points at, or has on its way
    Vec3 thingAt[2]{};
    std::uint32_t thingComes[2]{};  // 1: it comes; 2: it is there
    Vec3 dots[12]{};                // the things that move near by
    std::uint32_t dotCount{};
    std::uint64_t around[12]{};     // the others there, for the guns they have or dropped
    std::uint32_t defends{};        // Spider-Man, left alone, was attacked: the symbiote fights (1)
};
constexpr float reach = 30, cone = .955f, armOut = .42f;
// How well one stands in the arm's way: the greater the better, below 0 not at all.
inline float inLine(Vec3 from, Vec3 way, Vec3 chest) {
    const Vec3 to = chest - from;
    const float far_ = length(to), w = length(way);
    if (!finite(to) || !(far_ > .8f) || far_ > reach || !(w > .1f))
        return -1;
    const float in = dot(to, way) / (far_ * w);
    // Near by, a man is wider than the cone.
    const float wide = std::min(cone, std::cos(std::atan2(.55f, far_)));
    return in < wide ? -1.f : in - far_ * .001f;
}
// X and Y held together for a moment, A and B not: once a press.
class Keys {
  public:
    static constexpr float held = .16f;
    bool update(float dt, bool x, bool y, bool others) {
        dt = std::isfinite(dt) ? std::clamp(dt, 0.f, .1f) : 0.f;
        both_ = x && y && !others;
        if (!x && !y)
            done_ = false;
        if (!both_) {
            for_ = 0;
            return false;
        }
        for_ += dt;
        if (done_ || for_ < held)
            return false;
        return done_ = true;
    }
    // Those two are this one's until both are let go of.
    bool taken() const {
        return both_ || done_;
    }

  private:
    float for_{};
    bool both_{}, done_{};
};
// The stick to a walk: slow a little way over, a run at the rim. The way he
// looks, level; metres a second.
constexpr float walk = 1.6f, run = 4.6f;
// Left alive he is scared to death, and runs (the player, December 23): so
// long, so fast, or till he is so far off.
constexpr float fleeSeconds = 9, fleeSpeed = 5.6f, fleeFar = 45;
inline Vec3 stride(Vec3 look, float stickX, float stickY) {
    Vec3 ahead{look.x, 0, look.z};
    const float push = std::min(1.f, std::hypot(stickX, stickY));
    if (!(length(ahead) > .05f) || !(push > .15f))
        return {};
    ahead = normalized(ahead);
    const Vec3 right{-ahead.z, 0, ahead.x};
    const float t = (push - .15f) / .85f, speed = t < .7f ? walk * (t / .7f) : walk + (run - walk) * (t - .7f) / .3f;
    return (ahead * stickY + right * stickX) * (speed / std::hypot(stickX, stickY));
}
// His fists: a hand that comes fast enough strikes, and not again at once. How
// hard, 0 none.
class Fist {
  public:
    static constexpr float speed = 2.1f, most = 6.5f, rest = .38f;
    float update(float dt, Vec3 hand, bool tracked, Vec3 body) {
        dt = std::isfinite(dt) ? std::clamp(dt, 0.f, .1f) : 0.f;
        wait_ = std::max(0.f, wait_ - dt);
        const Vec3 at = hand - body; // his walk is no blow
        if (!tracked || !finite(at) || !(dt > 0)) {
            known_ = false;
            fast_ = 0;
            return 0;
        }
        const float v = known_ ? length(at - was_) / dt : 0.f;
        was_ = at;
        known_ = true;
        // A hand that jumps is a hand found again.
        if (v > 25) {
            fast_ = 0;
            return 0;
        }
        fast_ += (v - fast_) * std::min(1.f, dt * 45);
        return wait_ > 0 || fast_ < speed ? 0.f : std::clamp((fast_ - speed) / (most - speed), .15f, 1.f);
    }
    void landed() {
        wait_ = rest;
    }

  private:
    Vec3 was_{};
    float fast_{}, wait_{};
    bool known_{};
};
// Spider-Man, left standing: he does nothing at all until he is struck (the
// player: "this is only when attacked"). Then the symbiote fights with his body,
// for as long as there is one by him, and a while after the last blow.
class Defence {
  public:
    static constexpr float angry = 8, reach = 10;
    // health: his hit points (below 0: not known); foe: one is within reach;
    // landed: a blow of his own did.
    bool update(float dt, bool alone, float health, bool foe, bool landed) {
        dt = std::isfinite(dt) ? std::clamp(dt, 0.f, .1f) : 0.f;
        if (!alone) {
            *this = {};
            return false;
        }
        anger_ = std::max(0.f, anger_ - dt);
        if (health >= 0) {
            if (last_ >= 0 && health < last_ - .5f)
                anger_ = angry;
            last_ = health;
        }
        if (landed && anger_ > 0)
            anger_ = angry;
        return anger_ > 0 && foe;
    }
    bool on() const {
        return anger_ > 0;
    }

  private:
    float last_ = -1, anger_{};
};
// Whether the player is in somebody, and out again when that one is no more.
// Down and out while the player is in him: no health left, or down so long that
// he will not get up. Then he is done for, though the game keeps him about (the
// player, December 23: "at some point I get stuck and I can't move").
class Down {
  public:
    static constexpr float out = .35f, most = 4.f;
    bool update(float dt, bool up, bool known, float health) {
        dt = std::isfinite(dt) ? std::clamp(dt, 0.f, .1f) : 0.f;
        for_ = up ? 0 : for_ + dt;
        return for_ > (known && health <= 0 ? out : most);
    }
    void reset() {
        for_ = 0;
    }

  private:
    float for_{};
};
// Spider-Man, back from another's body, who does not go where the stick says:
// a dodge gets him out of whatever move he was left in. True: dodge now.
class Freed {
  public:
    static constexpr float lasts = 25.f, stuck = .6f, again = 1.4f;
    void begin() {
        left_ = lasts;
        for_ = 0;
        tries_ = 0;
    }
    bool update(float dt, float stick, Vec3 at) {
        dt = std::isfinite(dt) ? std::clamp(dt, 0.f, .1f) : 0.f;
        if (left_ <= 0 || dt <= 0)
            return false;
        left_ -= dt;
        const Vec3 off = at - from_;
        if (!(stick > .6f) || !finite(at) || std::hypot(off.x, off.z) > .25f || std::abs(off.y) > .5f) {
            from_ = at;
            for_ = 0;
            return false;
        }
        for_ += dt;
        if (tries_ >= 4 || for_ < (tries_ ? again : stuck))
            return false;
        ++tries_;
        for_ = 0;
        return true;
    }

  private:
    float left_{}, for_{};
    unsigned tries_{};
    Vec3 from_{};
};
class Rider {
  public:
    static constexpr float lost = .5f;
    std::uint64_t who() const {
        return who_;
    }
    bool in() const {
        return who_ != 0;
    }
    void take(std::uint64_t who) {
        who_ = who;
        gone_ = 0;
        seen_ = false;
    }
    // may: play goes on. True as he goes back.
    bool update(float dt, const Seen& seen, bool may, bool leave) {
        if (!who_)
            return false;
        const bool there = seen.who == who_;
        seen_ = seen_ || there;
        gone_ = there ? 0 : gone_ + std::clamp(dt, 0.f, .1f);
        if (may && !leave && gone_ < (seen_ ? .12f : lost))
            return false;
        who_ = 0;
        return true;
    }
    // He is known where he is: the eyes may go there.
    bool ready() const {
        return who_ && seen_;
    }

  private:
    std::uint64_t who_{};
    float gone_{};
    bool seen_{};
};
} // namespace spidy::ride
