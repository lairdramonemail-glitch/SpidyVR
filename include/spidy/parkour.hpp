#pragma once
#include "swing.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

// Parkour by the hands (the player, December 22: "parkour is already is the
// game can we add something for vr make parkour possible and fluid").
//
//  - VAULT: running (or pushing the stick) at a rail, a hood, a low wall, a
//    palm set on its top and pushed down, or gripping it: over it, no slower.
//  - PULL UP: a grip on an edge at his head or over it holds him there; the
//    arm pulled down brings him up, and over it once his chest is there.
//  - WALL KICK: in the air beside a wall, A, or a palm shoved at it: off it.
//
// Engine independent: it says what the body's velocity is while a move lasts
// (Swing::parkour). Feet are a metre under the body's middle, as everywhere.
namespace spidy::parkour {
constexpr float feetUnder = 1;
struct Config {
    float palmOver = .16f, palmUnder = .28f; // from the top's surface to the palm
    float vaultLeast = .45f, vaultMost = 1.5f, reachUp = 2.7f; // the top over his feet
    float far = 1.15f;                       // the top from the body's middle, across
    float running = 1.8f, pushed = .55f;     // toward it: m/s, or the stick
    float press = .4f, grip = .65f;          // the palm's way down, m/s; the grip
    float vaultSpeed = 5, topSpeed = 14, rise = 6.4f, over = 2.3f;
    float pullSpeed = .55f, pullLength = .16f, topOut = 1.1f, onto = 3;
    float kickReach = 1.05f, kickOut = 5.5f, kickUp = 6.4f, shove = 1.5f, palmWall = .2f;
    float rest = .35f; // between two moves
};
enum class Move { none, vault, pullUp, kick };
struct Hand {
    bool usable{}; // tracked, and no web or person in it
    Vec3 palm{};   // world
    Vec3 rate{};   // its own motion against his head, world axes, m/s
    float grip{};
};
struct Look {
    Vec3 position{}, velocity{}, move{};
    bool grounded{}, onWall{}, webbed{}, jump{};
    std::array<Hand, 2> hands{};
};
struct Result {
    Move began{};
    int hand = -1;
    unsigned owned{};       // the hands' grips that are the edge's: no web from them
    std::optional<Vec3> go; // the body's velocity now; none: his own
    bool launch{};          // off the ground, this once, at `go`
};
class Parkour {
  public:
    explicit Parkour(Config c = {}) : config_(c) {}
    bool hanging() const {
        return holding_[0] || holding_[1];
    }
    bool going() const {
        return left_ > 0;
    }
    unsigned count(Move m) const {
        return counts_[static_cast<int>(m)];
    }
    void stop() {
        left_ = 0;
        holding_ = {};
        mine_ = {};
    }
    // Whether a grip squeezed now, or held since, is an edge's: no web, no grab.
    // Standing at a table he takes what lies on it instead.
    bool takes(unsigned i, const Look& look, const WorldQueries& world) const {
        const auto& h = look.hands[i & 1];
        if (!h.usable || !finite(h.palm) || !finite(look.position) || !(h.grip > .35f))
            return false;
        return mine_[i & 1] || (h.grip > config_.grip && !gripped_[i & 1] && offered(look, top(look.position, h.palm, world)));
    }
    Result update(float dt, const Look& look, const WorldQueries& world) {
        Result r;
        rest_ = std::max(0.f, rest_ - dt);
        const bool jumped = look.jump && !jumpBefore_;
        jumpBefore_ = look.jump;
        if (!(dt > 0) || dt > .1f || !finite(look.position) || !finite(look.velocity)) {
            stop();
            return r;
        }
        const float feet = look.position.y - feetUnder;
        std::array<std::optional<Vec3>, 2> tops;
        for (unsigned i = 0; i < 2; ++i) {
            const auto& h = look.hands[i];
            const bool fresh = h.grip > config_.grip && !gripped_[i];
            gripped_[i] = h.grip > (gripped_[i] ? .35f : config_.grip);
            if (!h.usable || !finite(h.palm) || !finite(h.rate)) {
                holding_[i] = mine_[i] = false;
                pulled_[i] = 0;
                continue;
            }
            tops[i] = top(look.position, h.palm, world);
            if (holding_[i] && (!gripped_[i] || length(h.palm - at_[i]) > 1.2f))
                holding_[i] = false;
            // An edge at his chest or over it, taken in the hand.
            if (!holding_[i] && fresh && tops[i] && left_ <= 0 && tops[i]->y - feet > (look.grounded ? config_.vaultMost : config_.vaultLeast) &&
                tops[i]->y - feet < config_.reachUp) {
                holding_[i] = true;
                at_[i] = h.palm;
                edge_[i] = *tops[i];
                pulled_[i] = 0;
                r.hand = static_cast<int>(i);
            }
            pulled_[i] = holding_[i] && h.rate.y < 0 ? pulled_[i] - h.rate.y * dt : holding_[i] ? pulled_[i] : 0;
            mine_[i] = gripped_[i] && (mine_[i] || holding_[i] || (fresh && offered(look, tops[i])));
            if (mine_[i])
                r.owned |= 1u << i;
        }
        if (left_ > 0)
            return carryOn(dt, look, r);
        // Hung from an edge: the body goes where the arm takes it.
        if (hanging()) {
            Vec3 go{};
            float hands{}, fastest{}, longest{}, edge = -1e9f;
            unsigned by{};
            for (unsigned i = 0; i < 2; ++i)
                if (holding_[i]) {
                    go += limited(look.hands[i].rate * -1.f, 4) + limited((at_[i] - look.hands[i].palm) * 4, 1);
                    hands += 1;
                    fastest = std::max(fastest, -look.hands[i].rate.y);
                    longest = std::max(longest, pulled_[i]);
                    if (edge_[i].y > edge)
                        edge = edge_[i].y, by = i;
                }
            go = go / hands;
            const bool pulls = fastest >= config_.pullSpeed && longest >= config_.pullLength;
            const float high = edge - feet;
            if (pulls && (high <= config_.topOut || (fastest > 1.5f && longest > .28f) || look.grounded)) {
                Vec3 way = across(edge_[by] - look.position);
                if (length(way) < .05f)
                    way = across(look.move);
                begin(Move::pullUp, look, edge_[by], length(way) > .05f ? normalized(way) : Vec3{0, 0, -1}, config_.onto, r, by);
                return carryOn(dt, look, r);
            }
            if (!look.grounded)
                r.go = go;
            return r;
        }
        if (rest_ > 0 || look.onWall)
            return r;
        for (unsigned i = 0; i < 2; ++i) {
            if (!tops[i])
                continue;
            const float high = tops[i]->y - feet;
            Vec3 way = across(*tops[i] - look.position);
            if (high < (look.grounded ? config_.vaultLeast : .05f) || high > config_.vaultMost || length(way) < .08f)
                continue;
            way = normalized(way);
            const Vec3 run = across(look.velocity), stick = across(look.move);
            const float speed = dot(run, way);
            const bool toward = speed > config_.running || dot(stick, way) > config_.pushed;
            const bool pressed = -look.hands[i].rate.y > config_.press || look.hands[i].grip > config_.grip;
            if (!toward || !pressed)
                continue;
            // On the way he runs, if that is over it.
            if (length(run) > config_.running && dot(normalized(run), way) > .5f)
                way = normalized(run);
            begin(Move::vault, look, *tops[i], way, std::clamp(std::max(speed, length(run)), config_.vaultSpeed, config_.topSpeed), r, i);
            return carryOn(dt, look, r);
        }
        if (look.grounded || look.webbed)
            return r;
        int by = -1;
        std::optional<Vec3> wall;
        for (unsigned i = 0; i < 2 && !wall; ++i) {
            const auto& h = look.hands[i];
            Vec3 way = across(h.palm - look.position);
            if (!h.usable || !finite(h.palm) || h.grip > .35f || length(way) < .15f)
                continue;
            const float out = length(way);
            way = way / out;
            if (dot(h.rate, way) < config_.shove)
                continue;
            const auto hit = world.bodyRaycast({look.position.x, h.palm.y, look.position.z}, way, out + config_.palmWall);
            if (hit && std::abs(normalized(hit->normal).y) < .5f)
                wall = normalized(hit->normal), by = static_cast<int>(i);
        }
        if (!wall && jumped) {
            float nearest = config_.kickReach;
            for (int k = 0; k < 8; ++k) {
                const float a = static_cast<float>(k) * .7853982f;
                const Vec3 way{std::cos(a), 0, std::sin(a)};
                const auto hit = world.bodyRaycast(look.position, way, nearest);
                if (!hit || !finite(hit->normal) || std::abs(normalized(hit->normal).y) > .5f)
                    continue;
                const float off = length(hit->point - look.position);
                if (off <= nearest)
                    nearest = off, wall = normalized(hit->normal);
            }
        }
        if (wall) {
            const Vec3 n = normalized(across(*wall));
            Vec3 along = across(look.velocity);
            along = along - n * dot(along, n);
            const Vec3 stick = limited(across(look.move), 1);
            along += (stick - n * dot(stick, n)) * 2.5f;
            r.go = limited(along, config_.topSpeed) + n * config_.kickOut + Vec3{0, std::max(config_.kickUp, look.velocity.y), 0};
            r.began = Move::kick;
            r.hand = by;
            rest_ = config_.rest;
            ++counts_[static_cast<int>(Move::kick)];
        }
        return r;
    }

