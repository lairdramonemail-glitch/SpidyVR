// The hero's outfit and enemies' weapons (game_extras.hpp).
#include "spidy/torn_suit.hpp"
#include "spidy/game_extras.hpp"
#include "spidy/guard_pose.hpp"
#include "spidy/game_allies.hpp"
#include "spidy/game_fp.hpp"
#include "spidy/game_time.hpp"
#include <MinHook.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <intrin.h>
#include <iterator>
#include <optional>
#include <windows.h>
using namespace spidy;

namespace {
struct Check {
    uintptr_t rva;
    unsigned char bytes[16];
};
constexpr uintptr_t systemRva = 0x7c34d98, configRva = 0x1f5de20, preloadRva = 0x1f5f2f0, giveRva = 0x1f5e2c0,
                    findInTableRva = 0x16799a0, findInListRva = 0x167ab40, dropRva = 0x5bb3d0, componentRva = 0x16798f0, slotRva = 0x2176d80,
                    entryRva = 0x2176da0, itemCountRva = 0x1f561c0, inventoryType = 0x7c34b40,
                    wornVtable = 0x38e5080, characterType = 0x6dd6130,
                    dropHelperType = 0x6d00190;
const Check outfitChecks[] = {
    {0x1f5e100, {0x48, 0x8b, 0x05, 0x91, 0x6c, 0xcd, 0x05, 0xc3, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc}},
    {configRva, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0x01, 0x48, 0x8b, 0xda, 0xff, 0x50, 0x78, 0x84}},
    {preloadRva, {0x40, 0x53, 0x55, 0x57, 0x41, 0x55, 0x48, 0x83, 0xec, 0x28, 0x48, 0x8b, 0xda, 0x48, 0x8b, 0xf9}},
    {giveRva, {0x48, 0x85, 0xd2, 0x0f, 0x84, 0xec, 0x05, 0x00, 0x00, 0x44, 0x89, 0x4c, 0x24, 0x20, 0x4c, 0x89}},
};
// What tells the suit he wears; without them the last one known is gone back to.
const Check wornChecks[] = {
    {componentRva, {0x8b, 0x11, 0x8b, 0xca, 0xc1, 0xe9, 0x14, 0x85, 0xc9, 0x74, 0x24, 0x81, 0xe2, 0xff, 0xff, 0x0f}},
    {slotRva, {0x8b, 0xc2, 0x48, 0x8d, 0x14, 0xc0, 0x48, 0x8b, 0x41, 0x38, 0x48, 0x8d, 0x04, 0xd0, 0xc3, 0xcc}},
    {entryRva, {0x8b, 0xc2, 0x48, 0x6b, 0xc0, 0x70, 0x48, 0x03, 0x41, 0x38, 0xc3, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc}},
    {itemCountRva, {0x40, 0x53, 0x55, 0x57, 0x48, 0x83, 0xec, 0x70, 0x48, 0x8b, 0x01, 0x4c, 0x8b, 0xc2, 0x48, 0x8d}},
    {findInTableRva, {0x44, 0x0f, 0xb7, 0x49, 0x08, 0x4c, 0x8b, 0xc2, 0x4c, 0x8b, 0x11, 0x41, 0xff, 0xc9, 0x49, 0xc1}},
    {findInListRva, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0xda, 0x48, 0x8b, 0xf9}},
};
// Whether people take him for Spider-Man, and the game's own setting of it.
const Check peopleChecks[] = {
    {0x917340, {0x48, 0x83, 0xec, 0x28, 0x48, 0x8d, 0x0d, 0x1d, 0x6b, 0x48, 0x05, 0xe8, 0x10, 0x92, 0xc8, 0x00}},
    {0xda6610, {0x48, 0x89, 0x5c, 0x24, 0x18, 0x57, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0xf9, 0x81, 0xfa, 0x15}},
    {findInTableRva, {0x44, 0x0f, 0xb7, 0x49, 0x08, 0x4c, 0x8b, 0xc2, 0x4c, 0x8b, 0x11, 0x41, 0xff, 0xc9, 0x49, 0xc1}},
    {findInListRva, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0xda, 0x48, 0x8b, 0xf9}},
};
const Check weaponChecks[] = {
    {dropRva, {0x40, 0x53, 0x56, 0x41, 0x54, 0x41, 0x56, 0x41, 0x57, 0x48, 0x81, 0xec, 0x80, 0x00, 0x00, 0x00}},
    {findInTableRva, {0x44, 0x0f, 0xb7, 0x49, 0x08, 0x4c, 0x8b, 0xc2, 0x4c, 0x8b, 0x11, 0x41, 0xff, 0xc9, 0x49, 0xc1}},
    {findInListRva, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0xda, 0x48, 0x8b, 0xf9}},
};
// The suits' loadouts: configs/masteritemloadoutlist/itemloadout_<name>.config.
const char* const suits[] = {
    "spiderman_upgraded", "spiderman1", "spiderman_classic", "spiderman_classic_damaged",
    "spiderman_classic_lightdamaged", "spiderman_2099", "spiderman_2099white", "spiderman_adi", "spiderman_aikman",
    "spiderman_amazingsuit", "spiderman_antiock", "spiderman_antiock_damaged", "spiderman_arachnidridersuit",
    "spiderman_bagman", "spiderman_cyborg", "spiderman_electroproof", "spiderman_fearitself", "spiderman_ffhstealth",
    "spiderman_final", "spiderman_futurefoundation", "spiderman_i20rthirdsuit", "spiderman_ironspider",
    "spiderman_iw", "spiderman_makeshift", "spiderman_mcu", "spiderman_mk1", "spiderman_mk2", "spiderman_mkiii",
    "spiderman_mkiv", "spiderman_mystery", "spiderman_negativezone", "spiderman_noir", "spiderman_punk",
    "spiderman_resilient", "spiderman_scarlet", "spiderman_scarlet2", "spiderman_secretwar", "spiderman_seminude",
    "spiderman_spiderclan", "spiderman_spidercop", "spiderman_spiderverse", "spiderman_spirit", "spiderman_stealth",
    "spiderman_suit_nwh", "spiderman_suit_nwhblack", "spiderman_uk", "spiderman_vintage", "spiderman_webbed",
    "spiderman_wrestler", "spidermanblack",
};
// Suits of mods the player has (asset_archive/Suits): what he wears may be one
// of them, and is what he goes back to. In small letters, as the game's ids are.
constexpr const char* modSuits[] = {"spiderman_reza_definitive_symbiote", "spiderman_tangotedstasmtwo",
                                    "spiderman_wendnarb", "spiderman_miles morales animations - access deniied",
                                    "spiderman_blackhedge", "spiderman_milesmoralesstsvmffsuit",
                                    "spiderman_andrew_g_static"};
// The game gives only the suits of its own list, so Reza's symbiote suit never
// came ("wrong suit", December 23): it is installed in the black suit's place.
constexpr const char* blackSuits[] = {"spidermanblack", "spiderman_blackhedge", "spiderman_reza_definitive_symbiote"};
// With the Stark suit on, or the Peter whose suit it is, the four buttons are no
// symbiote but the Iron Spider, until the next time (the player, December 24:
// "stark suit or new Peter turns into iron spider").
constexpr const char *starkSuit = "spiderman_mcu", *ironSuit = "spiderman_iw";
constexpr const char* civilianSuit = "spiderman_casual";
// The other Peter, whose suit that one is: other clothes, no symbiote. He is
// installed in the electrically insulated suit's place.
constexpr const char* secondPeter = "spiderman_electroproof";
bool secondThere() {
    static std::atomic<int> known{};
    if (!known.load())
        known = game_allies::archived("spidy/second_peter.config", "the other Peter");
    return known.load() > 0;
}
bool isSecond(const char* suit) {
    return suit && !std::strcmp(suit, secondPeter) && secondThere();
}
// The Iron Spider with his mask off: the suit on, and his face (the player, December
// 24: "take off the mask for that skin put Peter's face"). In the place of a suit
// that only the story's end has, torn, with his face as well.
constexpr const char* bareIron = "spiderman_antiock_damaged";
bool bareIronThere() {
    static std::atomic<int> known{};
    if (!known.load())
        known = game_allies::archived("spidy/iron_face.config", "the Iron Spider's face");
    return known.load() > 0;
}
bool isIron(const char* suit) {
    return suit && (!std::strcmp(suit, ironSuit) || (!std::strcmp(suit, bareIron) && bareIronThere()));
}
// What each of them is drawn with. A suit was put on as soon as its list of parts
// was there; with the model still on its way he was a box ("the Peter model turned
// into a box", December 24).
struct Drawn {
    const char *suit, *model;
};
constexpr Drawn drawnWith[] = {
    {civilianSuit, "characters/hero/hero_spiderman_photo/hero_spiderman_photo.model"},
    {secondPeter, "characters/hero/hero_peterparker/hero_peterparker_body_outdoor.model"},
    {secondPeter, "characters/hero/hero_peterparker/heads/hero_peterparker_head.model"},
    {"spidermanblack", "characters/hero/hero_blackhedge/hero_blackhedge.model"},
    {"spiderman_iw", "characters/hero/hero_spiderman_iw/hero_spiderman_iw.model"},
    {"spiderman_mcu", "characters/hero/hero_spiderman_mcu/hero_spiderman_mcu.model"},
    {bareIron, "characters/hero/hero_spiderman_antiock/hero_spiderman_antiock_damaged.model"},
    {"spiderman_classic", "characters/hero/hero_spiderman_classic/hero_spiderman_classic.model"},
    {"spiderman_classic_damaged", "characters/hero/hero_spiderman_classic/hero_spiderman_classic_damaged.model"},
    {"spiderman_classic_lightdamaged", "characters/hero/hero_spiderman_classic/hero_spiderman_classic_lightdamaged.model"},
};
// All the models of a suit are there.
bool drawable(const char* suit, bool asks) {
    bool all = true;
    for (const auto& d : drawnWith)
        if (!std::strcmp(d.suit, suit))
            all = game_allies::modelHere(d.model, asks) && all;
    return all;
}
// Miles with his mask off: Miles as the story has him, in his street clothes,
// installed in the Resilient suit's place ("put miles from the story as a
// playable suit", December 23; the "Unmasked Miles" mod was there before, which
// is another suit). An entry of our own says that he is there.
constexpr const char* bareMiles = "spiderman_resilient";
bool bareMilesThere() {
    static std::atomic<int> known{};
    if (!known.load())
        known = game_allies::archived("spidy/story_miles.config", "the story's Miles");
    return known.load() > 0;
}
// Black Cat (the player, December 24: "a playable black cat"): the Bag-Man
// suit's place, holding her, with an entry of our own that says so.
constexpr const char* catSuit = "spiderman_bagman";
bool catThere() {
    static std::atomic<int> known{};
    if (!known.load())
        known = game_allies::archived("spidy/black_cat.config", "Black Cat");
    return known.load() > 0;
}
constexpr size_t pathSize = 120;
using ConfigOf = uintptr_t(__fastcall*)(uintptr_t system, uint64_t id);
using Preload = void(__fastcall*)(uintptr_t system, const char* path);
using Give = void(__fastcall*)(uintptr_t system, uint64_t actor, uintptr_t config, uint32_t flags);
using Component = uintptr_t(__fastcall*)(const uint32_t* handle);
using Part = uintptr_t(__fastcall*)(uintptr_t of, uint32_t index);
using Count = int(__fastcall*)(uintptr_t inventory, uint64_t id);
using Find = uintptr_t(__fastcall*)(uintptr_t list, uintptr_t type);
using Drop = void(__fastcall*)(uintptr_t helper, const float* velocity, bool notify);

uintptr_t base{};
std::atomic<bool> outfits{}, weapons{};
bool wornKnown{};
std::atomic<bool> people{}, peterNow{}, bareNow{}; // bareNow: Miles, his mask off
std::atomic<bool> catNow{};
std::atomic<uint32_t> formIs{};
std::atomic<int> blackAsked{};
std::atomic<bool> blackOn{}, unseenNow{}, starkNow{}, ironOn{}, ironNow{}, secondNow{}, armsWanted{};
std::atomic<int> ironAsked{};
std::atomic<bool> tryGlass{}; // stepTry
std::atomic<uint64_t> provokedMs{};
std::atomic<uint64_t> hero{};
std::atomic<uint32_t> weaponsOut{}, outfitsOn{};
// What is asked: an outfit (1 civilian, 2 the suit), and weapons to drop.
std::atomic<uint32_t> wanted{};
SRWLOCK dropLock = SRWLOCK_INIT;
struct Ask {
    uint64_t record{};
    Vec3 velocity{};
};
Ask asks[4]{};
// The main thread's own.
char suitBefore[64]{}; // the suit to go back to
bool shirtGiven{}; // the shirt was the last outfit put on him here
// Peter's web shooters (web_shooters.hpp): how many times the shirt was chosen
// from the suits, here or in the game's own menu, and not by the mask.
std::atomic<uint32_t> shirtsChosen{};
std::atomic<bool> byMask{}, maskAllowed{true};
bool maskGave{};
uint64_t shirtMs{};
struct Change {
    char path[pathSize]{};
    char name[64]{};
    uint64_t id{};
    uint64_t since{}, asked{};
    bool on{};
} change;
bool suitMissed{}; // the last suit asked for never loaded
constexpr uint64_t settleMs = 350, giveUpMs = 6000;

