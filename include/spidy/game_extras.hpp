#pragma once
#include "home_spots.hpp"
#include "math.hpp"
#include "powers.hpp"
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
// Whether he is in the shirt now: Peter, who neither swings nor uses gadgets,
// and whom Sable's soldiers do not notice.
bool peter();
// Who the suit he wears makes him (powers.hpp): Miles in his, the symbiote
// while its suit is on by symbiote(). Any thread.
spidy::powers::Form form();
// Into the black suit, or back in what he wore. False: it cannot be.
bool symbiote(bool on);
// The Stark suit on, or the Peter whose suit it is; and the Iron Spider either
// turned into, until he is asked back. False: it cannot be.
bool stark();
bool iron();
bool ironSpider(bool on);
// In that suit, whose gadget wheel has the arms on it; whether they are out; and
// out with them, or in (the suit stays what it is).
bool ironWheel();
bool ironArms();
void turnArms();
// The mask's "system loading" is on the HUD, which has to be there for it.
bool booting();
// Miles without his suit on.
bool bare();
// A suit asked for is not on him yet.
bool dressing();
// Camouflaged, nobody notices him; and he struck somebody: Sable's soldiers
// have cause to look at Miles for a while.
void unseen(bool on);
// Peter is leaping to a point (the game's zip): not a sound of its web. Asked anew
// every frame.
void leaping();
// This instance about to be drawn: his body made glass, as far as it is now.
void glass(uintptr_t instance);
void provoked();
// The weapon out of this enemy's hands, flying at `velocity`. Any thread.
void disarm(uint64_t record, Vec3 velocity);
// Whether he has one the game drops. Any thread.
// The weapon he has, or had: its actor's handle (0: none), and whether it is
// out of his hands. For the game's own thread.
uint32_t weaponOf(uint64_t record, bool& dropped);
bool armed(uint64_t record);
// Peter's place: Norman Osborn's penthouse, an interior the game loads only for
// its missions, by the game's own warp to a checkpoint (7121b0, what its
// "Checkpoint Warp" script does: fade, region, hero, fade). From the city into
// it, from it back to the roof beside the building. Any thread; done, or
// refused (a mission is on, another interior, a warp under way), on the main
// one: visited() says which, once.
enum class Visit : uint8_t { none, in, out, mission, elsewhere, unavailable };
// venue: which of home_spots::venues, from the city; in one of them, any goes
// back out.
void visit(int venue = 0);
Visit visited();
// In the penthouse now, as the game's regions have him; and the venue he is
// in, -1 for none.
bool atHome();
// How many times he was put in Peter's clothes from the suits, and not by the mask.
uint32_t shirtChoices();
// Whether the mask may go on (web_shooters.hpp).
void allowMask(bool on);
int venue();
// What Y does at one of its places (home_spots.hpp): the lift is visit(), the
// bed the game's next lighting mode (what its "Set Lighting Mode" does), the
// closet the next suit, the desk the game's own autosave, where it allows one.
// Any thread; told() has what came of it, in capitals, for a few seconds.
void use(home_spots::Spot);
bool told(char* text, unsigned size);
// Where a warp goes from region `at` of a level of `regions`, by its index
// there: only from the city (its tiles come first) and from one of the venues.
constexpr Visit way(int at, int regions) {
    if (regions != home_spots::levelRegions || at < 0)
        return Visit::unavailable;
    const int v = home_spots::venueAt(at, regions);
    return v == -1 ? Visit::in : v >= 0 ? Visit::out : Visit::elsewhere;
}
// Weapons that came out of a hand, and outfits put on, since the start.
struct Done {
    uint32_t weapons{}, outfits{};
};
Done done();
} // namespace spidy::game_extras
