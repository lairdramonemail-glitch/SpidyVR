// Spider-Man's own body in VR: the hero's joints, turned right after the
// game's animation writes them (native_body.hpp, body_ik.hpp).
#include "spidy/native_body.hpp"
#include "spidy/body_ik.hpp"
#include "spidy/game_fp.hpp"
#include "spidy/guard_pose.hpp"
#include "spidy/native_appearance.hpp"
#include <MinHook.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <string>
#include <vector>
#include <windows.h>
using namespace spidy;
using native_body::Command;
using native_body::Status;
extern "C" {
__declspec(dllexport) Status SpidyBodyData;
__declspec(dllexport) native_body::Poses SpidyBodyPoses;
__declspec(dllexport) native_body::Forearms SpidyForearms;
}
namespace {
// The pose job's writer and the local-to-model conversion it calls
// (out, local pose, joints, count), which also builds the rest pose here.
using PoseWriter = float (*)(float*, void*);
using ToModel = float (*)(float*, const void*, const void*, uint32_t);
uintptr_t base{};
std::atomic<uintptr_t> record{};
PoseWriter originalWriter{};
void* writerHook{};
bool hooked{};
std::atomic<bool> enabled{};
SRWLOCK lifecycle = SRWLOCK_INIT, commandLock = SRWLOCK_INIT, solveLock = SRWLOCK_INIT,
        statusLock = SRWLOCK_INIT, forearmLock = SRWLOCK_INIT, fingerLock = SRWLOCK_INIT;
// The player's live fingers (native_body::fingers), and when they were given.
Fingers liveFingers[2]{};
uint64_t fingersAt{};
std::atomic<bool> crouchingNow{};
Command command{};
uint64_t commandDeadline{};
// The probe's joint roles for a rig of `overrideJoints` joints (0: none).
struct Roles {
    uint32_t magic, version, bytes, joints;
    int16_t pelvis, head, eyes[2];
    int16_t spineCount, neckCount, spine[8], neck[8];
    int16_t arms[2][6]; // clavicle, upper, lower, hand, finger, thumb
    int16_t legs[2][3]; // upper, lower, foot
};
static_assert(sizeof(Roles) == 96);
Roles roles{};
// The hero's rigs as the body uses them (solveLock). Pose jobs for the hero's
// joints may name more than one rig: in a headset session (October 6) the
// body's blend restarted from nothing every frame or two, for seconds at a
// time, during the game's own landings, ledge climbs and jumps, and only a
// change of rig did that. Each rig keeps an entry, read again when it names
// other tables than when it was read (freed and reused) or the probe's roles
// change; the body's state is the player's and stays across rigs.
struct Cache {
    uintptr_t rig{}, table{}, restTable{}; // the rig, its joints and rest pose when read
    uint32_t count{}, rolesSerial{};
    uint64_t used{};
    uint32_t joints{}; // as read, 0 if it could not be
    body::Rig ik;
    std::vector<float> rest; // for the probe's capture
    std::vector<int16_t> under[2]; // each arm's joints, from the upper arm to the fingertips
    uint32_t problem = native_body::noRig;
};
std::array<Cache, 4> caches;
std::atomic<uint64_t> armlessAt{}; // when his own arms were last to be away
uint64_t cacheUses{};
std::atomic<uint32_t> rolesSerial{1};
body::State state;
body::Targets lastTargets;
// The body's turn away from the wall at the last solve (crawlOutwardWeight),
// for the XR thread, which must not wait out a solve for it.
std::atomic<float> outwardWeight{};
// The hero's instance and rig at the previous hero job (solveLock): another
// instance is another actor, and the body starts over on it.
uintptr_t lastInstance{}, lastRig{};
uint32_t rigSwitches{};
// The hero actor's heading in the world at the last solve (solveLock): the
// body's yaw is the model's, and turns back by as much as the actor turns.
float actorHeading{};
bool actorHeadingSet{};
// The proportions of the rig the body last used (solveLock), for the T-pose
// calibration.
body_calibration::Proportions heroProportions{};
bool heroProportionsSet{};
// The tracking space's yaw at the last command the body followed.
float trackingYaw{};
bool trackingYawSet{};
LARGE_INTEGER lastSolve{}, frequency{};
std::atomic<bool> captureWanted{};
// The hero's instance turn at its latest pose job, for the render's check
// (solveLock).
float jobRows[9]{};
bool jobRowsSet{};
std::atomic<uint32_t> heroJobsThisFrame{};
// When the body last changed the hero's joints (GetTickCount64), and whether
// it changed the latest hero job's: the eyes may show the hero only while it
// does. A job it left alone (a rig it cannot use) shows the game's pose and
// head, whatever an earlier job of the frame did.
std::atomic<uint64_t> lastDrawn{};
std::atomic<bool> latestSolved{};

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
uintptr_t pointer(uintptr_t p) {
    uintptr_t v{};
    read(p, &v, sizeof(v));
    return v;
}
bool entry(uintptr_t rva, const unsigned char* expected, size_t n) {
    unsigned char b[32]{};
    return n <= sizeof(b) && read(base + rva, b, n) && !std::memcmp(b, expected, n);
}
template <class F> void publish(F change) {
    AcquireSRWLockExclusive(&statusLock);
    InterlockedIncrement64(&SpidyBodyData.sequence);
    change(SpidyBodyData);
    InterlockedIncrement64(&SpidyBodyData.sequence);
    ReleaseSRWLockExclusive(&statusLock);
}
// The game's name hash (1bb88d0): CRC-32 table steps seeded with 0xedb88320,
// no final inversion.
uint32_t nameHash(const char* name) {
    static const auto table = [] {
        std::array<uint32_t, 256> t{};
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k)
                c = c & 1 ? (c >> 1) ^ 0xedb88320u : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    uint32_t c = 0xedb88320u;
    for (; *name; ++name)
        c = table[(c ^ static_cast<uint8_t>(*name)) & 0xff] ^ (c >> 8);
    return c;
}
struct RigData {
    std::vector<int16_t> parent;
    std::vector<uint32_t> hash;
    std::vector<float> rest; // model space, the layout body_ik works on
};
// The game's conversion of a local pose to model space, guarded.
bool toModel(float* out, uintptr_t local, uintptr_t joints, uint32_t count) {
    __try {
        reinterpret_cast<ToModel>(base + 0x1600770)(out, reinterpret_cast<const void*>(local),
                                                    reinterpret_cast<const void*>(joints), count);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// Reads the rig's joints and builds its rest pose with the game's own
// conversion. A root (parent -1) is placed from the matrix before the first
// joint, which must be the identity.
bool readRig(uintptr_t rig, RigData& out, uint32_t most = native_body::maxJoints) {
    uint16_t count{};
    const auto joints = pointer(rig + 8), rest = pointer(rig + 0x18);
    if (!read(rig + 2, &count, 2) || !count || count > most || !joints || !rest)
        return false;
    std::vector<uint8_t> table(count * 16ull);
    if (!read(joints, table.data(), table.size()))
        return false;
    out.parent.resize(count);
    out.hash.resize(count);
    for (uint32_t j = 0; j < count; ++j) {
        std::memcpy(&out.parent[j], &table[j * 16], 2);
        std::memcpy(&out.hash[j], &table[j * 16 + 8], 4);
        if (out.parent[j] >= static_cast<int>(j) || out.parent[j] < -1)
            return false; // the conversion needs parents before children
    }
    std::vector<float> model((count + 1) * 16ull);
    const float identity[16]{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    std::memcpy(model.data(), identity, sizeof(identity));
    if (!toModel(model.data() + 16, rest, joints, count))
        return false;
    out.rest.assign(model.begin() + 16, model.end());
    for (const float v : out.rest)
        if (!std::isfinite(v))
            return false;
    return true;
}
int byName(const RigData& rig, std::initializer_list<const char*> names) {
    for (const auto* name : names) {
        const auto h = nameHash(name);
        for (size_t j = 0; j < rig.hash.size(); ++j)
            if (rig.hash[j] == h)
                return static_cast<int>(j);
    }
    return -1;
}
// The joints from `from` (exclusive) up to `to` (inclusive) along the
// parents, bottom first; empty when `to` is not under `from`.
std::vector<int16_t> chain(const RigData& rig, int from, int to) {
    std::vector<int16_t> out;
    for (int j = to; j >= 0 && j != from; j = rig.parent[j]) {
        out.push_back(static_cast<int16_t>(j));
        if (out.size() > rig.parent.size())
            return {};
        if (rig.parent[j] < 0)
            return {};
    }
    std::reverse(out.begin(), out.end());
    return out;
}
// Roles from the probe's override, or from the rig's joint names.
uint32_t identify(const RigData& data, body::Rig& rig) {
    rig = {};
    rig.parent = data.parent;
    const int n = static_cast<int>(data.parent.size());
    if (roles.joints && roles.joints == static_cast<uint32_t>(n)) {
        rig.pelvis = roles.pelvis;
        rig.head = roles.head;
        rig.eyes[0] = roles.eyes[0];
        rig.eyes[1] = roles.eyes[1];
        rig.spine.assign(roles.spine, roles.spine + std::clamp<int>(roles.spineCount, 0, 8));
        rig.neck.assign(roles.neck, roles.neck + std::clamp<int>(roles.neckCount, 0, 8));
        for (int i = 0; i < 2; ++i) {
            const auto* a = roles.arms[i];
            rig.arms[i] = {a[0], a[1], a[2], a[3], a[4], a[5]};
            rig.legs[i] = {roles.legs[i][0], roles.legs[i][1], roles.legs[i][2]};
        }
        return native_body::none;
    }
    // The hero's rig (Spider-Man Remastered 4.0630, every suit tried so far;
    // tools/probe_game_body.py lists it): a_body is the root of the body,
    // with the pelvis (and under it the legs) and the spine as its children.
    // Fingers A to D run index to little finger; B_B is the middle knuckle.
    // The body never moves the rig's other roots (fx_root, sync, the IK
    // targets, cameraTarget, aimTarget), which gameplay reads.
    rig.pelvis = byName(data, {"a_body", "pelvis"});
    rig.head = byName(data, {"head"});
    const int chest = byName(data, {"chest"});
    const char* side[2] = {"LF_", "RT_"};
    for (int i = 0; i < 2; ++i) {
        const std::string s = side[i];
        auto named = [&](std::initializer_list<const char*> names) {
            for (const auto* name : names)
                if (const int j = byName(data, {(s + name).c_str()}); j >= 0)
                    return j;
            return -1;
        };
        rig.arms[i] = {named({"clavicle"}), named({"uparm"}), named({"loarm"}), named({"wrist"}),
                       named({"finger_B_B"}), named({"thumb_A"})};
        rig.legs[i] = {named({"upleg"}), named({"loleg"}), named({"foot"})};
        rig.eyes[i] = named({"middle_eye_deform"});
        // Fingers A (index) to D (little), from the base in the palm to the
        // end past the tip; the thumb likewise.
        for (const char* finger : {"A", "B", "C", "D"}) {
            std::vector<int16_t> chain;
            for (const char* joint : {"_A", "_B", "_C", "_D", "_D_end"})
                if (const int j = named({(std::string("finger_") + finger + joint).c_str()}); j >= 0)
                    chain.push_back(static_cast<int16_t>(j));
            if (chain.size() >= 4) // the enemies' end at the tip's own joint
                rig.arms[i].fingers.push_back(chain);
        }
        for (const char* joint : {"thumb_A", "thumb_B", "thumb_C", "thumb_C_end"})
            if (const int j = named({joint}); j >= 0)
                rig.arms[i].thumbChain.push_back(static_cast<int16_t>(j));
        if (rig.arms[i].thumbChain.size() < 3)
            rig.arms[i].thumbChain.clear();
    }
    if (rig.pelvis < 0 || rig.head < 0 || chest < 0)
        return native_body::unknownRig;
    rig.spine = chain(data, rig.pelvis, chest);
    rig.neck = chain(data, chest, data.parent[rig.head]);
    if (rig.spine.empty() || (data.parent[rig.head] != chest && rig.neck.empty()))
        return native_body::unknownRig;
    for (const auto& a : rig.arms)
        if (a.upper < 0 || a.lower < 0 || a.hand < 0 || a.finger < 0)
            return native_body::unknownRig;
    for (const auto& l : rig.legs)
        if (l.upper < 0 || l.lower < 0 || l.foot < 0)
            return native_body::unknownRig;
    return native_body::none;
}
// Which way the actor faces about the world's up (its forward row, or, facing
// straight up or down, its left one), radians.
float heading(const float* m) {
    const float fx = m[8], fz = m[10];
    if (fx * fx + fz * fz > .09f)
        return std::atan2(fx, fz);
    return std::atan2(m[0], m[2]) - 1.5707963f;
}
// The hero instance's model axes in world (rows of its transform), as a
// rotation; false unless they are one.
bool instanceTurn(const float* m, Quat& out) {
    Vec3 axes[3];
    for (int r = 0; r < 3; ++r) {
        axes[r] = {m[r * 4], m[r * 4 + 1], m[r * 4 + 2]};
        if (!finite(axes[r]) || std::abs(length(axes[r]) - 1) > .02f)
            return false;
    }
    if (dot(axes[0], cross(axes[1], axes[2])) < .9f)
        return false;
    out = body::fromAxes(axes[0], axes[1], axes[2]);
    return true;
}
// The cache entry of a rig (solveLock): found, or read into the entry the rig
// had, an unused one, or the one used longest ago.
Cache& rigEntry(uintptr_t rig) {
    uint16_t count{};
    const uintptr_t table = pointer(rig + 8), restTable = pointer(rig + 0x18);
    read(rig + 2, &count, sizeof(count));
    const uint32_t serial = rolesSerial.load();
    Cache* slot = &caches[0];
    for (auto& c : caches) {
        if (c.rig == rig && c.table == table && c.restTable == restTable && c.count == count &&
            c.rolesSerial == serial) {
            c.used = ++cacheUses;
            return c;
        }
        if (slot->rig != rig && (c.rig == rig || c.used < slot->used))
            slot = &c;
    }
    Cache& entry = *slot;
    entry = {};
    entry.rig = rig;
    entry.table = table;
    entry.restTable = restTable;
    entry.count = count;
    entry.rolesSerial = serial;
    entry.used = ++cacheUses;
    RigData data;
    if (!rig || !readRig(rig, data)) {
        entry.problem = native_body::noRig;
    } else {
        entry.joints = static_cast<uint32_t>(data.parent.size());
        entry.problem = identify(data, entry.ik);
        if (!entry.problem && !body::prepare(entry.ik, data.rest))
            entry.problem = native_body::badRest;
        entry.rest = data.rest;
        for (int i = 0; i < 2; ++i)
            if (const int upper = entry.ik.arms[i].upper; upper >= 0) {
                std::vector<bool> of(data.parent.size());
                of[upper] = true;
                for (size_t j = upper; j < data.parent.size(); ++j)
                    if (of[j] || (data.parent[j] >= 0 && of[data.parent[j]])) {
                        of[j] = true;
                        entry.under[i].push_back(static_cast<int16_t>(j));
                    }
            }
    }
    return entry;
}
void solveHero(float* out, uintptr_t job, uintptr_t instance) {
    const auto rig = pointer(job + 0x28);
    float transform[16]{};
    Quat toWorld{};
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    AcquireSRWLockExclusive(&solveLock);
    const auto started = now;
    if (instance != lastInstance) {
        state = {};
        actorHeadingSet = trackingYawSet = false;
        lastInstance = instance;
        lastRig = 0;
    }
    if (rig != lastRig) {
        rigSwitches += lastRig != 0;
        lastRig = rig;
    }
    const Cache& cache = rigEntry(rig);
    if (!cache.problem && cache.ik.ready)
        game_fp::setHeadAxes(cache.ik.headForward, cache.ik.headUp, cache.ik.eyesFromHead);
    Command wanted{};
    AcquireSRWLockShared(&commandLock);
    wanted = command;
    const bool live = GetTickCount64() < commandDeadline;
    ReleaseSRWLockShared(&commandLock);
    const bool on = live && (wanted.flags & native_body::bodyOn);
    uint32_t problem = cache.problem;
    const bool turned = read(instance, transform, sizeof(transform)) && instanceTurn(transform, toWorld);
    if (!problem && !turned)
        problem = native_body::badInstance;
    body::Result result;
    float scale = 1, armScale = 1;
    const bool capture = captureWanted.exchange(false);
    const uint32_t joints = cache.joints;
    if (capture && joints <= native_body::maxJoints)
        std::memcpy(SpidyBodyPoses.game, out, joints * 64ull);
    if (turned) {
        // The actor turned under the body since the last job: the body keeps
        // facing the same way in the world.
        const float facing = heading(transform);
        if (actorHeadingSet)
            body::turnState(state, -std::remainder(facing - actorHeading, 6.2831853f));
        actorHeading = facing;
        actorHeadingSet = true;
    }
    if (on && std::isfinite(wanted.trackingYaw)) {
        // A snap turn turns the player, the body with it.
        if (trackingYawSet)
            body::turnState(state, std::remainder(wanted.trackingYaw - trackingYaw, 6.2831853f));
        trackingYaw = wanted.trackingYaw;
        trackingYawSet = true;
    }
    if (!problem && (on || state.weight > 0)) {
        if (on) {
            // World axes relative to the feet into the hero's model space.
            const Quat toModel = toWorld.conjugate();
            const bool standing = (wanted.flags & native_body::standing) != 0 && finite(wanted.standUp) &&
                                  length(wanted.standUp) > .5f && finite(wanted.floor);
            body::Targets t;
            t.head = true;
            t.airborne = wanted.flags & native_body::airborne;
            t.wallRun = wanted.version >= 12 && native_body::wallRunCommand(wanted) &&
                        native_body::validCrawl(wanted);
            if (t.wallRun) {
                t.runNormal = toModel.rotate(wanted.crawlNormal);
                t.runAhead = toModel.rotate(wanted.crawlAhead);
                t.runPhase = wanted.crawlPhase; t.runSpeed = wanted.crawlMotion;
                t.runTorsoAngle = wanted.version >= 14 ? wanted.crawlDistance : .85f;
                if (wanted.version >= 15) {
                    const Vec3 tuning = native_body::runTuning(wanted);
                    t.runBank = tuning.x; t.runLean = tuning.y; t.runStride = tuning.z;
                }
            }
            // The player's up, as he stands: the world's, or the surface the
            // view stands him on, whatever the hero's own frame does there -
            // turned onto it by the game's crawl, upright in the air Spidy's
            // own wall holds him in. The body stands with the player: taking
            // the actor's frame for it on the crawl and the view's turn on
            // top of that laid the body a quarter turn off, along the wall in
            // front of him ("still body in front of me", October 14).
            t.up = toModel.rotate(standing ? normalized(wanted.standUp) : Vec3{0, 1, 0});
            // And the game's legs are no stance there - the crawl's, splayed
            // on the wall, or the air pose: the feet are planted on that
            // surface under the hips instead.
            t.plant = standing;
            t.floor = standing ? toModel.rotate(wanted.floor) : Vec3{};
            if (t.wallRun) t.floor = toModel.rotate(wanted.floor);
            t.kneel = standing && (wanted.flags & native_body::kneel);
            t.low = t.kneel && crouchingNow.load(std::memory_order_relaxed);
            t.kick = native_body::kickCommand(wanted) && finite(wanted.kick);
            t.kickAt = t.kick ? toModel.rotate(wanted.kick) : Vec3{};
            t.surfaceHands = wanted.version >= 10 && (wanted.flags & native_body::ventHands);
            if (t.surfaceHands) {
                t.surfaceNormal = toModel.rotate(wanted.crawlNormal);
                t.surfacePoint = toModel.rotate(wanted.floor);
                t.crawlHands = native_body::crawlHandMask(wanted.flags);
                t.crawlTouches = native_body::crawlTouchMask(wanted.flags);
            }
            t.crawl = (wanted.flags & native_body::crawl) && native_body::validCrawl(wanted);
            if (t.crawl) {
                t.floor = toModel.rotate(wanted.floor);
                t.crawlNormal = toModel.rotate(wanted.crawlNormal);
                t.crawlAhead = toModel.rotate(wanted.crawlAhead);
                t.crawlStep = toModel.rotate(wanted.crawlStep);
                t.crawlPhase = wanted.crawlPhase;
                t.crawlMotion = wanted.version >= 6 ? wanted.crawlMotion : 0.f;
                t.crawlPlanted = wanted.flags & native_body::crawlPlanted;
                t.crawlOrigin = wanted.crawlOrigin;
                t.crawlModelToWorld = toWorld;
                t.crawlHandSync = wanted.flags & native_body::crawlHandSync;
                t.crawlHands = native_body::crawlHandMask(wanted.flags);
                t.crawlTouches = native_body::crawlTouchMask(wanted.flags);
                t.crawlTurnAway = wanted.flags & native_body::crawlTurnAway;
                t.crawlReachTurn = t.crawlTurnAway;
                t.crawlStrokes = {wanted.crawlStrokes[0], wanted.crawlStrokes[1]};
                t.crawlDistance = wanted.version >= 9 ? wanted.crawlDistance : 0.f;
            }
            t.eyes = toModel.rotate(wanted.eyes);
            t.facing = toModel * wanted.facing;
            if (const Quat tilt = wanted.tilt; tilt.x != 0 || tilt.y != 0 || tilt.z != 0)
                t.tilt = toModel * tilt * toWorld;
            for (int i = 0; i < 2; ++i) {
                const auto& h = wanted.hands[i];
                t.hands[i] = {h.tracked != 0, toModel.rotate(h.grip), toModel * h.orientation, h.fist,
                              wanted.shoot[i]};
                AcquireSRWLockShared(&fingerLock);
                if (GetTickCount64() - fingersAt < 250) {
                    const auto& f = liveFingers[i];
                    t.hands[i].live = true;
                    std::copy(std::begin(f.curl), std::end(f.curl), std::begin(t.hands[i].curl));
                    t.hands[i].thumb = f.thumb;
                    t.hands[i].aside = f.aside;
                    t.hands[i].along = f.along;
                    t.hands[i].round = f.round;
                }
                ReleaseSRWLockShared(&fingerLock);
            }
            lastTargets = t;
        }
        body::Config config;
        config.hideHead = wanted.flags & native_body::hideHead;
        config.handOrientation = wanted.flags & native_body::handTurn;
        // The player's size: their T-pose calibration's eye height and arm,
        // or the headset's running height and the hero's own arms.
        heroProportions = body_calibration::proportions(cache.ik);
        heroProportionsSet = true;
        if (wanted.height > 1 && wanted.height < 2.5f && cache.ik.eyeHeight > 1)
            scale = wanted.flags & native_body::calibrated
                        ? body_calibration::bodyScale(wanted.height, heroProportions)
                        : std::clamp(wanted.height / cache.ik.eyeHeight, .85f, 1.2f);
        armScale = body_calibration::armScale(wanted.armLength, scale, heroProportions);
        const float dt = lastSolve.QuadPart ? static_cast<float>(now.QuadPart - lastSolve.QuadPart) / frequency.QuadPart
                                            : 0.f;
        lastSolve = now;
        body::Pose pose(out, static_cast<int>(joints));
        result = body::solve(pose, cache.ik, lastTargets, config, state, on, dt, scale, armScale);
        // MODEL FOREARM: each arm as this solve left it, in world axes.
        native_body::Forearms arms;
        for (int i = 0; i < 2; ++i) {
            const auto& a = cache.ik.arms[i];
            auto& f = arms.arms[i];
            if (!result.solved || !on || a.lower < 0 || a.hand < 0 || a.lower >= static_cast<int>(joints) ||
                a.hand >= static_cast<int>(joints))
                continue;
            f.elbow = toWorld.rotate(pose.position(a.lower));
            f.wrist = toWorld.rotate(pose.position(a.hand));
            const Vec3 palm = cache.ik.handPalm[i];
            f.palm = length(palm) > .5f ? normalized(toWorld.rotate(pose.direction(a.hand, palm))) : Vec3{};
            f.grip = wanted.hands[i].orientation;
            f.handError = result.handError[i];
            f.valid = wanted.hands[i].tracked && finite(f.elbow) && finite(f.wrist) &&
                      length(f.wrist - f.elbow) > 1e-3f;
        }
        const Quat tilt = wanted.tilt;
        arms.tilted = tilt.x != 0 || tilt.y != 0 || tilt.z != 0;
        AcquireSRWLockExclusive(&forearmLock);
        InterlockedIncrement64(&SpidyForearms.sequence);
        arms.sequence = SpidyForearms.sequence;
        arms.job = SpidyForearms.job + 1;
        SpidyForearms = arms;
        InterlockedIncrement64(&SpidyForearms.sequence);
        ReleaseSRWLockExclusive(&forearmLock);
    } else {
        lastSolve = now;
    }
    if (capture && joints <= native_body::maxJoints) {
        InterlockedIncrement64(&SpidyBodyPoses.sequence);
        SpidyBodyPoses.joints = joints;
        SpidyBodyPoses.rig = rig;
        SpidyBodyPoses.instance = instance;
        SpidyBodyPoses.out = reinterpret_cast<uintptr_t>(out);
        ++SpidyBodyPoses.captured;
        std::memcpy(SpidyBodyPoses.transform, transform, sizeof(transform));
        std::memcpy(SpidyBodyPoses.body, out, joints * 64ull);
        if (cache.rest.size() == joints * 16ull)
            std::memcpy(SpidyBodyPoses.rest, cache.rest.data(), joints * 64ull);
        InterlockedIncrement64(&SpidyBodyPoses.sequence);
    }
    // The black suit's tendrils are his arms: his own end at the shoulder.
    if (GetTickCount64() - armlessAt.load(std::memory_order_relaxed) < 200)
        for (const auto& under : cache.under)
            for (const int16_t j : under) {
                if (static_cast<uint32_t>(j) >= joints)
                    continue;
                float* m = out + j * 16;
                const float* at = out + under.front() * 16;
                for (int k = 0; k < 11; ++k)
                    m[k] *= .002f;
                m[12] = at[12];
                m[13] = at[13];
                m[14] = at[14];
            }
    if (turned) {
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 3; ++c)
                jobRows[r * 3 + c] = transform[r * 4 + c];
        jobRowsSet = true;
    }
    if (result.solved && on)
        lastDrawn = GetTickCount64();
    outwardWeight = lastTargets.crawl && lastTargets.crawlTurnAway && state.crawlTurn.ready()
                        ? state.crawlTurn.outwardWeight(state.crawlTurn.angle())
                        : 0.f;
    latestSolved = result.solved && on;
    const uint32_t switches = rigSwitches;
    LARGE_INTEGER finished{};
    QueryPerformanceCounter(&finished);
    ReleaseSRWLockExclusive(&solveLock);
    ++heroJobsThisFrame;
    publish([&](Status& d) {
        ++d.heroJobs;
        d.solved += result.solved;
        d.problem = problem;
        d.joints = joints;
        d.rig = rig;
        d.rigSwitches = switches;
        d.instance = instance;
        d.state = problem ? native_body::failed : result.solved ? native_body::active : native_body::waiting;
        d.weight = result.weight;
        d.scale = scale;
        d.armScale = armScale;
        d.calibrated = (wanted.flags & native_body::calibrated) != 0;
        d.yaw = result.yaw;
        d.grounded = result.grounded;
        d.handError[0] = result.handError[0];
        d.handError[1] = result.handError[1];
        d.headError = result.headError;
        d.solveMs += static_cast<double>(finished.QuadPart - started.QuadPart) * 1000 / frequency.QuadPart;
    });
}
// ---- the guarding enemy's pose (guard_pose.hpp)
// ----------------------------------------------------------------- The headset side posts what each enemy is
// doing (native_body::guardPose); every pose job whose joints are an enemy's with a cue puts his arms up /
// swings his arm after the game has written them. The cues are few and short.
SRWLOCK guardLock = SRWLOCK_INIT;
guard_pose::Table guardTable;      // under guardLock
std::atomic<uint32_t> guardLive{}; // cues with something to show: the check every pose job makes first
std::atomic<uint32_t> guardPosts{}, guardMatched{}, guardPosed{}, guardWarned{};
// The rigs the cues' enemies have been read as (under guardLock): the key is what the rig's table pointers
// said when it was read. A rig that could not be posed stays in, with its reason, so it is not read again
// every job.
struct GuardRig {
    uintptr_t rig{}, table{}, restTable{};
    uint32_t count{};
    uint64_t used{};
    std::shared_ptr<const guard_pose::Rig> data;
};
std::array<GuardRig, 8> guardRigs;
uint64_t guardRigUses{};

double secondsNow() {
    static const double hz = [] {
        LARGE_INTEGER f{};
        QueryPerformanceFrequency(&f);
        return static_cast<double>(f.QuadPart);
    }();
    LARGE_INTEGER t{};
    QueryPerformanceCounter(&t);
    return hz > 0 ? static_cast<double>(t.QuadPart) / hz : 0.;
}
// The enemy's rig as the pose needs it: null when it cannot be posed (the reason goes to the log once).
std::shared_ptr<const guard_pose::Rig> guardRigOf(uintptr_t rig) {
    uint16_t count{};
    read(rig + 2, &count, sizeof(count));
    const uintptr_t table = pointer(rig + 8), restTable = pointer(rig + 0x18);
    AcquireSRWLockShared(&guardLock);
    for (const auto& g : guardRigs)
        if (g.rig == rig && g.table == table && g.restTable == restTable && g.count == count) {
            auto found = g.data;
            ReleaseSRWLockShared(&guardLock);
            return found;
        }
    ReleaseSRWLockShared(&guardLock);
    RigData data;
    std::shared_ptr<const guard_pose::Rig> made;
    guard_pose::Why why = guard_pose::Why::shape;
    if (readRig(rig, data, 1024)) {
        auto fresh = std::make_shared<guard_pose::Rig>();
        why = guard_pose::prepare(*fresh, data.parent, data.hash, data.rest);
        if (why == guard_pose::Why::ok)
            made = fresh;
    }
    char line[160];
    std::snprintf(line, sizeof(line), "guard pose: a rig of %u joints %s", static_cast<unsigned>(count),
                  made ? "can be posed" : guard_pose::whyName(why));
    game_fp::note(line);
    AcquireSRWLockExclusive(&guardLock);
    GuardRig* slot = &guardRigs[0];
    for (auto& g : guardRigs)
        if (g.used < slot->used)
            slot = &g;
    *slot = {rig, table, restTable, count, ++guardRigUses, made};
    ReleaseSRWLockExclusive(&guardLock);
    return made;
}
bool poseGuarded(float* joints, const guard_pose::Rig* rig, const guard_pose::Eval& eval) {
    __try {
        return guard_pose::apply(joints, *rig, eval);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// A pose job: if its joints are those of an enemy with a cue, pose them.
void guardPoseJob(float* out, uintptr_t job) {
    if (!guardLive.load(std::memory_order_relaxed))
        return;
    const double now = secondsNow();
    std::array<guard_pose::Table::Slot, guard_pose::Table::slots> cues;
    AcquireSRWLockShared(&guardLock);
    const size_t n = guardTable.live(now, cues);
    ReleaseSRWLockShared(&guardLock);
    if (!n) {
        AcquireSRWLockExclusive(&guardLock);
        guardLive = static_cast<uint32_t>(guardTable.prune(now));
        ReleaseSRWLockExclusive(&guardLock);
        return;
    }
    for (size_t i = 0; i < n; ++i) {
        const uintptr_t entity = pointer(cues[i].record);
        if (!entity || pointer(entity + 0xd8) != reinterpret_cast<uintptr_t>(out))
            continue;
        guardMatched.fetch_add(1, std::memory_order_relaxed);
        const uintptr_t rigAt = pointer(job + 0x28);
        if (!rigAt)
            return;
        const auto rig = guardRigOf(rigAt);
        const guard_pose::Eval eval = guard_pose::evaluate(cues[i].cue, now);
        if (rig && eval.any() && poseGuarded(out, rig.get(), eval))
            guardPosed.fetch_add(1, std::memory_order_relaxed);
        return; // a job is one skeleton
    }
}
// ---- enemies' limbs in the player's hands (limbs.hpp)
// Which rig wrote the joints at an address lately: every pose job notes its
// own, one slot by the address, and the grab asks only as a hand closes.
struct PoseNote {
    std::atomic<uintptr_t> out{}, rig{};
};
std::array<PoseNote, 1024> poseNotes;
size_t noteOf(uintptr_t out) {
    return (out >> 6 ^ out >> 14 ^ out >> 22) & 1023;
}
SRWLOCK limbLock = SRWLOCK_INIT;
struct LimbRig {
    uintptr_t rig{}, table{}, restTable{};
    uint32_t count{};
    uint64_t used{};
    std::shared_ptr<const limbs::Rig> data;
};
std::array<LimbRig, 64> limbRigs; // under limbLock
uint64_t limbRigUses{};
struct LimbSlot {
    limbs::Hold hold;
    limbs::State state;
    double held = -1e9, posed = -1e9; // when he was last held, and last posed
};
std::array<LimbSlot, limbs::most * 2> limbSlots; // under limbLock
std::atomic<uint32_t> limbLive{};
constexpr double limbLease = .2, limbFade = .6;
std::shared_ptr<const limbs::Rig> limbRigOf(uintptr_t rig) {
    uint16_t count{};
    read(rig + 2, &count, sizeof(count));
    const uintptr_t table = pointer(rig + 8), restTable = pointer(rig + 0x18);
    AcquireSRWLockExclusive(&limbLock);
    for (auto& g : limbRigs)
        if (g.rig == rig && g.table == table && g.restTable == restTable && g.count == count) {
            g.used = ++limbRigUses;
            auto found = g.data;
            ReleaseSRWLockExclusive(&limbLock);
            return found;
        }
    ReleaseSRWLockExclusive(&limbLock);
    RigData data;
    std::shared_ptr<const limbs::Rig> made;
    auto why = guard_pose::Why::shape;
    bool legs{};
    if (readRig(rig, data, 1024)) {
        auto fresh = std::make_shared<limbs::Rig>();
        why = limbs::prepare(*fresh, data.parent, data.hash, data.rest);
        if (why == guard_pose::Why::ok) {
            legs = fresh->hasLegs;
            made = fresh;
        }
    }
    char line[160];
    std::snprintf(line, sizeof(line), "limbs: a rig of %u joints %s", static_cast<unsigned>(count),
                  !made ? guard_pose::whyName(why) : legs ? "has arms and legs" : "has arms, no legs found");
    game_fp::note(line);
    AcquireSRWLockExclusive(&limbLock);
    LimbRig* slot = &limbRigs[0];
    for (auto& g : limbRigs)
        if (g.used < slot->used)
            slot = &g;
    *slot = {rig, table, restTable, count, ++limbRigUses, made};
    ReleaseSRWLockExclusive(&limbLock);
    return made;
}
bool poseLimbs(float* joints, const limbs::Rig* rig, const limbs::Hold* hold, const limbs::Place& place, float dt,
               limbs::State& state) {
    __try {
        return limbs::pose(joints, *rig, hold, place, dt, state);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// The body the player is in (native_body::ride), under rideLock; its state
// under solveLock.
SRWLOCK rideLock = SRWLOCK_INIT;
struct Ridden {
    uint64_t record{}, until{};
    Command pose;
    Fingers fingers[2]{};
} riddenBody;
body::State riddenState;
uintptr_t riddenInstance{};
float riddenHeading{}, riddenYaw{};
double riddenAt{};
// Posed by the player's own solver. False: a rig it does not know.
bool solveRidden(float* out, uintptr_t rigAt, uint64_t record, const float* m) {
    AcquireSRWLockShared(&rideLock);
    const Ridden his = riddenBody;
    ReleaseSRWLockShared(&rideLock);
    Quat toWorld{};
    if (his.record != record || GetTickCount64() >= his.until || !instanceTurn(m, toWorld))
        return false;
    AcquireSRWLockExclusive(&solveLock);
    const Cache& cache = rigEntry(rigAt);
    bool solved{};
    if (!cache.problem && cache.ik.ready) {
        const auto instance = pointer(record);
        const float facing = heading(m);
        const double now = secondsNow();
        if (instance != riddenInstance || now - riddenAt > 1) {
            riddenState = {};
            riddenInstance = instance;
        } else {
            body::turnState(riddenState, -std::remainder(facing - riddenHeading, 6.2831853f));
            body::turnState(riddenState, std::remainder(his.pose.trackingYaw - riddenYaw, 6.2831853f));
        }
        const float dt = static_cast<float>(std::clamp(now - riddenAt, 0., .05));
        riddenHeading = facing;
        riddenYaw = his.pose.trackingYaw;
        riddenAt = now;
        const Quat toModel = toWorld.conjugate();
        const Vec3 at{m[12], m[13], m[14]};
        body::Targets t;
        t.head = true;
        t.up = toModel.rotate({0, 1, 0});
        t.eyes = toModel.rotate(his.pose.eyes - at);
        t.facing = toModel * his.pose.facing;
        for (int i = 0; i < 2; ++i) {
            const auto& h = his.pose.hands[i];
            const auto& f = his.fingers[i];
            t.hands[i] = {h.tracked != 0, toModel.rotate(h.grip - at), toModel * h.orientation, h.fist, 0.f};
            t.hands[i].live = true;
            std::copy(std::begin(f.curl), std::end(f.curl), std::begin(t.hands[i].curl));
            t.hands[i].thumb = f.thumb;
            t.hands[i].aside = f.aside;
            t.hands[i].along = f.along;
            t.hands[i].round = f.round;
        }
        body::Config config;
        config.hideHead = config.handOrientation = true;
        const auto size = body_calibration::proportions(cache.ik);
        const float scale = cache.ik.eyeHeight > 1 && his.pose.height > 1
                                ? std::clamp(his.pose.height / cache.ik.eyeHeight, .85f, 1.2f) : 1.f;
        body::Pose pose(out, static_cast<int>(cache.joints));
        solved = body::solve(pose, cache.ik, t, config, riddenState, true, dt, scale,
                             body_calibration::armScale(his.pose.armLength, scale, size)).solved;
    }
    static uint32_t told = ~0u;
    const uint32_t problem = cache.problem;
    ReleaseSRWLockExclusive(&solveLock);
    if (told != problem) {
        told = problem;
        char line[96];
        std::snprintf(line, sizeof(line), "takeover: his body %s (%u)", problem ? "is not one the hands can have" : "goes with the player's hands",
                      problem);
        game_fp::note(line);
    }
    return solved;
}
std::atomic<uint32_t> bareHands{};
std::atomic<uint64_t> bareAt{};
// The web shooters he has not put on, gone into his wrists.
void bareJob(float* out, uintptr_t rigAt) {
    const uint32_t hands = bareHands.load(std::memory_order_relaxed);
    if (!hands || !rigAt || GetTickCount64() - bareAt.load(std::memory_order_relaxed) > 250)
        return;
    const auto rig = limbRigOf(rigAt);
    if (!rig)
        return;
    for (unsigned i = 0; i < 2; ++i) {
        const int joint = rig->joints.shooter[i], wrist = rig->joints.limb[i].end;
        if (!((hands >> i) & 1u) || joint < 0 || wrist < 0)
            continue;
        float* m = out + static_cast<size_t>(joint) * 16;
        const float* w = out + static_cast<size_t>(wrist) * 16;
        for (int k = 0; k < 12; ++k)
            m[k] *= k % 4 == 3 ? 1.f : 1e-3f;
        for (int k = 12; k < 15; ++k)
            m[k] = w[k];
    }
}
void limbPoseJob(float* out, uintptr_t rigAt) {
    const auto address = reinterpret_cast<uintptr_t>(out);
    if (rigAt) {
        auto& note = poseNotes[noteOf(address)];
        note.rig.store(rigAt, std::memory_order_relaxed);
        note.out.store(address, std::memory_order_release);
    }
    if (!rigAt || !limbLive.load(std::memory_order_relaxed))
        return;
    const double now = secondsNow();
    uint64_t records[limbs::most * 2]{};
    AcquireSRWLockShared(&limbLock);
    for (size_t i = 0; i < limbSlots.size(); ++i)
        records[i] = limbSlots[i].hold.record;
    ReleaseSRWLockShared(&limbLock);
    for (size_t i = 0; i < limbSlots.size(); ++i) {
        const uintptr_t entity = records[i] ? pointer(records[i]) : 0;
        float m[16]{};
        if (!entity || pointer(entity + 0xd8) != address || !read(entity, m, sizeof(m)))
            continue;
        const auto rig = limbRigOf(rigAt);
        if (!rig)
            return;
        // One job is one skeleton, and only its own thread poses it.
        AcquireSRWLockExclusive(&limbLock);
        auto& slot = limbSlots[i];
        if (slot.hold.record == records[i]) {
            const float dt = static_cast<float>(std::clamp(now - slot.posed, 0., .05));
            slot.posed = now;
            const bool held = now - slot.held < limbLease;
            auto place = limbs::Place::of(m);
            float angle{};
            const bool ridden = held && slot.hold.ridden && place.ok() && finite(slot.hold.facing) && rig->body.ready;
            if (ridden)
                place = limbs::turned(place, slot.hold.facing, angle);
            poseLimbs(out, rig.get(), held ? &slot.hold : nullptr, place, dt, slot.state);
            if (ridden && !(slot.hold.ridden == 1 && solveRidden(out, rigAt, records[i], m)))
                limbs::ride(out, *rig, angle, slot.hold.ridden == 1);
        }
        ReleaseSRWLockExclusive(&limbLock);
        return;
    }
}
// ---- the black suit's tendrils (tendril_rig.hpp)
SRWLOCK tendrilLock = SRWLOCK_INIT;
tendril_rig::Sets tendrilLine;
uint64_t tendrilLineAt{};
std::atomic<uint64_t> tendrilRecord[tendril_rig::most]{}, tendrilPosedAt[tendril_rig::most]{};
// Their skeletons as the jobs name them, two or more in turns; under tendrilLock.
struct TendrilRig {
    uintptr_t at{};
    std::shared_ptr<const tendril_rig::Rig> rig;
};
std::array<TendrilRig, 8> tendrilRigs{};
unsigned tendrilRigNext{};
std::atomic<uint64_t> tendrilsShownAt{}, tendrilHandAt[tendril_rig::most]{};
bool layTendrils(float* out, const tendril_rig::Rig* rig, const tendril_rig::Lines* lines) {
    __try {
        return tendril_rig::lay(out, *rig, *lines);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
void tendrilJob(float* out, uintptr_t rigAt, uintptr_t heroInstance) {
    uintptr_t entity{};
    unsigned which{};
    for (; which < tendril_rig::most; ++which) {
        const auto who = tendrilRecord[which].load(std::memory_order_relaxed);
        entity = who ? pointer(who) : 0;
        if (entity && pointer(entity + 0xd8) == reinterpret_cast<uintptr_t>(out))
            break;
    }
    float m[16]{}, his[16]{};
    if (which >= tendril_rig::most || !rigAt || !heroInstance || !read(entity, m, sizeof(m)) ||
        !read(heroInstance, his, sizeof(his)))
        return;
    AcquireSRWLockExclusive(&tendrilLock);
    auto known = std::find_if(tendrilRigs.begin(), tendrilRigs.end(), [&](const TendrilRig& r) { return r.at == rigAt; });
    if (known == tendrilRigs.end()) {
        known = tendrilRigs.begin() + tendrilRigNext++ % tendrilRigs.size();
        *known = {rigAt, nullptr};
        RigData data;
        auto fresh = std::make_shared<tendril_rig::Rig>();
        bool all = readRig(rigAt, data, 256);
        for (unsigned l = 0; all && l < tendril_rig::legs; ++l)
            for (unsigned k = 0; k < tendril_rig::joints; ++k)
                all &= (fresh->joint[l][k] = byName(data, {tendril_rig::names[l][k]})) >= 0;
        if (all) {
            fresh->rest = data.rest;
            known->rig = fresh;
        }
        if (tendrilRigNext <= 8)
            game_fp::note(all ? "tendrils: their skeleton is known" : "tendrils: not their skeleton");
    }
    auto lines = tendrilLine[which];
    const auto rig = known->rig;
    const bool fresh = GetTickCount64() - tendrilLineAt < 300;
    ReleaseSRWLockExclusive(&tendrilLock);
    const auto place = limbs::Place::of(m);
    if (!rig || !fresh || !place.ok())
        return;
    const Vec3 hero{his[12], his[13], his[14]};
    for (auto& line : lines)
        for (unsigned k = 0; k < tendril_rig::points; ++k)
            line.at[k] = place.toModel(line.seen(k, hero));
    if (layTendrils(out, rig.get(), &lines))
        tendrilPosedAt[which] = GetTickCount64();
}
float writer(float* out, void* job) {
    const float moved = originalWriter(out, job);
    if (!enabled.load(std::memory_order_relaxed))
        return moved;
    InterlockedIncrement64(reinterpret_cast<volatile LONG64*>(&SpidyBodyData.jobs));
    const auto hero = record.load(std::memory_order_relaxed);
    const auto instance = hero ? pointer(hero) : 0;
    if (instance && pointer(instance + 0xd8) == reinterpret_cast<uintptr_t>(out))
        solveHero(out, reinterpret_cast<uintptr_t>(job), instance);
    if (instance && pointer(instance + 0xd8) == reinterpret_cast<uintptr_t>(out))
        bareJob(out, pointer(reinterpret_cast<uintptr_t>(job) + 0x28));
    // A first-person scene: the head of the character the view is on shrinks away, as the player's does.
    game_fp::shrinkHead(out, pointer(reinterpret_cast<uintptr_t>(job) + 0x28));
    // An enemy with a cue (a guard, a counter) is posed.
    guardPoseJob(out, reinterpret_cast<uintptr_t>(job));
    // An enemy in the player's hand, or thrown from it.
    limbPoseJob(out, pointer(reinterpret_cast<uintptr_t>(job) + 0x28));
    if (tendrilRecord[0].load(std::memory_order_relaxed))
        tendrilJob(out, pointer(reinterpret_cast<uintptr_t>(job) + 0x28), instance);
    return moved;
}
} // namespace

uint32_t native_body::start(uintptr_t gameBase) {
    AcquireSRWLockExclusive(&lifecycle);
    uint32_t result{};
    do {
        if (enabled)
            break;
        base = gameBase;
        QueryPerformanceFrequency(&frequency);
        const unsigned char writerBytes[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57, 0x41, 0x54,
                                             0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x20};
        const unsigned char modelBytes[] = {0x48, 0x8b, 0xc4, 0x57, 0x48, 0x81, 0xec, 0xa0, 0x00, 0x00, 0x00};
        if (!base || !entry(0x1601290, writerBytes, sizeof(writerBytes)) ||
            !entry(0x1600770, modelBytes, sizeof(modelBytes))) {
            result = 7001;
            break;
        }
        if (!hooked) {
            const auto s = MH_Initialize();
            if (s != MH_OK && s != MH_ERROR_ALREADY_INITIALIZED) {
                result = 7100 + s;
                break;
            }
            writerHook = reinterpret_cast<void*>(base + 0x1601290);
            if (const auto c = MH_CreateHook(writerHook, reinterpret_cast<void*>(writer),
                                             reinterpret_cast<void**>(&originalWriter));
                c != MH_OK) {
                result = 7200 + c;
                break;
            }
            hooked = true;
        }
        AcquireSRWLockExclusive(&solveLock);
        caches.fill({});
        state = {};
        outwardWeight = 0;
        lastInstance = lastRig = 0;
        rigSwitches = 0;
        lastSolve = {};
        ReleaseSRWLockExclusive(&solveLock);
        latestSolved = false;
        publish([](Status& d) {
            const auto sequence = d.sequence;
            d = {};
            d.sequence = sequence;
            d.state = waiting;
            d.problem = noRig;
        });
        enabled = true;
        if (const auto s = MH_EnableHook(writerHook); s != MH_OK) {
            enabled = false;
            result = 7300 + s;
        }
    } while (false);
    if (result)
        publish([&](Status& d) { d.state = failed; });
    ReleaseSRWLockExclusive(&lifecycle);
    return result;
}
void native_body::retarget(uintptr_t heroRecord) {
    record = heroRecord;
}
void native_body::guardPose(uint64_t enemyRecord, uint32_t move, float strength) {
    if (!enemyRecord)
        return;
    const double now = secondsNow();
    AcquireSRWLockExclusive(&guardLock);
    guardTable.post(enemyRecord, move, strength, now);
    guardLive = static_cast<uint32_t>(guardTable.prune(now));
    ReleaseSRWLockExclusive(&guardLock);
    // Several cues and not one pose job has matched an enemy's joints: the layout this reads them by is not
    // the game's for enemies. Said once, for the log.
    const uint32_t posts = guardPosts.fetch_add(1, std::memory_order_relaxed) + 1;
    if (posts >= 4 && !guardMatched.load(std::memory_order_relaxed) && !guardWarned.exchange(1))
        game_fp::note("guard pose: four cues and no pose job has had an enemy's joints (the body hook may be "
                      "off, or an enemy's joints are not where a pose job has them)");
}
void native_body::crouching(bool on) {
    crouchingNow = on;
}
void native_body::fingers(const Fingers (&hands)[2]) {
    AcquireSRWLockExclusive(&fingerLock);
    std::copy(std::begin(hands), std::end(hands), std::begin(liveFingers));
    fingersAt = GetTickCount64();
    ReleaseSRWLockExclusive(&fingerLock);
}
bool native_body::limbJoints(uint64_t address, limbs::Joints* out) {
    if (!enabled.load(std::memory_order_relaxed) || !address || !out)
        return false;
    const auto& note = poseNotes[noteOf(static_cast<uintptr_t>(address))];
    if (note.out.load(std::memory_order_acquire) != address)
        return false; // another character's since: held whole this once
    const auto rig = limbRigOf(note.rig.load(std::memory_order_relaxed));
    if (!rig)
        return false;
    *out = rig->joints;
    return true;
}
void native_body::limbHolds(const limbs::Hold* holds, uint32_t count) {
    const double now = secondsNow();
    if (!count && !limbLive.load(std::memory_order_relaxed))
        return;
    AcquireSRWLockExclusive(&limbLock);
    for (uint32_t i = 0; holds && i < std::min(count, limbs::most); ++i) {
        LimbSlot* slot{};
        for (auto& s : limbSlots)
            if (s.hold.record == holds[i].record)
                slot = &s;
        for (auto& s : limbSlots)
            if (!slot && !s.hold.record)
                slot = &s;
        if (!slot)
            continue;
        if (slot->hold.record != holds[i].record)
            *slot = {};
        slot->hold = holds[i];
        slot->held = now;
    }
    uint32_t live{};
    for (auto& s : limbSlots) {
        if (s.hold.record && now - s.held > limbLease + limbFade)
            s = {};
        live += s.hold.record != 0;
    }
    limbLive = live;
    ReleaseSRWLockExclusive(&limbLock);
}
void native_body::tendrilLines(const tendril_rig::Sets& lines) {
    AcquireSRWLockExclusive(&tendrilLock);
    tendrilLine = lines;
    tendrilLineAt = GetTickCount64();
    ReleaseSRWLockExclusive(&tendrilLock);
}
void native_body::tendrilsShown(bool on) {
    tendrilsShownAt = on ? GetTickCount64() : 0;
}
bool native_body::tendrilUnseen(uintptr_t instance) {
    if (!instance || GetTickCount64() - tendrilsShownAt.load(std::memory_order_relaxed) < 250)
        return false;
    for (const auto& record : tendrilRecord)
        if (const auto who = record.load(std::memory_order_relaxed); who && pointer(who) == instance)
            return true;
    return false;
}
void native_body::tendrilActor(unsigned which, uint64_t who) {
    if (which < tendril_rig::most && tendrilRecord[which].exchange(who) != who)
        tendrilPosedAt[which] = tendrilHandAt[which] = 0;
}
// No job of the game's poses it (nothing of its own moves it): its joints are
// laid here, where the job would have left them. Nor when it does so only now and
// then, as for things it takes to be out of sight: the webs were the tendrils and
// the game's white ones by turns (the player, December 24).
bool native_body::tendrilByHand(unsigned which) {
    static std::shared_ptr<const tendril_rig::Rig> rest;
    const auto who = which < tendril_rig::most ? tendrilRecord[which].load() : 0;
    const auto hero = record.load();
    if (!who || !hero || GetTickCount64() - tendrilPosedAt[which].load() < 45)
        return false;
    const auto entity = pointer(who), his = pointer(hero);
    const auto out = entity ? pointer(entity + 0xd8) : 0;
    float m[16]{}, h[16]{}, joints[30 * 16];
    if (!out || !his || !read(entity, m, sizeof(m)) || !read(his, h, sizeof(h)) || !read(out, joints, sizeof(joints)))
        return false;
    if (!rest) {
        // As a job of the game's has shown them already.
        AcquireSRWLockShared(&tendrilLock);
        for (const auto& known : tendrilRigs)
            if (known.rig && known.rig->rest.size() >= 29 * 16) {
                rest = known.rig;
                break;
            }
        ReleaseSRWLockShared(&tendrilLock);
        if (rest)
            game_fp::note("tendrils: laid by hand when the game's job is late");
    }
    if (!rest) {
        for (const float v : joints)
            if (!std::isfinite(v) || std::abs(v) > 100)
                return false;
        // Its own shape: each strand's joints apart, each axis whole.
        const Vec3 a{joints[16 + 12], joints[16 + 13], joints[16 + 14]}, b{joints[32 + 12], joints[32 + 13], joints[32 + 14]};
        if (length(b - a) < .005f || length(Vec3{joints[16], joints[17], joints[18]}) < .1f)
            return false;
        rest = std::make_shared<const tendril_rig::Rig>(tendril_rig::known(joints));
        game_fp::note("tendrils: laid by hand, no job poses them");
    }
    AcquireSRWLockShared(&tendrilLock);
    auto lines = tendrilLine[which];
    const bool fresh = GetTickCount64() - tendrilLineAt < 300;
    ReleaseSRWLockShared(&tendrilLock);
    const auto place = limbs::Place::of(m);
    if (!fresh || !place.ok())
        return false;
    for (auto& line : lines)
        for (unsigned k = 0; k < tendril_rig::points; ++k)
            line.at[k] = place.toModel(line.seen(k, {h[12], h[13], h[14]}));
    if (!layTendrils(reinterpret_cast<float*>(out), rest.get(), &lines))
        return false;
    tendrilHandAt[which] = GetTickCount64();
    return true;
}
namespace {
std::atomic<bool> tendrilsThere{};
}
void native_body::tendrilsMod(bool there) {
    tendrilsThere = there;
}
uint64_t native_body::tendrilLaidAt(unsigned which) {
    return which < tendril_rig::most ? tendrilPosedAt[which].load() : 0;
}
bool native_body::tendrilsLaid() {
    return tendrilRecord[0].load() &&
           GetTickCount64() - std::max(tendrilPosedAt[0].load(), tendrilHandAt[0].load()) < 150;
}
void native_body::armless() {
    armlessAt = GetTickCount64();
}
bool native_body::tendrilsSeen() {
    return tendrilsThere.load();
}
void native_body::submit(const Command& next) {
    AcquireSRWLockExclusive(&commandLock);
    command = next;
    commandDeadline = GetTickCount64() + std::min<uint32_t>(next.leaseMs, 500);
    ReleaseSRWLockExclusive(&commandLock);
}
void native_body::renderFrame() {
    if (!enabled.load(std::memory_order_relaxed))
        return;
    // How far the hero turned between its pose job and this render.
    const auto hero = record.load();
    const auto instance = hero ? pointer(hero) : 0;
    float m[16]{}, rows[16]{};
    float turn = -1;
    AcquireSRWLockShared(&solveLock);
    const bool set = jobRowsSet;
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c)
            rows[r * 4 + c] = jobRows[r * 3 + c];
    ReleaseSRWLockShared(&solveLock);
    Quat atRender{}, atJob{};
    if (instance && set && read(instance, m, sizeof(m)) && instanceTurn(m, atRender) && instanceTurn(rows, atJob))
        turn = body::angle(atRender * atJob.conjugate());
    const uint32_t jobs = heroJobsThisFrame.exchange(0);
    publish([&](Status& d) {
        ++d.renders;
        d.heroJobsLastFrame = jobs;
        d.heroJobsMax = std::max(d.heroJobsMax, jobs);
        if (turn >= 0) {
            d.turnLast = turn;
            d.turnMax = std::max(d.turnMax, turn);
        }
    });
}
namespace {
std::atomic<uint64_t> heroShownAt{};
}
void native_body::showHero() {
    heroShownAt = GetTickCount64();
}
void native_body::ride(uint64_t record, const Command& pose, const Fingers (&hands)[2]) {
    AcquireSRWLockExclusive(&rideLock);
    riddenBody.record = record;
    riddenBody.until = GetTickCount64() + 250;
    riddenBody.pose = pose;
    std::copy(std::begin(hands), std::end(hands), std::begin(riddenBody.fingers));
    ReleaseSRWLockExclusive(&rideLock);
}
void native_body::bareWrists(uint32_t hands) {
    bareHands = hands;
    bareAt = GetTickCount64();
}
bool native_body::drawn() {
    if (GetTickCount64() - heroShownAt.load(std::memory_order_relaxed) < 250)
        return true; // the player is in another's body, and he stands there, head and all
    // The hero's joints are rewritten every frame; a pose that stopped
    // coming through the body (another writer, a paused job, a rig it cannot
    // use) shows the head.
    return enabled.load(std::memory_order_relaxed) && latestSolved.load() && GetTickCount64() - lastDrawn.load() < 150;
}
native_body::Forearms native_body::forearms() {
    AcquireSRWLockShared(&forearmLock);
    auto out = SpidyForearms;
    ReleaseSRWLockShared(&forearmLock);
    return out;
}
native_body::Status native_body::status() {
    AcquireSRWLockShared(&statusLock);
    auto out = SpidyBodyData;
    ReleaseSRWLockShared(&statusLock);
    return out;
}
float native_body::crawlOutwardWeight() {
    return drawn() ? outwardWeight.load() : 0.f;
}
bool native_body::proportions(body_calibration::Proportions& out) {
    AcquireSRWLockShared(&solveLock);
    const bool set = heroProportionsSet;
    if (set)
        out = heroProportions;
    ReleaseSRWLockShared(&solveLock);
    return set;
}
uint32_t native_body::stop() {
    AcquireSRWLockExclusive(&lifecycle);
    // Blend back to the game's pose for a moment, then let go of it.
    AcquireSRWLockExclusive(&commandLock);
    command.flags &= ~bodyOn;
    ReleaseSRWLockExclusive(&commandLock);
    const auto limit = GetTickCount64() + 400;
    while (enabled && status().weight > 0 && GetTickCount64() < limit)
        Sleep(10);
    enabled = false;
    uint32_t result{};
    if (hooked)
        if (const auto s = MH_DisableHook(writerHook); s != MH_OK && s != MH_ERROR_DISABLED)
            result = 7400 + s;
    publish([&](Status& d) { d.state = result ? failed : off; });
    ReleaseSRWLockExclusive(&lifecycle);
    return result;
}
extern "C" __declspec(dllexport) DWORD WINAPI SpidyBodyStart(void* input) {
    native_body::ProbeConfig c{};
    if (!read(reinterpret_cast<uintptr_t>(input), &c, sizeof(c)) || c.magic != 0x53424346 || c.version != 1 ||
        c.bytes != sizeof(c) || c.pid != GetCurrentProcessId() ||
        c.base != reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)) || !c.record)
        return 7501;
    // The eye views anchor to this hero and hide it unless the body is on
    // it, as in a VR session.
    native_appearance::setPlayerRecord(c.record);
    native_body::retarget(c.record);
    return native_body::start(c.base);
}
extern "C" __declspec(dllexport) DWORD WINAPI SpidyBodySubmit(void* input) {
    // Older probe commands retain their original sizes and meanings.
    Command c{};
    uint32_t header[3]{};
    const auto at = reinterpret_cast<uintptr_t>(input);
    if (!read(at, header, sizeof(header)) || header[0] != 0x53424443 ||
        !native_body::commandFormat(header[1], header[2]) ||
        !read(at, &c, header[2]) || c.leaseMs > 500 || !finite(c.eyes) || !std::isfinite(c.height) ||
        !(c.armLength >= 0 && c.armLength <= 2) || !native_body::validCrawl(c))
        return 7502;
    const float tilt = c.tilt.x * c.tilt.x + c.tilt.y * c.tilt.y + c.tilt.z * c.tilt.z + c.tilt.w * c.tilt.w;
    if (!std::isfinite(tilt) || std::abs(tilt - 1) > .01f)
        return 7502;
    native_body::submit(c);
    return 0;
}
// The probe's joint roles for the rig it names by joint count; a count of 0
// returns to the names.
extern "C" __declspec(dllexport) DWORD WINAPI SpidyBodyRoles(void* input) {
    Roles r{};
    if (!read(reinterpret_cast<uintptr_t>(input), &r, sizeof(r)) || r.magic != 0x53424452 || r.version != 1 ||
        r.bytes != sizeof(r) || r.joints > native_body::maxJoints)
        return 7503;
    AcquireSRWLockExclusive(&solveLock);
    roles = r;
    ReleaseSRWLockExclusive(&solveLock);
    ++rolesSerial;
    return 0;
}
extern "C" __declspec(dllexport) DWORD WINAPI SpidyBodyCapture(void*) {
    captureWanted = true;
    return 0;
}
extern "C" __declspec(dllexport) DWORD WINAPI SpidyBodyStop(void*) {
    return native_body::stop();
}
