#pragma once
#include "phone.hpp"
#include "swing.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>

// Black Cat, played as herself (the player, December 24: "another suit slot for a
// playable black cat"): no webs, no gadgets and no wheel, but what she has in the
// game: "left pocket like Peter flashbang, her chest smoke". She locks on by
// herself when somebody is close.
//
// Engine independent (tests/core_tests.cpp); game_grab.cpp lets them go off,
// game_allies.cpp has them seen and heard.
namespace spidy::black_cat {
enum class Item : std::uint8_t { none, flash, smoke };
// The one in her hand ("After grabbing it I should be able to let go i might have
// to press grab again so the game knows I grab it"; "the 2nd squeeze is a hold"):
// a hand closed at the pocket or the chest has it, and has it still when it opens;
// closed again it is held, and let go of then it flies.
class Hand {
  public:
    static constexpr float closed = .5f, open = .25f, rest = .8f;
    // The chest, from the neck in the body's level axes: x right, y up, z ahead.
    static constexpr float chestWide = .15f, chestTop = .02f, chestLow = .46f, chestNear = -.06f, chestFar = .36f;
    // Her left side, as Peter's web shooters have it, beyond the chest.
    static constexpr float sideFrom = .02f, sideTo = .65f, low = 1.15f, high = .22f, highSeated = .1f, behind = .5f, ahead = .34f;
    enum class Event { none, grabbed, readied, thrown };
    static Item at(Vec3 n, bool seated) {
        if (!finite(n))
            return Item::none;
        if (std::abs(n.x) <= chestWide && -n.y > chestTop && -n.y < chestLow && n.z > chestNear && n.z < chestFar)
            return Item::smoke;
        if (n.x < -sideFrom && n.x > -sideTo && -n.y > (seated ? highSeated : high) && -n.y < low && n.z > -behind && n.z < ahead)
            return Item::flash;
        return Item::none;
    }
    // play: she is played, and nothing else has the hands. squeezes: how far each
    // hand is closed.
    Event update(float seconds, bool play, const Pose& head, const Pose grips[2], const bool tracked[2], const float squeezes[2], bool seated) {
        constexpr float none[2]{};
        body_.update(seconds, false, head, grips, tracked, none); // the way her body faces
        const float dt = std::isfinite(seconds) ? std::clamp(seconds, 0.f, .1f) : 0.f;
        wait_ = std::max(0.f, wait_ - dt);
        if (!play) {
            hand_ = -1;
            item_ = Item::none;
            held_ = fresh_ = false;
        }
        Event out = Event::none;
        for (int i = 0; i < 2; ++i) {
            const float s = std::isfinite(squeezes[i]) ? squeezes[i] : 0.f;
            const bool down = s > (down_[i] ? open : closed), press = down && !down_[i], let = !down && down_[i];
            down_[i] = down;
            if (!down)
                taken_ &= ~(1u << i);
            if (tracked[i] && finite(grips[i].position))
                seen_[i] = grips[i].position;
            if (!play)
                continue;
            if (hand_ == i) {
                if (press) {
                    held_ = true;
                    taken_ |= 1u << i;
                    out = Event::readied;
                } else if (let && held_) {
                    out = Event::thrown;
                    threw_ = item_;
                    threwWith_ = i;
                    hand_ = -1;
                    item_ = Item::none;
                    held_ = false;
                    wait_ = rest;
                }
                continue;
            }
            if (press && hand_ < 0 && wait_ <= 0 && validTrackedPose(head)) {
                const float yaw = body_.yaw();
                const Vec3 forward{-std::sin(yaw), 0, -std::cos(yaw)}, right = cross(forward, {0, 1, 0});
                const Vec3 neck = head.position - head.orientation.rotate({0, PocketDraw::neckUp, -PocketDraw::neckAhead});
                const Vec3 n = seen_[i] - neck;
                if (const auto found = at({dot(n, right), n.y, dot(n, forward)}, seated); found != Item::none) {
                    hand_ = i;
                    item_ = found;
                    held_ = false;
                    taken_ |= 1u << i;
                    out = Event::grabbed;
                }
            }
        }
        return out;
    }
    int hand() const {
        return hand_;
    }
    Item item() const {
        return item_;
    }
    // The second squeeze is on it.
    bool held() const {
        return held_;
    }
    // What flew off last, and out of which hand.
    Item threw() const {
        return threw_;
    }
    int threwWith() const {
        return threwWith_;
    }
    // A bit per hand whose squeeze is this one's.
    unsigned hands() const {
        return taken_;
    }

