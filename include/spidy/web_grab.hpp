#pragma once
#include "swing.hpp"
#include <vector>

namespace spidy {
// Webs that catch things instead of the world: props and characters a hand's
// web can grab, yank, carry, swing and throw. Engine independent. An adapter
// reports targets and simulates them under the webs' commands: the lab moves
// its own props, the game its physics bodies.
enum class TargetKind : std::uint8_t { Object = 1, Character = 2 };
struct GrabTarget {
    std::uint64_t id{};
    TargetKind kind = TargetKind::Object;
    Vec3 position{}, velocity{}; // centre, world metres and metres per second
    float mass = 20, radius = .4f;
    // touching(): the arm or leg the hand is at (limbs::Limb; 0: his trunk, or
    // a thing), and where that limb's end is, its wrist or ankle.
    std::uint32_t limb{};
    Vec3 limbEnd{};
    // touching(), a character: from that part's surface to the hand. Moved by
    // it, what the hand took is in the hand.
    Vec3 toHand{};
    // Too heavy to be brought in (a brute; the player, December 22: "web
    // attaches to brutes and you can pull yourself to them"): a yank or the
    // trigger takes the player to him instead.
    bool heavy{};
    // What a thing in the hand weighs, kg, where the game says (0: not known).
    float weight{};
};
class TargetQueries {
  public:
    virtual ~TargetQueries() = default;
    // The target a web shot along the ray would take: of those whose sphere
    // lies within `cone` radians of the ray and starts nearer than `distance`,
    // the one nearest the ray.
    virtual std::optional<GrabTarget> pick(Vec3 origin, Vec3 direction, float distance, float cone) const = 0;
    // The target whose surface is nearest a hand at `hand`, no farther than
    // `reach`: what the hand itself can take.
    virtual std::optional<GrabTarget> touching(Vec3 /*hand*/, float /*reach*/) const {
        return {};
    }
    // Where that limb of his hangs from now (the shoulder, the hip), and how
    // far it reaches. False when it cannot be told: he is held whole then.
    virtual bool limbRoot(std::uint64_t /*id*/, std::uint32_t /*limb*/, Vec3& /*root*/, float& /*reach*/) const {
        return false;
    }
    // A target as it is now; nothing once it is gone.
    virtual std::optional<GrabTarget> find(std::uint64_t id) const = 0;
    // Characters a throw may be aimed at.
    virtual void characters(std::vector<GrabTarget>&) const {}
    // The target a surface of the world belongs to, if any. A prop's own
    // bodies are where a web strikes it, never a wall in front of it.
    virtual std::optional<std::uint64_t> owner(std::uint64_t /*surface*/) const {
        return {};
    }
};
struct GrabConfig {
    float maxRange = 60, aimCone = .07f, maxMass = 400;
    // Every web is a rope: it only pulls, and the target keeps its weight. A
    // held target hangs from the wrist on a web this much longer than its
    // radius, below the hand, and swings as the hand moves. Until October 6
    // it was held at a point ahead of the hand, like on a stick: a trash can
    // stayed up in the air wherever the hand pointed.
    float holdDistance = .25f;
    // A new web leaves this much slack: taking hold of a target does not yet
    // pull it, so a webbed thug stays on its feet until the hand pulls.
    float slack = .3f;
    // An enemy (a character) comes to the player only when the hand yanks
    // him (the pull gesture): his web winds in on the trigger (this fork),
    // but never pulls as the hand or the player moves away - it pays out, staying slack
    // (November 2: "a webbed enemy far away, caught on a second web, came
    // over to me by himself; pulling should only happen with the pull
    // gesture"). Props keep both. False (the default): as before. On with
    // WEB TIE (game_grab::allowTies).
    bool yankOnlyCharacters = false;
    // Trigger winds a web in; a sharp pull of the hand away from the target
    // (the zip gesture) yanks it over to the hand at its pull speed times this.
    float reelSpeed = 12;
    float yankSpeed = 1.3f, yankDistance = .14f, yankWindow = .25f;
    float yankMultiplier = 5, minYankFlight = 7, maxYankFlight = 15;
    // A yank jerks the target onto an arc to the hand, taking as long as a
    // straight flight at the yank's speed would, or longer (a higher arc, up
    // to maxYankTime) where the lower arc meets a wall, and launched no faster
    // than yankLaunch times the yank's speed: an arc that needs more falls
    // short. In flight the web reels in at yankReel times the yank's speed and
    // pulls only a target that falls behind that, so what it strikes on the
    // way stops it as it would stop anything thrown. It flies tumbling end
    // over end at yankTumble radians per second, its near side first. One
    // that comes no closer for yankTimeout has stopped short and stays on its
    // web. In the 10:16 session of October 6 yanks launched props at 26-45
    // m/s, mostly upward, aimed where the pulling hand would have been after
    // the whole flight; let go of in flight, they kept soaring.
    float maxYankTime = 2.5f, yankLaunch = 1.5f, yankReel = .8f, yankTumble = 2.5f;
    // While a web brings its target in (a reel, a yank's flight) and pulls,
    // the target's swing across it slows at reelSteer per second, so it comes
    // in along the web: reeled from a perch without it, a can swung under the
    // hand and up past it like a pendulum whose rope shortens. A held
    // target's swing slows at swingDamping.
    float reelSteer = 4, swingDamping = .8f;
    // A target the web brings in (a yank or a reel) is braked at no more than
    // arrivalDeceleration, as a hand catches it, so it comes within
    // catchDistance of its hold length at half catchSpeed instead of flying
    // past the hand, and is caught there once no faster than catchSpeed.
    float arrivalDeceleration = 90, catchDistance = .5f, catchSpeed = 1.5f, yankTimeout = .5f;
    // The hardest one web pulls, in newtons: it changes its target's velocity
    // by at most this over the target's mass per second. A heavy target lags
    // the hand and swings wide, and one heavier than webForce over gravity
    // cannot be lifted by one web, only dragged. Two webs pull twice as hard.
    float webForce = 2400;
    // A taut web takes up its stretch at tetherResponse per second, giving a
    // little like elastic. A reel winds it in no more than reelLead ahead of
    // a target too heavy to follow. A taut web steadies a target's spin by
    // webSpin radians per second squared.
    float tetherResponse = 30, reelLead = .5f, webSpin = 20;
    // Targets heavier than liftMass fly slower when yanked and are thrown
    // with less of the multiplier.
    float liftMass = 60;
    // Letting go of a held target throws it with its own velocity relative to
    // the player, as the arm swung it on its web, times throwMultiplier for a
    // light target and less for a heavier one, up to maxThrowSpeed. A throw
    // near a character is aimed into it. In the 10:16 session every throw
    // reached the former 40 m/s cap (a flick, times 2.2).
    float throwMultiplier = 1.6f, maxThrowSpeed = 25;
    float aimAssistCone = .21f, aimAssistRange = 45, minAssistSpeed = 6;
    // A wall between hand and target this long, or a web stretched this far
    // past its length, lets go.
    float obstructionTime = .3f, breakStretch = 6;
    // HAND GRAB: a grip squeezed with the hand within handReach of an object's
    // surface takes it in the hand itself, with no web. It stays where the
    // hand touched it and turns with the wrist, moved by at most webForce. It
    // follows at handResponse per second, and slips out once handSlip metres
    // from where the hand holds it (it is jammed behind something). Off, every
    // press shoots a web, as before.
    bool handGrab = false;
    // And characters too, wherever on them the hand is: he hangs from that
    // place, upright, whichever way the wrist turns, for as long as the grip
    // is held. He stays on his feet until the hand lifts or drags him: it is
    // liftMiss metres from where it holds him, or moves at liftSpeed.
    bool handGrabCharacters = false;
    // With `moves`, in between he stands where he stands: pulled along on his
    // feet he slid ("their whole body acting as if it's on roller skates", the
    // player, December 23). By a limb it is limbGive past its reach.
    float limbGive = .22f;
    float liftMiss = .25f, liftSpeed = 2, characterReach = 1.3f, characterSlip = 3;
    // On his feet (or hanging from a web), a grip squeezed with the hand
    // within handNear of something it could take shoots no web: kept squeezed,
    // it takes the first thing the hand comes to. Aimed up, steeper than
    // handNearUp (the sine), it is a web to swing from all the same.
    float handNear = .6f, handNearUp = .7f;
    // Taken short of its surface, a thing comes into the palm: seatDig metres
    // into it, over seatSeconds at the most. One whose surface no ray finds
    // comes to seatBlind metres from its centre.
    float seatDig = .015f, seatSeconds = .8f, seatFirst = .12f, seatBlind = .2f;
    float lockReach = 2.4f; // LOCK: how near one on a web is to come into the hand
    float handReach = .22f, handResponse = 30, handSlip = 1.2f, handSpin = 250;
    // Web moves (the player, December 22), off unless `moves`: the trigger's
    // second pull within tapWindow yanks at the fastest, a half pull winds in
    // at slowReel of the reel's speed; and a hand flicked up launches the
    // character on its web into the air (upLaunch to upMost, m/s).
    bool moves = false;
    float tapWindow = .35f, slowReel = .4f;
    float upSpeed = 2, upDistance = .24f, upLaunch = 8, upMost = 12.5f;
    float gravity = 9.81f, fixedStep = 1.0f / 120.0f;
};
enum class GrabPhase : std::uint8_t { None, Tethered, Yanked, Held };
struct Grab {
    GrabPhase phase{};
    std::uint64_t target{};
    TargetKind kind{};
    float length{}; // web length while tethered
    Vec3 wrist{};   // where the web leaves the hand, at the latest step
    Vec3 end{};     // the target's centre, at the latest step
    float radius{};
    bool taut{}; // the web pulled on the target in the latest step
    // How hard the web pulled in the latest step, as a share of its strength
    // (webForce): a hanging trash can about 0.12, one swung hard or a target
    // too heavy to lift 1. A yank's jerk is 1.
    float tension{};
    bool byHand{}; // held in the hand itself: there is no web to draw
    // By this limb (limbs::Limb), whose end the hand has at limbAt: it bends
    // to the hand, and pulls him only once it is out straight.
    std::uint32_t limb{};
    Vec3 limbAt{};
    bool heavy{}; // GrabTarget::heavy: the web only stays on him
};
enum class GrabEventKind { Grab, Yank, Catch, Throw, Release, Lost };
struct GrabEvent {
    GrabEventKind kind;
    int hand;
    std::uint64_t target;
    float strength;
    Vec3 velocity{}; // a throw's launch velocity
    bool byHand{};   // it was in the hand itself: no web trails it
};
// One hand's web on a target, tension only, from where it leaves the hand.
struct WebRope {
    Vec3 anchor{}, anchorVelocity{};
    float length{};
};
// What the webs do to one target over one physics step. It is a law, not a
// velocity: whoever simulates the target evaluates it with advance() against
// the target's actual state, so what the step before did to it (the ground,
// a wall, another prop) stays in its motion. The game evaluates it on its
// physics thread, the lab in its own step. Targets without a command move
// freely. Gravity always acts: no law holds a target up but a web pulling
// from above it.
struct TargetCommand {
    enum class Mode : std::uint8_t {
        Rope,   // one or two tension-only webs from the hands
        Follow, // the web brakes it toward a velocity, as a hand catches it
        Launch  // it leaves with `velocity` (and `spin`), once
    };
    std::uint64_t id{};
    TargetKind kind{};
    Mode mode{};
    bool thrown{}; // the web let go: the last command for this target
    // In the hand itself, not on a web; and a character the hand lifts or
    // drags off his feet, rather than one it only holds on to.
    // slack: only by a limb that is not out straight - nothing pulls him.
    bool byHand{}, lifts{}, slack{};
    // Rope: a taut web takes up its stretch at `response` per second, and
    // the target's swing across it, relative to the hand, slows at `damping`
    // per second.
    std::array<WebRope, 2> ropes{};
    std::uint8_t ropeCount{};
    float response{}, damping{};
    // Rope: the most each web changes its velocity, per second (the web's
    // strength over its mass). Follow: the most the brake does.
    float maxAcceleration{};
    // Follow: the velocity to approach. Launch: the velocity it leaves with.
    Vec3 velocity{};
    // When `spins`: the angular velocity (world axes, radians per second) to
    // take up at spinAcceleration (Rope, Follow) or to leave with (Launch).
    bool spins{};
    Vec3 spin{};
    float spinAcceleration{};
};
// The target's velocity after a step of `dt` under the command, from its
// actual position and velocity: gravity included, contacts not.
Vec3 advance(const TargetCommand&, Vec3 position, Vec3 velocity, float dt, Vec3 gravity);
// The same for what the player holds while time is slowed (the player, December
// 23: "whatever I'm interacting with moves in real time but everything else is
// slow"): the law runs in the player's own time. velocity, dt and the result are
// the slowed world's; was, now: that world's seconds per real second through the
// step before, which gave it `velocity`, and through this one (1: not held, or
// not slowed). As time runs on again, or he lets go, the same real speed is left
// to it: nothing is flung.
Vec3 advanceQuick(const TargetCommand&, Vec3 position, Vec3 velocity, float dt, Vec3 gravity, float was, float now);
// Its angular velocity after that step.
Vec3 advanceSpin(const TargetCommand&, Vec3 spin, float dt);
class WebGrab {
  public:
    explicit WebGrab(GrabConfig config = {});
    // One input sample (seconds since the previous one; zero repeats the last
    // one without treating it as a new hand sample). A new grip press shoots
    // at a target when one is nearer than the world. Returns the input for the
    // swing, without the grips a grab owns, so the same press never also
    // shoots a swing web. `kept`: a bit per hand whose press is the caller's
    // (the hand is on the other hand's web, Swing::onStrand): it catches
    // nothing.
    Input claim(float seconds, const Input&, const WorldQueries&, const TargetQueries&, const Body& player,
                unsigned kept = 0);
    // One physics step. Appends one command per target the webs act on.
    void step(float dt, const WorldQueries&, const TargetQueries&, std::vector<TargetCommand>& out);
    // The swing's view of `input`: without the grips (and triggers) a grab
    // owns. claim() returns this too; use it for samples claim() did not see.
    Input forSwing(const Input& input) const;
    // What a grip press with this aim would take now, if anything: for a
    // highlight before the shot.
    std::optional<GrabTarget> preview(Pose aim, const WorldQueries&, const TargetQueries&) const;
    // Drops every web; a grip still held must be released before the next shot.
    void releaseAll();
    // Hands one hand's web over to another (the web tie, web_tie.hpp): the
    // grab ends with no event, no throw and nothing for the web to trail, and
    // a grip still held shoots nothing until it is let go.
    void handOver(int hand);
    const std::array<Grab, 2>& grabs() const {
        return grabs_;
    }
    // Since the last claim().
    const std::vector<GrabEvent>& events() const {
        return events_;
    }
    const GrabConfig& config() const {
        return config_;
    }
    // GrabConfig::yankOnlyCharacters, switched during play.
    void yankOnlyCharacters(bool on) {
        config_.yankOnlyCharacters = on;
    }
    // GrabConfig::handGrab, switched during play.
    // Where the centre of what this hand has should be, for it to be just where
    // the hand took it: the hand is drawn off by what is missing.
    Vec3 heldCentre(int hand) const {
        return hands_[hand].palm + holdFrame(hand).rotate(hands_[hand].offset);
    }
    void handGrab(bool on) {
        config_.handGrab = config_.handGrabCharacters = on;
    }

