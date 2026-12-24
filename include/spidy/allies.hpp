#pragma once
#include "home_guests.hpp"
#include "ride.hpp"
#include "stealth.hpp"
#include "powers.hpp"
#include "swing.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <optional>
#include <span>

// The other two Spider-Men (the player, December 22: the drone gadget brings
// the one in the Raimi suit, then the one of The Amazing Spider-Man; the next
// presses send them away in that order; they "help with combat", and with no
// fight on "follow the player around by swinging and jumping like Spidey").
// The game's own double of Spider-Man has his body and his moves and no mind
// of his own: this is his mind. It runs where the game answers rays
// (game_grab::step); game_allies.cpp gives it the body.
//
// Engine independent (tests/core_tests.cpp).
namespace spidy::allies {
constexpr unsigned count = 3; // Tobey, Andrew, and Pete: the game's own Spider-Man
// What a press of the gadget does, from who is there: Tobey joins, Andrew joins,
// Pete joins ("Add spiderman the base game one as a Spidey ally", December 24);
// then they leave, in that order.
// mine: the one whose suit the player wears himself (a bit), who does not come
// (the player, December 23: "When your Tobey cant spawn Tobey").
constexpr std::uint32_t pressed(std::uint32_t here, std::uint32_t mine = 0) {
    constexpr std::uint32_t turns[]{1, 3, 7, 6, 4, 0};
    here &= ~mine;
    // Where that one is on the way, and on to the first that is another.
    unsigned at = 5;
    for (unsigned i = 0; i < 6; ++i)
        if ((turns[i] & ~mine) == here) {
            at = i;
            if (here)
                break;
        }
    if (here && (turns[at] & ~mine) != here)
        return 0;
    for (unsigned n = 1; n <= 6; ++n)
        if (const auto next = turns[(at + n) % 6] & ~mine; next != here)
            return next;
    return 0;
}
enum class Clip : std::uint32_t {
    idle,
    fidget,
    walk,
    jog,
    sprint,
    jump,
    flip,
    spin,
    fall,
    swing,
    land,
    hit1,
    hit2,
    hit3,
    hit4,
    hit5,
    finish1,
    finish2,
    finish3,
    finish4,
    finish5,
    finish6,
    // On a web by the left hand (`swing`: the right), by both; the legs
    // kicked out ahead of him; a zip; and what he does between two webs.
    swingL,
    swingBoth,
    kickR,
    kickL,
    kickBoth,
    zip,
    twirlR,
    twirlL,
    leapOut,
    back,
    // Quiet, with a hero who is (stealth.hpp): on a perch, and an enemy had up to it.
    perch,
    haul,
    count
};
constexpr bool strides(Clip c) {
    return c == Clip::walk || c == Clip::jog || c == Clip::sprint;
}
constexpr bool swings(Clip c) {
    return c == Clip::swing || c == Clip::swingL || c == Clip::swingBoth;
}
constexpr bool kicks(Clip c) {
    return c >= Clip::kickR && c <= Clip::kickBoth;
}
constexpr bool tricks(Clip c) {
    return c == Clip::flip || c == Clip::spin || c == Clip::back;
}
constexpr bool finishes(Clip c) {
    return c >= Clip::finish1 && c <= Clip::finish6;
}
// The game's own clips for its last blows: when each lands, and how much of
// it he stays for (its clips' impact events, found in them on December 22).
struct FinishTime {
    float lands, ends;
};
constexpr FinishTime finishTimes[]{{.57f, 1.45f}, {.70f, 1.65f}, {.63f, 1.45f}, {1.10f, 1.95f}, {1.07f, 1.95f}, {1.57f, 2.4f}};
static_assert(std::size(finishTimes) ==
              static_cast<unsigned>(Clip::finish6) - static_cast<unsigned>(Clip::finish1) + 1);
struct Pose {
    Vec3 position{}, velocity{}; // the feet
    Vec3 forward{0, 0, 1}, up{0, 1, 0};
    Clip clip{};
    std::uint32_t play{}; // changes with each clip begun
    std::uint32_t webbed{}; // 1: a web in the right hand, 2: in the left, 3: in both
    // Where on his arc he is, as the game's own swing has it: 0 the web ahead
    // of him and his legs behind, .5 straight below it, 1 his legs out ahead.
    float phase = .5f;
    Vec3 anchor{};
};
// Between the two modules: in, who is wanted; out, where they are, and how
// many blows they landed and fights they ended.
struct Exchange {
    std::uint32_t bytes = sizeof(Exchange), wanted{};
    std::uint32_t here{}, blows{}, fightsOver{}, step{}, finishers{};
    float left{}; // the hit points of the one struck last, as he was struck
    Pose poses[count];
    // For those who come to a fight (foes.hpp): in, a ring asked for around
    // the hero, or around the fight there is; out, the ground on it in the open.
    float ring{};
    std::uint32_t aroundFight{};
    // X and A together (the player, December 22: as Mary Jane calls Spidey in
    // her mission, "he comes in with a takedown"): in, whom, and how many
    // calls there have been.
    std::uint32_t calls{};
    std::uint64_t callAt{};
    std::uint32_t fighters{}, places{};
    Vec3 hero{}, place[8]{};
    // For ledge_care.hpp: in, where the player's stick goes; out, the drop there.
    Vec3 heading{};
    float ledge = 99;
    float pace = 1; // in: the share of the game's own steps he goes (game_pad::LinearPace)
    // Training (rival.hpp): in, the actors he trains against, how, and whether
    // he is kept over the floor there; out, what became of the player.
    std::uint64_t rivals[2]{};
    std::uint32_t mirror{}, level = 1, fenced{};
    float delay = .33f;
    std::uint32_t knocked{}; // rival::Knock::Phase
    std::uint32_t launches{}, impacts{}, struck{}, blocked{}, recovered{};
    float impact{}; // how hard the last one was, m/s
    // The takedown up to a ceiling: out, whom he could take now, and whether
    // another would see it; in, how many times it was asked for.
    std::uint64_t prey{};
    Vec3 preyAt{};
    std::uint32_t watched{}, pulls{};
    // Miles and the symbiote (powers.hpp): in, who he is and what the wheel has
    // chosen; out, what is left of it, and what is to be seen.
    std::uint32_t form{}, power{};
    float energy = 1, charge[2]{};
    std::uint32_t cloaked{}, strandCount{}, bursts{}, powerBlows{};
    // In: how many times the four buttons asked for the camouflage; out: how
    // many times an ability went off, and which was the last.
    std::uint32_t covers{}, casts{}, castKind{};
    powers::Strand strands[powers::mostStrands]{};
    Vec3 burstAt{}, burstWay{};
    std::uint32_t balance = 1; // in: ENEMY BALANCE (balance.hpp)
    std::uint32_t slams{}; // in: how many times both fists came down
    float tendril[2]{}; // how far beyond each hand its tendril goes, m
    // Company at home (home_guests.hpp): in, what is asked of the world's rays,
    // and its number; out, the answer to the one of that number.
    guests::Ask asks[guests::askMost]{};
    guests::Reply replies[guests::askMost]{};
    std::uint32_t askCount{}, askNumber{}, replyNumber{};
    // The black suit's takeover (ride.hpp): in, whom he points at and what the
    // body he is in does; out, whom he could take, and how that one is.
    ride::Wish ride{};
    ride::Seen ridden{};
    float health = -1; // out: his own, as a share of the most he can have; -1: not known
    // In: his eyes and where he looks; out: whom, unaware, one of the other two
    // could have up to him from there, and whether nobody has noticed them.
    Vec3 eyes{}, gaze{};
    std::uint64_t quiet{};
    Vec3 quietAt{};
    std::uint32_t hushed{};
    // Out: what the symbiote does with Spider-Man's body, while he is attacked.
    Pose alone{};
    std::uint32_t aloneOn{};
    // The Iron Spider's arms (powers::ArmsFight): in, they are out; out, how many
    // times they went at somebody, and with which of their moves the last.
    std::uint32_t arms{}, armSwings{}, armMove{};
    // Miles's electric web: out, how long till it is ready again, seconds.
    float chainLeft{};
    // Black Cat (black_cat.hpp): in, how many she threw, what, from where and how
    // fast, and whom one of her finishers was at (the game's own blow may not come
    // of it); out, the one in the air, how often it struck something, and those that
    // went off; whether she is out of sight.
    std::uint32_t catThrows{}, catItem{}, catFinishes{};
    Vec3 catFrom{}, catGoes{};
    std::uint64_t catVictim{};
    std::uint32_t catFlies{}, catBounces{}, catBursts{}, catBurst{}, catHidden{}, catHits{};
    Vec3 catAt{}, catBurstAt{};
    // Out: where she does her takedown, and which way she looks; counted up each time.
    Vec3 catStandAt{}, catStandLook{};
    std::uint32_t catStands{};
    // Out: how many enemies stand close by him, whether they know of him or not.
    std::uint32_t closeBy{};
};
struct Enemy {
    std::uint64_t id{};
    Vec3 feet{};
    float left = -1; // hit points; -1: not known
    bool boss{};     // too strong for a finisher
};
struct Around {
    Vec3 hero{}, heroVelocity{}; // the middle of him
    Vec3 look{0, 0, -1};
    bool heroGrounded{};
    std::span<const Enemy> enemies{};
};
struct Blow {
    std::uint64_t id{};
    Vec3 point{}, direction{};
    bool heavy{}, finisher{};
};
class Ally {
  public:
    explicit Ally(unsigned which = 0) : side_(which == 0 ? -1.f : which == 1 ? 1.f : .3f), which_(which) {}
    bool here() const {
        return here_;
    }
    std::uint64_t target() const {
        return target_;
    }
    const Pose& pose() const {
        return pose_;
    }
    // In at this one, at once, with a finisher.
    void takedown(std::uint64_t id) {
        called_ = id;
        callLeft_ = 6;
        swinging_ = rest_ = hop_ = 0;
        finishing_ = calm_ = false;
        flying_ = false;
    }
    // His place while they keep quiet, or none; and whether he is at it.
    void post(const std::optional<stealth::Post>& at) {
        if (!at && post_) {
            pose_.webbed = 0;
            flying_ = released_ = going_ = false;
            rest_ = hop_ = 0;
            hungAt_ = pose_.position;
            hung_ = 0;
        }
        if (at && (!post_ || length(at->at - post_->at) > .3f))
            going_ = false;
        post_ = at;
    }
    bool posted() const {
        return here_ && post_ && length(pose_.position - post_->at) < .05f;
    }
    // The same mind in a body that stands here already, and where that body
    // really is (its walls are the game's).
    void possess(Vec3 feet, Vec3 forward) {
        const auto play = pose_.play;
        *this = Ally(which_);
        here_ = true;
        pose_.position = feet;
        pose_.play = play;
        face(forward, 1);
        hungAt_ = was_ = feet;
    }
    void put(Vec3 feet) {
        pose_.position = feet;
    }
    bool aloft() const {
        return flying_ || dropping_;
    }
    bool called() const {
        return called_ != 0;
    }
    void leave() {
        called_ = 0;
        here_ = false;
        target_ = 0;
    }
    void join(const Around& a, const WorldQueries& world) {
        here_ = true;
        target_ = 0;
        upFor_ = speed_ = fallSpeed_ = 0;
        fists_ = 0;
        chase_ = away_ = shunLeft_ = 0;
        shunned_ = 0;
        watch(0, a, world);
        pose_.play++;
        // On his feet beside a hero who stands, indoors or out (the player,
        // December 22: from up in the air they came down on the wrong side of
        // a ceiling).
        if (heroUp())
            behind(a, world, 16);
        else
            arrive(a, world);
    }
    // One step; a blow to strike now, or none.
    std::optional<Blow> update(float dt, const Around& a, const WorldQueries& world, std::uint64_t othersTarget) {
        if (!here_ || !(dt > 0) || !finite(a.hero))
            return {};
        if (!finite(pose_.position) || length(pose_.position - a.hero) > lostAt) {
            // The hero is elsewhere: so is his floor.
            floor_.reset();
            watch(0, a, world);
            behind(a, world, 30);
        }
        if (post_ && !called_) {
            keep(dt);
            return {};
        }
        if ((shunLeft_ = std::max(0.f, shunLeft_ - dt)) <= 0)
            shunned_ = 0;
        const Enemy* enemy = choose(a, othersTarget);
        if (called_ && (callLeft_ -= dt) <= 0)
            called_ = 0;
        if (called_) {
            const Enemy* his{};
            for (const auto& e : a.enemies)
                if (e.id == called_ && finite(e.feet) && length(e.feet - pose_.position) < lostAt)
                    his = &e;
            if (his) {
                enemy = his;
                target_ = his->id;
            } else
                called_ = 0; // down already
        }
        // One he cannot get to (behind a wall, below the street): he leaves him.
        if (!enemy || enemy->id != chased_ || near(*enemy)) {
            chased_ = enemy ? enemy->id : 0;
            chase_ = 0;
        } else if ((chase_ += dt) > 5) {
            shunned_ = enemy->id;
            shunLeft_ = 8;
            called_ = target_ = chased_ = 0;
            chase_ = 0;
            flying_ = false;
            enemy = nullptr;
        }
        const Vec3 before = pose_.position;
        std::optional<Blow> out;
        hop_ = std::max(0.f, hop_ - dt);
        watch(dt, a, world);
        rest_ = std::max(0.f, rest_ - dt);
        // Up in the air, on nothing and going nowhere: down (the player's session,
        // December 22: both hung in a fight 22 m up, starting the same swing
        // again and again).
        if (adrift(dt, world)) {
            drop(dt, a, world);
            pose_.velocity = (pose_.position - before) * (1 / dt);
            return {};
        }
        const bool flew = flying_;
        if (flying_) {
            fly(dt, a, world, enemy);
            // What is left of this step is the next swing's already.
            if (!flying_ && released_ && !enemy && heroUp()) {
                follow(dt, a, world);
                if (flying_ && spare_ > 0)
                    fly(spare_, a, world, enemy);
            }
        } else if (enemy)
            out = fight(dt, *enemy, a, world);
        else
            follow(dt, a, world);
        // On from one swing into the next without a frame's stop.
        if (!flew && flying_ && released_)
            fly(dt, a, world, enemy);
        if (flying_)
            speed_ = 0;
        pose_.velocity = (pose_.position - before) * (1 / dt);
        if (length(pose_.velocity) > 90)
            pose_.velocity = {};
        return out;
    }