  private:
    PocketDraw body_;
    Vec3 seen_[2]{};
    bool down_[2]{}, held_{}, fresh_{};
    int hand_ = -1, threwWith_ = 0;
    Item item_{}, threw_{};
    unsigned taken_{};
    float wait_{};
};
// One in the air ("once the item hits the ground or enemy the timer starts").
struct Foe {
    Vec3 feet{};
    float height = 1.8f, radius = .35f;
};
class Thrown {
  public:
    static constexpr float fuse = 1, heavy = 9.8f, bounce = .32f, most = 12;
    void begin(Item item, Vec3 at, Vec3 velocity) {
        *this = {};
        item_ = item;
        at_ = at;
        velocity_ = limited(finite(velocity) ? velocity : Vec3{}, 26);
    }
    bool on() const {
        return item_ != Item::none;
    }
    Item item() const {
        return item_;
    }
    Vec3 at() const {
        return at_;
    }
    // The timer is on.
    bool ticks() const {
        return touched_;
    }
    unsigned bounces() const {
        return bounces_;
    }
    // True: it goes off now.
    template <class Foes> bool update(float dt, const WorldQueries& world, const Foes& foes) {
        if (!on() || !(dt > 0))
            return false;
        dt = std::min(dt, .05f);
        age_ += dt;
        if (touched_)
            left_ -= dt;
        if (!rests_) {
            velocity_.y -= heavy * dt;
            const Vec3 step = velocity_ * dt;
            const float far_ = length(step);
            if (far_ > 1e-5f) {
                const Vec3 way = step / far_;
                if (const auto hit = world.cityRaycast(at_, way, far_ + .05f); hit && finite(hit->point)) {
                    Vec3 n = finite(hit->normal) && length(hit->normal) > .1f ? normalized(hit->normal) : way * -1.f;
                    if (dot(n, way) > 0)
                        n = n * -1.f;
                    at_ = hit->point + n * .05f;
                    velocity_ = (velocity_ - n * (2 * dot(velocity_, n))) * bounce;
                    touch();
                    if (n.y > .6f && length(velocity_) < 1.1f)
                        rests_ = true;
                } else {
                    at_ += step;
                }
            }
            for (const auto& f : foes) {
                const float up = std::clamp(at_.y - f.feet.y, 0.f, f.height);
                Vec3 off = at_ - (f.feet + Vec3{0, up, 0});
                if (length(off) > f.radius + .1f || struck_)
                    continue;
                struck_ = true; // down along him, no more of his way
                off.y = 0;
                const Vec3 out = length(off) > .02f ? normalized(off) : normalized(Vec3{-velocity_.x, 0, -velocity_.z - .001f});
                velocity_ = out * 1.2f + Vec3{0, -.5f, 0};
                touch();
            }
        }
        if ((touched_ && left_ <= 0) || age_ > most || !finite(at_)) {
            rests_ = true;
            item_ = finite(at_) ? item_ : Item::none;
            return item_ != Item::none;
        }
        return false;
    }
    void end() {
        item_ = Item::none;
    }

  private:
    void touch() {
        ++bounces_;
        if (!touched_) {
            touched_ = true;
            left_ = fuse;
        }
    }
    Item item_{};
    Vec3 at_{}, velocity_{};
    bool touched_{}, rests_{}, struck_{};
    float left_{}, age_{};
    unsigned bounces_{};
};
// How far they go, and for how long.
constexpr float flashReach = 7.5f, flashSeconds = 4, smokeReach = 5.5f, smokeSeconds = 9;
// Locked on by herself ("lock on is on by default if actives at close proximity"),
// but for one the player let go of with the stick's click, until that fight is over.
class AutoLock {
  public:
    static constexpr float near_ = 7, first = .25f, again = .8f;
    // enemy: the one marked, 0 none; far_: how far; locked: he is locked on now;
    // clicked: the player's own click. True: lock on.
    bool update(float dt, bool play, bool enemy, float far_, bool locked, bool clicked) {
        dt = std::isfinite(dt) ? std::clamp(dt, 0.f, .1f) : 0.f;
        wait_ = std::max(0.f, wait_ - dt);
        gone_ = enemy ? 0 : gone_ + dt;
        if (!play || gone_ > 4)
            off_ = false;
        if (clicked)
            off_ = locked;
        for_ = play && enemy && std::isfinite(far_) && far_ < near_ && !locked && !off_ ? for_ + dt : 0;
        if (for_ < first || wait_ > 0)
            return false;
        for_ = 0;
        wait_ = again;
        return true;
    }

  private:
    float wait_{}, for_{}, gone_{};
    bool off_{};
};
// Her own two takedowns (the player, December 24: "let the animation play out"):
// the game's clips for her and their lengths, read from the clips themselves. The
// one she ends falls as its partner clip has him.
struct Takedown {
    const char* her[3];
    const char* his;
    float at[3]; // the second and third clips begin, and all is over
};
constexpr Takedown takedowns[2]{
    {{"Aggro_Kill_Neckslam_Intro", "Aggro_Kill_Neckslam", "Aggro_Kill_Neckslam_Outro"}, "React_Kill_Neckslam", {.4f, .967f, 2.73f}},
    // (The game spells it so.)
    {{"Aggro_SlealthKill_Flip_Intro", "Aggro_StealthKill_Flip_Mid", "Aggro_SlealthKill_Flip_Outro"}, "React_StealthKill_Flip", {.167f, .8f, 2.17f}},
};
} // namespace spidy::black_cat