uint64_t idOf(const char* path) {
    constexpr uint64_t poly = 0xC96C5795D7870F42ull;
    uint64_t c = poly;
    for (; *path; ++path) {
        c ^= static_cast<unsigned char>(*path);
        for (int k = 0; k < 8; ++k)
            c = c & 1 ? (c >> 1) ^ poly : c >> 1;
    }
    return (c >> 2) | 0x8000000000000000ull;
}
void pathOf(const char* name, char (&out)[pathSize]) {
    std::snprintf(out, sizeof(out), "configs/masteritemloadoutlist/itemloadout_%s.config", name);
}
bool same(const Check& c) {
    __try {
        return std::memcmp(reinterpret_cast<const void*>(base + c.rva), c.bytes, sizeof(c.bytes)) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool read(uintptr_t at, void* out, size_t n) {
    __try {
        if (at < 0x10000)
            return false;
        std::memcpy(out, reinterpret_cast<const void*>(at), n);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
uintptr_t loadoutSystem() {
    uintptr_t system{}, table{}, give{};
    return read(base + systemRva, &system, sizeof(system)) && system && read(system, &table, sizeof(table)) &&
                   read(table + 0x88, &give, sizeof(give)) && give == base + giveRva
               ? system
               : 0;
}
uintptr_t configOf(uintptr_t system, uint64_t id) {
    __try {
        return reinterpret_cast<ConfigOf>(base + configRva)(system, id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
bool preload(uintptr_t system, const char* path) {
    __try {
        reinterpret_cast<Preload>(base + preloadRva)(system, path);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool give(uintptr_t system, uint64_t actor, uintptr_t config) {
    __try {
        reinterpret_cast<Give>(base + giveRva)(system, actor, config, 0);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
uintptr_t componentOf(uint64_t record, uintptr_t type) {
    uint16_t tabled{};
    std::memcpy(&tabled, reinterpret_cast<const void*>(record + 0x88), sizeof(tabled));
    return tabled ? reinterpret_cast<Find>(base + findInTableRva)(record + 0x80, base + type)
                  : reinterpret_cast<Find>(base + findInListRva)(record + 0x58, base + type);
}
// The hero's worn vanity items (SunsetVanityEquippedInventory): one of the
// nine inventories his ItemInventoryManager has the handles of (1f5c1d0).
uintptr_t wornInventory(uint64_t record) {
    __try {
        const auto manager = componentOf(record, inventoryType);
        for (uint32_t i = 0; manager && i < 9; ++i) {
            const auto found =
                reinterpret_cast<Component>(base + componentRva)(reinterpret_cast<const uint32_t*>(manager + 0x108) + i);
            uintptr_t table{};
            if (found && read(found, &table, sizeof(table)) && table == base + wornVtable)
                return found;
        }
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
// How well what he wears fits a loadout: its items he wears count, then the
// ones he does not count against it. 0: he wears none of it.
int fits(uintptr_t worn, uintptr_t config) {
    __try {
        int n = 0, missing = 0;
        uint32_t parts{};
        std::memcpy(&parts, reinterpret_cast<const void*>(config + 0x40), sizeof(parts));
        for (uint32_t i = 0; i < parts && i < 32; ++i) {
            const auto part = reinterpret_cast<Part>(base + slotRva)(config, i);
            uint32_t entries{};
            std::memcpy(&entries, reinterpret_cast<const void*>(part + 0x40), sizeof(entries));
            for (uint32_t k = 0; k < entries && k < 32; ++k) {
                const auto entry = reinterpret_cast<Part>(base + entryRva)(part, k);
                uint64_t id{};
                std::memcpy(&id, reinterpret_cast<const void*>(entry + 0x2c), sizeof(id));
                if (!id)
                    continue;
                if (reinterpret_cast<Count>(base + itemCountRva)(worn, id) <= 0)
                    ++missing;
                else
                    ++n;
            }
        }
        return n ? std::max(n * 100 - missing, 1) : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
// Whether he wears all of the shirt; nothing when it cannot be told.
std::optional<bool> inShirt(uintptr_t system, uint64_t record) {
    if (!wornKnown || !system)
        return {};
    const auto worn = wornInventory(record);
    bool known{};
    for (const char* clothes : {civilianSuit, secondPeter}) {
        if (clothes == secondPeter && !secondThere())
            continue;
        char path[pathSize];
        pathOf(clothes, path);
        const auto config = worn ? configOf(system, idOf(path)) : 0;
        if (!config)
            continue;
        known = true;
        if (const int n = fits(worn, config); n > 0 && n % 100 == 0)
            return true;
    }
    if (!known)
        return {};
    return false;
}
bool busyNow();
// In the shirt people pass him by. The game forgets it with each new actor of
// his, and a suit can be put on in its own menu: looked at once a second.
void stepPeople() {
    static uint64_t nextMs{};
    static bool nobody{}, told{}, seen{}, suited{};
    static uint64_t whose{};
    const auto record = hero.load(std::memory_order_relaxed);
    const auto now = GetTickCount64();
    if (!record || now < nextMs)
        return;
    nextMs = now + 1000;
    if (record != whose) {
        whose = record;
        nobody = false;
    }
    // What he wears once it was ever seen to tell the shirt; until then, what
    // was last put on him here.
    const auto shirt = inShirt(loadoutSystem(), record);
    seen = seen || shirt.value_or(false);
    const bool plain = seen && shirt ? *shirt : shirtGiven;
    // Not given here: his choice in the game's menu, or a mission's, which has
    // him keep them.
    if (plain && !peterNow.load() && suited && !(shirtMs && now - shirtMs < 6000) && !busyNow())
        shirtsChosen.fetch_add(1);
    suited = suited || (shirt && !*shirt);
    peterNow = plain;
    // Nor do they come up to Miles, or to the black suit.
    const bool alone = plain || formIs.load() == static_cast<uint32_t>(powers::Form::miles) ||
                       formIs.load() == static_cast<uint32_t>(powers::Form::cat) || blackOn.load();
    if (alone == nobody && !alone)
        return;
    __try {
        const auto character = componentOf(record, characterType);
        if (!character)
            return;
        auto* reaction = reinterpret_cast<int32_t*>(character + 0x70);
        // A mission's own setting is left alone.
        if (alone && *reaction == -1)
            *reaction = 1;
        else if (!alone && nobody && *reaction == 1)
            *reaction = -1;
        if (alone != nobody || !told)
            game_fp::note(alone ? "people: he is nobody to them" : "people: he is Spider-Man again");
        told = true;
        nobody = alone;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        people = false;
    }
}
// The loadout he wears, by its fit; null when he wears nothing of any.
const char* wearing(uintptr_t system, uint64_t record, bool quiet = false) {
    if (!wornKnown)
        return nullptr;
    const auto worn = wornInventory(record);
    const char* best{};
    int most{}, loaded{};
    const auto look = [&](const char* name) {
        char path[pathSize];
        pathOf(name, path);
        const auto config = configOf(system, idOf(path));
        loaded += config != 0;
        const int n = worn && config ? fits(worn, config) : 0;
        if (n > most) {
            most = n;
            best = name;
        }
    };
    for (const char* name : suits)
        look(name);
    for (const char* name : modSuits)
        look(name);
    look(civilianSuit); // last: a tie is a suit's
    if (quiet)
        return best;
    char line[160];
    std::snprintf(line, sizeof(line), "outfit: he wears %s (fit %d; %d loadouts there, worn items %s)",
                  best ? best : "none known", most, loaded, worn ? "found" : "not found");
    game_fp::note(line);
    return best;
}
// The suit to go back to is kept beside Spidy's own settings, for a game
// saved and left in the shirt.
void keepSuit(bool save) {
    char folder[MAX_PATH]{};
    const DWORD n = GetEnvironmentVariableA("APPDATA", folder, MAX_PATH);
    if (!n || n >= MAX_PATH)
        return;
    char path[MAX_PATH + 32];
    std::snprintf(path, sizeof(path), "%s\\Spidy\\suit_before.txt", folder);
    const HANDLE file = CreateFileA(path, save ? GENERIC_WRITE : GENERIC_READ, FILE_SHARE_READ, nullptr,
                                    save ? CREATE_ALWAYS : OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return;
    DWORD size{};
    if (save) {
        WriteFile(file, suitBefore, static_cast<DWORD>(std::strlen(suitBefore)), &size, nullptr);
    } else {
        char text[sizeof(suitBefore)]{};
        ReadFile(file, text, sizeof(text) - 1, &size, nullptr);
        // Only a name this module knows.
        for (const char* name : suits)
            if (!std::strcmp(name, text))
                std::snprintf(suitBefore, sizeof(suitBefore), "%s", name);
        for (const char* name : modSuits)
            if (!std::strcmp(name, text))
                std::snprintf(suitBefore, sizeof(suitBefore), "%s", name);
    }
    CloseHandle(file);
}
// Who he is by his suit, looked at every two seconds; and the black suit
// (powers.hpp), asked for from the headset.
char blackBefore[64]{};
unsigned blackTry{};
void put(uintptr_t system, const char* name) {
    change = {};
    std::snprintf(change.name, sizeof(change.name), "%s", name);
    pathOf(change.name, change.path);
    change.id = idOf(change.path);
    change.since = GetTickCount64();
    change.on = preload(system, change.path);
}
std::atomic<bool> changing{}; // a suit is on its way (dressing())
// The classic suit tears under what he takes, and stays so, through Peter's
// clothes, any other suit and the next session, until he puts it on again at
// home, from the closet or the game's own menu (the player, December 23).
constexpr const char *wholeSuit = "spiderman_classic", *tornSuit = "spiderman_classic_damaged";
// The second tier (his, December 23: "there's 2 tiers to damaged Spidey we have
// the first add another"): the "Better Damaged Classic Suit" mod, installed in
// the lightly damaged one's place; an entry of our own says that it is there.
constexpr const char* worseSuit = "spiderman_classic_lightdamaged";
bool worseThere() {
    static std::atomic<int> known{};
    if (!known.load())
        known = game_allies::archived("spidy/torn_two.config", "the classic suit's second tier");
    return known.load() > 0;
}
torn_suit::Wear wear, wearMore;
bool inTorn{};
torn_suit::Mend mend;
bool inWhole{};
bool tornFile(wchar_t (&path)[MAX_PATH]) {
    const auto n = GetEnvironmentVariableW(L"APPDATA", path, MAX_PATH);
    return n && n < MAX_PATH - 32 && !wcscat_s(path, L"\\Spidy\\torn_suit.txt");
}
void keepTorn(unsigned stage) {
    wchar_t path[MAX_PATH]{};
    if (!tornFile(path))
        return;
    if (!stage) {
        DeleteFileW(path);
        return;
    }
    const auto file = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD size{};
        WriteFile(file, stage > 1 ? "2" : "1", 1, &size, nullptr);
        CloseHandle(file);
    }
}
unsigned keptTorn() {
    wchar_t path[MAX_PATH]{};
    if (!tornFile(path))
        return 0;
    const auto file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return 0;
    char stage{};
    DWORD size{};
    ReadFile(file, &stage, 1, &size, nullptr);
    CloseHandle(file);
    return size && stage == '2' ? 2 : 1; // empty: from before there were two
}
const char* tornNow() {
    return mend.stage() > 1 && worseThere() ? worseSuit : tornSuit;
}
void stepTorn(uintptr_t system, uint64_t now) {
    static uint64_t was{};
    const float dt = was ? static_cast<float>(now - was) * .001f : 0.f;
    was = now;
    const float left = game_allies::heroHealth();
    const bool first = !change.on && wear.update(dt, inWhole && !mend.torn(), left);
    const bool second = !change.on && wearMore.update(dt, inTorn && mend.stage() == 1 && worseThere(), left);
    if (!first && !second)
        return;
    mend.tear(second ? 2 : 1);
    keepTorn(mend.stage());
    inWhole = inTorn = false;
    put(system, tornNow());
    game_allies::sound(game_allies::HeroSound::hurt);
    game_fp::note(second ? "classic suit: torn worse" : "classic suit: torn");
}
// Seen in it, whole, every two seconds.
void wearsWhole(uintptr_t system) {
    static bool asked{};
    if (!asked) {
        asked = true;
        if (const auto stage = keptTorn())
            mend.tear(stage);
    }
    switch (mend.puts(game_extras::atHome())) {
    case torn_suit::Mend::Now::mended:
        keepTorn(0);
        game_fp::note("classic suit: put on again at home, and whole");
        break;
    case torn_suit::Mend::Now::stillTorn:
        inWhole = false;
        put(system, tornNow());
        game_fp::note("classic suit: still torn, he has not been home for it");
        break;
    default:
        break;
    }
}
// The one of the other two whose suit this is: the webbed one is the first's, the
// Amazing ones the second's, and the Future Foundation one when the "Enhanced
// TASM 2" mod dresses it.
uint32_t sameAs(const char* suit) {
    const auto is = [&](const char* name) { return !std::strcmp(suit, name); };
    if (is("spiderman_webbed"))
        return 1;
    return is("spiderman_amazingsuit") || is("spiderman_tangotedstasmtwo") || is("spiderman_andrew_g_static") ||
                   (is("spiderman_futurefoundation") && game_allies::enhancedAndrew())
               ? 2
               : 0;
}
// The Iron Arms. The game's suit powers run in one object ([70957c0]): the power
// equipped is an item's id at +d070; cc9910 starts it, cc9310 ends it, cc90e0
// says whether one may start; what is left of it is at +d0f8 (of +d100), the
// wait after it at +d0fc, the one running at +d110 (0: none). Every item it
// knows is in the table at +8808 {ids, entries, ., size, ., stride}: an entry's
// first word is a node, whose first is the definition (its name at +8) and whose
// second has at +4 whether he owns it. His own power stays the one equipped:
// the id is put there for the call alone, and nothing of it is saved.
constexpr uintptr_t playerItems = 0x70957c0, startPowerRva = 0xcc9910, endPowerRva = 0xcc9310, mayPowerRva = 0xcc90e0;
const Check powerChecks[] = {
    {startPowerRva, {0x40, 0x53, 0x56, 0x41, 0x56, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0xf1, 0x48, 0x89, 0x7c, 0x24}},
    {endPowerRva, {0x48, 0x89, 0x5c, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57, 0x48, 0x83, 0xec, 0x20, 0x48}},
    {mayPowerRva, {0x48, 0x89, 0x5c, 0x24, 0x18, 0x57, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0xda, 0x48, 0x85, 0xd2}},
};
bool ironArmsName(const char* name) {
    char low[64]{};
    for (unsigned i = 0; name[i] && i + 1 < sizeof(low); ++i)
        low[i] = name[i] >= 'A' && name[i] <= 'Z' ? static_cast<char>(name[i] + 32) : name[i];
    const bool arms = std::strstr(low, "arm") && !std::strstr(low, "armor") && !std::strstr(low, "armour");
    return (arms && (std::strstr(low, "iron") || std::strstr(low, "metal") || std::strstr(low, "spider") || std::strstr(low, "mech"))) ||
           std::strstr(low, "ironspider") || std::strstr(low, "iron_spider") || std::strstr(low, "waldo");
}
// The id of the Iron Arms, once they are known: 0 none. owned: he has them.
uint64_t ironArms(uintptr_t items, bool& owned) {
    uintptr_t ids{}, entries{};
    int32_t size{}, stride{};
    if (!read(items + 0x8808, &ids, 8) || !read(items + 0x8810, &entries, 8) || !read(items + 0x881c, &size, 4) ||
        !read(items + 0x8828, &stride, 4) || !ids || !entries || size <= 0 || size > 0x10000 || stride < 8 || stride > 0x100)
        return 0;
    static bool told{};
    uint64_t found{};
    unsigned seen{};
    for (int32_t i = 0; i < size; ++i) {
        uint64_t id{};
        uintptr_t node{}, definition{}, name{}, state{};
        char text[64]{};
        uint8_t has{};
        int32_t kind{};
        if (!read(ids + i * 8ull, &id, 8) || !id || !read(entries + static_cast<uint64_t>(i) * stride, &node, 8) || !node ||
            !read(node, &definition, 8) || !definition || !read(definition + 8, &name, 8) || !name || !read(name, text, 48) ||
            !read(node + 8, &state, 8) || !state || !read(state + 4, &has, 1) || !read(definition + 0x1d0, &kind, 4))
            continue;
        ++seen;
        if (!told && kind == 1) {
            char line[128];
            std::snprintf(line, sizeof(line), "powers: %s %s", text, has ? "(his)" : "(not yet)");
            game_fp::note(line);
        }
        if (ironArmsName(text) && (!found || has)) {
            found = id;
            owned = has != 0;
        }
    }
    if (!told && seen) {
        told = true;
        char line[96];
        std::snprintf(line, sizeof(line), "powers: %u items, the Iron Arms %s", seen, !found ? "not among them" : owned ? "his" : "not his yet");
        game_fp::note(line);
    }
    return found;
}
int ironPower = 0; // 1 it can be done; -1 not
uint64_t ironId{}, ironMs{};
bool ironRuns{};
unsigned ironTries{};
bool withPower(uintptr_t items, uint64_t id, uintptr_t rva) {
    auto* equipped = reinterpret_cast<uint64_t*>(items + 0xd070);
    const uint64_t his = *equipped;
    *equipped = id;
    __try {
        reinterpret_cast<void(__fastcall*)(uintptr_t)>(base + rva)(items);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *equipped = his;
        ironPower = -1;
        game_fp::note("iron spider: its power failed, the suit alone");
        return false;
    }
    *equipped = his;
    return true;
}
// A second power beside the one the game's object runs (the player, December 24:
// "iron spider suit is bullet proof bullets bounce right off"; "if it does
// conflict he's not bulletproof he's stun proof"): the game's own that sends
// bullets back (skill_vibranium_alloy), else its defense against electricity
// (skill_electric_defense). Each power is a part of the hero's of its own; only
// the object's note of which one runs is single. So that note is put aside for the
// start and the end, and this one's kept here; one it refuses, or that is not on
// a moment later, gives way to the other.
constexpr uint64_t reflectSkill = 0x8d15cb9128e6cca1ull, stunSkill = 0xb3f2053d20ab8121ull;
constexpr uintptr_t perkOfRva = 0x16798f0, armsPartType = 0x6dcd7c0;
const Check perkCheck{perkOfRva, {0x8b, 0x11, 0x8b, 0xca, 0xc1, 0xe9, 0x14, 0x85, 0xc9, 0x74, 0x24, 0x81, 0xe2, 0xff, 0xff, 0x0f}};
struct Beside {
    uint32_t handle{}, id[2]{};
};
Beside beside;
// The bullets' power lights the suit up and hums for as long as it is on, which here
// is always (the player, December 24: "the glow doesn't go away until the arms come
// out", "the bullet proof sound cue plays the entire time"). So both are for the
// bullets that hit: "we can add the glow when bullets hit us it stays on for a few
// seconds". The light is set by the game's own step of it (cca920) with the power as
// far in as asked; the hum by the game's own word that a power is on or off (bc50b0,
// bc5010); that a bullet was turned back is what sends it (c91b30).
constexpr uintptr_t glowRva = 0xcca920, humOnRva = 0xbc50b0, humOffRva = 0xbc5010, perkConfigRva = 0x1f513f0, turnedRva = 0xc91b30;
const Check glowCheck{glowRva, {0x48, 0x83, 0xec, 0x58, 0xf3, 0x0f, 0x10, 0x81, 0xf8, 0xd0, 0x00, 0x00, 0x0f, 0x29, 0x74, 0x24}};
const Check humChecks[] = {
    {humOnRva, {0x48, 0x85, 0xd2, 0x0f, 0x84, 0x9e, 0x00, 0x00, 0x00, 0x4c, 0x8b, 0xdc, 0x53, 0x48, 0x83, 0xec}},
    {humOffRva, {0x48, 0x8b, 0xc4, 0x53, 0x48, 0x83, 0xec, 0x70, 0x80, 0xb9, 0xcc, 0x01, 0x00, 0x00, 0x00, 0x48}},
    {perkConfigRva, {0x48, 0x83, 0xec, 0x28, 0x48, 0x8b, 0x01, 0xff, 0x90, 0x08, 0x01, 0x00, 0x00, 0x49, 0xb8, 0x00}},
};
const Check turnedCheck{turnedRva, {0x40, 0x55, 0x53, 0x56, 0x57, 0x48, 0x8d, 0xac, 0x24, 0xe8, 0xfc, 0xff, 0xff, 0x48, 0x81, 0xec}};
std::atomic<uint64_t> turnedMs{};
using Turned = void(__fastcall*)(uintptr_t, uintptr_t);
Turned originalTurned{};
void __fastcall bulletTurned(uintptr_t shooter, uintptr_t hit) {
    turnedMs = GetTickCount64();
    originalTurned(shooter, hit);
}
void besideGlow(uintptr_t items, float level) {
    static int can{};
    if (!can)
        can = same(glowCheck) ? 1 : -1;
    if (can < 0)
        return;
    auto* f = reinterpret_cast<float*>(items + 0xd0f4); // light, left, wait, whole, wait's, in, out
    float kept[7];
    std::memcpy(kept, f, sizeof(kept));
    __try {
        f[0] = -1;
        f[1] = level;
        f[3] = level + 1;
        f[5] = f[6] = 1;
        reinterpret_cast<void(__fastcall*)(uintptr_t)>(base + glowRva)(items);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        can = -1;
    }
    std::memcpy(f, kept, sizeof(kept));
}
void besideHum(bool on) {
    static int can{};
    if (!can)
        can = std::all_of(std::begin(humChecks), std::end(humChecks), same) ? 1 : -1;
    if (can < 0 || !beside.handle)
        return;
    __try {
        const auto perk = reinterpret_cast<uintptr_t(__fastcall*)(const uint32_t*)>(base + perkOfRva)(&beside.handle);
        if (!perk)
            return;
        if (on)
            reinterpret_cast<void(__fastcall*)(uintptr_t, uintptr_t)>(base + humOnRva)(
                perk, reinterpret_cast<uintptr_t(__fastcall*)(uintptr_t)>(base + perkConfigRva)(perk));
        else
            reinterpret_cast<void(__fastcall*)(uintptr_t)>(base + humOffRva)(perk);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        can = -1;
    }
}
// Every step while the suit's power is on: lit from a bullet on, three seconds.
void besideLight(uintptr_t items, uint64_t now) {
    constexpr float stays = 2.2f, fades = .8f;
    static float was = -1;
    static bool hums{};
    static uint64_t next{};
    static unsigned told{};
    const auto hit = turnedMs.load(std::memory_order_relaxed);
    const float level = hit ? std::clamp((stays + fades - (now - std::min(now, hit)) * .001f) / fades, 0.f, 1.f) : 0.f;
    if (level > 0 && !hums) {
        besideHum(hums = true);
        if (++told < 6)
            game_fp::note("iron spider: a bullet turned back, the suit lights up");
    } else if (level <= 0 && (hums || now >= next)) {
        // Again now and then: a new actor of his hums anew.
        besideHum(hums = false);
    }
    if (level != was || now >= next) {
        besideGlow(items, level);
        was = level;
        next = now + 500;
    }
}
int besideStage{}; // 0 the bullets, 1 the stun, 2 neither here
unsigned besideTries{};
uint64_t besideMs{};
constexpr uintptr_t runs = 0xd0f4;
constexpr size_t runsSize = 0xd11c - 0xd0f4;
bool besideOn() {
    if (!beside.handle)
        return false;
    const auto perk = reinterpret_cast<uintptr_t(__fastcall*)(const uint32_t*)>(base + perkOfRva)(&beside.handle);
    return perk && *reinterpret_cast<const uint8_t*>(perk + 0x1cd) != 0;
}
// Starts the power (its id), or ends the one kept. False: it faulted.
bool besideDo(uintptr_t items, uint64_t id, bool start) {
    uint8_t kept[runsSize];
    auto* at = reinterpret_cast<uint8_t*>(items + runs);
    auto* equipped = reinterpret_cast<uint64_t*>(items + 0xd070);
    const uint64_t his = *equipped;
    std::memcpy(kept, at, sizeof(kept));
    bool fine = true;
    __try {
        *equipped = id;
        auto* running = reinterpret_cast<uint32_t*>(items + 0xd110);
        if (start)
            running[0] = running[1] = running[2] = 0;
        else
            std::memcpy(running, &beside, sizeof(beside));
        reinterpret_cast<void(__fastcall*)(uintptr_t)>(base + (start ? startPowerRva : endPowerRva))(items);
        if (start)
            std::memcpy(&beside, running, sizeof(beside));
        else
            beside = {};
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fine = false;
        beside = {};
    }
    std::memcpy(at, kept, sizeof(kept));
    *equipped = his;
    return fine;
}
void stepBeside(uintptr_t items, bool wanted, uint64_t now) {
    if (now < besideMs || besideStage > 1)
        return;
    besideMs = now + 500;
    const uint64_t id = besideStage ? stunSkill : reflectSkill;
    const bool on = besideOn();
    if (!wanted) {
        if (on && !besideDo(items, id, false))
            besideStage = 2;
        beside = {};
        besideTries = 0;
        return;
    }
    if (on) {
        if (besideTries < 100) {
            besideTries = 100;
            game_fp::note(besideStage ? "iron spider: stun proof" : "iron spider: bulletproof");
        }
        return;
    }
    if (besideTries >= 100)
        besideTries = 1; // a new actor of his, a load: once more
    if (besideTries >= 3) {
        game_fp::note(besideStage ? "iron spider: not stun proof either, he may not have it yet"
                                  : "iron spider: the bullets' power did not stay on; stun proof instead");
        ++besideStage;
        besideTries = 0;
        return;
    }
    ++besideTries;
    const bool started = besideDo(items, id, true);
    besideHum(false);
    besideGlow(items, 0);
    if (!started) {
        game_fp::note(besideStage ? "iron spider: stun proof failed; off for this session"
                                  : "iron spider: bulletproof failed; stun proof instead");
        ++besideStage;
        besideTries = 0;
    }
}
// The arms' actor, for what they do in a fight; 0 while they are in.
uint32_t armsHandle(uint64_t record) {
    const auto part = record ? componentOf(record, armsPartType) : 0;
    return part ? *reinterpret_cast<const uint32_t*>(part + 0xc0) : 0;
}
void stepIron(uint64_t now) {
    __try {
        if (ironPower < 0)
            return;
        if (!ironPower) {
            if (!ironOn.load())
                return;
            ironPower = std::all_of(std::begin(powerChecks), std::end(powerChecks), same) ? 1 : -1;
            if (ironPower < 0) {
                game_fp::note("iron spider: not this game version, the suit alone");
                return;
            }
        }
        const auto items = base + playerItems;
        auto* left = reinterpret_cast<float*>(items + 0xd0f8);
        auto* wait = reinterpret_cast<float*>(items + 0xd0fc);
        const auto running = [&] {
            return *reinterpret_cast<const uint32_t*>(items + 0xd110) != 0;
        };
        const bool worn = ironOn.load() && ironNow.load() && !ironAsked.load() && !change.on;
        static int perks{};
        if (!perks)
            perks = same(perkCheck) ? 1 : -1;
        if (perks > 0 && (worn || !ironOn.load() || !ironNow.load()))
            stepBeside(items, worn, now);
        if (perks > 0 && worn && !besideStage && besideTries >= 100)
            besideLight(items, now);
        game_allies::ironArms(ironRuns && armsWanted.load() ? armsHandle(hero.load(std::memory_order_relaxed)) : 0);
        if (!ironOn.load() || !armsWanted.load()) {
            if (ironRuns) {
                ironRuns = false;
                ironTries = 0;
                if (running()) {
                    withPower(items, ironId, endPowerRva);
                    *wait = 0; // his own power has not been used
                }
                game_fp::note("iron spider: the arms are in");
            }
            return;
        }
        if (ironRuns && running()) {
            // For as long as the suit is on.
            *left = std::max(*reinterpret_cast<const float*>(items + 0xd100), 10.f);
            return;
        }
        if (!worn || now < ironMs || ironTries > 40)
            return;
        ironMs = now + 700;
        bool owned{};
        ironId = ironId ? ironId : ironArms(items, owned);
        if (!ironId) {
            ironTries = 100;
            game_fp::note("iron spider: the arms are not known here, the suit alone");
            return;
        }
        const char* why = "";
        if (!reinterpret_cast<bool(__fastcall*)(uintptr_t, const char**)>(base + mayPowerRva)(items, &why))
            return; // a scene, a perch the game keeps him in
        ++ironTries;
        *left = *wait = 0;
        withPower(items, ironId, startPowerRva);
        const bool on = running();
        if (on != ironRuns || ironTries == 1)
            game_fp::note(on ? "iron spider: the arms are out" : "iron spider: the arms did not come");
        ironRuns = on;
        if (on)
            ironTries = 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ironPower = -1;
        game_fp::note("iron spider: its power failed, the suit alone");
    }
}
// "System loading": what his mask's display does as he first puts it on in the
// game's opening (the player, December 24: "when I go iron spider I want that pop
// up"). Three of the game's own: its pictures loaded (733870), shown and played
// (7338c0), and taken away with them (7339c0).
constexpr uintptr_t bootLoadRva = 0x733870, bootShowRva = 0x7338c0, bootHideRva = 0x7339c0;
const Check bootChecks[] = {
    {bootLoadRva, {0xba, 0x07, 0x00, 0x00, 0x00, 0x48, 0x8d, 0x0d, 0x64, 0x03, 0x66, 0x06, 0xe9, 0x4f, 0xdf, 0x0c}},
    {bootShowRva, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x81, 0xec, 0x80, 0x00, 0x00, 0x00, 0x0f, 0x29, 0x74}},
    {bootHideRva, {0x48, 0x83, 0xec, 0x48, 0xe8, 0x87, 0xd3, 0x5e, 0x01, 0x48, 0x8b, 0xc8, 0x48, 0x8d, 0x15, 0x05}},
};
std::atomic<int> bootAsked{};
std::atomic<bool> bootOn{};
void stepBoot(uint64_t now) {
    static int can{}, stage{}; // 0 nothing, 1 its pictures on their way, 2 playing
    static uint64_t since{};
    constexpr uint64_t loads = 600, plays = 2900;
    const auto call = [](uintptr_t rva) {
        reinterpret_cast<void(__fastcall*)()>(base + rva)();
    };
    const int ask = bootAsked.exchange(0);
    if (can < 0)
        return;
    __try {
        if (ask == 1 && !can) {
            can = std::all_of(std::begin(bootChecks), std::end(bootChecks), same) ? 1 : -1;
            if (can < 0) {
                game_fp::note("system loading: not this game version");
                return;
            }
        }
        if (ask == 1 && !stage) {
            call(bootLoadRva);
            stage = 1;
            since = now;
            bootOn = true;
        } else if (stage == 1 && now - since >= loads) {
            call(bootShowRva);
            stage = 2;
            since = now;
            game_fp::note("system loading: shown");
        } else if (stage == 2 && (ask == 2 || now - since >= plays)) {
            call(bootHideRva);
            stage = 0;
            bootOn = false;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        can = -1;
        bootOn = false;
        game_fp::note("system loading: the game refused it; off for this session");
    }
}
// Camouflaged, he is see-through (the player, December 24: "his body is
// transparent giving the illusion of being invisible"): what a drawn body has at
// +bd, 0 whole to 255 gone, with which the game makes glass of the crowd close by
// (dc9675). Set each frame, as the game's own cameras set it too.
// The hero's own camera sets it to whole again after that, each frame (c9dfac: he
// fades as it comes close to him), and nothing was seen of it (the player, December
// 24: "no change to look but it works on enemies"). So it is set as he is drawn.
constexpr float glassMost = .82f, glassSeconds = .45f;
std::atomic<uintptr_t> glassBody{};
std::atomic<uint8_t> glassNow{};
std::atomic<uint32_t> glassDrawn{}, glassUndone{};
void stepGlass(uint64_t now) {
    static uint64_t last{};
    static float glass{};
    static bool off{};
    const float dt = last ? std::min((now - last) * .001f, .1f) : 0.f;
    last = now;
    if (off)
        return;
    const bool on = unseenNow.load(std::memory_order_relaxed) || tryGlass.load(std::memory_order_relaxed);
    static bool told{};
    if (!told && glassDrawn.load() > 200) {
        told = true;
        char line[96];
        std::snprintf(line, sizeof(line), "miles: drawn see-through (made whole in between %u of %u times)", glassUndone.load(),
                      glassDrawn.load());
        game_fp::note(line);
    }
    if (!on && glass <= 0) {
        glassBody = 0;
        return;
    }
    glass = std::clamp(glass + (on ? dt : -dt) / glassSeconds * glassMost, 0.f, glassMost);
    __try {
        const auto record = hero.load(std::memory_order_relaxed);
        uintptr_t body{};
        uint8_t gone{};
        if (!record || !read(record, &body, sizeof(body)) || body < 0x10000 || !read(body + 0x5f, &gone, 1) || gone)
            return;
        *reinterpret_cast<uint8_t*>(body + 0xbd) = static_cast<uint8_t>(glass * 255);
        glassNow = static_cast<uint8_t>(glass * 255);
        glassBody = glass > 0 ? body : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        off = true;
        glassBody = 0;
        game_fp::note("miles: his body cannot be made see-through; off for this session");
    }
}
void stepForm() {
    static uint64_t next{};
    static bool wasMiles{};
    const auto now = GetTickCount64();
    const auto system = loadoutSystem();
    const auto record = hero.load(std::memory_order_relaxed);
    if (!system || !record)
        return;
    if (const int ask = blackAsked.load(); ask && !change.on) {
        blackAsked = 0;
        const char* worn = wearing(system, record);
        if (ask == 1) {
            std::snprintf(blackBefore, sizeof(blackBefore), "%s", worn ? worn : suits[0]);
            blackTry = 0;
            put(system, blackSuits[0]);
        } else {
            put(system, blackBefore[0] ? blackBefore : suits[0]);
        }
        next = now + 3000;
    }
    // The player's own black suit is not there: the game's.
    if (blackOn.load() && suitMissed && blackTry + 1 < std::size(blackSuits) && !change.on) {
        suitMissed = false;
        put(system, blackSuits[++blackTry]);
        game_fp::note("symbiote: that suit is not installed, the game's own black one");
    }
    if (const int ask = ironAsked.exchange(0); ask) {
        if (change.on) {
            ironAsked = ask; // once the other suit is on him
        } else {
            if (ask == 2 || !ironNow.load()) {
                put(system, ask == 1 ? ironSuit : starkSuit);
                next = now + 1500;
            }
        }
    }
    stepIron(now);
    stepTorn(system, now);
    if (now < next)
        return;
    next = now + 2000;
    const char* worn = wearing(system, record, true);
    inWhole = worn && !change.on && !std::strcmp(worn, wholeSuit);
    if (inWhole)
        wearsWhole(system);
    inTorn = worn && !change.on && !std::strcmp(worn, tornSuit);
    // The Iron Spider is over with any other suit put on.
    static int notIron{};
    notIron = ironOn.load() && worn && !change.on && !isIron(worn) ? notIron + 1 : 0;
    if (notIron >= 3) {
        ironOn = false;
        game_fp::note("iron spider: another suit was put on");
    }
    starkNow = worn && !std::strcmp(worn, starkSuit);
    ironNow = isIron(worn);
    // The two Peters and what they turn into are kept at hand, the menu's choice of
    // one too.
    if (static uint64_t keptMs{}; now - keptMs > 20000) {
        keptMs = now;
        for (const char* one : {civilianSuit, secondPeter, blackSuits[0], ironSuit})
            drawable(one, true);
    }
    secondNow = isSecond(worn);
    // A mission failed, a load: the game has put his saved suit back on, and he was
    // the symbiote (the player, December 24: "when I fail a mission as symbiote it
    // puts me back to damaged Spidey"): the black one again. One he picked himself
    // meanwhile ends it.
    {
        static uint64_t recordWas{}, recordMs{};
        static unsigned offs{}, tries{};
        if (record != recordWas) {
            recordWas = record;
            recordMs = now;
            tries = 0;
        }
        const auto black = [](const char* w) {
            return std::any_of(std::begin(blackSuits), std::end(blackSuits), [&](const char* s) { return !std::strcmp(s, w); });
        };
        const auto kin = [](const char* w) { return std::strncmp(w, wholeSuit, std::strlen(wholeSuit)) == 0; };
        const bool off = blackOn.load() && !blackAsked.load() && worn && !change.on && !peterNow.load() && !black(worn);
        offs = off ? offs + 1 : 0;
        if (blackOn.load() && worn && black(worn))
            tries = 0;
        if (offs >= 2 && tries < 5) {
            const bool his = now - recordMs < 60000 || !std::strcmp(worn, blackBefore) || (kin(worn) && kin(blackBefore));
            offs = 0;
            if (his) {
                ++tries;
                put(system, blackSuits[blackTry]);
                next = now + 3000;
                game_fp::note("symbiote: the game put his other suit back, the black one again");
                return;
            }
            blackOn = false;
            game_fp::note("symbiote: over, another suit was picked");
        }
    }
    catNow = worn && !std::strcmp(worn, catSuit) && catThere();
    // Whose suit it is: that one of the other two does not come besides.
    if (const char* his = blackOn.load() && blackBefore[0] ? blackBefore : worn)
        game_allies::himself(sameAs(his) | (powers::milesSuit(his) || bareNow.load() ? 4u : 0u) | (catNow.load() ? 8u : 0u));
    // Between two suits he wears nothing it knows: a moment more, then.
    static int unknown{};
    unknown = worn ? 0 : unknown + 1;
    if (!worn && unknown < 3)
        return;
    bareNow = worn && !std::strcmp(worn, bareMiles) && bareMilesThere();
    const bool miles = powers::milesSuit(worn) || bareNow.load();
    if (miles != wasMiles) {
        wasMiles = miles;
        game_fp::note(miles ? "miles: he wears Miles's suit" : "miles: another suit");
    }
    formIs = static_cast<uint32_t>(catNow.load() ? powers::Form::cat : miles ? powers::Form::miles : powers::Form::spider);
}
// Peter says nothing of his own while Miles wears the suit: each of his remarks
// goes through 1e50c40 (EmergentVOManager: its line, or none), the story's lines
// do not.
constexpr uintptr_t remarkRva = 0x1e50c40, heroRemarks = 0x387ebd8;
using Remark = bool(__fastcall*)(uintptr_t, uintptr_t, uint8_t, uintptr_t);
Remark originalRemark{};
bool remarkHooked{};
bool __fastcall remark(uintptr_t manager, uintptr_t what, uint8_t asks, uintptr_t more) {
    // Nor in the black suit, which has words of its own (game_allies::dark).
    if (blackOn.load(std::memory_order_relaxed) || formIs.load(std::memory_order_relaxed) == static_cast<uint32_t>(powers::Form::miles)) {
        uintptr_t table{};
        if (read(manager, &table, sizeof(table)) && table == base + heroRemarks)
            return false;
    }
    return originalRemark(manager, what, asks, more);
}
// And every other line spoken (the player, December 23: "when I'm Miles I still
// hear Peter's voice lines and speaking voice line"): the story's, the calls'
// and the fights' all start in 16cb540 (Dialog, a part of its speaker; one of
// its four lines). One of the hero's own is stopped on the next step, as the
// game itself cuts one short (16ca4ab: 16cc700, 2), so that what waits for its
// end goes on.
constexpr uintptr_t speakRva = 0x16cb540, stopLineRva = 0x16cc700, dialogTable = 0x3cf87b8;
constexpr size_t lineBytes = 0xa0, lineAt = 0x76, lineNameAt = 0xc4;
struct Said {
    uintptr_t dialog{};
    uint32_t line{}, word{}, which{};
};
SRWLOCK saidLock = SRWLOCK_INIT;
Said said[8]{};
unsigned saidCount{}, hushed{};
// Black Cat speaks her own lines, the game's own audio of them: a line of
// Spider-Man's is asked for by its name and that name's number, and both are
// hers instead before the game looks them up (16ca7c0). What others say of him
// ("block all Spidey lines, NPC acknowledgement and enemy speech mentioning he
// or SpiderMan") is kept back by a list made of the game's own texts, which
// stays on the player's PC with hers (%APPDATA%\Spidy\pack).
constexpr uintptr_t sayRva = 0x16ca7c0;
constexpr size_t askedName = 0x158, askedEvent = 0x178;
enum CatLine : unsigned { catFight, catFinish, catFlash, catHurt, catSmoke, catTalk, catOver, catOn, catLaugh, catKinds };
constexpr const char* catKind[catKinds] = {"fight", "finish", "flash", "hurt", "smoke", "talk", "over", "on", "laugh"};
std::vector<std::string> catLines[catKinds];
std::vector<uint32_t> catHush; // sorted
uint32_t eventOf(const char* name) {
    uint32_t h = 2166136261u;
    for (; *name; ++name) {
        h *= 16777619u;
        h ^= static_cast<uint8_t>(*name >= 'A' && *name <= 'Z' ? *name + 32 : *name);
    }
    return h;
}
void readCat() {
    char folder[MAX_PATH]{};
    const DWORD n = GetEnvironmentVariableA("APPDATA", folder, MAX_PATH);
    if (!n || n >= MAX_PATH)
        return;
    const std::string pack = std::string(folder) + "\\Spidy\\pack\\";
    if (FILE* file = std::fopen((pack + "cat_hush.bin").c_str(), "rb")) {
        uint32_t head[2]{};
        if (std::fread(head, 4, 2, file) == 2 && !std::memcmp(head, "HUSH", 4) && head[1] < 100000) {
            catHush.resize(head[1]);
            catHush.resize(std::fread(catHush.data(), 4, head[1], file));
        }
        std::fclose(file);
    }
    unsigned count{};
    if (FILE* file = std::fopen((pack + "cat_voice.txt").c_str(), "r")) {
        char kind[16]{}, name[64]{};
        while (std::fscanf(file, "%15s %63s", kind, name) == 2)
            for (unsigned k = 0; k < catKinds; ++k)
                if (!std::strcmp(kind, catKind[k]) && ++count)
                    catLines[k].push_back(name);
        std::fclose(file);
    }
    char line[96];
    std::snprintf(line, sizeof(line), "cat: %u lines of hers, %u of others kept back", count, static_cast<unsigned>(catHush.size()));
    game_fp::note(line);
}
// A line's name where the game keeps it, without what it adds for captions.
bool nameAt(uintptr_t at, char (&name)[65]) {
    name[64] = 0;
    if (!at || !read(at, name, 64))
        return false;
    if (const size_t n = std::strlen(name); n > 3 && !std::strcmp(name + n - 3, "_CL"))
        name[n - 3] = 0;
    return name[0] != 0;
}
bool catKeepsBack(uintptr_t dialog, uint32_t which, bool own) {
    char name[65]{};
    if (!nameAt(dialog + which * lineBytes + lineNameAt, name))
        return own;
    if (own)
        return std::strncmp(name, "BCAT_", 5) != 0;
    return std::binary_search(catHush.begin(), catHush.end(), eventOf(name));
}
const char* catNext(unsigned kind) {
    static unsigned turn[catKinds]{};
    if (catLines[kind].empty())
        kind = catTalk;
    if (catLines[kind].empty())
        return nullptr;
    // Round them by a step that visits each.
    turn[kind] += 7;
    return catLines[kind][turn[kind] % catLines[kind].size()].c_str();
}
using Say = uint64_t(__fastcall*)(uintptr_t, uintptr_t, uintptr_t, uintptr_t);
Say originalSay{};
bool sayHooked{};
uint64_t __fastcall sayLine(uintptr_t dialog, uintptr_t request, uintptr_t c, uintptr_t d) {
    uintptr_t actor{}, was{};
    uint32_t event{};
    char name[65]{};
    if (formIs.load(std::memory_order_relaxed) != static_cast<uint32_t>(powers::Form::cat) ||
        !read(dialog + 8, &actor, sizeof(actor)) || !actor || actor != hero.load(std::memory_order_relaxed) ||
        !read(request + askedName, &was, sizeof(was)) || !read(request + askedEvent, &event, sizeof(event)) ||
        !nameAt(was, name) || !std::strncmp(name, "BCAT_", 5))
        return originalSay(dialog, request, c, d);
    const char* hers = event == eventOf(name) ? catNext(game_allies::enemiesClose() ? catFight : catTalk) : nullptr;
    static unsigned told{};
    if (told < 16) {
        ++told;
        char line[192];
        std::snprintf(line, sizeof(line), "cat: for %s (%08x, its name's %08x) %s", name, event, eventOf(name),
                      hers ? hers : "nothing");
        game_fp::note(line);
    }
    if (!hers)
        return originalSay(dialog, request, c, d); // (kept back as it starts)
    const uint32_t its = eventOf(hers);
    *reinterpret_cast<const char**>(request + askedName) = hers;
    *reinterpret_cast<uint32_t*>(request + askedEvent) = its;
    const auto out = originalSay(dialog, request, c, d);
    *reinterpret_cast<uintptr_t*>(request + askedName) = was;
    *reinterpret_cast<uint32_t*>(request + askedEvent) = event;
    return out;
}
using Speak = uint64_t(__fastcall*)(uintptr_t, uint32_t);
Speak originalSpeak{};
bool speakHooked{};
uint64_t __fastcall speak(uintptr_t dialog, uint32_t which) {
    const auto out = originalSpeak(dialog, which);
    uintptr_t actor{};
    const auto form = formIs.load(std::memory_order_relaxed);
    const bool miles = form == static_cast<uint32_t>(powers::Form::miles), cat = form == static_cast<uint32_t>(powers::Form::cat);
    if (which < 4 && (miles || cat) && read(dialog + 8, &actor, sizeof(actor)) && actor &&
        (cat ? catKeepsBack(dialog, which, actor == hero.load(std::memory_order_relaxed))
             : actor == hero.load(std::memory_order_relaxed))) {
        Said one{dialog, 0, 0, which};
        uint16_t word{};
        if (read(dialog + which * lineBytes + lineAt, &word, 2) && read(dialog + which * lineBytes + lineAt + 2, &one.line, 4)) {
            one.word = word;
            AcquireSRWLockExclusive(&saidLock);
            if (saidCount < std::size(said))
                said[saidCount++] = one;
            ReleaseSRWLockExclusive(&saidLock);
        }
    }
    return out;
}
// The player, December 23: "it keeps says his focus is max over and over again",
// "just silent the sound if you have to and hide the pop up". His line for a
// full meter (961da5: remark 0x6e) is never said; the event the pop-up waits
// for (HeroSpiderAssaultMeterFullEvent, 961d83, which nobody uses the answer
// of) is let through once a session, for the story's lesson that may wait for
// it. What the finishers wait for, a full segment, is another and goes on.
constexpr uintptr_t boastRva = 0x1e518c0, eventRva = 0x16d5e80;
constexpr uint32_t focusFullLine = 0x6e, meterFull = 0xddb02caa;
using Boast = uint64_t(__fastcall*)(uintptr_t, uint32_t, uintptr_t);
using Event = uintptr_t(__fastcall*)(uintptr_t, uint32_t, uint32_t, const uint32_t*, int32_t, uint8_t, uint64_t, uint32_t,
                                     uint8_t, float, float, uint64_t, uint64_t);
Boast originalBoast{};
Event originalEvent{};
bool boastHooked{}, eventHooked{};
std::atomic<uint32_t> fullTold{};
uint64_t __fastcall boast(uintptr_t actor, uint32_t line, uintptr_t more) {
    return line == focusFullLine ? 0 : originalBoast(actor, line, more);
}
// Peter's leap to a point is the game's zip: the words that its web is shot and let
// go of, which the sounds and the puffs of it go by, are not passed on meanwhile
// (the player, December 24: "hide the line and sound").
constexpr const char* zipWords[] = {"HeroWebZipFireEvent", "HeroWebZipFireForwardEvent", "HeroWebZipFireBackEvent",
                                    "HeroWebZipFireRightEvent", "HeroWebZipFireLeftEvent", "HeroWebZipReleaseEvent",
                                    "HeroZipJumpFireEvent", "HeroZipJumpReleaseEvent"};
std::atomic<uint64_t> leapUntil{};
std::atomic<uint32_t> zipHushed{};
bool zipWord(uint32_t what) {
    static const auto all = [] {
        std::array<uint32_t, std::size(zipWords)> h{};
        for (std::size_t i = 0; i < h.size(); ++i)
            h[i] = guard_pose::nameHash(zipWords[i]);
        return h;
    }();
    return std::find(all.begin(), all.end(), what) != all.end();
}
uintptr_t __fastcall event(uintptr_t system, uint32_t what, uint32_t who, const uint32_t* from, int32_t a, uint8_t b, uint64_t c,
                           uint32_t d, uint8_t e, float f, float g, uint64_t h, uint64_t i) {
    if (what == meterFull && fullTold.fetch_add(1) > 0) {
        alignas(16) static thread_local uint8_t nothing[0x400];
        return reinterpret_cast<uintptr_t>(nothing);
    }
    if (GetTickCount64() < leapUntil.load(std::memory_order_relaxed) && zipWord(what)) {
        ++zipHushed;
        alignas(16) static thread_local uint8_t nothing[0x400];
        return reinterpret_cast<uintptr_t>(nothing);
    }
    return originalEvent(system, what, who, from, a, b, c, d, e, f, g, h, i);
}
void hushOne(const Said& one) {
    __try {
        uintptr_t table{};
        uint32_t still{};
        if (!read(one.dialog, &table, sizeof(table)) || table != base + dialogTable ||
            !read(one.dialog + one.which * lineBytes + lineAt + 2, &still, 4) || still != one.line)
            return;
        if (++hushed <= 12) {
            char name[65]{}, line[128];
            read(one.dialog + one.which * lineBytes + lineNameAt, name, 64);
            std::snprintf(line, sizeof(line), "miles: a line of Peter's kept back (%s)", name);
            game_fp::note(line);
        }
        reinterpret_cast<bool(__fastcall*)(uintptr_t, uint32_t, uint32_t, bool, float, uint32_t)>(base + stopLineRva)(
            one.dialog, one.line, 2, true, 0.f, one.word);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}
void stepHush() {
    Said now[8];
    AcquireSRWLockExclusive(&saidLock);
    const unsigned n = saidCount;
    std::copy(said, said + n, now);
    saidCount = 0;
    ReleaseSRWLockExclusive(&saidLock);
    for (unsigned i = 0; i < n; ++i)
        hushOne(now[i]);
}
void stepOutfit() {
    char line[160];
    if (const uint32_t ask = wanted.exchange(0); ask && !change.on && !catNow.load()) {
        const auto system = loadoutSystem();
        const auto record = hero.load(std::memory_order_relaxed);
        const bool civilian = ask == 1;
        maskGave = byMask.exchange(false);
        const char* now = system && record ? wearing(system, record) : nullptr;
        // Miles has a face of his own to show, if that mod is there.
        const bool miles = !blackOn.load() && (powers::milesSuit(now) || bareNow.load());
        const bool second = !miles && !blackOn.load() && secondThere() && now && (isSecond(now) || !std::strcmp(now, starkSuit) || isIron(now));
        const bool iron = !miles && !blackOn.load() && isIron(now) && bareIronThere();
        const char* const without = miles ? bareMiles : iron ? bareIron : second ? secondPeter : civilianSuit;
        const bool inShirt = now && !std::strcmp(now, without);
        const bool can = !miles || bareMilesThere();
        if (!can)
            game_fp::note("miles: the mask stays on, the story's Miles is not installed");
        // Already so: down with the suit on, or up in the shirt.
        if (system && can && !(now && inShirt == civilian)) {
            // Each Peter has his own suit to go back to.
            if (civilian && now && !second && !iron) {
                std::snprintf(suitBefore, sizeof(suitBefore), "%s", now);
                keepSuit(true);
            }
            if (!civilian && !suitBefore[0])
                keepSuit(false);
            if (!civilian && secondThere() && (!std::strcmp(suitBefore, starkSuit) || !std::strcmp(suitBefore, ironSuit)))
                suitBefore[0] = 0;
            change = {};
            std::snprintf(change.name, sizeof(change.name), "%s",
                          civilian        ? without
                          : miles && !powers::milesSuit(suitBefore) ? "spiderman_spiderverse"
                          : iron            ? ironSuit
                          : second          ? starkSuit
                          : suitBefore[0] ? suitBefore
                                          : suits[0]);
            pathOf(change.name, change.path);
            change.id = idOf(change.path);
            change.since = GetTickCount64();
            change.on = preload(system, change.path);
        }
        if (!system)
            game_fp::note("outfit: the game's loadouts could not be asked");
    }
    if (!change.on)
        return;
    const auto now = GetTickCount64();
    if (now - change.since < settleMs)
        return;
    const auto system = loadoutSystem();
    const auto actor = hero.load(std::memory_order_relaxed);
    const auto config = system ? configOf(system, change.id) : 0;
    if (!config || !actor) {
        if (now - change.since > giveUpMs) {
            change.on = false;
            suitMissed = true;
            std::snprintf(line, sizeof(line), "outfit: %s never loaded", change.name);
            game_fp::note(line);
        }
        return;
    }
    if (now - change.since < 5000 && !drawable(change.name, now - change.asked > 1000)) {
        if (now - change.asked > 1000)
            change.asked = now;
        return;
    }
    change.on = false;
    const bool worn = give(system, actor, config);
    if (worn) {
        outfitsOn.fetch_add(1);
        shirtGiven = !std::strcmp(change.name, civilianSuit) || isSecond(change.name);
        if (shirtGiven) {
            shirtMs = GetTickCount64();
            if (!maskGave)
                shirtsChosen.fetch_add(1);
        }
        maskGave = false;
    } else
        outfits = false; // not again this session
    std::snprintf(line, sizeof(line), "outfit: %s %s", change.name, worn ? "put on" : "failed; off for this session");
    game_fp::note(line);
}
// 1 a weapon came out, 0 he holds none, -1 it failed.
// A weapon that has been in as many hands as its settings let it (+0x2f0; its
// count is at +0x80 of the part 6cb8df0) is deleted three seconds after it is
// dropped (5bb700: 1e48fa0 with 3 s): it was gone before the player had it (his,
// December 23). As if never used, it lies where it falls, as the game's others do.
constexpr uintptr_t weaponPartType = 0x6cb8df0, actorAtRva = 0x15a0560;
Drop originalDrop{};
// A blow or a finisher whose man is gone by the time it lands (taken off, thrown
// away, dead): the game asks him what he is all the same, and stopped there
// (634d46, the player's fight in the black suit, December 24 01:05). Nobody is
// nothing special, and the blow at nobody is none.
constexpr uintptr_t askRva = 0x634d40, blowRva = 0x376870, holderRva = 0x16798f0;
using AskWhat = bool(__fastcall*)(uintptr_t);
AskWhat originalAsk{}, originalBlow{};
bool goneHooked{};
std::atomic<uint32_t> goneTimes{};
void goneSeen() {
    if (++goneTimes == 1)
        game_fp::note("fight: a blow's man was gone; the game would have stopped here");
}
bool __fastcall askWhat(uintptr_t who) {
    if (who)
        return originalAsk(who);
    goneSeen();
    return false;
}
bool __fastcall blowLands(uintptr_t blow) {
    if (blow && !reinterpret_cast<uintptr_t(__fastcall*)(const uint32_t*)>(base + holderRva)(
                    reinterpret_cast<const uint32_t*>(blow + 0xac))) {
        goneSeen();
        return false;
    }
    return originalBlow(blow);
}
bool dropHooked{};
void freshen(uint64_t helper) {
    __try {
        uint16_t tabled{};
        const auto weapon = reinterpret_cast<uintptr_t (*)(uint64_t)>(base + actorAtRva)(helper + 0x48);
        if (!weapon)
            return;
        std::memcpy(&tabled, reinterpret_cast<const void*>(weapon + 0x88), sizeof(tabled));
        const auto part = tabled ? reinterpret_cast<Find>(base + findInTableRva)(weapon + 0x80, base + weaponPartType)
                                 : reinterpret_cast<Find>(base + findInListRva)(weapon + 0x58, base + weaponPartType);
        if (part)
            *reinterpret_cast<int32_t*>(part + 0x80) = 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}
void __fastcall dropped(uintptr_t helper, const float* velocity, bool notify) {
    freshen(helper);
    originalDrop(helper, velocity, notify);
}
int dropOf(uint64_t record, const float* velocity) {
    __try {
        const auto helper = componentOf(record, dropHelperType);
        if (!helper)
            return 0;
        uint32_t weapon{};
        std::memcpy(&weapon, reinterpret_cast<const void*>(helper + 0x48), sizeof(weapon));
        // Its flag at +0x4d: dropped already.
        if (!weapon || *reinterpret_cast<const uint8_t*>(helper + 0x4d))
            return 0;
        reinterpret_cast<Drop>(base + dropRva)(helper, velocity, false);
        return *reinterpret_cast<const uint8_t*>(helper + 0x4d) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
void stepWeapons() {
    Ask mine[std::size(asks)]{};
    AcquireSRWLockExclusive(&dropLock);
    std::copy(std::begin(asks), std::end(asks), std::begin(mine));
    for (auto& a : asks)
        a = {};
    ReleaseSRWLockExclusive(&dropLock);
    for (const auto& a : mine) {
        if (!a.record)
            continue;
        const float velocity[4]{a.velocity.x, a.velocity.y, a.velocity.z, 0};
        const int out = dropOf(a.record, velocity);
        if (out > 0)
            weaponsOut.fetch_add(1);
        if (out < 0)
            weapons = false; // not again this session
        game_fp::note(out > 0   ? "weapon: pulled out of an enemy's hand"
                      : out < 0 ? "weapon: the game's drop failed; off for this session"
                                : "weapon: that enemy held none the game drops");
    }
}
// The crowd takes people away, or changes one for another, once the game says
// no view draws them (18a1890). In VR that is told a frame late or not at all
// for somebody at arm's length whom the eyes do see. Whoever is this near him
// is seen, as far as the crowd's own code asks.
constexpr uintptr_t drawnRva = 0x18a1890, crowdFrom = 0xd90000, crowdTo = 0xde0000, instances = 0x7a436e8,
                    instanceCount = 0x7a43704;
constexpr float seenWithin = 25; // as far as one can be thrown and still be looked at
template <class T> T value(uintptr_t at) {
    T out{};
    __try {
        if (at > 0x10000)
            std::memcpy(&out, reinterpret_cast<const void*>(at), sizeof(T));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        std::memset(&out, 0, sizeof(T));
    }
    return out;
}
using DrawnInAnyView = bool(__fastcall*)(void*, uint32_t);
DrawnInAnyView originalDrawn{};
bool drawnHooked{};
std::atomic<uint64_t> keptNear{};
bool __fastcall drawnInAnyView(void* views, uint32_t instance) {
    const auto caller = reinterpret_cast<uintptr_t>(_ReturnAddress()) - base;
    if (originalDrawn(views, instance))
        return true;
    if (caller < crowdFrom || caller >= crowdTo || !(instance >> 24))
        return false;
    const auto count = value<int32_t>(base + instanceCount);
    const uint32_t index = instance & 0xffffff;
    const auto table = value<uintptr_t>(base + instances);
    const auto who = value<uintptr_t>(hero.load(std::memory_order_relaxed));
    if (!table || !who || count <= 0 || index >= static_cast<uint32_t>(count))
        return false;
    const auto one = value<uintptr_t>(table + index * 16ull);
    // Not one the game has hidden (+5c bit 5) or done away with (+5f).
    if (!one || (value<uint32_t>(one + 0x5c) & 0xff000020))
        return false;
    const auto at = value<Vec3>(one + 0x30), his = value<Vec3>(who + 0x30);
    if (!finite(at) || !finite(his) || length(at - his) > seenWithin)
        return false;
    ++keptNear;
    return true;
}
// The game fades out whoever of the crowd stands within 1.5 m of the view, so
// as not to be in the way of a camera behind the hero, and draws them again
// once they are away (dc8cc0; the player's video, December 22: a man on the
// street turns to glass as he is walked up to). Its own switch (+29f2) says
// nobody is too near: whoever was faded comes back.
constexpr uintptr_t fadeRva = 0xdc8cc0, fadeOff = 0x29f2;
using FadeNear = void(__fastcall*)(uintptr_t, void*, const float*, float);
FadeNear originalFade{};
bool fadeHooked{};
void __fastcall fadeNear(uintptr_t crowd, void* memory, const float* view, float dt) {
    auto* off = reinterpret_cast<uint8_t*>(crowd + fadeOff);
    const uint8_t was = *off;
    *off = 1;
    originalFade(crowd, memory, view, dt);
    *off = was;
}
// Sable International's soldiers do not notice Peter (the player, December
// 22: "Peter is not detected by sable"). Whether a bot can be aware of an
// actor is asked of its awareness (slot 11 of AwarenessBase, 1d898a0; of
// SkirmishAwareness, 63ed30: its awareness, the entry, the actor's record),
// which has the bot's own allegiance at +124: SimpleAllegiance, 12 kSableEnemy.
constexpr uintptr_t noticeRvas[] = {0x1d898a0, 0x63ed30};
constexpr int32_t sableAllegiance = 12;
using Notices = bool(__fastcall*)(uintptr_t, uintptr_t, uint64_t);
Notices originalNotices[2]{};
bool noticeHooked{};
std::atomic<uint64_t> overlooked{};
bool overlooks(uintptr_t awareness, uint64_t actor) {
    if (!actor || actor != hero.load(std::memory_order_relaxed))
        return false;
    if (unseenNow.load(std::memory_order_relaxed))
        return true;
    const bool stranger =
        peterNow.load(std::memory_order_relaxed) ||
        (formIs.load(std::memory_order_relaxed) == static_cast<uint32_t>(powers::Form::miles) && !blackOn.load() &&
         GetTickCount64() - provokedMs.load(std::memory_order_relaxed) > 45000);
    if (!stranger || value<int32_t>(awareness + 0x124) != sableAllegiance)
        return false;
    overlooked.fetch_add(1, std::memory_order_relaxed);
    return true;
}
template <int which> bool __fastcall notices(uintptr_t awareness, uintptr_t entry, uint64_t actor) {
    return !overlooks(awareness, actor) && originalNotices[which](awareness, entry, actor);
}
// Peter's place (game_extras.hpp). Checkpoints by the CRC of their names.
constexpr uintptr_t warpRva = 0x7121b0, warpSystem = 0x5d96af0, loadSystemAt = 0x7c37560, regionNowRva = 0x1f70660,
                    missionsAt = 0x7c4bbb0, missionsOn = 0x7c8c1a8, missionCountRva = 0x201ef30,
                    missionAtRva = 0x201efa0, missionStateRva = 0x201f800,
                    // The missions as the game's own fast travel asks for them (715ff4).
                    missionSystem = 0x6efc1a0, missionNowRva = 0x1fa5f90;
const Check warpChecks[] = {
    {warpRva, {0x48, 0x89, 0x6c, 0x24, 0x18, 0x56, 0x57, 0x41, 0x54, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec}},
    {0x1f707e0, {0x48, 0x8b, 0x05, 0x79, 0x6d, 0xcc, 0x05, 0xc3, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc}},
    {regionNowRva, {0x48, 0x83, 0xec, 0x28, 0xe8, 0x07, 0x2f, 0xf9, 0xff, 0x48, 0x85, 0xc0, 0x74, 0x0b, 0x8b, 0x80}},
    {missionNowRva, {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x41, 0x56, 0x48, 0x83, 0xec, 0x20}},
    {missionCountRva, {0x8b, 0x81, 0x08, 0x01, 0x00, 0x00, 0xc3, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc}},
    {missionAtRva, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xec, 0x20, 0x33}},
    {missionStateRva, {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c, 0x24, 0x18, 0x57, 0x48, 0x83, 0xec, 0x20, 0x48}},
};
std::atomic<bool> warps{}, busyWithMission{};
bool busyNow() {
    return busyWithMission.load(std::memory_order_relaxed);
}
std::atomic<int> visitWanted{-1}, venueNow{-1}; // a venue asked for, the one he is in; -1 none
std::atomic<uint8_t> useWanted{};
std::atomic<uint8_t> visitDone{};
// As the game's "Any Mission Active" asks: with its newer list switched on,
// one of those in state 2; off, as it is in this game (the player's session,
// December 22: refused in free roam while that was taken for a mission), the
// name of the one its own fast travel asks for, 0 for none.
uint32_t missionNow() {
    if (!value<uint8_t>(base + missionsOn))
        return reinterpret_cast<uint32_t(__fastcall*)(uintptr_t)>(base + missionNowRva)(base + missionSystem);
    const auto list = value<uintptr_t>(base + missionsAt);
    if (!list)
        return 0;
    const int count = reinterpret_cast<int(__fastcall*)(uintptr_t)>(base + missionCountRva)(list);
    for (int i = 0; i < count && i < 4096; ++i) {
        alignas(16) unsigned char one[64]{};
        reinterpret_cast<void*(__fastcall*)(uintptr_t, void*, int)>(base + missionAtRva)(list, one, i);
        if (reinterpret_cast<int(__fastcall*)(uintptr_t, const void*)>(base + missionStateRva)(list, one) == 2)
            return 1;
    }
    return 0;
}
void stepVisit() {
    const int asked = visitWanted.exchange(-1);
    if (asked < 0 || asked >= home_spots::venueCount)
        return;
    int venue = asked;
    auto to = game_extras::Visit::unavailable;
    int region = -1;
    uint32_t mission{};
    __try {
        const auto loads = value<uintptr_t>(base + loadSystemAt), level = loads ? value<uintptr_t>(loads + 0x18) : 0;
        if (level && hero.load(std::memory_order_relaxed)) {
            region = reinterpret_cast<int(__fastcall*)(uintptr_t)>(base + regionNowRva)(loads);
            to = game_extras::way(region, value<int32_t>(level + 0x34));
            if (to == game_extras::Visit::out)
                venue = home_spots::venueAt(region, value<int32_t>(level + 0x34));
        }
        // The warp's own state: 3 to 5 is one under way.
        const auto busy = value<int8_t>(base + warpSystem + 0x18);
        if (busy != 0 && busy != 6)
            to = game_extras::Visit::unavailable;
        if (to == game_extras::Visit::in && (mission = missionNow()) != 0)
            to = game_extras::Visit::mission;
        if (to == game_extras::Visit::in && venue == 0)
            game_allies::goingHome(); // before the warp loads the place
        if (to == game_extras::Visit::in || to == game_extras::Visit::out)
            reinterpret_cast<void(__fastcall*)(uintptr_t, uint32_t)>(base + warpRva)(
                base + warpSystem, to == game_extras::Visit::in ? home_spots::venues[venue].in : home_spots::venues[venue].out);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        to = game_extras::Visit::unavailable;
        warps = false; // not again this session
    }
    char line[128];
    std::snprintf(line, sizeof(line), "places: %s, %s (from region %d, warp state %d, mission %08x)", home_spots::venues[venue].name,
                  to == game_extras::Visit::in          ? "going in"
                  : to == game_extras::Visit::out       ? "going out"
                  : to == game_extras::Visit::mission   ? "not during a mission"
                  : to == game_extras::Visit::elsewhere ? "not from another interior"
                                                        : "not now",
                  region, value<int8_t>(base + warpSystem + 0x18), mission);
    game_fp::note(line);
    visitDone = static_cast<uint8_t>(to);
}
// The game's light (1f7f9e0: its manager, whose mode is at +1179, is sent the
// one asked for) and its autosave (2bccb0, "SAVE: Requesting Auto Save": at once,
// unless the byte at +e3ced of the load system's object says not now).
constexpr uintptr_t lightRva = 0x1f7f9e0, lightManagerRva = 0x1f03570, saveRva = 0x2bccb0, saveAllowed = 0x6e13a20 + 0xe3ced;
const Check lightChecks[] = {
    {lightRva, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x8b, 0xda, 0xe8, 0x83, 0x3b, 0xf8, 0xff, 0x48, 0x8b, 0xc8}},
    {lightManagerRva, {0x48, 0x8d, 0x0d, 0x19, 0x7f, 0xd2, 0x05, 0xe9, 0x74, 0x63, 0x77, 0xff, 0xcc, 0xcc, 0xcc, 0xcc}},
};
const Check saveChecks[] = {
    {saveRva, {0x48, 0x83, 0xec, 0x28, 0x48, 0x8d, 0x0d, 0x25, 0x0c, 0x57, 0x03, 0xe8, 0x20, 0xe8, 0x8f, 0x01}},
};
bool lights{}, saves{};
SRWLOCK tellLock = SRWLOCK_INIT;
char tellText[48]{};
uint64_t tellUntil{};
void tell(const char* text) {
    AcquireSRWLockExclusive(&tellLock);
    std::snprintf(tellText, sizeof(tellText), "%s", text);
    tellUntil = GetTickCount64() + 4000;
    ReleaseSRWLockExclusive(&tellLock);
    char line[96];
    std::snprintf(line, sizeof(line), "home: %s", text);
    game_fp::note(line);
}
// 0 refused, 1 done, -1 it failed.
int light(int& mode) {
    __try {
        const auto manager = reinterpret_cast<uintptr_t(__fastcall*)()>(base + lightManagerRva)();
        if (!manager)
            return 0;
        mode = home_spots::nextMode(value<int8_t>(manager + 0x1179));
        reinterpret_cast<void(__fastcall*)(uintptr_t, int)>(base + lightRva)(0, mode);
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
int autosave() {
    __try {
        if (!value<uint8_t>(base + saveAllowed))
            return 0;
        reinterpret_cast<void(__fastcall*)()>(base + saveRva)();
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
// The closet: first Peter in his own clothes, then the suits, on from the one he
// came in (the torn one is changed for the whole one first).
constexpr size_t closetPeter = std::size(suits);
const char* closetOf(size_t i) {
    return i < std::size(suits) ? suits[i] : civilianSuit;
}
size_t suitTried = 0, closetFrom = 0;
uint64_t closetMs{};
void nextSuit() {
    const auto system = loadoutSystem();
    const auto record = hero.load(std::memory_order_relaxed);
    if (!outfits.load() || !system || !record)
        return tell("NO SUITS NOW");
    if (change.on)
        return;
    const auto now = GetTickCount64();
    const bool fresh = !closetMs || now - closetMs > 60000;
    closetMs = now;
    const auto after = [&](size_t i) {
        if (mend.torn() && i < std::size(suits) && (!std::strcmp(suits[i], tornSuit) || !std::strcmp(suits[i], worseSuit)))
            for (size_t k = 0; k < std::size(suits); ++k)
                if (!std::strcmp(suits[k], wholeSuit))
                    return k;
        return (i + 1) % std::size(suits);
    };
    if (fresh) {
        const char* worn = wearing(system, record);
        const bool shirt = worn && !std::strcmp(worn, civilianSuit);
        const char* from = shirt || !worn ? suitBefore : worn;
        closetFrom = 0;
        for (size_t i = 0; i < std::size(suits); ++i)
            if (!std::strcmp(suits[i], from))
                closetFrom = i;
        if (worn && !shirt && !isSecond(worn)) { // what the mask puts on again
            std::snprintf(suitBefore, sizeof(suitBefore), "%s", worn);
            keepSuit(true);
        }
        suitTried = shirt ? after(closetFrom) : closetPeter;
    } else {
        suitTried = after(suitTried == closetPeter ? closetFrom : suitTried);
    }
    suitMissed = false;
    change = {};
    std::snprintf(change.name, sizeof(change.name), "%s", closetOf(suitTried));
    pathOf(change.name, change.path);
    change.id = idOf(change.path);
    change.since = GetTickCount64();
    change.on = preload(system, change.path);
    // "spiderman_iron_spider" as IRON SPIDER.
    char shown[48]{};
    const char* name = closetOf(suitTried) + std::strlen("spiderman");
    while (*name == '_')
        ++name;
    std::snprintf(shown, sizeof(shown), "%s", suitTried == closetPeter ? "PETER" : *name ? name : "SUIT");
    for (char& c : shown)
        c = c == '_' ? ' ' : c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c;
    tell(change.on ? shown : "NO SUITS NOW");
}
bool inCity{};
void stepHome() {
    static unsigned frame{};
    if (++frame % 16 == 0) {
        int region = -1, regions = 0;
        __try {
            const auto loads = value<uintptr_t>(base + loadSystemAt), level = loads ? value<uintptr_t>(loads + 0x18) : 0;
            if (level && hero.load(std::memory_order_relaxed)) {
                region = reinterpret_cast<int(__fastcall*)(uintptr_t)>(base + regionNowRva)(loads);
                regions = value<int32_t>(level + 0x34);
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            region = -1;
        }
        venueNow = std::max(-1, home_spots::venueAt(region, regions));
        if (venueNow.load() < 0)
            game_allies::leftPlace();
        inCity = home_spots::venueAt(region, regions) == -1;
        game_allies::atHome(venueNow == 0);
        __try {
            busyWithMission = missionNow() != 0;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            busyWithMission = true;
        }
    }
    const auto what = static_cast<home_spots::Spot>(useWanted.exchange(0));
    const int venue = venueNow.load(std::memory_order_relaxed);
    if (what == home_spots::Spot::none || venue < 0)
        return;
    if (what == home_spots::Spot::elevator) {
        visitWanted = venue;
    } else if (what == home_spots::Spot::bed) {
        int mode{};
        const int done = lights ? light(mode) : 0;
        lights = lights && done >= 0;
        tell(done > 0 ? home_spots::modes[mode] : "NOT NOW");
    } else if (what == home_spots::Spot::closet) {
        nextSuit();
    } else if (what == home_spots::Spot::train) {
        tell(game_allies::train(venue != 0));
    } else if (what == home_spots::Spot::save) {
        const int done = saves ? autosave() : 0;
        saves = saves && done >= 0;
        tell(done > 0 ? "GAME SAVED" : "CANNOT SAVE NOW");
    } else if (what == home_spots::Spot::mask) {
        const bool shirt = !peterNow.load(std::memory_order_relaxed) && !bareNow.load();
        const bool miles = formIs.load() == static_cast<uint32_t>(powers::Form::miles);
        if (catNow.load())
            return tell("NO MASK FOR HER");
        if (!shirt && peterNow.load() && !maskAllowed.load())
            return tell("WEB SHOOTERS FIRST");
        byMask = shirt;
        tell(outfits.load() && hero.load() ? (wanted = shirt ? 1u : 2u, !shirt ? "SPIDER-MAN" : miles ? "MILES" : "PETER")
                                           : "NOT NOW");
    } else {
        using foes::Foe;
        const auto one = [&]() -> Foe {
            switch (what) {
            case home_spots::Spot::shocker:
                return Foe::shocker;
            case home_spots::Spot::scorpion:
                return Foe::scorpion;
            case home_spots::Spot::rhino:
                return Foe::rhino;
            default:
                return Foe::taskmaster;
            }
        };
        const auto* own = home_spots::venues[venue].fight;
        const bool on = what == home_spots::Spot::fight ? own && game_allies::fight(*own)
                                                        : game_allies::fight(foes::alone(one()));
        tell(on ? "HERE THEY COME" : "NOT NOW");
    }
}
// For trying things without the headset on: a word in %APPDATA%\Spidy\try.txt does
// what the buttons would, once, and the file is taken away.
void stepTry(uint64_t now) {
    static uint64_t next{};
    static std::string file;
    if (now < next)
        return;
    next = now + 500;
    if (file.empty()) {
        char folder[MAX_PATH]{};
        const DWORD n = GetEnvironmentVariableA("APPDATA", folder, MAX_PATH);
        if (!n || n >= MAX_PATH)
            return;
        file = std::string(folder) + "\\Spidy\\try.txt";
    }
    if (GetFileAttributesA(file.c_str()) == INVALID_FILE_ATTRIBUTES)
        return;
    char word[16]{};
    if (FILE* f = std::fopen(file.c_str(), "rb")) {
        std::fread(word, 1, sizeof(word) - 1, f);
        std::fclose(f);
    }
    DeleteFileA(file.c_str());
    const auto is = [&](const char* w) { return !std::strncmp(word, w, std::strlen(w)); };
    bool did = true;
    if (is("iron"))
        did = game_extras::ironSpider(!game_extras::iron());
    else if (is("arms"))
        game_extras::turnArms();
    else if (is("bullet"))
        turnedMs = now;
    else if (is("glass"))
        tryGlass = !tryGlass.load();
    else if (is("load"))
        bootAsked = 1;
    else
        did = false;
    char line[64];
    std::snprintf(line, sizeof(line), "try: %.12s %s", word, did ? "done" : "not now");
    game_fp::note(line);
}
void onUpdate() {
    if (static uint32_t told{}; told < 3 && zipHushed.load() > told) {
        ++told;
        game_fp::note("peter: the zip's web kept quiet");
    }
    stepTry(GetTickCount64());
    game_allies::update(hero.load(std::memory_order_relaxed),
                        inCity && !busyWithMission.load(std::memory_order_relaxed));
    if (warps.load(std::memory_order_relaxed)) {
        stepHome();
        stepVisit();
    }
    stepHush();
    changing = change.on;
    stepBoot(GetTickCount64());
    stepGlass(GetTickCount64());
    if (outfits.load(std::memory_order_relaxed)) {
        stepForm();
        stepOutfit();
    }
    if (weapons.load(std::memory_order_relaxed))
        stepWeapons();
    if (people.load(std::memory_order_relaxed))
        stepPeople();
}
} // namespace

void game_extras::install(uintptr_t gameBase) {
    base = gameBase;
    outfits = std::all_of(std::begin(outfitChecks), std::end(outfitChecks), same);
    weapons = std::all_of(std::begin(weaponChecks), std::end(weaponChecks), same);
    wornKnown = std::all_of(std::begin(wornChecks), std::end(wornChecks), same);
    warps = std::all_of(std::begin(warpChecks), std::end(warpChecks), same);
    lights = std::all_of(std::begin(lightChecks), std::end(lightChecks), same);
    saves = std::all_of(std::begin(saveChecks), std::end(saveChecks), same);
    people = std::all_of(std::begin(peopleChecks), std::end(peopleChecks), same);
    game_allies::install(base);
    if (weapons && !dropHooked && same({actorAtRva, {0x44, 0x8b, 0x01, 0x41, 0x8b, 0xd0, 0xc1, 0xea, 0x14, 0x81, 0xe2, 0xff, 0x07, 0x00, 0x00, 0x74}})) {
        const auto at = reinterpret_cast<void*>(base + dropRva);
        const auto s = MH_Initialize();
        dropHooked = (s == MH_OK || s == MH_ERROR_ALREADY_INITIALIZED) &&
                     (originalDrop || MH_CreateHook(at, reinterpret_cast<void*>(dropped), reinterpret_cast<void**>(&originalDrop)) == MH_OK) &&
                     MH_EnableHook(at) == MH_OK;
        game_fp::note(dropHooked ? "weapon: the dropped ones stay" : "weapon: the dropped ones go as the game has it");
    }
    if (!goneHooked && same(perkCheck) &&
        same({askRva, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0x01, 0x48, 0x8b, 0xd9, 0xff, 0x90, 0xb8, 0x00}}) &&
        same({blowRva, {0x40, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41, 0x57, 0x48, 0x83, 0xec, 0x50, 0xbe, 0x0e, 0x04, 0x00}})) {
        const auto s = MH_Initialize();
        const auto put = [&](uintptr_t rva, void* detour, void** original) {
            const auto at = reinterpret_cast<void*>(base + rva);
            return (*original || MH_CreateHook(at, detour, original) == MH_OK) && MH_EnableHook(at) == MH_OK;
        };
        goneHooked = (s == MH_OK || s == MH_ERROR_ALREADY_INITIALIZED) &&
                     put(askRva, reinterpret_cast<void*>(askWhat), reinterpret_cast<void**>(&originalAsk)) &&
                     put(blowRva, reinterpret_cast<void*>(blowLands), reinterpret_cast<void**>(&originalBlow));
        if (same(turnedCheck) && !put(turnedRva, reinterpret_cast<void*>(bulletTurned), reinterpret_cast<void**>(&originalTurned)))
            game_fp::note("iron spider: bullets turned back are not told of");
        game_fp::note(goneHooked ? "fight: a blow at somebody gone is let go" : "fight: a blow at somebody gone is the game's");
    }
    game_time::onUpdate(&onUpdate);
    if (!drawnHooked && same({drawnRva, {0x44, 0x8b, 0x51, 0x10, 0x33, 0xc0, 0x44, 0x8b, 0xca, 0x4c, 0x8b, 0xc1, 0x45, 0x85, 0xd2, 0x7e}})) {
        const auto s = MH_Initialize();
        const auto at = reinterpret_cast<void*>(base + drawnRva);
        const auto made = s != MH_OK && s != MH_ERROR_ALREADY_INITIALIZED ? s
                          : originalDrawn ? MH_OK
                                          : MH_CreateHook(at, reinterpret_cast<void*>(drawnInAnyView),
                                                          reinterpret_cast<void**>(&originalDrawn));
        drawnHooked = made == MH_OK && MH_EnableHook(at) == MH_OK;
    }
    if (!fadeHooked && same({fadeRva, {0x48, 0x8b, 0xc4, 0x4c, 0x89, 0x40, 0x18, 0x48, 0x89, 0x50, 0x10, 0x48, 0x89, 0x48, 0x08, 0x55}})) {
        const auto s = MH_Initialize();
        const auto at = reinterpret_cast<void*>(base + fadeRva);
        const auto made = s != MH_OK && s != MH_ERROR_ALREADY_INITIALIZED ? s
                          : originalFade ? MH_OK
                                         : MH_CreateHook(at, reinterpret_cast<void*>(fadeNear),
                                                         reinterpret_cast<void**>(&originalFade));
        fadeHooked = made == MH_OK && MH_EnableHook(at) == MH_OK;
    }
    if (!speakHooked && same({speakRva, {0x83, 0xfa, 0x04, 0x0f, 0x83, 0xae, 0x0e, 0x00, 0x00, 0x48, 0x8b, 0xc4, 0x48, 0x89, 0x58, 0x08}}) &&
        same({stopLineRva, {0x44, 0x88, 0x4c, 0x24, 0x20, 0x44, 0x89, 0x44, 0x24, 0x18, 0x48, 0x89, 0x4c, 0x24, 0x08, 0x55}})) {
        const auto init = MH_Initialize();
        const auto at = reinterpret_cast<void*>(base + speakRva);
        const auto made = init != MH_OK && init != MH_ERROR_ALREADY_INITIALIZED ? init
                          : originalSpeak ? MH_OK
                                          : MH_CreateHook(at, reinterpret_cast<void*>(speak), reinterpret_cast<void**>(&originalSpeak));
        speakHooked = made == MH_OK && MH_EnableHook(at) == MH_OK;
        game_fp::note(speakHooked ? "miles: Peter's spoken lines can be kept back" : "miles: Peter's spoken lines stay");
    }
    if (!sayHooked && same({sayRva, {0x48, 0x89, 0x5c, 0x24, 0x10, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57}})) {
        readCat();
        const auto init = MH_Initialize();
        const auto at = reinterpret_cast<void*>(base + sayRva);
        const auto made = init != MH_OK && init != MH_ERROR_ALREADY_INITIALIZED ? init
                          : originalSay ? MH_OK
                                        : MH_CreateHook(at, reinterpret_cast<void*>(sayLine), reinterpret_cast<void**>(&originalSay));
        sayHooked = made == MH_OK && MH_EnableHook(at) == MH_OK;
        game_fp::note(sayHooked ? "cat: her lines can stand for his" : "cat: his lines are only kept back");
    }
    const auto hook = [](uintptr_t rva, void* detour, void** original) {
        const auto s = MH_Initialize();
        if (s != MH_OK && s != MH_ERROR_ALREADY_INITIALIZED)
            return false;
        const auto at = reinterpret_cast<void*>(base + rva);
        return (*original || MH_CreateHook(at, detour, original) == MH_OK) && MH_EnableHook(at) == MH_OK;
    };
    if (!boastHooked && same({boastRva, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83, 0xec, 0x20, 0x49, 0x8b, 0xd8, 0x8b, 0xfa, 0x48}}))
        boastHooked = hook(boastRva, reinterpret_cast<void*>(boast), reinterpret_cast<void**>(&originalBoast));
    if (!eventHooked && same({eventRva, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57}}))
        eventHooked = hook(eventRva, reinterpret_cast<void*>(event), reinterpret_cast<void**>(&originalEvent));
    game_fp::note(boastHooked && eventHooked ? "focus: a full meter is not announced" : "focus: a full meter is still announced");
    if (!remarkHooked && same({remarkRva, {0x40, 0x53, 0x57, 0x41, 0x56, 0x48, 0x81, 0xec, 0xf0, 0x02, 0x00, 0x00, 0x45, 0x0f, 0xb6, 0xf0}})) {
        const auto s = MH_Initialize();
        const auto at = reinterpret_cast<void*>(base + remarkRva);
        const auto made = s != MH_OK && s != MH_ERROR_ALREADY_INITIALIZED ? s
                          : originalRemark ? MH_OK
                                           : MH_CreateHook(at, reinterpret_cast<void*>(remark),
                                                           reinterpret_cast<void**>(&originalRemark));
        remarkHooked = made == MH_OK && MH_EnableHook(at) == MH_OK;
        game_fp::note(remarkHooked ? "miles: Peter's remarks can be kept back" : "miles: Peter's remarks stay");
    }
    if (!noticeHooked) {
        constexpr std::array<uint8_t, 16> starts{0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c,
                                                 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57};
        void* const detours[] = {reinterpret_cast<void*>(notices<0>), reinterpret_cast<void*>(notices<1>)};
        const auto s = MH_Initialize();
        noticeHooked = s == MH_OK || s == MH_ERROR_ALREADY_INITIALIZED;
        for (int i = 0; i < 2 && noticeHooked; ++i) {
            const auto at = reinterpret_cast<void*>(base + noticeRvas[i]);
            noticeHooked = !std::memcmp(at, starts.data(), starts.size()) || originalNotices[i];
            if (noticeHooked && !originalNotices[i])
                noticeHooked = MH_CreateHook(at, detours[i], reinterpret_cast<void**>(&originalNotices[i])) == MH_OK;
        }
        for (int i = 0; i < 2 && noticeHooked; ++i)
            noticeHooked = MH_EnableHook(reinterpret_cast<void*>(base + noticeRvas[i])) == MH_OK;
        game_fp::note(noticeHooked ? "sable: overlooks Peter" : "sable: not this game version");
    }
    char line[160];
    std::snprintf(line, sizeof(line), "extras: crowd stays %s, solid up close %s, people %s, outfits %s, weapons %s",
                  drawnHooked ? "on" : "off", fadeHooked ? "on" : "off",
                  people ? "ready" : "not this game version", outfits ? "ready" : "not this game version",
                  weapons ? "ready" : "not this game version");
    game_fp::note(line);
}
void game_extras::uninstall() {
    game_time::onUpdate(nullptr);
    game_allies::uninstall();
    for (int i = 0; i < 2; ++i)
        if (originalNotices[i])
            MH_DisableHook(reinterpret_cast<void*>(base + noticeRvas[i]));
    noticeHooked = false;
    if (boastHooked)
        MH_DisableHook(reinterpret_cast<void*>(base + boastRva));
    if (eventHooked)
        MH_DisableHook(reinterpret_cast<void*>(base + eventRva));
    if (originalAsk)
        MH_DisableHook(reinterpret_cast<void*>(base + askRva));
    if (originalTurned)
        MH_DisableHook(reinterpret_cast<void*>(base + turnedRva));
    if (originalBlow)
        MH_DisableHook(reinterpret_cast<void*>(base + blowRva));
    goneHooked = false;
    boastHooked = eventHooked = false;
    if (sayHooked) {
        MH_DisableHook(reinterpret_cast<void*>(base + sayRva));
        sayHooked = false;
    }
    if (speakHooked) {
        MH_DisableHook(reinterpret_cast<void*>(base + speakRva));
        speakHooked = false;
    }
    if (remarkHooked) {
        MH_DisableHook(reinterpret_cast<void*>(base + remarkRva));
        remarkHooked = false;
    }
    if (fadeHooked) {
        MH_DisableHook(reinterpret_cast<void*>(base + fadeRva));
        fadeHooked = false;
    }
    if (drawnHooked) {
        MH_DisableHook(reinterpret_cast<void*>(base + drawnRva));
        drawnHooked = false;
        char line[96];
        std::snprintf(line, sizeof(line), "crowd: %llu times somebody near was kept",
                      static_cast<unsigned long long>(keptNear.load()));
        game_fp::note(line);
    }
    outfits = weapons = people = false;
}
void game_extras::player(uint64_t record) {
    hero = record;
}
void game_extras::visit(int venue) {
    if (warps)
        visitWanted = std::clamp(venue, 0, home_spots::venueCount - 1);
    else
        visitDone = static_cast<uint8_t>(Visit::unavailable);
}
spidy::powers::Form game_extras::form() {
    return blackOn.load() ? spidy::powers::Form::symbiote : static_cast<spidy::powers::Form>(formIs.load());
}
bool game_extras::bare() {
    return bareNow.load();
}
bool game_extras::dressing() {
    return blackAsked.load() != 0 || ironAsked.load() != 0 || changing.load();
}
bool game_extras::symbiote(bool on) {
    if (!outfits.load() || !hero.load())
        return false;
    if (blackOn.exchange(on) != on)
        blackAsked = on ? 1 : 2;
    return true;
}
bool game_extras::stark() {
    return !blackOn.load() && (starkNow.load() || ironNow.load() || ironOn.load() || secondNow.load());
}
bool game_extras::iron() {
    return ironOn.load();
}
bool game_extras::ironSpider(bool on) {
    if (!outfits.load() || !hero.load() || blackOn.load())
        return false;
    // His arms are in until the wheel has them out (the player, December 24: "arms
    // come out through gadget wheel").
    armsWanted = false;
    if (ironOn.exchange(on) != on) {
        ironAsked = on ? 1 : 2;
        bootAsked = on ? 1 : 2;
    }
    return true;
}
bool game_extras::ironWheel() {
    return ironNow.load() && !blackOn.load();
}
bool game_extras::ironArms() {
    return ironOn.load() && armsWanted.load();
}
void game_extras::turnArms() {
    const bool out = !(ironOn.load() && armsWanted.load());
    if (!ironOn.load() && !ironSpider(true))
        return;
    armsWanted = out;
}
bool game_extras::booting() {
    return bootOn.load(std::memory_order_relaxed);
}
void game_extras::glass(uintptr_t instance) {
    if (!instance || instance != glassBody.load(std::memory_order_relaxed))
        return;
    __try {
        auto* at = reinterpret_cast<uint8_t*>(instance + 0xbd);
        const uint8_t now = glassNow.load(std::memory_order_relaxed);
        ++glassDrawn;
        if (*at != now) {
            ++glassUndone;
            *at = now;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}
void game_extras::leaping() {
    leapUntil = GetTickCount64() + 300;
}
void game_extras::unseen(bool on) {
    unseenNow = on;
}
void game_extras::provoked() {
    provokedMs = GetTickCount64();
}
void game_extras::allowMask(bool on) {
    maskAllowed = on;
}
uint32_t game_extras::shirtChoices() {
    return shirtsChosen.load(std::memory_order_relaxed);
}
bool game_extras::peter() {
    return peterNow.load(std::memory_order_relaxed);
}
bool game_extras::atHome() {
    return venueNow.load(std::memory_order_relaxed) == 0;
}
int game_extras::venue() {
    return venueNow.load(std::memory_order_relaxed);
}
void game_extras::use(home_spots::Spot spot) {
    useWanted = static_cast<uint8_t>(spot);
}
bool game_extras::told(char* text, unsigned size) {
    AcquireSRWLockShared(&tellLock);
    const bool now = GetTickCount64() < tellUntil;
    if (now)
        std::snprintf(text, size, "%s", tellText);
    ReleaseSRWLockShared(&tellLock);
    return now;
}
game_extras::Visit game_extras::visited() {
    return static_cast<Visit>(visitDone.exchange(0));
}
bool game_extras::wear(uint64_t heroRecord, bool civilian) {
    if (!outfits || !heroRecord || blackOn.load())
        return false; // the black suit has no mask to take off
    hero = heroRecord;
    byMask = civilian;
    wanted = civilian ? 1u : 2u;
    return true;
}
void game_extras::disarm(uint64_t record, Vec3 velocity) {
    if (!weapons || !record || !finite(velocity))
        return;
    AcquireSRWLockExclusive(&dropLock);
    for (auto& a : asks)
        if (!a.record || a.record == record) {
            a = {record, limited(velocity, 8)};
            break;
        }
    ReleaseSRWLockExclusive(&dropLock);
}
uint32_t game_extras::weaponOf(uint64_t record, bool& dropped) {
    dropped = false;
    if (!weapons || !record)
        return 0;
    __try {
        const auto helper = componentOf(record, dropHelperType);
        uint32_t weapon{};
        if (helper) {
            std::memcpy(&weapon, reinterpret_cast<const void*>(helper + 0x48), sizeof(weapon));
            dropped = *reinterpret_cast<const uint8_t*>(helper + 0x4d) != 0;
        }
        return weapon;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
bool game_extras::armed(uint64_t record) {
    if (!weapons || !record)
        return false;
    __try {
        const auto helper = componentOf(record, dropHelperType);
        uint32_t weapon{};
        if (helper)
            std::memcpy(&weapon, reinterpret_cast<const void*>(helper + 0x48), sizeof(weapon));
        return weapon && !*reinterpret_cast<const uint8_t*>(helper + 0x4d);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
game_extras::Done game_extras::done() {
    return {weaponsOut.load(), outfitsOn.load()};
}