  private:
    static Vec3 across(Vec3 v) {
        return finite(v) ? Vec3{v.x, 0, v.z} : Vec3{};
    }
    bool offered(const Look& look, const std::optional<Vec3>& edge) const {
        if (!edge)
            return false;
        const float high = edge->y - (look.position.y - feetUnder);
        if (high > config_.reachUp || high < config_.vaultLeast)
            return false;
        const Vec3 way = across(*edge - look.position);
        return high > config_.vaultMost || !look.grounded ||
               (length(way) > .05f && (dot(across(look.velocity), normalized(way)) > 1 || dot(across(look.move), normalized(way)) > .3f));
    }
    // The top of what the palm is at: a surface to stand on just under it, or
    // over the lip its fingers are at.
    std::optional<Vec3> top(Vec3 body, Vec3 palm, const WorldQueries& world) const {
        const Vec3 out = across(palm - body);
        if (length(out) < .05f || length(out) > config_.far)
            return {};
        const Vec3 way = normalized(out);
        for (const float on : {0.f, .14f}) {
            const Vec3 from = palm + way * on + Vec3{0, config_.palmUnder + .05f, 0};
            const auto hit = world.bodyRaycast(from, {0, -1, 0}, config_.palmUnder + .05f + config_.palmOver);
            if (!hit || !finite(hit->point) || !finite(hit->normal) || normalized(hit->normal).y < .7f)
                continue;
            // Room on it for him to go over.
            if (world.bodyRaycast(hit->point + Vec3{0, .06f, 0}, {0, 1, 0}, .9f))
                continue;
            return hit->point;
        }
        return {};
    }
    void begin(Move m, const Look& look, Vec3 edge, Vec3 way, float speed, Result& r, unsigned hand) {
        top_ = edge;
        way_ = way;
        speed_ = speed;
        left_ = 1.1f;
        holding_ = {};
        r.began = m;
        r.hand = static_cast<int>(hand);
        r.launch = look.grounded;
        ++counts_[static_cast<int>(m)];
    }
    // Up until his feet are over it, no nearer than his own width; then on.
    Result& carryOn(float dt, const Look& look, Result& r) {
        left_ -= dt;
        const float up = top_.y + .08f - (look.position.y - feetUnder);
        if (up > 0 && left_ > 0) {
            const float gap = std::max(0.f, dot(across(top_ - look.position), way_) - .5f);
            r.go = way_ * std::min(speed_, gap * config_.rise / std::max(up, .05f)) + Vec3{0, config_.rise, 0};
            return r;
        }
        if (left_ > 0)
            r.go = way_ * speed_ + Vec3{0, config_.over, 0};
        left_ = 0;
        rest_ = config_.rest;
        return r;
    }
    Config config_;
    std::array<bool, 2> gripped_{}, holding_{}, mine_{};
    std::array<Vec3, 2> at_{}, edge_{};
    std::array<float, 2> pulled_{};
    Vec3 top_{}, way_{};
    float speed_{}, left_{}, rest_{};
    bool jumpBefore_{};
    unsigned counts_[4]{};
};
} // namespace spidy::parkour
