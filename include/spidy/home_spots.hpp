#pragma once
#include "math.hpp"
#include <algorithm>
#include <cstdint>

// Peter's penthouse (game_extras.hpp): the places in it where Y does something
// (the player, December 22: "the bed gives an option to change time of day,
// there should be a closet option to change suits, a save game option
// somewhere in the penthouse", and "press y when in the elevator to return to
// the city"). Where they are is read off the apartment's own art: the lift's
// car, the wall between the bed's two nightstands, the dresser beside it, and
// the study's table with the blueprints on it. World metres.
//
// Engine independent (tests/core_tests.cpp).
namespace spidy::home_spots {
enum class Spot : std::uint8_t { none, elevator, bed, closet, save };
struct Place {
    Spot spot{};
    Vec3 at{};       // on the floor
    float within{};  // how near he stands to it, metres along the floor
    const char* name{};
    const char* does{};
};
inline constexpr float floorY = 221.75f;
inline constexpr Place places[] = {
    {Spot::elevator, {349.2f, floorY, -1330.0f}, 1.5f, "ELEVATOR", "PRESS Y: BACK TO THE CITY"},
    {Spot::bed, {339.0f, floorY, -1361.6f}, 2.1f, "BED", "PRESS Y: CHANGE TIME OF DAY"},
    {Spot::closet, {347.5f, floorY, -1361.0f}, 1.6f, "CLOSET", "PRESS Y: NEXT SUIT"},
    {Spot::save, {360.9f, floorY, -1346.4f}, 1.8f, "DESK", "PRESS Y: SAVE GAME"},
};
// The one he stands at: the nearest he is within of, on that floor.
inline Spot at(Vec3 feetOrChest) {
    Spot best = Spot::none;
    float nearest = 1e9f;
    if (!finite(feetOrChest) || feetOrChest.y < floorY - 1 || feetOrChest.y > floorY + 3)
        return best;
    for (const auto& p : places) {
        const float away = length(Vec3{feetOrChest.x - p.at.x, 0, feetOrChest.z - p.at.z});
        if (away <= p.within && away < nearest) {
            nearest = away;
            best = p.spot;
        }
    }
    return best;
}
// A press of Y at a spot: once, and the game sees nothing of that press until
// it is let go of.
class Press {
  public:
    // held: Y now. The spot to act on, or none.
    Spot update(Spot spot, bool held) {
        const bool pressed = held && !held_;
        held_ = held;
        if (!held)
            taken_ = false;
        if (!pressed || spot == Spot::none)
            return Spot::none;
        taken_ = true;
        return spot;
    }
    bool taken() const {
        return taken_;
    }

  private:
    bool held_ = true, taken_{};
};
// Off the balcony (the player, December 22: "once the player jumps off the
// building it automatically activates the back to city option"): he is under
// the apartment's floor. On a web of his own he is let swing first, unless he
// is far down. Asked again each second while he still falls there.
class Leap {
  public:
    // chest: where he is; webbed: a web carries him. True: take him to the city.
    bool update(bool home, Vec3 chest, bool webbed, float seconds) {
        wait_ = std::max(0.f, wait_ - seconds);
        const float under = finite(chest) ? floorY - chest.y : 0;
        if (!home || under < drop || (webbed && under < deep)) {
            below_ = 0;
            return false;
        }
        below_ += seconds;
        if (below_ < settle || wait_ > 0)
            return false;
        wait_ = 1;
        return true;
    }

  private:
    static constexpr float drop = 2, deep = 15, settle = .12f;
    float below_{}, wait_{};
};
// The lighting modes in the game's order (LightingModeGame); the bed goes
// through all but the blackout, which is a mission's.
inline constexpr const char* modes[] = {"DAY", "NIGHT", "SUNSET", "OVERCAST", "BLACKOUT", "RAINY NIGHT", "RAIN"};
constexpr int nextMode(int now) {
    // Day, sunset, night, then the weather.
    constexpr int order[] = {0, 2, 1, 3, 6, 5};
    for (int i = 0; i < 6; ++i)
        if (order[i] == now)
            return order[(i + 1) % 6];
    return 0;
}
} // namespace spidy::home_spots
