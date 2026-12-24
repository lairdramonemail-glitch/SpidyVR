// The other two Spider-Men in the game (game_allies.hpp).
#include "spidy/game_sound.hpp"
#include "spidy/easy_prompts.hpp"
#include "spidy/game_extras.hpp"
#include "spidy/black_cat.hpp"
#include "spidy/game_allies.hpp"
#include "spidy/allies.hpp"
#include "spidy/rival.hpp"
#include "spidy/game_fp.hpp"
#include "spidy/home_decor.hpp"
#include "spidy/limbs.hpp"
#include "spidy/native_body.hpp"
#include "spidy/native_webs.hpp"
#include "spidy/venom_webs.hpp"
#include "spidy/voice_pool.hpp"
#include <intrin.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>
#include <windows.h>
#include <MinHook.h>

namespace spidy {
namespace {
using allies::Clip;
struct Check {
    uintptr_t rva;
    unsigned char bytes[16];
};
constexpr uintptr_t gadgetRva = 0xd2dff0, // the drone gadget's own spawn: (parameters, ...), its actor or null
    movieRva = 0x17a4e20,                 // MovieSystem's OpenBink (system, slot out, path, config, ...)
    loaderRva = 0x20cf890, loader = 0x63f0fe0, // load an asset by its path (loader, path, 0, 0)
    actorAssetRva = 0x159f3c0, actorAssets = 0x60421e0, pendingRva = 0x159e9d0, modelReadyRva = 0x20cd720,
    paramsRva = 0x159ec90, placeRva = 0x15a07e0, createRva = 0x190cfa0, actorSystem = 0x7a42f80,
    setUpRva = 0x159db20, activateRva = 0x159c9c0, resolveRva = 0x15a0560, removeRva = 0x1f65270,
    swapModelRva = 0x2135290, setMatrixRva = 0x191c0e0, playRva = 0x15bae90, addSetRva = 0x15e8d40,
    setChoiceRva = 0x15c2a30, setRateRva = 0x15c2670, setInputRva = 0x15c2c00, // (component, key, value); (component, rate, 0)
    findInTableRva = 0x16799a0, findInListRva = 0x167ab40, animType = 0x73d09e0;
constexpr Check checks[] = {
    {gadgetRva, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83, 0xec, 0x20, 0x4c, 0x8d, 0x05, 0x9f, 0x1b, 0x38}},
    {loaderRva, {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57}},
    {0x20ceb60, {0x48, 0x8d, 0x05, 0x79, 0x24, 0x32, 0x04, 0xc3, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc}},
    {actorAssetRva, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0xd9, 0x8b, 0xc2, 0x48, 0xb9, 0x00, 0x00, 0x00}},
    {pendingRva, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0x99, 0x80, 0x00, 0x00}},
    {modelReadyRva, {0x40, 0x53, 0x41, 0x57, 0x48, 0x83, 0xec, 0x28, 0x49, 0xbf, 0x00, 0x00, 0x00, 0x00, 0xff, 0xff}},
    {paramsRva, {0x33, 0xc0, 0x48, 0x89, 0x0a, 0x48, 0x89, 0x42, 0x08, 0x48, 0x89, 0x42, 0x10, 0x48, 0x89, 0x42}},
    {placeRva, {0x48, 0x83, 0xec, 0x28, 0x48, 0x89, 0x5c, 0x24, 0x30, 0x48, 0x8b, 0xd9, 0x48, 0x89, 0x6c, 0x24}},
    {createRva, {0x48, 0x89, 0x5c, 0x24, 0x10, 0x57, 0x48, 0x83, 0xec, 0x20, 0x4c, 0x8b, 0x99, 0x08, 0x14, 0x00}},
    {setUpRva, {0x40, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec}},
    {activateRva, {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c, 0x24, 0x18, 0x56, 0x57, 0x41, 0x56, 0x48, 0x81}},
    {resolveRva, {0x44, 0x8b, 0x01, 0x41, 0x8b, 0xd0, 0xc1, 0xea, 0x14, 0x81, 0xe2, 0xff, 0x07, 0x00, 0x00, 0x74}},
    {removeRva, {0x89, 0x4c, 0x24, 0x08, 0x48, 0x83, 0xec, 0x28, 0x48, 0x8d, 0x4c, 0x24, 0x30, 0xe8, 0xde, 0xb2}},
    {swapModelRva, {0x40, 0x57, 0x41, 0x56, 0x48, 0x81, 0xec, 0xb8, 0x01, 0x00, 0x00, 0x48, 0x8b, 0xf9, 0x48, 0x85}},
    {playRva, {0x48, 0x89, 0x5c, 0x24, 0x20, 0x56, 0x57, 0x41, 0x56, 0x48, 0x83, 0xec, 0x30, 0xf3, 0x0f, 0x10}},
    {setChoiceRva, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x48}},
    {setRateRva, {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c, 0x24, 0x18, 0x56, 0x57, 0x41, 0x56, 0x48, 0x83}},
    {setInputRva, {0x40, 0x55, 0x41, 0x56, 0x48, 0x83, 0xec, 0x38, 0x48, 0x8b, 0x41, 0x08, 0x44, 0x8b, 0xf2, 0x0f}},
    {addSetRva, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57}},
};
constexpr Check movieCheck{movieRva,
                           {0x48, 0x89, 0x5c, 0x24, 0x18, 0x48, 0x89, 0x4c, 0x24, 0x08, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41}};
// The archives' table: an asset's place by its id (table, id, kind, language).
constexpr Check archiveCheck{0x16d7990,
                             {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83, 0xec, 0x20, 0x4d, 0x63, 0xc0, 0x48, 0x8b, 0xd9}};
constexpr const char* doublePath = "characters/npc/npc_spiderman_proxy/npc_spiderman_proxy.actor";
constexpr const char* traversalPath = "characters/hero/hma_master/spiderman_traversal.animset";
constexpr const char* modelPaths[allies::count] = {"characters/hero/hero_spiderman_raimi/hero_spiderman_raimi.model",
                                                   "characters/hero/hero_spiderman_tasm/hero_spiderman_tasm.model",
                                                   "characters/hero/hero_spiderman/hero_spiderman_body.model"};
// Pete is the game's own Spider-Man, in his Advanced Suit or the black one: he
// changes by himself when the fancy takes him, fight or no fight (the player,
// December 24: "No not when a fight starts it's random"). The black suit is
// his clothes alone: an ally takes nobody over.
constexpr unsigned pete = 2;
constexpr const char* peteBlackPath = "characters/hero/hero_blackhedge/hero_blackhedge.model";
std::atomic<bool> peteBlack{};
// The second one's better suit, when the player has that mod (Enhanced TASM 2
// Suit 3.0): it dresses the Future Foundation suit's model, by its materials.
// One of those is 756 bytes in the game and 1124 in the mod.
constexpr const char* enhancedPath =
    "characters/hero/hero_spiderman_futurefoundation/hero_spiderman_futurefoundation.model";
constexpr uint64_t enhancedMaterial = 0x9CD0DA1818F60691ull;
constexpr uint32_t enhancedBytes = 1124;
constexpr const char* names[allies::count] = {"Raimi suit", "Amazing suit", "Pete"};
// The game's names for his moves, the first that he has.
constexpr const char* moves[static_cast<size_t>(Clip::count)][3] = {
    {"Idle", "Performance_Idle", "LedgePerch_Idle"},
    {"Performance_Idle", "Idle", "LedgePerch_Idle"},
    {"Move", "Idle", "Performance_Idle"},
    {"Move", "Idle", "Performance_Idle"},
    {"Move", "Idle", "Performance_Idle"},
    {"Air_Jump", "Sprint_Jump", "Stand_Jump"},
    {"Air_ToTrick_Flip_Fwd", "Trick_Flip_Fwd", "Sprint_Jump"},
    {"Air_ToTrick_Spin_L", "Trick_Spin_L", "Sprint_High_Jump"},
    {"Fall_Cycle", "Spawn_Fall", "Stand_Jump"},
    {"Web_Swing_RH_A", "Web_Swing_RH", "Web_Swing"},
    {"Land", "Fall_Land", "Idle"},
    {"Melee_AirAttack_1", "Webstrike_CloseRange", "Melee_AirAttack_2"},
    {"Webstrike_CloseRange", "Melee_AirAttack_2", "Melee_AirAttack_1"},
    {"Melee_DodgeBack_SwingKick", "Melee_AirAttack_3", "Melee_AirAttack_1"},
    {"Melee_AirAttack_3", "Melee_AirAttack_4", "Melee_AirAttack_1"},
    {"Webstrike_Attack_Ground", "Melee_AirAttack_4", "Melee_AirAttack_1"},
    // The finishers, as allies::finishTimes has them.
    {"FlipKick_Finisher_Thug", "Melee_AirAttack_3", "Melee_AirAttack_1"},
    {"WAM_Kill_7", "Melee_DodgeBack_SwingKick", "Melee_AirAttack_1"},
    {"WAM_Kill_1", "Melee_AirAttack_4", "Melee_AirAttack_1"},
    {"WAM_Kill_2", "Webstrike_CloseRange", "Melee_AirAttack_1"},
    {"WAM_Kill_17", "Melee_AirAttack_3", "Melee_AirAttack_1"},
    {"WAM_Kill_12", "Webstrike_Attack_Ground", "Melee_AirAttack_1"},
    {"Web_Swing_LH_A", "Web_Swing_LH", "Web_Swing"},
    {"Web_Swing_2RH_A", "Web_Swing", "Fall_Cycle"},
    {"Web_Swing_Kick_RH_A", "Web_Swing_RH_A", "Web_Swing"},
    {"Web_Swing_Kick_LH_A", "Web_Swing_LH_A", "Web_Swing"},
    {"Web_Swing_Kick_2RH_A", "Web_Swing_2RH_A", "Web_Swing"},
    {"WebZip_Jump_AirPose_2H", "WebZip_Jump_AirPose", "Air_Jump"},
    {"Web_Swing_Spin_Jump_Mid_RH", "Trick_Spin_R", "Air_Jump"},
    {"Web_Swing_Spin_Jump_Mid_LH", "Trick_Spin_L", "Air_Jump"},
    {"Web_Swing_Jump_Mid_Long", "Web_Swing_Jump", "Air_Jump"},
    {"Air_ToTrick_Flip_Bck", "Trick_Flip_Bck", "Sprint_Jump"},
    {"LedgePerch_Idle", "Performance_Idle", "Idle"},
    {"LedgePerch_Stealth_Kill_SwingGrab", "LedgePerch_Idle", "Idle"},
};
// The first one's own ways with some of them (the player, December 22: "use this
// to fix tobey suit and animations", Raimi Resolute's traversal clips): the
// moves of the game that those clips are in. Else as above.
struct Own {
    Clip clip;
    const char* move;
};
constexpr Own tobeys[] = {{Clip::zip, "WebZip_ToHandPlant"}, {Clip::flip, "Handspring"}, {Clip::leapOut, "HandSpring_Flat_16m"}};
// And the second one's (Expressive Swing Intros and Traversal V3, the same day).
constexpr Own andrews[] = {{Clip::kickR, "Web_Swing_Kick_RH_B"},
                           {Clip::twirlR, "Web_Swing_Intro_RH"},
                           {Clip::twirlL, "Web_Swing_Intro_LH"},
                           {Clip::flip, "Sprint_Jump"}};
const char* moveOf(unsigned who, size_t clip, unsigned nth) {
    const auto look = [&](const auto& own) -> const char* {
        for (const auto& o : own)
            if (static_cast<size_t>(o.clip) == clip)
                return nth ? moves[clip][nth - 1] : o.move;
        return moves[clip][nth];
    };
    return who == 0 ? look(tobeys) : who == 1 ? look(andrews) : moves[clip][nth];
}
constexpr uint64_t assetId(const char* path) {
    constexpr uint64_t poly = 0xC96C5795D7870F42ull;
    uint64_t c = poly;
    for (; *path; ++path) {
        c ^= static_cast<unsigned char>(*path);
        for (int k = 0; k < 8; ++k)
            c = c & 1 ? (c >> 1) ^ poly : c >> 1;
    }
    return (c >> 2) | 0x8000000000000000ull;
}
static_assert(assetId(modelPaths[0]) == 13101293873981252377ull && assetId(doublePath) == 11558927846412578093ull);
static_assert(assetId(enhancedPath) == 0x9ADDC7E68CE91C47ull);
constexpr uint32_t nameHash(const char* s) {
    uint32_t c = 0xEDB88320u;
    for (; *s; ++s) {
        c ^= static_cast<unsigned char>(*s);
        for (int k = 0; k < 8; ++k)
            c = c & 1 ? (c >> 1) ^ 0xEDB88320u : c >> 1;
    }
    return c;
}
static_assert(nameHash("Stand_Jump") == 0x40a66ef2u);

uintptr_t base{};
bool ready{}, gadgetHooked{}, movieHooked{}, archiveHooked{};
using Archive = uintptr_t(__fastcall*)(uintptr_t, uint64_t, int32_t, int32_t);
Archive originalArchive{};
std::atomic<bool> petersThings{};
std::atomic<uint32_t> swapped{}, archiveAsked{};
std::atomic<uintptr_t> archiveTable{};
// The entries of that table that were changed, as they were.
struct Entry {
    unsigned char bytes[12];
};
struct Changed {
    uintptr_t at{};
    Entry was{};
};
Changed changed[2 * std::size(home_decor::swaps)];
unsigned changedCount{};
home_decor::Lease lease;
bool home{};
uint32_t thingHandles[std::size(home_decor::things)]{};
uint64_t thingsAskedMs{};
std::atomic<uint32_t> presses{}, calls{}, hereNow{};
std::atomic<uint64_t> callAt{};
std::atomic<unsigned long(__stdcall*)(void*)> exchange{};
using Gadget = uintptr_t(__fastcall*)(uintptr_t, uintptr_t, uintptr_t, uintptr_t);
using Movie = uintptr_t(__fastcall*)(uintptr_t, uint16_t*, const char*, const char*, uintptr_t, uintptr_t, uintptr_t,
                                     uintptr_t, uintptr_t);
Gadget originalGadget{};
Movie originalMovie{};

// Main thread only.
struct Double {
    uint32_t handle{}, played{};
    bool set{};               // his moves on the web are his
    unsigned dressed{};       // times he was put into his suit
    bool face{};              // his mask is off, at home
    uint64_t his{};           // the suit he is being put into
    uint64_t lookMs{}, bornMs{}, toldMs{};
};
Double doubles[allies::count];
// Those of a fight who are here or on their way (foes.hpp).
constexpr const char* foePaths[foes::foeCount] = {
    "character/enemy/villains/shocker.actor",
    "character/enemy/enm_meleethug/enm_tombstone.actor",
    "character/enemy/enm_meleethug/scorpion.actor",
    "character/enemy/enm_meleethug/rhino.actor",
    "character/enemy/enm_meleethug/npc_taskmaster.actor",
    "character/enemy/enm_meleethug/npc_mrnegative.actor",
    "character/enemy/enm_riflethug/enm_hammerhead_boss_rough.actor",
    "character/enemy/enm_meleethug/enm_kingpin_boss.actor",
    "character/enemy/enm_meleethug/enm_thug_kingpin_melee.actor",
    "character/enemy/enm_meleethug/enm_swat_kingpin_melee.actor",
    "character/enemy/enm_meleethug/enm_thug_tombstone_melee.actor",
    "character/enemy/enm_meleethug/enm_melee_innerdemon.actor",
    "character/enemy/enm_meleethug/enm_baton_innerdemon.actor",
};
struct Comer {
    foes::Foe who{};
    uint32_t handle{};
    uint64_t askedMs{}, sinceMs{}, farMs{};
    bool street{};
    unsigned told{};
    bool backup{}; // called on the black suit (stepAlarm)
};
std::vector<Comer> comers;
foes::Fight fightOn;
unsigned fightWave{};
uint64_t waveMs{};
// Training: the enemies in the two suits. Enemies of the game's own with bare
// fists and no head of their own under the mask: one of Tombstone's men, else
// one of Mister Negative's shadows.
// (One of Tombstone's street men first since December 23: the one with a name is
// a figure of the story's scenes, and never left his first state.)
constexpr const char* rivalPaths[] = {"character/enemy/enm_meleethug/enm_thug_tombstone_melee.actor",
                                      "character/enemy/enm_meleethug/npc_tombstone_rick.actor",
                                      "character/enemy/enm_meleethug/enm_shadow_melee.actor"};
struct Trainee {
    uint32_t handle{};
    unsigned body{}, dressed{}, round{}, told{};
    uint64_t sinceMs{}, askedMs{}, lookMs{}, beatenMs{}, awayMs{};
};
Trainee trainees[rival::most];
uint32_t training{}; // a bit for each of them
std::atomic<bool> mirrorOn{};
std::atomic<int> mirrorMs{330}, trainLevel{1};
std::atomic<uint32_t> pullPresses{};
std::atomic<uint64_t> preyNow{};
std::atomic<bool> preyWatched{};
SRWLOCK boutLock = SRWLOCK_INIT;
game_allies::Bout boutNow;
Vec3 preySpot{};
std::atomic<uint32_t> formNow{}, powerNow{};
std::atomic<bool> balanceOn{true}; // ENEMY BALANCE
game_allies::Seen seenNow;
// The game's own electric blast, where Miles's goes off (its projectile's
// effect; the player, December 22: "is it possible to just shocker blast for
// miles"). An effect made for a villain, on trial: a file says one is out, and
// a session that ended with it out has none in the next.
constexpr const char* blastPath = "visualeffect/characters/enemy/enm_shockerfistblast/enm_electroblast_chase.actor";
struct Burst {
    uint32_t handle{};
    uint64_t untilMs{};
};
Burst bursts[3];
uint32_t burstsSeen{};
uint64_t blastAskedMs{}, trialMs{};
int blastTrial = -1; // -1 not looked yet, 0 off, 1 on trial, 2 proven
void trialPath(char (&path)[MAX_PATH + 40]) {
    char folder[MAX_PATH]{};
    const DWORD n = GetEnvironmentVariableA("APPDATA", folder, MAX_PATH);
    std::snprintf(path, sizeof(path), "%s\\Spidy\\blast_trial.txt", n && n < MAX_PATH ? folder : ".");
}
uint32_t wanted{};
std::atomic<uint32_t> peteAsks{}, peteOut{}; // from the wheel of Miles
bool tried[allies::count][static_cast<size_t>(Clip::count)]{};
int chosen[allies::count][static_cast<size_t>(Clip::count)]{};
uint64_t askedMs{}, talkMs{};
std::atomic<unsigned> talkers{};
std::atomic<uint64_t> talkersUntil{};
void talksNow(unsigned mask) {
    talkers = mask;
    talkersUntil = talkMs;
}
uint32_t callsTold{};
uint64_t backMs{};
std::atomic<float> wayX{}, wayZ{}, ledgeNow{99.f}, paceNow{1.f};
std::atomic<uint64_t> ledgeMs{};
bool awayTold{}, fightersNear{};
std::atomic<uint32_t> closeNow{};
std::atomic<bool> sceneOn{};
std::atomic<uint64_t> sceneMs{};
uint32_t blowsHeard{}, fightsHeard{}, finishersHeard{}, stepSeen{};
uint64_t stepMs{};
unsigned faults{}, told{}, blowNotes{};
SRWLOCK webLock = SRWLOCK_INIT;
game_allies::Web webLines[game_allies::mostWebs];
unsigned webCount{};

