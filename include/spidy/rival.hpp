#pragma once
#include "swing.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

// Combat training (the player, December 22: "Spiderman combat practice spawn a
// hostile Tobey or Andrew"; "grabbable"; "immune to getting stuck to the wall
// but can still be webbed lots of health the combat can be ended"). The one he
// fights is an enemy of the game's own in one of the two suits (game_allies),
// so all that takes hold of an enemy takes hold of him. Here is what the game
// has not got: the mirror match, the blow that sends the player flying, and
// the takedown up to a ceiling.
//
// Engine independent (tests/core_tests.cpp).
namespace spidy::rival {
constexpr unsigned most = 2;
struct Tuning {
    float health = 500;      // a street thug has 50
    unsigned heavyEvery = 3; // of the game's own blows at the player
    float webbed = 4, inHand = 5; // seconds before he tears himself loose
    float launch = 11;       // m/s
};
constexpr Tuning tuning(int level) {
    return level <= 0 ? Tuning{320, 5, 6, 8, 8.5f} : level == 1 ? Tuning{} : Tuning{800, 2, 2.4f, 3, 13};
}
// What the hands' web and the walls do with the player's own health meanwhile:
// it never goes under this share of it.
constexpr float leastHealth = .6f;

// The mirror match ("he does whatever I do"). His arms are the player's as a
// mirror has them - what the player's right hand does, the hand across from it
// does - and he steps, circles and jumps with him, all of it a moment late.
class Mirror {
  public:
    struct Hero {
        Vec3 feet{}, velocity{};
        bool grounded = true;
        Vec3 hands[2]{}; // left, right; the palms, world
        bool tracked[2]{};
    };
    struct Him {
        Vec3 feet{};
        bool grounded = true;
        bool free{}; // on his feet, in nobody's hand, struck by nothing just now
    };
    struct Blow {
        Vec3 point{}, way{}; // unit
        float power{};       // 0..1
    };
    struct Out {
        bool drive{};
        Vec3 velocity{};
        // His left arm, his right: whether it is moved, and where his wrist goes.
        bool arm[2]{};
        Vec3 at[2]{};
        std::optional<Blow> blow;
        bool blocked{};
    };
    static constexpr float nearest = .92f, furthest = 8, settle = .35f;
    static constexpr float slowest = 2.2f, hardest = 7.5f;
    void reset() {
        *this = {};
    }
    Out update(float dt, float delay, const Hero& hero, const Him& him) {
        Out out;
        if (!(dt > 0) || !finite(hero.feet) || !finite(him.feet))
            return out;
        const Vec3 between{him.feet.x - hero.feet.x, 0, him.feet.z - hero.feet.z};
        const float apart = length(between);
        const Vec3 ahead = apart > .15f ? between / apart : length(ahead_) > .5f ? ahead_ : Vec3{0, 0, -1};
        ahead_ = ahead;
        const Vec3 right{-ahead.z, 0, ahead.x};
        time_ += dt;
        // What the player does now, as seen from himself towards the other.
        Seen now;
        now.when = time_;
        for (unsigned i = 0; i < 2; ++i) {
            const Vec3 d = hero.hands[i] - hero.feet;
            now.hand[i] = {dot(d, right), d.y, dot(d, ahead)};
            now.known[i] = hero.tracked[i] && finite(d) && length(d) < 3;
        }
        const Vec3 v = finite(hero.velocity) ? hero.velocity : Vec3{};
        now.going = {dot(v, right), v.y, dot(v, ahead)};
        now.up = !hero.grounded && v.y > 2;
        seen_[count_++ % seen_.size()] = now;
        calm_ = him.free ? calm_ + dt : 0;
        if (calm_ < settle) {
            // Struck, held or webbed, he does nothing of it until he stands again.
            jump_ = 0;
            fall_ = 0;
            last_[0] = last_[1] = {};
            hadLast_[0] = hadLast_[1] = false;
            return out;
        }
        const Seen* then = at(time_ - std::clamp(delay, 0.f, 1.5f));
        if (!then)
            return out;
        // He goes as a mirror has it: in when the player comes in, and to the same side.
        Vec3 go = right * then->going.x - ahead * then->going.z;
        go = limited(go, 9);
        if (apart < nearest)
            go += ahead * std::min((nearest - apart) * 7, 3.f);
        else if (apart > furthest)
            go -= ahead * std::min((apart - furthest) * 2, 5.f);
        if (then->up && !wasUp_ && him.grounded && fall_ <= 0) {
            fall_ = 1;
            jump_ = 6;
        }
        wasUp_ = then->up;
        if (fall_ > 0) {
            jump_ -= 14 * dt;
            fall_ += dt;
            if ((him.grounded && jump_ < 0) || fall_ > 3)
                fall_ = jump_ = 0;
        }
        out.drive = true;
        out.velocity = go + Vec3{0, fall_ > 0 ? jump_ : -1.f, 0};
        for (unsigned i = 0; i < 2; ++i) {
            const unsigned his = 1 - i; // the player's right hand is his left
            pause_[his] = std::max(0.f, pause_[his] - dt);
            if (!then->known[i]) {
                hadLast_[his] = false;
                continue;
            }
            const Vec3 h = then->hand[i];
            const Vec3 rel = right * h.x + Vec3{0, h.y, 0} - ahead * h.z;
            const Vec3 place = him.feet + rel;
            out.arm[his] = true;
            out.at[his] = place;
            const Vec3 moves = hadLast_[his] ? (rel - last_[his]) / dt : Vec3{};
            last_[his] = rel;
            hadLast_[his] = true;
            if (length(moves) > 40) // a turn of the view, not an arm
                continue;
            speed_[his] = std::max(length(moves), speed_[his] * std::exp(-14 * dt));
            // Back from the player again: the next blow is another.
            if (dot(moves, ahead) > .4f)
                cocked_[his] = true;
            if (out.blow || out.blocked || !cocked_[his] || pause_[his] > 0 || speed_[his] < slowest)
                continue;
            // From his hips to over his head.
            const Vec3 low = hero.feet + Vec3{0, .8f, 0}, high = hero.feet + Vec3{0, 1.75f, 0};
            const float up = std::clamp(place.y, low.y, high.y);
            if (length(place - Vec3{hero.feet.x, up, hero.feet.z}) > .34f)
                continue;
            cocked_[his] = false;
            pause_[his] = .3f;
            for (unsigned k = 0; k < 2; ++k)
                if (hero.tracked[k] && length(hero.hands[k] - place) < .2f && dot(hero.hands[k] - hero.feet, ahead) > .2f)
                    out.blocked = true;
            if (out.blocked)
                continue;
            Blow b;
            b.point = place;
            b.way = length(moves) > .5f ? normalized(moves) : ahead * -1.f;
            b.power = std::clamp((speed_[his] - slowest) / (hardest - slowest), 0.f, 1.f);
            out.blow = b;
        }
        return out;
    }

