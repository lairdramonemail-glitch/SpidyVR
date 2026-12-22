#pragma once
#include "swing.hpp"
#include <cstdint>

// Off a perch by the stick, and onto one only when he means to (the player,
// December 22: "the auto perch something makes movement difficult I feel stuck
// unless I jump").
//
// The game's perch (HeroStatePerchIdle) has no way out but a jump, a hop or a
// zip: its own check of what to do next never asks for the walk. Spidy asks it
// there, of the same HeroTransitionManager and as the game's zip onto a ledge
// does once it is there. And on foot the game takes him from the ground onto a
// perch or a beam at a press (kBeamAttach): not while his stick walks him.
namespace spidy::game_perch {
struct Config {
    float push = .35f, held = .12f;    // the stick, and for how long
    float leap = .95f, leapHeld = .3f; // out over the drop: all the way, and longer
    float walks = .3f;                 // walking: no perch from the ground
};
// When the stick takes him off his perch.
class Leave {
  public:
    explicit Leave(Config c = {}) : config_(c) {}
    // perched: he is on one now. stick: its tilt. floor: something to walk on
    // that way.
    bool update(float dt, bool perched, float stick, bool floor) {
        if (!perched || !(stick >= config_.push)) {
            held_ = full_ = 0;
            return false;
        }
        held_ += dt;
        full_ = stick >= config_.leap ? full_ + dt : 0;
        return floor ? held_ >= config_.held : full_ >= config_.leapHeld;
    }

  private:
    Config config_;
    float held_{}, full_{};
};
// Whether there is something to walk on that way from a perch at `feet`: a
// roof, a step down, not the street far under it.
inline bool floorAhead(const WorldQueries& world, Vec3 feet, Vec3 way) {
    way.y = 0;
    if (!finite(feet) || !finite(way) || length(way) < .1f)
        return false;
    way = normalized(way);
    for (const float far : {.55f, .95f}) {
        const auto hit = world.bodyRaycast(feet + way * far + Vec3{0, .9f, 0}, {0, -1, 0}, 2.3f);
        if (hit && finite(hit->normal) && normalized(hit->normal).y > .6f)
            return true;
    }
    return false;
}
uint32_t start(uintptr_t base);
void stop();
bool perched();
// The latest stick, and whether it takes him off now.
void stick(float tilt, bool leaves);
struct Counts {
    uint32_t left{}, refused{};
};
Counts counts();
} // namespace spidy::game_perch