bool same(const Check& c) {
    __try {
        return std::memcmp(reinterpret_cast<const void*>(base + c.rva), c.bytes, sizeof(c.bytes)) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
template <class T> T value(uintptr_t at) {
    T v{};
    std::memcpy(&v, reinterpret_cast<const void*>(at), sizeof(v));
    return v;
}
template <class F> F at(uintptr_t rva) {
    return reinterpret_cast<F>(base + rva);
}
uintptr_t __fastcall gadget(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d) {
    if (!ready || !exchange.load())
        return originalGadget(a, b, c, d);
    presses.fetch_add(1);
    return 0; // no drone
}
uintptr_t __fastcall movie(uintptr_t system, uint16_t* slot, const char* path, const char* config, uintptr_t a,
                           uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e) {
    bool drone{};
    __try {
        drone = (path && std::strstr(path, "spider_drone")) || (config && std::strstr(config, "piderdronepreview"));
        if (drone)
            *slot = 0xffff; // as for a movie that is not there
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        drone = false;
    }
    return drone ? 0 : originalMovie(system, slot, path, config, a, b, c, d, e);
}
// Where an asset's entry is in the archives' table: its groups are {first,
// count} pairs at +0, the ids at +8 (sorted within a group), the entries of
// 12 bytes at +20.
uintptr_t entryOf(uintptr_t table, unsigned group, uint64_t id) {
    const auto span = value<uint64_t>(value<uintptr_t>(table) + 8ull * group);
    const auto ids = value<uintptr_t>(table + 8);
    uint64_t low = span & 0xffffffffu, high = low + (span >> 32);
    const uint64_t end = high;
    while (low < high) {
        const auto middle = (low + high) / 2;
        if (value<uint64_t>(ids + middle * 8) < id)
            low = middle + 1;
        else
            high = middle;
    }
    return low < end && value<uint64_t>(ids + low * 8) == id ? value<uintptr_t>(table + 0x20) + low * 12 : 0;
}
// Whether the archives hold this asset in this size, a mod's: 1, or -1 for
// another; 0: not known yet. bytes 0: any, as for one the game does not have.
int archivedAs(uint64_t id, uint32_t bytes, const char* what) {
    __try {
        const auto table = archiveTable.load();
        if (!table)
            return 0;
        const auto entry = entryOf(table, 0, id);
        uint32_t words[3]{};
        if (entry)
            std::memcpy(words, reinterpret_cast<const void*>(entry), sizeof(words));
        const bool there = bytes ? words[0] == bytes || words[1] == bytes || words[2] == bytes : entry != 0;
        char line[128];
        std::snprintf(line, sizeof(line), "mods: %s %s (%u %u %u)", what, there ? "installed" : "not installed", words[0],
                      words[1], words[2]);
        game_fp::note(line);
        return there ? 1 : -1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
// Whether the second one has his better suit.
int enhancedSuit() {
    static std::atomic<int> known{};
    if (!known.load())
        known = archivedAs(enhancedMaterial, enhancedBytes, "Enhanced TASM 2 suit");
    return known;
}
// Their own faces, at home, where the others see them (the player, December 22:
// "one with a mask one without", "same for andrew"): suits beside the masked
// ones, under names the game does not have. The "Unmasked Tobey Maguire" mod
// takes the masked suit's place, so its copy here has a name of its own; and
// the "Suit - A" mod.
constexpr const char* barePaths[allies::count] = {"characters/hero/hero_tobey_face/hero_tobey_face.model",
                                                  "characters/hero/hero_andrew_g_static/hero_andrew_g_static.model",
                                                  nullptr}; // (Pete keeps his mask on)
bool bareSuit(unsigned i) {
    static std::atomic<int> known[allies::count]{};
    if (!barePaths[i])
        return false;
    if (!known[i].load())
        known[i] = archivedAs(assetId(barePaths[i]), 0, i ? "Andrew without the mask" : "Tobey without the mask");
    return known[i].load() > 0;
}
const char* modelPath(unsigned i, bool face = false) {
    return i == pete && peteBlack.load() ? peteBlackPath : face && bareSuit(i) ? barePaths[i] : i == 1 && enhancedSuit() > 0 ? enhancedPath : modelPaths[i];
}
// Norman's entries say where Peter's things are, or their own again. In
// memory alone. False: the table is not as it should be.
bool swapEntries(bool peters) {
    __try {
        for (; changedCount; --changedCount) {
            const auto& c = changed[changedCount - 1];
            std::memcpy(reinterpret_cast<void*>(c.at), &c.was, sizeof(Entry));
        }
        const auto table = archiveTable.load();
        if (!peters || !table)
            return !peters;
        for (const auto& s : home_decor::swaps)
            for (const unsigned group : {0u, 3u}) { // the asset, and its largest pictures
                const auto from = entryOf(table, group, s.peters), to = entryOf(table, group, s.his);
                if (!from || !to || changedCount >= std::size(changed))
                    continue;
                auto& c = changed[changedCount++];
                c.at = to;
                std::memcpy(&c.was, reinterpret_cast<const void*>(to), sizeof(Entry));
                std::memcpy(reinterpret_cast<void*>(to), reinterpret_cast<const void*>(from), sizeof(Entry));
            }
        return changedCount != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
uintptr_t __fastcall archive(uintptr_t table, uint64_t id, int32_t kind, int32_t language) {
    archiveTable.store(table, std::memory_order_relaxed);
    archiveAsked.fetch_add(1, std::memory_order_relaxed);
    if (petersThings.load(std::memory_order_relaxed))
        if (const auto other = home_decor::instead(id); other != id)
            if (const auto found = originalArchive(table, other, kind, language)) {
                swapped.fetch_add(1, std::memory_order_relaxed);
                return found;
            }
    return originalArchive(table, id, kind, language);
}
// The lines: resources of this module, 100 on for the first, 200 for the second.
enum Line : unsigned { join1, join2, fight1, fight2, fight3, fight4, fight5, praise, over, goodbye };
// The player's own clips in place of those (December 22): voices/tobey and
// voices/andrew beside the mod, or in Spidy's settings folder, where they are
// kept for the next version. <kind>_<number>.wav, 44100 Hz mono of 16 bits;
// voices/together: what the two say to each other. They are the player's, on
// his computer alone, and in no build.
enum Take : unsigned { takeJoin, takeFight, takePraise, takeOver, takeBye, takeIdle, takeKinds };
constexpr const char* takeNames[] = {"join", "fight", "praise", "over", "bye", "idle"};
struct Clip_ {
    std::vector<unsigned char> wave;
    uint64_t ms{};
};
constexpr unsigned voiced = 2; // Tobey and Andrew; Pete says nothing
std::vector<Clip_> takes[voiced][takeKinds], together;
// The black suit's (game_allies::dark), in voices/symbiote.
enum DarkTake : unsigned { darkFight, darkOver, darkGoes, darkKinds };
constexpr const char* darkNames[] = {"fight", "over", "take"};
std::vector<Clip_> darks[darkKinds];
std::atomic<uint32_t> darkBlows{}, darkFinishers{}, darkTakes{}, mineNow{}, coversNow{};
bool ownVoice[voiced]{};
uint64_t clipEndMs{}, blowMs{}, chatMs{};
bool readClip(const std::string& path, std::vector<Clip_>& to) {
    const HANDLE file = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return false;
    const DWORD size = GetFileSize(file, nullptr);
    Clip_ clip;
    DWORD got{};
    if (size > 44 && size < 4'000'000) {
        clip.wave.resize(size);
        ReadFile(file, clip.wave.data(), size, &got, nullptr);
    }
    CloseHandle(file);
    if (got != size || clip.wave.empty() || std::memcmp(clip.wave.data(), "RIFF", 4))
        return false;
    clip.ms = (size - 44) * 1000ull / 88200;
    to.push_back(std::move(clip));
    return true;
}
char clipsFound[128]{}; // told as they are first called: in the rush of the start it was lost
unsigned readFolder(const std::string& from, const std::string& keep, unsigned who) {
    WIN32_FIND_DATAA found{};
    const HANDLE look = FindFirstFileA((from + "\\*.wav").c_str(), &found);
    if (look == INVALID_HANDLE_VALUE)
        return 0;
    unsigned n{};
    if (!keep.empty())
        CreateDirectoryA(keep.c_str(), nullptr);
    do {
        const std::string name = found.cFileName;
        auto* to = who < voiced ? nullptr : &together;
        for (unsigned k = 0; who < voiced && k < takeKinds; ++k)
            if (name.rfind(std::string(takeNames[k]) + "_", 0) == 0)
                to = &takes[who][k];
        if (who == 3) {
            to = nullptr;
            for (unsigned k = 0; k < darkKinds; ++k)
                if (name.rfind(std::string(darkNames[k]) + "_", 0) == 0)
                    to = &darks[k];
        }
        if (to && n < 200 && readClip(from + "\\" + name, *to)) {
            ++n;
            if (!keep.empty())
                CopyFileA((from + "\\" + name).c_str(), (keep + "\\" + name).c_str(), FALSE);
        }
    } while (FindNextFileA(look, &found));
    FindClose(look);
    return n;
}
void readVoices() {
    static bool done{};
    if (done)
        return;
    done = true;
    char at_[MAX_PATH]{}, settings[MAX_PATH]{};
    HMODULE self{};
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&readVoices), &self);
    GetModuleFileNameA(self, at_, MAX_PATH);
    const DWORD n = GetEnvironmentVariableA("APPDATA", settings, MAX_PATH);
    const std::string kept = n && n < MAX_PATH ? std::string(settings) + "\\Spidy\\voices" : "";
    std::string beside = at_, own;
    for (int up = 0; up < 5 && own.empty(); ++up) {
        const auto cut = beside.find_last_of("\\/");
        if (cut == std::string::npos)
            break;
        beside.resize(cut);
        const DWORD is = GetFileAttributesA((beside + "\\voices").c_str());
        if (is != INVALID_FILE_ATTRIBUTES && (is & FILE_ATTRIBUTE_DIRECTORY))
            own = beside + "\\voices";
    }
    // Or in the game's own folder, which outlives a new Spidy folder (they were
    // lost with the old one, December 23: "I only hear the old ones").
    if (own.empty()) {
        char game[MAX_PATH]{};
        GetModuleFileNameA(nullptr, game, MAX_PATH);
        std::string with = game;
        with.resize(std::min(with.size(), with.find_last_of("\\/")));
        const DWORD is = GetFileAttributesA((with + "\\spidy_voices").c_str());
        if (is != INVALID_FILE_ATTRIBUTES && (is & FILE_ATTRIBUTE_DIRECTORY))
            own = with + "\\spidy_voices";
    }
    const bool here_ = !own.empty();
    if (here_ && !kept.empty())
        CreateDirectoryA(kept.c_str(), nullptr);
    constexpr const char* folders[] = {"\\tobey", "\\andrew", "\\together", "\\symbiote"};
    unsigned count[4]{};
    for (unsigned who = 0; who < 4; ++who) {
        if (here_)
            count[who] = readFolder(own + folders[who], kept.empty() ? "" : kept + folders[who], who);
        if (!count[who] && !kept.empty())
            count[who] = readFolder(kept + folders[who], "", who);
        if (who < voiced)
            ownVoice[who] = count[who] != 0;
    }
    std::snprintf(clipsFound, sizeof(clipsFound), "allies: the player's own clips: Tobey %u, Andrew %u, together %u, the black suit %u", count[0],
                  count[1], count[2], count[3]);
}
// One of the lines for this moment, by chance, and none of them again before the
// others have had their turn (the player, December 23: "random but still
// categorized, certain lines for certain moments").
struct Turn {
    std::vector<unsigned> left; // those still to come
    unsigned last = ~0u;
};
Turn togetherTurn; // what the two say to each other, wherever they are
bool playOne(const std::vector<Clip_>& of, Turn& turn) {
    const auto now = GetTickCount64();
    if (of.empty() || now < clipEndMs)
        return false;
    if (turn.left.empty())
        for (unsigned k = 0; k < of.size(); ++k)
            if (k != turn.last || of.size() == 1)
                turn.left.push_back(k);
    LARGE_INTEGER ticks{};
    QueryPerformanceCounter(&ticks);
    const auto dice = (static_cast<uint64_t>(ticks.QuadPart) * 11400714819323198485ull) >> 33;
    const auto k = turn.left.begin() + static_cast<ptrdiff_t>(dice % turn.left.size());
    const unsigned at_ = turn.last = *k;
    turn.left.erase(k);
    if (at_ >= of.size())
        return false;
    voice_pool::play(of[at_].wave.data(), of[at_].wave.size());
    clipEndMs = now + of[at_].ms;
    talkMs = clipEndMs;
    return true;
}
bool sayOwn(unsigned who, Take what) {
    static Turn turns[voiced][takeKinds];
    // No line of his own for a good blow: one of the fight's.
    if (what == takePraise && takes[who][what].empty())
        what = takeFight;
    if (!playOne(takes[who][what], turns[who][what]))
        return false;
    talksNow(1u << who);
    return true;
}
void say(unsigned who, unsigned line) {
    if (who >= voiced)
        return;
    if (ownVoice[who]) {
        sayOwn(who, line <= join2 ? takeJoin : line <= fight5 ? takeFight : line == praise ? takePraise
                                           : line == over     ? takeOver
                                                              : takeBye);
        return;
    }
    // Without his clips he says nothing: never the made-up voices of before
    // (the player, December 23: "Andrew and Tobey still have the old audio files").
    static bool told_{};
    if (!told_)
        game_fp::note("allies: the player's clips for him are not there, he is silent");
    told_ = true;
}
uintptr_t actorOf(uint32_t handle) {
    return handle ? at<uintptr_t(__fastcall*)(const uint32_t*)>(resolveRva)(&handle) : 0;
}
uintptr_t animOf(uintptr_t actor) {
    using Find = uintptr_t(__fastcall*)(uintptr_t, uintptr_t);
    return value<uint16_t>(actor + 0x88) ? at<Find>(findInTableRva)(actor + 0x80, base + animType)
                                         : at<Find>(findInListRva)(actor + 0x58, base + animType);
}
// The model an actor is drawn with: its instance's (+88), by that model's id (+8).
uint64_t modelOf(uintptr_t actor) {
    const auto instance = value<uintptr_t>(actor);
    const auto model = instance ? value<uintptr_t>(instance + 0x88) : 0;
    return model ? value<uint64_t>(model + 8) : 0;
}
void ask(const char* path) {
    at<uintptr_t(__fastcall*)(uintptr_t, const char*, uintptr_t, uintptr_t)>(loaderRva)(base + loader, path, 0, 0);
}
uintptr_t assetOf(const char* path) {
    const auto asset =
        at<uintptr_t(__fastcall*)(uintptr_t, uint64_t)>(actorAssetRva)(base + actorAssets, assetId(path));
    return asset && value<uint8_t>(asset) == 4 && !at<bool(__fastcall*)(uintptr_t)>(pendingRva)(asset) ? asset : 0;
}
bool modelReady(unsigned i, bool face = false) {
    return at<bool(__fastcall*)(uint64_t)>(modelReadyRva)(assetId(modelPath(i, face)));
}
void matrixOf(const allies::Pose& p, float ahead, float (&m)[16]) {
    const Vec3 up = normalized(p.up);
    Vec3 forward = p.forward - up * dot(p.forward, up);
    forward = length(forward) > .01f ? normalized(forward) : Vec3{0, 0, 1};
    const Vec3 side = cross(up, forward), at = p.position + p.velocity * ahead;
    const float all[16]{side.x, side.y, side.z, 0, up.x, up.y, up.z, 0, forward.x, forward.y, forward.z, 0,
                        at.x,   at.y,   at.z,   1};
    std::memcpy(m, all, sizeof(all));
}
// An enemy belongs to a part of the town, the player's own, as the game's own
// spawn for trying them out has it (1f65170 and 3e7160: before he is set up and
// after); one of nowhere was never given his turns. (The player's guide to
// spawning them, December 23: put where the game itself makes something, they
// live.)
constexpr uintptr_t zoneOfRva = 0x1f7b6e0, zoneRva = 0x159e590, regionOfRva = 0x1984320, regionRva = 0x159e4a0;
constexpr Check placeChecks[] = {
    {zoneOfRva, {0x0f, 0xb6, 0x81, 0x1d, 0x01, 0x00, 0x00, 0x0f, 0xb7, 0x89, 0x14, 0x01, 0x00, 0x00, 0x48, 0xc1}},
    {zoneRva, {0x4c, 0x8b, 0xc2, 0x48, 0x8b, 0xd1, 0x48, 0x8d, 0x0d, 0xe3, 0x49, 0x4a, 0x06, 0xe9, 0x5e, 0x86}},
    {regionOfRva, {0xc7, 0x01, 0xff, 0xff, 0xff, 0xff, 0x48, 0x85, 0xd2, 0x74, 0x29, 0x44, 0x0f, 0xb7, 0x82, 0x14}},
    {regionRva, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8d, 0xb9, 0xa8, 0x00, 0x00}},
};
uint32_t create(uintptr_t asset, const float* m, uintptr_t beside = 0) {
    static int known{};
    if (!known)
        known = std::all_of(std::begin(placeChecks), std::end(placeChecks), same) ? 1 : -1;
    if (known < 0)
        beside = 0;
    alignas(16) unsigned char params[0x40]{};
    alignas(16) float place[16];
    std::memcpy(place, m, sizeof(place));
    uint32_t handle{};
    at<void*(__fastcall*)(uintptr_t, void*)>(paramsRva)(asset, params);
    at<void(__fastcall*)(void*, const float*)>(placeRva)(params, place);
    at<void*(__fastcall*)(uintptr_t, uint32_t*, void*)>(createRva)(base + actorSystem, &handle, params);
    if (const auto actor = actorOf(handle)) {
        if (beside)
            at<void(__fastcall*)(uintptr_t, uint64_t)>(zoneRva)(actor, at<uint64_t(__fastcall*)(uintptr_t)>(zoneOfRva)(beside));
        at<void(__fastcall*)(uintptr_t)>(setUpRva)(actor);
        if (beside) {
            uint32_t region[4]{};
            at<uint32_t*(__fastcall*)(uint32_t*, uintptr_t)>(regionOfRva)(region, beside);
            at<void(__fastcall*)(uintptr_t, uint32_t)>(regionRva)(actor, region[0]);
        }
        at<void(__fastcall*)(uintptr_t)>(activateRva)(actor);
        if (beside && value<uintptr_t>(actor)) // seen, as the game's own spawn has him
            game_fp::note("foes: he belongs to this part of the town");
        return handle;
    }
    return 0;
}
// "Move" is one move with three gaits; which, the game's own key says. The
// speeds its clips cover the ground at: walk, jog, sprint.
constexpr const char* gaits[]{"kSpeedWalk", "kSpeedJog", "kSpeedRun"};
constexpr float gaitSpeeds[]{1.5f, 5.3f, 10.1f};
void choose(uintptr_t anim, const char* key, const char* which) {
    at<bool(__fastcall*)(uintptr_t, uint32_t, uint32_t)>(setChoiceRva)(anim, nameHash(key), nameHash(which));
}
void play(uintptr_t anim, Clip clip, unsigned who) {
    // He stands and walks upright (stand_idle), in a fight as well: never in
    // the crouch.
    if (clip == Clip::idle || clip == Clip::fidget || allies::strides(clip)) {
        choose(anim, "kElevation", "kElevationStand");
        choose(anim, "kAwareness", "kAwarenessPassive");
    }
    if (allies::strides(clip))
        choose(anim, "kSpeed", gaits[static_cast<unsigned>(clip) - static_cast<unsigned>(Clip::walk)]);
    else if (clip == Clip::idle || clip == Clip::fidget)
        choose(anim, "kSpeed", "kSpeedIdle");
    const auto c = static_cast<size_t>(clip);
    if (who >= allies::count || c >= static_cast<size_t>(Clip::count))
        return;
    for (; chosen[who][c] < 3; ++chosen[who][c]) {
        uint32_t made{};
        at<void*(__fastcall*)(uintptr_t, uint32_t*, uint32_t, uint32_t, float, void*)>(playRva)(
            anim, &made, nameHash(moveOf(who, c, chosen[who][c])), 0,
            clip >= Clip::hit1 && clip <= Clip::finish6 ? .08f : clip >= Clip::swingL || allies::swings(clip) ? .28f : .16f,
            nullptr);
        const bool played = made && !(made & 0x80000000u);
        if (!tried[who][c] || !played) {
            tried[who][c] = true;
            char line[128];
            std::snprintf(line, sizeof(line), "allies: move %s %s (%08x)", moveOf(who, c, chosen[who][c]),
                          played ? "plays" : "is not his", made);
            game_fp::note(line);
        }
        if (played)
            return;
    }
    chosen[who][c] = 0;
}
// The suit on the floor and the rest, while he is home.
void stepThings(uint64_t now) {
    const bool up = home && petersThings.load(std::memory_order_relaxed);
    if (up && now - thingsAskedMs > 1500) {
        thingsAskedMs = now;
        for (unsigned i = 0; i < std::size(home_decor::things); ++i)
            if (!actorOf(thingHandles[i]))
                ask(home_decor::things[i].actor);
    }
    for (unsigned i = 0; i < std::size(home_decor::things); ++i) {
        auto& handle = thingHandles[i];
        const bool there = actorOf(handle) != 0;
        if (up && !there) {
            const auto& thing = home_decor::things[i];
            if (const auto asset = assetOf(thing.actor)) {
                allies::Pose pose;
                pose.position = thing.at;
                pose.forward = thing.forward;
                alignas(16) float m[16];
                matrixOf(pose, 0, m);
                handle = create(asset, m);
                char line[128];
                std::snprintf(line, sizeof(line), "home: thing %u %s (%08x), %u of his things swapped, %u asked for", i,
                              handle ? "is out" : "could not be made", handle, swapped.load(), archiveAsked.load());
                game_fp::note(line);
            }
        } else if (!up && handle) {
            if (there)
                at<void(__fastcall*)(uint32_t)>(removeRva)(handle);
            handle = 0;
        }
    }
}
void remove(Double& d) {
    if (d.handle)
        at<void(__fastcall*)(uint32_t)>(removeRva)(d.handle);
    d = {};
}
// What one press asks for.
void press() {
    const auto was = wanted;
    wanted = allies::pressed(wanted, mineNow.load() & 3u);
    for (unsigned i = 0; i < allies::count; ++i)
        if (((was ^ wanted) >> i) & 1u) {
            const bool comes = (wanted >> i) & 1u;
            say(i, comes ? (GetTickCount64() / 1000 & 1 ? join2 : join1) : goodbye);
            char line[64];
            std::snprintf(line, sizeof(line), "allies: %s %s", names[i], comes ? "joins" : "leaves");
            game_fp::note(line);
        }
    askedMs = 0;
}
// He is that one himself now: the other does not stay beside him.
void notTwice() {
    const auto both = wanted & mineNow.load() & 3u;
    if (!both)
        return;
    wanted &= ~both;
    game_fp::note(both & 1u ? "allies: he wears Tobey's suit himself, that one goes" : "allies: he wears Andrew's suit himself, that one goes");
}
// Which of the two with a voice of their own speaks, of those who are out.
unsigned speaker(unsigned dice) {
    return (wanted & 3u) == 3 ? dice & 1u : (wanted & 2u) ? 1u : (wanted & 1u) ? 0u : voiced;
}
void talk(const allies::Exchange& e, uint64_t now) {
    if (e.blows != blowsHeard && blowNotes < 60) {
        ++blowNotes;
        char line[96];
        std::snprintf(line, sizeof(line), "allies: blow %u, he had %.0f left", e.blows, e.left);
        game_fp::note(line);
    }
    if (e.blows != blowsHeard || !wanted)
        blowMs = now;
    // Nothing going on: the two of them talk, or the one has something to say.
    if (wanted && now - blowMs > 20000 && now > talkMs && now - talkMs > 20000 && now > chatMs) {
        const unsigned dice = static_cast<unsigned>(now * 2654435761u >> 16);
        const bool both = (wanted & 3u) == 3 && dice % 4 != 0 && playOne(together, togetherTurn);
        if (both)
            talksNow(3);
        if (!both && (wanted & 3u))
            sayOwn(speaker(dice >> 4), takeIdle);
        chatMs = now + 30000 + dice % 30000;
    }
    const bool struck = e.blows != blowsHeard, ended = e.fightsOver != fightsHeard,
               finished = e.finishers != finishersHeard;
    finishersHeard = e.finishers;
    blowsHeard = e.blows;
    fightsHeard = e.fightsOver;
    // A finishing move always has its line, one of the fight's (the player,
    // December 23); it waits for the one being said.
    static uint64_t finishedMs{};
    if (finished)
        finishedMs = now;
    const bool finisher = finishedMs && now - finishedMs < 3000;
    if (!wanted || !(struck || ended || finisher) || now < talkMs || now - talkMs < (finisher ? 300u : ended ? 2500u : 8000u))
        return;
    const unsigned dice = static_cast<unsigned>(now * 2654435761u >> 16);
    const unsigned who = speaker(dice);
    // After the last of them, the fight is over: that line, not another.
    const bool done = ended && !finisher;
    finishedMs = 0;
    say(who, done ? over : (dice >> 1) % 6 == 5 ? praise : fight1 + (dice >> 1) % 5);
}
// The black suit speaks for itself (the player, December 23: "Use this for combat
// voice lines when in symbiote mode and when he about to control someone").
void stepDark(const allies::Exchange& e, uint64_t now) {
    static uint32_t blows{}, finishers{}, taken{}, fought{};
    static uint64_t saidMs{}, struckMs{};
    static Turn turns[darkKinds];
    const uint32_t b = darkBlows.load(), f = darkFinishers.load(), t = darkTakes.load();
    const bool struck = b != blows, finished = f != finishers, goes = t != taken;
    blows = b, finishers = f, taken = t;
    if (e.form != static_cast<uint32_t>(powers::Form::symbiote)) {
        fought = 0;
        return;
    }
    if (goes) {
        clipEndMs = 0; // whoever speaks
        if (playOne(darks[darkGoes], turns[darkGoes]))
            saidMs = now;
        return;
    }
    if (struck || finished) {
        struckMs = now;
        ++fought;
    }
    const bool over = fought >= 4 && now - struckMs > 5000;
    if (over) {
        fought = 0;
        if (now - saidMs > 4000 && playOne(darks[darkOver], turns[darkOver]))
            saidMs = now;
    } else if ((finished && now - saidMs > 3500) || (struck && (fought == 1 || now - saidMs > 9000))) {
        if (playOne(darks[darkFight], turns[darkFight]))
            saidMs = now;
    }
}
// Whether somebody of a fight still stands: his actor, with hit points left.
// (The game takes the beaten away itself.)
constexpr uintptr_t healthType = 0x3839e98; // BotHealth's vtable (game_targets.hpp)
bool stands(uint32_t handle) {
    const auto actor = actorOf(handle);
    if (!actor)
        return false;
    // His components: a list of {type, component}, or the same as a table.
    const bool table = value<uint16_t>(actor + 0x88) != 0;
    const auto list = value<uintptr_t>(actor + (table ? 0x80 : 0x68));
    const auto n = value<uint16_t>(actor + (table ? 0x88 : 0x70));
    for (unsigned i = 0; list && i < n && i < 256; ++i) {
        const auto component = value<uintptr_t>(list + i * 16ull + 8);
        if (component && value<uintptr_t>(component) == base + healthType)
            return value<float>(component + 0x88) > 0;
    }
    return true;
}
// An enemy the game spawns is given to a fight's manager, which hands out what
// each does (its "jobs"); one made here had none, never left its first state and
// stood with his arms out (the player, December 23: "they all do t poses no
// animation at all"). So as the game's own (c76600) does: a group of theirs, the
// manager on an actor of its own, and whom they are after.
constexpr const char* standInPath = "actors/conduitactor/conduit_actor_miles_standin.actor";
constexpr uintptr_t newGroupRva = 0x190d0c0, joinRva = 0x159f760, addPartRva = 0x159cb80, managerOfRva = 0x498210,
                    pairRva = 0x499670, targetsRva = 0x499260, againstRva = 0x4993c0, groupIsRva = 0x1d6c250,
                    startRva = 0x48dea0, limitRva = 0x499240, dropGroupRva = 0x159f850,
                    managerType = 0x6cb1fd0, combatType = 0x6cb14c0,
                    machineType = 0x7c5b710, // as 1dbd569 and 1d7299d look it up
                    standParamsRva = 0x1defcf0, standClassRva = 0x300d40, hostType = 0x7bf03d0;
constexpr Check fightChecks[] = {
    {newGroupRva, {0x40, 0x53, 0x55, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x30, 0x48, 0x8b, 0xe9}},
    {joinRva, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xec, 0x20, 0x8b}},
    {addPartRva, {0x40, 0x55, 0x57, 0x41, 0x56, 0x48, 0x83, 0xec, 0x20, 0x48, 0x89, 0x74, 0x24, 0x50, 0x48, 0x8b}},
    {managerOfRva, {0x48, 0x8b, 0xc4, 0x48, 0x89, 0x58, 0x08, 0x48, 0x89, 0x70, 0x10, 0x57, 0x48, 0x83, 0xec, 0x70}},
    {pairRva, {0x8b, 0x42, 0x14, 0x89, 0x81, 0xac, 0x04, 0x00, 0x00, 0xc3, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc}},
    {targetsRva, {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57, 0x48, 0x83, 0xec, 0x20, 0xb8}},
    {againstRva, {0x40, 0x53, 0x55, 0x57, 0x48, 0x83, 0xec, 0x20, 0x33, 0xff, 0x89, 0x91, 0x44, 0x07, 0x00, 0x00}},
    {groupIsRva, {0x89, 0x91, 0x68, 0x04, 0x00, 0x00, 0xc3, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc}},
    {startRva, {0x40, 0x53, 0x48, 0x83, 0xec, 0x40, 0x48, 0x8b, 0xd9, 0x48, 0x8d, 0x05, 0xd0, 0xb4, 0x3c, 0x03}},
    {limitRva, {0x45, 0x33, 0xc0, 0xb8, 0x80, 0x00, 0x00, 0x00, 0x85, 0xd2, 0x44, 0x0f, 0x45, 0xc2, 0x44, 0x3b}},
    {dropGroupRva, {0x40, 0x57, 0x48, 0x83, 0xec, 0x20, 0x8b, 0x01, 0x48, 0x8b, 0xf9, 0x8b, 0xd0, 0xc1, 0xea, 0x14}},
};
int fightsKnown{}; // 1: the game's calls are where they should be; -1: not
struct Side {
    uint32_t group{}, owner{};
    bool begun{};
    std::vector<uint32_t> in;
};
Side foesSide, rivalsSide;
uintptr_t heroNow{}; // the player's own actor, a frame old at most
uintptr_t partOf(uintptr_t actor, uintptr_t type) {
    using Find = uintptr_t(__fastcall*)(uintptr_t, uintptr_t);
    return value<uint16_t>(actor + 0x88) ? at<Find>(findInTableRva)(actor + 0x80, base + type)
                                         : at<Find>(findInListRva)(actor + 0x58, base + type);
}
uint32_t handleOf(uintptr_t actor) {
    return (value<uint16_t>(actor + 0x10) & 0x7ffu) << 20 | (value<uint32_t>(actor + 0xc) & 0xfffffu);
}
void forgetSides() { // they went with their level
    foesSide = {};
    rivalsSide = {};
}
void endSide(Side& s) {
    if (s.owner && actorOf(s.owner))
        at<void(__fastcall*)(uint32_t)>(removeRva)(s.owner);
    if (s.group)
        at<void(__fastcall*)(uint32_t*)>(dropGroupRva)(&s.group);
    s = {};
}
// `who` (an actor's handle) is one of them from now on. False: not yet.
bool joinSide(Side& s, uint32_t who, uintptr_t against) {
    if (!fightsKnown)
        fightsKnown = std::all_of(std::begin(fightChecks), std::end(fightChecks), same) ? 1 : -1;
    if (fightsKnown < 0 || !who || !actorOf(who) || !against)
        return fightsKnown < 0;
    if (std::find(s.in.begin(), s.in.end(), who) != s.in.end())
        return true;
    if (!s.owner || !actorOf(s.owner)) {
        s.owner = 0;
        const auto asset = assetOf(standInPath);
        if (!asset) {
            ask(standInPath);
            return false;
        }
        allies::Pose pose;
        pose.position = value<uintptr_t>(actorOf(who)) ? value<Vec3>(value<uintptr_t>(actorOf(who)) + 0x30) : Vec3{};
        pose.forward = {0, 0, 1};
        alignas(16) float m[16];
        matrixOf(pose, 0, m);
        s.owner = create(asset, m, against);
        if (!s.owner)
            return false;
        s.begun = false;
    }
    if (!s.group) {
        uint32_t made{};
        at<uint32_t*(__fastcall*)(uintptr_t, uint32_t*, const char*, uintptr_t)>(newGroupRva)(base + actorSystem, &made,
                                                                                              "SpidyFight", 0);
        s.group = made;
        if (!made)
            return false;
    }
    if (!at<bool(__fastcall*)(uint32_t*, const uint32_t*, int)>(joinRva)(&s.group, &who, 1))
        return false;
    s.in.push_back(who);
    if (!s.begun) {
        s.begun = true;
        using Add = uintptr_t(__fastcall*)(uintptr_t, uintptr_t, uintptr_t);
        using Set = void(__fastcall*)(uintptr_t, uint32_t);
        const auto owner = actorOf(s.owner);
        const auto manager = at<Add>(addPartRva)(owner, base + managerType, 0);
        const auto combat = manager ? at<Add>(addPartRva)(value<uintptr_t>(manager + 8), base + combatType, 0) : 0;
        if (combat) {
            const uint32_t hero = handleOf(against);
            at<void(__fastcall*)(uintptr_t, uintptr_t)>(pairRva)(manager, combat);
            at<void(__fastcall*)(uintptr_t, const uint32_t*, int, int)>(targetsRva)(manager, &hero, 1, 1);
            at<Set>(againstRva)(manager, hero);
            at<Set>(groupIsRva)(manager, s.group);
            at<Set>(groupIsRva)(combat, s.group);
            at<void(__fastcall*)(uintptr_t)>(startRva)(combat);
            at<Set>(limitRva)(manager, 0);
        }
        game_fp::note(combat ? "fight: the game's own manager has them" : "fight: no manager could be made");
    }
    return true;
}
// Its own guard: were the game to refuse, they are as they were before this.
void join(Side& s, uint32_t who, uintptr_t against) {
    __try {
        joinSide(s, who, against);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fightsKnown = -1;
        game_fp::note("fight: the game refused the manager; they are without one");
    }
}
// What he is doing, by the game's own name for it.
void stateOf(uintptr_t machine, char (&of)[64]) {
    std::snprintf(of, sizeof(of), "none");
    const auto state = machine ? value<uintptr_t>(machine + 0x70) : 0; // as 20de270 has it
    if (!state)
        return;
    // Its class, by the type information before its table.
    const auto locator = value<uintptr_t>(value<uintptr_t>(state) - 8);
    const auto text = reinterpret_cast<const char*>(base + value<uint32_t>(locator + 12) + 16);
    std::snprintf(of, sizeof(of), "%.60s", text);
}
void tellState(uint32_t who, const char* name, unsigned after) {
    const auto actor = actorOf(who);
    if (!actor)
        return;
    char of[64];
    stateOf(partOf(actor, machineType), of);
    const auto host = partOf(actor, hostType);
    char line[200];
    std::snprintf(line, sizeof(line), "fight: %s after %u s: %s, may do %08x", name, after, of, host ? value<uint32_t>(host + 0x54) : 0u);
    game_fp::note(line);
}
void tell(uint32_t who, const char* name, unsigned after) {
    __try {
        tellState(who, name, after);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        game_fp::note("fight: his state could not be read");
    }
}
// He was made in a state of its own (BotStateInitial) in which nothing moves him
// - the arms out, the player's "T pose" - and which whoever spawns him in the
// game ends. So it is ended here as the game's own behaviours do it (353ac6,
// 1d661c7): the machine is asked for BotStateStand. True: he is out of it.
constexpr Check wakeChecks[] = {
    {standParamsRva, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0xd9, 0xe8, 0x22, 0xd9, 0x2e, 0x00, 0xc6, 0x43}},
    {standClassRva, {0x48, 0x83, 0xec, 0x28, 0x8b, 0x0d, 0x56, 0xa4, 0xb1, 0x07, 0x65, 0x48, 0x8b, 0x04, 0x25, 0x58}},
};
bool wakeOne(uint32_t who, const char* name) {
    static int known{};
    if (!known)
        known = std::all_of(std::begin(wakeChecks), std::end(wakeChecks), same) ? 1 : -1;
    const auto actor = actorOf(who);
    if (known < 0 || !actor)
        return true;
    const auto machine = partOf(actor, machineType);
    char of[64], line[160];
    stateOf(machine, of);
    if (!machine || !std::strstr(of, "BotStateInitial"))
        return std::strcmp(of, "none") != 0;
    alignas(16) unsigned char params[0x200]{};
    // Asked before and not taken up: nobody goes through this machine's asks. So
    // it is had to, as its own turn would (20e5320, its +58).
    const bool waits = value<uint8_t>(machine + 0xe48) && value<uint32_t>(machine + 0x108);
    std::snprintf(line, sizeof(line), "fight: %s, his machine: asks %u, turns %u %u, %02x %02x %02x, he %04x", name,
                  value<uint32_t>(machine + 0x108), value<uint32_t>(machine + 0xe40), value<uint32_t>(machine + 0xe44),
                  value<uint8_t>(machine + 0x1d), value<uint8_t>(machine + 0xe3c), value<uint8_t>(machine + 0xe48),
                  value<uint16_t>(actor + 8));
    game_fp::note(line);
    if (waits) {
        const auto turn = value<uintptr_t>(value<uintptr_t>(machine) + 0x58);
        const bool took = reinterpret_cast<bool(__fastcall*)(uintptr_t)>(turn)(machine);
        stateOf(machine, of);
        std::snprintf(line, sizeof(line), "fight: %s is had to: %s, now %s", name, took ? "yes" : "no", of);
        game_fp::note(line);
        if (!std::strstr(of, "BotStateInitial"))
            return true;
    }
    at<void*(__fastcall*)(void*)>(standParamsRva)(params);
    const auto stand = at<uintptr_t(__fastcall*)()>(standClassRva)();
    // His own say in it, as 1d66196 asks him.
    if (const auto host = partOf(actor, hostType))
        if (const auto say_ = value<uintptr_t>(host + 0xe50); say_ > base && say_ < base + 0x4000000)
            reinterpret_cast<void(__fastcall*)(uintptr_t, uint32_t, void*)>(say_)(actor, value<uint32_t>(stand + 0xc), params);
    const auto request = value<uintptr_t>(value<uintptr_t>(machine) + 0x68);
    reinterpret_cast<uintptr_t(__fastcall*)(uintptr_t, uintptr_t, void*)>(request)(machine, stand, params);
    stateOf(machine, of);
    std::snprintf(line, sizeof(line), "fight: %s is asked to stand, now %s", name, of);
    game_fp::note(line);
    return false;
}
bool wake(uint32_t who, const char* name) {
    __try {
        return wakeOne(who, name);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        game_fp::note("fight: the game would not have him stand");
        return true;
    }
}
struct Waking {
    uint32_t who{};
    uint64_t sinceMs{}, triedMs{};
    unsigned tries{};
    bool done{}, posed{};
};
std::vector<Waking> wakings;
// Each of them, a moment after he is there; still in it after that, he is at
// least given the moves of the two on the player's side to stand in.
void rouse(uint32_t who, const char* name, uint64_t now) {
    auto w = std::find_if(wakings.begin(), wakings.end(), [&](const Waking& x) { return x.who == who; });
    if (w == wakings.end()) {
        std::erase_if(wakings, [](const Waking& x) { return !actorOf(x.who); });
        wakings.push_back({who, now, now});
        return;
    }
    if (!w->done && now - w->triedMs > 600 && w->tries < 6) {
        w->triedMs = now;
        ++w->tries;
        w->done = wake(who, name);
    }
    if (!w->done && !w->posed && now - w->sinceMs > 3500) {
        w->posed = true;
        const auto actor = actorOf(who);
        if (const auto anim = actor ? animOf(actor) : 0) {
            alignas(16) uintptr_t out[2]{};
            at<void*(__fastcall*)(uintptr_t, void*, uint64_t, uint32_t, uint32_t)>(addSetRva)(anim + 0xf0, out,
                                                                                               assetId(traversalPath), 0, 0);
            play(anim, Clip::idle, 0);
            game_fp::note("fight: he will not stand by himself, he is stood");
        }
    }
}
void come(foes::Foe who, bool street, uint64_t now) {
    if (comers.size() < 12)
        comers.push_back({who, 0, 0, now, 0, street});
}
void wave(uint64_t now) {
    for (unsigned i = 0; i < fightOn.size[fightWave] && i < foes::waveSize; ++i)
        come(fightOn.who[fightWave][i], false, now);
    waveMs = now;
}
// The fights' comers: each loaded, put where the ring is open, and forgotten
// once beaten, or gone when he left them behind.
void stepFoes(const allies::Exchange& e, uint64_t now) {
    // None come any more, in the street or to the black suit's alarm: those made here
    // never got to move by themselves (the player, December 23: "let's just drop it").
    unsigned next{};
    for (auto& c : comers) {
        const auto k = static_cast<size_t>(c.who);
        if (!c.handle) {
            if (now - c.askedMs > 1500) {
                c.askedMs = now;
                ask(foePaths[k]);
            }
            const auto asset = e.places && now - c.sinceMs > 700 ? assetOf(foePaths[k]) : 0;
            if (!asset)
                continue;
            const Vec3 at = e.place[next++ % e.places];
            allies::Pose pose;
            pose.position = at;
            const Vec3 to{e.hero.x - at.x, 0, e.hero.z - at.z};
            if (length(to) > .1f)
                pose.forward = normalized(to);
            alignas(16) float m[16];
            matrixOf(pose, 0, m);
            c.handle = create(asset, m, heroNow);
            c.sinceMs = now;
            char line[112];
            std::snprintf(line, sizeof(line), "foes: %s %s (%08x) at %.0f %.0f %.0f", foes::names[k],
                          c.handle ? "comes" : "could not be made", c.handle, at.x, at.y, at.z);
            game_fp::note(line);
            if (!c.handle)
                c.sinceMs = 0; // given up below
            continue;
        }
        const auto actor = actorOf(c.handle);
        if (!actor)
            continue;
        join(foesSide, c.handle, heroNow);
        rouse(c.handle, foes::names[k], now);
        if (c.told < 3 && now - c.sinceMs > (c.told == 0 ? 1500u : c.told == 1 ? 5000u : 15000u))
            tell(c.handle, foes::names[k], static_cast<unsigned>((now - c.sinceMs) / 1000)), ++c.told;
        const auto instance = value<uintptr_t>(actor);
        const Vec3 at = instance ? value<Vec3>(instance + 0x30) : e.hero;
        c.farMs = length(at - e.hero) > 130 ? c.farMs ? c.farMs : now : 0;
    }
    std::erase_if(comers, [&](Comer& c) {
        // Never loaded, beaten, left behind, or five minutes at it: he gets away.
        const bool late = !c.handle && now - c.sinceMs > 25000;
        // Backup that cannot be brought to stand by itself does not stay, its arms out.
        const bool stiff = c.backup && c.handle &&
                           std::any_of(wakings.begin(), wakings.end(), [&](const Waking& w) { return w.who == c.handle && w.posed && !w.done; });
        const bool gone = stiff || (c.handle && ((c.farMs && now - c.farMs > 6000) || now - c.sinceMs > 300000));
        if (gone)
            at<void(__fastcall*)(uint32_t)>(removeRva)(c.handle);
        const bool beaten = c.handle && !gone && now - c.sinceMs > 1500 && !stands(c.handle);
        if (late || gone || beaten) {
            char line[96];
            std::snprintf(line, sizeof(line), "foes: %s %s", foes::names[static_cast<size_t>(c.who)],
                          late ? "never loaded" : gone ? "is gone" : "is beaten");
            game_fp::note(line);
        }
        return late || gone || beaten;
    });
    if (comers.empty() && !fightOn.waves && foesSide.begun)
        endSide(foesSide);
    if (fightOn.waves && comers.empty() && now - waveMs > 2500) {
        if (++fightWave < fightOn.waves)
            wave(now);
        else {
            fightOn = {};
            game_fp::note("foes: the fight is over");
        }
    }
}
void endTraining(const char* why) {
    if (!training)
        return;
    training = 0;
    for (auto& t : trainees) {
        if (t.handle && actorOf(t.handle))
            at<void(__fastcall*)(uint32_t)>(removeRva)(t.handle);
        t = {};
    }
    endSide(rivalsSide);
    char line[80];
    std::snprintf(line, sizeof(line), "training: over, %s", why);
    game_fp::note(line);
}
void stepBlast(const allies::Exchange& e, uint64_t now) {
    for (auto& b : bursts)
        if (b.handle && now > b.untilMs) {
            if (actorOf(b.handle))
                at<void(__fastcall*)(uint32_t)>(removeRva)(b.handle);
            b = {};
        }
    char path[MAX_PATH + 40];
    if (trialMs && now - trialMs > 6000) {
        trialMs = 0;
        blastTrial = 2;
        trialPath(path);
        DeleteFileA(path);
        game_fp::note("miles: the game's own blast is well");
    }
    if (formNow.load() != static_cast<uint32_t>(powers::Form::miles) || !blastTrial) {
        burstsSeen = e.bursts;
        return;
    }
    if (blastTrial < 0) {
        trialPath(path);
        blastTrial = GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES ? 1 : 0;
        if (!blastTrial) {
            DeleteFileA(path);
            game_fp::note("miles: the last session ended in the game's own blast; without it");
            return;
        }
    }
    if (now - blastAskedMs > 3000) {
        blastAskedMs = now;
        ask(blastPath);
    }
    if (e.bursts == burstsSeen)
        return;
    burstsSeen = e.bursts;
    const auto asset = assetOf(blastPath);
    if (!asset)
        return;
    for (auto& b : bursts) {
        if (b.handle)
            continue;
        if (blastTrial == 1 && !trialMs) {
            trialPath(path);
            const HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file != INVALID_HANDLE_VALUE)
                CloseHandle(file);
            trialMs = now;
        }
        allies::Pose pose;
        pose.position = e.burstAt;
        pose.forward = e.burstWay;
        alignas(16) float m[16];
        matrixOf(pose, 0, m);
        b = {create(asset, m), now + 1200};
        break;
    }
}
void stepTraining(const allies::Exchange& e, uint64_t now) {
    for (unsigned i = 0; i < rival::most; ++i) {
        auto& t = trainees[i];
        if (!((training >> i) & 1u)) {
            if (t.handle && actorOf(t.handle))
                at<void(__fastcall*)(uint32_t)>(removeRva)(t.handle);
            t = {};
            continue;
        }
        if (!t.sinceMs)
            t.sinceMs = now;
        if (!t.handle) {
            if (t.beatenMs && now - t.beatenMs < 4000)
                continue; // a breath between two rounds
            if (now - t.askedMs > 1500) {
                t.askedMs = now;
                ask(rivalPaths[t.body]);
                ask(modelPath(i));
            }
            // One that never loads: the other.
            if (now - t.sinceMs > 9000 && t.body + 1 < std::size(rivalPaths)) {
                ++t.body;
                t.sinceMs = now;
                t.askedMs = 0;
                game_fp::note("training: that body does not load, the other");
                continue;
            }
            const auto asset = e.places && modelReady(i) ? assetOf(rivalPaths[t.body]) : 0;
            if (!asset)
                continue;
            // Before the player, or as near to it as there is room.
            unsigned best{};
            float most = -1e9f;
            const Vec3 way{wayX.load(), 0, wayZ.load()};
            for (unsigned k = 0; k < e.places && k < 8; ++k) {
                const Vec3 to{e.place[k].x - e.hero.x, 0, e.place[k].z - e.hero.z};
                float good = dot(to, way) - (std::abs(e.place[k].y + 1 - e.hero.y) > .8f ? 10.f : 0.f);
                for (const auto& other : trainees)
                    if (&other != &t && other.handle)
                        good -= k % 2 ? 4.f : 0.f; // not both in one place
                if (good > most) {
                    most = good;
                    best = k;
                }
            }
            allies::Pose pose;
            pose.position = e.place[best];
            const Vec3 to{e.hero.x - pose.position.x, 0, e.hero.z - pose.position.z};
            if (length(to) > .1f)
                pose.forward = normalized(to);
            alignas(16) float m[16];
            matrixOf(pose, 0, m);
            t.handle = create(asset, m, heroNow);
            t.lookMs = t.awayMs = t.beatenMs = 0;
            t.dressed = 0;
            t.told = 0;
            t.sinceMs = now;
            ++t.round;
            char line[128];
            std::snprintf(line, sizeof(line), "training: %s %s (%08x), body %u, round %u, at %.0f %.0f %.0f", names[i],
                          t.handle ? "comes" : "could not be made", t.handle, t.body, t.round, pose.position.x,
                          pose.position.y, pose.position.z);
            game_fp::note(line);
            continue;
        }
        const auto actor = actorOf(t.handle);
        if (!actor || (now - t.sinceMs > 1500 && !stands(t.handle))) {
            // Beaten: a moment on the floor, then the next round.
            if (!t.beatenMs) {
                t.beatenMs = now;
                game_fp::note("training: he is beaten, the round is won");
            }
            if (now - t.beatenMs > 2500 || !actor) {
                if (actor)
                    at<void(__fastcall*)(uint32_t)>(removeRva)(t.handle);
                t.handle = 0;
                t.askedMs = 0;
                t.sinceMs = now;
            }
            continue;
        }
        join(rivalsSide, t.handle, heroNow);
        rouse(t.handle, names[i], now);
        if (t.told < 3 && now - t.sinceMs > (t.told == 0 ? 1500u : t.told == 1 ? 5000u : 15000u))
            tell(t.handle, names[i], static_cast<unsigned>((now - t.sinceMs) / 1000)), ++t.told;
        if (now - t.lookMs > 300) {
            t.lookMs = now;
            const auto model = assetId(modelPath(i));
            if (modelOf(actor) != model && t.dressed < 12 && modelReady(i)) {
                at<bool(__fastcall*)(uintptr_t, uint64_t)>(swapModelRva)(actor, model);
                ++t.dressed;
                char line[96];
                std::snprintf(line, sizeof(line), "training: %s dressed (%u), model %s", names[i], t.dressed,
                              modelOf(actor) == model ? "his" : "not his");
                game_fp::note(line);
            }
        }
        // Lost somewhere, or behind a wall for good: again, near the player.
        const auto instance = value<uintptr_t>(actor);
        const Vec3 his = instance ? value<Vec3>(instance + 0x30) : e.hero;
        const Vec3 off = his - e.hero;
        const bool away = !finite(his) || length(off) > 14 || std::abs(off.y) > 6;
        t.awayMs = away ? t.awayMs ? t.awayMs : now : 0;
        if (t.awayMs && now - t.awayMs > (length(off) > 40 ? 1500u : 6000u)) {
            at<void(__fastcall*)(uint32_t)>(removeRva)(t.handle);
            t.handle = 0;
            t.askedMs = 0;
            t.awayMs = 0;
            t.sinceMs = now;
            game_fp::note("training: he was lost, again near by");
        }
    }
}
// The black suit's tendrils, as the player's own mod has them: its actor, by
// the hero, its joints laid by native_body along the lines the hands give.
constexpr const char* tendrilPaths[2] = {"equipment/projectile/proj_holodecoy/tendrils.actor",
                                         "environment/props/manmade/rv_gbl_prop_ottos_lab_tech_ball_01/tendrils.model"};
