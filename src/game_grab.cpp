// Runs the web grab against the game's actors, inside the swing's world-query
// callback: picks come from the candidate watch, props move by their Havok
// bodies (native_bodies), an enemy a web pulls in is knocked into the game's
// own flung reaction, launched toward the hand and steered there, and what
// flies hurts what it strikes. An enemy the web only holds, or one the game
// would not fling, is steered through his mover, the game's rays keeping him
// out of walls and the ground.
#include "spidy/balance.hpp"
#include "spidy/jolt.hpp"
#include "spidy/ledge_care.hpp"
#include "spidy/guns.hpp"
#include "spidy/game_perch.hpp"
#include "spidy/game_grab.hpp"
#include "spidy/black_cat.hpp"
#include "spidy/allies.hpp"
#include "spidy/rival.hpp"
#include "spidy/solid_hand.hpp"
#include "spidy/limbs.hpp"
#include "spidy/game_focus.hpp"
#include "spidy/game_guard.hpp"
#include "spidy/game_punch.hpp"
#include "spidy/game_shooter.hpp"
#include "spidy/native_bodies.hpp"
#include "spidy/native_movement.hpp"
#include "spidy/native_query_context.hpp"
#include <algorithm>
#include <utility>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <windows.h>
using namespace spidy;
using namespace spidy::game_grab;
// Read by probes like SpidySwingData: odd `sequence` while it changes.
extern "C" {
__declspec(dllexport) Data SpidyGrabData;
__declspec(dllexport) TieData SpidyTieData;
}
namespace {
using game_targets::Candidate;
using game_targets::Kind;
// A target's centre above its actor transform (feet, or the base of a prop),
// its radius and its mass for the web. A bot's centre and radius are a
// street thug's carried over to his size (game_targets::Size).
struct Shape {
    float lift, radius, mass;
    TargetKind core;
};
Shape shape(const Candidate& c) {
    switch (c.kind) {
    case Kind::throwable:
        return {.45f, .45f, 30, TargetKind::Object};
    case Kind::bot:
        return {c.size.height(.95f), c.size.width(.45f), 80, TargetKind::Character};
    case Kind::pedestrian:
        return {.95f, .4f, 70, TargetKind::Character};
    }
    return {.5f, .4f, 50, TargetKind::Object};
}
// Whether a sphere at `centre` touches the standing bot `c` whose actor is at
// `feet`: the strikes' capsule, a street thug's, carried over to his size.
bool touchesBot(Vec3 centre, float radius, const Candidate& c, Vec3 feet, const StrikeConfig& strikes) {
    StrikeConfig sized = strikes;
    const float bottom = c.size.height(0);
    sized.characterHeight = c.size.height(strikes.characterHeight) - bottom;
    sized.characterRadius = c.size.width(strikes.characterRadius);
    return touches(centre, radius, feet + Vec3{0, bottom, 0}, sized);
}
// A command lasts long enough for one slow frame, like the swing's.
constexpr uint32_t leaseMs = 150;
constexpr float maxDriveSpeed = 40, landingSpeed = 1.5f;
// The kinetic blow that knocks an enemy into the game's flight (measured
// October 8: kKinetic, kFlyBack, KnockbackAmount 10, ImpactImpulse 30 gave
// BotStateFlung every time; kMelee and kExplosion only a stagger). A web that
// pulls him in deals it, and once he came down, a pull reknockSeconds after
// the last blow. It lands within a step or two; one that has not flung him by
// knockWait never will (a heavy, a scripted scene), and his mover is steered
// instead.
constexpr float knockDamage = 2, knockAmount = 10, knockImpulse = 30, knockWait = .25f, reknockSeconds = 1.5f;
// Which webs pull him in, and the launch his flight starts with (web_grab's
// PullConfig). In the session of October 8, 15:36, the first taut step
// knocked thugs while the hand began its yank, and the flight took the web's
// pull from his standing pace instead of a launch: they dropped where they
// stood and lay there. The launch waits launchSeconds for its flight. A throw
// of more than throwKnockSpeed knocks one lying where the web laid him into
// the flight the throw gives.
constexpr float launchSeconds = .6f, throwKnockSpeed = 4;
// A new launch reverses the motion the flight had (the game's own blow sends
// him away from the player): for settleSeconds after one, a change of pace is
// no impact and a flight that ends is no landing.
constexpr float settleSeconds = .15f;
// A bot let go of is watched for its landing for this long; a thrown prop
// for what it strikes.
constexpr float freeFlightSeconds = 6, thrownSeconds = 4;
struct Tracked {
    Candidate who{};
    uint64_t actor{}, mover{};
    Vec3 position{}, velocity{}; // centre, at the latest step
    float quick = 1; // the slowed world's seconds per real one as the hand last moved him (advanceQuick)
    bool seen{}, gone{};
    // Props: the web gave it a command in the latest step.
    bool driven{};
    // Bots. flying: the web steers the game's own flight (BotStateFlungLocal);
    // flew: it did since the web caught it. steering: its mover takes the
    // web's velocity (on his feet on a web that only holds him, or a bot the
    // game would not fling); grounded: standing on the ground at the latest
    // such step. flingAsked: the game was asked to fling it. falling: let go
    // of off the ground on its mover, Spidy brings it down along `flight`.
    bool flying{}, flew{}, steering{}, grounded{}, flingAsked{}, falling{};
    // People of the crowd: held or falling, placed by Spidy (carry()), as they
    // were turned when the hand took them.
    bool carried{};
    float handHeld{}; // how long he has been in a hand
    // How far below his feet's height above a floor he was taken (one who sits:
    // his place is lower than a standing man's, and lifted to that in one step
    // he shot into the sky, December 23); the last floor under him; how hard he
    // came down.
    float sunk{}, floor = -1e9f, fell{};
    // On his feet in a hand: since he was last staggered (grip()).
    float handStill = 1e3f;
    float facing[16]{};
    Vec3 flight{};
    float airborne{};
    // Snatched: yanked by a player in the air, it comes to him and floats
    // before him (snatch()). snatchAge: since the yank; floated: beside him.
    bool snatched{};
    float snatchAge{}, floated{};
    // Knocked off his feet, his flight starts with `launch` (a yank's arc, an
    // arc to the hand, a throw) while `launching`, for up to launchSeconds
    // (launchAge so far). settle: seconds since a launch or a throw last set
    // the flight's velocity anew.
    Vec3 launch{};
    bool launching{};
    float launchAge{}, settle{};
    // Seconds since the web knocked it into a flight (negative: never), since
    // the game took a flight the web let go of (negative: none), since a prop
    // was let go of (negative: held, or never).
    float knocked = -1, free = -1, thrown = -1;
    // Let go of by a web: this long yet, a wall he flies into has him (pin()).
    float pinnable{};
    // The web tie (hold()): since he arrived at his place (-1: not yet),
    // since the tie's last webbing hit him, and how many did.
    float tieContact = -1, tieWebbed = -1;
    uint32_t tieWebs{};
    // Once arrived: the nearest he came to his place, and how long he has
    // come no nearer (he is against his surface: settled there).
    float tieNearest = 1e9f, tieStill{};
    bool tieMarked{};
    // The game's stick asked of him (native_bodies::stick): how many times,
    // and since the last (-1: never).
    uint32_t tieSticks{};
    float tieAsked = -1;
    // Webbed on his way, out of his cocoon's state (hold).
    bool tiePrewebbed{};
    // What it struck. `expected`: the velocity it was given for this step (by
    // the web, or its flight under gravity). The web's velocity reaches the
    // game a frame later, and the game draws a bot a frame late or early now
    // and then, so a flight is measured over two steps (`paced`, from where it
    // was two steps before), and struck something when it stops short of the
    // fastest it went in the three steps before (`cruise`).
    Vec3 expected{}, paced{}, back1{}, back2{};
    float dt1{}, cruise{};
    float speeds[3]{};
    uint32_t seenSteps{};
    // HAND GRAB: blows in a row that brought no flight (grip()).
    unsigned handMisses{};
};
// Bots a strike hurt lately: no other blow before `until` (GetTickCount64).
struct Shield {
    uint64_t record{}, until{};
};
uintptr_t base{};
Call driveCall{}, drivenCall{};
uint32_t offered{};
// The VR settings' switch (allow()); offered stays as started.
bool allowed = true;
game_targets::Watch watch;
std::vector<Candidate> candidates;
std::vector<Tracked> tracked;
std::vector<TargetCommand> commands;
std::vector<Shield> shields;
// An enemy is easier to point a web at than the web grab's own 4 degrees (the
// player, December 22: "make even aiming a little easier").
GrabConfig easier() {
    GrabConfig c;
    c.aimCone = .1f;
    // And to take hold of: a hand near it has it ("the grab point is pushed out
    // slightly further", December 22).
    c.handReach = .34f;
    c.moves = true;
    // What is in the hand is in the hand ("I don't want it to look like there's
    // a force pulling it out my hand", December 23).
    c.handResponse = 70;
    c.handSpin = 900;
    c.handSlip = 2.5f;
    return c;
}
WebGrab core{easier()};
WebTies ties{TieConfig{}};
bool tieReady{};
// WEB TIE (allowTies); and whether the state log watches tied bots (step).
bool tiesAllowed{}, statesWatched{};
// Bots seen webbed up, and when (GetTickCount64), for game_grab::cocooned.
std::unordered_map<uint64_t, uint64_t> cocoonSeen;
// The bot each hand's web held lately (game_grab::heldLately).
struct Lately {
    uint64_t target{};
    float since = 1e9f;
};
Lately lately[2];
// Those he trains against (rival.hpp), by their actor records.
struct Rival {
    uint64_t record{}, health{};
    float left = -1, webbed{}, inHand{}, stuck{}, told{};
    rival::Mirror mirror;
    rival::Mirror::Out does;
};
Rival rivals[rival::most];
std::atomic<bool> symbioteOn{}, tendrilsOut{}; // powers.hpp
std::atomic<uint32_t> slamsAsked{};
bool isRival(uint64_t record) {
    return record && (record == rivals[0].record || record == rivals[1].record);
}
uint64_t tiesDown{}, tiesStuck{};
const StrikeConfig strikes{};
uint64_t driveSerial{}, stepped{}, botsLanded{};
// The player's actor record at the latest step: the one who deals the web's
// blows.
uint64_t hero{};
// The player as the latest input sample has him (claim()): his centre, his
// velocity in the game's time, whether he stands.
Body heroBody{{}, {}, true};
size_t counted{};
// The target each hand's web last let go of, until when its web is drawn
// trailing it (GetTickCount64). Left where the target was when let go, the
// web hung in the air there as if still attached.
struct Trail {
    uint64_t record{}, until{};
    bool byHand{}; // it was in the hand itself: no web is drawn after it
};
Trail trails[2];
SRWLOCK output = SRWLOCK_INIT;

bool read(uintptr_t p, void* out, size_t n) {
    __try {
        if (p < 0x10000)
            return false;
        std::memcpy(out, reinterpret_cast<void*>(p), n);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool offers(Kind kind) {
    return offered & (1u << static_cast<unsigned>(kind));
}
// What the webs catch: props, and the enemies among the bots who are still
// in the fight. On October 8, 15:36, pulls took civilians: every bot was
// offered; until October 12 they took the knocked out and the thugs of waves
// to come.
// (game_guard) No enemy whose guard stands - a baton's, a swordsman's, a brute's, a shield's - is dragged by
// a web until his guard is open. ignoreGuard: the pick that finds out whether one was refused.
bool takes(const Candidate& c, bool ignoreGuard = false) {
    return offers(c.kind) && c.kind != Kind::pedestrian && !(c.traits & game_targets::loose) &&
           (c.kind != Kind::bot ||
                              (game_targets::fighting(base, c) && (ignoreGuard || !game_guard::holds(c))));
}
uintptr_t pointer(uintptr_t p);
// Whether the game draws somebody at all: the crowd keeps those it is done with, hidden, for later.
bool shown(const Candidate& c) {
    uint32_t flags{};
    return read(pointer(c.record) + 0x5c, &flags, 4) && !(flags & 0xff000020);
}
// What only the hand itself takes, never a web: people on the street, the
// civilians among the bots, and loose things nobody made to be thrown.
bool byHand(const Candidate& c) {
    if (!offers(c.kind) || (c.traits & game_targets::vehicle))
        return false;
    if (c.kind == Kind::bot)
        return (c.traits & game_targets::civilian) && !(c.traits & (game_targets::neutral | game_targets::boss)) &&
               game_targets::up(base, c) && !game_targets::held(base, c);
    return (c.kind == Kind::pedestrian && shown(c)) || (c.traits & game_targets::loose);
}
Tracked* track(uint64_t record) {
    for (auto& t : tracked)
        if (t.who.record == record)
            return &t;
    return nullptr;
}
uintptr_t pointer(uintptr_t p) {
    uintptr_t v{};
    read(p, &v, sizeof(v));
    return v;
}
// An actor's handle: the actor is what its record's first field points to.
uint32_t actorHandle(uint64_t record) {
    uint32_t handle{};
    read(pointer(record) + 0x64, &handle, sizeof(handle));
    return handle;
}
// Everything this kind needs to be moved is there.
bool movable(const Candidate& c) {
    switch (c.kind) {
    case Kind::throwable:
        return c.physics != 0;
    case Kind::bot:
        return c.machine && game_targets::botMover(base, c);
    case Kind::pedestrian:
        return native_bodies::holdsPeople();
    default:
        return false;
    }
}
Tracked* follow(const Candidate& c, Vec3 centre) {
    if (auto* t = track(c.record))
        return t;
    Tracked fresh{c};
    read(c.record, &fresh.actor, sizeof(fresh.actor));
    fresh.mover = game_targets::botMover(base, c);
    fresh.position = centre;
    fresh.seen = true;
    tracked.push_back(fresh);
    return &tracked.back();
}
// A brute: his web brings the player to him, whether he guards or not. In the
// black suit nobody is one (the player, December 23: "in symbiote mode there are
// no restrictions, he can pull, stun, web any enemy, even brutes").
bool brute(const Candidate& c) {
    return c.kind == Kind::bot && !symbioteOn.load(std::memory_order_relaxed) && (c.traits & game_targets::guardBrawler) != 0;
}
// The candidate a web along the ray takes (TargetQueries::pick), and its centre.
const Candidate* nearest(Vec3 origin, Vec3 direction, float distance, float cone, Vec3& centre,
                         bool ignoreGuard = false) {
    const Candidate* best{};
    float bestMiss = cone, bestDistance = 1e9f;
    for (const auto& c : candidates) {
        if (!takes(c, ignoreGuard || brute(c)))
            continue;
        Vec3 at{};
        if (!game_targets::position(c, at))
            continue;
        const auto s = shape(c);
        at += Vec3{0, s.lift, 0};
        // A standing person is a tall target: its sphere covers head to knees.
        const float radius = s.core == TargetKind::Character ? s.radius * 2 : s.radius;
        const float miss = rayMiss(origin, direction, distance, at, radius);
        const float away = length(at - origin);
        if (miss > bestMiss + 1e-4f || (miss > bestMiss - 1e-4f && away >= bestDistance) || !movable(c))
            continue;
        best = &c;
        centre = at;
        bestMiss = miss;
        bestDistance = away;
    }
    return best && game_targets::live(base, *best) ? best : nullptr;
}
// The skeletons, from the module that poses them (game_grab::limbs); none
// before it says: enemies are held whole then.
limbs::Calls limbCalls{};
limbs::Wrench wrenches[2];
limbs::Shoves shoves;
// The player's palms at the latest sample.
Vec3 palms[2]{};
Quat palmTurns[2]{};
Vec3 tips[2]{}; // the fingertips, a hand's length down the grip
bool palmsKnown[2]{};
// Whom each empty hand was last stopped by: a grip then has that one ("if the
// hand collides with the npc it should be easier to grab", December 23).
uint64_t bumped[2]{}, bumpedAt[2]{};
bool bumps(uint64_t who, Vec3 hand) {
    for (unsigned i = 0; i < 2; ++i)
        if (bumped[i] == who && GetTickCount64() - bumpedAt[i] < 400 && length(hand - palms[i]) < .3f)
            return true;
    return false;
}
float squeezes[2]{};
limbs::Choke chokes[2];
Vec3 wristBefore[2]{};
struct Bones {
    limbs::Joints joints;
    limbs::Place place;
    uintptr_t data{};
    Vec3 at(int joint) const {
        Vec3 p{};
        return read(data + static_cast<uintptr_t>(joint) * 64 + 48, &p, sizeof(p))
                   ? place.toWorld(p)
                   : Vec3{std::numeric_limits<float>::quiet_NaN(), 0, 0};
    }
};
bool bones(const Candidate& c, Bones& out) {
    float m[16]{};
    const auto entity = pointer(c.record);
    out.data = entity ? pointer(entity + 0xd8) : 0;
    if (!limbCalls.joints || !out.data || !read(entity, m, sizeof(m)))
        return false;
    out.place = limbs::Place::of(m);
    return out.place.ok() && limbCalls.joints(out.data, &out.joints);
}
GrabTarget described(const Candidate& c, Vec3 centre, Vec3 velocity) {
    const auto s = shape(c);
    GrabTarget out{c.record, s.core, centre, velocity, s.mass, s.radius};
    out.heavy = brute(c);
    return out;
}
// What somebody has in his hand (a phone, a bag, a coffee; a thug's weapon): a
// grip closed at that hand takes that and not his arm ("I should be able to
// grab whatever it is they are holding", December 23). He lets go of it, and the
// hand has it as soon as the watch knows it for a thing of its own.
struct Asked {
    uint64_t who{}, until{};
};
Asked asked[2];
float squeezedBefore[2]{};
int asking(Vec3 hand) {
    for (int i = 0; i < 2; ++i)
        if (GetTickCount64() < asked[i].until && length(hand - palms[i]) < .15f)
            return i;
    return -1;
}
class Targets final : public TargetQueries {
  public:
    std::optional<GrabTarget> pick(Vec3 origin, Vec3 direction, float distance, float cone) const override {
        Vec3 centre{};
        const auto* best = nearest(origin, direction, distance, cone, centre);
        if (!best) {
            // Nothing to take: but one whose guard stands under the aim is a pull refused, and the headset
            // says so (with the guards on: off, nobody guards and nothing is looked for again).
            if (game_guard::running())
                if (const auto* guarded = nearest(origin, direction, distance, cone, centre, true))
                    if (game_guard::holds(*guarded))
                        game_guard::refused(*guarded);
            return {};
        }
        // The log says why the guard of an enemy with one let this pull take him (nothing for the others).
        game_guard::taken(*best);
        const auto* t = follow(*best, centre);
        return described(*best, t->position, t->velocity);
    }
    // HAND GRAB: the throwable or the enemy nearest the hand.
    std::optional<GrabTarget> touching(Vec3 hand, float reach) const override {
        const Candidate* best{};
        // His things first: one he has just let go of is on its way.
        const int asks = asking(hand);
        const bool taking = reach <= core.config().handReach + .001f; // else only whether something is near
        if (asks >= 0 && taking)
            reach = .6f;
        Vec3 centre{};
        float nearestGap = reach;
        limbs::Touch part;
        for (const auto& c : candidates) {
            const auto s = shape(c);
            if ((!takes(c, brute(c)) && !byHand(c)) || !movable(c))
                continue;
            if (asks >= 0 && taking && s.core == TargetKind::Character)
                continue;
            // One already moved is where its body is, not where its actor rests.
            const auto* t = track(c.record);
            Vec3 at{};
            if (t && t->seen && !t->gone)
                at = t->position;
            else if (game_targets::position(c, at))
                at += Vec3{0, s.lift, 0};
            else
                continue;
            // A person is a capsule, head to feet; `at` is his middle.
            const float half = s.core == TargetKind::Character ? std::max(s.lift - s.radius * .6f, 0.f) : 0.f;
            const float radius = s.core == TargetKind::Character ? s.radius * .6f : s.radius;
            const Vec3 axis = at + Vec3{0, std::clamp(hand.y - at.y, -half, half), 0};
            float gap = length(axis - hand) - radius;
            limbs::Touch touched;
            // By his real arms and legs, where they are: from near enough that
            // one stretched out could be in the hand.
            if (s.core == TargetKind::Character && gap < reach + 1) {
                Bones b;
                if (bones(c, b)) {
                    const auto t = limbs::touch(b.joints, hand, [&](int joint) { return b.at(joint); }, .07f);
                    if (std::isfinite(t.gap) && t.gap < 1e3f) {
                        touched = t;
                        gap = t.gap;
                    }
                }
            }
            if (s.core == TargetKind::Character && gap < reach + 1 && bumps(c.record, hand))
                gap = std::min(gap - .3f, -.01f); // his hand is on this one
            if (!(gap <= nearestGap))
                continue;
            part = touched;
            best = &c;
            centre = at;
            nearestGap = gap;
        }
        if (!best || !game_targets::live(base, *best))
            return {};
        const auto* t = follow(*best, centre);
        auto out = described(*best, t->position, t->velocity);
        if (part.limb && finite(part.end)) {
            out.limb = part.limb;
            out.limbEnd = part.end;
        }
        if (out.kind == TargetKind::Character)
            out.toHand = part.toHand;
        return out;
    }
    bool limbRoot(std::uint64_t id, std::uint32_t limb, Vec3& root, float& reach) const override {
        const auto* t = track(id);
        Bones b;
        if (!t || t->gone || limb < 1 || limb > limbs::partCount || !bones(t->who, b))
            return false;
        if (limb == limbs::skull) {
            if (b.joints.chest < 0 || b.joints.head < 0)
                return false;
            root = b.at(b.joints.chest);
            reach = length(limbs::headCentre(root, b.at(b.joints.head)) - root);
            return finite(root) && std::isfinite(reach) && reach < 3;
        }
        const bool middle = limb > limbs::limbCount;
        const auto& chain = b.joints.limb[(limb - 1) % limbs::limbCount];
        if (chain.root < 0 || chain.mid < 0 || chain.end < 0)
            return false;
        root = b.at(chain.root);
        const Vec3 mid = b.at(chain.mid);
        reach = length(mid - root) + (middle ? 0.f : length(b.at(chain.end) - mid));
        return finite(root) && std::isfinite(reach) && reach < 3;
    }
    std::optional<GrabTarget> find(std::uint64_t id) const override {
        const auto* t = track(id);
        if (!t) {
            // A web struck it directly (owner): take it up like a pick.
            for (const auto& c : candidates) {
                Vec3 at{};
                if (c.record == id && (takes(c) || byHand(c)) && movable(c) && game_targets::live(base, c) &&
                    game_targets::position(c, at)) {
                    t = follow(c, at + Vec3{0, shape(c).lift, 0});
                    break;
                }
            }
        }
        if (!t || t->gone || !t->seen)
            return {};
        const auto s = shape(t->who);
        GrabTarget out{id, s.core, t->position, t->velocity, s.mass, s.radius};
        if (s.core == TargetKind::Object && t->actor)
            out.weight = native_bodies::weightOf(t->actor);
        return out;
    }
    // Body userData (+0x98) carries its actor's handle in the low 32 bits.
    std::optional<std::uint64_t> owner(std::uint64_t surface) const override {
        const auto world = pointer(base + 0x78939e8);
        const auto bodies = pointer(world + 0x28);
        uint32_t capacity{}, id{}, handle{};
        const uint32_t index = surface & 0xffffff;
        if (surface > UINT32_MAX || !bodies || !read(world + 0x30, &capacity, 4) || index >= capacity ||
            !read(bodies + index * 0xc0ull + 0x70, &id, 4) || id != surface ||
            !read(bodies + index * 0xc0ull + 0x98, &handle, 4) || !(handle >> 24))
            return {};
        for (const auto& t : tracked)
            if (!t.gone && actorHandle(t.who.record) == handle)
                return t.who.record;
        for (const auto& c : candidates)
            if (takes(c) && actorHandle(c.record) == handle)
                return c.record;
        return {};
    }
    // The enemies a throw may be aimed at: a guarding one too, since a thing thrown at him is one of the ways
    // to open his guard (game_guard).
    void characters(std::vector<GrabTarget>& out) const override {
        for (const auto& c : candidates) {
            const auto s = shape(c);
            Vec3 at{};
            if (s.core == TargetKind::Character && takes(c, true) && game_targets::position(c, at))
                out.push_back({c.record, s.core, at + Vec3{0, s.lift, 0}, {}, s.mass, s.radius});
        }
    }
} targets;
// The same targets for the aim markers: what a press would take, without
// taking it up. Only a press starts following its target.
class Glance final : public TargetQueries {
  public:
    std::optional<GrabTarget> pick(Vec3 origin, Vec3 direction, float distance, float cone) const override {
        Vec3 centre{};
        const auto* best = nearest(origin, direction, distance, cone, centre);
        if (!best)
            return {};
        const auto* t = track(best->record);
        return t && t->seen && !t->gone ? described(*best, t->position, t->velocity) : described(*best, centre, {});
    }
    std::optional<GrabTarget> find(std::uint64_t id) const override {
        if (const auto* t = track(id))
            return t->seen && !t->gone ? std::optional{described(t->who, t->position, t->velocity)} : std::nullopt;
        for (const auto& c : candidates) {
            Vec3 at{};
            if (c.record == id && takes(c) && movable(c) && game_targets::live(base, c) &&
                game_targets::position(c, at))
                return described(c, at + Vec3{0, shape(c).lift, 0}, {});
        }
        return {};
    }
    std::optional<std::uint64_t> owner(std::uint64_t surface) const override {
        return targets.owner(surface);
    }
} glance;

// A ray the game takes (native_rays::valid: a finite origin, a unit way, 1 cm
// to 1 km): any other one the swing's world refuses with error 2105, and the
// swing stops - VR with it (November 4, 10:59: a gone thug's position read
// as the world's origin, a ray from there over a kilometre long).
std::optional<RayHit> safeRay(const WorldQueries& world, Vec3 from, Vec3 way, float distance) {
    if (!finite(from) || !finite(way) || !std::isfinite(distance) || length(way) < .5f || distance < .02f ||
        distance > 200 || length(from) < 1e-3f)
        return {};
    return world.raycast(from, normalized(way), distance);
}
// Rays stand in for the collision a non-sweeping mover skips: the velocity
// loses what goes into a wall ahead, and the centre stays its lift above the
// ground. Returns whether the target stands on the ground.
bool guard(const Tracked& t, Vec3& v, float dt, const WorldQueries& world) {
    const auto s = shape(t.who);
    const float travel = length(v) * dt;
    if (travel > 1e-4f) {
        const Vec3 direction = v / length(v);
        if (const auto hit = safeRay(world, t.position, direction, travel + s.radius); hit && hit->fixed) {
            const Vec3 n = normalized(hit->normal);
            const float into = dot(v, n);
            if (into < 0)
                v -= n * into;
        }
    }
    const float reach = s.lift + std::max(0.f, -v.y * dt) + .1f;
    const auto ground = safeRay(world, t.position, {0, -1, 0}, reach);
    if (!ground || !ground->fixed)
        return false;
    const float height = t.position.y - ground->point.y;
    if (height + v.y * dt < s.lift)
        v.y = (s.lift - height) / dt;
    return height <= s.lift + .05f;
}
// The same for one Spidy places himself (carry()): looked for from his chest up,
// so that a floor his feet were pushed into is still found, and he comes out of
// it no faster than he could climb.
bool stand(Tracked& t, Vec3& v, float dt, const WorldQueries& world, bool& found) {
    const auto s = shape(t.who);
    const float lift = s.lift - t.sunk;
    if (const float travel = length(v) * dt; travel > 1e-4f) {
        const Vec3 direction = v / length(v);
        if (const auto hit = safeRay(world, t.position, direction, travel + s.radius); hit && hit->fixed)
            if (const Vec3 n = normalized(hit->normal); dot(v, n) < 0)
                v -= n * dot(v, n);
    }
    constexpr float over = .55f;
    const Vec3 from = t.position + Vec3{0, over, 0};
    const auto ground = safeRay(world, from, {0, -1, 0}, over + s.lift + std::max(0.f, -v.y * dt) + .1f);
    found = ground && ground->fixed;
    if (!found)
        return false;
    t.floor = ground->point.y;
    const float height = t.position.y - ground->point.y;
    if (height + v.y * dt < lift)
        v.y = std::min(std::max((lift - height) / dt, 0.f), 2.5f);
    return height <= lift + .05f;
}
// A bot's mover: the web's velocity for its next steps, or let go.
void steer(const Tracked& t, bool enabled, Vec3 velocity) {
    if (!driveCall || !t.mover)
        return;
    native_movement::Drive d;
    d.enabled = enabled;
    d.mover = t.mover;
    d.record = t.who.record;
    d.serial = ++driveSerial;
    d.leaseMs = enabled ? leaseMs : 0;
    d.options = 1; // a bot standing about does not sweep
    d.velocity = enabled ? limited(velocity, maxDriveSpeed) : Vec3{};
    if (driveCall(&d)) {
        AcquireSRWLockExclusive(&output);
        ++SpidyGrabData.driveFailures;
        ReleaseSRWLockExclusive(&output);
    }
}
// The web stops steering a bot: the game's flight takes over at the bot's
// own velocity, or, when the game would not fling it, Spidy brings it down.
void handOff(Tracked& t, Vec3 velocity) {
    steer(t, false, {});
    t.steering = false;
    native_bodies::fling(t.who.machine, t.who.record, velocity);
    t.falling = !native_bodies::flung(t.who.machine);
    t.flight = velocity;
    t.airborne = 0;
}
bool shielded(uint64_t record) {
    const auto now = GetTickCount64();
    return std::any_of(shields.begin(), shields.end(),
                       [&](const Shield& s) { return s.record == record && now < s.until; });
}
void shield(uint64_t record) {
    const auto now = GetTickCount64();
    shields.erase(std::remove_if(shields.begin(), shields.end(), [&](const Shield& s) { return now >= s.until; }),
                  shields.end());
    shields.push_back({record, now + static_cast<uint64_t>(strikes.cooldown * 1000)});
}
// One blow through the game's damage system, `damager` the actor it comes
// from (the game knocks the one it hits away from it). Kinetic: what a
// thrown body deals.
bool blow(uint64_t victim, uint64_t damager, Vec3 point, Vec3 direction, const StrikeBlow& b) {
    if (!victim || shielded(victim))
        return false;
    native_bodies::Damage d;
    d.victim = victim;
    d.damager = damager;
    d.point = point;
    d.direction = length(direction) > .5f ? normalized(direction) : Vec3{0, 0, 1};
    d.normal = d.direction * -1.f;
    d.amount = b.damage;
    d.type = 7; // kKinetic
    d.knockback = b.knockback;
    d.knockbackAmount = b.knockbackAmount;
    if (b.fling)
        d.impulse = knockImpulse;
    if (!native_bodies::damage(d))
        return false;
    shield(victim);
    return true;
}
// An enemy off his feet into the game's own flight, which the web then steers.
void knock(Tracked& t, Vec3 pull, float amount = knockDamage) {
    native_bodies::Damage d;
    d.victim = t.who.record;
    d.damager = hero;
    d.point = t.position;
    d.direction = length(pull) > .1f ? normalized(pull) : Vec3{0, 0, 1};
    d.normal = d.direction * -1.f;
    d.amount = amount;
    d.type = 7;      // kKinetic
    d.knockback = 5; // kFlyBack
    d.knockbackAmount = knockAmount;
    d.impulse = knockImpulse;
    t.knocked = 0;
    if (native_bodies::damage(d)) {
        AcquireSRWLockExclusive(&output);
        ++SpidyGrabData.launches;
        ReleaseSRWLockExclusive(&output);
    }
}
// A pull that is no yank launches him at the reel's speed, for no longer than
// a yank's flight.
PullConfig pulling() {
    PullConfig p;
    p.launchSpeed = core.config().reelSpeed * (symbioteOn.load() ? 1.5f : 1.f);
    p.maxLaunchTime = core.config().maxYankTime;
    return p;
}
// Off his feet onto `velocity`: the blow knocks him into the game's flight,
// which takes the launch at its first step.
void launchInto(Tracked& t, Vec3 velocity, float amount = knockDamage) {
    if (t.steering) {
        steer(t, false, {});
        t.steering = false;
    }
    knock(t, velocity, amount);
    t.launch = velocity;
    t.launching = true;
    t.launchAge = 0;
    t.flingAsked = false;
}
// ---- balance (balance.hpp): the enemies near, on their feet
constexpr float handKnockLight = .1f; // as handKnock
struct Unsteady {
    Candidate who{};
    uint64_t mover{};
    balance::Balance body;
    balance::Output out;
    Vec3 ankle[2]{};       // from his place, as the game had them when it began
    Vec3 pull{};           // this step's
    float still{}, idle{};
    bool driven{}, held{};
    jolt::Jolts parts; // jolt.hpp
    jolt::Pose jolted;
    bool breaks{}, drops{};
    Vec3 last{};
};
std::vector<Unsteady> unsteady;
struct Kick {
    uint64_t who{};
    Vec3 change{};
    Vec3 point{}, way{}; // a blow: where, and which way it went
    int level = -1;      // its knockback; -1 no blow
};
float fistPeak[2]{};     // how fast each hand has just been, m/s
SRWLOCK kickLock = SRWLOCK_INIT;
Kick kicks[16]{};
unsigned kickCount{};
std::atomic<bool> balanced{true}, balanceWanted{true};
void unbalance(uint64_t who, Vec3 change) {
    if (!balanced.load(std::memory_order_relaxed) || !who || !finite(change))
        return;
    AcquireSRWLockExclusive(&kickLock);
    if (kickCount < std::size(kicks))
        kicks[kickCount++] = {who, change};
    ReleaseSRWLockExclusive(&kickLock);
}
// A blow of the player's moves him besides hurting him; what the game itself
// throws him by (a knockdown, a flight) is left to it.
void sawBlow(const native_bodies::Damage& d) {
    if (d.damager != hero || d.amount <= .02f || d.knockback >= 4 || (d.type != 1 && d.type != 7) || d.statusType >= 0)
        return;
    if (!balanced.load(std::memory_order_relaxed) || !d.victim || !finite(d.direction) || length(d.direction) < .1f)
        return;
    AcquireSRWLockExclusive(&kickLock);
    if (kickCount < std::size(kicks))
        kicks[kickCount++] = {d.victim, {}, d.point, normalized(d.direction), std::max(d.knockback, 0)};
    ReleaseSRWLockExclusive(&kickLock);
}
bool stands(const Candidate& c) {
    return c.kind == Kind::bot && !isRival(c.record) && !(c.traits & (game_targets::boss | game_targets::vehicle)) && game_targets::live(base, c) &&
           game_targets::up(base, c) && !native_bodies::flung(c.machine) && !game_targets::held(base, c);
}
Unsteady* unsteadyOf(uint64_t who, bool make) {
    for (auto& u : unsteady)
        if (u.who.record == who)
            return &u;
    if (!make || unsteady.size() >= 6)
        return nullptr;
    for (const auto& c : candidates) {
        if (c.record != who || !stands(c))
            continue;
        Bones b;
        Vec3 at{};
        if (!game_targets::position(c, at) || length(at - heroBody.position) > 9 || !bones(c, b))
            return nullptr;
        const auto &l = b.joints.limb[2], &r = b.joints.limb[3];
        if (l.end < 0 || r.end < 0)
            return nullptr;
        Unsteady fresh;
        fresh.who = c;
        fresh.mover = game_targets::botMover(base, c);
        fresh.ankle[0] = b.at(l.end) - at;
        fresh.ankle[1] = b.at(r.end) - at;
        // In the middle of a stride one foot is up: both stand from here.
        for (auto& a : fresh.ankle) {
            a = limited(a, 1);
            a.y = std::clamp(std::min(fresh.ankle[0].y, fresh.ankle[1].y), .03f, .2f);
        }
        if (!fresh.mover)
            return nullptr;
        unsteady.push_back(fresh);
        return &unsteady.back();
    }
    return nullptr;
}
void drivePlace(Unsteady& u, bool on, Vec3 velocity) {
    if (!driveCall || (!on && !u.driven))
        return;
    u.driven = on;
    native_movement::Drive d;
    d.enabled = on;
    d.mover = u.mover;
    d.record = u.who.record;
    d.serial = ++driveSerial;
    d.leaseMs = on ? leaseMs : 0;
    d.options = 1;
    d.velocity = on ? velocity : Vec3{};
    driveCall(&d);
}
void stagger(const Tracked& t);
// The step his place takes, for a grip that has him on his mover.
Vec3 steps(uint64_t who) {
    const auto* u = unsteadyOf(who, false);
    return u && u->out.active ? u->out.travel : Vec3{};
}
// A blow: the part of him it lands on, as hard as the fist was fast.
void struckAt(Unsteady& u, const Kick& k) {
    Bones b;
    if (!bones(u.who, b) || b.joints.pelvis < 0 || b.joints.chest < 0 || b.joints.head < 0)
        return;
    jolt::Body body;
    body.pelvis = b.at(b.joints.pelvis);
    body.chest = b.at(b.joints.chest);
    body.head = limbs::headCentre(body.chest, b.at(b.joints.head));
    for (unsigned i = 0; i < 2; ++i) {
        const auto &arm = b.joints.limb[i], &leg = b.joints.limb[i + 2];
        if (arm.root < 0 || arm.mid < 0 || arm.end < 0 || leg.root < 0 || leg.mid < 0 || leg.end < 0)
            return;
        body.shoulder[i] = b.at(arm.root);
        body.elbow[i] = b.at(arm.mid);
        body.hand[i] = b.at(arm.end);
        body.hip[i] = b.at(leg.root);
        body.knee[i] = b.at(leg.mid);
        body.foot[i] = b.at(leg.end);
    }
    auto part = jolt::partAt(body, k.point);
    if (part == jolt::none)
        part = jolt::chest; // the game's own blow, told at his feet
    float hard = k.level <= 1 ? .75f : k.level == 2 ? 1.1f : 1.6f;
    unsigned nearer = length(palms[0] - k.point) < length(palms[1] - k.point) ? 0 : 1;
    if (palmsKnown[nearer] && length(palms[nearer] - k.point) < .7f && fistPeak[nearer] > .5f)
        hard = std::clamp(fistPeak[nearer] / 3.2f, .4f, 2.2f);
    const auto out = u.parts.strike(part, k.way, hard, brute(u.who) ? 2.6f : 1.f);
    u.body.push(out.push * (brute(u.who) ? 1.6f : 1.f)); // his weight counts once
    u.breaks |= out.interrupts;
    u.drops |= out.drops && !brute(u.who);
    u.last = k.way;
    if (limbCalls.note) {
        char line[80];
        std::snprintf(line, sizeof(line), "balance: struck at the %s, %.2f%s", jolt::names[part], hard, u.drops ? ", his leg gives" : "");
        limbCalls.note(line);
    }
}
void stepBalance(float dt) {
    balanced = balanceWanted.load();
    Kick now[16];
    AcquireSRWLockExclusive(&kickLock);
    const unsigned n = kickCount;
    std::copy(kicks, kicks + n, now);
    kickCount = 0;
    ReleaseSRWLockExclusive(&kickLock);
    if (!balanced.load() || !(dt > 0)) {
        for (auto& u : unsteady)
            drivePlace(u, false, {});
        unsteady.clear();
        return;
    }
    for (unsigned i = 0; i < n; ++i)
        if (auto* u = unsteadyOf(now[i].who, true)) {
            if (now[i].level >= 0)
                struckAt(*u, now[i]);
            else
                u->body.push(now[i].change);
        }
    for (auto& u : unsteady)
        u.held = false;
    // What the hands pull him by.
    for (unsigned i = 0; i < 2; ++i) {
        const auto& g = core.grabs()[i];
        if (g.phase == GrabPhase::None || !g.byHand || g.kind != TargetKind::Character)
            continue;
        const auto* t = track(g.target);
        if (!t || t->gone || t->flying || t->carried || t->launching)
            continue;
        Vec3 pull{};
        Vec3 root{};
        float reach{};
        if (g.limb && targets.limbRoot(g.target, g.limb, root, reach)) {
            const Vec3 way = g.limbAt - root;
            const float span = length(way);
            if (span > .05f)
                pull = way / span * std::clamp((span - reach * .94f) * 55, 0.f, 12.f);
        } else if (!g.limb) {
            pull = (core.heldCentre(static_cast<int>(i)) - t->position) * 34;
        }
        pull.y = 0;
        if (auto* u = unsteadyOf(g.target, length(pull) > .4f)) {
            u->pull += pull;
            u->held = true;
        }
    }
    for (auto it = unsteady.begin(); it != unsteady.end();) {
        auto& u = *it;
        Vec3 at{};
        auto* t = track(u.who.record);
        if (!stands(u.who) || !game_targets::position(u.who, at) || (t && (t->flying || t->launching || t->gone)) ||
            length(at - heroBody.position) > 12 || ties.tied(u.who.record)) {
            drivePlace(u, false, {});
            it = unsteady.erase(it);
            continue;
        }
        balance::Input in;
        in.dt = dt;
        in.at = at;
        in.from = heroBody.position;
        in.feet = {at + u.ankle[0], at + u.ankle[1]};
        in.pull = u.pull;
        in.sturdy = (brute(u.who) ? 2.6f : 1.f) * u.parts.steadiness();
        in.held = u.held;
        u.pull = {};
        u.out = u.body.update(in);
        u.jolted = u.parts.update(dt);
        if (u.drops && !u.out.falls) {
            u.out.falls = true;
            u.out.fall = Vec3{u.last.x, 0, u.last.z} * 1.2f + Vec3{0, .3f, 0};
        }
        if (u.breaks) {
            u.breaks = false;
            u.out.interrupts = true;
        }
        if (u.parts.dazed())
            u.out.unsteady = std::max(u.out.unsteady, .5f);
        if (u.out.falls) {
            const Vec3 fall = u.out.fall;
            const Candidate who = u.who;
            drivePlace(u, false, {});
            it = unsteady.erase(it);
            if (auto* down = follow(who, at + Vec3{0, shape(who).lift, 0})) {
                launchInto(*down, fall, handKnockLight);
                if (limbCalls.note)
                    limbCalls.note("balance: he goes over");
            }
            continue;
        }
        if (u.out.active || u.jolted.any || u.parts.dazed()) {
            u.idle = 0;
            // As he loses it he stops what he was at, and he starts nothing
            // new before he has it back; a brute minds only the step.
            u.still += dt;
            if (u.out.interrupts || (u.out.unsteady > .45f && u.still > 1.1f && !brute(u.who))) {
                u.still = 0;
                Tracked him{u.who};
                him.position = at + Vec3{0, shape(u.who).lift, 0};
                stagger(him);
                if (u.out.interrupts && limbCalls.note)
                    limbCalls.note("balance: he steps to catch himself");
            }
            const bool gripped = t && t->steering;
            const bool moves = length(u.out.travel) > .01f;
            if (!gripped)
                drivePlace(u, moves, u.out.travel);
        } else {
            drivePlace(u, false, {});
            u.idle += dt;
        }
        if (u.idle > 6) {
            it = unsteady.erase(it);
            continue;
        }
        ++it;
    }
}
// The velocity of the flight the game carries him on, from the next step:
// `anew` for a launch or a throw, not the web's law carrying it on.
// The hand's law in the player's own time, however slow the world is.
Vec3 inHand(Tracked& t, const TargetCommand& c, Vec3 v, float dt, Vec3 gravity) {
    const float now = native_bodies::slowed();
    const Vec3 out = advanceQuick(c, t.position, v, dt, gravity, t.quick, now);
    t.quick = c.mode == TargetCommand::Mode::Launch ? 1.f : now;
    return out;
}
void fly(Tracked& t, Vec3 v, bool anew) {
    native_bodies::fling(t.who.machine, t.who.record, v, false);
    t.expected = v;
    if (anew)
        t.settle = 0;
    AcquireSRWLockExclusive(&output);
    ++SpidyGrabData.flown;
    ReleaseSRWLockExclusive(&output);
}
// An enemy on the web's command `c` (a throw is release()'s): his flight
// steered, a pull knocking him into one, or his mover.
void pull(Tracked& t, const TargetCommand& c, float dt, const WorldQueries& world, bool flung, Vec3 gravity) {
    t.free = -1;
    if (flung) {
        if (t.steering) {
            steer(t, false, {});
            t.steering = false;
        }
        // The flight's first step takes the launch the web knocked him into
        // it with; from then on the web's law runs from the velocity it gave
        // him, which the flight keeps. From his measured pace, which lags the
        // flight by a step or two, the law lost the launch.
        if (t.launching)
            fly(t, t.launch, true);
        else if (c.mode == TargetCommand::Mode::Launch)
            fly(t, c.velocity, true);
        else
            fly(t, advance(c, t.position, t.flying ? t.expected : t.paced, dt, gravity), false);
        t.launching = false;
        t.flying = t.flew = true;
        t.falling = false;
        return;
    }
    t.flying = false;
    if (pullsIn(c, t.position, pulling()) && (t.knocked < 0 || t.knocked > reknockSeconds)) {
        launchInto(t, limited(pullLaunch(c, t.position, gravity, pulling()), maxDriveSpeed));
        return;
    }
    // The blow lands within a step or two; meanwhile he keeps still.
    if (t.knocked >= 0 && t.knocked < knockWait)
        return;
    // He flew and came down: he lies where he fell (the game flops and stuns
    // him) until a pull may knock him off his feet again.
    if (t.flew && t.knocked <= reknockSeconds)
        return;
    // On his feet on a web that only holds him, or one the game would not
    // fling (a heavy, a scripted scene): his mover, as the web steered every
    // bot before October 8. One the blow did not fling is asked for the
    // flight once, at the launch's velocity: asked for at the web's own, a
    // fling dropped him where he stood.
    if (t.launching && !t.flingAsked) {
        native_bodies::fling(t.who.machine, t.who.record, t.launch);
        t.flingAsked = true;
    }
    Vec3 v = advance(c, t.position, t.velocity, dt, gravity);
    t.grounded = guard(t, v, dt, world);
    steer(t, true, v);
    t.steering = true;
    t.falling = false;
}
// A tied enemy (web_tie): carried to his place and stuck there in his
// cocoon. Carried in the game's own flight, as the web pulls a thug: a blow
// of tieKnockDamage knocks him into it at tieLaunch (a yank), and the tie's
// law steers it in an arc to his place. Until October 31 he was held on his
// mover (09:44: "it pulls very slowly", "it does not stick to walls").
//
// Stuck by the game itself, at once, where he arrives: in November 2's
// session (08:13) 24 of 29 ties ended as their thug came to the wall and the
// game took him down; he stuck only once the player's web balls finished
// him. The user wants him stuck every time he arrives - on a wall, a ceiling,
// anything - with no delay; not webbed on the way (a first build that day
// webbed him on any touch: a bump, a lamp, a ledge on the way). So as he
// comes within tieStickReach of his place (or tieStickLead seconds of it at
// his speed: the webbing lands as he touches, not after), or the game takes
// him down there, the tie webs him as a web ball would, with all the
// webbing his cocoon needs in one hit (tieWebbing: a street thug's threshold
// is 30), and again every tieWebEvery while the game has not stuck him
// (BotStateWallStuck; tieWebsMost at most). Then no more blows near his
// place: knocks again and again at a place he could not reach made him
// twitch (one tie that day: 14 of them); his mover holds him there.
constexpr float tieKnockDamage = .25f, tieReknockSeconds = .8f;
constexpr float tieStickReach = 1.2f, tieStickLead = .12f, tieWebDamage = .1f, tieWebbing = 40,
                tieWebEvery = .25f;
constexpr uint32_t tieWebsMost = 6;
// Down without being stuck this long after he arrived: the game has him
// (knocked out); the tie lets go.
constexpr float tieDownSeconds = 3;
// Off his place this far once arrived and on his feet: carried back.
constexpr float tieCarryBack = 1.5f;
// Under a ceiling or a crane's arm: in November 2's sessions (08:36, 08:58)
// walls stuck every time, while thugs tied up there hung 1 m under the
// surface and stuck only now and then - when a web hit came as he was
// pressed close to it. The game sticks a webbed thug hit by a web near a
// surface (it has BotWallStuckEvent and BotGroundStuckEvent); from his
// centre a ceiling is a metre away, a wall half that. So up there the tie's
// webbing hits him where his head meets the surface, along the line to
// where the web stuck (encase), every tieOverheadEvery up to tieOverheadWebs
// times while the game has not stuck him; the first build that day hit him
// once from his centre, and the user: "the ceiling still practically does
// not work". Walls keep their hits as they were.
constexpr uint32_t tieOverheadWebs = 2;
constexpr float tieOverheadEvery = .5f, tieOverheadHead = .85f;
// The game's own stick, asked by Spidy (native_bodies::stick), as the state
// log of November 2 (09:44) showed the game asking it: the moment he is at
// his surface (within tieAskReach of his place, or settled against it), or
// tieAskLate after he arrived at the latest, on any surface but a floor;
// again every tieAskEvery, tieAsksMost times. Until November 2 (13:30) a
// surface not facing down waited a second for the game to stick him itself:
// on a crane's beams it did not, and he hung there that second ("it sticks,
// but late", with a video).
constexpr float tieAskReach = .4f, tieAskLate = .3f, tieAskEvery = .2f, tieAskGiveUp = 3;
constexpr uint32_t tieAsksMost = 8;
// A thug tied in the air (yanked first) is out of his cocoon's state, in the
// game's flight, his webbing worn off; at a wall he waited for the tie's
// first webbing hit at his touch and stuck 0.5-0.9 s after arriving, while
// one tied off the floor stuck within 0.1 s (November 2, 13:46, with a
// video: "only those pulled in the air stick late"). So one tied out of his
// cocoon's state is webbed at once, on his way (prewebbed), and the stick is
// asked again every 0.2 s (it waited 0.6 s, and a ray that met nothing cost
// that wait too).
constexpr float tieSettleSeconds = .2f, tieSettleGain = .03f, tieSettleReach = 1.5f;
uint64_t tieKnocks{}, tieWebHits{};
// Overhead: a surface facing down (a ceiling, a crane's arm), where his head,
// not his side, meets it.
bool overhead(const Tie& tie) {
    const Vec3 out = tie.place - tie.anchor;
    return length(out) > .01f && normalized(out).y < -.5f;
}
void encase(Tracked& t, const Tie& tie) {
    const Vec3 out = tie.place - tie.anchor;
    const Vec3 normal = length(out) > .01f ? normalized(out) : Vec3{0, 1, 0};
    native_bodies::Damage d;
    d.victim = t.who.record;
    d.damager = hero;
    d.point = t.position;
    d.direction = normal * -1.f; // onto the surface
    d.normal = normal;
    if (overhead(tie)) {
        // Where his head meets it, toward where the web stuck.
        const Vec3 up = tie.anchor - t.position;
        const float reach = length(up);
        if (reach > .05f) {
            d.direction = up / reach;
            d.point = t.position + d.direction * std::min(tieOverheadHead, std::max(reach - .05f, 0.f));
        }
    }
    d.amount = tieWebDamage;
    d.type = 20;     // kWebImpact
    d.knockback = 1; // kTwitch, as the web shooter's ball
    d.knockbackAmount = 1;
    d.statusType = 19; // kWebEncase
    d.statusAmount = tieWebbing;
    t.tieWebbed = 0;
    if (native_bodies::damage(d)) {
        ++t.tieWebs;
        ++tieWebHits;
    }
}
// A thug the game (or Spidy) stuck, to be finished where he hangs: stuck
// is only a state of his body, his hit points stay full, so the game and
// its scanner still count him in the fight (November 2, 12:35: "stuck, they
// are not defeated: the sensor still lights them red"). finishAfter after he
// was stuck a blow of all his hit points (kWebImpact, no knockback, no
// status) defeats him the game's own way, its events and counts with it;
// finishCheck after it, if the blow took him off his surface, the stick is
// asked again (finishResticks times), and the state log is told how it went.
// Ties to web lines, by their bot's record: the body at one of the line's
// ends, the line's direction, its id, the point of it he hangs from, and where
// his centre hangs (game_grab::lineHang under it). Hung from it once stuck
// (Hang), on a strand of web, until the line goes. Until November 3 (17:30)
// he was stuck under the line itself, as under a beam: in the way of a
// player walking on it, and not hanging as a cocoon does from a web.
struct LineTie {
    uint32_t surface{}, line{};
    Vec3 along{}, point{}, hang{};
};
std::unordered_map<uint64_t, LineTie> lineTies;
struct Hang {
    uint64_t record{}, machine{};
    uint32_t line{};
    Vec3 top{};
    // Since the game stopped holding him there (GetTickCount64; 0: it holds).
    uint64_t loose{};
};
// A hung thug the game no longer holds stuck this long has fallen off his
// line (pushed off by one hung too near, November 4, 11:47): his strand goes,
// and he lies where he falls, defeated. His strand stayed on his falling body
// until then, and with several fallen the strands tangled (with a video).
constexpr uint64_t hangLooseMs = 300;
std::vector<Hang> hangs;
// Asks the game's stick of a thug at his hang under a web line: as on a wall
// (pose 6) facing the player, his back to it, on the body at the line's end.
bool stickOnLine(uint64_t machine, uint64_t record, const LineTie& line) {
    if (!line.surface)
        return false;
    Vec3 along = line.along;
    along.y = 0;
    Vec3 facing = finite(heroBody.position) ? heroBody.position - line.hang : Vec3{};
    facing.y = 0;
    if (length(along) > .3f) {
        const Vec3 a = normalized(along);
        facing = facing - a * dot(facing, a);
        if (length(facing) < .3f)
            facing = cross(Vec3{0, 1, 0}, a);
    }
    if (length(facing) < .3f)
        facing = {0, 0, 1};
    const Vec3 n = normalized(facing);
    return native_bodies::stick(machine, record, line.surface, line.hang - n * .45f, n, Vec3{0, 1, 0}, 6);
}
struct Finish {
    uint64_t record{}, machine{};
    Vec3 anchor{}, normal{};
    float age{};
    bool struck{}, checked{};
    uint32_t resticks{};
};
std::vector<Finish> finishing;
constexpr float finishAfter = .35f, finishCheck = 1, finishEnd = 2.5f, finishExtra = 5;
constexpr uint32_t finishResticks = 2;
uint64_t finishes{};
// The stick asked of a bot at `position` toward a surface whose web stuck at
// `anchor` (normal out of it): the body and point a ray meets, its normal
// facing him, a direction along it (up a wall; under a ceiling away from the
// player). False when no surface was met, or it is a floor.
bool askStickAt(uint64_t machine, uint64_t record, Vec3 position, Vec3 anchor, Vec3 normal,
                const WorldQueries& world, uint32_t& surface) {
    std::optional<RayHit> hit;
    const Vec3 to = anchor - position;
    if (const float reach = length(to); reach > .05f)
        hit = safeRay(world, position, to / reach, reach + .6f);
    if (!hit || !hit->fixed)
        hit = safeRay(world, position, normal * -1.f, 2.f);
    if (!hit || !hit->fixed || !finite(hit->point) || !finite(hit->normal) || length(hit->normal) < .5f)
        return false;
    Vec3 n = normalized(hit->normal);
    if (dot(n, position - hit->point) < 0)
        n = n * -1.f;
    if (n.y > .5f)
        return false; // a floor
    const Vec3 up{0, 1, 0};
    Vec3 along = up - n * dot(up, n);
    if (length(along) < .3f) {
        const Vec3 away = position - heroBody.position;
        along = finite(away) ? away - n * dot(away, n) : Vec3{};
    }
    if (length(along) < .3f)
        along = cross(n, Vec3{1, 0, 0});
    const uint32_t pose = n.y < -.5f ? 7u : std::abs(n.y) < .2f ? 6u : 5u;
    surface = static_cast<uint32_t>(hit->surface);
    return native_bodies::stick(machine, record, surface, hit->point, n, normalized(along), pose);
}
// Asks the game to stick him to his surface: the point and body a ray from
// his centre meets toward where the web stuck (or against the surface's
// normal), its normal facing him, and a direction along it - up a wall;
// under a ceiling away from the player, his head away from him.
// Asks the stick; counted, and timed for the next ask, only once it is
// made (a ray that met nothing is tried again at the next step, not 0.6 s on).
bool askStick(Tracked& t, const Tie& tie, const WorldQueries& world) {
    const Vec3 out = tie.place - tie.anchor;
    const Vec3 normal = length(out) > .01f ? normalized(out) : Vec3{0, 1, 0};
    uint32_t surface{};
    if (const auto line = lineTies.find(t.who.record); line != lineTies.end()) {
        if (!stickOnLine(t.who.machine, t.who.record, line->second))
            return false;
        surface = line->second.surface;
    } else if (!askStickAt(t.who.machine, t.who.record, t.position, tie.anchor, normal, world, surface)) {
        return false;
    }
    t.tieAsked = 0;
    ++t.tieSticks;
    native_bodies::markState(t.who.machine, tie.anchor, normal, t.position, 2, surface);
    return true;
}
void hold(Tracked& t, const TargetCommand& c, const Tie& tie, float dt, const WorldQueries& world, bool flung,
          bool down, Vec3 gravity) {
    t.free = -1;
    t.snatched = false;
    t.falling = false;
    const float left = length(tie.place - t.position);
    if (t.tieWebbed >= 0)
        t.tieWebbed += dt;
    if (t.tieContact >= 0) {
        t.tieContact += dt;
    } else {
        // Arriving: within reach of his place, or about to touch it at the
        // speed he comes; or taken down there by the game.
        const float speed = length(t.flying ? t.expected : t.velocity);
        if (left < std::max(tieStickReach, speed * tieStickLead) || (down && left < tieCarryBack))
            t.tieContact = 0;
    }
    // Arrived and against his surface short of his place: held where he is.
    if (t.tieContact >= 0 && !tie.arrived && left < tieSettleReach) {
        if (left < t.tieNearest - tieSettleGain) {
            t.tieNearest = left;
            t.tieStill = 0;
        } else if ((t.tieStill += dt) >= tieSettleSeconds) {
            ties.settle(t.who.record, t.position);
        }
    }
    // Arrived: webbed as a web ball webs him, his whole cocoon in the first
    // hit, until the game sticks him; under a ceiling at his head, slower.
    const bool up = overhead(tie);
    // The state log: an overhead tie that arrived and was webbed, not stuck.
    if (up && t.tieContact >= 2 && !t.tieMarked) {
        const Vec3 out = tie.place - tie.anchor;
        native_bodies::markState(t.who.machine, tie.anchor, length(out) > .01f ? normalized(out) : Vec3{},
                                 t.position, 0);
        t.tieMarked = true;
    }
    // Out of his cocoon's state (yanked into the air first): webbed at once,
    // so his cocoon is whole when he comes to the surface.
    if (!t.tiePrewebbed && t.tieContact < 0) {
        t.tiePrewebbed = true;
        if (!game_targets::cocooned(base, t.who)) {
            encase(t, tie);
            t.tieWebs = 0; // the hits at his touch still go out
        }
    }
    const uint32_t most = up ? tieOverheadWebs : tieWebsMost;
    const float every = up ? tieOverheadEvery : tieWebEvery;
    if (t.tieContact >= 0 && t.tieWebs < most && (t.tieWebbed < 0 || t.tieWebbed >= every))
        encase(t, tie);
    if (t.tieAsked >= 0)
        t.tieAsked += dt;
    const bool atSurface = tie.arrived || left < tieAskReach || t.tieContact >= tieAskLate;
    if (t.tieContact >= 0 && t.tieContact < tieAskGiveUp && atSurface && left < tieSettleReach &&
        t.tieSticks < tieAsksMost && (t.tieAsked < 0 || t.tieAsked >= tieAskEvery))
        askStick(t, tie, world);
    if (down) {
        // The game has him (a flop, a wall stick to come): nothing steers him.
        if (t.steering)
            steer(t, false, {});
        t.steering = t.flying = t.launching = false;
        return;
    }
    if (flung) {
        if (t.steering) {
            steer(t, false, {});
            t.steering = false;
        }
        // The flight's first step takes the launch; then the tie's law from
        // the velocity it gave him, which the flight keeps.
        const Vec3 from = t.launching ? t.launch : t.flying ? t.expected : t.paced;
        fly(t, advance(c, t.position, from, dt, gravity), t.launching);
        t.launching = false;
        t.flying = t.flew = true;
        return;
    }
    t.flying = false;
    // Touched and near his place, the flight over: no more blows (they made
    // him twitch); his mover holds him there while the webbing sticks him.
    const bool carry = t.tieContact < 0 || left > tieCarryBack;
    if (carry && (t.knocked < 0 || t.knocked > tieReknockSeconds)) {
        if (t.steering) {
            steer(t, false, {});
            t.steering = false;
        }
        t.launch =
            limited(tieLaunch(described(t.who, t.position, t.velocity), tie, ties.config()), maxDriveSpeed);
        knock(t, t.launch, tieKnockDamage);
        t.launching = true;
        t.launchAge = 0;
        t.flingAsked = false;
        ++tieKnocks;
        return;
    }
    // The blow lands within a step or two.
    if (carry && t.knocked < knockWait)
        return;
    // Not flung (a heavy, a scripted scene), or held at the surface: his mover.
    if (carry && !t.flingAsked) {
        native_bodies::fling(t.who.machine, t.who.record, limited(c.velocity, maxDriveSpeed));
        t.flingAsked = true;
    }
    Vec3 v = advance(c, t.position, t.velocity, dt, gravity);
    t.grounded = guard(t, v, dt, world);
    steer(t, true, v);
    t.steering = true;
}
// An enemy in the player's hand (HAND GRAB). Only held on to, he stays on his
// feet and his mover follows the hand. Lifted or dragged, the web's own blow
// takes him into the game's flight, and the flight follows the hand for as
// long as it holds him. The game ends a flight that meets the ground: lifted
// again, the next blow (handRegrip seconds on, and all but harmless) takes him
// back up. One that handTries blows did not fling (a heavy, a scripted scene)
// is only dragged by his mover.
constexpr float handRegrip = .7f, handKnock = .1f;
constexpr unsigned handTries = 2;
constexpr float stillEvery = 1.1f, stillDamage = .01f;
void stagger(const Tracked& t) {
    native_bodies::Damage d;
    d.victim = t.who.record;
    d.damager = hero;
    d.point = t.position;
    const Vec3 away = t.position - heroBody.position;
    d.direction = length(away) > .1f ? normalized(away) : Vec3{0, 0, 1};
    d.normal = d.direction * -1.f;
    d.amount = stillDamage; // kMelee, as Damage has it: a stagger, no flight
    native_bodies::damage(d);
}
void grip(Tracked& t, const TargetCommand& c, float dt, const WorldQueries& world, bool flung, Vec3 gravity) {
    t.free = -1;
    if (flung) {
        if (t.steering) {
            steer(t, false, {});
            t.steering = false;
        }
        fly(t, limited(inHand(t, c, t.flying ? t.expected : t.paced, dt, gravity), maxDriveSpeed),
            t.launching);
        t.launching = t.falling = false;
        t.flying = t.flew = true;
        t.handMisses = 0;
        return;
    }
    t.flying = false;
    // A blow lands within a step or two; meanwhile he keeps still.
    if (t.knocked >= 0 && t.knocked < knockWait)
        return;
    if (c.lifts && t.handMisses < handTries && (t.knocked < 0 || t.knocked > handRegrip)) {
        ++t.handMisses;
        Vec3 start = c.velocity;
        if (c.mode == TargetCommand::Mode::Rope) {
            // By a limb: the way it pulls him.
            const Vec3 line = c.ropes[0].anchor - t.position;
            const float span = length(line);
            if (span > 1e-3f)
                start = c.ropes[0].anchorVelocity +
                        line * (std::clamp((span - c.ropes[0].length) * 8 + 1.5f, 1.5f, 6.f) / span);
        }
        launchInto(t, limited(start, maxDriveSpeed), t.flew || t.knocked >= 0 ? handKnock : knockDamage);
        return;
    }
    if (t.launching && !t.flingAsked) {
        native_bodies::fling(t.who.machine, t.who.record, t.launch);
        t.flingAsked = true;
    }
    // On his feet in a hand he does nothing of his own: a stagger, as a light
    // blow gives, ends what he is at, and his mover keeps him there (the
    // player, December 22: "when grabbed can the enemy stop whatever animation
    // ... and then back on when released").
    // Not a brute in one hand: he fights on.
    if (!(t.who.traits & game_targets::civilian) && !(c.slack && brute(t.who)) && (t.handStill += dt) >= stillEvery) {
        t.handStill = 0;
        stagger(t);
    }
    if (c.slack) {
        if (t.flew && t.knocked <= handRegrip)
            return;
        Vec3 none = steps(t.who.record); // where his own feet take him
        t.grounded = guard(t, none, dt, world);
        steer(t, true, none);
        t.steering = true;
        t.falling = false;
        return;
    }
    // Down from a flight: he lies until the next lift.
    if (t.flew && t.knocked <= handRegrip)
        return;
    Vec3 v = inHand(t, c, t.velocity, dt, gravity);
    v = limited(v, maxDriveSpeed);
    // His mover keeps him standing: it does not carry him up, however slowly
    // the hand rises, so that the hand soon lifts him (lifts) instead. One no
    // blow flings goes up on it all the same.
    if (t.handMisses < handTries)
        v.y = std::min(v.y, 0.f);
    t.grounded = guard(t, v, dt, world);
    steer(t, true, v);
    t.steering = true;
    t.falling = false;
}
// A thing in the hand keeps the turn it was taken with: its spin alone, the
// wrist's, let the two drift apart.
struct Kept {
    uint64_t who{};
    Vec3 axis[3]{}; // the thing's own, as the hand sees them
    bool told{};
};
Kept kept[2];
void keepTurned(float dt) {
    for (unsigned i = 0; i < 2; ++i) {
        const auto& g = core.grabs()[i];
        auto& k = kept[i];
        if (g.phase == GrabPhase::None || !g.byHand || g.kind == TargetKind::Character || !palmsKnown[i]) {
            k = {};
            continue;
        }
        float m[16]{};
        const auto entity = pointer(g.target);
        if (!entity || !read(entity, m, sizeof(m)))
            continue;
        const Vec3 now[3]{normalized({m[0], m[1], m[2]}), normalized({m[4], m[5], m[6]}), normalized({m[8], m[9], m[10]})};
        if (k.who != g.target) {
            k.who = g.target;
            for (int a = 0; a < 3; ++a)
                k.axis[a] = palmTurns[i].conjugate().rotate(now[a]);
            continue;
        }
        Vec3 off{};
        for (int a = 0; a < 3; ++a)
            off += cross(now[a], palmTurns[i].rotate(k.axis[a])) * .5f;
        // In two hands neither wrist alone turns it.
        const auto& o = core.grabs()[1 - i];
        const bool both = o.phase != GrabPhase::None && o.byHand && o.target == g.target;
        const float weight = native_bodies::weightOf(entity);
        // A heavy one turns after the wrist, as it moves after the hand.
        const float share = (both ? .5f : 1.f) / (1 + std::max(0.f, weight - 3) / (both ? 45.f : 18.f));
        if (!k.told && weight > 0 && limbCalls.note) {
            k.told = true;
            char line[64];
            std::snprintf(line, sizeof(line), "hands: it weighs %.1f kg", weight);
            limbCalls.note(line);
        }
        for (auto& c : commands)
            if (c.id == g.target && c.spins && !c.thrown && finite(off))
                c.spin += off * (share * std::min(35.f, .6f / std::max(dt, .001f)));
    }
}
void release(Tracked& t, bool thrown, Vec3 velocity, bool flung);
// Somebody of the crowd: no body and no state machine to push, so the hand's
// law moves him here, under Spidy's rays, and native_bodies draws him there.
// Let go of, he falls, slides to a stop and walks on from where he is.
void carry(Tracked& t, const TargetCommand* c, float dt, const WorldQueries& world, Vec3 gravity) {
    if (!c && !t.carried)
        return;
    const float lift = shape(t.who).lift;
    if (!t.carried) {
        if (!read(t.actor, t.facing, sizeof(t.facing)))
            return;
        t.carried = true;
        t.velocity = {};
        t.airborne = t.fell = t.sunk = 0;
        t.floor = t.facing[13];
        const Vec3 from = t.position + Vec3{0, .55f, 0};
        if (const auto under = safeRay(world, from, {0, -1, 0}, lift + .65f); under && under->fixed)
            t.sunk = std::clamp(lift - (t.position.y - under->point.y), 0.f, .8f);
    }
    // Lifted, his feet are under him again.
    if (c && !c->thrown && t.flying)
        t.sunk = std::max(0.f, t.sunk - 1.5f * dt);
    Vec3 v = t.velocity;
    if (c && c->thrown)
        v = c->velocity;
    else if (c && !(c->slack && t.grounded && !t.flying))
        v = inHand(t, *c, v, dt, gravity);
    else {
        v = v * t.quick + gravity * dt;
        t.quick = 1;
    }
    if (c && c->thrown)
        t.quick = 1;
    v = limited(finite(v) ? v : Vec3{}, maxDriveSpeed);
    const Vec3 meant = v;
    bool found{};
    t.grounded = stand(t, v, dt, world, found);
    const bool held = c && !c->thrown;
    if (!held && !t.grounded)
        t.fell = std::max(t.fell, -v.y);
    // Off his feet once he is lifted: his limbs hang (limbs::Hold::limp).
    t.flying = held && (c->lifts || !t.grounded);
    if (held) {
        t.airborne = 0;
        t.free = -1;
    } else {
        t.airborne += dt;
        t.free = t.grounded ? -1.f : t.airborne;
        if (t.grounded) {
            const float keep = std::exp(-6 * dt);
            v.x *= keep;
            v.z *= keep;
        }
    }
    t.position += v * dt;
    // What brought him up out of a floor is no pace of his.
    if (v.y > meant.y && v.y > 0)
        v.y = std::max(meant.y, 0.f);
    t.velocity = v;
    t.seen = true;
    // Under every floor there is: back on the last one he was over.
    if (!held && !found && t.airborne > .8f && t.position.y - lift < t.floor - 2 &&
        !safeRay(world, t.position, {0, -1, 0}, 60)) {
        t.position.y = t.floor + lift;
        t.velocity = {};
        t.grounded = true;
    }
    const Vec3 feet = t.position - Vec3{0, lift, 0};
    t.facing[12] = feet.x;
    t.facing[13] = feet.y;
    t.facing[14] = feet.z;
    const bool down = !held && ((t.grounded && length(Vec3{v.x, 0, v.z}) < landingSpeed) || t.airborne > 6);
    // Thrown or dropped, he lands as the street's people do who throw themselves
    // down when Spidey comes down beside them (the player, December 23).
    native_bodies::hold(t.who.record, t.who.component, t.facing, leaseMs, down, t.fell > 2.f);
    if (down) {
        t.carried = t.flying = false;
        t.free = -1;
        ++botsLanded;
    }
}
// An enemy yanked by a player in the air comes to the player, wherever the
// player goes meanwhile and whether or not the grip still holds, stops an
// arm's length before him at chest height and floats there, to be hit:
// "like dmc air combat". Until October 12 an air yank was the ground's: an
// arc to where the hand was. In that day's 14:06 session all 16 yanks were
// let go of a quarter of a second in (a flick of the wrist), and none of
// their thugs came within reach.
// He flies at snatchSpeed at most, slower near his place (snatchGain per
// second of what is left), on top of the player's own velocity. Within
// snatchNear of it he has arrived: the player hangs (game_punch) and the
// headset slows time (the catch counts). It is over floatSeconds after that,
// snatchSeconds after the yank, when the player lands, or when a fist takes
// him (struck()); then the game's flight has him as the web left him.
constexpr float snatchSpeed = 28, snatchGain = 7, snatchReach = 1.05f, snatchNear = .7f, snatchSeconds = 3,
                floatSeconds = 1.6f;
void snatch(Tracked& t, float dt, bool flung) {
    t.snatchAge += dt;
    // The player's velocity is the game's; the web's are real.
    const float scale = std::clamp(native_bodies::timeScale(), .05f, 1.f);
    const Vec3 carried = finite(heroBody.velocity) ? heroBody.velocity * scale : Vec3{};
    if (heroBody.grounded || t.snatchAge > snatchSeconds || t.floated > floatSeconds || !finite(heroBody.position)) {
        t.snatched = false;
        release(t, false, t.velocity, flung);
        return;
    }
    // His place: before the player on the side he comes from, at chest height.
    const Vec3 chest = heroBody.position + Vec3{0, .2f, 0};
    Vec3 side{t.position.x - chest.x, 0, t.position.z - chest.z};
    side = length(side) > .05f ? normalized(side) : Vec3{0, 0, 1};
    const Vec3 to = chest + side * (snatchReach + shape(t.who).radius) - t.position;
    const float left = length(to);
    Vec3 v = carried;
    if (left > 1e-3f)
        v += to * (std::min(snatchSpeed, left * snatchGain) / left);
    v = limited(v, maxDriveSpeed);
    if (flung) {
        fly(t, v, t.launching || !t.flying);
        t.launching = false;
        t.flying = t.flew = true;
    } else if (!t.launching) {
        launchInto(t, v);
    } else {
        t.launch = v;
    }
    if (left < snatchNear || t.floated > 0) {
        if (t.floated == 0) {
            game_punch::hangInAir(floatSeconds);
            AcquireSRWLockExclusive(&output);
            InterlockedIncrement64(&SpidyGrabData.sequence);
            ++SpidyGrabData.catches;
            InterlockedIncrement64(&SpidyGrabData.sequence);
            ReleaseSRWLockExclusive(&output);
        }
        t.floated += dt;
    }
}
// The web lets go of an enemy: `thrown` at `velocity`, or let go of.
void release(Tracked& t, bool thrown, Vec3 velocity, bool flung) {
    // Out of the hand in slow motion: at the speed he really had, or he would be
    // off like a shot as time runs on (the player, December 23).
    const float quick = std::exchange(t.quick, 1.f);
    if (!thrown && quick < 1) {
        velocity = velocity * quick;
        if (flung && t.flying)
            fly(t, t.expected * quick, true);
    }
    if (thrown && t.launching) {
        t.launch = velocity; // thrown before his flight began: it starts with the throw
        return;
    }
    if (flung && (t.flying || thrown)) {
        // The game flies him on from here and lands him (BotStateGroundFlop,
        // then BotStateStunned): thrown, at the throw's velocity; let go of,
        // as the web left him.
        if (thrown)
            fly(t, velocity, true);
        t.flying = false;
        t.free = 0;
        return;
    }
    t.flying = false;
    if (thrown && length(velocity) >= throwKnockSpeed) {
        // Thrown from his feet, or from where the web laid him down: knocked
        // into the flight the throw gives.
        launchInto(t, velocity);
        return;
    }
    if (t.steering) {
        // On his mover: standing, he stands; off the ground, he falls.
        if (t.grounded) {
            steer(t, false, {});
            t.steering = false;
        } else {
            handOff(t, velocity);
        }
    }
}
// What a flying bot struck: the world it lost its speed to, another enemy in
// its way, the ground it landed on at speed.
void strike(Tracked& t, float dt, bool flung, const Vec3& gravity) {
    const bool flight = t.flying || t.free >= 0;
    if (!flight)
        return;
    uint64_t impacts{}, struck{};
    const Vec3 paced = t.paced * t.quick, expected = t.expected * t.quick;
    const float speed = length(paced);
    const bool settled = t.settle >= settleSeconds;
    if (flung) {
        // Seen flying fast, it stopped short, and not because the web asked.
        if (const float loss = impactLoss(t.cruise, speed, strikes);
            settled && loss > 0 && length(expected) >= strikes.kept * t.cruise) {
            impacts += blow(t.who.record, hero, t.position, length(expected) > .1f ? expected : paced,
                            impactBlow(loss, strikes));
            // What stopped him stops the flight the web carries on.
            t.expected = t.paced;
        }
        if (speed >= strikes.strikeSpeed)
            for (const auto& c : candidates) {
                Vec3 feet{};
                if (!game_targets::fighting(base, c) || c.record == t.who.record ||
                    !game_targets::position(c, feet) ||
                    !touchesBot(t.position, shape(t.who).radius, c, feet, strikes))
                    continue;
                // The one struck is knocked away from the one flying into him.
                if (blow(c.record, t.who.record, feet + Vec3{0, shape(c).lift, 0}, paced,
                         strikeBlow(speed, strikes))) {
                    ++struck;
                    game_focus::earn(hero, game_focus::Kind::botFlungIntoBot);
                    impacts += blow(t.who.record, hero, t.position, paced * -1.f, impactBlow(speed * .6f, strikes));
                }
            }
        // Let go of, the flight falls freely from here.
        if (t.free >= 0)
            t.expected = t.paced + gravity * dt;
    } else {
        // The game ended the flight, let go of or on the web: it landed, as
        // hard as it came down.
        const float landed = std::max(t.cruise, length(expected));
        if (settled && landed >= strikes.landSpeed)
            impacts += blow(t.who.record, hero, t.position, expected, impactBlow(landed, strikes));
        t.free = -1;
    }
    if (impacts || struck) {
        AcquireSRWLockExclusive(&output);
        SpidyGrabData.impacts += impacts;
        SpidyGrabData.struck += struck;
        ReleaseSRWLockExclusive(&output);
    }
}
// Nothing of a tie before this one.
void fresh(Tracked& t) {
    t.snatched = false;
    t.tieContact = t.tieWebbed = -1;
    t.tieWebs = 0;
    t.tieNearest = 1e9f;
    t.tieStill = 0;
    t.tieMarked = false;
    t.tieSticks = 0;
    t.tieAsked = -1;
    t.tiePrewebbed = false;
    t.knocked = -1;
    t.pinnable = 0;
}
// Flung off a web into a wall, he sticks to it, webbed (the player's video,
// December 22: guys pinned to walls), by the web tie's own ways: true once he
// is on his way onto it. Not a boss, nor a brute.
constexpr float pinSpeed = 7;
bool pin(Tracked& t, float dt, const WorldQueries& world) {
    t.pinnable -= dt;
    if (isRival(t.who.record))
        return false;
    const Vec3 v = length(t.expected) > length(t.paced) ? t.expected : t.paced;
    const float speed = length(v);
    if (!finite(v) || speed < pinSpeed || t.free < 0 || (t.who.traits & game_targets::boss) || brute(t.who) ||
        !game_targets::enemy(t.who))
        return false;
    const Vec3 way = v / speed;
    const auto hit = safeRay(world, t.position, way, std::min(1.f + speed * .06f, 4.f));
    if (!hit || !hit->fixed || !finite(hit->point) || !finite(hit->normal) || length(hit->normal) < .5f)
        return false;
    const Vec3 n = normalized(hit->normal);
    if (std::abs(n.y) > .4f || dot(way, n) > -.35f ||
        !ties.add(described(t.who, t.position, t.velocity), hit->point, n))
        return false;
    native_bodies::logStates();
    lineTies.erase(t.who.record);
    fresh(t);
    if (limbCalls.note)
        limbCalls.note("web: he is pinned to a wall");
    return true;
}
// A thrown prop striking an enemy: kinetic, as the game's own thrown objects.
void strikeWith(const Tracked& t) {
    const float speed = length(t.velocity);
    if (t.thrown < 0 || speed < strikes.strikeSpeed)
        return;
    uint64_t struck{};
    for (const auto& c : candidates) {
        Vec3 feet{};
        if (!game_targets::fighting(base, c) || !game_targets::position(c, feet) ||
            !touchesBot(t.position, shape(t.who).radius, c, feet, strikes))
            continue;
        if (blow(c.record, hero, feet + Vec3{0, shape(c).lift, 0}, t.velocity, strikeBlow(speed, strikes))) {
            ++struck;
            game_focus::earn(hero, game_focus::Kind::throwObjectIntoBot);
        }
    }
    if (struck) {
        AcquireSRWLockExclusive(&output);
        SpidyGrabData.struck += struck;
        ReleaseSRWLockExclusive(&output);
    }
}
void count(size_t from) {
    const auto& events = core.events();
    AcquireSRWLockExclusive(&output);
    InterlockedIncrement64(&SpidyGrabData.sequence);
    for (auto i = from; i < events.size(); ++i) {
        const auto& e = events[i];
        SpidyGrabData.grabs += e.kind == GrabEventKind::Grab;
        SpidyGrabData.yanks += e.kind == GrabEventKind::Yank;
        SpidyGrabData.catches += e.kind == GrabEventKind::Catch;
        SpidyGrabData.throws += e.kind == GrabEventKind::Throw;
        SpidyGrabData.releases += e.kind == GrabEventKind::Release;
        SpidyGrabData.lost += e.kind == GrabEventKind::Lost;
        if (e.kind == GrabEventKind::Throw)
            SpidyGrabData.lastThrow = e.velocity;
    }
    InterlockedIncrement64(&SpidyGrabData.sequence);
    ReleaseSRWLockExclusive(&output);
    // The game's Focus for a yank or a throw of an enemy in the fight, as for
    // its own (game_focus.hpp), and its bonus for a yank into the air.
    for (auto i = from; i < events.size(); ++i) {
        const auto& e = events[i];
        if (e.kind != GrabEventKind::Yank && e.kind != GrabEventKind::Throw)
            continue;
        if (std::none_of(candidates.begin(), candidates.end(), [&](const Candidate& c) {
                return c.record == e.target && game_targets::fighting(base, c);
            }))
            continue;
        if (e.kind == GrabEventKind::Throw) {
            game_focus::earn(hero, game_focus::Kind::throwBot);
        } else {
            game_focus::earn(hero, game_focus::Kind::yankBot);
            if (!heroBody.grounded)
                game_focus::earn(hero, game_focus::Kind::yankBotIntoAirBonus);
        }
    }
    // One a web flings: the wall he meets has him (pin()).
    for (auto i = from; i < events.size(); ++i)
        if (events[i].kind == GrabEventKind::Throw && !events[i].byHand)
            for (auto& t : tracked)
                if (t.who.record == events[i].target && t.who.kind == Kind::bot)
                    t.pinnable = 1.6f;
    // A thug yanked by a player in the air comes to him (snatch()).
    for (auto i = from; i < events.size(); ++i)
        if (events[i].kind == GrabEventKind::Yank && !heroBody.grounded)
            for (auto& t : tracked)
                if (t.who.record == events[i].target && t.who.kind == Kind::bot && !t.gone && !t.snatched) {
                    t.snatched = true;
                    t.snatchAge = t.floated = 0;
                }
    // A web let go of trails what it held; a new grab takes the hand's web.
    for (auto i = from; i < events.size(); ++i) {
        const auto& e = events[i];
        if (e.hand < 0 || e.hand > 1)
            continue;
        if (e.kind == GrabEventKind::Throw || e.kind == GrabEventKind::Release || e.kind == GrabEventKind::Lost)
            trails[e.hand] = {e.target, GetTickCount64() + static_cast<uint64_t>(trailSeconds * 1000), e.byHand};
        else if (e.kind == GrabEventKind::Grab)
            trails[e.hand] = {};
    }
}
bool trailing(uint64_t record) {
    const auto now = GetTickCount64();
    return std::any_of(std::begin(trails), std::end(trails),
                       [&](const Trail& t) { return t.record == record && now < t.until; });
}
// Where each target is now, and how fast it goes: a freed prop's body or a
// steered bot's mover says; anything else, its last two positions.
void observe(float dt) {
    native_movement::DrivenData driven{};
    const bool haveDriven = drivenCall && !drivenCall(&driven);
    for (auto& t : tracked) {
        Vec3 at{};
        if (!game_targets::live(base, t.who) || !game_targets::position(t.who, at)) {
            t.gone = true;
            continue;
        }
        // Somebody of the crowd is where the hand's law has him, not where the
        // frame before drew him.
        if (t.carried)
            continue;
        at += Vec3{0, shape(t.who).lift, 0};
        Vec3 velocity = t.seen ? (at - t.position) / dt : Vec3{};
        Vec3 centre{}, moving{}, measured{};
        if (t.who.kind == Kind::throwable && native_bodies::predicted(t.actor, centre, moving, measured)) {
            // Freed, it moves by physics: its body, as the main thread saw it
            // before the step in flight, carried through that step.
            at = centre;
            velocity = moving;
        } else if (haveDriven && t.steering) {
            // Its mover, as the web steered it; a flight the game carries is
            // measured from where it went.
            for (const auto& m : driven.movers)
                if (t.mover && m.mover == t.mover && m.steps && finite(m.achievedVelocity))
                    velocity = m.achievedVelocity;
        }
        t.position = at;
        t.velocity = finite(velocity) ? velocity : Vec3{};
        t.seen = true;
    }
}
// Who of the crowd stood near him, and what became of one who is not there
// any more: a line for the log, to find why people go when he comes close.
struct Neighbour {
    Candidate who;
    float away{};
};
std::vector<Neighbour> neighbours;
float neighboursAge{};
unsigned neighbourLines{};
void watchNeighbours(float dt) {
    if (!limbCalls.note || (neighboursAge += dt) < .2f)
        return;
    neighboursAge = 0;
    for (const auto& n : neighbours) {
        const bool there = game_targets::live(base, n.who), seen = there && shown(n.who);
        if (seen || neighbourLines >= 60)
            continue;
        ++neighbourLines;
        unsigned bots{};
        for (const auto& c : candidates) {
            Vec3 at{};
            bots += c.kind == Kind::bot && (c.traits & game_targets::civilian) && game_targets::position(c, at) &&
                    length(at - heroBody.position) < 4;
        }
        char line[128];
        std::snprintf(line, sizeof(line), "crowd: one %.1f m away went (%s); %u civilian bots near", n.away,
                      there ? "hidden" : "deleted", bots);
        limbCalls.note(line);
    }
    neighbours.clear();
    for (const auto& c : candidates) {
        Vec3 at{};
        if (c.kind != Kind::pedestrian || !game_targets::position(c, at))
            continue;
        const float away = length(at - heroBody.position);
        if (away < 4 && neighbours.size() < 12 && shown(c))
            neighbours.push_back({c, away});
    }
}
// native_rays::VehicleTest: nobody, the player included, and nothing a hand
// or a web picks up. What else moves with a body of its own is a car, a van, a
// train, a lift.
bool vehicle(uint32_t handle) {
    if (!handle || (hero && actorHandle(hero) == handle))
        return false;
    for (const auto& c : candidates)
        if (!(c.traits & game_targets::vehicle) && actorHandle(c.record) == handle)
            return false;
    return true;
}
// native_rays::setSolids: all of those, and the loose things too, but not one
// that a hand or a web has.
bool solidToHands(uint32_t handle) {
    if (!handle || (hero && actorHandle(hero) == handle))
        return false;
    for (const auto& c : candidates)
        if (actorHandle(c.record) == handle)
            return c.kind != Kind::bot && c.kind != Kind::pedestrian &&
                   !std::any_of(core.grabs().begin(), core.grabs().end(), [&](const Grab& g) {
                       return g.phase != GrabPhase::None && g.target == c.record;
                   });
    return true;
}
} // namespace

uint32_t game_grab::start(uintptr_t gameBase, Call drive, Call driven, uint32_t kinds) {
    stop();
    base = gameBase;
    driveCall = drive;
    drivenCall = driven;
    offered = kinds & movableKinds;
    if (!drive || !driven)
        offered &= ~(1u << static_cast<unsigned>(Kind::bot));
    uint32_t result{};
    if (offered && (result = native_bodies::start(base)))
        offered = 0;
    core = WebGrab(easier()); // his own reach and aim: they were lost here before
    core.handGrab(true); // this build
    ties = WebTies(TieConfig{});
    tieReady = tiesAllowed = statesWatched = false;
    tiesDown = tiesStuck = tieKnocks = tieWebHits = 0;
    finishing.clear();
    finishes = 0;
    cocoonSeen.clear();
    lately[0] = lately[1] = {};
    lineTies.clear();
    hangs.clear();
    if (offered)
        watch.start(base, offered);
    native_rays::setVehicles(offered ? &vehicle : nullptr);
    native_rays::setSolids(offered ? &solidToHands : nullptr);
    native_bodies::watchDamage(offered ? &sawBlow : nullptr);
    unsteady.clear();
    stepped = botsLanded = 0;
    AcquireSRWLockExclusive(&output);
    SpidyGrabData = {};
    SpidyGrabData.status = offered ? 1 : 0;
    SpidyGrabData.kinds = offered;
    SpidyGrabData.error = result;
    ReleaseSRWLockExclusive(&output);
    return result;
}
uint32_t game_grab::stop() {
    // The ties go with the grab: their targets are handed to the game below.
    ties.clear();
    finishing.clear();
    cancel();
    watch.stop();
    native_rays::setVehicles(nullptr);
    native_rays::setSolids(nullptr);
    native_bodies::watchDamage(nullptr);
    const auto result = offered ? native_bodies::stop() : 0u;
    offered = 0;
    AcquireSRWLockExclusive(&output);
    SpidyGrabData.status = 3;
    if (result)
        SpidyGrabData.error = result;
    ReleaseSRWLockExclusive(&output);
    return result;
}
void game_grab::cancel() {
    core.releaseAll();
    trails[0] = trails[1] = {};
    for (auto& t : tracked) {
        // A tied enemy stays tied (a pause, a menu): he is held again once
        // play steps on.
        if (ties.tied(t.who.record))
            continue;
        if (t.who.kind == Kind::throwable)
            native_bodies::release(t.actor);
        else if (t.steering && t.grounded)
            steer(t, false, {}); // on his feet: he stands
        else if (t.steering || t.falling)
            handOff(t, t.velocity * std::exchange(t.quick, 1.f)); // the game's flight brings it down now
        // A flight the web steered goes on as the game flies it.
    }
    tracked.erase(std::remove_if(tracked.begin(), tracked.end(),
                                 [](const Tracked& t) { return !ties.tied(t.who.record); }),
                  tracked.end());
    commands.clear();
    AcquireSRWLockExclusive(&output);
    for (auto& hand : SpidyGrabData.hands)
        hand = {};
    ReleaseSRWLockExclusive(&output);
}
void game_grab::struck(uint64_t record) {
    for (auto& t : tracked)
        if (t.snatched && t.who.record == record) {
            t.snatched = false;
            t.flying = false;
            t.launching = false;
            t.free = 0;
        }
}
bool game_grab::offering() {
    return offered != 0;
}
void game_grab::allow(bool on) {
    allowed = on;
}
void game_grab::allowTies(bool on) {
    tiesAllowed = on;
    core.yankOnlyCharacters(on);
    if (!on) {
        ties.clear();
        finishing.clear();
        tieReady = false;
    }
}
namespace {
void askFor(unsigned i, float squeeze) {
    const bool pressed = squeeze > .5f && squeezedBefore[i] <= .5f;
    squeezedBefore[i] = std::isfinite(squeeze) ? squeeze : 0.f;
    if (squeeze < .3f)
        asked[i].until = 0;
    if (!pressed || !palmsKnown[i] || core.grabs()[i].phase != GrabPhase::None)
        return;
    const Candidate* whose{};
    float best = .2f;
    Vec3 away{};
    for (const auto& c : candidates) {
        Vec3 at{};
        const bool street = c.kind == Kind::pedestrian;
        if ((!street && c.kind != Kind::bot) || !game_targets::position(c, at) || length(palms[i] - at) > 2.6f)
            continue;
        // The same one's again: he has nothing more, it is his arm.
        if (asked[i].who == c.record)
            continue;
        Bones b;
        if (!game_targets::live(base, c) || !bones(c, b))
            continue;
        for (unsigned arm = 0; arm < 2; ++arm) {
            const auto& l = b.joints.limb[arm];
            if (l.mid < 0 || l.end < 0)
                continue;
            const Vec3 wrist = b.at(l.end), way = normalized(wrist - b.at(l.mid));
            // In his hand, past the wrist: a thug's weapon further out, so that
            // his arm can still be taken.
            const Vec3 held = wrist + way * (street ? .1f : .22f);
            if (const float d = length(palms[i] - held); d < best && dot(palms[i] - wrist, way) > (street ? 0.f : .08f)) {
                best = d;
                whose = &c;
                away = way;
            }
        }
    }
    if (!whose)
        return;
    asked[i] = {whose->record, GetTickCount64() + 700};
    if (whose->kind == Kind::pedestrian)
        native_bodies::dropProp(whose->component);
    else if (limbCalls.disarm)
        limbCalls.disarm(whose->record, away * .2f + Vec3{0, .8f, 0});
    if (limbCalls.note)
        limbCalls.note("hands: what he holds is asked for");
}
} // namespace
Input game_grab::claim(float inputSeconds, const Input& in, const WorldQueries& world, const Body& player,
                       unsigned kept) {
    if (!offered)
        return in;
    if (!allowed) {
        // Switched off: what the webs hold or still trail goes back to the game.
        ties.clear();
        if (holds(0) || holds(1) || !tracked.empty())
            cancel();
        return in;
    }
    // Picks and owners look the targets up in this copy of the watch's list.
    if (inputSeconds > 0)
        watch.current(candidates);
    heroBody = player;
    for (unsigned i = 0; i < 2; ++i) {
        palms[i] = in.hands[i].palm.position;
        palmTurns[i] = in.hands[i].palm.orientation;
        tips[i] = palms[i] + in.hands[i].palm.orientation.rotate({0, -.1f, 0});
        palmsKnown[i] = in.hands[i].palmKnown && finite(palms[i]);
        squeezes[i] = in.hands[i].tracked && std::isfinite(in.hands[i].trigger) ? in.hands[i].trigger : 0.f;
    }
    for (unsigned i = 0; i < 2; ++i)
        askFor(i, in.hands[i].grip);
    auto out = core.claim(inputSeconds, in, world, targets, player, kept);
    count(0);
    counted = core.events().size();
    return out;
}
bool game_grab::due(float& dt) {
    if (!offered)
        return false;
    float last{};
    const auto steps = native_bodies::physicsSteps(last);
    if (!stepped || steps < stepped) {
        stepped = steps; // the first look, or the module started again
        return false;
    }
    const auto passed = steps - stepped;
    stepped = steps;
    dt = last * static_cast<float>(std::min<uint64_t>(passed, 4));
    return passed && std::isfinite(dt) && dt > 0 && dt <= .05f;
}
uint64_t game_grab::pullsTo(int& hand) {
    return offered && allowed ? core.pullsTo(hand) : 0;
}
Input game_grab::forSwing(const Input& in) {
    return offered && allowed ? core.forSwing(in) : in;
}
std::optional<GrabTarget> game_grab::preview(unsigned hand, Pose aim, const WorldQueries& world) {
    if (!offered || !allowed || hand > 1 || holds(hand))
        return {};
    return core.preview(aim, world, glance);
}
bool game_grab::holds(unsigned hand) {
    return hand < 2 && core.grabs()[hand].phase != GrabPhase::None;
}
// The other two Spider-Men (allies.hpp): their minds, on the web grab's own
// steps, with its enemies, its rays and its blows.
namespace {
SRWLOCK allyLock = SRWLOCK_INIT;
allies::Exchange allyData;
std::atomic<uint64_t> paceAt{};
allies::Ally allyMinds[allies::count]{allies::Ally(0), allies::Ally(1), allies::Ally(2)};
bool allyFight{};
float allyQuiet{}, allyLeft{};
// Quiet with him (stealth.hpp).
stealth::Alarm alarm_;
std::optional<stealth::Post> posts[allies::count];
struct Quiet {
    uint64_t id{};
    unsigned who{};
    float age{}, pulled = -1;
    stealth::Haul haul;
} quiet;
bool pullQuietly(uint64_t id, const stealth::Haul& by);
bool overheadHangs();
void stepAllies(float dt, const WorldQueries& world) {
    AcquireSRWLockShared(&allyLock);
    const auto wanted = allyData.wanted;
    const auto ring = allyData.ring;
    const bool aroundFight = allyData.aroundFight != 0;
    const auto calls = allyData.calls;
    const auto callAt = allyData.callAt;
    const Vec3 heading = allyData.heading;
    guests::Ask asks[guests::askMost];
    std::copy(std::begin(allyData.asks), std::end(allyData.asks), std::begin(asks));
    const auto askCount = allyData.askCount, askNumber = allyData.askNumber;
    const bool answered = askNumber == allyData.replyNumber;
    const auto inside = allyData.ride.who; // the player: no enemy of theirs
    ReleaseSRWLockShared(&allyLock);
    // What the company at home would know of the place (home_guests.hpp).
    if (askCount && !answered) {
        guests::Reply replies[guests::askMost]{};
        for (uint32_t i = 0; i < askCount; ++i) {
            const Vec3 to = asks[i].to - asks[i].from;
            const float reach = length(to);
            if (!finite(to) || reach < .01f)
                continue;
            const auto met = asks[i].loose ? world.handRaycast(asks[i].from, to / reach, reach)
                                           : world.cityRaycast(asks[i].from, to / reach, reach);
            if (met)
                replies[i] = {met->point, 1};
        }
        AcquireSRWLockExclusive(&allyLock);
        std::copy(std::begin(replies), std::end(replies), std::begin(allyData.replies));
        allyData.replyNumber = askNumber;
        ReleaseSRWLockExclusive(&allyLock);
    }
    if (!finite(heroBody.position))
        return;
    std::vector<allies::Enemy> enemies;
    for (const auto& c : candidates) {
        Vec3 at{};
        // The one he trains against is his alone.
        if (!isRival(c.record) && c.record != inside && game_targets::enemy(c) && game_targets::live(base, c) &&
            game_targets::fighting(base, c) && game_targets::up(base, c) && game_targets::position(c, at)) {
            float left = -1, most = 0;
            if (!game_targets::health(c, left))
                left = -1;
            const bool strong = (c.traits & game_targets::boss) || (game_targets::maxHealth(c, most) && most > 260);
            enemies.push_back({c.record, at, left, strong});
        }
    }
    // Who stands close, aware of him or not (the black suit marks them).
    uint32_t closeBy{};
    for (const auto& c : candidates) {
        Vec3 at{};
        if (game_targets::enemy(c) && game_targets::live(base, c) && game_targets::up(base, c) &&
            game_targets::position(c, at) && length(at - heroBody.position) < 14)
            ++closeBy;
    }
    // Who fights him near by, and where others could join in: eight ways
    // round, open to there, with ground under it.
    uint32_t fighters{}, places{};
    Vec3 middle{}, place[8]{};
    for (const auto& e : enemies)
        if (length(e.feet - heroBody.position) < 45) {
            ++fighters;
            middle += e.feet;
        }
    if (ring > 0) {
        const Vec3 centre = (aroundFight && fighters ? middle * (1.f / static_cast<float>(fighters))
                                                     : heroBody.position - Vec3{0, 1, 0}) +
                            Vec3{0, 1.6f, 0};
        for (int i = 0; i < 8; ++i) {
            const float turn = static_cast<float>(i) * .785398f + .3f;
            const Vec3 way{std::sin(turn), 0, std::cos(turn)};
            if (world.bodyRaycast(centre, way, ring + .8f))
                continue;
            if (const auto down = world.bodyRaycast(centre + way * ring, {0, -1, 0}, 6); down && down->normal.y > .7f)
                place[places++] = down->point;
        }
    }
    // Whether any of them knows.
    AcquireSRWLockShared(&allyLock);
    const Vec3 eyes = allyData.eyes, gaze = allyData.gaze;
    const float heroShare = allyData.health;
    ReleaseSRWLockShared(&allyLock);
    bool noticed{}, hurt{};
    {
        static std::vector<std::pair<uint64_t, float>> before;
        static float shareWas = -1;
        std::vector<std::pair<uint64_t, float>> now_;
        for (const auto& e : enemies) {
            if (e.left >= 0)
                now_.push_back({e.id, e.left});
            for (const auto& [id, left] : before)
                hurt = hurt || (id == e.id && id != quiet.id && e.left >= 0 && e.left < left - 1.5f);
            if (length(e.feet - heroBody.position) < 50)
                for (const auto& c : candidates)
                    noticed = noticed || (c.record == e.id && c.record != quiet.id && (c.traits & game_targets::guardEngaged));
        }
        hurt = hurt || (shareWas >= 0 && heroShare >= 0 && heroShare < shareWas - .004f);
        shareWas = heroShare;
        before.swap(now_);
    }
    const bool loud = alarm_.update(dt, noticed, hurt);
    static bool loudWas{};
    if (loud != loudWas && wanted)
        note(loud ? "allies: they are noticed, and fight" : "allies: quiet again");
    loudWas = loud;
    // Whom one of them could have up to him, where the player looks.
    uint64_t quietPrey{};
    Vec3 quietAt{};
    if (!loud && wanted && !inside && finite(eyes) && length(gaze) > .5f) {
        float best{};
        for (const auto& c : candidates) {
            Vec3 at{};
            if (!c.machine || brute(c) || (c.traits & (game_targets::boss | game_targets::hover | game_targets::guardEngaged)) ||
                isRival(c.record) || ties.tied(c.record) || !game_targets::enemy(c) || !game_targets::live(base, c) ||
                !game_targets::fighting(base, c) || !game_targets::up(base, c) || !game_targets::position(c, at))
                continue;
            const Vec3 chest = at + Vec3{0, c.size.height(1.2f), 0}, to = chest - eyes;
            const float good = ride::inLine(eyes, gaze, chest), far_ = length(to);
            if (good > best && !world.cityRaycast(eyes, to / far_, std::max(.1f, far_ - .6f))) {
                best = good;
                quietPrey = c.record;
                quietAt = chest;
            }
        }
    }
    // On a perch, or hanging: each to one of his own near by.
    {
        static float upFor{}, offFor{};
        static Vec3 chosenFor{};
        static bool chosen{};
        const bool up = !loud && !inside && (game_perch::perched() || overheadHangs());
        upFor = up ? upFor + dt : 0;
        offFor = up ? 0 : offFor + dt;
        if (loud || offFor > .5f) {
            chosen = false;
            for (auto& p : posts)
                p.reset();
        } else if (upFor > .35f && (!chosen || length(heroBody.position - chosenFor) > 2)) {
            chosen = true;
            chosenFor = heroBody.position;
            stealth::Post found[2];
            const Vec3 feet = heroBody.position - Vec3{0, 1, 0};
            const unsigned n = stealth::perches(feet, heroBody.position + Vec3{0, .7f, 0}, gaze, feet.y - 3.5f, world, found);
            for (unsigned i = 0; i < allies::count; ++i)
                posts[i] = i < n ? std::optional(found[i]) : std::nullopt;
            if (wanted)
                note(n ? "allies: he perches, and so do they" : "allies: he perches, and there is no perch for them");
        }
        if (!loud)
            enemies.clear(); // nobody is fought who knows nothing
    }
    allies::Around around;
    around.hero = heroBody.position;
    around.heroVelocity = finite(heroBody.velocity) ? heroBody.velocity : Vec3{};
    around.heroGrounded = heroBody.grounded;
    around.enemies = enemies;
    // X and A: the nearer of them who is not on such an errand already.
    static uint32_t callsSeen{};
    if (calls != callsSeen) {
        callsSeen = calls;
        // Unnoticed: one of them alone, the nearer who can, and without a sound.
        if (!loud && !quiet.id) {
            for (const auto& c : candidates) {
                Vec3 at{};
                if (c.record != callAt || !game_targets::position(c, at))
                    continue;
                float nearest = 1e9f;
                for (unsigned i = 0; i < allies::count; ++i) {
                    if (!((wanted >> i) & 1u) || !allyMinds[i].here())
                        continue;
                    const Vec3 chest = at + Vec3{0, c.size.height(1.2f), 0}, his = allyMinds[i].pose().position;
                    if (const float away = length(his - chest); away < nearest)
                        if (const auto by = stealth::haul(his, allyMinds[i].posted() && posts[i] ? &*posts[i] : nullptr, chest, world)) {
                            nearest = away;
                            quiet = {callAt, i, 0, -1, *by};
                        }
                }
            }
            note(quiet.id ? "allies: one of them goes for a silent takedown" : "allies: nothing over him to pull him up to");
        }
        const allies::Enemy* whom{};
        for (const auto& e : enemies)
            if (e.id == callAt)
                whom = &e;
        allies::Ally* who{};
        for (auto& mind : allyMinds)
            if (whom && mind.here() && !mind.called() &&
                (!who || length(mind.pose().position - whom->feet) < length(who->pose().position - whom->feet)))
                who = &mind;
        if (who)
            who->takedown(callAt);
    }
    // The one who is at it: to where he does it from, then his web.
    if (quiet.id) {
        Vec3 at{};
        const Candidate* him{};
        for (const auto& c : candidates)
            if (c.record == quiet.id && game_targets::live(base, c) && game_targets::position(c, at))
                him = &c;
        quiet.age += dt;
        auto& mind = allyMinds[quiet.who];
        if (quiet.pulled < 0 && (!him || loud || quiet.age > 6 || !mind.here())) {
            note("allies: the silent takedown is off");
            quiet = {};
        } else if (quiet.pulled < 0 && mind.posted() && quiet.age > .3f) {
            if (pullQuietly(quiet.id, quiet.haul)) {
                quiet.pulled = 0;
                note("allies: he has him up on his web");
            } else
                quiet = {};
        } else if (quiet.pulled >= 0 && ((quiet.pulled += dt) > 2.2f || !him)) {
            quiet = {};
        }
        if (quiet.id) {
            auto stand = quiet.haul.stand;
            if (quiet.pulled >= 0 && him) {
                stand.pulls = true;
                stand.anchor = at + Vec3{0, him->size.height(1.2f), 0};
            }
            for (unsigned i = 0; i < allies::count; ++i)
                allyMinds[i].post(i == quiet.who ? std::optional(stand) : posts[i]);
        }
    }
    if (!quiet.id)
        for (unsigned i = 0; i < allies::count; ++i)
            allyMinds[i].post(posts[i]);
    const float ledge = heroBody.grounded ? ledge_care::ahead(world, heroBody.position, heading) : ledge_care::none;
    unsigned landed{}, finished{};
    for (unsigned i = 0; i < allies::count; ++i) {
        auto& mind = allyMinds[i];
        if (!((wanted >> i) & 1u)) {
            mind.leave();
            continue;
        }
        if (!mind.here())
            mind.join(around, world);
        if (const auto b = mind.update(dt, around, world, [&] {
                // Not two at one: whom another has already.
                for (unsigned k = 1; k < allies::count; ++k)
                    if (const auto& other = allyMinds[(i + k) % allies::count]; other.here() && other.target())
                        return other.target();
                return std::uint64_t{};
            }())) {
            StrikeBlow hit;
            hit.damage = b->heavy ? 16.f : 9.f;
            hit.knockback = b->heavy ? 5 : 2;
            hit.knockbackAmount = b->heavy ? knockAmount : 1.f;
            hit.fling = b->heavy;
            if (b->finisher)
                for (const auto& e : enemies)
                    if (e.id == b->id)
                        hit.damage = std::max(60.f, e.left + 10);
            // In the hero's name: the game counts for nothing what comes from
            // nobody, and the enemy did not so much as look round (December
            // 22, 12:55: 42 such blows, none felt). His own blows' kind, too,
            // and not held back by the pause between a thrown body's (blow()).
            native_bodies::Damage d;
            d.victim = b->id;
            d.damager = hero;
            d.point = b->point;
            d.direction = b->direction;
            d.normal = d.direction * -1.f;
            d.amount = hit.damage;
            d.type = b->heavy ? 7 : 1;
            d.knockback = hit.knockback;
            d.knockbackAmount = b->heavy ? knockAmount : 3.f;
            if (b->heavy)
                d.impulse = knockImpulse;
            const bool struck = hero && native_bodies::damage(d) != 0;
            for (const auto& e : enemies)
                if (e.id == b->id)
                    allyLeft = e.left;
            landed += struck;
            finished += struck && b->finisher;
        }
    }
    bool over{};
    if (landed)
        allyFight = true;
    allyQuiet = enemies.empty() ? allyQuiet + dt : 0;
    if (allyFight && allyQuiet > 1.5f) {
        allyFight = false;
        over = true;
    }
    // His own health, for the suit that tears (torn_suit.hpp).
    float share = -1;
    {
        static uint64_t of{}, health{};
        static float again{};
        again -= dt;
        if (of != hero || (!health && again <= 0)) {
            of = hero;
            health = hero ? game_targets::healthOf(base, hero) : 0;
            again = 2;
        }
        float left{}, most{};
        if (health && read(health + 0x88, &left, 4) && read(health + 0x80, &most, 4) && std::isfinite(left) && std::isfinite(most) &&
            most > 0)
            share = std::clamp(left / most, 0.f, 1.f);
    }
    AcquireSRWLockExclusive(&allyLock);
    allyData.health = share;
    allyData.quiet = quiet.id ? 0 : quietPrey;
    allyData.quietAt = quietAt;
    allyData.hushed = !loud;
    allyData.fighters = fighters;
    allyData.closeBy = closeBy;
    allyData.ledge = ledge;
    allyData.hero = heroBody.position;
    allyData.places = places;
    std::copy(std::begin(place), std::end(place), std::begin(allyData.place));
    allyData.here = 0;
    for (unsigned i = 0; i < allies::count; ++i)
        if (allyMinds[i].here()) {
            allyData.here |= 1u << i;
            allyData.poses[i] = allyMinds[i].pose();
        }
    allyData.blows += landed;
    allyData.finishers += finished;
    allyData.left = allyLeft;
    allyData.fightsOver += over;
    ++allyData.step;
    ReleaseSRWLockExclusive(&allyLock);
}
// The blow that is to send him flying, from the step to the swing.
SRWLOCK knockLock = SRWLOCK_INIT;
Vec3 knockAt{};
bool knockSet{}, knockedNow{};
std::atomic<bool> trainingNow{}, fencedNow{};
uint64_t heroHealth{}, heroHealthOf{};
float heroLeft = -1;
unsigned heroBlows{};
void sendFlying(Vec3 way, float speed) {
    AcquireSRWLockExclusive(&knockLock);
    knockAt = rival::launched(way, fencedNow.load() ? speed * .75f : speed);
    knockSet = true;
    ReleaseSRWLockExclusive(&knockLock);
}
void tellHeadset(bool struck, bool blocked) {
    AcquireSRWLockExclusive(&allyLock);
    allyData.struck += struck;
    allyData.blocked += blocked;
    ReleaseSRWLockExclusive(&allyLock);
}
void stepRivals(float dt, const WorldQueries& world) {
    AcquireSRWLockShared(&allyLock);
    const uint64_t who[rival::most]{allyData.rivals[0], allyData.rivals[1]};
    const bool mirrored = allyData.mirror != 0;
    const int level = static_cast<int>(allyData.level);
    const float delay = std::isfinite(allyData.delay) ? allyData.delay : .33f;
    fencedNow = allyData.fenced != 0;
    ReleaseSRWLockShared(&allyLock);
    const auto how = rival::tuning(level);
    const bool on = who[0] || who[1];
    trainingNow = on;
    AcquireSRWLockShared(&knockLock);
    const bool down = knockedNow;
    ReleaseSRWLockShared(&knockLock);
    // The player's own health: it never runs out here, and a drop of it is a
    // blow of the game's that landed.
    float drop{};
    if (!on || !hero) {
        heroHealth = heroHealthOf = 0;
        heroLeft = -1;
        heroBlows = 0;
    } else {
        if (heroHealthOf != hero) {
            heroHealthOf = hero;
            heroHealth = game_targets::healthOf(base, hero);
            heroLeft = -1;
            game_grab::note(heroHealth ? "training: his health is known" : "training: his health is not known");
        }
        float now{}, most{};
        if (heroHealth && read(heroHealth + 0x88, &now, 4) && read(heroHealth + 0x80, &most, 4) && std::isfinite(now) &&
            std::isfinite(most) && most > 0) {
            if (heroLeft >= 0 && now < heroLeft - .01f)
                drop = (heroLeft - now) / most;
            // In a mirror match only the mirror's own blows count.
            const float least = std::max(most * rival::leastHealth, mirrored && drop > 0 ? heroLeft : 0.f);
            if (now < least && game_targets::setHealth(heroHealth, least, most))
                now = least;
            heroLeft = now;
        }
    }
    const Vec3 feet = heroBody.position - Vec3{0, 1, 0};
    Vec3 nearestWay{0, 0, 1};
    float nearestFar = 1e9f;
    for (unsigned i = 0; i < rival::most; ++i) {
        auto& r = rivals[i];
        if (r.record != who[i]) {
            r = {};
            r.record = who[i];
        }
        r.does = {};
        if (!r.record || !finite(heroBody.position))
            continue;
        const Candidate* c{};
        for (const auto& each : candidates)
            if (each.record == r.record && each.kind == Kind::bot)
                c = &each;
        Vec3 at{};
        if (!c || !game_targets::live(base, *c) || !game_targets::position(*c, at) || !finite(at))
            continue;
        if (!r.health && c->health) {
            r.health = c->health;
            r.left = how.health;
            game_grab::note(game_targets::setHealth(r.health, how.health, how.health)
                                ? "training: he has his hit points"
                                : "training: his hit points could not be set");
        }
        if (const float away = length(at - feet); away < nearestFar && away > .05f) {
            nearestFar = away;
            nearestWay = feet - at;
        }
        float left = r.left;
        game_targets::health(*c, left);
        const bool struck = left < r.left - .5f;
        r.left = left;
        const bool up = game_targets::up(base, *c);
        const bool flung = native_bodies::flung(c->machine);
        // Webbed up he tears himself loose; stuck to a wall he does not stay.
        const bool webbed = game_targets::inWebbedState(base, *c) || game_targets::cocooned(base, *c);
        r.webbed = webbed && !flung ? r.webbed + dt : 0;
        r.stuck = game_targets::wallStuck(base, *c) ? r.stuck + dt : 0;
        if (r.webbed > how.webbed || r.stuck > .3f) {
            const Vec3 off = length(nearestWay) > .1f ? normalized(Vec3{nearestWay.x, 0, nearestWay.z}) : Vec3{};
            ties.drop(r.record);
            native_bodies::fling(c->machine, c->record, off * (r.stuck > 0 ? 2.5f : .4f) + Vec3{0, 3, 0});
            game_grab::note(r.stuck > 0 ? "training: he does not stick to the wall" : "training: he tears the web");
            r.webbed = r.stuck = 0;
        }
        bool held{};
        for (unsigned h = 0; h < 2; ++h)
            held |= core.grabs()[h].phase != GrabPhase::None && core.grabs()[h].target == r.record;
        r.inHand = held ? r.inHand + dt : 0;
        if (r.inHand > how.inHand) {
            for (int h = 0; h < 2; ++h)
                if (core.grabs()[h].phase != GrabPhase::None && core.grabs()[h].target == r.record)
                    core.handOver(h);
            r.inHand = 0;
            game_grab::note("training: he breaks out of the hand");
        }
        if (!mirrored) {
            r.mirror.reset();
            continue;
        }
        rival::Mirror::Hero me;
        me.feet = feet;
        me.velocity = heroBody.velocity;
        me.grounded = heroBody.grounded;
        for (unsigned h = 0; h < 2; ++h) {
            me.hands[h] = palms[h];
            me.tracked[h] = palmsKnown[h] && !down;
        }
        Tracked body{*c};
        body.mover = game_targets::botMover(base, *c);
        body.position = at + Vec3{0, shape(*c).lift, 0};
        rival::Mirror::Him him;
        him.feet = at;
        Vec3 still{0, -.5f, 0};
        him.grounded = guard(body, still, dt, world);
        him.free = up && !struck && !held && !flung && !webbed && !down && !track(r.record) &&
                   !game_targets::held(base, *c) && !game_targets::isStunned(base, *c) &&
                   !game_targets::inOpenState(base, *c);
        r.does = r.mirror.update(dt, delay, me, him);
        if (r.does.drive) {
            Vec3 v = r.does.velocity;
            guard(body, v, dt, world);
            steer(body, true, v);
        }
        if (r.does.blocked)
            tellHeadset(false, true);
        if (r.does.blow) {
            const auto& b = *r.does.blow;
            tellHeadset(true, false);
            float now{}, most{};
            if (heroHealth && read(heroHealth + 0x88, &now, 4) && read(heroHealth + 0x80, &most, 4) && most > 0) {
                now = std::max(most * rival::leastHealth, now - most * (.03f + .07f * b.power));
                game_targets::setHealth(heroHealth, now, most);
                heroLeft = now;
            }
            if (b.power > .55f)
                sendFlying(b.way + Vec3{0, .12f, 0}, how.launch * (.75f + .35f * b.power));
        }
    }
    // The game's own fight: every so many blows, and every hard one, is heavy.
    if (on && !mirrored && drop > .004f) {
        ++heroBlows;
        tellHeadset(true, false);
        if (heroBlows % how.heavyEvery == 0 || drop > .16f)
            sendFlying(Vec3{nearestWay.x, 0, nearestWay.z} + Vec3{0, .1f * nearestFar, 0}, how.launch);
    }
}
// The takedown up to a ceiling (rival::overheadTakedown).
bool overheadOn{};
Vec3 overheadLook{}, overheadAnchor{};
uint64_t pulledUp{};
float pulledFor{};
bool overheadHangs() {
    return overheadOn;
}
// Up on the web of one of the other two, as he hangs one up himself below.
bool pullQuietly(uint64_t id, const stealth::Haul& by) {
    for (const auto& c : candidates) {
        Vec3 at{};
        if (c.record != id || ties.tied(id) || !game_targets::position(c, at))
            continue;
        auto* t = follow(c, at + Vec3{0, shape(c).lift, 0});
        if (!t || !ties.add(described(c, t->position, t->velocity), by.anchor, by.normal))
            return false;
        native_bodies::logStates();
        lineTies.erase(c.record);
        fresh(*t);
        pulledUp = c.record;
        pulledFor = .001f;
        return true;
    }
    return false;
}
void stepOverhead(float dt, const WorldQueries& world) {
    static uint32_t asked{};
    AcquireSRWLockShared(&allyLock);
    const auto pulls = allyData.pulls;
    ReleaseSRWLockShared(&allyLock);
    const bool now = pulls != asked;
    asked = pulls;
    pulledFor = pulledUp && ties.tied(pulledUp) ? pulledFor + dt : 0;
    if (pulledFor <= 0 || pulledFor > 9)
        pulledUp = 0;
    std::optional<rival::Pull> found;
    if (overheadOn && finite(heroBody.position)) {
        rival::Prey prey[24];
        unsigned n{};
        for (const auto& c : candidates) {
            Vec3 at{};
            if (n >= std::size(prey) || !game_targets::enemy(c) || !game_targets::position(c, at) ||
                length(at - heroBody.position) > 40 || !game_targets::live(base, c) || !game_targets::fighting(base, c) ||
                ties.tied(c.record))
                continue;
            prey[n++] = {c.record, at + Vec3{0, c.size.height(1.2f), 0}, !(c.traits & game_targets::guardEngaged),
                         c.machine && !brute(c) && !(c.traits & (game_targets::boss | game_targets::hover)) &&
                             !isRival(c.record)};
        }
        found = rival::overheadTakedown(heroBody.position, overheadLook, prey, n, world);
    }
    if (now && found) {
        // Up beside him: the ceiling there, or what his own web holds.
        const Vec3 to = found->chest - heroBody.position;
        const float across = std::hypot(to.x, to.z);
        const Vec3 aside = across > .1f ? Vec3{to.x / across, 0, to.z / across} * 1.1f : Vec3{1.1f, 0, 0};
        const auto roof = safeRay(world, heroBody.position + aside, {0, 1, 0}, 40);
        const bool ceiling = roof && roof->fixed && finite(roof->normal) && roof->normal.y < -.4f;
        const Vec3 anchor = ceiling ? roof->point : overheadAnchor;
        for (const auto& c : candidates) {
            Vec3 at{};
            if (c.record != found->id || !finite(anchor) || (!ceiling && length(anchor) < .1f) ||
                !game_targets::position(c, at))
                continue;
            auto* t = follow(c, at + Vec3{0, shape(c).lift, 0});
            if (t && ties.add(described(c, t->position, t->velocity), anchor, ceiling ? normalized(roof->normal) : Vec3{0, -1, 0})) {
                native_bodies::logStates();
                lineTies.erase(c.record);
                fresh(*t);
                pulledUp = c.record;
                pulledFor = dt;
                game_grab::note(ceiling ? "overhead: he is pulled up to the ceiling" : "overhead: he is pulled up to the web's end");
            }
            break;
        }
        found.reset();
    }
    AcquireSRWLockExclusive(&allyLock);
    allyData.prey = found ? found->id : 0;
    allyData.preyAt = found ? found->chest : Vec3{};
    allyData.watched = found && found->watched;
    ReleaseSRWLockExclusive(&allyLock);
}
} // namespace
// The one the player is in (ride.hpp): kept from doing anything of his own, on
// his mover where the stick sends him, his arms the player's.
Tracked ridden;
limbs::Hold riddenHold;
float riddenMost{}, riddenLeft{};
uint32_t riddenHurt{};
bool beside{}; // somebody is at him, a moment already
ride::Fist riddenFists[2];
bool riddenHostile{};
uint32_t riddenStruck{};
guns::Lunge riddenLunge;
guns::Gait riddenGait;
uint64_t riddenLock{};
uint32_t locksSeen{}, shotsSeen{}, riddenLunges{}, riddenLanded{}, shotHit{};
Vec3 shotTo{};
float kickFor{};
uint64_t riddenAim{};
Vec3 kickAt{};
ride::Down riddenDown;
uint64_t thingSeen[2]{};
Vec3 thingWhere[2]{};
uint32_t thingComes[2]{}, dotCount{};
Vec3 dotsAt[12]{};
uint64_t riddenOut{}; // he is done for: the player is not let stay in him
// Spider-Man left alone: the same mind as the other two, in his own body, and
// only once he is attacked (the player, December 23: "Same combat for Spidey like
// Tobey and Andrew same finisher button", "This is only when attacked").
SRWLOCK aloneLock = SRWLOCK_INIT;
Vec3 aloneGoes{};
uint64_t aloneMs{};
allies::Ally aloneMind{0};
ride::Defence defence;
void stepAlone(float dt, const WorldQueries& world) {
    AcquireSRWLockShared(&allyLock);
    const auto wish = allyData.ride;
    ReleaseSRWLockShared(&allyLock);
    static uint32_t finishesSeen{};
    static bool landed{}, on{};
    static Vec3 spot{};
    const bool called = wish.finishes != finishesSeen;
    finishesSeen = wish.finishes;
    const Vec3 feet = heroBody.position - Vec3{0, 1, 0};
    std::vector<allies::Enemy> enemies;
    if (wish.who && hero && finite(feet))
        for (const auto& c : candidates) {
            Vec3 at{};
            if (isRival(c.record) || c.record == wish.who || !game_targets::enemy(c) || !game_targets::live(base, c) ||
                !game_targets::fighting(base, c) || !game_targets::up(base, c) || !game_targets::position(c, at) ||
                length(at - feet) > ride::Defence::reach)
                continue;
            float left = -1, most = 0;
            if (!game_targets::health(c, left))
                left = -1;
            enemies.push_back({c.record, at, left, (c.traits & game_targets::boss) || (game_targets::maxHealth(c, most) && most > 260)});
        }
    float health = -1;
    if (wish.who && hero)
        if (const auto of = game_targets::healthOf(base, hero); !of || !read(of + 0x88, &health, 4) || !std::isfinite(health))
            health = -1;
    const bool now_ = defence.update(dt, wish.who != 0 && hero, health, !enemies.empty(), landed);
    landed = false;
    if (now_ && !on) {
        aloneMind.possess(feet, enemies.front().feet - feet);
        spot = heroBody.position;
        note("takeover: Spider-Man is attacked, the symbiote fights");
    } else if (!now_ && on) {
        aloneMind.leave();
        note("takeover: the symbiote has done with them, he stands");
    }
    on = now_;
    // X and A: at the one the player looks at, else the nearest to him who comes.
    if (called) {
        const auto best = [&](const std::vector<allies::Enemy>& from, Vec3 by) {
            const allies::Enemy* whom{};
            float good = 0, near_ = 1e9f;
            for (const auto& e : from)
                if (const float g = ride::inLine(wish.eyes, wish.look, e.feet + Vec3{0, 1.2f, 0}); g > good) {
                    good = g;
                    whom = &e;
                }
            if (!whom)
                for (const auto& e : from)
                    if (const float d = length(e.feet - by); d < near_) {
                        near_ = d;
                        whom = &e;
                    }
            return whom;
        };
        if (const auto* whom = on ? best(enemies, feet) : nullptr) {
            aloneMind.takedown(whom->id);
            note("takeover: the symbiote is called to a finisher");
        }
    }
    allies::Pose pose;
    if (on) {
        allies::Around around;
        around.hero = spot;
        around.heroGrounded = true;
        around.enemies = enemies;
        // His mind goes on from where his body really is.
        if (length(aloneMind.pose().position - feet) > 1.5f)
            aloneMind.put(feet);
        const Vec3 was = aloneMind.pose().position;
        const auto b = aloneMind.update(dt, around, world, 0);
        pose = aloneMind.pose();
        Vec3 goes = (pose.position - was) * (1 / std::max(dt, .001f)) + (was - feet) * 5.f;
        if (!aloneMind.aloft())
            goes.y = std::clamp(goes.y, -4.f, 4.f);
        if (length(goes) > 28)
            goes = normalized(goes) * 28.f;
        AcquireSRWLockExclusive(&aloneLock);
        aloneGoes = goes;
        aloneMs = finite(goes) ? GetTickCount64() : 0;
        ReleaseSRWLockExclusive(&aloneLock);
        if (b) {
            // As the other two strike (stepAllies).
            native_bodies::Damage d;
            d.victim = b->id;
            d.damager = hero;
            d.point = b->point;
            d.direction = b->direction;
            d.normal = d.direction * -1.f;
            d.amount = b->heavy ? 16.f : 9.f;
            if (b->finisher)
                for (const auto& e : enemies)
                    if (e.id == b->id)
                        d.amount = std::max(60.f, e.left + 10);
            d.type = b->heavy ? 7 : 1;
            d.knockback = b->heavy ? 5 : 2;
            d.knockbackAmount = b->heavy ? knockAmount : 3.f;
            if (b->heavy)
                d.impulse = knockImpulse;
            landed = native_bodies::damage(d) != 0;
        }
    } else {
        AcquireSRWLockExclusive(&aloneLock);
        aloneMs = 0;
        ReleaseSRWLockExclusive(&aloneLock);
    }
    AcquireSRWLockExclusive(&allyLock);
    allyData.alone = pose;
    allyData.aloneOn = on;
    allyData.ridden.defends = on;
    ReleaseSRWLockExclusive(&allyLock);
}
void stepRide(float dt, const WorldQueries& world) {
    AcquireSRWLockShared(&allyLock);
    const auto wish = allyData.ride;
    ReleaseSRWLockShared(&allyLock);
    ride::Seen seen;
    riddenHold = {};
    const auto fit = [](const Candidate& c) {
        return game_targets::enemy(c) && !(c.traits & (game_targets::boss | game_targets::hover | game_targets::vehicle)) &&
               c.machine && !isRival(c.record) && game_targets::live(base, c) && game_targets::botMover(base, c);
    };
    if (wish.aims && !wish.who && finite(wish.aim) && finite(wish.way)) {
        float best = 0;
        for (const auto& c : candidates) {
            Vec3 feet{};
            if (!fit(c) || !game_targets::fighting(base, c) || !game_targets::up(base, c) || !game_targets::position(c, feet) ||
                ties.tied(c.record))
                continue;
            const Vec3 chest = feet + Vec3{0, c.size.height(1.2f), 0}, to = chest - wish.aim;
            const float good = ride::inLine(wish.aim, wish.way, chest), far_ = length(to);
            if (good > best && !world.cityRaycast(wish.aim, to / far_, std::max(.1f, far_ - .6f))) {
                best = good;
                seen.target = c.record;
            }
        }
    }
    const Candidate* his{};
    for (const auto& c : candidates)
        if (wish.who && c.record == wish.who && fit(c))
            his = &c;
    if (!wish.who)
        riddenOut = 0;
    if (his) {
        float left{};
        const bool known = game_targets::health(*his, left);
        if (ridden.who.record != wish.who)
            riddenDown.reset();
        if (riddenDown.update(dt, game_targets::up(base, *his), known, left) && riddenOut != wish.who) {
            riddenOut = wish.who;
            note(known && left <= 0 ? "takeover: he is beaten, the player is let go" : "takeover: he does not get up, the player is let go");
        }
        if (riddenOut == wish.who)
            his = nullptr;
    }
    Vec3 feet{};
    static Tracked runner;
    static float fleeing{};
    if (!wish.who && ridden.who.record) {
        // The player is out of him, and he lives: off he runs.
        runner = ridden;
        fleeing = ride::fleeSeconds;
        ridden = {};
        stagger(runner);
        note("takeover: out of him, and he runs");
    }
    if (fleeing > 0) {
        fleeing -= dt;
        const Candidate* him{};
        for (const auto& c : candidates)
            if (c.record == runner.who.record && fit(c) && c.record != wish.who)
                him = &c;
        Vec3 at{};
        const bool runs = him && game_targets::position(*him, at) && game_targets::up(base, *him) && !ties.tied(him->record);
        bool held{};
        for (const auto& g : core.grabs())
            held = held || (g.phase != GrabPhase::None && g.target == runner.who.record);
        Vec3 off = at - heroBody.position;
        off.y = 0;
        if (!runs || held || length(off) > ride::fleeFar || fleeing <= 0) {
            if (runner.steering)
                steer(runner, false, {});
            runner = {};
            fleeing = 0;
        } else {
            runner.position = at + Vec3{0, shape(*him).lift, 0};
            Vec3 way = length(off) > .1f ? normalized(off) : Vec3{0, 0, 1};
            // Along a wall rather than at it.
            if (const auto wall = safeRay(world, runner.position, way, 2.5f); wall && wall->fixed && std::abs(wall->normal.y) < .5f) {
                const Vec3 n = normalized(Vec3{wall->normal.x, 0, wall->normal.z}), along{n.z, 0, -n.x};
                way = along * (dot(along, length(runner.velocity) > .5f ? runner.velocity : way) < 0 ? -1.f : 1.f);
            }
            runner.velocity += (way * ride::fleeSpeed - runner.velocity) * (1 - std::exp(-5 * dt));
            Vec3 v = runner.velocity;
            v.y = 0;
            runner.grounded = guard(runner, v, dt, world);
            steer(runner, true, v);
            runner.steering = true;
            riddenHold.record = runner.who.record;
            riddenHold.ridden = 2;
            riddenHold.facing = length(runner.velocity) > .3f ? normalized(runner.velocity) : way;
            seen.flees = runner.who.record;
        }
    }
    if (!his || !game_targets::position(*his, feet)) {
        if (ridden.steering)
            steer(ridden, false, {});
        ridden = {};
    } else {
        riddenHold = {}; // one of them at a time
        seen.flees = 0;
        float left{};
        const bool known = game_targets::health(*his, left);
        if (ridden.who.record != wish.who) {
            ridden = Tracked{*his};
            read(his->record, &ridden.actor, sizeof(ridden.actor));
            ridden.mover = game_targets::botMover(base, *his);
            riddenMost = riddenLeft = known ? left : 0;
            riddenHurt = 0;
            riddenHostile = false;
            riddenStruck = 0;
            riddenLunge.stop();
            riddenGait.reset();
            riddenLock = 0;
            locksSeen = wish.locks;
            shotsSeen = wish.shots;
            kickFor = 0;
            ridden.velocity = {};
            note("takeover: the player is in him");
        }
        ridden.who = *his;
        // Another one after a fall, it may be.
        if (const auto mover = game_targets::botMover(base, *his); mover && mover != ridden.mover) {
            if (ridden.steering)
                steer(ridden, false, {});
            ridden.mover = mover;
        }
        // Knocked over he does what the game has him do; up again he is the player's.
        const bool up = game_targets::up(base, *his);
        const auto s = shape(*his);
        ridden.position = feet + Vec3{0, s.lift, 0};
        ridden.seen = true;
        if (known) {
            riddenHurt += left < riddenLeft - .5f;
            riddenLeft = left;
        }
        if (up) {
            if ((ridden.handStill += dt) >= stillEvery) {
                ridden.handStill = 0;
                stagger(ridden);
            }
            // The one before him he would lunge at, or the one he locked on.
            {
                const Candidate* at_{};
                float best = 0;
                Vec3 there{};
                for (const auto& c : candidates) {
                    Vec3 at{};
                    if (c.record == wish.who || !game_targets::enemy(c) || !game_targets::live(base, c) || !game_targets::up(base, c) ||
                        !game_targets::position(c, at) || length(at - feet) > guns::Lunge::reach + (c.record == riddenLock ? 3.f : 0.f))
                        continue;
                    const Vec3 chest = at + Vec3{0, c.size.height(1.2f), 0}, to = chest - wish.eyes;
                    const float far_ = length(to);
                    const float in = c.record == riddenLock ? 2.f : far_ > .1f ? dot(to / far_, wish.look) - .82f : 0.f;
                    if (in > best && !world.cityRaycast(wish.eyes, to / far_, std::max(.1f, far_ - .5f))) {
                        best = in;
                        at_ = &c;
                        there = chest;
                    }
                }
                if (wish.locks != locksSeen) {
                    locksSeen = wish.locks;
                    riddenLock = !riddenLock && at_ ? at_->record : 0;
                }
                if (riddenLock && (!at_ || at_->record != riddenLock))
                    riddenLock = 0;
                riddenAim = at_ ? at_->record : 0;
                seen.markAt = there;
                seen.marked = !at_ ? 0u : riddenLock ? 2u : 1u;
            }
            const Vec3 want = finite(wish.go) ? limited(Vec3{wish.go.x, 0, wish.go.z}, ride::run) : Vec3{};
            ridden.velocity += (want - ridden.velocity) * (1 - std::exp(-12 * dt));
            // His lunge: at the one marked, and the blow as he is there.
            kickFor = std::max(0.f, kickFor - dt);
            if (riddenLunge.at()) {
                Vec3 him{};
                const Candidate* c_{};
                for (const auto& c : candidates)
                    if (c.record == riddenLunge.at() && game_targets::live(base, c) && game_targets::position(c, him))
                        c_ = &c;
                bool lands{};
                const uint64_t whom = riddenLunge.at();
                const Vec3 goes = riddenLunge.update(dt, him - feet, c_ != nullptr, lands);
                if (riddenLunge.at())
                    ridden.velocity = goes;
                if (riddenLunge.kicks() && (riddenLunge.at() || lands) && c_ && length(him - feet) < 2.2f) {
                    kickFor = .28f;
                    kickAt = him + Vec3{0, c_->size.height(1.f), 0};
                }
                if (lands && hero && c_) {
                    const bool kick = riddenLunge.kicks();
                    native_bodies::Damage d;
                    d.victim = whom;
                    d.damager = hero;
                    d.point = him + Vec3{0, c_->size.height(kick ? 1.f : 1.3f), 0};
                    const Vec3 way{him.x - feet.x, 0, him.z - feet.z};
                    d.direction = length(way) > .1f ? normalized(way + Vec3{0, .15f, 0}) : Vec3{0, 0, 1};
                    d.normal = d.direction * -1.f;
                    d.amount = (kick ? 24.f : 14.f) + 12 * riddenLunge.hard();
                    d.type = kick ? 7 : 1;
                    d.knockback = kick ? 5 : 4;
                    d.knockbackAmount = kick ? knockAmount * .7f : 3.f;
                    if (kick)
                        d.impulse = knockImpulse * .7f;
                    if (native_bodies::damage(d)) {
                        ++riddenLanded;
                        ++riddenStruck;
                        riddenHostile = true;
                    }
                    ridden.velocity = {};
                    for (auto& f : riddenFists)
                        f.landed();
                }
            }
            Vec3 v = ridden.velocity;
            v.y = 0;
            ridden.grounded = guard(ridden, v, dt, world);
            steer(ridden, true, v);
            ridden.steering = true;
            seen.velocity = v;
            riddenGait.update(dt, feet, wish.facing, v);
        } else if (ridden.steering) {
            steer(ridden, false, {});
            ridden.steering = false;
        }
        // Those beside him land their blows on him, whatever the game makes of a
        // blow among its own (the player: "enemies attack you in this body, you
        // can die in it, no regeneration"). In the hero's name, so that it counts.
        static float hitWait{};
        hitWait -= dt;
        // His own fists, as the player throws them: whom one meets is hurt, and
        // from the first of them the others know him for no friend.
        for (unsigned i = 0; i < 2; ++i) {
            const float hard = riddenFists[i].update(dt, wish.hand[i], up && wish.tracked[i], feet);
            if (!(hard > 0) || !hero || riddenLunge.at())
                continue;
            bool met{};
            for (const auto& c : candidates) {
                Vec3 at{};
                if (c.record == wish.who || !game_targets::enemy(c) || !game_targets::live(base, c) || !game_targets::position(c, at) ||
                    length(at - feet) > 3 || !touchesBot(wish.hand[i], .16f, c, at, {}))
                    continue;
                riddenFists[i].landed();
                met = true;
                native_bodies::Damage d;
                d.victim = c.record;
                d.damager = hero;
                d.point = wish.hand[i];
                Vec3 way = at - feet;
                way.y = 0;
                d.direction = length(way) > .1f ? normalized(way) : Vec3{0, 0, 1};
                d.normal = d.direction * -1.f;
                d.amount = 7 + 13 * hard;
                d.type = 1;
                d.knockback = hard > .7f ? 4 : 2;
                d.knockbackAmount = 1 + 2 * hard;
                if (native_bodies::damage(d)) {
                    ++riddenStruck;
                    if (!riddenHostile)
                        note("takeover: he struck one of them, they are on him now");
                    riddenHostile = true;
                }
                break;
            }
            // Out of reach, but one is marked: he goes for him.
            if (!met && riddenAim && !(wish.longs[i] > 0))
                for (const auto& c : candidates) {
                    Vec3 at{};
                    if (c.record != riddenAim || !game_targets::position(c, at))
                        continue;
                    const float far_ = std::hypot(at.x - feet.x, at.z - feet.z);
                    const Vec3 out = wish.hand[i] - (feet + Vec3{0, 1.2f, 0}), to = at - feet;
                    if (far_ > guns::Lunge::from && far_ <= guns::Lunge::reach + .3f &&
                        out.x * to.x + out.z * to.z > 0) {
                        riddenLunge.go(riddenAim, hard);
                        riddenFists[i].landed();
                        ++riddenLunges;
                    }
                }
        }
        // His gun's shots: the first the line meets, and for a rocket all round it.
        if (wish.shots != shotsSeen) {
            shotsSeen = wish.shots;
            const auto& gun = guns::of(static_cast<guns::Kind>(wish.shotKind));
            const Vec3 way = length(wish.shotWay) > .5f ? normalized(wish.shotWay) : Vec3{0, 0, 1};
            float far_ = gun.reach;
            const auto wall = world.cityRaycast(wish.shotFrom, way, gun.reach);
            if (wall && finite(wall->point))
                far_ = length(wall->point - wish.shotFrom);
            const Candidate* him{};
            for (const auto& c : candidates) {
                Vec3 at{};
                if (c.record == wish.who || !(game_targets::enemy(c)) || !game_targets::live(base, c) || !game_targets::position(c, at))
                    continue;
                if (const float m = guns::meets(wish.shotFrom, way, at, c.size.height(1.8f)); m >= 0 && m < far_) {
                    far_ = m;
                    him = &c;
                }
            }
            shotTo = wish.shotFrom + way * far_;
            shotHit = him != nullptr;
            unsigned out{};
            for (const auto& c : candidates) {
                Vec3 at{};
                if (!hero || c.record == wish.who || !game_targets::enemy(c) || !game_targets::live(base, c) || !game_targets::position(c, at))
                    continue;
                const Vec3 chest = at + Vec3{0, c.size.height(1.1f), 0}, off = chest - shotTo;
                const float by = length(off);
                const bool blast = gun.blast > 0 && by < gun.blast;
                if (&c != him && !blast)
                    continue;
                native_bodies::Damage d;
                d.victim = c.record;
                d.damager = hero;
                d.point = blast ? chest : shotTo;
                d.direction = blast && by > .2f ? normalized(off + Vec3{0, .6f, 0}) : way;
                d.normal = d.direction * -1.f;
                d.amount = gun.damage * (blast ? 1 - .6f * by / gun.blast : 1.f);
                d.type = blast ? 7 : 1;
                d.knockback = blast ? 5 : gun.damage > 40 ? 4 : 1;
                d.knockbackAmount = blast ? knockAmount : 1.5f;
                if (blast)
                    d.impulse = knockImpulse;
                out += native_bodies::damage(d) != 0;
            }
            if (out && !riddenHostile)
                note("takeover: he shot one of them, they are on him now");
            riddenHostile = riddenHostile || out;
        }
        seen.shots = shotsSeen;
        seen.shotTo = shotTo;
        seen.shotHit = shotHit;
        seen.lunges = riddenLunges;
        seen.landed = riddenLanded;
        // His hands, and what they hold, go into nothing solid: walls, things and people.
        for (unsigned i = 0; i < 2; ++i) {
            if (!wish.tracked[i] || !finite(wish.hand[i]))
                continue;
            const Vec3 shoulder = feet + Vec3{0, his->size.height(1.35f), 0}, out = wish.hand[i] - shoulder;
            Vec3 back{};
            if (const float reach = length(out); reach > .1f && reach < 2) {
                const Vec3 way = out / reach;
                const auto hit = world.handRaycast(shoulder, way, reach + .05f);
                back = way * -guns::comesBack(hit ? length(hit->point - shoulder) - .05f : -1.f, reach);
            }
            const Vec3 hand = wish.hand[i] + back;
            const float tip = wish.longs[i];
            if (const Vec3 way = wish.points[i]; tip > 0 && length(way) > .5f) {
                const auto hit = world.handRaycast(hand, way, tip);
                float clear = hit ? length(hit->point - hand) : -1.f;
                for (float at = .1f; at <= tip && clear < 0; at += .1f)
                    for (const auto& c : candidates) {
                        Vec3 where{};
                        if (c.record != wish.who && c.kind == Kind::bot && game_targets::position(c, where) && length(where - feet) < 3 &&
                            touchesBot(hand + way * at, .04f, c, where, {})) {
                            clear = std::max(0.f, at - .1f);
                            break;
                        }
                    }
                back = back + way * -guns::comesBack(clear, tip);
            }
            seen.push[i] = limited(back, 1.f);
        }
        {
            unsigned n{};
            for (const auto& c : candidates) {
                Vec3 at{};
                if (n < std::size(seen.around) && c.record != wish.who && c.kind == Kind::bot && game_targets::enemy(c) &&
                    game_targets::position(c, at) && length(at - feet) < 25)
                    seen.around[n++] = c.record;
            }
        }
        seen.hostile = riddenHostile;
        seen.struck = riddenStruck;
        if (up && hitWait <= 0 && hero && riddenMost > 0 && riddenHostile) {
            const Candidate* near_{};
            float best = 2.1f;
            for (const auto& c : candidates) {
                Vec3 at{};
                if (c.record == wish.who || !game_targets::enemy(c) || !game_targets::live(base, c) || !game_targets::up(base, c) ||
                    !game_targets::fighting(base, c) || !game_targets::position(c, at) || length(at - feet) > best)
                    continue;
                best = length(at - feet);
                near_ = &c;
            }
            hitWait = near_ ? 1.9f : .25f;
            Vec3 from{};
            if (near_ && beside && game_targets::position(*near_, from)) {
                native_bodies::Damage d;
                d.victim = wish.who;
                d.damager = hero;
                d.point = feet + Vec3{0, his->size.height(1.2f), 0};
                const Vec3 way = feet - from;
                d.direction = length(way) > .1f ? normalized(way) : Vec3{0, 0, 1};
                d.normal = d.direction * -1.f;
                d.amount = riddenMost * .09f;
                d.type = 1;
                d.knockback = 1;
                d.knockbackAmount = 1;
                native_bodies::damage(d);
            }
            beside = near_ != nullptr;
        }
        riddenHold.record = wish.who;
        riddenHold.stiff = up;
        riddenHold.ridden = 1;
        riddenHold.facing = wish.facing;
        for (unsigned i = 0; i < 2 && up; ++i)
            if (wish.tracked[i] && finite(wish.hand[i])) {
                riddenHold.limb[i] = i ? limbs::rightArm : limbs::leftArm;
                riddenHold.at[i] = wish.hand[i];
            }
        if (up) {
            // His feet step; and a kick is his right leg's, out at the one he is at.
            riddenHold.feet = 1;
            for (int i = 0; i < 2; ++i)
                riddenHold.foot[i] = riddenGait.foot(i) + Vec3{0, .09f, 0};
            if (kickFor > 0) {
                riddenHold.limb[1] = limbs::rightLeg;
                riddenHold.at[1] = kickAt;
            }
        }
        seen.who = wish.who;
        seen.feet = feet;
        seen.health = riddenMost > 0 && known ? std::clamp(left / riddenMost, 0.f, 1.f) : 1.f;
        seen.hurt = riddenHurt;
    }
    if (!wish.who) {
        // Whose weapons are about.
        unsigned n{};
        for (const auto& c : candidates) {
            Vec3 at{};
            if (n < std::size(seen.around) && c.kind == Kind::bot && game_targets::enemy(c) && game_targets::position(c, at) &&
                length(at - heroBody.position) < 25)
                seen.around[n++] = c.record;
        }
        seen.feet = heroBody.position - Vec3{0, 1, 0};
    }
    AcquireSRWLockExclusive(&allyLock);
    seen.defends = allyData.aloneOn;
    std::copy_n(thingSeen, 2, seen.thing);
    std::copy_n(thingWhere, 2, seen.thingAt);
    std::copy_n(thingComes, 2, seen.thingComes);
    std::copy_n(dotsAt, std::size(dotsAt), seen.dots);
    seen.dotCount = dotCount;
    allyData.ridden = seen;
    ReleaseSRWLockExclusive(&allyLock);
}
// Miles's lightning and the symbiote (powers.hpp).
namespace {
powers::Source source;
powers::Strand strands[powers::mostStrands];
uint64_t strongHealth{}, strongHealthOf{};
float strongLeft = -1;
unsigned strandNext{};
unsigned strandOf(Vec3 from, Vec3 to, uint32_t kind, float seconds) {
    const unsigned at = strandNext++ % powers::mostStrands;
    strands[at] = {from, to, kind, seconds};
    return at;
}
// Lightning through him: the game's own electric damage, which stuns him.
void shock(uint64_t victim, Vec3 at, Vec3 way, float amount, bool fly) {
    native_bodies::Damage d;
    d.victim = victim;
    d.damager = hero;
    d.point = at;
    d.direction = length(way) > .1f ? normalized(way) : Vec3{0, 0, 1};
    d.normal = d.direction * -1.f;
    d.amount = amount;
    d.type = 11; // kElectric
    d.knockback = fly ? 5 : 2;
    d.knockbackAmount = fly ? knockAmount : 2.f;
    if (fly)
        d.impulse = knockImpulse;
    d.statusType = 11;
    d.statusAmount = 100;
    d.statusDuration = 3;
    native_bodies::damage(d);
}
unsigned marksOf(powers::Mark (&marks)[32], const Candidate* (&who)[32]) {
    unsigned n{};
    for (const auto& c : candidates) {
        Vec3 at{};
        if (n < 32 && game_targets::enemy(c) && game_targets::live(base, c) && game_targets::fighting(base, c) &&
            game_targets::position(c, at) && length(at - heroBody.position) < 40) {
            who[n] = &c;
            marks[n++] = {c.record, at + Vec3{0, c.size.height(1.2f), 0}};
        }
    }
    return n;
}
// Black Cat's grenades (black_cat.hpp), and the end of a finisher of hers that the
// game's own blow did not come of.
void stepCat(float dt, bool she, const WorldQueries& world) {
    using namespace black_cat;
    static uint32_t thrown{}, finishes{}, bursts{}, bounces{}, hits{};
    static Thrown fly[2];
    static struct {
        Vec3 at{};
        float left{}, next{};
        Item item{};
    } out[4];
    static struct {
        uint64_t who{};
        float in{};
    } end;
    AcquireSRWLockShared(&allyLock);
    const auto throws = allyData.catThrows, ended = allyData.catFinishes;
    const auto item = static_cast<Item>(allyData.catItem);
    const Vec3 from = allyData.catFrom, goes = allyData.catGoes;
    const auto victim = allyData.catVictim;
    ReleaseSRWLockShared(&allyLock);
    if (throws != thrown) {
        thrown = throws;
        auto& f = fly[0].on() ? fly[1] : fly[0];
        if (she && finite(from) && item != Item::none) {
            f.begin(item, from, goes);
            note(item == Item::flash ? "cat: a flashbang thrown" : "cat: smoke thrown");
        }
    }
    if (ended != finishes) {
        finishes = ended;
        const float over = black_cat::takedowns[ended & 1u].at[2];
        end = {victim, over * .65f};
        // Where she does it: at arm's length on the player's side, facing him.
        for (const auto& c : candidates) {
            Vec3 at{};
            if (c.record != victim || !game_targets::live(base, c) || !game_targets::position(c, at) || !finite(at))
                continue;
            Vec3 way = at - heroBody.position;
            way.y = 0;
            way = length(way) > .1f ? normalized(way) : Vec3{0, 0, 1};
            AcquireSRWLockExclusive(&allyLock);
            allyData.catStandAt = at - way * 1.f;
            allyData.catStandLook = way;
            ++allyData.catStands;
            ReleaseSRWLockExclusive(&allyLock);
            break;
        }
    }
    const auto stun = [&](uint64_t id, Vec3 at, Vec3 way, bool first) {
        native_bodies::Damage d;
        d.victim = id;
        d.damager = hero;
        d.point = at;
        way.y = 0;
        d.direction = length(way) > .1f ? normalized(way) : Vec3{0, 0, 1};
        d.normal = d.direction * -1.f;
        d.amount = first ? 4.f : .1f;
        d.type = first ? 26 : 1; // kConcussive, and his stagger again
        d.knockback = 2;
        d.knockbackAmount = 1.5f;
        if (first) {
            d.statusType = 28; // kDisorient
            d.statusAmount = 100;
            d.statusDuration = flashSeconds;
        }
        native_bodies::damage(d);
        ++hits;
    };
    std::vector<Foe> foes;
    if (fly[0].on() || fly[1].on())
        for (const auto& c : candidates) {
            Vec3 at{};
            if (game_targets::enemy(c) && game_targets::live(base, c) && game_targets::position(c, at) && finite(at))
                foes.push_back({at, c.size.height(1.8f), .35f});
        }
    Vec3 burstAt{};
    uint32_t burst{};
    for (auto& f : fly) {
        const auto before = f.bounces();
        if (f.update(dt, world, foes)) {
            burst = static_cast<uint32_t>(f.item());
            burstAt = f.at();
            ++bursts;
            auto* spot = std::min_element(std::begin(out), std::end(out), [](const auto& a, const auto& b) { return a.left < b.left; });
            *spot = {f.at(), f.item() == Item::flash ? flashSeconds : smokeSeconds, 0, f.item()};
            note(f.item() == Item::flash ? "cat: the flashbang goes off" : "cat: the smoke goes off");
            f.end();
        }
        bounces += f.bounces() - before;
    }
    // Whoever saw it is stunned a while; and in the smoke they cough, and she is out
    // of sight in it.
    bool hidden{};
    for (auto& o : out) {
        if (o.left <= 0)
            continue;
        const bool flash = o.item == Item::flash, first = o.next == 0 && o.left > (flash ? flashSeconds : smokeSeconds) - .01f;
        o.left -= dt;
        hidden = hidden || (!flash && length(heroBody.position - o.at) < smokeReach) || flash;
        if ((o.next -= dt) > 0)
            continue;
        o.next = flash ? 1.1f : 1.7f;
        powers::Mark marks[32];
        const Candidate* who[32]{};
        const unsigned n = marksOf(marks, who);
        for (unsigned k = 0; k < n; ++k) {
            const Vec3 to = marks[k].chest - o.at;
            const float far_ = length(to);
            if (far_ > (flash ? flashReach : smokeReach) || brute(*who[k]) || !game_targets::up(base, *who[k]))
                continue;
            if (flash && far_ > .8f && world.cityRaycast(o.at + Vec3{0, .3f, 0}, normalized(to - Vec3{0, .3f, 0}), far_ - .5f))
                continue;
            stun(marks[k].id, marks[k].chest, to, first && flash);
        }
    }
    if (end.who && (end.in -= dt) <= 0) {
        for (const auto& c : candidates) {
            Vec3 at{};
            float left{};
            if (c.record != end.who || !game_targets::enemy(c) || !game_targets::live(base, c) || !game_targets::position(c, at) ||
                !game_targets::health(c, left) || !(left > 0))
                continue;
            native_bodies::Damage d;
            d.victim = c.record;
            d.damager = hero;
            d.point = at + Vec3{0, 1, 0};
            const Vec3 way = at - heroBody.position;
            d.direction = length(way) > .1f ? normalized(way) : Vec3{0, 0, 1};
            d.normal = d.direction * -1.f;
            d.amount = left + 10;
            d.type = 7;
            d.knockback = 5;
            d.knockbackAmount = knockAmount;
            native_bodies::damage(d);
            note("cat: her finisher ends him");
        }
        end = {};
    }
    const auto& seen = fly[0].on() ? fly[0] : fly[1];
    AcquireSRWLockExclusive(&allyLock);
    allyData.catFlies = static_cast<uint32_t>(seen.on() ? seen.item() : Item::none);
    allyData.catAt = seen.at();
    allyData.catBounces = bounces;
    allyData.catHidden = she && hidden;
    allyData.catHits = hits;
    if (burst) {
        allyData.catBursts = bursts;
        allyData.catBurst = burst;
        allyData.catBurstAt = burstAt;
    }
    ReleaseSRWLockExclusive(&allyLock);
}
// The Iron Spider's arms at whoever fights him close by (powers::ArmsFight).
void stepArms(float dt, bool out, const WorldQueries& world) {
    static powers::ArmsFight fight;
    if (!out) {
        fight.update(dt, false, 0, true);
        return;
    }
    powers::Mark marks[32];
    const Candidate* who[32]{};
    const unsigned n = marksOf(marks, who);
    // The nearest first, those a wall is before left out.
    unsigned near_[32]{}, count{};
    for (unsigned k = 0; k < n; ++k) {
        const Vec3 to = marks[k].chest - heroBody.position;
        const float away = length(to);
        if (away < powers::ArmsFight::reach && (away < .8f || !world.cityRaycast(heroBody.position, to / away, away - .5f)))
            near_[count++] = k;
    }
    std::sort(near_, near_ + count, [&](unsigned a, unsigned b) {
        return length(marks[a].chest - heroBody.position) < length(marks[b].chest - heroBody.position);
    });
    const auto does = fight.update(dt, true, count, heroBody.grounded);
    if (does.land) {
        const bool heavy = does.move >= powers::ArmsFight::heavy;
        for (unsigned k = 0; k < std::min(count, heavy ? 4u : 2u); ++k) {
            const auto& m = marks[near_[k]];
            const Vec3 away = m.chest - heroBody.position, across{away.x, 0, away.z};
            const bool big = brute(*who[near_[k]]);
            native_bodies::Damage d;
            d.victim = m.id;
            d.damager = hero;
            d.point = m.chest;
            d.direction = normalized((length(across) > .1f ? normalized(across) : Vec3{0, 0, 1}) + Vec3{0, heavy ? .4f : .1f, 0});
            d.normal = d.direction * -1.f;
            d.amount = heavy ? 24.f : 12.f;
            d.type = 7;
            d.knockback = heavy ? (big ? 4 : 5) : 2;
            d.knockbackAmount = heavy ? knockAmount : 2.f;
            if (heavy && !big)
                d.impulse = knockImpulse;
            native_bodies::damage(d);
        }
    }
    if (does.swing) {
        AcquireSRWLockExclusive(&allyLock);
        ++allyData.armSwings;
        allyData.armMove = fight.move();
        ReleaseSRWLockExclusive(&allyLock);
    }
}
} // namespace
bool game_grab::powers(float dt, const Input& in, const bool (&free)[2], const WorldQueries& world) {
    using namespace spidy::powers;
    if (!offered || !(dt > 0) || !finite(heroBody.position))
        return false;
    AcquireSRWLockShared(&allyLock);
    const auto form = static_cast<Form>(allyData.form);
    const auto chosen = form == Form::spider || form == Form::cat ? Power::webs : static_cast<Power>(allyData.power);
    const auto covers = allyData.covers;
    const bool arms = allyData.arms != 0;
    ReleaseSRWLockShared(&allyLock);
    stepArms(dt, arms, world);
    // Miles's camouflage, by the four buttons.
    static uint32_t covered{};
    if (covers != covered) {
        covered = covers;
        if (form == Form::miles) {
            source.cover();
            note(source.cloaked() ? "miles: camouflage on" : "miles: camouflage off");
        }
    }
    // Miles's electric web rests after each (powers::chainRest); its trigger shoots
    // webs meanwhile, but not on the press that sent it.
    static float chainLeft{};
    static bool chainHeld{};
    chainLeft = std::max(0.f, chainLeft - dt);
    chainHeld = chainHeld && (in.hands[0].trigger > .2f || in.hands[1].trigger > .2f);
    const bool chainRests = chosen == Power::chain && chainLeft > 0;
    const auto power = chainRests ? Power::webs : source.ready(chosen);
    stepCat(dt, form == Form::cat, world);
    symbioteOn = form == Form::symbiote;
    game_guard::nobodyHolds(form == Form::symbiote);
    game_focus::keepFull(form == Form::symbiote ? hero : 0);
    for (auto& s : strands)
        s.left = std::max(0.f, s.left - dt);
    // The black suit: a blow at him takes half of what it would.
    if (form == Form::symbiote && hero) {
        if (strongHealthOf != hero) {
            strongHealthOf = hero;
            strongHealth = game_targets::healthOf(base, hero);
            strongLeft = -1;
        }
        float now{}, most{};
        if (strongHealth && read(strongHealth + 0x88, &now, 4) && read(strongHealth + 0x80, &most, 4) &&
            std::isfinite(now) && most > 0) {
            if (strongLeft > now + .01f && now > 0 &&
                game_targets::setHealth(strongHealth, now + (strongLeft - now) * .5f, most))
                now += (strongLeft - now) * .5f;
            strongLeft = now;
        }
    } else {
        strongHealthOf = 0;
    }
    float trigger[2]{};
    for (int i = 0; i < 2; ++i)
        trigger[i] = in.hands[i].tracked ? in.hands[i].trigger : 0.f;
    // With the tendrils out the triggers are the web shooters' as ever.
    auto fire = source.update(dt, power == Power::tendrils ? Power::webs : power, trigger, free);
    // The black suit's slam: both fists brought down (powers::FistSlam).
    static uint32_t slamsDone{};
    if (const auto asked = slamsAsked.load(); asked != slamsDone) {
        slamsDone = asked;
        if (form == Form::symbiote)
            fire.power = Power::slam;
    }
    uint32_t burst{}, struckNow{};
    Vec3 burstAt{}, burstWay{};
    if (fire.hand >= 0) {
        const auto& hand = in.hands[fire.hand];
        const Vec3 from = hand.aim.position, way = hand.aim.orientation.rotate({0, 0, -1});
        Mark marks[32];
        const Candidate* who[32]{};
        const unsigned n = marksOf(marks, who);
        unsigned hit[8]{};
        const auto seen = [&](unsigned k) {
            const Vec3 to = marks[k].chest - from;
            const float far_ = length(to);
            return far_ < .8f || !world.cityRaycast(from, to / far_, far_ - .5f);
        };
        if (fire.power == Power::blast) {
            const unsigned most = reached(from, way, 10, .82f, marks, n, hit, 6);
            for (unsigned k = 0; k < most; ++k) {
                if (!seen(hit[k]))
                    continue;
                shock(marks[hit[k]].id, marks[hit[k]].chest, way + Vec3{0, .25f, 0}, 24, !brute(*who[hit[k]]));
                strandOf(from, marks[hit[k]].chest, 1, .35f);
                ++struckNow;
            }
            for (int k = 0; k < 2; ++k)
                strandOf(from, from + way * (4.f + 2 * k) + Vec3{0, k * .4f - .2f, 0}, 1, .25f);
            burst = 1;
            burstAt = from + way * .4f;
            burstWay = way;
            note("miles: lightning blast");
        } else if (fire.power == Power::chain) {
            chainLeft = chainRest;
            chainHeld = true;
            unsigned first[1]{};
            if (reached(from, way, 28, .93f, marks, n, first, 1) && seen(first[0])) {
                // To him, webbed as well, and on from him to those near.
                Vec3 last = from;
                const Vec3 centre = marks[first[0]].chest;
                const unsigned most = reached(centre, {0, 1, 0}, 7, -1, marks, n, hit, 4);
                for (unsigned k = 0; k < most; ++k) {
                    const auto& m = marks[hit[k]];
                    shock(m.id, m.chest, m.chest - last, 12, false);
                    native_bodies::Damage d;
                    d.victim = m.id;
                    d.damager = hero;
                    d.point = m.chest;
                    d.direction = normalized(m.chest - last);
                    d.normal = d.direction * -1.f;
                    d.amount = 2;
                    d.type = 20;
                    d.knockback = 1;
                    d.knockbackAmount = 1;
                    d.statusType = 19;
                    d.statusAmount = 18;
                    native_bodies::damage(d);
                    strandOf(last, m.chest, 1, .5f);
                    last = m.chest;
                    ++struckNow;
                }
            } else {
                strandOf(from, from + way * 14, 1, .25f);
            }
            note("miles: lightning web");
        } else if (fire.power == Power::slam) {
            const unsigned most = reached(heroBody.position, way, 8, -1, marks, n, hit, 8);
            for (unsigned k = 0; k < most; ++k) {
                const Vec3 out = marks[hit[k]].chest - heroBody.position;
                const Vec3 across{out.x, 0, out.z};
                native_bodies::Damage d;
                d.victim = marks[hit[k]].id;
                d.damager = hero;
                d.point = marks[hit[k]].chest;
                d.direction = normalized((length(across) > .1f ? normalized(across) : Vec3{0, 0, 1}) + Vec3{0, .5f, 0});
                d.normal = d.direction * -1.f;
                d.amount = 30;
                d.type = 7;
                d.knockback = brute(*who[hit[k]]) ? 4 : 5;
                d.knockbackAmount = knockAmount;
                d.impulse = knockImpulse;
                native_bodies::damage(d);
                ++struckNow;
            }
            note("symbiote: slam");
        } else if (fire.power == Power::cloak) {
            note(source.cloaked() ? "miles: camouflage on" : "miles: camouflage off");
        }
        if (fire.power != Power::cloak)
            source.uncover();
    }
    AcquireSRWLockExclusive(&allyLock);
    allyData.energy = source.left();
    allyData.chainLeft = form == Form::miles ? chainLeft : 0;
    allyData.charge[0] = source.charge(0);
    allyData.charge[1] = source.charge(1);
    allyData.cloaked = source.cloaked();
    allyData.strandCount = 0;
    for (const auto& s : strands)
        if (s.left > 0)
            allyData.strands[allyData.strandCount++] = s;
    allyData.powerBlows += struckNow;
    if (fire.power == Power::blast || fire.power == Power::chain) {
        ++allyData.casts;
        allyData.castKind = static_cast<uint32_t>(fire.power);
    }
    if (burst) {
        ++allyData.bursts;
        allyData.burstAt = burstAt;
        allyData.burstWay = burstWay;
    }
    ReleaseSRWLockExclusive(&allyLock);
    return (power != Power::webs && power != Power::tendrils) || chainHeld;
}
Input game_grab::tendrils(float dt, const Input& in, const WorldQueries& world) {
    static float out{};
    AcquireSRWLockShared(&allyLock);
    const bool on = allyData.form == static_cast<uint32_t>(powers::Form::symbiote) &&
                    allyData.power == static_cast<uint32_t>(powers::Power::tendrils);
    ReleaseSRWLockShared(&allyLock);
    dt = std::isfinite(dt) ? std::clamp(dt, 0.f, .1f) : 0.f;
    out = std::clamp(out + (on ? dt : -dt) * 4, 0.f, 1.f);
    if (tendrilsOut.exchange(on) != on)
        note(on ? "symbiote: tendrils out" : "symbiote: tendrils gone");
    Input r = in;
    float beyond[2]{};
    if (out > 0)
        for (int i = 0; i < 2; ++i) {
            auto& h = r.hands[i];
            if (!h.tracked || !finite(h.aim.position) || !finite(h.gripRelativeToHead))
                continue;
            Vec3 more = powers::tendrilBeyond(trackingTurn(in).rotate(h.gripRelativeToHead), out);
            const float d = length(more);
            if (!(d > .01f))
                continue;
            const Vec3 way = more / d;
            if (const auto wall = world.cityRaycast(h.aim.position, way, d + .15f); wall && finite(wall->point))
                more = way * std::clamp(length(wall->point - h.aim.position) - .15f, 0.f, d);
            beyond[i] = length(more);
            h.beyond = more;
            h.aim.position += more;
            h.palm.position += more;
        }
    AcquireSRWLockExclusive(&allyLock);
    allyData.tendril[0] = beyond[0];
    allyData.tendril[1] = beyond[1];
    ReleaseSRWLockExclusive(&allyLock);
    return r;
}
// The web shooter's aim from the tendrils' ends.
Input game_grab::fromTendrils(const Input& in) {
    Input r = in;
    AcquireSRWLockShared(&allyLock);
    const float beyond[2]{allyData.tendril[0], allyData.tendril[1]};
    ReleaseSRWLockShared(&allyLock);
    for (int i = 0; i < 2; ++i) {
        const Vec3 arm = trackingTurn(in).rotate(in.hands[i].gripRelativeToHead) - powers::tendrilRoot;
        if (tendrilsOut.load() && beyond[i] > .02f && in.hands[i].tracked && finite(arm) && length(arm) > .05f)
            r.hands[i].aim.position += normalized(arm) * beyond[i];
    }
    return r;
}
void game_grab::say(const char* text) {
    note(text);
}
bool game_grab::symbiote() {
    return symbioteOn.load();
}
game_grab::Boost game_grab::landing(int hand, uint64_t target, Vec3 point, float strength) {
    Boost out;
    source.uncover();
    if (symbioteOn.load()) {
        // The black suit: all but the lightest sends him flying, and feeds it.
        out.times = tendrilsOut.load() ? 2.8f : 1.9f;
        out.fly = strength > .2f;
        float now{}, most{};
        if (strongHealth && read(strongHealth + 0x88, &now, 4) && read(strongHealth + 0x80, &most, 4) && now > 0 && most > 0) {
            now = std::min(most, now + most * .02f);
            game_targets::setHealth(strongHealth, now, most);
            strongLeft = now;
        }
    } else if (source.spend(hand)) {
        out.times = 1.5f;
        out.fly = out.electric = true;
        // Through him to whoever stands near.
        spidy::powers::Mark marks[32];
        const Candidate* who[32]{};
        const unsigned n = marksOf(marks, who);
        unsigned hit[3]{};
        const unsigned most = spidy::powers::reached(point, {0, 1, 0}, 4.5f, -1, marks, n, hit, 3);
        for (unsigned k = 0; k < most; ++k) {
            if (marks[hit[k]].id != target)
                shock(marks[hit[k]].id, marks[hit[k]].chest, marks[hit[k]].chest - point, 14, false);
            strandOf(point, marks[hit[k]].chest, 1, .4f);
        }
        note("miles: lightning fist");
    }
    return out;
}
bool game_grab::takeKnock(Vec3& velocity) {
    AcquireSRWLockExclusive(&knockLock);
    const bool set = knockSet;
    velocity = knockAt;
    knockSet = false;
    ReleaseSRWLockExclusive(&knockLock);
    return set;
}
bool game_grab::alone(Vec3& velocity) {
    AcquireSRWLockShared(&aloneLock);
    const bool goes = aloneMs && GetTickCount64() - aloneMs < 120;
    velocity = aloneGoes;
    ReleaseSRWLockShared(&aloneLock);
    return goes;
}
bool game_grab::fenced() {
    return fencedNow.load();
}
bool game_grab::training() {
    return trainingNow.load();
}
void game_grab::knocked(uint32_t phase, float impact, bool recovered) {
    AcquireSRWLockExclusive(&knockLock);
    knockedNow = phase != 0;
    ReleaseSRWLockExclusive(&knockLock);
    AcquireSRWLockExclusive(&allyLock);
    allyData.launches += phase == 1 && allyData.knocked != 1;
    allyData.knocked = phase;
    allyData.recovered += recovered;
    if (impact > 0) {
        ++allyData.impacts;
        allyData.impact = impact;
    }
    ReleaseSRWLockExclusive(&allyLock);
}
void game_grab::overhead(bool hangs, Vec3 look, Vec3 anchor) {
    overheadOn = hangs;
    overheadLook = look;
    overheadAnchor = anchor;
}
void game_grab::note(const char* text) {
    if (limbCalls.note)
        limbCalls.note(text);
}
float game_grab::pace() {
    if (GetTickCount64() - paceAt.load() > 200)
        return 1;
    AcquireSRWLockShared(&allyLock);
    const float share = allyData.pace;
    ReleaseSRWLockShared(&allyLock);
    return share >= .3f && share <= 1 ? share : 1.f;
}
extern "C" __declspec(dllexport) DWORD WINAPI SpidyAllies(void* inout) {
    auto* e = static_cast<allies::Exchange*>(inout);
    if (!e || e->bytes != sizeof(*e))
        return 2201;
    AcquireSRWLockExclusive(&allyLock);
    allyData.wanted = e->wanted;
    allyData.ring = e->ring;
    allyData.aroundFight = e->aroundFight;
    allyData.calls = e->calls;
    allyData.callAt = e->callAt;
    allyData.heading = e->heading;
    allyData.pace = e->pace;
    std::copy(std::begin(e->rivals), std::end(e->rivals), std::begin(allyData.rivals));
    allyData.mirror = e->mirror;
    balanceWanted = e->balance != 0;
    allyData.level = e->level;
    allyData.fenced = e->fenced;
    allyData.delay = e->delay;
    allyData.pulls = e->pulls;
    slamsAsked = e->slams;
    allyData.ride = e->ride;
    std::copy(std::begin(e->asks), std::end(e->asks), std::begin(allyData.asks));
    allyData.askCount = std::min<uint32_t>(e->askCount, guests::askMost);
    allyData.askNumber = e->askNumber;
    allyData.form = e->form;
    allyData.power = e->power;
    allyData.covers = e->covers;
    allyData.arms = e->arms;
    allyData.catThrows = e->catThrows;
    allyData.catItem = e->catItem;
    allyData.catFinishes = e->catFinishes;
    allyData.catFrom = e->catFrom;
    allyData.catGoes = e->catGoes;
    allyData.catVictim = e->catVictim;
    paceAt = GetTickCount64();
    *e = allyData;
    ReleaseSRWLockExclusive(&allyLock);
    return 0;
}
// Whatever moves in the game, pulled to a hand (the player, December 23: "a pull
// mechanic to pick up weapons and objects like bonelab"; "if there is a movable
// object in the game there is a grab ui and a way to grab it"). By the same law
// as what is held (TargetCommand), so the prop's own physics carries it.
struct Thing {
    uint64_t id{};
    Vec3 was{}, velocity{};
    bool known{}, there{};
} things[2];
void stepThings(float dt, const WorldQueries& world) {
    AcquireSRWLockShared(&allyLock);
    const auto wish = allyData.ride;
    ReleaseSRWLockShared(&allyLock);
    uint64_t seen[2]{};
    Vec3 at_[2]{};
    uint32_t comes[2]{};
    for (unsigned i = 0; i < 2; ++i) {
        auto& h = things[i];
        const Vec3 palm = wish.palm[i];
        const bool free_ = wish.reaches[i] && finite(palm) && finite(wish.reach[i]) && length(wish.reach[i]) > .5f &&
                           core.grabs()[i].phase == GrabPhase::None;
        if (h.known && finite(palm))
            h.velocity += (limited((palm - h.was) * (1 / dt), 12) - h.velocity) * (1 - std::exp(-25 * dt));
        else
            h.velocity = {};
        h.known = finite(palm) && wish.reaches[i];
        h.was = palm;
        const Vec3 way = length(wish.reach[i]) > .5f ? normalized(wish.reach[i]) : Vec3{0, 0, 1};
        if (h.id) {
            const auto t = targets.find(h.id);
            const Vec3 miss = t ? palm + way * .06f - t->position : Vec3{};
            if (!t || !free_ || !wish.pulls[i] || length(miss) > 16) {
                if (t && wish.pulls[i] != 2 && std::none_of(commands.begin(), commands.end(), [&](const TargetCommand& c) { return c.id == h.id; })) {
                    TargetCommand let{h.id, TargetKind::Object, TargetCommand::Mode::Launch, true};
                    let.velocity = limited(h.velocity * 1.3f, 20);
                    commands.push_back(let);
                }
                h.id = 0;
                h.there = false;
                continue;
            }
            const float far_ = length(miss), heavy = std::max(0.f, t->weight - 3) / 18.f;
            h.there = h.there || far_ < .22f;
            TargetCommand c{h.id, TargetKind::Object, TargetCommand::Mode::Follow};
            const float take = (h.there ? 45.f : 9.f) / (1 + heavy);
            c.velocity = h.velocity + limited(miss * take, h.there ? 25.f : 13.f) + Vec3{0, core.config().gravity * dt, 0};
            c.maxAcceleration = 500 / (1 + heavy) + core.config().gravity;
            c.byHand = true;
            c.spins = true;
            c.spinAcceleration = h.there ? 60.f : 12.f;
            std::erase_if(commands, [&](const TargetCommand& o) { return o.id == h.id; });
            commands.push_back(c);
            seen[i] = h.id;
            at_[i] = t->position;
            comes[i] = h.there ? 2 : 1;
            continue;
        }
        if (!free_)
            continue;
        const Candidate* best{};
        float good = 0;
        Vec3 where{};
        for (const auto& c : candidates) {
            if (c.kind != Kind::throwable || !c.physics || (c.traits & (game_targets::vehicle | game_targets::neutral)) ||
                things[1 - i].id == c.record)
                continue;
            Vec3 p{};
            const auto* t = track(c.record);
            if (t && t->gone)
                continue;
            if (t && t->seen)
                p = t->position;
            else if (game_targets::position(c, p))
                p.y += c.traits & game_targets::loose ? .06f : shape(c).lift * .5f;
            else
                continue;
            if (const float g = wish.pulls[i] == 1 && wish.wants[i] ? (c.record == wish.wants[i] ? 3.f : 0.f) : guns::pointed(palm, way, p); g > good) {
                good = g;
                best = &c;
                where = p;
            }
        }
        if (!best || !game_targets::live(base, *best) || std::any_of(core.grabs().begin(), core.grabs().end(), [&](const Grab& g) {
                return g.phase != GrabPhase::None && g.target == best->record;
            }))
            continue;
        const Vec3 to = where - palm;
        const float far_ = length(to);
        if (good < 3 && far_ > .8f && world.cityRaycast(palm, to / far_, far_ - .6f))
            continue;
        uint64_t entity{};
        read(best->record, &entity, sizeof(entity));
        if (entity && native_bodies::weightOf(entity) > 150)
            continue;
        seen[i] = best->record;
        at_[i] = where;
        if (wish.pulls[i] == 1 && targets.find(best->record)) {
            h.id = best->record;
            h.there = false;
            static unsigned told{};
            if (told++ < 6)
                note("hands: something is pulled to the hand");
        }
    }
    // All that move near by, for the dots that tell of them; now and then is enough.
    static float next{};
    if ((next -= dt) <= 0) {
        next = .1f;
        dotCount = 0;
        const Vec3 about = wish.reaches[0] || wish.reaches[1] ? (wish.reaches[0] ? wish.palm[0] : wish.palm[1]) : Vec3{NAN, 0, 0};
        if (finite(about))
            for (const auto& c : candidates) {
                Vec3 p{};
                const auto* t = track(c.record);
                if (c.kind != Kind::throwable || !c.physics || (c.traits & (game_targets::vehicle | game_targets::neutral)) || (t && t->gone) ||
                    dotCount >= std::size(dotsAt))
                    continue;
                if (t && t->seen)
                    p = t->position;
                else if (game_targets::position(c, p))
                    p.y += c.traits & game_targets::loose ? .06f : shape(c).lift * .5f;
                else
                    continue;
                const Vec3 to = p - about;
                if (const float far_ = length(to); far_ < 4.5f && far_ > .1f && game_targets::live(base, c) &&
                                                   !(far_ > .8f && world.cityRaycast(about, to / far_, far_ - .6f)))
                    dotsAt[dotCount++] = p;
            }
    }
    AcquireSRWLockExclusive(&allyLock);
    for (unsigned i = 0; i < 2; ++i) {
        thingSeen[i] = allyData.ridden.thing[i] = seen[i];
        thingWhere[i] = allyData.ridden.thingAt[i] = at_[i];
        thingComes[i] = allyData.ridden.thingComes[i] = comes[i];
    }
    ReleaseSRWLockExclusive(&allyLock);
}
void game_grab::step(float dt, const WorldQueries& world, uint64_t player) {
    if (!offered || !std::isfinite(dt) || dt <= 0 || dt > .05f)
        return;
    hero = player;
    observe(dt);
    stepAllies(dt, world);
    stepRide(dt, world);
    stepAlone(dt, world);
    stepRivals(dt, world);
    stepOverhead(dt, world);
    watchNeighbours(dt);
    commands.clear();
    core.step(dt, world, targets, commands);
    keepTurned(dt);
    stepThings(dt, world);
    for (unsigned i = 0; i < 2; ++i) {
        const auto& g = core.grabs()[i];
        if (g.phase != GrabPhase::None && g.kind == TargetKind::Character)
            lately[i] = {g.target, 0};
        else
            lately[i].since += dt;
    }
    count(counted);
    counted = 0;
    const Vec3 gravity{0, -core.config().gravity, 0};
    // The ties: a target knocked out is the game's again; the fight goes on
    // while an enemy who is not tied is in it near the player. Only while
    // there are ties or finishing blows to see to (and once after, to stop
    // watching their states): without them nothing here runs.
    if (!ties.ties().empty() || !finishing.empty() || statesWatched) {
        std::vector<uint64_t> taken, down, stuck;
        for (const auto& g : core.grabs())
            if (g.phase != GrabPhase::None)
                taken.push_back(g.target);
        for (const auto& tie : ties.ties()) {
            auto* t = track(tie.target);
            if (!t)
                continue;
            // Stuck by the game in his cocoon: done. Down otherwise: the tie
            // webs him on (hold) until the game sticks him, or lets go once
            // he stays down (knocked out).
            if (game_targets::wallStuck(base, t->who))
                stuck.push_back(tie.target);
            else if (!game_targets::up(base, t->who) && t->tieContact >= tieDownSeconds)
                down.push_back(tie.target);
        }
        // The state log (native_bodies.hpp): what the game asks for tied
        // bots, and what the tie knew as the game stuck one.
        for (const auto record : stuck)
            if (const auto* t = track(record))
                for (const auto& tie : ties.ties())
                    if (tie.target == record) {
                        const Vec3 out = tie.place - tie.anchor;
                        const Vec3 normal = length(out) > .01f ? normalized(out) : Vec3{};
                        native_bodies::markState(t->who.machine, tie.anchor, normal, t->position, 1);
                        if (finishing.size() < 32)
                            finishing.push_back({record, t->who.machine, tie.anchor, normal});
                        if (const auto line = lineTies.find(record);
                            line != lineTies.end() && hangs.size() < 64) {
                            hangs.erase(std::remove_if(hangs.begin(), hangs.end(),
                                                       [&](const Hang& h) { return h.record == record; }),
                                        hangs.end());
                            hangs.push_back({record, t->who.machine, line->second.line, line->second.point});
                        }
                    }
        for (int list = 0; list < 2; ++list)
            for (const auto record : list ? down : stuck) {
                // The game has him where he is. Let go without handing him to
                // a flight, which would pull him off the wall.
                if (auto* t = track(record)) {
                    if (t->steering)
                        steer(*t, false, {});
                    t->steering = t->flying = t->launching = t->falling = false;
                }
                ties.drop(record);
                ++(list ? tiesDown : tiesStuck);
            }
        bool fightOn{};
        for (const auto& c : candidates) {
            Vec3 at{};
            if (!fightOn && !ties.tied(c.record) && game_targets::fighting(base, c) &&
                game_targets::position(c, at))
                fightOn = !finite(heroBody.position) || length(at - heroBody.position) <= fightReach;
        }
        // One pulled up unseen makes no fight, and is held all the same.
        fightOn |= pulledUp != 0;
        ties.step(dt, targets, fightOn, taken, commands);
        // The stuck, finished where they hang (Finish).
        finishing.erase(
            std::remove_if(
                finishing.begin(), finishing.end(),
                [&](Finish& f) {
                    const game_targets::Candidate* c{};
                    for (const auto& each : candidates)
                        if (each.record == f.record)
                            c = &each;
                    if (!c || f.age > finishEnd + finishCheck)
                        return true;
                    f.age += dt;
                    Vec3 at{};
                    if (!game_targets::position(*c, at) || !finite(at))
                        return true; // gone: nothing to finish, no ray from nowhere
                    const bool stuckNow = game_targets::wallStuck(base, *c);
                    if (!f.struck) {
                        if (f.age < finishAfter)
                            return false;
                        if (!stuckNow)
                            return f.age > finishEnd; // off his surface: not ours to finish
                        float points{};
                        game_targets::health(*c, points);
                        native_bodies::Damage d;
                        d.victim = f.record;
                        d.damager = hero;
                        d.point = at;
                        d.direction = f.normal * -1.f;
                        d.normal = f.normal;
                        d.amount = std::max(points, 1.f) + finishExtra;
                        d.type = 20;     // kWebImpact: the web finished him
                        d.knockback = 0; // kNone: he stays where he hangs
                        d.knockbackAmount = 0;
                        d.impulse = 0;
                        f.struck = native_bodies::damage(d) != 0;
                        if (f.struck) {
                            ++finishes;
                            f.age = 0;
                            native_bodies::markState(f.machine, f.anchor, Vec3{points, 0, 0}, at, 3);
                        }
                        return false;
                    }
                    if (!f.checked && f.age >= finishCheck) {
                        f.checked = true;
                        native_bodies::markState(f.machine, f.anchor, f.normal, at, stuckNow ? 4 : 5);
                    }
                    if (f.checked && !stuckNow && f.resticks < finishResticks &&
                        f.age >= finishCheck + .4f * f.resticks) {
                        ++f.resticks;
                        uint32_t surface{};
                        if (const auto line = lineTies.find(f.record); line != lineTies.end())
                            stickOnLine(f.machine, f.record, line->second);
                        else
                            askStickAt(f.machine, f.record, at, f.anchor, f.normal, world, surface);
                    }
                    if (f.age >= finishEnd) {
                        if (stuckNow && !game_targets::up(base, *c))
                            native_bodies::markState(f.machine, f.anchor, f.normal, at, 6);
                        return true;
                    }
                    return false;
                }),
            finishing.end());
        {
            uint64_t machines[8]{};
            unsigned watching{};
            for (const auto& tie : ties.ties())
                if (const auto* t = track(tie.target); t && t->who.machine && watching < 8)
                    machines[watching++] = t->who.machine;
            native_bodies::watchStates(machines, watching);
            statesWatched = watching != 0;
        }
    }
    for (auto& t : tracked) {
        if (t.gone)
            continue;
        const TargetCommand* command{};
        for (const auto& c : commands)
            if (c.id == t.who.record)
                command = &c;
        if (t.who.kind == Kind::throwable) {
            // The main thread moves the prop by the web's law, from its
            // bodies' actual motion, and keeps one the web let go of flying,
            // bouncing and sliding by the game's physics in real time until
            // it comes to rest (native_bodies).
            if (command) {
                native_bodies::drive(t.actor, t.who.physics, *command, leaseMs);
                t.driven = true;
                t.thrown = command->thrown ? 0.f : -1.f;
                Vec3 centre{}, next{}, measured{};
                if (native_bodies::predicted(t.actor, centre, next, measured)) {
                    AcquireSRWLockExclusive(&output);
                    SpidyGrabData.commanded = next;
                    SpidyGrabData.observed = measured;
                    ReleaseSRWLockExclusive(&output);
                }
            } else if (t.driven) {
                native_bodies::release(t.actor); // slack or let go: physics has it
                t.driven = false;
                t.thrown = 0;
            }
            // Flying, it hurts the thugs it strikes.
            if (t.thrown >= 0) {
                strikeWith(t);
                t.thrown += dt;
            }
            continue;
        }
        if (t.who.kind == Kind::pedestrian) {
            carry(t, command, dt, world, gravity);
            continue;
        }
        const bool flung = native_bodies::flung(t.who.machine);
        if (t.knocked >= 0)
            t.knocked += dt;
        if (t.free >= 0)
            t.free += dt;
        t.settle += dt;
        if (t.launching && (t.launchAge += dt) > launchSeconds)
            t.launching = false; // the blow brought no flight
        // Its pace over the last two steps, and the fastest it went over the
        // three before this one.
        t.paced = t.seenSteps >= 2 && t.dt1 + dt > 0 ? (t.position - t.back2) / (t.dt1 + dt) : t.velocity;
        if (!finite(t.paced))
            t.paced = {};
        t.cruise = std::max({t.speeds[0], t.speeds[1], t.speeds[2]});
        const float quickWas = t.quick;
        const bool tiedNow = ties.tied(t.who.record);
        // What it struck since the step before, under what it was given then
        // (a tied enemy is brought onto his surface, not struck against it).
        if (!tiedNow)
            strike(t, dt, flung, gravity);
        if (!tiedNow && t.pinnable > 0 && pin(t, dt, world))
            continue;
        t.speeds[2] = t.speeds[1];
        t.speeds[1] = t.speeds[0];
        t.speeds[0] = length(t.paced) * quickWas;
        t.back2 = t.back1;
        t.back1 = t.position;
        t.dt1 = dt;
        ++t.seenSteps;
        if (tiedNow && command) {
            const Tie* tie{};
            for (const auto& each : ties.ties())
                if (each.target == t.who.record)
                    tie = &each;
            if (tie) {
                hold(t, *command, *tie, dt, world, flung, !game_targets::up(base, t.who), gravity);
                continue;
            }
        }
        if (t.snatched) {
            snatch(t, dt, flung);
            continue;
        }
        if (command && !command->thrown && command->byHand) {
            grip(t, *command, dt, world, flung, gravity);
            continue;
        }
        if (command && !command->thrown) {
            pull(t, *command, dt, world, flung, gravity);
            continue;
        }
        if (command) {
            release(t, true, command->velocity, flung); // thrown: the game's flight from here
            continue;
        }
        if (t.launching) {
            // Knocked into a flight the web no longer holds (a throw, a let
            // go): it starts with the launch, and the game flies him on.
            if (flung) {
                fly(t, t.launch, true);
                t.launching = false;
                t.free = 0;
            }
            continue;
        }
        if (t.flying || t.steering) {
            release(t, false, t.velocity, flung); // a slack web or let go: the game's flight
            continue;
        }
        if (t.falling) {
            // The game would not fling it: down under Spidy's rays.
            t.flight.y -= core.config().gravity * dt;
            t.airborne += dt;
            Vec3 v = t.flight;
            const bool grounded = guard(t, v, dt, world);
            if (grounded) {
                const float keep = std::exp(-5 * dt);
                v.x *= keep;
                v.z *= keep;
            }
            if ((grounded && v.y <= .1f && length(Vec3{v.x, 0, v.z}) < landingSpeed + 4) || t.airborne > 6) {
                steer(t, false, {});
                t.falling = false;
                ++botsLanded;
                continue;
            }
            t.flight = v;
            steer(t, true, v);
            continue;
        }
        // On the ground again: the next pull flings it anew.
        if (!flung)
            t.flingAsked = false;
    }
    stepBalance(dt);
    // The skeletons' side: whose arm or leg each hand has and where, and who is
    // off his feet, in a hand or thrown from one.
    if (limbCalls.hold) {
        limbs::Hold holds[limbs::most]{};
        uint32_t n{};
        if (riddenHold.record)
            holds[n++] = riddenHold;
        uint32_t shownUnsteady{};
        const auto balanceOf = [](const Unsteady& u, limbs::Hold& h) {
            h.lean = u.out.lean;
            h.foot[0] = u.out.foot[0];
            h.foot[1] = u.out.foot[1];
            h.feet = u.out.feet;
            h.unsteady = u.out.active ? u.out.unsteady : 0.f;
            h.jolt = u.jolted;
        };
        for (auto& t : tracked) {
            if (t.gone || (t.who.kind != Kind::bot && !t.carried) || n >= limbs::most || ties.tied(t.who.record) ||
                t.who.record == riddenHold.record)
                continue;
            limbs::Hold h{t.who.record};
            bool mine{};
            for (unsigned i = 0; i < 2; ++i) {
                const auto& g = core.grabs()[i];
                if (g.phase == GrabPhase::None || !g.byHand || g.target != t.who.record)
                    continue;
                mine = true;
                h.limb[i] = g.limb;
                h.at[i] = g.limbAt;
            }
            h.stiff = mine;
            h.awake = mine && (t.who.kind != Kind::bot || game_targets::up(base, t.who));
            h.limp = (mine && t.flying) || (!mine && t.free >= 0 && t.free < freeFlightSeconds);
            // One hand on his arm or his neck: his other hand goes for it.
            if (mine && h.awake && t.who.kind == Kind::bot && (t.handHeld += dt) > .45f)
                for (unsigned i = 0; i < 2; ++i) {
                    const auto &g = core.grabs()[i], &o = core.grabs()[1 - i];
                    if (g.phase == GrabPhase::None || !g.byHand || g.target != t.who.record ||
                        (o.phase != GrabPhase::None && o.target == t.who.record) || (g.limb && !limbs::isArm(g.limb) && g.limb != limbs::skull))
                        continue;
                    h.fend = g.limb == limbs::leftArm || g.limb == limbs::leftElbow ? limbs::rightArm : limbs::leftArm;
                    h.fendAt = palms[i];
                }
            if (!mine)
                t.handHeld = 0;
            if (const auto* u = unsteadyOf(t.who.record, false); u && (u->out.active || u->jolted.any) && !h.limp) {
                balanceOf(*u, h);
                shownUnsteady |= 1u << (u - unsteady.data());
            }
            if (mine || h.limp || h.feet > 0 || h.jolt.any)
                holds[n++] = h;
        }
        for (size_t k = 0; k < unsteady.size() && n < limbs::most; ++k)
            if (unsteady[k].who.record != riddenHold.record && (unsteady[k].out.active || unsteady[k].jolted.any) && !((shownUnsteady >> k) & 1u)) {
                limbs::Hold h{unsteady[k].who.record};
                balanceOf(unsteady[k], h);
                holds[n++] = h;
            }
        // The mirror's arms.
        for (const auto& r : rivals) {
            if (!r.record || n >= limbs::most || (!r.does.arm[0] && !r.does.arm[1]))
                continue;
            limbs::Hold h{r.record};
            for (unsigned i = 0; i < 2; ++i)
                if (r.does.arm[i]) {
                    h.limb[i] = i ? limbs::rightArm : limbs::leftArm;
                    h.at[i] = r.does.at[i];
                }
            holds[n++] = h;
        }
        limbCalls.hold(holds, n);
    }
    // His skin stops a hand that is not holding him.
    if (limbCalls.skin) {
        Vec3 push[2]{};
        // How fast each palm goes, against the player's own way.
        static Vec3 palmBefore[2]{};
        Vec3 palmSpeed[2]{};
        float gaps[2]{99, 99};
        for (unsigned i = 0; i < 2; ++i) {
            const Vec3 from = palms[i] - heroBody.position;
            if (dt > 0 && palmsKnown[i] && length(from - palmBefore[i]) < .5f)
                palmSpeed[i] = (from - palmBefore[i]) * (1 / dt);
            palmBefore[i] = from;
            fistPeak[i] = std::max(length(palmSpeed[i]), fistPeak[i] - 14 * dt);
        }
        const Vec3 eyes = heroBody.position + Vec3{0, .6f, 0}, shoulder = heroBody.position + Vec3{0, .4f, 0};
        for (const auto& c : candidates) {
            Vec3 at{};
            if ((c.kind != Kind::bot && c.kind != Kind::pedestrian && c.kind != Kind::throwable) ||
                !game_targets::position(c, at) ||
                (c.kind == Kind::pedestrian && (length(at - eyes) > 3.5f || !shown(c))))
                continue;
            const auto close = [&](unsigned i) {
                return palmsKnown[i] && core.grabs()[i].phase == GrabPhase::None && length(palms[i] - at) < 2.6f;
            };
            const bool hands[2]{close(0), close(1)};
            // A crate, a bin, a barrel: a hand that has nothing stops at it too.
            if (c.kind == Kind::throwable) {
                for (unsigned i = 0; i < 2; ++i)
                    if (hands[i] && !std::any_of(core.grabs().begin(), core.grabs().end(), [&](const Grab& g) {
                            return g.phase != GrabPhase::None && g.target == c.record;
                        })) {
                        gaps[i] = std::min(gaps[i], length(palms[i] - at - Vec3{0, shape(c).lift, 0}) - .26f);
                        const Vec3 out = limbs::outOfBall(palms[i], at + Vec3{0, shape(c).lift, 0}, .26f, eyes);
                        if (length(out) > length(push[i]))
                            push[i] = out;
                    }
                continue;
            }
            Bones b;
            if ((!hands[0] && !hands[1]) || !game_targets::live(base, c))
                continue;
            if (!bones(c, b)) {
                // His bones are not known: a post as high and wide as he is.
                const auto s = shape(c);
                const Vec3 middle = at + Vec3{0, s.lift, 0};
                for (unsigned i = 0; i < 2; ++i)
                    if (hands[i]) {
                        const Vec3 out = limbs::outOfPost(palms[i], middle, std::max(s.lift - .2f, 0.f), .2f, eyes);
                        if (length(out) > length(push[i]))
                            push[i] = out;
                        if (length(out) > 0) {
                            bumped[i] = c.record;
                            bumpedAt[i] = GetTickCount64();
                            gaps[i] = 0;
                        }
                    }
                continue;
            }
            for (unsigned i = 0; i < 2; ++i)
                if (hands[i]) {
                    const auto where = [&](int joint) { return b.at(joint); };
                    if (const float gap = limbs::touch(b.joints, palms[i], where).gap; std::isfinite(gap))
                        gaps[i] = std::min(gaps[i], gap);
                    const Vec3 out = limbs::handOut(b.joints, palms[i], tips[i], eyes, shoulder, where);
                    if (length(out) > 0) {
                        bumped[i] = c.record;
                        bumpedAt[i] = GetTickCount64();
                        gaps[i] = std::min(gaps[i], 0.f);
                    }
                    if (length(out) > length(push[i]))
                        push[i] = out;
                    // Pushed, slower than a blow: he goes back, further from both hands.
                    if (c.kind == Kind::bot && game_targets::enemy(c) && game_targets::up(base, c))
                        shoves.press(i, c.record, -out, palmSpeed[i]);
                }
        }
        if (const auto shove = shoves.update(dt); shove.who && hero) {
            native_bodies::Damage d;
            d.victim = shove.who;
            if (balanced.load()) {
                // His balance says what becomes of it.
                const float speed = std::clamp(std::max(length(palmSpeed[0]), length(palmSpeed[1])), .7f, 2.1f);
                unbalance(shove.who, shove.way * (speed * (shove.both ? 1.3f : .85f)));
            }
            d.damager = hero;
            d.point = palms[shove.hand];
            d.direction = shove.way;
            d.normal = shove.way * -1.f;
            d.amount = .1f;
            d.type = 1;
            d.knockback = shove.both ? 4 : 2;
            d.knockbackAmount = shove.both ? 4.f : 2.f;
            if (!balanced.load())
                native_bodies::damage(d);
            if (limbCalls.note)
                limbCalls.note(shove.both ? "hands: he is shoved with both" : "hands: he is shoved");
        }
        // The world itself, and every loose thing in it (solid_hand.hpp).
        {
            static SolidHand solid[2];
            static Vec3 heroBefore{};
            static bool said{};
            const Vec3 way = heroBody.position - heroBefore;
            const bool calm = dt > 0 && length(way) < dt * 9 + .02f;
            heroBefore = heroBody.position;
            float beyond[2]{};
            AcquireSRWLockShared(&allyLock);
            beyond[0] = allyData.tendril[0];
            beyond[1] = allyData.tendril[1];
            ReleaseSRWLockShared(&allyLock);
            for (unsigned i = 0; i < 2; ++i) {
                const Vec3 out = solid[i].update(
                    dt, calm && palmsKnown[i] && core.grabs()[i].phase == GrabPhase::None && beyond[i] < .02f, palms[i], tips[i] - palms[i],
                    shoulder, way, [&](Vec3 from, Vec3 to, float span) { return world.handRaycast(from, to, span); });
                if (length(out) > length(push[i]))
                    push[i] = out;
                if (length(out) > .02f && !said && limbCalls.note) {
                    said = true;
                    limbCalls.note("hands: stopped by a thing in the world");
                }
            }
        }
        // A hand that has something is drawn at the very place it took hold of,
        // wherever that is now ("it should still be at the exact point I grabbed
        // it", December 23); how thick that is, for its fingers.
        float thick[2]{};
        for (unsigned i = 0; i < 2; ++i) {
            const auto& g = core.grabs()[i];
            const auto* t = g.phase != GrabPhase::None && g.byHand && palmsKnown[i] ? track(g.target) : nullptr;
            if (!t || t->gone)
                continue;
            const bool character = g.kind == TargetKind::Character;
            Vec3 off{};
            if (character && g.limb) {
                Vec3 root{};
                float reach{};
                if (targets.limbRoot(g.target, g.limb, root, reach)) {
                    const Vec3 way = g.limbAt - root;
                    if (const float span = length(way); span > reach && span > .05f)
                        off = way * (reach / span - 1);
                }
                thick[i] = limbs::isArm(g.limb) ? .04f : g.limb == limbs::skull ? .075f : .06f;
            } else {
                off = t->position + t->velocity * dt - core.heldCentre(static_cast<int>(i));
                thick[i] = character ? .03f : std::clamp(shape(t->who).radius * .35f, .016f, .055f);
            }
            if (finite(off))
                push[i] = limited(off, character ? .6f : .3f);
        }
        if (limbCalls.holding)
            limbCalls.holding(thick);
        limbCalls.skin(push);
        if (limbCalls.nearby)
            limbCalls.nearby(gaps);
    }
    // His neck squeezed.
    for (unsigned i = 0; i < 2; ++i) {
        const auto& g = core.grabs()[i];
        const auto* t = g.phase != GrabPhase::None && g.byHand ? track(g.target) : nullptr;
        bool squeezed = t && t->who.kind == Kind::bot && squeezes[i] > .6f && palmsKnown[i] &&
                        game_targets::enemy(t->who) && !(t->who.traits & game_targets::boss) &&
                        game_targets::up(base, t->who);
        if (squeezed) {
            Bones b;
            squeezed = bones(t->who, b) && limbs::onNeck(b.joints, palms[i], [&](int joint) { return b.at(joint); });
        }
        float most{};
        if (chokes[i].update(dt, squeezed ? g.target : 0, squeezed) && hero) {
            game_targets::maxHealth(t->who, most);
            native_bodies::Damage d;
            d.victim = g.target;
            d.damager = hero;
            d.point = palms[i];
            d.direction = Vec3{0, 0, 1};
            d.normal = d.direction * -1.f;
            d.amount = std::max(limbs::Choke::least, most * limbs::Choke::share);
            d.type = 1;
            d.knockback = 0;
            d.knockbackAmount = 0;
            native_bodies::damage(d);
            if (limbCalls.note)
                limbCalls.note("hands: he is choked");
        }
    }
    // An arm wrenched: what its hand holds comes out, the way it was pulled.
    for (unsigned i = 0; i < 2; ++i) {
        const auto& g = core.grabs()[i];
        const bool arm = g.phase != GrabPhase::None && g.byHand && limbs::isArm(g.limb);
        const Vec3 hand = g.wrist - heroBody.position;
        const Vec3 moving = arm ? (hand - wristBefore[i]) / dt : Vec3{};
        wristBefore[i] = hand;
        if (wrenches[i].update(arm, hand, moving)) {
            const auto* t = track(g.target);
            if (t && t->who.kind == Kind::pedestrian)
                native_bodies::dropProp(t->who.component);
            else if (limbCalls.disarm)
                limbCalls.disarm(g.target, moving * .8f + Vec3{0, 1, 0});
        }
    }
    // Forget targets nothing acts on any longer, nor a web trails, nor flies
    // where it may strike something.
    tracked.erase(std::remove_if(tracked.begin(), tracked.end(),
                                 [](const Tracked& t) {
                                     const bool held = std::any_of(
                                         core.grabs().begin(), core.grabs().end(), [&](const Grab& g) {
                                             return g.phase != GrabPhase::None && g.target == t.who.record;
                                         });
                                     const bool flying = t.flying || t.launching ||
                                                         (t.free >= 0 && t.free < freeFlightSeconds) ||
                                                         (t.thrown >= 0 && t.thrown < thrownSeconds &&
                                                          length(t.velocity) > 1);
                                     return t.gone || (!held && !t.carried && !t.steering && !t.falling && !flying &&
                                                       !trailing(t.who.record) && !ties.tied(t.who.record));
                                 }),
                  tracked.end());
    const auto bodies = native_bodies::counters();
    AcquireSRWLockExclusive(&output);
    InterlockedIncrement64(&SpidyGrabData.sequence);
    SpidyGrabData.status = 2;
    SpidyGrabData.tickDt = dt;
    SpidyGrabData.timeScale = native_bodies::timeScale();
    SpidyGrabData.stepDt = SpidyGrabData.timeScale * dt;
    ++SpidyGrabData.steps;
    SpidyGrabData.commands += commands.size();
    SpidyGrabData.flights =
        bodies.flying + static_cast<uint64_t>(std::count_if(tracked.begin(), tracked.end(), [](const Tracked& t) {
            return t.steering || t.falling || t.flying || t.free >= 0;
        }));
    SpidyGrabData.landed = botsLanded + bodies.rested;
    SpidyGrabData.candidates = static_cast<uint32_t>(candidates.size());
    SpidyGrabData.bodySteps = bodies.steps;
    SpidyGrabData.frees = bodies.frees;
    SpidyGrabData.rebuilds = bodies.rebuilds;
    SpidyGrabData.writes = bodies.writes;
    SpidyGrabData.follows = bodies.follows;
    SpidyGrabData.flings = bodies.flings;
    SpidyGrabData.steers = bodies.steers;
    SpidyGrabData.refused = bodies.rejected;
    SpidyGrabData.expired = bodies.expired;
    const auto now = GetTickCount64();
    for (unsigned i = 0; i < 2; ++i) {
        const auto& g = core.grabs()[i];
        auto& hand = SpidyGrabData.hands[i];
        if (g.phase != GrabPhase::None) {
            const auto* t = track(g.target);
            hand = {static_cast<uint32_t>(g.phase), t ? static_cast<uint32_t>(t->who.kind) : 0u,
                    g.target, t ? t->position : g.end, g.length, g.taut, g.tension, 0, g.byHand};
            continue;
        }
        // Let go of: the web trails its target while it is there to trail.
        const auto* t = trails[i].record && now < trails[i].until ? track(trails[i].record) : nullptr;
        if (!t || t->gone)
            trails[i] = {};
        hand = t && !t->gone ? game_grab::Hand{0, static_cast<uint32_t>(t->who.kind), t->who.record, t->position,
                                               0, 0, 0, trails[i].byHand ? 0u : 1u}
                             : game_grab::Hand{};
    }
    InterlockedIncrement64(&SpidyGrabData.sequence);
    InterlockedIncrement64(&SpidyTieData.sequence);
    SpidyTieData.status = 2;
    SpidyTieData.made = ties.made();
    SpidyTieData.ended = ties.ended();
    SpidyTieData.taken = ties.taken();
    SpidyTieData.gone = ties.gone();
    SpidyTieData.down = tiesDown;
    SpidyTieData.knocks = tieKnocks;
    SpidyTieData.stuck = tiesStuck;
    SpidyTieData.webs = tieWebHits;
    SpidyTieData.armed = tieReady ? 1u : 0u;
    SpidyTieData.count = 0;
    for (const auto& tie : ties.ties()) {
        const auto* t = track(tie.target);
        if (!t || t->gone || SpidyTieData.count >= std::size(SpidyTieData.lines))
            continue;
        const auto line = lineTies.find(tie.target);
        SpidyTieData.lines[SpidyTieData.count++] = {
            line != lineTies.end() ? line->second.point : tie.anchor, t->position,
            length(tie.place - t->position),
            (t->flying ? 1u : 0u) | (t->steering ? 2u : 0u) | (tie.arrived ? 4u : 0u) |
                (t->tieContact >= 0 ? 8u : 0u) | (game_targets::up(base, t->who) ? 0u : 16u)};
    }
    // Thugs hung under web lines, each on its strand: gone ones let go of.
    SpidyTieData.hangCount = 0;
    hangs.erase(std::remove_if(hangs.begin(), hangs.end(),
                               [&](Hang& h) {
                                   const game_targets::Candidate* c{};
                                   for (const auto& each : candidates)
                                       if (each.record == h.record)
                                           c = &each;
                                   Vec3 at{};
                                   if (!c || !game_targets::position(*c, at) || !finite(at)) {
                                       lineTies.erase(h.record);
                                       return true;
                                   }
                                   const auto tick = GetTickCount64();
                                   if (game_targets::wallStuck(base, *c))
                                       h.loose = 0;
                                   else if (!h.loose)
                                       h.loose = tick;
                                   if (h.loose && tick - h.loose >= hangLooseMs) {
                                       // Fallen off: still standing, he is finished as the stick
                                       // would have finished him; no knock, he falls as he is.
                                       if (game_targets::up(base, *c)) {
                                           float points{};
                                           game_targets::health(*c, points);
                                           native_bodies::Damage d;
                                           d.victim = h.record;
                                           d.damager = hero;
                                           d.point = at;
                                           d.direction = {0, -1, 0};
                                           d.normal = {0, 1, 0};
                                           d.amount = std::max(points, 1.f) + finishExtra;
                                           d.type = 20; // kWebImpact
                                           d.knockback = 0;
                                           d.knockbackAmount = 0;
                                           d.impulse = 0;
                                           native_bodies::damage(d);
                                       }
                                       lineTies.erase(h.record);
                                       return true;
                                   }
                                   if (h.loose)
                                       return false; // a moment loose: no strand drawn to him meanwhile
                                   if (SpidyTieData.hangCount < std::size(SpidyTieData.hangs)) {
                                       float id{};
                                       std::memcpy(&id, &h.line, sizeof(id));
                                       SpidyTieData.hangs[SpidyTieData.hangCount++] = {
                                           h.top, at + Vec3{0, shape(*c).lift + .55f, 0}, id,
                                           static_cast<uint32_t>(h.record >> 4)};
                                   }
                                   return false;
                               }),
                hangs.end());
    InterlockedIncrement64(&SpidyTieData.sequence);
    ReleaseSRWLockExclusive(&output);
}
void game_grab::keepLines(const uint32_t* ids, uint32_t count) {
    // A line that went: who hung from it falls (out of his stick into the
    // game's flight, at rest).
    hangs.erase(std::remove_if(hangs.begin(), hangs.end(),
                               [&](const Hang& h) {
                                   for (uint32_t i = 0; ids && i < count; ++i)
                                       if (ids[i] == h.line)
                                           return false;
                                   // Stuck and defeated, the game's flight alone does not move
                                   // him (he stayed in the air, November 3, 19:00): a blow
                                   // down that knocks him off too.
                                   native_bodies::fling(h.machine, h.record, {0, -1, 0});
                                   native_bodies::Damage d;
                                   d.victim = h.record;
                                   d.damager = hero;
                                   d.point = h.top - Vec3{0, lineHang, 0};
                                   d.direction = {0, -1, 0};
                                   d.normal = {0, 1, 0};
                                   d.amount = 1;
                                   d.type = 7;      // kKinetic
                                   d.knockback = 5; // kFlyBack
                                   d.knockbackAmount = 1;
                                   native_bodies::damage(d);
                                   lineTies.erase(h.record);
                                   return true;
                               }),
                hangs.end());
}
bool game_grab::cocooned(uint64_t record) {
    if (!offered || !allowed || !record)
        return false;
    for (const auto& c : candidates) {
        if (c.record != record)
            continue;
        if (c.kind != Kind::bot)
            return false;
        const auto now = GetTickCount64();
        if (game_targets::cocooned(base, c) || game_shooter::webbedUp(record)) {
            if (cocoonSeen.size() > 256)
                cocoonSeen.clear();
            cocoonSeen[record] = now;
            return true;
        }
        const auto seen = cocoonSeen.find(record);
        return seen != cocoonSeen.end() && now - seen->second <= static_cast<uint64_t>(cocoonMemory * 1000) &&
               game_targets::up(base, c);
    }
    return false;
}
void game_grab::limbs(const spidy::limbs::Calls& calls) {
    limbCalls = calls;
}
bool game_grab::inHand(unsigned hand) {
    if (!offered || !allowed || hand > 1)
        return false;
    const auto& g = core.grabs()[hand];
    return g.phase != GrabPhase::None && g.byHand && g.kind == TargetKind::Character;
}
uint64_t game_grab::heldLately(unsigned hand) {
    if (!offered || !allowed || hand > 1)
        return 0;
    const auto& g = core.grabs()[hand];
    if (g.phase != GrabPhase::None)
        return g.kind == TargetKind::Character ? g.target : 0;
    return lately[hand].since <= heldGrace ? lately[hand].target : 0;
}
bool game_grab::tie(unsigned hand, Vec3 anchor, Vec3 normal, uint32_t lineSurface, Vec3 lineAlong,
                    uint32_t line, bool always) {
    const bool onLine = line != 0;
    // Under a web line: carried to his hang, lineHang under it - the tie's
    // place, its normal down, overheadReach + gap under its anchor. Clear of
    // the thugs already hung from it (hangSpacing apart along it): two hung
    // closer pushed each other off it (November 4, 10:59).
    Vec3 linePoint = anchor;
    if (onLine && finite(lineAlong) && length(lineAlong) > .5f) {
        constexpr float hangSpacing = 1.1f;
        const Vec3 a = normalized(lineAlong);
        const auto clear = [&](Vec3 at) {
            for (const auto& h : hangs)
                if (h.line == line && length(h.top - at) < hangSpacing)
                    return false;
            for (const auto& held : lineTies)
                if (held.second.line == line && length(held.second.point - at) < hangSpacing)
                    return false;
            return true;
        };
        for (int k = 0; k <= 8; ++k) {
            const float shift = (k + 1) / 2 * hangSpacing * (k % 2 ? 1.f : -1.f);
            if (clear(anchor + a * shift)) {
                linePoint = anchor + a * shift;
                break;
            }
        }
    }
    if (onLine) {
        const auto& config = ties.config();
        anchor = linePoint - Vec3{0, lineHang - config.overheadReach - config.gap, 0};
        normal = {0, -1, 0};
    }
    if (!offered || !allowed || (!tiesAllowed && !always) || hand > 1 || !finite(anchor))
        return false;
    // Its web's target now, or the one it held lately (a yanked thug at the hand).
    const auto record = heldLately(hand);
    auto* t = record ? track(record) : nullptr;
    if (!t && record)
        for (const auto& c : candidates) {
            Vec3 at{};
            if (c.record == record && c.kind == Kind::bot && game_targets::live(base, c) &&
                game_targets::position(c, at)) {
                t = follow(c, at + Vec3{0, shape(c).lift, 0});
                break;
            }
        }
    if (!t || t->gone || t->who.kind != Kind::bot || isRival(t->who.record))
        return false;
    if (!ties.add(described(t->who, t->position, t->velocity), anchor, normal))
        return false;
    core.handOver(static_cast<int>(hand));
    trails[hand] = {};
    lately[hand] = {};
    // The state log follows tied bots from the first tie on.
    native_bodies::logStates();
    if (onLine)
        lineTies[t->who.record] = {lineSurface, line, lineAlong, linePoint, linePoint - Vec3{0, lineHang, 0}};
    else
        lineTies.erase(t->who.record);
    fresh(*t);
    return true;
}
void game_grab::tieArmed(bool on) {
    tieReady = on;
    AcquireSRWLockExclusive(&output);
    SpidyTieData.armed = on ? 1u : 0u;
    ReleaseSRWLockExclusive(&output);
}
TieData game_grab::tieData() {
    AcquireSRWLockShared(&output);
    auto out = SpidyTieData;
    ReleaseSRWLockShared(&output);
    return out;
}
Data game_grab::data() {
    AcquireSRWLockShared(&output);
    auto out = SpidyGrabData;
    ReleaseSRWLockShared(&output);
    return out;
}