    // The heavy one the player just pulled himself to, once; 0: nobody.
    std::uint64_t pullsTo(int& hand) {
        const auto id = pullTo_;
        hand = pullHand_;
        pullTo_ = 0;
        return id;
    }

  private:
    struct HandState {
        // held: grip squeezed, with release hysteresis. owned: the grip
        // belongs to a grab until it is let go, even after the grab ended.
        bool held{}, owned{}, sample{}, triggerReleased{}, reeling{}, yankUsed{};
        Vec3 previous{}; // grip relative to head, tracking metres
        Vec3 wrist{}, wristVelocity{}, forward{};
        float pullDistance{}, pullTime{}, obstructed{}, flight{};
        // GrabConfig::moves: since the trigger's last pull began, whether it is
        // pulled, how far; and the hand's way up.
        float sinceTap = 1e3f, reelShare = 1, upWay{}, upTime{};
        bool tapHeld = true;
        // A yanked target's nearest approach to its hold length, and time since.
        float closest{}, stalled{};
        bool launched{}; // the yank's jerk is sent
        Quat turn{};     // the hand's orientation at the latest sample
        Quat heading{};  // the player's own turning (the stick's), about the vertical
        Vec3 turning{};  // its angular velocity, world axes, radians per second
        // The palm, what is held is held in it, and its velocity.
        Vec3 palm{}, palmVelocity{};
        Vec3 offset{};   // the held object's centre from the palm, in the hand's axes
        // LOCK: what this hand has stays in it with the grip let go of (freed),
        // and the grip is the swing's again.
        bool locked{}, freed{};
        bool reaching{}; // squeezed near something: takes what it comes to
        // How long a thing taken has been coming into the palm; below 0: it is there.
        float seating = -1;
    };
    void end(int hand, GrabEventKind reason, Vec3 velocity = {});
    // LOCK: holds what `hand` has; one on its web near by comes into the hand.
    void lock(int hand, const TargetQueries&);
    bool lockKey_{};
    std::uint64_t pullTo_{};
    int pullHand_{};
    void letGo(int hand, const TargetQueries&, const Body& player, bool otherReleasing);
    float holdLength(int hand) const;
    // The object within handReach of `hand`, if any: the nearest.
    std::optional<GrabTarget> touched(Vec3 hand, const TargetQueries&) const;
    // Whether something it could take is close to it.
    bool nearby(Vec3 hand, const TargetQueries&) const;
    // Brings a thing just taken into the palm: its surface, found by a ray.
    void seat(int hand, float dt, Vec3 centre, const WorldQueries&, const TargetQueries&);
    // Takes hold of a held object where it is now.
    void anchorHand(int hand, Vec3 centre);
    // What a held target turns with: an object the wrist, a character only
    // the player.
    Quat holdFrame(int hand) const {
        return grabs_[hand].kind == TargetKind::Character ? hands_[hand].heading : hands_[hand].turn;
    }
    // How long a yanked target's arc to `hold` takes: as long as a straight
    // flight at `speed`, or longer and higher where the world is in the way.
    float planYank(Vec3 from, Vec3 hold, Vec3 holdVelocity, float speed, float radius, std::uint64_t target,
                   const WorldQueries&, const TargetQueries&) const;
    GrabConfig config_;
    std::array<Grab, 2> grabs_{};
    std::array<HandState, 2> hands_{};
    std::vector<GrabEvent> events_;
    std::vector<TargetCommand> pending_; // throws, sent with the next step
    // The player's velocity at the latest sample: a yank's arc is aimed where
    // the hand is carried, not where the pulling gesture itself would take it.
    Vec3 playerVelocity_{};
};
// How far a sphere lies off a ray, in radians: 0 when the ray passes through
// it; infinity behind the origin or starting beyond `distance`.
float rayMiss(Vec3 origin, Vec3 direction, float distance, Vec3 centre, float radius);
// The launch velocity, at the speed of `velocity`, whose arc from `from`
// passes through `target` under `gravity`: the flatter of the two arcs, or a
// straight line where the speed cannot reach. Nothing when `target` lies more
// than `cone` radians from the direction of `velocity`.
std::optional<Vec3> aimThrow(Vec3 from, Vec3 velocity, Vec3 target, float cone, float gravity);
// The launch velocity whose arc from `from` reaches `to` after `time`.
Vec3 arcVelocity(Vec3 from, Vec3 to, float time, Vec3 gravity);

// Strikes. A target the webs fling or throw hurts what it strikes and is hurt
// by it; in the game through its damage system (game_grab). These say when
// and how hard. Damage is in the game's hit points before its own difficulty
// scaling, which about doubled it on the normal setting (October 8: 3 took 6
// of a street thug's 60).
struct StrikeConfig {
    // A flying target struck something when it kept less than `kept` of the
    // speed it was given (by the web, or by its flight under gravity), from
    // impactSpeed up. A flight let go of that the game ends (it lands the
    // target) at landSpeed or faster struck the ground.
    float impactSpeed = 7, kept = .45f, landSpeed = 8;
    // A target flying at strikeSpeed or faster strikes a standing character
    // its sphere touches: from his feet up to characterHeight, within
    // characterRadius of his axis.
    float strikeSpeed = 6, characterHeight = 1.8f, characterRadius = .35f;
    // A blow does minDamage at its threshold speed and damagePerSpeed more
    // for each metre per second beyond it, up to maxDamage. An impact from
    // knockdownSpeed up knocks the one flying down (slower, he staggers); a
    // character struck by a flying body is knocked down, or flung from
    // flingSpeed (the game's kFlyBack with an impulse).
    float minDamage = 2, damagePerSpeed = .7f, maxDamage = 15;
    float knockdownSpeed = 14, flingSpeed = 9;
    // After a blow, a target is not hurt again for this long.
    float cooldown = .8f;
};
struct StrikeBlow {
    float damage{};
    int knockback{}; // the game's levels: 2 kStagger, 4 kKnockdown, 5 kFlyBack
    float knockbackAmount{};
    bool fling{}; // with an impact impulse: the game flings the one it hits
};
// The speed a flying target lost to what it struck: it flew at `before`
// metres per second and moves at `now`. 0 when it struck nothing (it flew
// slower than impactSpeed, or kept `kept` of its speed).
float impactLoss(float before, float now, const StrikeConfig& = {});
// The blow to a target that struck something at `speed` (the speed it lost,
// or the speed it landed at).
StrikeBlow impactBlow(float speed, const StrikeConfig& = {});
// The blow a target flying at `speed` deals a character it strikes.
StrikeBlow strikeBlow(float speed, const StrikeConfig& = {});
// Whether a sphere of `radius` at `centre` touches a character standing with
// his feet at `feet`.
bool touches(Vec3 centre, float radius, Vec3 feet, const StrikeConfig& = {});

// Pulls. A character the webs pull in is knocked off his feet into a flight
// (in the game, its own flung reaction) that starts with a launch to the
// hand; one a web only keeps from walking off stays on his feet (game_grab).
struct PullConfig {
    // A web pulls him in when it is `stretch` shorter than his distance from
    // the hand (a reel winds it in; a hand pulls away faster than he follows)
    // or the hand moves away from him at `speed`; a yank's jerk always does.
    // In the session of October 8, 15:36, every taut web knocked thugs, as
    // the hand began its yank, and they dropped where they stood.
    float stretch = .25f, speed = 3;
    // A pull that is no yank launches him onto an arc to the hand at
    // launchSpeed (the reel's), taking minLaunchTime to maxLaunchTime (a
    // yank's longest flight).
    float launchSpeed = 12, minLaunchTime = .25f, maxLaunchTime = 2.5f;
};
// Whether the command pulls a character at `position` in.
bool pullsIn(const TargetCommand&, Vec3 position, const PullConfig& = {});
// The velocity that pull launches him with: a yank's jerk keeps its own arc,
// a web an arc to its hand (between both hands, for two). Nothing for a
// command that pulls from no hand.
Vec3 pullLaunch(const TargetCommand&, Vec3 position, Vec3 gravity, const PullConfig& = {});
} // namespace spidy