// Every web of the game's in the black suit's own look, and back: each thing
// drawn whose model has one of the web materials (its list at +a8, +4e of
// them) is given the player's for it, as the game itself lays one over another
// (1772530), and freed of it again (1778170).
constexpr uintptr_t instancesRva = 0x7a436e8, instanceCountRva = 0x7a43704, overrideRva = 0x1772530, freeRva = 0x1778170,
                    overriddenRva = 0x1774fa0, materialOfRva = 0x17534d0, materials = 0x6058200;
constexpr Check webChecks[] = {
    {overrideRva, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57}},
    {freeRva, {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c, 0x24, 0x18, 0x57, 0x48, 0x83, 0xec, 0x20, 0x48}},
    {overriddenRva, {0x44, 0x0f, 0xb6, 0x91, 0x9f, 0x00, 0x00, 0x00, 0x45, 0x33, 0xc9, 0x48, 0x8b, 0x81, 0xa0, 0x00}},
    {materialOfRva, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0xd9, 0x8b, 0xc2, 0x48, 0xb9, 0x00, 0x00, 0x00}},
};
struct Laid {
    uintptr_t instance, model;
    uint32_t handle, slot;
    uintptr_t black;
};
std::vector<Laid> laid;
uint32_t handleAt(uintptr_t table, uint32_t index) {
    return static_cast<uint32_t>(value<uint8_t>(table + index * 16ull + 8)) << 24 | index;
}
void blackenAll(bool black, uint64_t now) {
    static int known{};
    static uint64_t readMs{}, toldMs{};
    static uint32_t next{};
    static std::vector<std::pair<uintptr_t, uintptr_t>> looks; // the game's, his
    if (!known)
        known = std::all_of(std::begin(webChecks), std::end(webChecks), same) ? 1 : -1;
    if (known < 0)
        return;
    const auto table = value<uintptr_t>(base + instancesRva);
    const auto count = value<uint32_t>(base + instanceCountRva);
    if (!table || count > 0xffffff)
        return;
    if (!black) {
        for (unsigned n = 0; !laid.empty() && n < 200; ++n) {
            const auto l = laid.back();
            laid.pop_back();
            const auto index = l.handle & 0xffffff;
            // Only while it is still that very one.
            if (index < count && handleAt(table, index) == l.handle && value<uintptr_t>(table + index * 16ull) == l.instance &&
                value<uintptr_t>(l.instance + 0x88) == l.model)
                at<bool(__fastcall*)(uintptr_t, uint32_t, uint8_t, uint8_t)>(freeRva)(l.instance, l.slot, 0, 0);
        }
        return;
    }
    if (now - readMs > 1000) {
        readMs = now;
        looks.clear();
        const auto find = at<uintptr_t(__fastcall*)(uintptr_t, uint64_t)>(materialOfRva);
        uintptr_t his[std::size(venom_webs::paths)]{};
        for (size_t k = 0; k < std::size(his); ++k)
            if (!(his[k] = find(base + materials, assetId(venom_webs::paths[k]))))
                ask(venom_webs::paths[k]);
        for (const auto& w : venom_webs::webs)
            if (his[w.kind])
                if (const auto one = find(base + materials, w.id))
                    looks.push_back({one, his[w.kind]});
        std::sort(looks.begin(), looks.end());
        // Those that are gone meanwhile.
        std::erase_if(laid, [&](const Laid& l) {
            const auto index = l.handle & 0xffffff;
            return index >= count || handleAt(table, index) != l.handle;
        });
    }
    if (looks.empty())
        return;
    for (unsigned n = 0; n < 2500 && n < count; ++n) {
        next = next + 1 < count ? next + 1 : 0;
        const auto instance = value<uintptr_t>(table + next * 16ull);
        const auto model = instance > 0x10000 ? value<uintptr_t>(instance + 0x88) : 0;
        if (model < 0x10000 || !value<uint8_t>(table + next * 16ull + 8))
            continue;
        const auto list = value<uintptr_t>(model + 0xa8);
        const unsigned size = value<uint16_t>(model + 0x4e);
        if (list < 0x10000 || !size || size > 64)
            continue;
        for (unsigned k = 0; k < size; ++k) {
            const auto was = value<uintptr_t>(list + k * 16ull);
            const auto look = std::lower_bound(looks.begin(), looks.end(), std::pair<uintptr_t, uintptr_t>{was, 0});
            if (look == looks.end() || look->first != was)
                continue;
            const auto slot = value<uint32_t>(list + k * 16ull + 8);
            // One of the game's own over it (the ropes', by the suit) stays.
            if (!slot || at<uintptr_t(__fastcall*)(uintptr_t, uint32_t, uint8_t)>(overriddenRva)(instance, slot, 0) ||
                at<uintptr_t(__fastcall*)(uintptr_t, uint32_t, uint8_t)>(overriddenRva)(instance, 0, 0) || laid.size() > 4000)
                continue;
            if (at<bool(__fastcall*)(uintptr_t, uint32_t, uintptr_t, uint8_t)>(overrideRva)(instance, slot, look->second, 0))
                laid.push_back({instance, model, handleAt(table, next), slot, look->second});
        }
    }
    if (!laid.empty() && now - toldMs > 20000) {
        toldMs = now;
        char line[112];
        std::snprintf(line, sizeof(line), "webs: %u things have the black ones, of %u materials here", static_cast<unsigned>(laid.size()),
                      static_cast<unsigned>(looks.size()));
        game_fp::note(line);
    }
}
// Its own guard: whatever it meets, the rest goes on without it.
void blacken(bool black, uint64_t now) {
    static bool off{};
    if (off)
        return;
    __try {
        blackenAll(black, now);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        off = true;
        game_fp::note("webs: something was not as expected, only the lines are black");
    }
}
uint32_t tendrilHandle[tendril_rig::most]{};
uint64_t tendrilTryMs{};
unsigned tendrilMade{};
std::atomic<uint32_t> tendrilsWanted{}, slamPresses{}, armsActor{};
// The player's black webs (his "Venom Webs"), under a name of their own.
constexpr const char* blackWebPath = "spidy/venom_web.material";
void stepTendrils(uint64_t now) {
    static int there{}, web{}; // the mod's files are installed: 1, or not: -1
    static uint64_t askedAt{};
    if (!there)
        there = archivedAs(assetId(tendrilPaths[0]), 0, "the symbiote's own tendrils");
    if (!web)
        web = archivedAs(assetId(blackWebPath), 0, "the symbiote's own webs");
    // Both kept at hand, so that neither is late.
    if (now - askedAt > 4000) {
        askedAt = now;
        if (web > 0)
            ask(blackWebPath);
        if (there > 0)
            ask(tendrilPaths[0]);
    }
    // His webs stay the game's own, in the black suit as well (December 23).
    constexpr bool black = false;
    native_webs::black(0);
    if (web > 0)
        blacken(black, now);
    static bool toldBlack{};
    if (const bool is = native_webs::isBlack(); is != toldBlack) {
        toldBlack = is;
        game_fp::note(is ? "webs: the lines are the player's black ones" : "webs: the lines are the suit's own");
    }
    native_body::tendrilsMod(there > 0);
    if (there <= 0)
        return;
    const unsigned want = heroNow ? tendrilsWanted.load() : 0;
    const auto his = heroNow ? value<uintptr_t>(heroNow) : 0;
    allies::Pose pose;
    if (his)
        pose.position = value<Vec3>(his + 0x30);
    pose.forward = {0, 0, 1};
    alignas(16) float m[16];
    matrixOf(pose, 0, m);
    for (unsigned i = 0; i < tendril_rig::most; ++i) {
        auto& handle = tendrilHandle[i];
        const auto actor = actorOf(handle);
        if (i >= want || !his) {
            native_body::tendrilActor(i, 0);
            if (actor)
                at<void(__fastcall*)(uint32_t)>(removeRva)(handle);
            handle = 0;
            continue;
        }
        if (!actor) {
            handle = 0;
            native_body::tendrilActor(i, 0);
            if (now - tendrilTryMs < 30 || tendrilMade > 400)
                continue;
            tendrilTryMs = now;
            const auto asset = assetOf(tendrilPaths[0]);
            if (!asset)
                continue;
            handle = create(asset, m);
            if (++tendrilMade < 8)
                game_fp::note(handle ? "tendrils: the mod's own are out" : "tendrils: the mod's own could not be made");
            continue;
        }
        if (const auto instance = value<uintptr_t>(actor))
            at<void(__fastcall*)(uintptr_t, const float*, uintptr_t)>(setMatrixRva)(instance, m, instance + 0x70);
        native_body::tendrilActor(i, actor);
        // Its joints are written only while something plays on it: the game's own
        // moves for such arms (the suit power's, prop_iw_arms.animset), under ours.
        static uint64_t playedAt[tendril_rig::most]{};
        static uint32_t playedOn[tendril_rig::most]{};
        if (playedOn[i] != handle) {
            playedOn[i] = handle;
            playedAt[i] = 0;
        }
        if (now - playedAt[i] > (native_body::tendrilLaidAt(i) + 400 > now ? 20000u : 250u)) {
            playedAt[i] = now;
            const auto anim = animOf(actor);
            static unsigned pick{}, told{};
            constexpr const char* moves[] = {"Idle_for_Traversal", "Aggro_Idle_IW_Group", "Default_Activation", "WAM_IW1"};
            uint32_t made{};
            if (anim)
                at<void*(__fastcall*)(uintptr_t, uint32_t*, uint32_t, uint32_t, float, void*)>(playRva)(
                    anim, &made, nameHash(moves[pick % std::size(moves)]), 0, .1f, nullptr);
            const bool plays = made && !(made & 0x80000000u);
            if (told < 12) {
                ++told;
                char line[128];
                std::snprintf(line, sizeof(line), "tendrils: move %s %s (%08x)", moves[pick % std::size(moves)],
                              !anim ? "has nothing to play it" : plays ? "plays" : "is not theirs", made);
                game_fp::note(line);
            }
            if (!plays)
                ++pick;
        }
        native_body::tendrilByHand(i);
    }
}
// Company at home (home_guests.hpp): five who may be there, each an actor put
// together of the game's own (its body and head, and the sets of moves of the
// town's people beside its own), in the player's files since December 23.
constexpr const char* guestNames[guests::most] = {"Tobey", "Andrew", "Miles", "Black Cat", "MJ", "Peter"};
constexpr const char* guestPaths[guests::most] = {"spidy/guest_spider.actor", "spidy/guest_spider.actor",
                                                  "spidy/guest_miles.actor", "spidy/guest_cat.actor",
                                                  "spidy/guest_mj.actor", "spidy/guest_peter0.actor"};