  private:
    struct Seen {
        float when = -1;
        Vec3 hand[2]{}; // to the right, up, ahead
        bool known[2]{};
        Vec3 going{};
        bool up{};
    };
    const Seen* at(float when) const {
        const Seen* best{};
        for (const auto& s : seen_)
            if (s.when >= 0 && s.when <= when && (!best || s.when > best->when))
                best = &s;
        return best;
    }
    std::array<Seen, 256> seen_{};
    std::uint64_t count_{};
    float time_{}, calm_{}, jump_{}, fall_{};
    bool wasUp_{};
    Vec3 ahead_{};
    Vec3 last_[2]{};
    bool hadLast_[2]{}, cocked_[2]{true, true};
    float speed_[2]{}, pause_[2]{};
};

// The way a blow sends the player: along it, and up off his feet.
inline Vec3 launched(Vec3 way, float speed) {
    if (!finite(way) || length(way) < .1f)
        way = {0, 0, 1};
    way = normalized(way);
    // An uppercut sends him up, a blow down into the ground, the rest across.
    const float across = std::hypot(way.x, way.z);
    const Vec3 flat = across > .05f ? Vec3{way.x / across, 0, way.z / across} : Vec3{};
    const float up = std::clamp(way.y, -.8f, .95f);
    return flat * (speed * std::max(.35f, 1 - .7f * std::abs(up))) +
           Vec3{0, up < -.45f ? 2.f : speed * (.38f + .55f * std::max(0.f, up)), 0};
}

// The player knocked flying ("if it's a blow I go flying into something or the
// ground like the enemy"): limp until he has landed and lain a moment, or until
// A ("press a cancels the ragdoll").
class Knock {
  public:
    enum class Phase : std::uint32_t { none, flying, down };
    static constexpr float lies = 1.5f, safe = 2.2f, longest = 5, takeoff = .3f;
    struct Step {
        std::optional<Vec3> go; // his velocity from here on
        float impact{};         // he struck something this hard, m/s
        bool recovered{};       // by A
    };
    // True: it takes him.
    bool hit(Vec3 velocity) {
        if (phase_ != Phase::none || safe_ > 0 || !finite(velocity) || length(velocity) < 1)
            return false;
        phase_ = Phase::flying;
        for_ = 0;
        begun_ = velocity;
        fresh_ = true;
        return true;
    }
    Phase phase() const {
        return phase_;
    }
    bool on() const {
        return phase_ != Phase::none;
    }
    bool flying() const {
        return phase_ == Phase::flying;
    }
    void reset() {
        *this = {};
    }
    // centre: the middle of him. fenced: he is kept over the floor there is.
    Step update(float dt, bool grounded, bool a, Vec3 centre, Vec3 velocity, const WorldQueries& world, bool fenced) {
        Step out;
        const bool pressed = a && !held_;
        held_ = a;
        if (!(dt > 0))
            return out;
        safe_ = std::max(0.f, safe_ - dt);
        if (phase_ == Phase::none)
            return out;
        if (fresh_) {
            fresh_ = false;
            out.go = begun_;
            return out;
        }
        for_ += dt;
        if (pressed && for_ > .06f) {
            end();
            out.recovered = true;
            return out;
        }
        if (phase_ == Phase::down) {
            if (for_ > lies)
                end();
            return out;
        }
        if (for_ > longest) {
            end();
            return out;
        }
        if (grounded && for_ > takeoff) {
            phase_ = Phase::down;
            for_ = 0;
            out.impact = std::max(3.f, last_);
            return out;
        }
        if (!finite(velocity) || !finite(centre))
            return out;
        last_ = length(velocity);
        const Vec3 flat{velocity.x, 0, velocity.z};
        const float speed = length(flat);
        if (speed < 1.2f)
            return out;
        const Vec3 way = flat / speed;
        const float ahead = .55f + speed * std::max(dt, .012f) * 2.5f;
        if (const auto hit = world.bodyRaycast(centre, way, ahead); hit && std::abs(hit->normal.y) < .6f) {
            // Into it, off it a little, and down.
            out.impact = speed;
            const Vec3 n = normalized(Vec3{hit->normal.x, 0, hit->normal.z});
            out.go = (finite(n) ? n : way * -1.f) * std::min(1.6f, speed * .2f) + Vec3{0, std::min(velocity.y, 0.f), 0};
            return out;
        }
        if (fenced && !world.bodyRaycast(centre + way * (ahead + .5f), {0, -1, 0}, 6))
            out.go = Vec3{0, velocity.y, 0}; // no further than the floor goes
        return out;
    }

