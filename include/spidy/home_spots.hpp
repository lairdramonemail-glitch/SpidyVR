#pragma once
#include "foes.hpp"
#include "math.hpp"
#include <algorithm>
#include <cstdint>
#include <iterator>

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
// elevator: the way back to the city, whatever it looks like there. mask: the
// shirt or the suit. fight: the place's own; the rest: that villain alone.
// train: one of the other two Spider-Men to fight (rival.hpp).
enum class Spot : std::uint8_t { none, elevator, bed, closet, save, mask, fight, shocker, scorpion, rhino, taskmaster, train };
inline constexpr const char* trains = "PRESS Y: TOBEY, THEN ANDREW, THEN STOP",
    *trainsBoth = "PRESS Y: TOBEY, ANDREW, BOTH, THEN STOP";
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
    {Spot::train, {352.0f, floorY, -1348.0f}, 1.8f, "TRAINING", trains},
};
// The other places (the player, December 22: "more places to go to like feast
// maybe king pin tower etc they all have options to do something"): the
// story's own rooms, at the checkpoints its missions put him at. Each spot
// stands where a checkpoint is, or where the room's art says.
struct Venue {
    const char* name{};      // on the phone
    const char* note{};
    int first{}, last{};     // its regions, by their index in the level
    std::uint32_t in{}, out{}; // checkpoints, by the CRC of their names
    const Place* spots{};
    unsigned count{};
    const foes::Fight* fight{};
};
inline constexpr Place shelterSpots[] = {
    {Spot::elevator, {733.0f, 0, 1111.5f}, 1.8f, "WAY OUT", "PRESS Y: BACK TO THE CITY"},
    {Spot::save, {666.2f, 4, 1112.0f}, 1.8f, "OFFICE", "PRESS Y: SAVE GAME"},
    {Spot::bed, {685.0f, 0, 1121.3f}, 2, "DINING ROOM", "PRESS Y: CHANGE TIME OF DAY"},
    {Spot::closet, {727.6f, 0, 1106.0f}, 1.8f, "DONATED CLOTHES", "PRESS Y: NEXT SUIT"},
};
inline constexpr Place fiskSpots[] = {
    {Spot::elevator, {-553.6f, 170, -611.0f}, 1.8f, "ELEVATOR", "PRESS Y: BACK TO THE CITY"},
    {Spot::fight, {-585.5f, 170, -643.5f}, 2.5f, "FISK'S OFFICE", "PRESS Y: FIGHT FISK AND HIS MEN"},
};
inline constexpr Place peterSpots[] = {
    {Spot::closet, {1310.0f, 44.9f, 1229.5f}, 1.1f, "LAUNDRY", "PRESS Y: NEXT SUIT"},
    {Spot::elevator, {1309.7f, 44.9f, 1233.6f}, 1.4f, "STAIRS", "PRESS Y: BACK TO THE CITY"},
    {Spot::bed, {1309.7f, 44.9f, 1226.4f}, 1.1f, "HOME", "PRESS Y: CHANGE TIME OF DAY"},
    {Spot::save, {1309.6f, 44.9f, 1221.4f}, 1.6f, "DESK", "PRESS Y: SAVE GAME"},
};
inline constexpr Place mjSpots[] = {
    {Spot::elevator, {111.2f, 25, 1383.2f}, 1.1f, "DOOR", "PRESS Y: BACK TO THE CITY"},
    {Spot::bed, {107.4f, 25, 1382.6f}, 1.1f, "WINDOW", "PRESS Y: CHANGE TIME OF DAY"},
    {Spot::mask, {109.6f, 25, 1379.8f}, 1.2f, "COAT RACK", "PRESS Y: PETER OR SPIDER-MAN"},
};
inline constexpr Place labSpots[] = {
    {Spot::elevator, {454.1f, -15, 794.3f}, 1.8f, "WAY OUT", "PRESS Y: BACK TO THE CITY"},
    {Spot::closet, {453.0f, -15, 772.6f}, 1.8f, "WORKBENCH", "PRESS Y: NEXT SUIT"},
    {Spot::bed, {446.0f, -15, 772.5f}, 1.6f, "COFFEE", "PRESS Y: CHANGE TIME OF DAY"},
    {Spot::save, {463.0f, -15, 765.7f}, 1.8f, "PETER'S ROOM", "PRESS Y: SAVE GAME"},
};
inline constexpr Place raftSpots[] = {
    {Spot::elevator, {1414.6f, 39, -1155.6f}, 2, "WAY OUT", "PRESS Y: BACK TO THE CITY"},
    {Spot::shocker, {1384.9f, 39, -1185.4f}, 2.5f, "SHOCKER'S CELL", "PRESS Y: FIGHT HIM"},
    {Spot::rhino, {1352.3f, 45, -1217.8f}, 2.5f, "RHINO'S CELL", "PRESS Y: FIGHT HIM"},
    {Spot::scorpion, {1327.5f, 45, -1288.0f}, 2.5f, "SCORPION'S CELL", "PRESS Y: FIGHT HIM"},
    {Spot::taskmaster, {1344.7f, 45, -1321.0f}, 2.5f, "TASKMASTER'S CELL", "PRESS Y: FIGHT HIM"},
};
inline constexpr Place barSpots[] = {
    {Spot::fight, {5.1f, .5f, 8.0f}, 2.5f, "THE BAR", "PRESS Y: START A BAR FIGHT"},
};
inline constexpr Place stationSpots[] = {
    {Spot::elevator, {382.5f, -4, 12.0f}, 2, "WAY OUT", "PRESS Y: BACK TO THE CITY"},
    {Spot::fight, {384.7f, -4, 42.1f}, 2.5f, "MAIN HALL", "PRESS Y: FIGHT THE DEMONS"},
    {Spot::train, {384.7f, -4, 27.0f}, 2.2f, "TRAINING", trainsBoth},
};
// Mister Negative's own world, where the story has Spider-Man fight him: the
// steps of City Hall, black and white (the player, December 22: "places from
// the story that seem like a simulation"). Its checkpoint is the fight's.
inline constexpr Place negativeSpots[] = {
    {Spot::train, {183.9f, .9f, 2252.4f}, 2.5f, "TRAINING", trainsBoth},
    {Spot::elevator, {183.9f, .9f, 2262.4f}, 2.2f, "WAY OUT", "PRESS Y: BACK TO THE CITY"},
};
constexpr int cityRegions = 740, levelRegions = 1843;
inline constexpr Venue venues[] = {
    {"PENTHOUSE", "NORMAN'S OLD PLACE", 766, 768, 0x4701a16e, 0x857c3cd6, places, 5},
    {"F.E.A.S.T.", "AUNT MAY'S SHELTER", 746, 747, 0xb6abb012, 0x4c40b524, shelterSpots, 4},
    {"FISK TOWER", "KINGPIN'S OFFICE", 851, 855, 0xeb0968aa, 0x4701e773, fiskSpots, 2, &foes::fiskFight},
    {"PETER'S APARTMENT", "RENT IS DUE", 896, 898, 0x0d80eaa3, 0xe5218641, peterSpots, 4},
    {"MJ'S APARTMENT", "DROP IN", 776, 777, 0xa9240397, 0x6962c6b6, mjSpots, 3},
    {"OTTO'S LAB", "OCTAVIUS INDUSTRIES", 752, 753, 0x7f84dc40, 0x339756e1, labSpots, 4},
    {"THE RAFT", "PICK A VILLAIN", 790, 791, 0xe50b5bb6, 0x153b6885, raftSpots, 5},
    {"TOMBSTONE'S BAR", "BAR FIGHT", 894, 895, 0xbb2fd223, 0xf7185bd7, barSpots, 1, &foes::barFight},
    {"GRAND CENTRAL", "DEMONS IN THE HALL", 760, 761, 0xe27fd53d, 0xf2aee5ed, stationSpots, 3, &foes::demonFight},
    {"NEGATIVE WORLD", "TRAIN: TOBEY AND ANDREW", 1159, 1163, 0x28854f06, 0x33ea98d8, negativeSpots, 2},
};
constexpr int venueCount = static_cast<int>(std::size(venues));
// The venue region `at` of a level of `regions` belongs to; -1 the city, -2
// another interior or level.
constexpr int venueAt(int at, int regions) {
    if (regions != levelRegions || at < 0)
        return -2;
    if (at < cityRegions)
        return -1;
    for (int i = 0; i < venueCount; ++i)
        if (at >= venues[i].first && at <= venues[i].last)
            return i;
    return -2;
}
// The one he stands at: the nearest he is within of, on its floor.
inline Spot at(Vec3 feetOrChest, int venue = 0) {
    Spot best = Spot::none;
    float nearest = 1e9f;
    if (!finite(feetOrChest) || venue < 0 || venue >= venueCount)
        return best;
    for (unsigned i = 0; i < venues[venue].count; ++i) {
        const auto& p = venues[venue].spots[i];
        if (feetOrChest.y < p.at.y - 1 || feetOrChest.y > p.at.y + 3)
            continue;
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
