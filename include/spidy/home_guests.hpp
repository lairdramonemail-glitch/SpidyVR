#pragma once
#include "math.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <span>
#include <vector>

// Company in the penthouse (the player, December 23: "npcs in the penthouse
// either sitting on the couch or looking out the window ... explore a bunch of
// things they can do, max npcs 5, Tobey, Andrew, Miles, Black Cat, MJ. The
// amount of npcs that spawn are random, the actions they take are random";
// "be in their phone, drink coffee"; "have them interact with each other";
// "the Spideys, Miles included, can fight each other as combat practice, just
// basic punching"; "when I spawn a npc for my combat practice, if that npc
// already exists in the room have them disappear"; "if I have Spider-Men
// deployed and I enter the penthouse they shouldn't spawn in the house").
//
// Who is there, where, and what each does. The places are the apartment's own
// art: its sofas, chairs, glass walls and railings. How high a seat is, where
// the floor is and whether one can walk from here to there is asked of the
// world's rays, a few each step. Moves and bodies are game_allies.cpp's.
//
// Engine independent (tests/core_tests.cpp).
namespace spidy::guests {
// (Peter comes besides, when the player is Miles, Andrew, Tobey or Black Cat:
// "peter spawn in the penthouse house wearing either his normal clothes or his
// Spidey suit classic, damaged or extra damaged, or even the base game one", his
// mask off. game_allies.cpp counts him busy when the player is anyone else.)
enum class Who : std::uint8_t { tobey, andrew, miles, cat, mj, peter, count };
constexpr unsigned most = static_cast<unsigned>(Who::count);
constexpr bool spidey(unsigned who) {
    return who <= static_cast<unsigned>(Who::miles);
}
enum class Act : std::uint8_t {
    stand, sit, sitPhone, sitCoffee, sitRead, sitTalkL, sitTalkR,
    lookOut, photo, text, call, coffee, talk, greet, walk,
    guard, punch1, punch2, punch3, dodge, flinch, count
};
constexpr bool seated(Act a) {
    return a >= Act::sit && a <= Act::sitTalkR;
}
constexpr bool sparring(Act a) {
    return a >= Act::guard && a <= Act::flinch;
}
enum class Prop : std::uint8_t { none, phone, cup, book };
constexpr Prop propOf(Act a) {
    switch (a) {
    case Act::sitPhone: case Act::photo: case Act::text: case Act::call: return Prop::phone;
    case Act::sitCoffee: case Act::coffee: return Prop::cup;
    case Act::sitRead: return Prop::book;
    default: return Prop::none;
    }
}
enum class Kind : std::uint8_t { seat, view, room, ring, way };
struct Spot {
    Kind kind{};
    Vec3 at{};   // on the floor; of a seat, the middle of it
    Vec3 look{}; // which way one faces there
    int with = -1; // the seat beside it, or across, that one talks with
    float high = .45f; // of a seat, over its floor
};
constexpr float low = 220.75f, floorY = 221.75f; // the sunken living room, and the rest
inline constexpr Spot spots[] = {
    // The three big sofas round the low table, and the armchair.
    {Kind::seat, {335.87f, low, -1355.0f}, {0, 0, 1}, 1, .42f},
    {Kind::seat, {337.10f, low, -1355.0f}, {0, 0, 1}, 0, .42f},
    {Kind::seat, {347.45f, low, -1354.7f}, {0, 0, 1}, 3, .42f},
    {Kind::seat, {346.25f, low, -1354.7f}, {0, 0, 1}, 2, .42f},
    {Kind::seat, {347.60f, low, -1344.93f}, {-1, 0, 0}, 5, .42f},
    {Kind::seat, {347.60f, low, -1346.13f}, {-1, 0, 0}, 4, .42f},
    {Kind::seat, {333.00f, low, -1342.57f}, {.71f, 0, -.71f}, -1, .45f},
    // By the south glass: a sofa, and two chairs across from each other.
    {Kind::seat, {338.95f, floorY, -1371.1f}, {0, 0, 1}, 8, .5f},
    {Kind::seat, {340.50f, floorY, -1371.1f}, {0, 0, 1}, 7, .5f},
    {Kind::seat, {344.10f, floorY, -1371.75f}, {.87f, 0, -.5f}, 10, .45f},
    {Kind::seat, {345.85f, floorY, -1371.75f}, {-.77f, 0, -.64f}, 9, .45f},
    // The study's two couches.
    {Kind::seat, {362.60f, floorY, -1356.95f}, {1, 0, 0}, 12, .48f},
    {Kind::seat, {362.60f, floorY, -1358.05f}, {1, 0, 0}, 11, .48f},
    {Kind::seat, {364.95f, floorY, -1355.6f}, {0, 0, -1}, 14, .48f},
    {Kind::seat, {366.10f, floorY, -1355.6f}, {0, 0, -1}, 13, .48f},
    // Out on the terrace.
    {Kind::seat, {360.80f, floorY, -1364.5f}, {0, 0, -1}, 16, .5f},
    {Kind::seat, {362.10f, floorY, -1364.5f}, {0, 0, -1}, 15, .5f},
    {Kind::seat, {364.04f, floorY, -1367.45f}, {-1, 0, 0}, -1, .5f},
    // The glass and the railings.
    {Kind::view, {332.35f, low, -1353.6f}, {-1, 0, 0}},
    {Kind::view, {332.35f, low, -1348.6f}, {-1, 0, 0}},
    {Kind::view, {334.60f, floorY, -1373.1f}, {0, 0, -1}},
    {Kind::view, {342.20f, floorY, -1373.1f}, {0, 0, -1}},
    {Kind::view, {348.60f, floorY, -1373.1f}, {0, 0, -1}},
    {Kind::view, {369.15f, floorY, -1355.2f}, {1, 0, 0}},
    {Kind::view, {332.35f, floorY, -1333.2f}, {-1, 0, 0}},
    {Kind::view, {356.20f, floorY, -1373.1f}, {0, 0, -1}},
    {Kind::view, {366.20f, floorY, -1373.1f}, {0, 0, -1}},
    // Somewhere to stand about.
    {Kind::room, {356.30f, floorY, -1346.2f}, {-1, 0, 0}},
    {Kind::room, {353.40f, floorY, -1354.6f}, {-1, 0, 0}},
    {Kind::room, {349.20f, floorY, -1335.6f}, {0, 0, -1}},
    {Kind::room, {341.80f, low, -1345.9f}, {0, 0, -1}},
    // Where two have room to spar.
    {Kind::ring, {355.40f, floorY, -1350.4f}, {1, 0, 0}},
    {Kind::ring, {354.60f, floorY, -1370.9f}, {1, 0, 0}},
    {Kind::ring, {340.60f, floorY, -1334.0f}, {1, 0, 0}},
    // On the way.
    {Kind::way, {352.00f, floorY, -1343.0f}, {0, 0, 1}},
    {Kind::way, {352.60f, floorY, -1360.5f}, {0, 0, 1}},
    {Kind::way, {343.00f, floorY, -1368.3f}, {0, 0, 1}},
    {Kind::way, {341.70f, floorY, -1359.0f}, {0, 0, 1}},
    {Kind::way, {341.70f, low, -1354.8f}, {0, 0, 1}},
    {Kind::way, {352.90f, floorY, -1367.5f}, {0, 0, 1}},
    {Kind::way, {341.00f, floorY, -1340.0f}, {0, 0, 1}},
};
constexpr unsigned spotCount = static_cast<unsigned>(std::size(spots));

// Questions for the world's rays: from one point to another, what is met first.
struct Ask {
    Vec3 from{}, to{};
    std::uint32_t loose{}; // the things standing about too, not the walls alone
};
struct Reply {
    Vec3 at{};
    std::uint32_t hit{};
};
constexpr unsigned askMost = 8;

struct Guest {
    bool here{};
    int spot = -1, next = -1;   // where he is or goes; the one he holds besides
    Act act{};
    std::uint32_t play{};       // counts each new move
    Vec3 at{}, look{0, 0, 1};
    float left{};               // seconds more of what he does
    int with = -1;              // whom he talks to or spars with
    std::vector<int> route;     // the spots still to go by
    float greeted = 99;
    float gone{};               // seconds till he may be back
};
// Said for the voices: somebody greets the player, two talk.
struct Said {
    int greets = -1;
    int talks = -1, to = -1;
};
class Party {
  public:
    // A visit: who has come, by chance. busy: a bit for each who is out with
    // the player, or his opponent in training.
    void begin(std::uint32_t seed, std::uint32_t busy) {
        *this = {};
        dice_ = seed ? seed : 1;
        on_ = true;
        constexpr unsigned others = static_cast<unsigned>(Who::peter);
        const unsigned many = 1 + roll(others);
        std::array<unsigned, others> order{0, 1, 2, 3, 4};
        for (unsigned i = others - 1; i; --i)
            std::swap(order[i], order[roll(i + 1)]);
        for (unsigned i = 0; i < many; ++i)
            invited_ |= 1u << order[i];
        invited_ |= 1u << others; // Peter, whenever he is not busy
        busy_ = busy;
        for (unsigned i = 0; i < most; ++i)
            if (((invited_ & ~busy) >> i) & 1u)
                arrive(i);
    }
    void end() {
        on_ = false;
        for (auto& g : guest)
            g = {};
    }
    bool on() const {
        return on_;
    }
    std::uint32_t invited() const {
        return invited_;
    }
    // What to ask the world next; answered by reply() with the same count.
    unsigned ask(Ask (&out)[askMost]) {
        if (!on_)
            return 0;
        asking_ = {};
        if (level_ < spotCount) {
            // The floor of a place, or how high the seat is.
            const auto& s = spots[level_];
            out[0] = {s.at + Vec3{0, s.kind == Kind::seat ? 1.3f : 1.1f, 0}, s.at - Vec3{0, .6f, 0}, s.kind == Kind::seat};
            asking_ = {1, level_, 0};
            return 1;
        }
        for (; pair_ < spotCount * spotCount; ++pair_) {
            const unsigned a = pair_ / spotCount, b = pair_ % spotCount;
            if (a >= b)
                continue;
            const Vec3 from = door(a), to = door(b);
            const float far_ = length(flat(to - from));
            if (far_ < .3f || far_ > 9)
                continue;
            const Vec3 side = normalized(Vec3{to.z - from.z, 0, from.x - to.x}) * .24f;
            const Vec3 knee{0, .5f, 0}, chest{0, 1.25f, 0};
            out[0] = {from + side + knee, to + side + knee};
            out[1] = {from - side + knee, to - side + knee};
            out[2] = {from + side + chest, to + side + chest};
            out[3] = {from - side + chest, to - side + chest};
            for (int k = 0; k < 3; ++k) {
                const Vec3 mid = from + (to - from) * (.25f * static_cast<float>(k + 1));
                out[4 + k] = {mid + Vec3{0, 1.2f, 0}, mid - Vec3{0, 1, 0}};
            }
            asking_ = {7, a, b};
            return 7;
        }
        return 0;
    }
    void reply(const Reply* r, unsigned count) {
        if (!on_ || !asking_.count || count != asking_.count)
            return;
        if (asking_.count == 1) {
            const auto& s = spots[asking_.a];
            if (r[0].hit && finite(r[0].at)) {
                const float high = r[0].at.y - s.at.y;
                if (s.kind == Kind::seat) {
                    if (high > .22f && high < .75f)
                        lift_[asking_.a] = high;
                } else if (std::abs(high) < 1.05f)
                    lift_[asking_.a] = high;
                known_[asking_.a] = true;
            }
            ++level_;
        } else {
            const Vec3 from = door(asking_.a), to = door(asking_.b);
            bool clear = known_[asking_.a] && known_[asking_.b];
            for (int k = 0; k < 4; ++k)
                clear = clear && !r[k].hit;
            for (int k = 0; k < 3; ++k) {
                const float level = from.y + (to.y - from.y) * .25f * static_cast<float>(k + 1);
                clear = clear && r[4 + k].hit && std::abs(r[4 + k].at.y - level) < .3f;
            }
            if (clear) {
                open_[asking_.a][asking_.b] = open_[asking_.b][asking_.a] = true;
                ++edges_;
            }
            ++pair_;
        }
        asking_ = {};
    }
    unsigned edges() const {
        return edges_;
    }
    bool surveyed() const {
        return level_ >= spotCount && pair_ >= spotCount * spotCount;
    }
    // One step. training: the player has an opponent here; hero: his feet.
    Said update(float dt, Vec3 hero, std::uint32_t busy, bool training) {
        Said said;
        if (!on_ || !(dt > 0))
            return said;
        dt = std::min(dt, .1f);
        busy_ = busy;
        training_ = training;
        for (unsigned i = 0; i < most; ++i) {
            auto& g = guest[i];
            if ((busy >> i) & 1u) {
                if (g.here)
                    leave(i);
                g.gone = 20;
            } else if (!g.here && ((invited_ >> i) & 1u) && (g.gone -= dt) <= 0)
                arrive(i, hero);
        }
        for (unsigned i = 0; i < most; ++i) {
            auto& g = guest[i];
            if (!g.here)
                continue;
            g.greeted += dt;
            g.left -= dt;
            if (g.act == Act::walk) {
                walk(i, dt);
                continue;
            }
            if (sparring(g.act)) {
                spar(i, dt, training);
                continue;
            }
            settle(i, dt);
            // Whom he talks to went away.
            if (g.with >= 0 && (!guest[g.with].here || guest[g.with].with != static_cast<int>(i))) {
                g.with = -1;
                g.left = std::min(g.left, .5f);
            }
            // The player comes near: a wave, once in a while.
            const float near_ = finite(hero) ? length(flat(hero - g.at)) : 99;
            if (near_ < 2.6f && std::abs(hero.y - g.at.y) < 1.6f && g.greeted > 45 && g.with < 0) {
                g.greeted = 0;
                said.greets = static_cast<int>(i);
                if (!seated(g.act)) {
                    turn_[i] = flat(hero - g.at);
                    begin(i, Act::greet, 3.2f);
                }
            }
            if (g.left <= 0)
                think(i, training, said);
        }
        return said;
    }
    // Where his body stands: of a seat, the place whose middle his hips go to.
    float seatHigh(unsigned who) const {
        const int s = guest[who].spot;
        return s >= 0 ? lift_[s] : .45f;
    }
    std::array<Guest, most> guest{};