// Peter's clothes, one of five each visit: his own, the classic suit, that one
// torn and torn worse, the game's Advanced Suit; his mask off in all.
constexpr const char* peterPaths[] = {"spidy/guest_peter0.actor", "spidy/guest_peter1.actor", "spidy/guest_peter2.actor",
                                      "spidy/guest_peter3.actor", "spidy/guest_peter4.actor"};
unsigned peterWears{};
int petersThere{};
const char* guestPath(unsigned i) {
    return i == static_cast<unsigned>(guests::Who::peter) ? peterPaths[peterWears] : guestPaths[i];
}
constexpr const char* propPaths[] = {nullptr, "characters/civilian/civ_att_phone_a.actor",
                                     "objects/cinematics/coffee_cup_cine/coffee_cup_cine.actor",
                                     "environment/props/manmade/eb_book_01/eb_book_01.actor"};
// The game's names for what they do; the first that plays, from one by chance.
constexpr const char* guestMoves[static_cast<size_t>(guests::Act::count)][5] = {
    {"Idle", "Performance_Idle", "Idle_Fidget"},
    {"Sit_Look_At_TV_01", "Sit_Look_At_TV_02", "Sit_Idle", "Sit_On_Bench"},
    {"Sit_Idle_Cellphone_Onehand_Male", "Sit_to_Stand_Cellphone_Idle_Onehand_Male", "Sit_Look_At_TV_01"},
    {"Sit_Drink_Coffee", "Sit_Look_At_TV_01"},
    {"Sit_Read_In_Chair", "Sit_Look_At_TV_01"},
    {"Sit_Idle_Converse_Left", "Sit_Bench_Convo_01_Left", "Sit_Bench_Convo_02_Left", "Sit_Bench_Convo_01_Right", "Sit_Look_At_TV_02"},
    {"Sit_Idle_Converse_Right", "Sit_Bench_Convo_01_Right", "Sit_Bench_Convo_02_Right", "Sit_Bench_Convo_01_Left", "Sit_Look_At_TV_02"},
    {"Idle_ByGlass", "Look_In_Window_A", "Look_In_WIndow_A", "Look_In_Window_B", "Idle"},
    {"Phone_Picture_Loop", "Idle_texting", "Idle"},
    {"Idle_texting", "Idle_Text", "Stand_Read_Text", "Idle"},
    {"IdleCellPhone", "Talk_Cell_Phone", "Stand_Harrington_cell_idle", "Idle_texting", "Idle"},
    {"Stand_Drink_Coffee", "Idle_drinkingCoffee", "Stand_DrinkingCoffee", "Idle"},
    {"Stand_Converse_A", "Stand_Converse_B", "Stand_Converse_C", "Stand_Converse_D", "Idle"},
    {"Idle_Wave", "Emote_Idle_Wave", "Idle_ReactToPeter", "Idle"},
    {"Move", "Walk", "Idle"},
    {"Strafe_Idle", "Idle"},
    {"WAM_E1", "WAM_F1", "WAM_Intro_1"},
    {"WAM_E2", "WAM_F2", "WAM_E1"},
    {"WAM_E3", "WAM_F3", "WAM_E1"},
    {"WAM_Dodge1", "Dodge_Near", "Accurate_Dodge"},
    {"Hit_React_Twitch", "React_AttackBlocked", "React_TwitchIdle"},
};
// Those of which any will do as well as the first.
constexpr bool guestVaries(guests::Act a) {
    return a == guests::Act::sit || a == guests::Act::talk;
}
struct Body {
    uint32_t handle{}, played{}, prop{};
    guests::Prop held{};
    unsigned dressed{}, hand{};
    uint64_t bornMs{}, lookMs{}, actMs{}, toldMs{};
    bool proven{}, dressedFor{}, holds{};
    Vec3 off{}; // from the seat's middle to where his root goes
    bool offKnown{};
};
Body bodies[guests::most];
guests::Party party;
uint64_t guestsMs{}, guestsAskMs{}, guestsIdleMs{};
guests::Ask guestAsks[guests::askMost]{};
uint32_t guestAskCount{}, guestAskNumber{}, guestsTold{}, guestTried{};
bool guestSurveyTold{};
// Each on trial till he has stood there a while: one who was out as the game
// went down is left out from then on.
char guestTrial[guests::most + 1] = "";
void guestTrialPath(char (&path)[MAX_PATH + 40]) {
    char folder[MAX_PATH]{};
    const DWORD n = GetEnvironmentVariableA("APPDATA", folder, MAX_PATH);
    std::snprintf(path, sizeof(path), "%s\\Spidy\\guest_trial_1.txt", n && n < MAX_PATH ? folder : ".");
}
void guestTrialKeep() {
    char path[MAX_PATH + 40];
    guestTrialPath(path);
    if (std::FILE* f = std::fopen(path, "wb")) {
        std::fwrite(guestTrial, 1, guests::most, f);
        std::fclose(f);
    }
}
void guestTrialRead() {
    if (guestTrial[0])
        return;
    std::memset(guestTrial, '0', guests::most);
    char path[MAX_PATH + 40], was[guests::most]{};
    guestTrialPath(path);
    if (std::FILE* f = std::fopen(path, "rb")) {
        if (std::fread(was, 1, guests::most, f) == guests::most)
            for (unsigned i = 0; i < guests::most; ++i)
                if (was[i] >= '0' && was[i] <= '3')
                    guestTrial[i] = was[i] == '1' ? '3' : was[i];
        std::fclose(f);
    }
    for (unsigned i = 0; i < guests::most; ++i)
        if (guestTrial[i] == '3') {
            char line[112];
            std::snprintf(line, sizeof(line), "guests: %s was coming in as the game went down once, left out", guestNames[i]);
            game_fp::note(line);
        }
}
void guestTrialSet(unsigned i, char to) {
    if (guestTrial[i] != to && guestTrial[i] != '2') {
        guestTrial[i] = to;
        guestTrialKeep();
    }
}
void dropProp(Body& b) {
    if (b.prop && actorOf(b.prop))
        at<void(__fastcall*)(uint32_t)>(removeRva)(b.prop);
    b.prop = 0;
    b.held = guests::Prop::none;
}
void dropGuest(unsigned i) {
    auto& b = bodies[i];
    dropProp(b);
    if (b.handle) {
        if (actorOf(b.handle))
            at<void(__fastcall*)(uint32_t)>(removeRva)(b.handle);
        guestTrialSet(i, '0'); // gone in good order
    }
    b = {};
}
void forgetGuests() { // they went with their level
    for (unsigned i = 0; i < guests::most; ++i) {
        if (bodies[i].handle && guestTrial[0])
            guestTrialSet(i, '0');
        bodies[i] = {};
    }
    party.end();
    guestAskCount = 0;
}
// The question that is out, with every call until it is answered.
void askForGuests(allies::Exchange& e) {
    if (!guestAskCount) {
        guestAskCount = party.ask(guestAsks);
        guestAskNumber += guestAskCount != 0;
    }
    std::copy(std::begin(guestAsks), std::end(guestAsks), std::begin(e.asks));
    e.askCount = guestAskCount;
    e.askNumber = guestAskNumber;
}
const char* playGuest(uintptr_t anim, guests::Act act, unsigned dice, bool& first) {
    const auto& names_ = guestMoves[static_cast<size_t>(act)];
    unsigned n = 0;
    while (n < std::size(names_) && names_[n])
        ++n;
    const bool walks = act == guests::Act::walk;
    choose(anim, "kElevation", "kElevationStand");
    choose(anim, "kAwareness", act == guests::Act::guard ? "kAwarenessEngaged" : "kAwarenessPassive");
    choose(anim, "kSpeed", walks ? "kSpeedWalk" : "kSpeedIdle");
    // The last of them is but what is left.
    const unsigned from = guestVaries(act) && n > 1 ? dice % (n - (act == guests::Act::talk)) : 0;
    for (unsigned k = 0; k < n; ++k) {
        const char* name = names_[(from + k) % n];
        uint32_t made{};
        at<void*(__fastcall*)(uintptr_t, uint32_t*, uint32_t, uint32_t, float, void*)>(playRva)(
            anim, &made, nameHash(name), 0, guests::sparring(act) ? .1f : .35f, nullptr);
        if (made && !(made & 0x80000000u)) {
            at<void(__fastcall*)(uintptr_t, float, uint32_t)>(setRateRva)(anim, walks ? .85f : 1.f, 0);
            first = k == 0 || guestVaries(act) || (act == guests::Act::lookOut && k < 4) ||
                    (guests::propOf(act) != guests::Prop::none && std::strcmp(name, "Idle") && std::strcmp(name, "Sit_Look_At_TV_01"));
            return name;
        }
    }
    first = false;
    return nullptr;
}
// Where the joints of an actor's are now, if the pose jobs know them.
bool jointsOf(uintptr_t actor, limbs::Joints& joints, uintptr_t& data) {
    const auto instance = value<uintptr_t>(actor);
    data = instance ? value<uintptr_t>(instance + 0xd8) : 0;
    return data && native_body::limbJoints(data, &joints);
}
void stepGuests(const allies::Exchange& e, uint64_t now) {
    const float dt = guestsMs && now > guestsMs ? std::min(.1f, static_cast<float>(now - guestsMs) * .001f) : 0.f;
    guestsMs = now;
    const bool there = home && finite(e.hero) && e.hero.y > 210 && e.hero.y < 235 && e.hero.x > 300 && e.hero.x < 390;
    if (!home) {
        if (party.on()) {
            for (unsigned i = 0; i < guests::most; ++i)
                dropGuest(i);
            party.end();
            guestAskCount = 0;
        }
        return;
    }
    // Those out with the player, or against him in training, are not in the
    // house besides.
    if (!petersThere)
        petersThere = archivedAs(assetId(peterPaths[0]), 0, "Peter at home");
    const uint32_t mine = mineNow.load();
    const uint32_t busy = (wanted & 3u) | training | mine | (petersThere > 0 && (mine & 15u) ? 0u : 32u); // (Pete is not Miles)
    if (!party.on()) {
        if (!there)
            return;
        guestTrialRead();
        LARGE_INTEGER ticks{};
        QueryPerformanceCounter(&ticks);
        party.begin(static_cast<uint32_t>(ticks.QuadPart * 2654435761ull >> 9), busy);
        peterWears = static_cast<unsigned>((ticks.QuadPart * 2654435761ull >> 21) % std::size(peterPaths));
        guestAskCount = 0;
        guestSurveyTold = false;
        guestsIdleMs = now + 40000;
        char line[128];
        std::snprintf(line, sizeof(line), "guests:%s%s%s%s%s at home", party.invited() & 1 ? " Tobey" : "",
                      party.invited() & 2 ? " Andrew" : "", party.invited() & 4 ? " Miles" : "",
                      party.invited() & 8 ? " Black Cat" : "", party.invited() & 16 ? " MJ" : "");
        game_fp::note(line);
    }
    if (guestAskCount && e.replyNumber == guestAskNumber) {
        party.reply(e.replies, guestAskCount);
        guestAskCount = 0;
    }
    if (party.surveyed() && !guestSurveyTold) {
        guestSurveyTold = true;
        char line[96];
        std::snprintf(line, sizeof(line), "guests: the place is known, %u ways between its spots are open", party.edges());
        game_fp::note(line);
    }
    const Vec3 feet = e.hero - Vec3{0, 1, 0};
    const auto said = party.update(dt, feet, busy, training != 0);
    // Tobey and Andrew say their own: a welcome, something to each other, and
    // now and then what they say with nothing going on.
    if (said.greets >= 0 && said.greets < static_cast<int>(voiced))
        sayOwn(static_cast<unsigned>(said.greets), takeJoin);
    if (said.talks >= 0 && said.talks < 2 && said.to >= 0 && said.to < 2)
        playOne(together, togetherTurn);
    if (now > guestsIdleMs && !training) {
        const unsigned who = static_cast<unsigned>(now >> 5) & 1;
        const auto& g = party.guest[who];
        guestsIdleMs = now + 45000 + (now * 2654435761u >> 16) % 50000;
        if (g.here && !guests::sparring(g.act) && length(g.at - feet) < 9)
            sayOwn(who, takeIdle);
    }
    const bool again = now - guestsAskMs > 1500;
    if (again)
        guestsAskMs = now;
    for (unsigned i = 0; i < guests::most; ++i) {
        auto& b = bodies[i];
        const auto& g = party.guest[i];
        if (!g.here || guestTrial[i] == '3') {
            if (b.handle)
                dropGuest(i);
            continue;
        }
        auto actor = actorOf(b.handle);
        allies::Pose pose;
        pose.position = g.at;
        pose.forward = g.look;
        alignas(16) float m[16];
        if (!actor) {
            if (again) {
                ask(guestPath(i));
                if (i < voiced) {
                    ask(modelPath(i));
                    ask(modelPath(i, true));
                }
                for (unsigned p = 1; p < std::size(propPaths); ++p)
                    ask(propPaths[p]);
            }
            const auto asset = assetOf(guestPath(i));
            if (!asset || (i < voiced && !modelReady(i)))
                continue;
            b = {};
            matrixOf(pose, 0, m);
            guestTrialSet(i, '1');
            b.handle = create(asset, m);
            b.bornMs = now;
            actor = actorOf(b.handle);
            char line[128];
            std::snprintf(line, sizeof(line), "guests: %s %s (%08x) at %.1f %.1f %.1f, model %016llx", guestNames[i],
                          actor ? "is here" : "could not be made", b.handle, g.at.x, g.at.y, g.at.z,
                          actor ? static_cast<unsigned long long>(modelOf(actor)) : 0ull);
            game_fp::note(line);
            if (!actor) {
                guestTrial[i] = '3'; // not again this session
                continue;
            }
        }
        if (!b.proven && now - b.bornMs > 12000) {
            b.proven = true;
            guestTrialSet(i, '2');
        }
        if (i < voiced && now - b.lookMs > 400) {
            b.lookMs = now;
            const bool face = modelReady(i, true);
            if (face != b.dressedFor)
                b.dressed = 0;
            b.dressedFor = face;
            const auto his = assetId(modelPath(i, face));
            if (modelOf(actor) != his && b.dressed < 12 && modelReady(i, face)) {
                at<bool(__fastcall*)(uintptr_t, uint64_t)>(swapModelRva)(actor, his);
                ++b.dressed;
                b.played = 0;
            }
        }
        const auto anim = animOf(actor);
        if (anim && b.played != g.play) {
            b.played = g.play;
            b.actMs = now;
            b.offKnown = false;
            const char* name = playGuest(anim, g.act, static_cast<unsigned>(now * 2654435761u >> 12), b.holds);
            const uint32_t bit = 1u << static_cast<unsigned>(g.act);
            if (guestsTold < 90 && (!name || !(guestTried & bit))) {
                ++guestsTold;
                guestTried |= bit;
                char line[128];
                std::snprintf(line, sizeof(line), "guests: %s does %u, %s", guestNames[i], static_cast<unsigned>(g.act),
                              name ? name : "none of its moves is his");
                game_fp::note(line);
            }
        }
        limbs::Joints joints;
        uintptr_t data{};
        const bool known = jointsOf(actor, joints, data);
        const auto jointAt = [&](int joint) { return value<Vec3>(data + static_cast<uintptr_t>(joint) * 64 + 48); };
        matrixOf(pose, 0, m);
        // His hips on the seat, wherever the move has them.
        if (guests::seated(g.act)) {
            if (known && joints.pelvis >= 0 && now - b.actMs > 450 && now - b.actMs < 4000) {
                const Vec3 p = jointAt(joints.pelvis);
                if (finite(p) && length(p) < 2.5f) {
                    const auto place = limbs::Place::of(m);
                    const Vec3 hips = place.x * p.x + place.y * p.y + place.z * p.z;
                    Vec3 to{-hips.x, party.seatHigh(i) + .1f - hips.y, -hips.z};
                    to.x = std::clamp(to.x, -1.2f, 1.2f);
                    to.y = std::clamp(to.y, -.45f, .45f);
                    to.z = std::clamp(to.z, -1.2f, 1.2f);
                    b.off = b.offKnown ? b.off + (to - b.off) * std::min(1.f, dt * 4) : b.off + (to - b.off) * .3f;
                    b.offKnown = length(to - b.off) < .05f || b.offKnown;
                }
            }
        } else
            b.off = b.off * std::max(0.f, 1 - dt * 5);
        for (int k = 0; k < 3; ++k)
            m[12 + k] += k == 0 ? b.off.x : k == 1 ? b.off.y : b.off.z;
        if (const auto instance = value<uintptr_t>(actor))
            at<void(__fastcall*)(uintptr_t, const float*, uintptr_t)>(setMatrixRva)(instance, m, instance + 0x70);
        // What he holds: in the hand the move brings up.
        const auto prop = b.holds && g.play == b.played ? guests::propOf(g.act) : guests::Prop::none;
        if (b.held != prop && b.prop)
            dropProp(b);
        if (prop == guests::Prop::none || !known || now - b.actMs < 500)
            continue;
        const auto left = joints.limb[limbs::leftArm - 1].end, right = joints.limb[limbs::rightArm - 1].end;
        if (left < 0 || right < 0)
            continue;
        if (!b.prop)
            b.hand = jointAt(left).y > jointAt(right).y + .12f ? 0u : 1u;
        const int joint = joints.hold[b.hand] >= 0 ? joints.hold[b.hand] : b.hand ? right : left;
        const auto place = limbs::Place::of(m);
        const auto row = [&](unsigned r) {
            return normalized(place.x * value<float>(data + joint * 64ull + r * 16) +
                              place.y * value<float>(data + joint * 64ull + r * 16 + 4) +
                              place.z * value<float>(data + joint * 64ull + r * 16 + 8));
        };
        Vec3 x = row(0), y = row(1), z = row(2), where = place.toWorld(jointAt(joint));
        if (!finite(x) || !finite(y) || !finite(z) || !finite(where) || length(where - place.at) > 3)
            continue;
        if (prop == guests::Prop::cup) { // nothing spilled
            y = normalized(Vec3{0, 1, 0} + y * .15f);
            z = normalized(cross(place.x, y));
            x = cross(y, z);
            where = where - y * .05f;
        }
        alignas(16) float held[16]{x.x, x.y, x.z, 0, y.x, y.y, y.z, 0, z.x, z.y, z.z, 0, where.x, where.y, where.z, 1};
        auto thing = actorOf(b.prop);
        if (!thing) {
            const auto asset = assetOf(propPaths[static_cast<size_t>(prop)]);
            if (!asset) {
                if (again)
                    ask(propPaths[static_cast<size_t>(prop)]);
                continue;
            }
            b.prop = create(asset, held);
            b.held = prop;
            thing = actorOf(b.prop);
            if (!thing) {
                b.holds = false;
                b.prop = 0;
                continue;
            }
        }
        if (const auto instance = value<uintptr_t>(thing))
            at<void(__fastcall*)(uintptr_t, const float*, uintptr_t)>(setMatrixRva)(instance, held, instance + 0x70);
    }
}
// Every fight there is turned on one actor: on the body the player is in, and on
// Spider-Man again after (ride.hpp). The managers as the game itself goes
// through them (498210), and its own order to each (499260, 4993c0).
constexpr uintptr_t listRva = 0x191da70, firstRva = 0x167a8a0, nextRva = 0x167a630, endRva = 0x167a370, partAtRva = 0x16798f0;
constexpr Check turnChecks[] = {
    {listRva, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x20, 0x56, 0x57, 0x41, 0x56, 0x48, 0x83}},
    {firstRva, {0x40, 0x57, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0xfa, 0x48, 0x8b, 0xd1, 0x48, 0x89, 0x0f, 0x4c}},
    {nextRva, {0x40, 0x57, 0x48, 0x83, 0xec, 0x20, 0x4c, 0x8b, 0x09, 0x48, 0x8b, 0xf9, 0x4d, 0x85, 0xc9, 0x0f}},
    {endRva, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0xd9, 0x48, 0x8b, 0x09, 0x48, 0x85, 0xc9, 0x74}},
    {partAtRva, {0x8b, 0x11, 0x8b, 0xca, 0xc1, 0xe9, 0x14, 0x85, 0xc9, 0x74, 0x24, 0x81, 0xe2, 0xff, 0xff, 0x0f}},
};
unsigned turnFights(uintptr_t on) {
    static int known{};
    if (!known)
        known = std::all_of(std::begin(turnChecks), std::end(turnChecks), same) && same(fightChecks[5]) && same(fightChecks[6]) &&
                        fightChecks[5].rva == targetsRva && fightChecks[6].rva == againstRva
                    ? 1 : -1;
    if (known < 0 || !on)
        return 0;
    const uint32_t whom = handleOf(on);
    alignas(16) unsigned char list[0x40]{}, cursor[0x40]{};
    const auto type = base + managerType;
    at<void(__fastcall*)(uintptr_t, void*, uintptr_t, uintptr_t, uintptr_t)>(listRva)(base + actorSystem, list, type, 0, 0);
    at<void(__fastcall*)(void*, void*, uintptr_t)>(firstRva)(list, cursor, type);
    uintptr_t managers[24]{};
    unsigned n{};
    for (unsigned guard = 0; guard < 256; ++guard) {
        const auto in = value<uintptr_t>(reinterpret_cast<uintptr_t>(cursor));
        if (!in || value<uint32_t>(reinterpret_cast<uintptr_t>(cursor) + 0x14) >= value<uint32_t>(in + 8))
            break;
        const auto manager = at<uintptr_t(__fastcall*)(void*)>(partAtRva)(cursor + 0x10);
        if (manager && n < std::size(managers))
            managers[n++] = manager;
        at<void(__fastcall*)(void*)>(nextRva)(cursor);
    }
    at<void(__fastcall*)(void*)>(endRva)(list);
    unsigned turned{};
    for (unsigned i = 0; i < n; ++i) {
        if (value<uint32_t>(managers[i] + 0x744) == whom)
            continue;
        at<void(__fastcall*)(uintptr_t, const uint32_t*, int, int)>(targetsRva)(managers[i], &whom, 1, 1);
        at<void(__fastcall*)(uintptr_t, uint32_t)>(againstRva)(managers[i], whom);
        ++turned;
    }
    return turned;
}
// The one who was the player's body runs for it: the thugs' own flight.
void stepFlight(uint64_t who, uint64_t now) {
    static uint64_t was{}, playedMs{};
    __try {
        if (!who) {
            was = 0;
            return;
        }
        if (who == was && now - playedMs < 2500)
            return;
        const auto anim = animOf(static_cast<uintptr_t>(who));
        if (!anim)
            return;
        const bool first = who != was;
        was = who;
        playedMs = now;
        choose(anim, "kSpeed", "kSpeedRun");
        for (const char* name : {"Aggro_Flee", "Flee", "Move"}) {
            uint32_t made{};
            at<void*(__fastcall*)(uintptr_t, uint32_t*, uint32_t, uint32_t, float, void*)>(playRva)(anim, &made, nameHash(name), 0,
                                                                                                   .2f, nullptr);
            const bool played = made && !(made & 0x80000000u);
            if (first) {
                char line[96];
                std::snprintf(line, sizeof(line), "takeover: his flight, %s %s", name, played ? "plays" : "is not his");
                game_fp::note(line);
            }
            if (played)
                break;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        was = who;
        playedMs = now + 600000;
    }
}
// The symbiote with Spider-Man's body, while the player is out of it and he is
// attacked: the other two's moves, on his own body, turned the way it fights.
// The Iron Spider's arms (an actor of the game's, on his back): the move they go
// at somebody with, of their own set (prop_iw_arms.animset), and after it at rest.
void stepArms(const allies::Exchange& e, uint64_t now) {
    static uint32_t swings{}, whose{};
    static uint64_t since{};
    static int faulty{};
    static unsigned told{};
    __try {
        const uint32_t handle = armsActor.load();
        if (handle != whose) {
            whose = handle;
            swings = e.armSwings;
            since = 0;
        }
        const auto actor = handle && faulty < 2 ? actorOf(handle) : 0;
        const auto anim = actor ? animOf(actor) : 0;
        if (!anim)
            return;
        const auto go = [&](const char* move, float blend) {
            uint32_t made{};
            at<void*(__fastcall*)(uintptr_t, uint32_t*, uint32_t, uint32_t, float, void*)>(playRva)(anim, &made, nameHash(move), 0,
                                                                                                   blend, nullptr);
            if (told < 8) {
                ++told;
                char line[96];
                std::snprintf(line, sizeof(line), "iron spider: the arms' %s %s", move, made && !(made & 0x80000000u) ? "plays" : "is not theirs");
                game_fp::note(line);
            }
        };
        if (e.armSwings != swings) {
            swings = e.armSwings;
            constexpr const char* moves[] = {"WAM_IW1", "WAM_IW2", "WAM_IW3", "WAM_IW_Air_1"};
            go(moves[std::min<uint32_t>(e.armMove, 3)], .08f);
            since = now;
        } else if (since && now - since > 1000) {
            since = 0;
            go("Idle_for_Traversal", .2f);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (++faulty > 1)
            game_fp::note("iron spider: the arms cannot be moved; they stay at rest");
    }
}
void stepAlone(const allies::Exchange& e, uint64_t) {
    static uint32_t was{};
    static bool on{}, noted[static_cast<size_t>(Clip::count)]{};
    static int faulty{};
    __try {
        if (faulty > 1 || (!e.aloneOn && !on))
            return;
        const auto anim = heroNow ? animOf(heroNow) : 0;
        const auto his = heroNow ? value<uintptr_t>(heroNow) : 0;
        if (!anim || !his) {
            on = false;
            return;
        }
        // As it leaves him: a landing, which ends by itself and gives him back to
        // the game's own walk. An idle goes round and round, and held him.
        const auto clip = e.aloneOn ? e.alone.clip : Clip::land;
        if (!on || !e.aloneOn || e.alone.play != was) {
            if (allies::strides(clip))
                choose(anim, "kSpeed", gaits[static_cast<unsigned>(clip) - static_cast<unsigned>(Clip::walk)]);
            else if (clip == Clip::idle)
                choose(anim, "kSpeed", "kSpeedIdle");
            const auto c = static_cast<size_t>(clip);
            for (unsigned nth = 0; c < static_cast<size_t>(Clip::count) && nth < 3; ++nth) {
                uint32_t made{};
                at<void*(__fastcall*)(uintptr_t, uint32_t*, uint32_t, uint32_t, float, void*)>(playRva)(
                    anim, &made, nameHash(moves[c][nth]), 0, clip >= Clip::hit1 && clip <= Clip::finish6 ? .08f : .16f, nullptr);
                const bool played = made && !(made & 0x80000000u);
                if (!noted[c]) {
                    char line[112];
                    std::snprintf(line, sizeof(line), "takeover: the symbiote's %s %s", moves[c][nth], played ? "plays" : "is not his");
                    game_fp::note(line);
                }
                if (played)
                    break;
            }
            if (c < static_cast<size_t>(Clip::count))
                noted[c] = true;
        }
        on = e.aloneOn != 0;
        was = e.alone.play;
        if (on && finite(e.alone.forward) && length(e.alone.forward) > .5f) {
            allies::Pose pose;
            pose.position = value<Vec3>(his + 0x30);
            pose.forward = e.alone.forward;
            alignas(16) float m[16];
            matrixOf(pose, 0, m);
            if (finite(pose.position))
                at<void(__fastcall*)(uintptr_t, const float*, uintptr_t)>(setMatrixRva)(his, m, his + 0x70);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++faulty;
        on = false;
    }
}
std::atomic<float> healthNow{-1.f};
Vec3 gazeFrom{}, gazeWay{}, quietPoint{}; // under rideLock
uint64_t quietNow{};
// Peter's web shooter as he draws it from his side (web_shooters.hpp).
constexpr const char* shooterPath = "characters/hero/hero_spiderman/hero_spiderman_webshooter_nostrap_rig.actor";
std::atomic<int> shooterHand{-1};
uint32_t shooterHandle{};
// The guns (guns.hpp). One picked up is another of its kind, that no physics
// has, on the joint his weapons hang on; the one on the ground is hidden
// meanwhile. A shot is the game's own WeaponFiredEvent to the gun, as its bots'
// firing sends it (2152980): its bang and its flash hang on that.
constexpr uintptr_t eventRva = 0x16d6020, eventSystem = 0x7475690;
constexpr uint32_t weaponFired = 0xf6607648;
constexpr Check eventCheck{eventRva, {0x40, 0x53, 0x55, 0x41, 0x57, 0x48, 0x81, 0xec, 0x80, 0x00, 0x00, 0x00, 0x4d, 0x8b, 0xf9, 0x41}};
struct GunModel {
    uint64_t model;
    spidy::guns::Kind kind;
};
using GunKind = spidy::guns::Kind;
constexpr GunModel gunModels[] = {
    {assetId("characters/weapon/wpn_gun_pistol/wpn_gun_pistol.model"), GunKind::pistol},
    {assetId("characters/weapon/wpn_gun_pistol_44/wpn_gun_pistol_44.model"), GunKind::pistol},
    {assetId("characters/weapon/wpn_gun_pistol_silversable/wpn_gun_pistol_silversable.model"), GunKind::pistol},
    {assetId("characters/weapon/wpn_pistol_sableagent/wpn_gun_pistol_sableagent.model"), GunKind::pistol},
    {assetId("characters/weapon/wpn_gun_assault_rifle/wpn_gun_assault_rifle.model"), GunKind::rifle},
    {assetId("characters/weapon/wpn_assaultrifle_sableagent/wpn_assaultrifle_sableagent.model"), GunKind::rifle},
    {assetId("characters/weapon/wpn_assaultrifle_sableagent/wpn_assaultrifle_sableagent_gp.model"), GunKind::rifle},
    {assetId("characters/weapon/wpn_gun_sniper_light/wpn_gun_sniper_light.model"), GunKind::sniper},
    {assetId("characters/weapon/wpn_rocketlauncher/wpn_rocketlauncher.model"), GunKind::rocket},
    {assetId("characters/weapon/wpn_rocketlauncher_sableagent/wpn_rocketlauncher_sableagent.model"), GunKind::rocket},
};
constexpr const char* gunTwins[] = {nullptr, "actors/wpn_gun_pistol_master/wpn_hostage_pistol.actor",
                                    "actors/wpn_gun_assault_rifle/wpn_gun_assault_rifle_cine.actor",
                                    "actors/wpn_gun_assault_rifle/wpn_gun_sniper_rifle.actor",
                                    "actors/wpn_gun_assault_rifle/wpn_gun_rocket_launcher.actor"};
static_assert(std::size(gunTwins) == static_cast<size_t>(GunKind::count));
SRWLOCK gunLock = SRWLOCK_INIT;
game_allies::GunsWish gunWish;
game_allies::GunsSeen gunSeen;
struct KnownGun {
    uint32_t handle{};
    GunKind kind{};
    uintptr_t asset{}; // what it was made of
    uint64_t owner{};
    bool loose{}, spent{}; // spent: taken, the mod's own went in its place
    float m[16]{};
} knownGuns[24];
struct HeldGun {
    uint32_t ground{}, twin{};
    GunKind kind{};
    uintptr_t asset{};
    Vec3 from{}; // where it was as it was taken: it comes to the hand
    uint64_t sinceMs{};
} heldGuns[2];
// Those that lie about and are the mod's own: let go of, or left by one of the
// game's that it took away.
struct LyingGun {
    uint32_t handle{};
    GunKind kind{};
    uintptr_t asset{};
    Vec3 at{}, velocity{};
    float floor{}, m[16]{};
    uint64_t sinceMs{};
    bool falls{};
} lyingGuns[8];
// What a gun was made of, so that another is the very same (the player, December
// 24: a Sable gun let go of "turns into a regular gun"), with its own flash and
// bullets: an actor has its asset at +30.
uintptr_t madeOf(uint32_t handle) {
    const auto actor = handle ? actorOf(handle) : 0;
    return actor ? value<uintptr_t>(actor + 0x30) : 0;
}
uintptr_t anotherOf(uintptr_t asset, GunKind kind) {
    if (asset > 0x10000 && value<uint8_t>(asset) == 4 && !at<bool(__fastcall*)(uintptr_t)>(pendingRva)(asset))
        return asset;
    const char* path = gunTwins[static_cast<size_t>(kind)];
    const auto twin = path ? assetOf(path) : 0;
    if (!twin && path)
        ask(path);
    return twin;
}
// The bullet its enemies' guns send (the player, December 24: "use the same
// bullet fx that enemies uses"). A weapon's firing part (SingleShotFiring and its
// kin) knows the projectile: its asset's id at +6c, its class at +60 and that
// one's number at +68; 2159cc0 hands them, with the way in the parameters (+c0,
// flag 1000000), to 215c190: (weapon, where, id, number, class, parameters).
// Parameters: whose it is at +20 (flag 8), whom it flies through at +24 (flag 10).
constexpr uintptr_t bulletRva = 0x215c190, heroEventRva = 0x16d5e80, silenceRva = 0x196bdd0, soundSourcesType = 0x7a51f80;
constexpr uintptr_t firingTables[] = {0x4f8f4e0, 0x4f8f660, 0x4f8f548, 0x4f8f5b0};
constexpr Check bulletCheck{bulletRva, {0x40, 0x55, 0x56, 0x41, 0x56, 0x48, 0x81, 0xec, 0xb0, 0x00, 0x00, 0x00, 0x48, 0x8b, 0xf2, 0x48}};
constexpr Check heroEventCheck{heroEventRva, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57}};
constexpr Check silenceCheck{silenceRva, {0x85, 0xc9, 0x0f, 0x84, 0x37, 0x01, 0x00, 0x00, 0x53, 0x55, 0x48, 0x83, 0xec, 0x58, 0x8b, 0xd9}};
struct Bullet {
    uint64_t id{};
    uintptr_t kind{};
    uint32_t number{};
};
bool bulletOf(uintptr_t actor, Bullet& out) {
    const bool table = value<uint16_t>(actor + 0x88) != 0;
    const auto list = value<uintptr_t>(actor + (table ? 0x80 : 0x68));
    const auto n = value<uint16_t>(actor + (table ? 0x88 : 0x70));
    for (unsigned i = 0; list && i < n && i < 256; ++i) {
        const auto part = value<uintptr_t>(list + i * 16ull + 8);
        const auto its = part ? value<uintptr_t>(part) : 0;
        for (const auto t : firingTables)
            if (its == base + t) {
                out = {value<uint64_t>(part + 0x6c), value<uintptr_t>(part + 0x60), value<uint32_t>(part + 0x68)};
                return out.id != 0 && out.kind != 0;
            }
    }
    return false;
}
bool sendBullet(uintptr_t weapon, uint32_t shooter, Vec3 from, Vec3 way) {
    Bullet b;
    if (!weapon || !finite(from) || !finite(way) || length(way) < .5f || !bulletOf(weapon, b))
        return false;
    way = normalized(way);
    Vec3 side = cross(Vec3{0, 1, 0}, way);
    side = length(side) > .05f ? normalized(side) : Vec3{1, 0, 0};
    const Vec3 up = cross(way, side);
    alignas(16) float where[16]{side.x, side.y, side.z, 0, up.x, up.y, up.z, 0, way.x, way.y, way.z, 0, from.x, from.y, from.z, 1};
    alignas(16) unsigned char parameters[0x200]{};
    const uint32_t flags = 0x8u | 0x10u | 0x1000000u;
    std::memcpy(parameters, &flags, 4);
    std::memcpy(parameters + 0x20, &shooter, 4);
    std::memcpy(parameters + 0x24, &shooter, 4);
    std::memcpy(parameters + 0xc0, &way, 12);
    return at<uintptr_t(__fastcall*)(uintptr_t, const float*, uint64_t, uint32_t, uintptr_t, void*)>(bulletRva)(weapon, where, b.id, b.number, b.kind,
                                                                                                                 parameters) != 0;
}
// The game's bang of a gun whose sound is the player's own: stopped as it starts.
void silence(uintptr_t actor) {
    using Find = uintptr_t(__fastcall*)(uintptr_t, uintptr_t);
    const auto sources = value<uint16_t>(actor + 0x88) ? at<Find>(findInTableRva)(actor + 0x80, base + soundSourcesType)
                                                       : at<Find>(findInListRva)(actor + 0x58, base + soundSourcesType);
    const auto n = sources ? std::min(value<uint32_t>(sources + 0x154), 8u) : 0u;
    for (uint32_t k = 0; k < n; ++k)
        if (const auto id = value<uint32_t>(sources + 0x48 + k * 12ull))
            at<void(__fastcall*)(uint32_t, const char*)>(silenceRva)(id, "Spidy");
}
// Black Cat's grenades (black_cat.hpp; game_grab.cpp flies them and lets them go
// off): the one in her hand or in the air, the game's flashbang as the mod
// installed it, and at a burst her effects, which are the game's own for her
// (spidy/cat_effects.actor), told to go off by the events the game tells them.
constexpr const char* catGrenadePath = "spidy/cat_flashbang.actor";
constexpr const char* catEffectsPath = "spidy/cat_effects.actor";
constexpr uintptr_t eventNameRva = 0x1aed320;
constexpr Check eventNameCheck{eventNameRva,
                               {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xec, 0x30, 0x48}};
SRWLOCK catLock = SRWLOCK_INIT;
struct {
    uint32_t throws{}, item{}, finishes{}, held{};
    Vec3 from{}, goes{}, hand{};
    uint64_t victim{};
} catWish;
game_allies::CatSeen catNowSeen;
// Her takedown: a Black Cat the others see (the penthouse's, with her own sets of
// moves) does it on him while the player's own body is away, and then is gone.
std::atomic<uint64_t> catBusyUntil{};
SRWLOCK catViewLock = SRWLOCK_INIT;
game_allies::CatView catViewNow;
void showView(const game_allies::CatView& v) {
    AcquireSRWLockExclusive(&catViewLock);
    catViewNow = v;
    ReleaseSRWLockExclusive(&catViewLock);
}
void stepTakedown(const allies::Exchange& e, uint64_t victim, uint64_t now) {
    static uint32_t stands{}, her{};
    static uint64_t began{}, askedAt{};
    static unsigned which{}, played{};
    static Vec3 spot{}, look{};
    const bool cat = e.form == static_cast<uint32_t>(powers::Form::cat);
    const char* path = guestPaths[static_cast<unsigned>(guests::Who::cat)];
    if (cat && now - askedAt > 4000) {
        askedAt = now;
        ask(path);
    }
    const auto play = [](uintptr_t anim, const char* name) {
        uint32_t made{};
        at<void*(__fastcall*)(uintptr_t, uint32_t*, uint32_t, uint32_t, float, void*)>(playRva)(anim, &made, nameHash(name), 0, .1f,
                                                                                              nullptr);
        return made && !(made & 0x80000000u);
    };
    const auto seenHero = [](bool seen) {
        if (const auto instance = heroNow ? value<uintptr_t>(heroNow) : 0) {
            auto* flags = reinterpret_cast<uint32_t*>(instance + 0x5c);
            *flags = seen ? *flags & ~0x20u : *flags | 0x20u;
        }
    };
    if (e.catStands != stands) {
        stands = e.catStands;
        if (cat) {
            which = e.catFinishes & 1u;
            began = now;
            played = 0;
            spot = e.catStandAt;
            look = e.catStandLook;
            catBusyUntil = now + static_cast<uint64_t>(black_cat::takedowns[which].at[2] * 1000);
            if (const auto anim = victim ? animOf(static_cast<uintptr_t>(victim)) : 0)
                game_fp::note(play(anim, black_cat::takedowns[which].his) ? "cat: he falls to her takedown" : "cat: he has not that fall");
            game_allies::sound(game_allies::HeroSound::catTakedown);
        }
    }
    if (!began)
        return;
    const auto& move = black_cat::takedowns[which];
    const float t = static_cast<float>(now - began) * .001f;
    if (!cat || t >= move.at[2]) {
        if (her && actorOf(her))
            at<void(__fastcall*)(uint32_t)>(removeRva)(her);
        her = 0;
        began = 0;
        catBusyUntil = 0;
        seenHero(true);
        game_fp::shrinkToo(0);
        showView({});
        return;
    }
    allies::Pose pose;
    pose.position = spot;
    pose.forward = look;
    alignas(16) float m[16];
    matrixOf(pose, 0, m);
    if (!actorOf(her)) {
        const auto asset = assetOf(path);
        her = asset ? create(asset, m) : 0;
    }
    const auto actor = actorOf(her);
    const auto anim = actor ? animOf(actor) : 0;
    if (!anim)
        return; // and the player's body stays until there is one of her to see
    seenHero(false);
    // The view goes where her head goes, as it does in the game's own finishers.
    const auto instance = value<uintptr_t>(actor);
    if (Vec3 head{}; game_fp::headOf(instance, head)) {
        game_fp::shrinkToo(instance);
        showView({true, head, look});
    }
    const unsigned part = t < move.at[0] ? 1u : t < move.at[1] ? 2u : 3u;
    if (part != played) {
        played = part;
        char line[128];
        std::snprintf(line, sizeof(line), "cat: %s %s", move.her[part - 1], play(anim, move.her[part - 1]) ? "plays" : "is not hers");
        game_fp::note(line);
    }
}
void stepCatOut(const allies::Exchange& e, uint64_t now) {
    static int there{}, events{};
    static uint64_t askedAt{}, burstMs{}, stopMs{};
    static uint32_t grenade{}, effects{}, bursts{}, finishes{}, sends{}, kind{};
    static Vec3 spot{};
    if (!there)
        there = archivedAs(assetId(catGrenadePath), 0, "Black Cat's grenade");
    AcquireSRWLockShared(&catLock);
    const auto wish = catWish;
    ReleaseSRWLockShared(&catLock);
    AcquireSRWLockExclusive(&catLock);
    catNowSeen = {e.catFlies, e.catBursts, e.catBurst, e.catHidden != 0};
    ReleaseSRWLockExclusive(&catLock);
    stepTakedown(e, wish.victim, now);
    if (there <= 0)
        return;
    const bool wanted = e.form == static_cast<uint32_t>(powers::Form::cat);
    if (wanted && now - askedAt > 4000) {
        askedAt = now;
        ask(catGrenadePath);
        ask(catEffectsPath);
    }
    const auto put = [&](uint32_t& handle, const char* path, Vec3 where) {
        allies::Pose pose;
        pose.position = where;
        pose.forward = {0, 0, 1};
        alignas(16) float m[16];
        matrixOf(pose, 0, m);
        const auto actor = actorOf(handle);
        if (!actor) {
            const auto asset = assetOf(path);
            handle = asset ? create(asset, m) : 0;
        } else if (const auto instance = value<uintptr_t>(actor)) {
            at<void(__fastcall*)(uintptr_t, const float*, uintptr_t)>(setMatrixRva)(instance, m, instance + 0x70);
        }
    };
    const auto drop = [](uint32_t& handle) {
        if (handle && actorOf(handle))
            at<void(__fastcall*)(uint32_t)>(removeRva)(handle);
        handle = 0;
    };
    if (e.catFlies)
        put(grenade, catGrenadePath, e.catAt);
    else if (wish.held)
        put(grenade, catGrenadePath, wish.hand);
    else
        drop(grenade);
    if (!events)
        events = same(heroEventCheck) && same(eventNameCheck) ? 1 : -1;
    using Send = uintptr_t(__fastcall*)(uintptr_t, uint32_t, uint32_t, const uint32_t*, int32_t, uint8_t, uint64_t, uint32_t, uint8_t, float, float,
                                        uint64_t, uint64_t);
    const auto script = [&](const char* name) {
        uint32_t him = effects;
        if (const auto made = at<Send>(heroEventRva)(base + eventSystem, 0xe4f1e4e7u, him, &him, 1, 0, 0, 0, 0, 0.f, 0.f, 0, 0))
            at<void(__fastcall*)(uintptr_t, const char*)>(eventNameRva)(made, name);
    };
    if (e.catBursts != bursts) {
        bursts = e.catBursts;
        drop(effects);
        kind = e.catBurst;
        spot = e.catBurstAt;
        burstMs = now;
        stopMs = now + (kind == static_cast<uint32_t>(black_cat::Item::flash) ? 2500u : static_cast<unsigned>(black_cat::smokeSeconds * 1000));
        sends = 0;
    }
    if (!burstMs || events < 0)
        return;
    if (now > stopMs) {
        drop(effects);
        burstMs = 0;
        return;
    }
    put(effects, catEffectsPath, spot);
    // Once it has had a moment to be there.
    if (!actorOf(effects) || sends || now - burstMs < 60)
        return;
    ++sends;
    if (kind == static_cast<uint32_t>(black_cat::Item::flash)) {
        at<Send>(heroEventRva)(base + eventSystem, 0x69e2f5deu, effects, nullptr, 0, 0, 0, 0, 1, 0.f, 0.f, 0, 0);
    } else {
        for (const char* name : {"prototype_smoke_start", "prototype_smoke_stack_1m", "prototype_smoke_stack_2m", "prototype_smoke_stack_5m"})
            script(name);
    }
    game_fp::note(kind == static_cast<uint32_t>(black_cat::Item::flash) ? "cat: the flash is shown" : "cat: the smoke is shown");
}
std::atomic<uint32_t> heroSounds{};
void stepHeroSounds() {
    const auto what = heroSounds.exchange(0);
    static uint64_t yankAt{};
    const uint64_t now = GetTickCount64();
    const bool yank = yankAt && now >= yankAt;
    if (yank)
        yankAt = 0;
    if ((!what && !yank) || !heroNow)
        return;
    static int known{};
    __try {
        if (!known)
            known = same(heroEventCheck) ? 1 : -1;
        if (known < 0)
            return;
        using Send = uintptr_t(__fastcall*)(uintptr_t, uint32_t, uint32_t, const uint32_t*, int32_t, uint8_t, uint64_t, uint32_t, uint8_t, float, float,
                                            uint64_t, uint64_t);
        const uint32_t him = handleOf(heroNow);
        if (what & 1u) // HeroWallCrawlAttachEvent, as b52f8e sends it
            at<Send>(heroEventRva)(base + eventSystem, 0xd3d581abu, him, nullptr, 0, 0, 0, 0, 1, 0.f, 0.f, 0, 0);
        if (what & 2u) // MeleeHitTakenEvent, as 83bd8c does
            at<Send>(heroEventRva)(base + eventSystem, 0x0e0d7dfau, him, &him, 1, 0, 0, 0, 0, 0.f, 0.f, 0, 0);
        // Her own sounds, from the game's bank for her, on the player.
        const auto hers = [&](const char* name) {
            at<Send>(heroEventRva)(base + eventSystem, game_sound::audioId(name), him, &him, 1, 0, 0, 0, 1, 0.f, 0.f, 0, 0);
        };
        // The game takes a climb for a fall and blows its wind (the
        // player, December 24: "I hear a wind sound when I'm climbing"): the
        // game's own stops for it.
        if (what & 16u)
            for (const char* name : {"Play_Hero_Traversal_Wind_Stop", "Play_Hero_Traversal_Wind_Swinging_Stop",
                                     "Play_Hero_Foley_Wind_Dive_Stop", "Play_FOL_Player_Swing_Booster_Wind_Stop"})
                hers(name);
        // Off the wall and in the air again: the game never landed him, so it
        // does not start the wind afresh ("I still want to hear it when I
        // swing"). One loop only: stopped first.
        if (what & 32u) {
            hers("Play_Hero_Traversal_Wind_Swinging_Stop");
            hers("Play_Hero_Traversal_Wind_Swinging_LP");
        }
        if (what & 4u)
            hers("Play_ENM_BlackCat_Takedown");
        if (what & 8u) {
            hers("Play_ENM_BlackCat_Gad_Grapple_Shot");
            yankAt = now + 300;
        }
        if (yank)
            hers("Play_ENM_BlackCat_Gad_Grapple_Yank");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        known = -1;
        game_fp::note("sounds: the game's own of Spider-Man failed");
    }
}
void lay(const LyingGun& gun) {
    LyingGun* slot{};
    for (auto& l : lyingGuns)
        if (!l.handle)
            slot = &l;
    if (!slot) {
        slot = std::min_element(std::begin(lyingGuns), std::end(lyingGuns), [](const auto& a, const auto& b) { return a.sinceMs < b.sinceMs; });
        if (actorOf(slot->handle))
            at<void(__fastcall*)(uint32_t)>(removeRva)(slot->handle);
    }
    *slot = gun;
}
void place(uint32_t handle, const float* m) {
    const auto actor = actorOf(handle);
    if (const auto instance = actor ? value<uintptr_t>(actor) : 0)
        at<void(__fastcall*)(uintptr_t, const float*, uintptr_t)>(setMatrixRva)(instance, m, instance + 0x70);
}
void stepLying(Vec3 about, uint64_t now) {
    static uint64_t was{};
    const float dt = was ? std::min(.05f, static_cast<float>(now - was) * .001f) : 0.f;
    was = now;
    for (auto& l : lyingGuns) {
        if (!l.handle)
            continue;
        if (!actorOf(l.handle)) {
            l = {};
            continue;
        }
        if (now - l.sinceMs > 180000 || length(l.at - about) > 80) {
            at<void(__fastcall*)(uint32_t)>(removeRva)(l.handle);
            l = {};
            continue;
        }
        if (l.falls) {
            l.velocity.y -= 9.8f * dt;
            l.at += l.velocity * dt;
            if (l.at.y <= l.floor) {
                l.at.y = l.floor;
                l.falls = false;
                // On its side, the way it pointed.
                Vec3 way{l.m[8], 0, l.m[10]};
                way = length(way) > .1f ? normalized(way) : Vec3{0, 0, 1};
                const Vec3 up{0, 1, 0}, side = cross(way, up);
                for (int k = 0; k < 3; ++k) {
                    l.m[k] = (&up.x)[k];
                    l.m[4 + k] = (&side.x)[k];
                    l.m[8 + k] = (&way.x)[k];
                }
            }
            l.m[12] = l.at.x;
            l.m[13] = l.at.y;
            l.m[14] = l.at.z;
        }
        alignas(16) float m[16];
        std::copy_n(l.m, 16, m);
        place(l.handle, m);
    }
}
void hideGun(uint32_t handle, bool hide, const float* place) {
    const auto actor = actorOf(handle);
    const auto instance = actor ? value<uintptr_t>(actor) : 0;
    if (!instance)
        return;
    auto* flags = reinterpret_cast<uint32_t*>(instance + 0x5c);
    *flags = hide ? *flags | 0x20u : *flags & ~0x20u;
    if (place)
        at<void(__fastcall*)(uintptr_t, const float*, uintptr_t)>(setMatrixRva)(instance, place, instance + 0x70);
}
void stepGuns(const ride::Seen& seen, bool black, uint64_t now) {
    static uint32_t fired[2]{};
    static uint64_t askedAt{};
    static int faulty{}, canFire{};
    static bool quiet = true; // until the game has sounded one
    __try {
        if (faulty > 1)
            return;
        if (!canFire)
            canFire = same(eventCheck) ? 1 : -1;
        AcquireSRWLockShared(&gunLock);
        const auto wish = gunWish;
        ReleaseSRWLockShared(&gunLock);
        game_allies::GunsSeen out;
        const auto who = static_cast<uintptr_t>(seen.who);
        limbs::Joints joints;
        uintptr_t data{};
        const bool body = who && jointsOf(who, joints, data);
        const auto kindOf = [](uint32_t handle) {
            const auto actor = handle ? actorOf(handle) : 0;
            const auto model = actor ? modelOf(actor) : 0;
            for (const auto& m : gunModels)
                if (m.model == model)
                    return m.kind;
            return GunKind::none;
        };
        static uint32_t letGo{};
        if (letGo != wish.letGo) {
            letGo = wish.letGo;
            if (who)
                game_extras::disarm(seen.who, finite(wish.fling[1]) ? wish.fling[1] : Vec3{});
        }
        bool away{};
        const uint32_t own = who ? game_extras::weaponOf(seen.who, away) : 0;
        if (own && !away)
            out.own = kindOf(own);
        // The others' guns, while they have them and once they do not.
        for (const auto one : seen.around) {
            bool dropped{};
            const uint32_t handle = one ? game_extras::weaponOf(one, dropped) : 0;
            const auto weapon = handle && !dropped ? actorOf(handle) : 0;
            const auto instance = weapon ? value<uintptr_t>(weapon) : 0;
            const Vec3 at_ = instance ? value<Vec3>(instance + 0x30) : Vec3{NAN, 0, 0};
            if (finite(at_) && length(at_ - (seen.feet + Vec3{0, 1, 0})) < 3 && out.armedCount < std::size(out.armed))
                out.armed[out.armedCount++] = {one, weapon, handle, at_};
        }
        const bool about = (who || black) && std::any_of(std::begin(seen.around), std::end(seen.around), [](uint64_t a) { return a != 0; });
        if (about)
            for (const auto one : seen.around) {
                bool dropped{};
                const uint32_t handle = one ? game_extras::weaponOf(one, dropped) : 0;
                const auto kind = kindOf(handle);
                if (kind == GunKind::none)
                    continue;
                KnownGun* slot{};
                for (auto& k : knownGuns)
                    if (k.handle == handle)
                        slot = &k;
                for (auto& k : knownGuns)
                    if (!slot && (!k.handle || !actorOf(k.handle)))
                        slot = &k;
                if (slot)
                    *slot = slot->handle == handle ? KnownGun{handle, kind, madeOf(handle), one, dropped || slot->loose, slot->spent}
                                                   : KnownGun{handle, kind, madeOf(handle), one, dropped};
            }
        // His own, once it is out of his hands.
        if (who && own && away && kindOf(own) != GunKind::none &&
            std::none_of(std::begin(knownGuns), std::end(knownGuns), [&](const KnownGun& k) { return k.handle == own; }))
            for (auto& k : knownGuns)
                if (!k.handle) {
                    k = {own, kindOf(own), madeOf(own), seen.who, true};
                    break;
                }
        for (auto& k : knownGuns) {
            if (!k.handle)
                continue;
            const auto actor = actorOf(k.handle);
            if (!actor || !value<uintptr_t>(actor)) {
                // The game took it away: another lies in its place.
                const Vec3 lay_{k.m[12], k.m[13], k.m[14]};
                if (k.loose && !k.spent && k.m[15] == 1 && finite(lay_) && length(lay_ - seen.feet) < 25)
                    if (const auto asset = anotherOf(k.asset, k.kind)) {
                        LyingGun l;
                        std::copy_n(k.m, 16, l.m);
                        alignas(16) float m[16];
                        std::copy_n(k.m, 16, m);
                        l.kind = k.kind;
                        l.asset = k.asset;
                        l.at = lay_;
                        l.sinceMs = now;
                        if ((l.handle = create(asset, m)))
                            lay(l);
                    }
                k = {};
                continue;
            }
            // His who is gone from the fight lies there too.
            k.loose = k.loose || std::none_of(std::begin(seen.around), std::end(seen.around), [&](uint64_t a) { return a == k.owner; });
            const Vec3 at_ = value<Vec3>(value<uintptr_t>(actor) + 0x30);
            if (k.loose) {
                for (int n = 0; n < 16; ++n)
                    k.m[n] = value<float>(value<uintptr_t>(actor) + static_cast<uintptr_t>(n) * 4);
                k.m[15] = 1;
            }
            if (who && k.loose && !k.spent && finite(at_) && length(at_ - seen.feet) < 9 && out.count < std::size(out.loose) &&
                k.handle != heldGuns[0].ground && k.handle != heldGuns[1].ground)
                out.loose[out.count++] = {k.handle, k.kind, at_};
        }
        stepLying(finite(seen.feet) && (who || seen.feet.y) ? seen.feet : Vec3{lyingGuns[0].at}, now);
        for (const auto& l : lyingGuns)
            if (who && l.handle && !l.falls && length(l.at - seen.feet) < 9 && out.count < std::size(out.loose))
                out.loose[out.count++] = {l.handle, l.kind, l.at};
        if (about && now - askedAt > 4000) {
            askedAt = now;
            for (size_t k = 1; k < std::size(gunTwins); ++k)
                if (std::any_of(std::begin(knownGuns), std::end(knownGuns), [&](const KnownGun& g) { return g.handle && static_cast<size_t>(g.kind) == k; }))
                    ask(gunTwins[k]);
        }
        for (unsigned i = 0; i < 2; ++i) {
            auto& h = heldGuns[i];
            const uint32_t wants = who ? wish.holds[i] : 0;
            alignas(16) float m[16]{};
            bool placed{};
            const int joint = !body ? -1 : joints.hold[i] >= 0 ? joints.hold[i] : joints.limb[i].end;
            if (joint >= 0) {
                float his[16]{};
                const auto instance = value<uintptr_t>(who);
                for (int k = 0; k < 16; ++k)
                    his[k] = value<float>(instance + static_cast<uintptr_t>(k) * 4);
                const auto place = limbs::Place::of(his);
                const auto row = [&](unsigned r) { return value<Vec3>(data + static_cast<uintptr_t>(joint) * 64 + r * 16); };
                const auto turned = [&](Vec3 v) { return normalized(place.x * v.x + place.y * v.y + place.z * v.z); };
                if (place.ok()) {
                    const Vec3 r[4]{turned(row(0)), turned(row(1)), turned(row(2)), place.toWorld(row(3))};
                    placed = finite(r[0]) && finite(r[1]) && finite(r[2]) && finite(r[3]) && length(r[3] - place.at) < 3;
                    for (int k = 0; k < 4; ++k) {
                        m[k * 4] = r[k].x;
                        m[k * 4 + 1] = r[k].y;
                        m[k * 4 + 2] = r[k].z;
                        m[k * 4 + 3] = k == 3 ? 1.f : 0.f;
                    }
                }
            }
            if (h.ground && h.ground != wants) {
                // Let go of: it falls where the hand was, and lies there.
                if (h.twin && actorOf(h.twin)) {
                    LyingGun l;
                    l.handle = h.twin;
                    l.kind = h.kind;
                    l.asset = h.asset;
                    const auto instance = value<uintptr_t>(actorOf(h.twin));
                    for (int k = 0; k < 16; ++k)
                        l.m[k] = value<float>(instance + static_cast<uintptr_t>(k) * 4);
                    l.m[15] = 1;
                    l.at = {l.m[12], l.m[13], l.m[14]};
                    l.velocity = finite(wish.fling[i]) ? limited(wish.fling[i], 12) : Vec3{};
                    l.floor = std::min(l.at.y, seen.feet.y + .04f);
                    l.sinceMs = now;
                    l.falls = true;
                    lay(l);
                } else
                    hideGun(h.ground, false, nullptr);
                h = {};
            }
            if (wants && !h.ground) {
                h.ground = wants;
                h.sinceMs = now;
                h.from = placed ? Vec3{m[12], m[13], m[14]} : seen.feet;
                for (auto& l : lyingGuns)
                    if (l.handle == wants) { // the mod's own: that one itself
                        h.twin = wants;
                        h.kind = l.kind;
                        h.asset = l.asset;
                        h.from = l.at;
                        l = {};
                    }
                for (auto& k : knownGuns)
                    if (k.handle == wants) {
                        h.kind = k.kind;
                        h.asset = k.asset;
                        h.from = {k.m[12], k.m[13], k.m[14]};
                        k.spent = true;
                        hideGun(wants, true, nullptr);
                    }
            }
            if (h.ground && placed && h.kind != GunKind::none) {
                // On its way to the hand.
                if (const float share = std::min(1.f, static_cast<float>(now - h.sinceMs) / 220.f); share < 1 && finite(h.from)) {
                    const float w = share * share * (3 - 2 * share);
                    m[12] = h.from.x + (m[12] - h.from.x) * w;
                    m[13] = h.from.y + (m[13] - h.from.y) * w;
                    m[14] = h.from.z + (m[14] - h.from.z) * w;
                }
                if (!h.twin || !actorOf(h.twin)) {
                    if (const auto asset = anotherOf(h.asset, h.kind)) {
                        h.twin = create(asset, m);
                        game_fp::note(h.twin ? "takeover: he has a gun in his hand" : "takeover: the gun could not be made");
                        if (!h.twin)
                            ++faulty;
                    }
                }
                place(h.twin, m);
            }
            // The bang and the flash.
            const uint32_t gun = h.twin ? h.twin : i == 1 && out.own != GunKind::none ? own : 0;
            if (const auto actor = gun ? actorOf(gun) : 0)
                if (const auto instance = value<uintptr_t>(actor)) {
                    out.held[i] = true;
                    for (unsigned r = 0; r < 3; ++r)
                        out.axes[i][r] = value<Vec3>(instance + r * 16);
                }
            static int bullets{};
            static uint32_t quietShots[2]{};
            if (!bullets)
                bullets = same(bulletCheck) && same(silenceCheck) ? 1 : -1;
            const auto gunActor = gun ? actorOf(gun) : 0;
            Bullet its;
            out.bullets[i] = bullets > 0 && canFire > 0 && gunActor && bulletOf(gunActor, its);
            if (fired[i] != wish.fires[i]) {
                fired[i] = wish.fires[i];
                quiet = true;
                if (canFire > 0 && gunActor) {
                    using Send = uintptr_t (*)(void*, uint32_t, uint32_t, const uint32_t*, int32_t, uint8_t, uint64_t, uint32_t, uint8_t,
                                               float, float, uint64_t, uint64_t);
                    const auto e = at<Send>(eventRva)(reinterpret_cast<void*>(base + eventSystem), weaponFired, gun, &gun, 2, 1, 0, 0, 1,
                                                      0.f, 0.f, 0, 0);
                    quiet = !e;
                    if (wish.ownBang)
                        quietShots[i] = 5;
                    const bool flies = out.bullets[i] && sendBullet(gunActor, who ? handleOf(who) : 0, wish.muzzle[i], wish.way[i]);
                    static bool told{};
                    if (!told) {
                        told = true;
                        game_fp::note(flies ? "takeover: the game's own bullet" : "takeover: no bullet of the game's for this gun");
                        game_fp::note(e ? "takeover: the gun's own shot" : "takeover: the game gave no shot");
                    }
                }
            }
            if (quietShots[i] && gunActor && bullets > 0) {
                --quietShots[i];
                silence(gunActor);
            }
        }
        for (size_t k = 0; k < std::size(knownGuns); ++k)
            out.gunsKnown[k] = knownGuns[k].spent ? 0 : knownGuns[k].handle;
        out.quiet = quiet;
        AcquireSRWLockExclusive(&gunLock);
        gunSeen = out;
        ReleaseSRWLockExclusive(&gunLock);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++faulty;
        heldGuns[0] = heldGuns[1] = {};
        game_fp::note("takeover: the guns failed");
    }
}
// The small animals (the player, December 23: "let's make rats squirrels birds etc
// grabbable, but don't pull for these"): each is an actor with a component of its
// own that walks or flies it. In the hand that component is off and the actor
// goes with the hand; let go of, it drops to the ground and is its own again.
constexpr uintptr_t critterTypes[] = {0x6c66e60, 0x6c66b60, 0x6c66050, 0x6c8c8c0}; // SimpleCritter, ClimbCritter, Bird, BirdBot
constexpr uintptr_t enableRva = 0x1676720;
constexpr Check enableCheck{enableRva, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x48}};
SRWLOCK critterLock = SRWLOCK_INIT;
game_allies::CrittersWish critterWish;
game_allies::CrittersSeen critterSeen;
struct Critter {
    uint32_t handle{};
    uintptr_t type{};
} critters[64];
unsigned critterCount{};
struct HeldCritter {
    Critter who{};
    bool falls{};
    Vec3 at{}, velocity{};
    float floor{};
    Vec3 from{}; // where it was as it was taken
    uint64_t sinceMs{};
} heldCritters[2];
uintptr_t critterPart(const Critter& c) {
    using Find = uintptr_t(__fastcall*)(uintptr_t, uintptr_t);
    const auto actor = c.handle ? actorOf(c.handle) : 0;
    if (!actor)
        return 0;
    return value<uint16_t>(actor + 0x88) ? at<Find>(findInTableRva)(actor + 0x80, base + c.type)
                                         : at<Find>(findInListRva)(actor + 0x58, base + c.type);
}
void stepCritters(uint64_t now) {
    static int known{}, faulty{};
    static uint64_t listed{}, was{};
    __try {
        if (faulty > 1)
            return;
        if (!known)
            known = std::all_of(std::begin(turnChecks), std::end(turnChecks), same) && same(enableCheck) ? 1 : -1;
        if (known < 0)
            return;
        const float dt = was ? std::min(.05f, static_cast<float>(now - was) * .001f) : 0.f;
        was = now;
        AcquireSRWLockShared(&critterLock);
        const auto wish = critterWish;
        ReleaseSRWLockShared(&critterLock);
        if (now - listed > 400) {
            listed = now;
            critterCount = 0;
            for (const auto type : critterTypes) {
                alignas(16) unsigned char list[0x40]{}, cursor[0x40]{};
                at<void(__fastcall*)(uintptr_t, void*, uintptr_t, uintptr_t, uintptr_t)>(listRva)(base + actorSystem, list, base + type, 0, 0);
                at<void(__fastcall*)(void*, void*, uintptr_t)>(firstRva)(list, cursor, base + type);
                for (unsigned guard = 0; guard < 128; ++guard) {
                    const auto in = value<uintptr_t>(reinterpret_cast<uintptr_t>(cursor));
                    if (!in || value<uint32_t>(reinterpret_cast<uintptr_t>(cursor) + 0x14) >= value<uint32_t>(in + 8))
                        break;
                    const auto part = at<uintptr_t(__fastcall*)(void*)>(partAtRva)(cursor + 0x10);
                    const auto actor = part ? value<uintptr_t>(part + 8) : 0;
                    if (actor && critterCount < std::size(critters)) {
                        const uint32_t handle = handleOf(actor);
                        if (std::none_of(critters, critters + critterCount, [&](const Critter& c) { return c.handle == handle; }))
                            critters[critterCount++] = {handle, type};
                    }
                    at<void(__fastcall*)(void*)>(nextRva)(cursor);
                }
                at<void(__fastcall*)(void*)>(endRva)(list);
            }
            static bool told{};
            if (critterCount && !told) {
                told = true;
                char line[64];
                std::snprintf(line, sizeof(line), "animals: %u small ones about", critterCount);
                game_fp::note(line);
            }
        }
        game_allies::CrittersSeen out;
        if (const Vec3 about = wish.tracked[0] ? wish.palm[0] : wish.palm[1]; (wish.tracked[0] || wish.tracked[1]) && finite(about))
            for (unsigned k = 0; k < critterCount && out.count < std::size(out.at); ++k) {
                const auto actor = actorOf(critters[k].handle);
                const auto instance = actor ? value<uintptr_t>(actor) : 0;
                const Vec3 at_ = instance ? value<Vec3>(instance + 0x30) + Vec3{0, .1f, 0} : Vec3{NAN, 0, 0};
                if (finite(at_) && length(at_ - about) < 6 && critters[k].handle != heldCritters[0].who.handle &&
                    critters[k].handle != heldCritters[1].who.handle)
                    out.at[out.count++] = at_;
            }
        for (unsigned i = 0; i < 2; ++i) {
            auto& h = heldCritters[i];
            const auto held = h.who.handle ? actorOf(h.who.handle) : 0;
            if (h.who.handle && !held)
                h = {};
            if (h.who.handle && (h.falls || !wish.holds[i])) {
                if (!h.falls) {
                    h.falls = true;
                    h.velocity = finite(wish.fling[i]) ? limited(wish.fling[i], 14) : Vec3{};
                    h.floor = std::min(h.at.y, wish.floor);
                }
                h.velocity.y -= 9.8f * dt;
                h.at += h.velocity * dt;
                const bool flier = h.who.type == critterTypes[2] || h.who.type == critterTypes[3];
                const bool down = h.at.y <= h.floor;
                h.at.y = std::max(h.at.y, h.floor);
                const auto instance = value<uintptr_t>(held);
                if (instance && finite(h.at)) {
                    alignas(16) float m[16];
                    allies::Pose pose;
                    pose.position = h.at;
                    pose.forward = {0, 0, 1};
                    matrixOf(pose, 0, m);
                    place(h.who.handle, m);
                }
                if (down || flier || !finite(h.at)) {
                    if (const auto part = critterPart(h.who))
                        at<void(__fastcall*)(uintptr_t, bool)>(enableRva)(part, true);
                    h = {};
                }
                continue;
            }
            if (!wish.tracked[i] || !finite(wish.palm[i]))
                continue;
            if (!h.who.handle) {
                float best = 0;
                const Critter* whom{};
                Vec3 where{};
                for (unsigned k = 0; k < critterCount; ++k) {
                    const auto actor = actorOf(critters[k].handle);
                    const auto instance = actor ? value<uintptr_t>(actor) : 0;
                    if (!instance || critters[k].handle == heldCritters[1 - i].who.handle)
                        continue;
                    const Vec3 at_ = value<Vec3>(instance + 0x30) + Vec3{0, .08f, 0};
                    if (const float good = guns::pointed(wish.palm[i], wish.aim[i], at_, 9.f); good > best) {
                        best = good;
                        whom = &critters[k];
                        where = at_;
                    }
                }
                out.sees[i] = whom != nullptr;
                out.seenAt[i] = where;
                out.close[i] = whom && length(where - wish.palm[i]) < game_allies::critterReach;
                if (whom && wish.holds[i]) {
                    h.who = *whom;
                    h.from = where;
                    h.sinceMs = now;
                    if (const auto part = critterPart(h.who))
                        at<void(__fastcall*)(uintptr_t, bool)>(enableRva)(part, false);
                    game_fp::note("animals: one is in the hand");
                }
            }
            if (h.who.handle) {
                const float share = std::min(1.f, static_cast<float>(now - h.sinceMs) / 260.f);
                h.at = h.from + (wish.palm[i] - h.from) * (share * share * (3 - 2 * share));
                alignas(16) float m[16]{};
                const Vec3 rows[3]{cross(wish.up[i], wish.way[i]), wish.up[i], wish.way[i]};
                for (int k = 0; k < 3; ++k) {
                    m[k * 4] = rows[k].x;
                    m[k * 4 + 1] = rows[k].y;
                    m[k * 4 + 2] = rows[k].z;
                }
                m[12] = h.at.x;
                m[13] = h.at.y - .05f;
                m[14] = h.at.z;
                m[15] = 1;
                if (std::all_of(m, m + 16, [](float v) { return std::isfinite(v); }))
                    place(h.who.handle, m);
                out.has[i] = true;
            }
        }
        AcquireSRWLockExclusive(&critterLock);
        critterSeen = out;
        ReleaseSRWLockExclusive(&critterLock);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++faulty;
        heldCritters[0] = heldCritters[1] = {};
        critterCount = 0;
        game_fp::note("animals: they could not be held");
    }
}
// In the black suit all who are about are on him at once (the player: "if your
// black suit reinforcement gets called immediately"): every fight there is in
// this part of the town is turned on him as the first of them comes.
void stepAlarm(const allies::Exchange& e, uint64_t now) {
    static uint64_t quietSince{}, next{};
    static int calls{}, faulty{};
    __try {
        if (faulty > 1 || e.form != static_cast<uint32_t>(powers::Form::symbiote) || e.ridden.who || !heroNow) {
            calls = 0;
            quietSince = 0;
            return;
        }
        if (e.hushed || !e.fighters) {
            quietSince = quietSince ? quietSince : now;
            if (now - quietSince > 10000)
                calls = 0;
            return;
        }
        quietSince = 0;
        if (calls >= 3 || now < next)
            return;
        ++calls;
        next = now + 3500;
        const unsigned n = turnFights(heroNow);
        char line[96];
        std::snprintf(line, sizeof(line), "symbiote: the alarm, %u more fights turned on him", n);
        game_fp::note(line);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++faulty;
    }
}
void stepShooter(uint64_t now) {
    static uint64_t askedAt{};
    static int faulty{};
    __try {
        const int hand = shooterHand.load(std::memory_order_relaxed);
        if (hand < 0 || hand > 1 || !heroNow || faulty > 1) {
            if (shooterHandle && actorOf(shooterHandle))
                at<void(__fastcall*)(uint32_t)>(removeRva)(shooterHandle);
            shooterHandle = 0;
            return;
        }
        limbs::Joints joints;
        uintptr_t data{};
        const auto his = value<uintptr_t>(heroNow);
        if (!his || !jointsOf(heroNow, joints, data))
            return;
        const int joint = joints.hold[hand] >= 0 ? joints.hold[hand] : joints.limb[hand].end;
        float body[16]{};
        for (int k = 0; k < 16; ++k)
            body[k] = value<float>(his + static_cast<uintptr_t>(k) * 4);
        const auto place = limbs::Place::of(body);
        if (joint < 0 || !place.ok())
            return;
        const auto turned = [&](Vec3 v) { return place.x * v.x + place.y * v.y + place.z * v.z; };
        const auto row = [&](unsigned r) { return value<Vec3>(data + static_cast<uintptr_t>(joint) * 64 + r * 16); };
        const Vec3 x = normalized(turned(row(0))), y = normalized(turned(row(1))), z = normalized(turned(row(2))),
                   where = place.toWorld(row(3));
        if (!finite(x) || !finite(y) || !finite(z) || !finite(where) || length(where - place.at) > 3)
            return;
        alignas(16) float m[16]{x.x, x.y, x.z, 0, y.x, y.y, y.z, 0, z.x, z.y, z.z, 0, where.x, where.y, where.z, 1};
        auto actor = actorOf(shooterHandle);
        if (!actor) {
            const auto asset = assetOf(shooterPath);
            if (!asset) {
                if (now - askedAt > 1000) {
                    askedAt = now;
                    ask(shooterPath);
                }
                return;
            }
            shooterHandle = create(asset, m);
            actor = actorOf(shooterHandle);
            game_fp::note(actor ? "peter: a web shooter in his hand" : "peter: the web shooter could not be made");
            if (!actor) {
                shooterHandle = 0;
                ++faulty;
                return;
            }
        }
        if (const auto instance = value<uintptr_t>(actor))
            at<void(__fastcall*)(uintptr_t, const float*, uintptr_t)>(setMatrixRva)(instance, m, instance + 0x70);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++faulty;
        shooterHandle = 0;
    }
}
uintptr_t turnedOn{};
uint64_t turnedMs{};
int turnFaults{};
void stepTurn(uint64_t who, uint64_t now) {
    __try {
        if (turnFaults > 1 || (!who && !turnedOn) || (who == turnedOn && now - turnedMs < 1000))
            return;
        turnedMs = now;
        const auto on = who ? static_cast<uintptr_t>(who) : heroNow;
        const auto n = turnFights(on);
        if (n || who != turnedOn) {
            char line[96];
            std::snprintf(line, sizeof(line), "takeover: %u fights turned on %s", n, who ? "the body he is in" : "Spider-Man again");
            game_fp::note(line);
        }
        turnedOn = static_cast<uintptr_t>(who);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++turnFaults;
        turnedOn = 0;
        game_fp::note("takeover: the game refused to turn the fights");
    }
}
SRWLOCK rideLock = SRWLOCK_INIT;
ride::Wish rideWish;
ride::Seen rideSeen;
uint32_t rideStep{};
LARGE_INTEGER rideAt{};
bool step(bool inGame) {
    __try {
        const auto now = GetTickCount64();
        if (!inGame) {
            // A loading screen: what was there goes with its level.
            forgetSides();
            forgetGuests();
            turnedOn = 0;
            laid.clear();
            for (unsigned i = 0; i < tendril_rig::most; ++i) {
                tendrilHandle[i] = 0;
                native_body::tendrilActor(i, 0);
            }
            comers.clear();
            fightOn = {};
            training = 0;
            for (auto& t : trainees)
                t = {};
            for (auto& b : bursts)
                b = {};
            backMs = now + 900;
            std::fill(std::begin(thingHandles), std::end(thingHandles), 0u);
            return true;
        }
        stepThings(now);
        for (auto n = presses.exchange(0); n; --n)
            press();
        notTwice();
        allies::Exchange e;
        // A scene, a load, a journey across town: gone, and beside him again.
        const bool scene = sceneOn.load() && (!fightersNear || now - sceneMs.load() > 4500);
        if (scene)
            backMs = now + 500;
        const bool away = now < backMs;
        if (away != awayTold) {
            awayTold = away;
            if (wanted)
                game_fp::note(away ? "allies: gone for the scene" : "allies: back after the scene");
        }
        static uint32_t petesSeen{};
        if (const auto asks = peteAsks.load(); asks != petesSeen) {
            petesSeen = asks;
            wanted = (wanted & ~(1u << pete)) | (peteOut.load() << pete);
            askedMs = 0;
            game_fp::note(peteOut.load() ? "allies: Pete joins" : "allies: Pete leaves");
        }
        peteOut = (wanted >> pete) & 1u;
        // One against one: the two on his side stay out of it.
        e.wanted = away || training ? 0 : wanted;
        for (unsigned i = 0; i < rival::most; ++i)
            e.rivals[i] = trainees[i].beatenMs ? 0 : actorOf(trainees[i].handle);
        e.mirror = mirrorOn.load();
        e.balance = balanceOn.load();
        e.level = static_cast<uint32_t>(trainLevel.load());
        e.delay = static_cast<float>(mirrorMs.load()) * .001f;
        e.fenced = home;
        e.pulls = pullPresses.load();
        e.slams = slamPresses.load();
        e.form = formNow.load();
        e.power = powerNow.load();
        e.covers = coversNow.load();
        e.arms = armsActor.load() != 0;
        e.calls = calls.load();
        e.callAt = callAt.load();
        e.heading = {wayX.load(), 0, wayZ.load()};
        e.pace = paceNow.load();
        if (e.calls != callsTold) {
            callsTold = e.calls;
            say((wanted & 3u) ? speaker(static_cast<unsigned>(now)) : voiced, fight1 + static_cast<unsigned>(now / 16 % 5));
            game_fp::note("allies: called to a takedown");
        }
        stepDark(e, now);
        if (clipsFound[0]) {
            game_fp::note(clipsFound);
            clipsFound[0] = 0;
        }
        const bool waiting = std::any_of(comers.begin(), comers.end(), [](const Comer& c) { return !c.handle; });
        e.ring = !waiting ? 0.f : comers.front().street ? 11.f : 5.5f;
        e.aroundFight = waiting && comers.front().street;
        for (unsigned i = 0; i < rival::most; ++i)
            if (!waiting && ((training >> i) & 1u) && !trainees[i].handle)
                e.ring = 2.6f;
        askForGuests(e);
        AcquireSRWLockShared(&catLock);
        e.catThrows = catWish.throws;
        e.catItem = catWish.item;
        e.catFinishes = catWish.finishes;
        e.catFrom = catWish.from;
        e.catGoes = catWish.goes;
        e.catVictim = catWish.victim;
        ReleaseSRWLockShared(&catLock);
        AcquireSRWLockShared(&rideLock);
        e.ride = rideWish;
        e.eyes = gazeFrom;
        e.gaze = gazeWay;
        ReleaseSRWLockShared(&rideLock);
        const auto minds = exchange.load();
        if (!minds || minds(&e) != 0)
            return true;
        hereNow = e.here;
        ledgeNow = e.ledge;
        healthNow = e.health;
        ledgeMs = now;
        fightersNear = e.fighters != 0;
        closeNow = e.closeBy;
        talk(e, now);
        stepFoes(e, now);
        stepTraining(e, now);
        stepBlast(e, now);
        stepTendrils(now);
        stepCatOut(e, now);
        stepGuests(e, now);
        stepShooter(now);
        stepHeroSounds();
        stepGuns(e.ridden, e.form == static_cast<uint32_t>(powers::Form::symbiote), now);
        stepCritters(now);
        stepAlarm(e, now);
        AcquireSRWLockExclusive(&rideLock);
        rideSeen = e.ridden;
        quietNow = e.quiet;
        quietPoint = e.quietAt;
        if (e.step != rideStep) {
            rideStep = e.step;
            QueryPerformanceCounter(&rideAt);
        }
        ReleaseSRWLockExclusive(&rideLock);
        // Till he strikes one of them he is one of them.
        stepTurn(e.ridden.hostile ? e.ridden.who : 0, now);
        stepAlone(e, now);
        stepArms(e, now);
        stepFlight(e.ridden.flees, now);
        preyNow = e.prey;
        preyWatched = e.watched != 0;
        AcquireSRWLockExclusive(&boutLock);
        preySpot = e.preyAt;
        seenNow.energy = e.energy;
        seenNow.charge[0] = e.charge[0];
        seenNow.charge[1] = e.charge[1];
        seenNow.cloaked = e.cloaked != 0;
        seenNow.blows = e.powerBlows;
        seenNow.casts = e.casts;
        seenNow.castKind = e.castKind;
        seenNow.chainLeft = e.chainLeft;
        std::copy(e.tendril, e.tendril + 2, seenNow.tendril);
        seenNow.count = std::min<uint32_t>(e.strandCount, powers::mostStrands);
        std::copy(std::begin(e.strands), std::end(e.strands), std::begin(seenNow.strands));
        boutNow = {training != 0, e.knocked, e.launches, e.impacts, e.struck, e.blocked, e.recovered, e.impact};
        ReleaseSRWLockExclusive(&boutLock);
        if (e.step != stepSeen) {
            stepSeen = e.step;
            stepMs = now;
        }
        const float ahead = std::min(.05f, static_cast<float>(now - stepMs) * .001f);
        // Pete's other suit, at times of its own.
        static uint64_t changeMs{};
        if (!((wanted >> pete) & 1u)) {
            changeMs = 0;
            peteBlack = (now * 2654435761u >> 16 & 1u) != 0; // either, as he comes
        } else if (!changeMs)
            changeMs = now + 20000 + (now * 2654435761u >> 16) % 40000;
        else if (now > changeMs) {
            changeMs = now + 20000 + (now * 2654435761u >> 16) % 40000;
            peteBlack = !peteBlack.load();
            game_fp::note(peteBlack.load() ? "allies: Pete changes into the black suit" : "allies: Pete changes back");
        }
        const bool again = wanted && now - askedMs > 1500;
        if (again) {
            askedMs = now;
            ask(doublePath);
            for (unsigned i = 0; i < allies::count; ++i)
                ask(modelPath(i)); // all at once: each is there when he is called
            ask(peteBlack.load() ? modelPaths[pete] : peteBlackPath); // his next one
            for (unsigned i = 0; home && i < allies::count; ++i)
                ask(modelPath(i, true));
        }
        game_allies::Web lines[game_allies::mostWebs];
        unsigned count{};
        for (unsigned i = 0; i < allies::count; ++i) {
            auto& d = doubles[i];
            if (!((e.wanted >> i) & 1u)) {
                remove(d);
                continue;
            }
            const auto& pose = e.poses[i];
            if (!((e.here >> i) & 1u) || !finite(pose.position))
                continue;
            alignas(16) float m[16];
            matrixOf(pose, ahead, m);
            auto actor = actorOf(d.handle);
            if (!actor) {
                // Not there yet, or gone with the level he was in.
                d = {};
                const auto asset = assetOf(doublePath);
                if (!asset || !modelReady(i))
                    continue;
                d.handle = create(asset, m);
                d.bornMs = now;
                actor = actorOf(d.handle);
                char line[96];
                std::snprintf(line, sizeof(line), "allies: %s %s (%08x)", names[i],
                              actor ? "is in the city" : "could not be made", d.handle);
                game_fp::note(line);
                if (!actor)
                    continue;
            }
            // Into his suit; and again when the double copies the hero's.
            if (now - d.lookMs > 400) {
                d.lookMs = now;
                const bool face = home && modelReady(i, true);
                if (d.face != face)
                    d.dressed = 0;
                d.face = face;
                const auto his = assetId(modelPath(i, face));
                if (d.his != his) {
                    d.his = his;
                    d.dressed = 0;
                }
                if (modelOf(actor) != his && d.dressed < 12 && modelReady(i, face)) {
                    at<bool(__fastcall*)(uintptr_t, uint64_t)>(swapModelRva)(actor, his);
                    ++d.dressed;
                    d.played = 0;
                    char line[96];
                    std::snprintf(line, sizeof(line), "allies: %s put on (%u), model %s", names[i], d.dressed,
                                  modelOf(actor) == his ? "his" : "not his");
                    game_fp::note(line);
                }
            }
            const auto anim = animOf(actor);
            if (anim && !d.set) {
                d.set = true;
                alignas(16) uintptr_t out[2]{};
                at<void*(__fastcall*)(uintptr_t, void*, uint64_t, uint32_t, uint32_t)>(addSetRva)(
                    anim + 0xf0, out, assetId(traversalPath), 0, 0);
                game_fp::note(out[0] ? "allies: he has the swinging moves" : "allies: the swinging moves are not loaded");
            }
            if (anim && d.played != pose.play) {
                d.played = pose.play;
                play(anim, pose.clip, i);
                // Tricks at the pace of what time there is between two webs.
                if (!allies::strides(pose.clip))
                    at<void(__fastcall*)(uintptr_t, float, uint32_t)>(setRateRva)(
                        anim, allies::tricks(pose.clip) ? 1.35f : 1.f, 0);
            }
            // The game's own swing: one value says where on its arc he is, and
            // his whole body goes with it, each frame.
            if (anim && (allies::swings(pose.clip) || allies::kicks(pose.clip))) {
                const auto input = at<bool(__fastcall*)(uintptr_t, uint32_t, float)>(setInputRva);
                input(anim, nameHash("Swing_Angle2"), pose.phase);
                input(anim, nameHash("Swing_Time"), pose.phase);
                input(anim, nameHash("Swing_Angle"), pose.phase);
                for (const char* middle : {"Twist", "Bend", "Lean"})
                    input(anim, nameHash(middle), .5f);
            }
            // His feet at the pace he goes.
            if (anim && allies::strides(pose.clip)) {
                const auto g = static_cast<unsigned>(pose.clip) - static_cast<unsigned>(Clip::walk);
                const float pace = length(Vec3{pose.velocity.x, 0, pose.velocity.z});
                at<void(__fastcall*)(uintptr_t, float, uint32_t)>(setRateRva)(
                    anim, std::clamp(pace / gaitSpeeds[g], .6f, 1.6f), 0);
            }
            // For the log, now and then: where he is and what he does.
            if (now - d.toldMs > 4000 && told < 150) {
                d.toldMs = now;
                ++told;
                char line[128];
                std::snprintf(line, sizeof(line), "allies: %s clip %u at %.1f %.1f %.1f, %.1f from the hero, %.1f m/s, plays %u",
                              names[i], static_cast<unsigned>(pose.clip), pose.position.x, pose.position.y,
                              pose.position.z, length(pose.position - e.hero), length(pose.velocity), pose.play);
                game_fp::note(line);
            }
            if (const auto instance = value<uintptr_t>(actor))
                at<void(__fastcall*)(uintptr_t, const float*, uintptr_t)>(setMatrixRva)(instance, m, instance + 0x70);
            if (pose.webbed && d.dressed && finite(pose.anchor)) {
                // From the hand it is in, where his pose has that now.
                const auto place = limbs::Place::of(m);
                const auto instance = value<uintptr_t>(actor);
                const auto data = instance ? value<uintptr_t>(instance + 0xd8) : 0;
                limbs::Joints joints;
                const bool known = data && native_body::limbJoints(data, &joints);
                for (const unsigned hand : {0u, 1u}) { // the right, the left
                    if (!((pose.webbed >> hand) & 1u) || count >= game_allies::mostWebs)
                        continue;
                    const float across = hand ? -1.f : 1.f;
                    Vec3 from = place.toWorld({across * .16f, 2.05f, 0});
                    const auto wrist = joints.limb[(hand ? limbs::leftArm : limbs::rightArm) - 1].end;
                    if (known && wrist >= 0) {
                        const Vec3 there = place.toWorld(value<Vec3>(data + static_cast<uintptr_t>(wrist) * 64 + 48));
                        if (finite(there) && length(there - place.at) < 3.5f)
                            from = there;
                    }
                    lines[count++] = {from, pose.anchor + place.x * (pose.webbed == 3 ? across * .8f : 0.f)};
                }
            }
        }
        AcquireSRWLockExclusive(&webLock);
        std::copy(std::begin(lines), std::end(lines), std::begin(webLines));
        webCount = count;
        ReleaseSRWLockExclusive(&webLock);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// The prompts that pass by themselves (easy_prompts.hpp).
constexpr Check skipCheck{easy_prompts::skipRva, {0x8b, 0x05, 0xba, 0x15, 0x6e, 0x06, 0xd1, 0xe8, 0x24, 0x01, 0xc3, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc}};
constexpr Check heldCheck{easy_prompts::heldRva, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x49, 0x8b, 0xd8, 0xe8, 0xa2, 0xee, 0xff, 0xff, 0x0f, 0x54}};
constexpr Check downCheck{easy_prompts::downRva, {0x40, 0x53, 0x48, 0x81, 0xec, 0xb0, 0x00, 0x00, 0x00, 0x48, 0x8b, 0x01, 0x49, 0x8b, 0xd8, 0x41}};
using Skips = bool(__fastcall*)();
using Pressed = bool(__fastcall*)(void*, void*, const float*);
Skips originalSkips{};
Pressed originalHeld{}, originalDown{};
bool promptsEasy{};
bool __fastcall skips() {
    return easy_prompts::passes(reinterpret_cast<uintptr_t>(_ReturnAddress()) - base) || originalSkips();
}
bool __fastcall heldNow(void* input, void* action, const float* least) {
    return easy_prompts::holds(reinterpret_cast<uintptr_t>(_ReturnAddress()) - base) || originalHeld(input, action, least);
}
bool __fastcall downNow(void* input, void* action, const float* least) {
    return easy_prompts::holds(reinterpret_cast<uintptr_t>(_ReturnAddress()) - base) || originalDown(input, action, least);
}
void stepPrompts() {
    if (!promptsEasy)
        return;
    __try {
        auto* options = reinterpret_cast<uint32_t*>(base + easy_prompts::optionsRva);
        if (!(*options & easy_prompts::mashByHold))
            *options |= easy_prompts::mashByHold;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        promptsEasy = false;
    }
}
template <class F> bool hook(uintptr_t rva, void* detour, F& original) {
    const auto s = MH_Initialize();
    if (s != MH_OK && s != MH_ERROR_ALREADY_INITIALIZED)
        return false;
    const auto target = reinterpret_cast<void*>(base + rva);
    if (!original && MH_CreateHook(target, detour, reinterpret_cast<void**>(&original)) != MH_OK)
        return false;
    return MH_EnableHook(target) == MH_OK;
}
} // namespace

std::vector<uint8_t> game_allies::ownSound(const char* name) {
    char game[MAX_PATH]{}, settings[MAX_PATH]{};
    GetModuleFileNameA(nullptr, game, MAX_PATH);
    std::string with = game;
    with.resize(std::min(with.size(), with.find_last_of("\\/")));
    const DWORD n = GetEnvironmentVariableA("APPDATA", settings, MAX_PATH);
    const std::string kept = n && n < MAX_PATH ? std::string(settings) + "\\Spidy\\voices\\" : "";
    std::vector<Clip_> found;
    if (!readClip(with + "\\spidy_voices\\" + name, found) && !kept.empty())
        readClip(kept + name, found);
    const std::string line = std::string("sounds: the player's own ") + name + (found.empty() ? " is not there" : " is there");
    game_fp::note(line.c_str());
    return found.empty() ? std::vector<uint8_t>{} : std::vector<uint8_t>(found[0].wave.begin(), found[0].wave.end());
}
int game_allies::archived(const char* path, const char* what) {
    return archivedAs(assetId(path), 0, what);
}
bool game_allies::modelHere(const char* path, bool asks) {
    if (!ready)
        return true;
    __try {
        if (asks)
            ask(path);
        return at<bool(__fastcall*)(uint64_t)>(modelReadyRva)(assetId(path));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return true;
    }
}
void game_allies::install(uintptr_t gameBase) {
    base = gameBase;
    readVoices();
    ready = originalGadget ? std::all_of(std::begin(checks) + 1, std::end(checks), same)
                           : std::all_of(std::begin(checks), std::end(checks), same);
    if (ready && !gadgetHooked)
        gadgetHooked = hook(gadgetRva, reinterpret_cast<void*>(gadget), originalGadget);
    if (!promptsEasy && same(skipCheck) && same(heldCheck) && same(downCheck)) {
        promptsEasy = hook(easy_prompts::skipRva, reinterpret_cast<void*>(skips), originalSkips) &&
                      hook(easy_prompts::heldRva, reinterpret_cast<void*>(heldNow), originalHeld) &&
                      hook(easy_prompts::downRva, reinterpret_cast<void*>(downNow), originalDown);
        game_fp::note(promptsEasy ? "prompts: the mashed ones and the stick's pass by themselves" : "prompts: as the game has them");
    }
    if (!movieHooked && (originalMovie || same(movieCheck)))
        movieHooked = hook(movieRva, reinterpret_cast<void*>(movie), originalMovie);
    if (!archiveHooked && (originalArchive || same(archiveCheck)))
        archiveHooked = hook(archiveCheck.rva, reinterpret_cast<void*>(archive), originalArchive);
    game_fp::note(archiveHooked ? "home: Peter's things can be put up" : "home: Norman's things stay");
    game_fp::note(gadgetHooked ? "allies: the drone gadget calls the other two Spider-Men"
                               : "allies: not this game version, the gadget is as it was");
}
void game_allies::uninstall() {
    ready = false;
    if (guestTrial[0]) // closed in good order
        for (unsigned i = 0; i < guests::most; ++i)
            guestTrialSet(i, guestTrial[i] == '1' ? '0' : guestTrial[i]);
    if (petersThings.exchange(false))
        swapEntries(false);
    if (archiveHooked)
        MH_DisableHook(reinterpret_cast<void*>(base + archiveCheck.rva));
    archiveHooked = false;
    exchange = nullptr;
    if (gadgetHooked)
        MH_DisableHook(reinterpret_cast<void*>(base + gadgetRva));
    if (movieHooked)
        MH_DisableHook(reinterpret_cast<void*>(base + movieRva));
    gadgetHooked = movieHooked = false;
}
void game_allies::minds(unsigned long(__stdcall* call)(void*)) {
    exchange = call;
}
void game_allies::scene(bool on) {
    if (on != sceneOn.load()) {
        sceneMs = GetTickCount64();
        sceneOn = on;
    }
}
void game_allies::heading(Vec3 way) {
    wayX = way.x;
    wayZ = way.z;
}
void game_allies::pace(float share) {
    paceNow = share;
}
float game_allies::ledge() {
    return GetTickCount64() - ledgeMs.load() < 250 ? ledgeNow.load() : 99.f;
}
bool game_allies::here() {
    return ready && hereNow.load() != 0;
}
game_allies::GunsSeen game_allies::guns(const GunsWish& wish) {
    AcquireSRWLockExclusive(&gunLock);
    gunWish = wish;
    const auto out = gunSeen;
    ReleaseSRWLockExclusive(&gunLock);
    return out;
}
game_allies::CrittersSeen game_allies::hold(const CrittersWish& wish) {
    AcquireSRWLockExclusive(&critterLock);
    critterWish = wish;
    const auto out = critterSeen;
    ReleaseSRWLockExclusive(&critterLock);
    return out;
}
void game_allies::holdShooter(int hand) {
    shooterHand = hand;
}
float game_allies::heroHealth() {
    return GetTickCount64() - ledgeMs.load() < 250 ? healthNow.load() : -1.f;
}
void game_allies::gaze(Vec3 eyes, Vec3 look) {
    AcquireSRWLockExclusive(&rideLock);
    gazeFrom = eyes;
    gazeWay = look;
    ReleaseSRWLockExclusive(&rideLock);
}
uint64_t game_allies::quietPrey(Vec3& at) {
    if (!ready || !hereNow.load() || GetTickCount64() - ledgeMs.load() > 250)
        return 0;
    AcquireSRWLockShared(&rideLock);
    const auto who = quietNow;
    at = quietPoint;
    ReleaseSRWLockShared(&rideLock);
    return who;
}
bool game_allies::takedown(uint64_t enemy) {
    if (!ready || !enemy || !hereNow.load())
        return false;
    callAt = enemy;
    calls.fetch_add(1);
    return true;
}
void game_allies::goingHome() {
    lease.ask(GetTickCount64());
    swapped = 0;
    archiveAsked = 0;
    petersThings = true;
    const bool done = swapEntries(true);
    char line[112];
    std::snprintf(line, sizeof(line), "home: %s, %u entries (hook %s, table %s)", done ? "Peter's things go up" : "no swap",
                  changedCount, archiveHooked ? "on" : "off", archiveTable.load() ? "known" : "unknown");
    game_fp::note(line);
}
void game_allies::leftPlace() {
    endTraining("he left");
}
void game_allies::atHome(bool now) {
    lease.see(now, GetTickCount64());
    home = now;
    if (!lease.on && petersThings.exchange(false))
        swapEntries(false);
}
bool game_allies::fight(const foes::Fight& f) {
    if (!ready || !exchange.load() || fightOn.waves || !comers.empty() || training)
        return false;
    fightOn = f;
    fightWave = 0;
    wave(GetTickCount64());
    game_fp::note("foes: a fight is asked for");
    return true;
}
const char* game_allies::train(bool big) {
    if (!ready || !exchange.load() || fightOn.waves || !comers.empty())
        return "NOT NOW";
    // The first, the second, where there is room both, and none.
    const uint32_t mine = mineNow.load() & 3u;
    const uint32_t next = mine ? (training ? 0 : 3u & ~mine)
                               : training == 0 ? 1 : training == 1 ? 2 : training == 2 && big ? 3 : 0;
    if (!next) {
        endTraining("by the player");
        return "TRAINING OVER";
    }
    training = next;
    game_fp::note(next == 1 ? "training: the Raimi suit" : next == 2 ? "training: the Amazing suit" : "training: both");
    return next == 1 ? "TOBEY: FIGHT" : next == 2 ? "ANDREW: FIGHT" : "BOTH: FIGHT";
}
void game_allies::trainAs(bool mirror, int delayMs, int level, bool balance) {
    balanceOn = balance;
    mirrorOn = mirror;
    mirrorMs = delayMs;
    trainLevel = level;
}
game_allies::Bout game_allies::bout() {
    AcquireSRWLockShared(&boutLock);
    const auto out = boutNow;
    ReleaseSRWLockShared(&boutLock);
    return out;
}
uint64_t game_allies::prey(Vec3& at, bool& watched) {
    AcquireSRWLockShared(&boutLock);
    at = preySpot;
    ReleaseSRWLockShared(&boutLock);
    watched = preyWatched.load();
    return ready ? preyNow.load() : 0;
}
bool game_allies::enhancedAndrew() {
    return enhancedSuit() > 0;
}
void game_allies::ironArms(uint32_t actor) {
    armsActor = actor;
}
unsigned game_allies::enemiesClose() {
    return closeNow.load();
}
void game_allies::catThrow(unsigned item, Vec3 from, Vec3 goes) {
    AcquireSRWLockExclusive(&catLock);
    ++catWish.throws;
    catWish.item = item;
    catWish.from = from;
    catWish.goes = goes;
    catWish.held = 0;
    ReleaseSRWLockExclusive(&catLock);
}
void game_allies::catHold(unsigned item, Vec3 at) {
    AcquireSRWLockExclusive(&catLock);
    catWish.held = item;
    catWish.hand = at;
    ReleaseSRWLockExclusive(&catLock);
}
void game_allies::catFinish(uint64_t victim) {
    AcquireSRWLockExclusive(&catLock);
    ++catWish.finishes;
    catWish.victim = victim;
    catBusyUntil = GetTickCount64() + 500; // until the takedown itself says how long
    ReleaseSRWLockExclusive(&catLock);
}
bool game_allies::catBusy() {
    return GetTickCount64() < catBusyUntil.load();
}
game_allies::CatView game_allies::catView() {
    AcquireSRWLockShared(&catViewLock);
    const auto out = catViewNow;
    ReleaseSRWLockShared(&catViewLock);
    return out;
}
game_allies::CatSeen game_allies::catSeen() {
    AcquireSRWLockShared(&catLock);
    const auto out = catNowSeen;
    ReleaseSRWLockShared(&catLock);
    return out;
}
bool game_allies::callPete() {
    const bool comes = !peteOut.load();
    peteOut = comes ? 1u : 0u;
    ++peteAsks;
    return comes;
}
void game_allies::himself(uint32_t mask) {
    mineNow = mask;
}
void game_allies::sound(HeroSound what) {
    heroSounds.fetch_or(static_cast<uint32_t>(what));
}
void game_allies::dark(Dark what) {
    (what == Dark::take ? darkTakes : what == Dark::finisher ? darkFinishers : darkBlows).fetch_add(1);
}
void game_allies::powers(spidy::powers::Form form, spidy::powers::Power power, uint32_t covers) {
    coversNow = covers;
    formNow = static_cast<uint32_t>(form);
    powerNow = static_cast<uint32_t>(power);
}
game_allies::Seen game_allies::powersSeen() {
    AcquireSRWLockShared(&boutLock);
    const auto out = seenNow;
    ReleaseSRWLockShared(&boutLock);
    return out;
}
ride::Seen game_allies::ridden(const ride::Wish& wish) {
    LARGE_INTEGER now{}, each{};
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&each);
    AcquireSRWLockExclusive(&rideLock);
    rideWish = wish;
    auto out = rideSeen;
    // Where he is by now.
    const float age = rideAt.QuadPart ? static_cast<float>(now.QuadPart - rideAt.QuadPart) / each.QuadPart : 1.f;
    ReleaseSRWLockExclusive(&rideLock);
    if (!ready || !exchange.load() || age > .5f)
        return {};
    out.feet += out.velocity * std::clamp(age, 0.f, .04f);
    return out;
}
void game_allies::tendrils(unsigned count) {
    tendrilsWanted = std::min(count, tendril_rig::most);
}
void game_allies::slam() {
    slamPresses.fetch_add(1);
}
void game_allies::pullUp() {
    pullPresses.fetch_add(1);
}
void game_allies::update(uint64_t heroRecord, bool) {
    if (!ready)
        return;
    heroNow = heroRecord;
    stepPrompts();
    if (!step(heroRecord != 0) && ++faults >= 3) {
        ready = false; // not again this session
        AcquireSRWLockExclusive(&webLock);
        webCount = 0;
        ReleaseSRWLockExclusive(&webLock);
        game_fp::note("allies: the game refused them three times; off for this session");
    }
}
unsigned game_allies::talking() {
    return GetTickCount64() < talkersUntil.load() ? talkers.load() : 0u;
}
unsigned game_allies::webs(Web (&out)[mostWebs]) {
    AcquireSRWLockShared(&webLock);
    std::copy(std::begin(webLines), std::end(webLines), std::begin(out));
    const auto n = webCount;
    ReleaseSRWLockShared(&webLock);
    return n;
}
} // namespace spidy