  private:
    void end() {
        phase_ = Phase::none;
        for_ = 0;
        safe_ = safe;
    }
    Phase phase_{};
    float for_{}, safe_{}, last_{};
    Vec3 begun_{};
    bool fresh_{}, held_{};
};

// Hanging from a ceiling, unseen: whom he could pull up to it (the player,
// December 22: "a web strike takedown pulling them to the ceiling").
struct Prey {
    std::uint64_t id{};
    Vec3 chest{};
    bool unaware{}, able{}; // able: not too heavy, no boss
};
struct Pull {
    std::uint64_t id{};
    Vec3 chest{};
    bool watched{}; // another would see it
};
inline std::optional<Pull> overheadTakedown(Vec3 hero, Vec3 look, const Prey* prey, unsigned count,
                                            const WorldQueries& world) {
    if (!finite(hero) || !finite(look) || length(look) < .5f)
        return {};
    look = normalized(look);
    const Prey* best{};
    float most = .9f; // within 25 degrees of where he looks
    for (unsigned i = 0; i < count; ++i) {
        const auto& p = prey[i];
        const Vec3 to = p.chest - hero;
        const float far = length(to);
        if (!p.unaware || !p.able || !finite(to) || to.y > -1.f || far > 22 || std::hypot(to.x, to.z) > 9 || far < .5f)
            continue;
        const float by = dot(to / far, look);
        if (by <= most)
            continue;
        if (world.cityRaycast(hero, to / far, std::max(.1f, far - .6f)))
            continue;
        best = &p;
        most = by;
    }
    if (!best)
        return {};
    Pull out{best->id, best->chest, false};
    for (unsigned i = 0; i < count && !out.watched; ++i) {
        const Vec3 to = best->chest - prey[i].chest;
        const float far = length(to);
        out.watched = prey[i].id != best->id && far < 16 && far > .1f &&
                      !world.cityRaycast(prey[i].chest + Vec3{0, .4f, 0}, to / far, far - .3f);
    }
    return out;
}
} // namespace spidy::rival
