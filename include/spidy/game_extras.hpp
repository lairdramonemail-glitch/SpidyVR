#pragma once
#include "math.hpp"
#include <cstdint>

// Two things the game does itself, asked of it on its own main thread
// (game_time's update): another outfit on the hero, and an enemy's weapon out
// of his hands. Steam version 4.630 only, like the rest: each function's first
// bytes are looked at before any is called, and one that differs switches its
// feature off (the log says so).
//
// Outfits. ItemLoadoutSystem ([7c34d98]) has the item loadouts by their asset
// id (the CRC of their path, game's 1bb25d0): 1f5f2f0(system, path) asks for one's assets, 1f5de20(system, id)
// is its config once it is there, and the system's vtable +0x88 (1f5e2c0:
// system, actor record, config, 0) gives it to an actor. The game's own
// LoadoutSwitcher does just this (bd24f0, bd25a0).
// The suit to go back to is the known loadout that fits what he wears best (his
// SunsetVanityEquippedInventory, vtable 38e5080).
// Weapons. A bot's WeaponDropHelper (component type 6d00190; the weapon's
// handle at +0x48) drops what he holds with a velocity: 5bb3d0(helper,
// velocity, 0), as its own events do (5bad40).
namespace spidy::game_extras {
// Once game_time runs. What is missing is only logged.
void install(uintptr_t base);
void uninstall();
// The hero in his Empire State shirt and jeans (true), or back in the suit he
// wore before (false). Any thread; false when this cannot be done.
bool wear(uint64_t heroRecord, bool civilian);
// The player's actor record, each frame (0: none). In the shirt he is nobody:
// people neither cheer nor come up to him (917340: pedestrians take the player
// for Spider-Man while his character's reaction type is 0; his component
// 6dd6130 overrides it at +0x70, -1 for none, as the game's own "Set
// Pedestrian Hero Reaction" does, da6610).
void player(uint64_t heroRecord);
// The weapon out of this enemy's hands, flying at `velocity`. Any thread.
void disarm(uint64_t record, Vec3 velocity);
// Weapons that came out of a hand, and outfits put on, since the start.
struct Done {
    uint32_t weapons{}, outfits{};
};
Done done();
} // namespace spidy::game_extras
