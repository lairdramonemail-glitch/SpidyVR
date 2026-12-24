#pragma once
#include "foes.hpp"
#include "math.hpp"
#include "powers.hpp"
#include "ride.hpp"
#include "guns.hpp"
#include <cstdint>
#include <vector>

// The body of the other two Spider-Men (allies.hpp has their minds): the
// game's own double of its hero (npc_spiderman_proxy.actor: his model and his
// moves, no bot), in the Raimi and the Amazing suit's models. The drone
// gadget's spawn (d2dff0) brings or sends them away instead of its drone.
namespace spidy::game_allies {
// Main thread hooks; `base` is the game's image.
void install(uintptr_t base);
void uninstall();
// SpidyAllies of the ray module (game_grab.cpp); null: none.
void minds(unsigned long(__stdcall* exchange)(void*));
// Called on the game's main thread each update (game_extras). street: free in
// the city, where villains may join a crime (foes::Street).
void update(uint64_t heroRecord, bool street);
// Starts a place's fight around him; false: one is on, or it cannot be. Main
// thread.
bool fight(const foes::Fight&);
// The penthouse with Peter's things (home_decor.hpp): as a visit there is asked
// for, and whether he is in it. Main thread.
void goingHome();
// One of them comes in at this enemy with a takedown. False: neither is
// there. Any thread.
bool takedown(uint64_t enemy);
// Where the player's eyes are and look; and whom one of them could take without
// a sound now, unaware there (stealth.hpp): `at` his chest. 0: nobody.
void gaze(Vec3 eyes, Vec3 look);
uint64_t quietPrey(Vec3& at);
// Spider-Man's health as a share of the most he can have; -1: not known now.
float heroHealth();
// One of Peter's web shooters in this hand of his (0 left, 1 right; -1 none):
// the game's own, off its strap.
void holdShooter(int hand);
// The guns of the body the player is in (guns.hpp): what each hand holds that
// was lying about, and how often each has fired; and what there is.
struct GunsWish {
    uint32_t holds[2]{}, fires[2]{}, letGo{}; // letGo: his own gun, dropped so many times
    Vec3 fling[2]{};                         // how each hand goes
    bool ownBang{};                          // the player's own sound is played: not the game's besides
    Vec3 muzzle[2]{}, way[2]{};              // where the last shot of each left, and where to
};
struct GunsSeen {
    bool bullets[2]{}; // the gun in that hand sends the game's own bullets, with its own flash
    spidy::guns::Kind own{}; // the body's own, in its right hand
    struct Loose {
        uint32_t handle{};
        spidy::guns::Kind kind{};
        Vec3 at{};
    } loose[8];
    uint32_t count{};
    // The weapons in the enemies' hands near by.
    struct Armed {
        uint64_t owner{}, weapon{};
        uint32_t handle{};
        Vec3 at{};
    } armed[12];
    uint32_t armedCount{};
    uint32_t gunsKnown[24]{};
    bool isGun(uint32_t handle) const {
        for (const auto g : gunsKnown)
            if (g && g == handle)
                return true;
        return false;
    }
    bool held[2]{};   // a gun is there, in that hand
    Vec3 axes[2][3]{}; // and how it is turned
    bool quiet = true; // the game plays no shot of its own
};
GunsSeen guns(const GunsWish& wish);
// One of the game's own sounds of Spider-Man, by the event it hangs on: he takes
// hold of a wall, or a blow. Any thread.
enum class HeroSound : uint32_t { sticks = 1, hurt = 2, catTakedown = 4, catGrapple = 8, calm = 16, wind = 32 };
void sound(HeroSound what);
// The small animals in a hand (stepCritters).
constexpr float critterReach = .38f;
struct CrittersWish {
    bool tracked[2]{}, holds[2]{};
    Vec3 palm[2]{}, way[2]{}, up[2]{}, fling[2]{};
    Vec3 aim[2]{}; // the way the hand points: one that is pointed at can be pulled to it
    float floor{};
};
struct CrittersSeen {
    bool close[2]{}, sees[2]{}, has[2]{}; // close: at the hand; sees: pointed at
    Vec3 seenAt[2]{};
    Vec3 at[8]{}; // those near by
    uint32_t count{};
};
CrittersSeen hold(const CrittersWish& wish);
bool here();
// Where the player's stick goes, and how far off the ground ends that way
// (ledge_care.hpp). Any thread.
void heading(Vec3 way);
float ledge();
void pace(float share);
void atHome(bool now);
// Their webs, for the headset: from a hand to where it holds. How many.
struct Web {
    Vec3 hand{}, anchor{};
};
constexpr unsigned mostWebs = 4;
unsigned webs(Web (&out)[mostWebs]);
// Training (rival.hpp): a press at its place brings the next of them, then
// ends it. big: there is room for both. What the sign says of it. Main thread.
const char* train(bool big);
void leftPlace(); // out of it: it is over
// How he fights; from the VR settings. Any thread.
void trainAs(bool mirror, int delayMs, int level, bool balance);
// What became of the player, each counted since the start; any thread.
struct Bout {
    bool on{};
    uint32_t knocked{}; // rival::Knock::Phase
    uint32_t launches{}, impacts{}, struck{}, blocked{}, recovered{};
    float impact{};
};
Bout bout();
// Whom he could pull up to the ceiling now (0: nobody), where, and whether
// another would see it; and the press that does it. Any thread.
uint64_t prey(Vec3& at, bool& watched);
void pullUp();
// The black suit's takeover (ride.hpp): what the player wants of it now, and how
// it stands. Each headset frame.
ride::Seen ridden(const ride::Wish& wish);
// Miles and the symbiote (powers.hpp): who he is and what the wheel has chosen,
// and what of it is to be seen. Any thread.
void powers(spidy::powers::Form form, spidy::powers::Power power, uint32_t covers = 0);
// How many of the mod's tendrils are to be out (tendril_rig::most at the most),
// and the slam: both fists came down.
void tendrils(unsigned count);
void slam();
struct Seen {
    float energy = 1, charge[2]{};
    bool cloaked{};
    uint32_t blows{}, count{}, casts{}, castKind{}; // casts: abilities gone off, the last a powers::Power
    float tendril[2]{};
    float chainLeft{}; // of Miles's electric web, till it is ready again
    spidy::powers::Strand strands[spidy::powers::mostStrands];
};
Seen powersSeen();
// The suit the player wears is the first's (1) or the second's (2) of the other
// two: that one is not called, nor at home. Any thread.
void himself(uint32_t mask);
// How many enemies stand close by him. Any thread.
unsigned enemiesClose();
// Pete from the wheel of Miles: called, or sent away again. True: he comes. Any thread.
bool callPete();
// Black Cat's grenades and finishers (black_cat.hpp).
struct CatSeen {
    unsigned flies{}, bursts{}, burst{};
    bool hidden{};
};
void catThrow(unsigned item, Vec3 from, Vec3 velocity);
void catHold(unsigned item, Vec3 at);
void catFinish(std::uint64_t victim);
// While her takedown plays out: the controls are not the player's.
bool catBusy();
// The view from inside her while it does: where her head is and the way she began.
struct CatView {
    bool on{};
    Vec3 head{}, look{};
};
CatView catView();
CatSeen catSeen();
// The Iron Spider's arms, out (their actor's handle; 0: in): they fight for him.
void ironArms(uint32_t actor);
// The second's better suit is there (the "Enhanced TASM 2" mod).
bool enhancedAndrew();
// Who of the two is saying something now: 1 Tobey, 2 Andrew, 3 the two of
// them together, 0 neither. Any thread.
unsigned talking();
// The black suit's own words, from the player's clips (voices/symbiote: fight_1.wav,
// over_1.wav, take_1.wav, ...). A blow of his landed, somebody is down by a
// finishing move, or he is about to go into another. Any thread.
enum class Dark : uint32_t { blow, finisher, take };
void dark(Dark what);
// A sound of the player's own (16-bit mono WAV, 44100 a second), from the
// game's folder \spidy_voices; empty: none.
std::vector<uint8_t> ownSound(const char* name);
// Whether the game's archives hold this asset in this size (a mod's): 1, -1
// for another, 0 not known yet. `what`: its name for the log.
int archived(const char* path, const char* what);
// This model asked for, and whether it is there to be put on by now. On the game's
// update thread.
bool modelHere(const char* path, bool asks);
// The game plays a scene of its own now (a cutscene, a load): they are gone for
// as long, and beside him again after. Each frame; any thread.
void scene(bool on);
} // namespace spidy::game_allies