  private:
    static constexpr float lostAt = 90, fightReach = 26, arm = 1.05f, middle = 1;
    // To his post in one leap, no web to be seen, and there he stays.
    void keep(float dt) {
        const Vec3 before = pose_.position;
        const auto& p = *post_;
        target_ = 0;
        flying_ = released_ = dropping_ = false;
        swinging_ = speed_ = fallSpeed_ = 0;
        pose_.up = {0, 1, 0};
        if (length(p.at - pose_.position) > .05f) {
            if (!going_) {
                going_ = true;
                from_ = pose_.position;
                t_ = 0;
                seconds_ = std::clamp(length(p.at - from_) / 13, .35f, 2.5f);
                height_ = std::clamp(length(p.at - from_) * .16f, .5f, 4.f);
                pose_.webbed = 0;
                clip(arcs_++ % 2 ? Clip::flip : Clip::jump);
            }
            t_ = std::min(1.f, t_ + dt / seconds_);
            pose_.position = t_ >= 1 ? p.at : from_ + (p.at - from_) * t_ + Vec3{0, height_ * 4 * t_ * (1 - t_), 0};
            face(p.at - from_, std::min(1.f, dt * 10));
        } else {
            going_ = false;
            pose_.position = p.at;
            face(p.look, std::min(1.f, dt * 8));
            if (p.pulls) {
                pose_.webbed = 1;
                pose_.anchor = p.anchor;
                clip(Clip::haul);
            } else if (p.hangs) {
                pose_.webbed = 3;
                pose_.phase = .5f;
                pose_.anchor = p.anchor;
                clip(Clip::swingBoth);
            } else {
                pose_.webbed = 0;
                clip(Clip::perch);
            }
        }
        pose_.velocity = dt > 0 ? (pose_.position - before) * (1 / dt) : Vec3{};
    }
    static Vec3 flat(Vec3 v) {
        return {v.x, 0, v.z};
    }
    void clip(Clip c) {
        if (pose_.clip == c && (c == Clip::perch || c == Clip::haul || c == Clip::idle || c == Clip::fidget || swings(c) || kicks(c) || c == Clip::zip || c == Clip::fall || strides(c)))
            return;
        pose_.clip = c;
        ++pose_.play;
    }
    void face(Vec3 way, float share) {
        way = flat(way);
        if (length(way) < .05f)
            return;
        way = normalized(way);
        Vec3 f = pose_.forward + (way - pose_.forward) * share;
        // Straight behind him: turn by way of a side.
        if (length(flat(f)) < .1f)
            f = Vec3{way.z, 0, -way.x};
        pose_.forward = normalized(flat(f));
    }
    static std::optional<RayHit> solid(Vec3 from, Vec3 way, const WorldQueries& world, float reach) {
        return world.cityRaycast(from, way, reach);
    }
    static std::optional<Vec3> ground(Vec3 from, const WorldQueries& world, float reach, float steepest = .5f) {
        const auto hit = solid(from, {0, -1, 0}, world, reach);
        return hit && hit->normal.y > steepest ? std::optional(hit->point) : std::nullopt;
    }
    // The hero, as he sees him: which way he goes (kept while he stands, so
    // that their places do not turn round him), what he stands on, and
    // whether he is up in the air for more than a hop.
    void watch(float dt, const Around& a, const WorldQueries& world) {
        // By the way he has come, not by each step on the spot.
        const Vec3 gone = flat(a.hero - was_);
        if (length(gone) > 1.2f || !(dt > 0)) {
            if (length(gone) < 8 && dt > 0)
                way_ = normalized(gone);
            was_ = a.hero;
        }
        if (length(way_) < .5f && length(flat(a.heroVelocity)) > 3)
            way_ = normalized(flat(a.heroVelocity));
        else if (length(way_) < .5f)
            way_ = length(flat(a.look)) > .1f ? normalized(flat(a.look)) : Vec3{0, 0, -1};
        auto floor = ground(a.hero + Vec3{0, .3f, 0}, world, 6.3f, .3f);
        if (!floor && a.heroGrounded)
            floor = a.hero - Vec3{0, middle, 0};
        // A ray that misses for a moment takes no floor away.
        if (floor)
            floor_ = floor;
        const bool up = !a.heroGrounded &&
                        (!floor || a.hero.y - middle - floor_->y > 4.f || length(a.heroVelocity) > 14);
        upFor_ = up ? upFor_ + dt : 0;
    }
    bool heroUp() const {
        return upFor_ > .45f || !floor_;
    }
    // His place beside a hero on the ground: on the hero's own floor. Where
    // his side of it is a wall or a drop he comes closer, or stands behind.
    Vec3 slot(const Around& a, const WorldQueries& world) const {
        const Vec3 s{way_.z, 0, -way_.x}, base = *floor_;
        const Vec3 offsets[]{s * (side_ * 2.2f) - way_ * .7f, s * (side_ * 1.3f) - way_ * .9f,
                             s * (side_ * .5f) - way_ * 1.8f, way_ * (which_ == 0 ? -1.6f : which_ == 1 ? -2.8f : -4.f)};
        for (const Vec3 off : offsets) {
            const float far = length(off);
            if (const auto wall = solid(base + Vec3{0, 1.1f, 0}, off * (1 / far), world, far + .4f);
                wall && wall->normal.y < .5f)
                continue;
            if (const auto g = ground(base + off + Vec3{0, 1.3f, 0}, world, 2.6f, .3f))
                return *g;
        }
        return base;
    }
    Vec3 looking(const Around&) const {
        return length(way_) > .5f ? way_ : Vec3{0, 0, -1};
    }
    void behind(const Around& a, const WorldQueries& world, float away) {
        const Vec3 f = looking(a), s{f.z, 0, -f.x};
        const Vec3 off = s * (side_ * 4) - f * away + Vec3{0, 12, 0};
        // Not from the other side of a wall or a ceiling.
        const auto wall = solid(a.hero, normalized(off), world, length(off));
        if (wall && !heroUp()) {
            arrive(a, world);
            return;
        }
        pose_.position = a.hero - f * away + s * (side_ * 4) + Vec3{0, 12, 0};
        if (wall)
            pose_.position = a.hero + (wall->point - a.hero) * .6f - Vec3{0, middle, 0};
        else if (const auto g = ground(pose_.position + Vec3{0, 60, 0}, world, 80); g && g->y > pose_.position.y)
            pose_.position.y = g->y + 1; // a roof there: on it
        pose_.forward = f;
        flying_ = false;
        target_ = 0;
        start(heroUp() ? place(a, world) : slot(a, world), a, world, false);
    }
    // There at once: beside the hero, on the hero's own floor.
    void arrive(const Around& a, const WorldQueries& world) {
        pose_.forward = looking(a);
        settle(slot(a, world));
        target_ = 0;
        hop_ = fallSpeed_ = speed_ = away_ = 0;
        moving_ = calm_ = false;
        rest_ = .3f;
        clip(Clip::land);
    }
    // Within arm's reach, whatever he stands on: a kerb, a car, a step.
    bool near(const Enemy& e) const {
        const Vec3 to = e.feet - pose_.position;
        return length(flat(to)) < 1.9f && std::abs(to.y) < 2.4f;
    }
    // Beside the hero, on what is under it; where he hangs or swings, in the air.
    // `ahead`: where that will be in so many seconds.
    static constexpr float swingSeconds = 2.3f;
    static bool cruising(const Around& a) {
        return !a.heroGrounded && length(a.heroVelocity) > 8;
    }
    Vec3 place(const Around& a, const WorldQueries& world, float ahead = .55f) {
        const Vec3 f = looking(a), s{f.z, 0, -f.x};
        const float speed = length(a.heroVelocity);
        const Vec3 at = a.hero + (speed > 6 ? a.heroVelocity * ahead : Vec3{}) + s * (side_ * (speed > 6 ? 5.f : 2.4f)) -
                        f * (speed > 6 ? 2.f : .8f);
        landing_ = false;
        if (const auto g = ground(at + Vec3{0, 1.5f, 0}, world, speed > 8 && !a.heroGrounded ? 4.f : 40.f)) {
            landing_ = true;
            return *g;
        }
        return at - Vec3{0, middle, 0};
    }
    const Enemy* choose(const Around& a, std::uint64_t others) {
        const Enemy* best{};
        float nearest = 1e9f;
        for (int pass = 0; pass < 2 && !best; ++pass)
            for (const auto& e : a.enemies) {
                if (!finite(e.feet) || e.id == shunned_ || length(e.feet - a.hero) > fightReach || (!pass && e.id == others))
                    continue;
                // The one he is at already, for as long as it stands.
                const float away = length(e.feet - pose_.position) - (e.id == target_ ? 6.f : 0.f);
                if (away < nearest) {
                    nearest = away;
                    best = &e;
                }
            }
        target_ = best ? best->id : 0;
        return best;
    }
    void start(Vec3 to, const Around& a, const WorldQueries& world, bool leap) {
        from_ = pose_.position;
        to_ = to;
        t_ = 0;
        // Beside a hero who swings: long arcs of his own, not a hop a moment.
        const bool along = !leap && cruising(a);
        if (along)
            to_ = place(a, world, swingSeconds);
        const float far = length(to_ - from_);
        const float pace = called_ ? 34.f : leap ? 17.f : std::max(15.f, length(a.heroVelocity) * 1.25f + 6);
        seconds_ = along ? swingSeconds : std::clamp(far / pace, called_ ? .3f : .42f, 2.4f);
        const Vec3 half = (from_ + to_) * .5f;
        swings_ = false;
        height_ = std::clamp(far * .22f, .9f, 6.f);
        if (!leap && far > 14) {
            // Down and up again below a web, as low as the ground lets him.
            float dip = std::min(far * .16f, 9.f);
            if (const auto g = ground(half + Vec3{0, 1, 0}, world, 40))
                dip = std::min(dip, half.y - g->y - 2.2f);
            if (dip > 1) {
                swings_ = true;
                height_ = -dip;
                pose_.anchor = half + Vec3{0, far * .32f + 6, 0} + Vec3{pose_.forward.z, 0, -pose_.forward.x} * (arcs_ % 2 ? 4.f : -4.f);
            }
        }
        // Off his feet: up first, whichever way he goes. A web's dip, or a
        // place far below, took him straight into what he stood on, and he
        // landed there again and again (December 22, 13:21).
        if (const float climb = to_.y - from_.y + 4 * height_;
            climb < 2 && ground(from_ + Vec3{0, 1, 0}, world, 1.8f, .3f)) {
            swings_ = false;
            height_ = std::max(height_, .5f + std::max(0.f, from_.y - to_.y) * .25f);
        }
        flying_ = true;
        pose_.webbed = 0;
        // Far, with no room for a swing: a web to where he goes, and along it.
        zips_ = !swings_ && !leap && far > 11;
        if (zips_) {
            height_ = std::min(height_, std::max(1.2f, height_ * .5f + std::max(0.f, from_.y - to_.y) * .25f));
            seconds_ = along ? seconds_ : std::clamp(far / std::max(pace * 1.25f, 24.f), .45f, 2.f);
            pose_.anchor = to_ + Vec3{0, 1.6f, 0};
        }
        kicked_ = false;
        hand_ = arcs_ % 2 ? 1 : 2;
        ++arcs_;
        // From one web to the next he is in the air already, and stays in that move.
        if (swings_ && released_)
            return;
        released_ = false;
        clip(swings_ || zips_ ? Clip::jump : leap ? Clip::jump : arcs_ % 3 == 0 ? Clip::flip : arcs_ % 3 == 1 ? Clip::jump : Clip::spin);
    }
    void settle(Vec3 at) {
        pose_.position = at;
        pose_.up = {0, 1, 0};
        pose_.webbed = 0;
        flying_ = released_ = false;
        bumps_ = 0;
    }
    void fly(float dt, const Around& a, const WorldQueries& world, const Enemy* enemy) {
        // Where he is going moves on under him.
        const Vec3 goal =
            enemy ? beside(*enemy)
                  : heroUp() ? place(a, world, cruising(a) ? seconds_ * (1 - t_) : .55f) : slot(a, world);
        if (bumps_ == 0 && length(goal - to_) < 60)
            to_ += (goal - to_) * std::min(1.f, dt * 3);
        spare_ = std::max(0.f, dt - (1 - t_) * seconds_);
        t_ = std::min(1.f, t_ + dt / seconds_);
        // On a web he is a weight on a string (the player, December 22: "look
        // more natural"): slow at the top, fast through the bottom, level where
        // one swing goes over into the next, and out to the side his web is on.
        constexpr float pi = 3.14159265f;
        const float f = swings_ ? t_ - .42f * std::sin(2 * pi * t_) / (2 * pi) : zips_ ? t_ * (1.5f - .5f * t_)
                                  : t_;
        const float sag = std::sin(pi * f) * std::sin(pi * f);
        Vec3 next = from_ + (to_ - from_) * f + Vec3{0, swings_ ? height_ * sag : height_ * 4 * f * (1 - f), 0};
        if (swings_) {
            const Vec3 on = flat(to_ - from_);
            if (length(on) > 1)
                next += normalized(Vec3{on.z, 0, -on.x}) * (hand_ == 1 ? 1.4f : -1.4f) * sag;
            // The web takes him a moment in, and he lets go on the way up.
            if (t_ > .14f && t_ < .76f) {
                // The one in the Raimi suit has both hands on it as a rule, the
                // other one hand, turn about: as each has it in his films.
                const bool two = which_ ? arcs_ % 5 == 4 : arcs_ % 3 != 0;
                pose_.webbed = two ? 3 : hand_;
                released_ = false;
                // As he comes up, now and then, the legs kicked out ahead.
                if (arcs_ % 3 == 1 && t_ > .5f) {
                    if (!kicked_)
                        clip(two ? Clip::kickBoth : hand_ == 1 ? Clip::kickR : Clip::kickL);
                    kicked_ = true;
                } else
                    clip(two ? Clip::swingBoth : hand_ == 1 ? Clip::swing : Clip::swingL);
                // The web's way as he has it: ahead of him first, behind him last.
                const Vec3 web = pose_.anchor - next - Vec3{0, middle, 0};
                const float ahead = length(on) > .1f ? dot(web, normalized(on)) : 0;
                pose_.phase = std::clamp(.5f + (std::atan2(web.y, ahead) / pi - .5f) * 1.25f, .04f, .96f);
            } else if (t_ >= .76f && !released_) {
                pose_.webbed = 0;
                released_ = true;
                constexpr Clip done[]{Clip::flip, Clip::twirlR, Clip::leapOut, Clip::spin, Clip::back, Clip::leapOut, Clip::twirlL};
                clip(done[(arcs_ + which_ * 3) % std::size(done)]);
            }
        } else if (zips_) {
            pose_.webbed = t_ > .06f && t_ < .6f ? 3 : 0;
            if (pose_.webbed)
                clip(Clip::zip);
        }
        const Vec3 way = next - pose_.position;
        const float step = length(way);
        if (step > 1e-4f && bumps_ < 5) {
            const Vec3 d = way * (1 / step);
            if (const auto hit = solid(pose_.position + Vec3{0, middle, 0}, d, world, step + .5f)) {
                if (hit->normal.y > .5f) {
                    settle(hit->point);
                    clip(Clip::land);
                    rest_ = .25f;
                    return;
                }
                // A wall: up it and over, off its face.
                const int bumps = bumps_ + 1;
                const auto roof = solid(pose_.position + Vec3{0, middle, 0}, {0, 1, 0}, world, 9);
                if (roof && roof->point.y - pose_.position.y < 4) {
                    // Indoors: no way up, so down where he is, and he stays.
                    flying_ = false;
                    pose_.webbed = bumps_ = 0;
                    pose_.up = {0, 1, 0};
                    wait(to_);
                    return;
                }
                start(pose_.position + flat(hit->normal) * 1.2f + Vec3{0, 7, 0}, a, world, true);
                bumps_ = bumps;
                return;
            }
        }
        // Never through what is under him: the ground rises, or the hero came down.
        if (bumps_ < 5)
            if (const auto g = ground(next + Vec3{0, 1.2f, 0}, world, 1.2f))
                next.y = std::max(next.y, g->y);
        pose_.position = next;
        face(way, std::min(1.f, dt * 10));
        // The game's own poses have the lean of a swing in them.
        const Vec3 lean{0, 1, 0};
        pose_.up = normalized(pose_.up + (lean - pose_.up) * std::min(1.f, dt * 8));
        if (t_ < 1)
            return;
        // On from the top of the wall; there already, he comes down (he hopped
        // on the spot beside a thug on a roof for good).
        const bool bumped = bumps_ > 0 && bumps_ < 5 && length(goal - next) > 2.5f;
        flying_ = false;
        pose_.webbed = 0;
        if (bumped) {
            const int bumps = bumps_;
            start(goal, a, world, false);
            bumps_ = bumps;
            return;
        }
        bumps_ = 0;
        if (const auto g = ground(next + Vec3{0, 1, 0}, world, 2.2f)) {
            settle(*g);
            if (!enemy) {
                clip(Clip::land);
                rest_ = .3f;
            }
        }
    }
    Vec3 beside(const Enemy& e) const {
        const Vec3 off = flat(pose_.position - e.feet);
        return e.feet + (length(off) > .1f ? normalized(off) : pose_.forward * -1.f) * arm;
    }
    // On his feet: towards `goal`, standing within `close` of it. `atLeast`:
    // how fast who he goes with is.
    void walk(float dt, Vec3 goal, float close, float atLeast, float most, const Around& a, const WorldQueries& world) {
        pose_.up = {0, 1, 0};
        pose_.webbed = 0;
        auto under = ground(pose_.position + Vec3{0, 1.1f, 0}, world, 2.5f, .3f);
        // Beside a hero who stands: his floor will do where the rays know none.
        const bool his = !under && a.heroGrounded && floor_ && std::abs(floor_->y - pose_.position.y) < .7f &&
                         length(flat(*floor_ - pose_.position)) < 5;
        if (his)
            under = Vec3{pose_.position.x, floor_->y, pose_.position.z};
        if (!under) {
            drop(dt, a, world);
            return;
        }
        fallSpeed_ = 0;
        const Vec3 to = flat(goal - pose_.position);
        const float far = length(to);
        // Waiting: until the hero is somewhere else.
        calm_ = calm_ && length(goal - waited_) < 1.8f;
        moving_ = moving_ ? far > close : far > (calm_ ? 7.f : close + 1.4f);
        const Vec3 way = far > .05f ? to * (1 / far) : pose_.forward;
        float wanted = moving_ ? std::clamp(std::max(atLeast, 1.4f) + (far - close - 1) * 1.4f, 1.4f, most) : 0.f;
        if (moving_ && far > 1.5f)
            wanted *= std::max(.3f, dot(pose_.forward, way)); // round first
        speed_ += std::clamp(wanted - speed_, -22 * dt, 14 * dt);
        if (moving_)
            face(way, std::min(1.f, dt * 9));
        Vec3 step = (far < 2 ? way : pose_.forward) * std::min(speed_ * dt, far);
        const float stride = length(step);
        bool stopped{};
        if (moving_ && stride > 1e-5f) {
            const Vec3 d = step * (1 / stride);
            // Over a kerb, a step or a bench; not through a wall or a car.
            for (const float high : {.8f, 1.5f})
                if (const auto hit = solid(pose_.position + Vec3{0, high, 0}, d, world, stride + .4f);
                    hit && hit->normal.y < .5f) {
                    const Vec3 n = flat(hit->normal);
                    if (length(n) > .1f)
                        step = step - normalized(n) * std::min(0.f, dot(step, normalized(n)));
                    stopped = true;
                }
        }
        blocked_ = stopped && dot(step, way) < stride * .5f ? blocked_ + dt : std::max(0.f, blocked_ - dt * 2);
        if (blocked_ > .35f && hop_ <= 0) {
            // Near him already, behind a sofa: he waits there. Further off, over it.
            if (far < 5)
                wait(goal);
            else {
                hop(goal, a, world);
                return;
            }
        }
        Vec3 next = pose_.position + step;
        auto g = ground(next + Vec3{0, 1.1f, 0}, world, 2.5f, .3f);
        if (!g && his)
            g = Vec3{next.x, floor_->y, next.z};
        if (!g) {
            // The edge of something: over it where he is to go on, else he stays.
            next = pose_.position;
            g = under;
            speed_ = 0;
            if (far < 3.5f)
                wait(goal);
            else if (hop_ <= 0) {
                hop(goal, a, world);
                return;
            }
        }
        const float rise = g->y - pose_.position.y;
        next.y = pose_.position.y + std::clamp(rise, -9 * dt, 9 * dt);
        pose_.position = next;
        if (stopped)
            speed_ = std::min(speed_, std::max(1.2f, length(step) / dt));
        stride_ = stride_ == Clip::sprint ? (speed_ > 6.6f ? Clip::sprint : Clip::jog)
                  : stride_ == Clip::jog  ? (speed_ > 7.6f ? Clip::sprint : speed_ < 2.4f ? Clip::walk : Clip::jog)
                                          : (speed_ > 3.6f ? Clip::jog : Clip::walk);
        if (moving_ && speed_ > .3f) {
            clip(stride_);
        } else if (rest_ <= 0) {
            clip(Clip::idle);
        }
    }
    void wait(Vec3 goal) {
        waited_ = goal;
        moving_ = false;
        speed_ = blocked_ = 0;
        calm_ = true;
    }
    void hop(Vec3 goal, const Around& a, const WorldQueries& world) {
        hop_ = 1.3f;
        blocked_ = 0;
        start(goal, a, world, length(goal - pose_.position) < 16);
    }
    // Whether he has hung in one place in the air for too long, and falls now.
    static constexpr float hangsAtMost = 2.5f;
    bool adrift(float dt, const WorldQueries& world) {
        if (dropping_) {
            // Until he is on something.
            if (flying_ || ground(pose_.position + Vec3{0, 1.1f, 0}, world, 1.3f, .3f)) {
                dropping_ = false;
                hung_ = 0;
                hungAt_ = pose_.position;
            }
            return dropping_;
        }
        if (length(pose_.position - hungAt_) > 1.5f) {
            hungAt_ = pose_.position;
            hung_ = 0;
            return false;
        }
        if ((hung_ += dt) < hangsAtMost)
            return false;
        hung_ = hangsAtMost * .5f;
        if (ground(pose_.position + Vec3{0, 1.1f, 0}, world, 2.6f, .3f))
            return false; // he stands
        dropping_ = true;
        flying_ = released_ = false;
        swinging_ = 0;
        bumps_ = 0;
        pose_.webbed = 0;
        fallSpeed_ = 0;
        if (target_) {
            shunned_ = target_;
            shunLeft_ = 6;
            called_ = target_ = chased_ = 0;
        }
        return true;
    }
    // Nothing under him: down, to what there is.
    void drop(float dt, const Around& a, const WorldQueries& world) {
        speed_ = 0;
        fallSpeed_ = std::min(fallSpeed_ + 20 * dt, 40.f);
        const float down = fallSpeed_ * dt;
        const auto g = ground(pose_.position + Vec3{0, 1.1f, 0}, world, 90, .3f);
        if (!g) {
            // The rays know no floor here at all: over to the hero.
            if (fallSpeed_ > 12)
                behind(a, world, 16);
            else
                pose_.position.y -= down;
            return;
        }
        if (pose_.position.y - down <= g->y + .02f) {
            settle(*g);
            fallSpeed_ = 0;
            clip(Clip::land);
            rest_ = .3f;
            waits_ = 12;
            return;
        }
        pose_.position.y -= down;
        clip(Clip::fall);
    }
    std::optional<Blow> fight(float dt, const Enemy& e, const Around& a, const WorldQueries& world) {
        pose_.up = {0, 1, 0};
        pose_.webbed = 0;
        const Vec3 to = e.feet - pose_.position;
        const float far = length(to);
        if (swinging_ > 0) {
            const float was = blowAt_;
            blowAt_ += dt;
            swinging_ -= dt;
            face(to, std::min(1.f, dt * 14));
            // With him, as he is moved or steps back.
            if (const float off = length(flat(to)) - arm; off > .1f && std::abs(to.y) < 1.5f) {
                const Vec3 next = pose_.position + normalized(flat(to)) * std::min(off, 3.5f * dt);
                if (const auto g = ground(next + Vec3{0, 1.1f, 0}, world, 2.2f, .3f))
                    pose_.position = *g;
            }
            if (was < landsAt_ && blowAt_ >= landsAt_ && std::abs(to.y) < 2.8f &&
                length(flat(to)) < (finishing_ ? 3.4f : 2.6f)) {
                Blow b;
                b.id = e.id;
                b.finisher = finishing_ && !e.boss;
                called_ = 0;
                b.heavy = ++blows_ % 3 == 0 || finishing_;
                ++fists_;
                if (finishing_)
                    fists_ = 0;
                b.direction = normalized(flat(to) + Vec3{0, b.heavy ? .35f : .1f, 0});
                b.point = e.feet + Vec3{0, 1.2f, 0};
                return b;
            }
            return {};
        }
        if (!near(e)) {
            // At him: on foot along the ground, or a leap now and then.
            const bool level = std::abs(to.y) < 1.4f;
            if (!level || far > 15 || (far > 4 && called_) || (far > 5 && (blows_ + which_) % 3 == 1)) {
                if (rest_ <= 0 && hop_ <= 0) {
                    hop_ = .8f;
                    start(beside(e), a, world, far < 15 && !called_);
                    return {};
                }
                if (!level)
                    return {};
            }
            moving_ = true;
            walk(dt, beside(e), .25f, 8, 10.5f, a, world);
            return {};
        }
        speed_ = 0;
        moving_ = false;
        face(to, std::min(1.f, dt * 20));
        if (rest_ > 0)
            return {};
        if (e.id != last_) {
            last_ = e.id;
            fists_ = 0;
        }
        // The last blow, once he is worn down: one of the game's finishers.
        finishing_ = called_ || (!e.boss && fists_ >= 1 && ((e.left > 0 && e.left <= weak) || fists_ >= 4));
        if (finishing_) {
            const unsigned k = (finishers_++ + which_ * 3) % static_cast<unsigned>(std::size(finishTimes));
            clip(static_cast<Clip>(static_cast<unsigned>(Clip::finish1) + k));
            landsAt_ = finishTimes[k].lands;
            swinging_ = finishTimes[k].ends;
        } else {
            clip(static_cast<Clip>(static_cast<unsigned>(Clip::hit1) + (blows_ + which_ * 2) % 5));
            landsAt_ = strikeAt;
            swinging_ = blowSeconds;
        }
        blowAt_ = 0;
        rest_ = swinging_ + .12f;
        return {};
    }
    void follow(float dt, const Around& a, const WorldQueries& world) {
        swinging_ = 0;
        const bool up = heroUp();
        Vec3 goal;
        if (up)
            goal = place(a, world);
        else {
            goal = slot(a, world);
            landing_ = true;
        }
        const Vec3 to = goal - pose_.position;
        const float far = length(to);
        if (up && !landing_ && waits_ > 0 && !cruising(a) && far < 120) {
            // He came down from there: on what he stands on he waits.
            waits_ -= dt;
            walk(dt, pose_.position, .5f, 0, 1, a, world);
            return;
        }
        if (up && !landing_) {
            // Beside a hero who hangs in the air or on a wall: on a web too.
            if (far > 2.5f) {
                if (rest_ <= 0)
                    start(goal, a, world, false);
                return;
            }
            pose_.up = {0, 1, 0};
            pose_.webbed = which_ ? 1 : 3;
            pose_.phase = .5f;
            pose_.anchor = pose_.position + Vec3{0, 16, 0};
            clip(which_ ? Clip::swing : Clip::swingBoth);
            return;
        }
        const float along = length(flat(to)), heroSpeed = length(flat(a.heroVelocity));
        // Shut out, or in between something, while the hero stands: beside him.
        away_ = !up && heroSpeed < 3 && (along > 6 || std::abs(to.y) > 2.5f) ? away_ + dt : 0;
        if (away_ > 4) {
            arrive(a, world);
            return;
        }
        // Too far or too high to walk to, or the hero is off on his webs.
        if (rest_ <= 0 && hop_ <= 0 &&
            (along > 26 || std::abs(to.y) > 2.2f + along * .6f || (up && far > 9 && cruising(a)))) {
            hop_ = .5f;
            start(goal, a, world, false);
            return;
        }
        walk(dt, goal, .5f, heroSpeed, std::max(10.5f, heroSpeed * 1.2f), a, world);
        if (!flying_ && !moving_)
            face(heroSpeed < 1 ? a.hero - pose_.position : a.heroVelocity, std::min(1.f, dt * 4));
    }
    static constexpr float weak = 30;
    static constexpr float blowSeconds = .62f, strikeAt = .38f;
    float side_{};
    unsigned which_{}, arcs_{}, blows_{};
    unsigned fists_{}, finishers_{};
    bool here_{}, flying_{}, swings_{}, landing_{}, moving_{}, finishing_{};
    Vec3 way_{}, was_{}, waited_{};
    bool calm_{};
    std::optional<Vec3> floor_;
    float upFor_{}, speed_{}, fallSpeed_{}, blocked_{}, hop_{}, blowAt_{}, landsAt_{};
    Clip stride_ = Clip::walk;
    std::uint64_t last_{}, called_{};
    unsigned hand_ = 1;
    bool released_{}, zips_{}, kicked_{};
    float spare_{};
    float callLeft_{}, chase_{}, away_{}, shunLeft_{};
    std::uint64_t chased_{}, shunned_{};
    std::uint64_t target_{};
    Pose pose_{};
    Vec3 from_{}, to_{};
    float t_{}, seconds_ = 1, height_{}, rest_{}, swinging_{};
    int bumps_{};
    Vec3 hungAt_{};
    float hung_{}, waits_{};
    bool dropping_{}, going_{};
    std::optional<stealth::Post> post_;
};
} // namespace spidy::allies