  private:
    struct Asking {
        unsigned count{}, a{}, b{};
    };
    static Vec3 flat(Vec3 v) {
        return {v.x, 0, v.z};
    }
    unsigned roll(unsigned sides) {
        dice_ ^= dice_ << 13;
        dice_ ^= dice_ >> 17;
        dice_ ^= dice_ << 5;
        return sides ? (dice_ >> 7) % sides : 0;
    }
    float between(float a, float b) {
        return a + (b - a) * static_cast<float>(roll(1000)) * .001f;
    }
    // Where one stands at a spot: of a seat, before it.
    Vec3 door(unsigned s) const {
        const auto& p = spots[s];
        if (p.kind == Kind::seat)
            return p.at + normalized(p.look) * .8f;
        return p.at + Vec3{0, lift_[s], 0};
    }
    bool taken(int s, int but = -1) const {
        for (unsigned i = 0; i < most; ++i)
            if (static_cast<int>(i) != but && guest[i].here) {
                if (guest[i].spot == s || guest[i].next == s)
                    return true;
                // Nor one another stands on already.
                if (length(flat(spots[s].at - guest[i].at)) < .7f && guest[i].act != Act::walk)
                    return true;
            }
        return false;
    }
    void begin(unsigned i, Act a, float seconds) {
        auto& g = guest[i];
        g.act = a;
        ++g.play;
        g.left = seconds;
    }
    void leave(unsigned i) {
        auto& g = guest[i];
        for (auto& other : guest)
            if (other.with == static_cast<int>(i)) {
                other.with = -1;
                other.left = 0;
            }
        const auto play = g.play;
        g = {};
        g.play = play + 1;
    }
    void arrive(unsigned i, Vec3 hero = {}) {
        // Not into the player's face.
        int at = -1;
        for (int tries = 0; tries < 60 && at < 0; ++tries) {
            const int s = static_cast<int>(roll(spotCount));
            if (spots[s].kind == Kind::way || spots[s].kind == Kind::ring || taken(s) ||
                (hero.y > 0 && length(flat(spots[s].at - hero)) < 5))
                continue;
            at = s;
        }
        if (at < 0) {
            guest[i].gone = 5;
            return;
        }
        auto& g = guest[i];
        const auto play = g.play;
        g = {};
        g.play = play;
        g.here = true;
        g.spot = at;
        g.at = spots[at].at;
        g.look = normalized(spots[at].look);
        alone(i, true);
        g.left = between(6, 25);
    }
    // Something for one alone, where he is.
    void alone(unsigned i, bool fresh = false) {
        auto& g = guest[i];
        const auto kind = g.spot >= 0 ? spots[g.spot].kind : Kind::room;
        static constexpr Act sits[] = {Act::sit, Act::sitPhone, Act::sitCoffee, Act::sitRead, Act::sitPhone, Act::sit};
        static constexpr Act views[] = {Act::lookOut, Act::lookOut, Act::photo, Act::coffee, Act::call, Act::lookOut};
        static constexpr Act rooms[] = {Act::text, Act::coffee, Act::call, Act::stand, Act::text};
        Act a = g.act;
        for (int tries = 0; tries < 8 && (a == g.act || tries == 0 || fresh); ++tries) {
            a = kind == Kind::seat ? sits[roll(6)] : kind == Kind::view ? views[roll(6)] : rooms[roll(5)];
            fresh = false;
        }
        if (g.spot >= 0)
            turn_[i] = spots[g.spot].look;
        begin(i, a, between(16, 45));
    }
    // To his place: onto the seat, turned the way it looks.
    void settle(unsigned i, float dt) {
        auto& g = guest[i];
        bool shared = false; // two who met here keep their distance
        for (unsigned k = 0; k < most; ++k)
            shared = shared || (k != i && guest[k].here && guest[k].spot == g.spot && guest[k].act != Act::walk);
        if (g.spot >= 0 && g.with < 0 && !shared) {
            const Vec3 to = spots[g.spot].kind == Kind::seat ? spots[g.spot].at : door(static_cast<unsigned>(g.spot));
            g.at += (to - g.at) * std::min(1.f, dt * 5);
        } else if (g.spot >= 0 && spots[g.spot].kind == Kind::seat)
            g.at += (spots[g.spot].at - g.at) * std::min(1.f, dt * 5);
        face(g, seated(g.act) && g.spot >= 0 ? spots[g.spot].look : turn_[i], dt);
    }
    static void face(Guest& g, Vec3 way, float dt) {
        way = flat(way);
        if (length(way) < .01f)
            return;
        way = normalized(way);
        Vec3 f = g.look + (way - g.look) * std::min(1.f, dt * 6);
        if (length(flat(f)) < .1f)
            f = {way.z, 0, -way.x};
        g.look = normalized(flat(f));
    }
    // The way there by open legs, the fewest metres; empty: none known.
    std::vector<int> way(int from, int to) const {
        if (from < 0 || to < 0 || from == to)
            return {};
        std::array<float, spotCount> far_{};
        std::array<int, spotCount> before{};
        std::array<bool, spotCount> done{};
        far_.fill(1e9f);
        before.fill(-1);
        far_[from] = 0;
        for (unsigned n = 0; n < spotCount; ++n) {
            int at = -1;
            for (unsigned s = 0; s < spotCount; ++s)
                if (!done[s] && far_[s] < 1e8f && (at < 0 || far_[s] < far_[at]))
                    at = static_cast<int>(s);
            if (at < 0 || at == to)
                break;
            done[at] = true;
            for (unsigned s = 0; s < spotCount; ++s)
                if (open_[at][s]) {
                    const float leg = far_[at] + length(door(s) - door(static_cast<unsigned>(at)));
                    if (leg < far_[s]) {
                        far_[s] = leg;
                        before[s] = at;
                    }
                }
        }
        std::vector<int> out;
        if (far_[to] > 40)
            return out;
        for (int s = to; s != from && s >= 0; s = before[s])
            out.insert(out.begin(), s);
        return out;
    }
    bool go(unsigned i, int to) {
        auto& g = guest[i];
        auto found = way(g.spot, to);
        if (found.empty())
            return false;
        g.route = std::move(found);
        g.next = to;
        begin(i, Act::walk, 60);
        return true;
    }
    void walk(unsigned i, float dt) {
        auto& g = guest[i];
        if (g.route.empty() || g.left <= 0) {
            // There. (Late: at once.)
            if (g.next >= 0)
                g.spot = g.next;
            g.next = -1;
            g.route.clear();
            arrived(i);
            return;
        }
        const Vec3 to = door(static_cast<unsigned>(g.route.front())) + aside_[i] * (g.route.size() == 1 ? 1.f : 0.f);
        const Vec3 off = to - g.at;
        const float far_ = length(flat(off)), step = pace * dt;
        face(g, off, dt);
        if (far_ <= step) {
            g.at = to;
            g.spot = g.route.front();
            g.route.erase(g.route.begin());
        } else
            g.at += off * (step / far_);
    }
    void arrived(unsigned i) {
        auto& g = guest[i];
        aside_[i] = {};
        if (g.with >= 0) {
            auto& o = guest[g.with];
            if (o.here && o.with == static_cast<int>(i)) {
                if (fights_[i] && fights_[g.with] && !training_) {
                    turn_[i] = o.at - g.at;
                    begin(i, Act::guard, 60);
                    return;
                }
                together(i, static_cast<unsigned>(g.with));
                return;
            }
            g.with = -1;
        }
        alone(i);
    }
    void together(unsigned i, unsigned k) {
        auto &a = guest[i], &b = guest[k];
        const float long_ = between(20, 40);
        const bool both = a.spot >= 0 && b.spot >= 0 && spots[a.spot].kind == Kind::seat && spots[b.spot].kind == Kind::seat;
        turn_[i] = b.at - a.at;
        turn_[k] = a.at - b.at;
        if (both) {
            // The one with the other at his left hand turns to the left.
            const Vec3 left = {spots[a.spot].look.z, 0, -spots[a.spot].look.x};
            const bool leftward = dot(b.at - a.at, left) > 0;
            begin(i, leftward ? Act::sitTalkL : Act::sitTalkR, long_);
            begin(k, leftward ? Act::sitTalkR : Act::sitTalkL, long_);
        } else {
            begin(i, Act::talk, long_);
            begin(k, seated(b.act) ? Act::sit : Act::talk, long_);
        }
        a.with = static_cast<int>(k);
        b.with = static_cast<int>(i);
    }
    // What next: stay and do something else, go elsewhere, go to somebody.
    void think(unsigned i, bool training, Said& said) {
        auto& g = guest[i];
        if (g.with >= 0) {
            auto& o = guest[g.with];
            if (o.act == Act::walk) { // he is still on his way here
                g.left = 1;
                return;
            }
            o.with = -1;
            o.left = std::min(o.left, 1.5f);
            g.with = -1;
        }
        const unsigned chance = roll(100);
        // Two of the Spider-Men: a bout.
        if (chance < 26 && spidey(i) && !training)
            for (unsigned n = 0, k = roll(3); n < 3; ++n, k = (k + 1) % 3)
                if (k != i && free(k) && bout(i, k))
                    return;
        if (chance < 62)
            for (unsigned n = 0, k = roll(most); n < most; ++n, k = (k + 1) % most)
                if (k != i && free(k) && visit(i, k)) {
                    said.talks = static_cast<int>(i);
                    said.to = static_cast<int>(k);
                    return;
                }
        if (chance < 88)
            for (int tries = 0; tries < 14; ++tries) {
                const int s = static_cast<int>(roll(spotCount));
                if (spots[s].kind != Kind::way && spots[s].kind != Kind::ring && !taken(s, static_cast<int>(i)) &&
                    go(i, s))
                    return;
            }
        alone(i);
    }
    bool free(unsigned k) const {
        const auto& o = guest[k];
        return o.here && o.with < 0 && o.act != Act::walk && !sparring(o.act) && o.act != Act::greet;
    }
    bool visit(unsigned i, unsigned k) {
        auto &g = guest[i], &o = guest[k];
        if (o.spot < 0)
            return false;
        const auto& his = spots[o.spot];
        if (his.kind == Kind::seat) {
            if (his.with < 0 || (his.with != g.spot && taken(his.with, static_cast<int>(i))))
                return false;
            if (his.with == g.spot) { // beside him already
                together(i, k);
                return true;
            }
            if (!go(i, his.with))
                return false;
        } else {
            if (!go(i, o.spot))
                return false;
            // Up to him, not into him: on the side he comes from.
            Vec3 from = flat(g.at - o.at);
            if (g.route.size() > 1)
                from = flat(door(static_cast<unsigned>(g.route[g.route.size() - 2])) - o.at);
            aside_[i] = normalized(length(from) > .1f ? from : Vec3{1, 0, 0}) * 1.15f;
        }
        fights_[i] = fights_[k] = false;
        g.with = static_cast<int>(k);
        o.with = static_cast<int>(i);
        o.left = std::max(o.left, 12.f);
        return true;
    }
    bool bout(unsigned i, unsigned k) {
        for (unsigned s = 0; s < spotCount; ++s) {
            if (spots[s].kind != Kind::ring || taken(static_cast<int>(s)))
                continue;
            if (way(guest[i].spot, static_cast<int>(s)).empty() || way(guest[k].spot, static_cast<int>(s)).empty())
                continue;
            go(i, static_cast<int>(s));
            go(k, static_cast<int>(s));
            aside_[i] = normalized(spots[s].look) * (apart * .5f);
            aside_[k] = aside_[i] * -1.f;
            guest[i].with = static_cast<int>(k);
            guest[k].with = static_cast<int>(i);
            fights_[i] = fights_[k] = true;
            leads_ = i;
            beat_ = 0;
            rest_ = 1.2f;
            bout_ = between(25, 45);
            return true;
        }
        return false;
    }
    // Plain punches, one at a time, and the other slips them or takes them.
    void spar(unsigned i, float dt, bool training) {
        auto& g = guest[i];
        if (g.with < 0 || !guest[g.with].here || guest[g.with].with != static_cast<int>(i)) {
            g.with = -1;
            alone(i);
            return;
        }
        const unsigned k = static_cast<unsigned>(g.with);
        auto& o = guest[k];
        turn_[i] = o.at - g.at;
        face(g, turn_[i], dt);
        // The player's training here ends theirs, the one still coming too.
        if (training) {
            fights_[i] = fights_[k] = false;
            g.with = o.with = -1;
            alone(i);
            g.left = 2;
            return;
        }
        if (!sparring(o.act))
            return; // on his way still
        if (i != std::min(i, k))
            return; // one of them keeps the time for both
        bout_ -= dt;
        if (training || bout_ <= 0) {
            together(i, k); // well fought
            if (training)
                g.left = o.left = 2;
            return;
        }
        rest_ -= dt;
        if (rest_ > 0)
            return;
        const unsigned lead = leads_, other = lead == i ? k : i;
        switch (beat_) {
        case 0:
            begin(lead, static_cast<Act>(static_cast<unsigned>(Act::punch1) + roll(3)), 2);
            slips_ = roll(100) < 60;
            rest_ = slips_ ? .12f : .3f;
            beat_ = 1;
            break;
        case 1:
            begin(other, slips_ ? Act::dodge : Act::flinch, 2);
            rest_ = .75f;
            beat_ = 2;
            break;
        default:
            begin(lead, Act::guard, 2);
            begin(other, Act::guard, 2);
            if (roll(100) < 60)
                leads_ = other;
            rest_ = between(.35f, 1.3f);
            beat_ = 0;
        }
    }

    static constexpr float pace = 1.25f, apart = 1.35f;
    std::uint32_t dice_ = 1, invited_{}, busy_{};
    bool on_{};
    unsigned level_{}, pair_{}, edges_{};
    Asking asking_{};
    std::array<float, spotCount> lift_ = [] {
        std::array<float, spotCount> l{};
        for (unsigned s = 0; s < spotCount; ++s)
            l[s] = spots[s].kind == Kind::seat ? spots[s].high : 0.f;
        return l;
    }();
    std::array<bool, spotCount> known_{};
    std::array<std::array<bool, spotCount>, spotCount> open_{};
    std::array<Vec3, most> turn_{}, aside_{};
    unsigned leads_{}, beat_{};
    float rest_{}, bout_{};
    bool slips_{};
    std::array<bool, most> fights_{};
    bool training_{};
};
} // namespace spidy::guests
