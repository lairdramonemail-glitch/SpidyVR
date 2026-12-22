#pragma once
#include <algorithm>
#include <cstdint>

// Villains of the story in the city's own crimes, and the fights that start at
// a place of home_spots.hpp (the player, December 22: "crime starts randomly
// lets make some of the crime villiains from the story 1 at a time sometimes
// 2"; "leave the hard ones": those who fly or need their own arena stay out).
//
// Engine independent (tests/core_tests.cpp); game_allies.cpp makes them.
namespace spidy::foes {
enum class Foe : std::uint8_t {
    shocker,
    tombstone,
    scorpion,
    rhino,
    taskmaster,
    negative,
    hammerhead,
    kingpin,
    fiskThug,
    fiskGuard,
    barThug,
    demon,
    demonBaton,
    count
};
constexpr unsigned foeCount = static_cast<unsigned>(Foe::count);
inline constexpr const char* names[foeCount] = {
    "SHOCKER",    "TOMBSTONE", "SCORPION",   "RHINO",     "TASKMASTER", "MISTER NEGATIVE", "HAMMERHEAD",
    "KINGPIN",    "FISK THUG", "FISK GUARD", "BAR THUG", "DEMON",      "DEMON"};
constexpr bool villain(Foe f) {
    return f <= Foe::kingpin;
}
// Those who turn up in the street. The rest of the villains wait in the Raft
// and in their own places until they are known to fight well away from them.
inline constexpr Foe street[] = {Foe::shocker, Foe::tombstone, Foe::scorpion};
// A fight at a place: waves, each once the one before is down.
constexpr unsigned waveSize = 6, wavesMost = 3;
struct Fight {
    std::uint8_t waves{};
    std::uint8_t size[wavesMost]{};
    Foe who[wavesMost][waveSize]{};
};
inline constexpr Fight fiskFight{
    2, {4, 3}, {{Foe::fiskThug, Foe::fiskGuard, Foe::fiskThug, Foe::fiskGuard}, {Foe::kingpin, Foe::fiskGuard, Foe::fiskGuard}}};
inline constexpr Fight barFight{
    2, {4, 3}, {{Foe::barThug, Foe::barThug, Foe::barThug, Foe::barThug}, {Foe::tombstone, Foe::barThug, Foe::barThug}}};
inline constexpr Fight demonFight{3,
                                  {4, 5, 6},
                                  {{Foe::demon, Foe::demon, Foe::demon, Foe::demonBaton},
                                   {Foe::demon, Foe::demonBaton, Foe::demon, Foe::demonBaton, Foe::demon},
                                   {Foe::demonBaton, Foe::demon, Foe::demonBaton, Foe::demon, Foe::demonBaton, Foe::demon}}};
constexpr Fight alone(Foe f) {
    Fight one;
    one.waves = 1;
    one.size[0] = 1;
    one.who[0][0] = f;
    return one;
}
// Whether villains join a street fight: rolled once for each, some seconds in.
class Street {
  public:
    static constexpr unsigned least = 3;             // enemies: a crime, no lone thug
    static constexpr float into = 4, over = 12;      // seconds
    static constexpr unsigned oneIn = 4, twoIn = 5; // a villain in 1 of 4; of those, two in 1 of 5
    // fighters: enemies fighting him near by. free: in the city, no mission on.
    // How many come now.
    unsigned update(float seconds, bool free, unsigned fighters, std::uint32_t dice) {
        if (!free) {
            for_ = 0;
            rolled_ = false;
            return 0;
        }
        quiet_ = fighters ? 0 : quiet_ + seconds;
        if (quiet_ > over) {
            for_ = 0;
            rolled_ = false;
        }
        if (fighters >= least)
            for_ += seconds;
        if (rolled_ || for_ < into)
            return 0;
        rolled_ = true;
        dice = mix(dice);
        if (dice % oneIn)
            return 0;
        return mix(dice) % twoIn ? 1 : 2;
    }

  private:
    static constexpr std::uint32_t mix(std::uint32_t x) {
        x ^= x >> 16;
        x *= 0x45d9f3bu;
        x ^= x >> 16;
        x *= 0x45d9f3bu;
        return x ^ x >> 16;
    }
    float for_{}, quiet_{};
    bool rolled_{};
};
} // namespace spidy::foes
