#pragma once
#include "guard_pose.hpp"

// HAND GRAB by a limb: the arm or leg of an enemy the player's hand has hold
// of bends to that hand, and the limbs of one lifted off his feet hang and
// swing loose. Posed like his guard (guard_pose.hpp): on the skeleton, after
// the game's animation wrote it. It is a pose, not physics: a loose limb is a
// pendulum from its shoulder or hip and passes through what it meets.
//
// Engine independent (tests/core_tests.cpp). The game side finds the joints
// (native_body), and which limb a hand is at (game_grab).
namespace spidy::limbs {
enum Limb : std::uint32_t { none = 0, leftArm = 1, rightArm = 2, leftLeg = 3, rightLeg = 4 };
constexpr unsigned limbCount = 4;
// The joints by number, for a module that only reads them. -1: not there.
struct Joints {
    struct Chain {
        std::int16_t root = -1, mid = -1, end = -1;
    };
    Chain limb[limbCount]; // Limb - 1
    std::int16_t pelvis = -1, chest = -1, head = -1, count{};
};
struct Rig {
    guard_pose::Rig body;
    std::array<guard_pose::Arm, 2> legs;
    bool hasLegs{};
    std::vector<std::int16_t> all; // everything under the body's root
    Joints joints;
    const guard_pose::Arm& limb(unsigned i) const {
        return i < 2 ? body.arms[i] : legs[i - 2];
    }
    bool has(unsigned i) const {
        return i < 2 ? body.ready : hasLegs && i < limbCount;
    }
};
inline guard_pose::Why prepare(Rig& rig, std::span<const std::int16_t> parent, std::span<const std::uint32_t> hash,
                               std::span<const float> rest) {
    rig = {};
    if (const auto why = guard_pose::prepare(rig.body, parent, hash, rest); why != guard_pose::Why::ok)
        return why;
    const auto find = [&](std::initializer_list<std::string> names) {
        for (const auto& name : names) {
            const auto h = guard_pose::nameHash(name.c_str());
            for (size_t j = 0; j < parent.size(); ++j)
                if (hash[j] == h)
                    return static_cast<int>(j);
        }
        return -1;
    };
    // The body's root carries the spine and the hips: the highest joint over
    // both the chest and the pelvis.
    int root = rig.body.pelvis;
    if (const int body = find({"a_body"}); body >= 0)
        root = body;
    rig.all = guard_pose::subtree(parent, root);
    const auto in = [](const std::vector<std::int16_t>& list, int joint) {
        return std::find(list.begin(), list.end(), joint) != list.end();
    };
    rig.hasLegs = true;
    const char* side[2] = {"LF_", "RT_"};
    for (size_t i = 0; i < 2; ++i) {
        const std::string s = side[i];
        auto& leg = rig.legs[i];
        leg.upper = find({s + "upleg", s + "thigh"});
        leg.lower = find({s + "loleg", s + "knee", s + "shin"});
        leg.hand = find({s + "foot", s + "ankle"});
        if (leg.upper < 0 || leg.lower < 0 || leg.hand < 0) {
            rig.hasLegs = false;
            continue;
        }
        leg.belowUpper = guard_pose::subtree(parent, leg.upper);
        leg.belowLower = guard_pose::subtree(parent, leg.lower);
        rig.hasLegs = rig.hasLegs && in(leg.belowUpper, leg.lower) && in(leg.belowLower, leg.hand) &&
                      in(rig.all, leg.upper);
    }
    // A rig whose chest does not hang from that root is not turned whole.
    if (!in(rig.all, rig.body.chest))
        rig.all.clear();
    for (unsigned i = 0; i < limbCount; ++i)
        if (rig.has(i)) {
            const auto& l = rig.limb(i);
            rig.joints.limb[i] = {static_cast<std::int16_t>(l.upper), static_cast<std::int16_t>(l.lower),
                                  static_cast<std::int16_t>(l.hand)};
        }
    rig.joints.pelvis = static_cast<std::int16_t>(rig.body.pelvis);
    rig.joints.chest = static_cast<std::int16_t>(rig.body.chest);
    rig.joints.head = static_cast<std::int16_t>(rig.body.head);
    rig.joints.count = static_cast<std::int16_t>(parent.size());
    return guard_pose::Why::ok;
}

// Where a character stands: his transform's rows (the axes, scale in them, then
// the place), as the game keeps them.
struct Place {
    Vec3 x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1}, at{};
    static Place of(const float* m) {
        return {{m[0], m[1], m[2]}, {m[4], m[5], m[6]}, {m[8], m[9], m[10]}, {m[12], m[13], m[14]}};
    }
    bool ok() const {
        const auto fine = [](Vec3 v) { return finite(v) && length(v) > .2f && length(v) < 5; };
        return fine(x) && fine(y) && fine(z) && finite(at);
    }
    Vec3 toWorld(Vec3 p) const {
        return at + x * p.x + y * p.y + z * p.z;
    }
    Vec3 toModel(Vec3 w) const {
        return way(w - at);
    }
    // A direction or a distance.
    Vec3 way(Vec3 d) const {
        return {dot(d, x) / dot(x, x), dot(d, y) / dot(y, y), dot(d, z) / dot(z, z)};
    }
};

// Which part of him a hand is at.
struct Touch {
    Limb limb = none; // none: his trunk or his head
    float gap = 1e9f; // from the hand to that part's surface, metres
    Vec3 root{}, end{};
    float reach{};    // the limb's length
    Vec3 toHand{};    // from its surface to the hand
};
// From the skin `thick` metres about `axis` out to a hand beyond it; a hand
// within it has it already.
inline Vec3 fromSkin(Vec3 hand, Vec3 axis, float thick) {
    const Vec3 out = hand - axis;
    const float far = length(out);
    return far > thick && far > 1e-4f ? out * ((far - thick) / far) : Vec3{};
}
inline float toSegment(Vec3 p, Vec3 a, Vec3 b, float& along) {
    const Vec3 d = b - a;
    const float n = dot(d, d);
    along = n > 1e-8f ? std::clamp(dot(p - a, d) / n, 0.f, 1.f) : 0.f;
    return length(p - (a + d * along));
}
// `at`: a joint's place in the world by its number.
template <class At> Touch touch(const Joints& joints, Vec3 hand, At at) {
    Touch best;
    float s{};
    constexpr float trunk = .17f, skull = .12f, arm = .06f, leg = .09f;
    if (joints.pelvis >= 0 && joints.chest >= 0) {
        const Vec3 low = at(joints.pelvis), high = at(joints.chest);
        best.gap = toSegment(hand, low, high, s) - trunk;
        best.toHand = fromSkin(hand, low + (high - low) * s, trunk);
    }
    if (joints.head >= 0)
        if (const float gap = length(hand - at(joints.head)) - skull; gap < best.gap) {
            best.gap = gap;
            best.toHand = fromSkin(hand, at(joints.head), skull);
        }
    for (unsigned i = 0; i < limbCount; ++i) {
        const auto& c = joints.limb[i];
        if (c.root < 0 || c.mid < 0 || c.end < 0)
            continue;
        const Vec3 root = at(c.root), mid = at(c.mid), end = at(c.end);
        const float thick = i < 2 ? arm : leg;
        // Near the shoulder or the hip it is the trunk the hand has.
        const float upper = toSegment(hand, root, mid, s) - thick;
        const bool nearRoot = s < .5f;
        const Vec3 onUpper = root + (mid - root) * s;
        const float lower = toSegment(hand, mid, end, s) - thick;
        const Vec3 onLower = mid + (end - mid) * s;
        const float gap = std::min(upper, lower);
        if (!(gap < best.gap))
            continue;
        best.gap = gap;
        best.toHand = fromSkin(hand, upper < lower ? onUpper : onLower, thick);
        best.limb = upper < lower && nearRoot ? none : static_cast<Limb>(i + 1);
        best.root = root;
        best.end = end;
        best.reach = length(mid - root) + length(end - mid);
    }
    return best;
}

// From a hand inside him out to his skin, on the side of `eyes`; none outside.
template <class At> Vec3 outOf(const Joints& joints, Vec3 hand, Vec3 eyes, At at) {
    Vec3 best;
    const auto part = [&](Vec3 a, Vec3 b, float thick) {
        float s{};
        toSegment(hand, a, b, s);
        const Vec3 axis = a + (b - a) * s;
        Vec3 d = hand - axis;
        if (!finite(d) || !(length(d) < thick))
            return;
        const Vec3 way = normalized(eyes - axis);
        d -= way * dot(d, way);
        const Vec3 push = axis + d + way * std::sqrt(std::max(thick * thick - dot(d, d), 0.f)) - hand;
        if (finite(push) && length(push) > length(best))
            best = push;
    };
    if (joints.pelvis >= 0 && joints.chest >= 0)
        part(at(joints.pelvis), at(joints.chest), .17f);
    if (joints.head >= 0)
        part(at(joints.head), at(joints.head), .13f);
    for (const auto& c : joints.limb)
        if (c.root >= 0 && c.mid >= 0 && c.end >= 0) {
            part(at(c.root), at(c.mid), .07f);
            part(at(c.mid), at(c.end), .06f);
        }
    return limited(best, .4f);
}

// What the hands do to him now.
struct Hold {
    std::uint64_t record{};
    std::uint32_t limb[2]{}; // Limb, by the player's hand
    Vec3 at[2]{};            // where that limb's end is held, world
    std::uint32_t limp{};    // off his feet, in a hand or thrown: his loose limbs hang
    // In a hand: he keeps the pose he was taken in, and only what a hand moves
    // moves, and drops when it is let go of (the player, December 22: "sturdy but only move when I move them").
    std::uint32_t stiff{};
};
// The motion of one enemy's limbs, kept from pose to pose.
struct State {
    struct Swing {
        Vec3 end{}, velocity{};
        bool set{};
    };
    std::array<Swing, limbCount> swings{};
    std::array<float, limbCount> held{};  // 0..1: how far each limb is in the hand
    std::array<Vec3, limbCount> at{};     // where, world
    float limp{}, stiff{};
    std::vector<float> kept; // the pose a stiff one keeps
    // Moved by a hand and let go of while he is still held: it drops, and hangs.
    std::array<bool, limbCount> dropped{};
    bool idle() const {
        return limp <= 0 && stiff <= 0 && std::all_of(held.begin(), held.end(), [](float w) { return w <= 0; });
    }
};
constexpr float holdRise = .08f, holdFall = .25f, limpRise = .2f, limpFall = .35f, stiffRise = .06f,
                stiffFall = .15f;
constexpr float gravity = 9.81f, drag = 1.6f, dropDrag = 4;

// Poses him for `dt` more seconds. False, and the joints as they were, when
// there is nothing to do or it came out no number.
inline bool pose(float* joints, const Rig& rig, const Hold* hold, const Place& place, float dt, State& s) {
    dt = std::isfinite(dt) ? std::clamp(dt, 0.f, .05f) : 0.f;
    const auto ease = [dt](float& w, bool on, float rise, float fall) {
        w = std::clamp(w + (on ? dt / rise : -dt / fall), 0.f, 1.f);
    };
    std::array<bool, limbCount> now{};
    const bool stiff = hold && hold->stiff;
    if (hold)
        for (int h = 0; h < 2; ++h)
            if (const auto l = hold->limb[h]; l >= 1 && l <= limbCount && finite(hold->at[h])) {
                now[l - 1] = true;
                s.at[l - 1] = hold->at[h];
            }
    for (unsigned i = 0; i < limbCount; ++i)
        ease(s.held[i], now[i], holdRise, holdFall);
    ease(s.limp, hold && hold->limp, limpRise, limpFall);
    ease(s.stiff, stiff, stiffRise, stiffFall);
    if (s.stiff <= 0) {
        s.kept.clear();
        s.dropped = {};
    }
    for (unsigned i = 0; i < limbCount; ++i) {
        if (stiff && !now[i] && s.held[i] > 0) {
            s.dropped[i] = true;
            s.held[i] = 0;
        }
        if (s.held[i] >= 1)
            s.dropped[i] = false;
    }
    if (!joints || !rig.body.ready || !place.ok() || s.idle()) {
        s.swings = {};
        return false;
    }
    auto frame = guard_pose::measure(joints, rig.body);
    if (!frame.ok)
        return false;
    const size_t floats = static_cast<size_t>(rig.body.joints) * 16;
    static thread_local std::vector<float> saved;
    saved.assign(joints, joints + floats);
    using guard_pose::at;
    if (s.stiff > 0) {
        if (s.kept.size() != floats)
            s.kept = saved;
        const float w = guard_pose::smooth01(s.stiff);
        for (size_t i = 0; i < floats; ++i)
            joints[i] += (s.kept[i] - joints[i]) * w;
        frame = guard_pose::measure(joints, rig.body);
        if (!frame.ok) {
            std::copy(saved.begin(), saved.end(), joints);
            return false;
        }
    }
    // `off`: off his feet; `limp`: and hanging loose.
    const float off = guard_pose::smooth01(s.limp), limp = off * (1 - guard_pose::smooth01(s.stiff));
    // Held up by a leg, he hangs from it head down: the whole of him turns
    // over about that hip.
    if (rig.hasLegs && !rig.all.empty() && off > 0)
        for (unsigned i = 2; i < limbCount; ++i) {
            const Vec3 hip = at(joints, rig.legs[i - 2].upper);
            const Vec3 up = s.at[i] - place.toWorld(hip);
            if (s.held[i] <= 0 || length(up) < .05f)
                continue;
            const float over = off * guard_pose::smooth01(s.held[i]) *
                               guard_pose::smooth01((up.y / length(up) - .2f) / .5f);
            if (over <= 0)
                continue;
            guard_pose::turn(joints, rig.all, Quat::around(frame.left, 3.1415927f * over), hip);
            frame = guard_pose::measure(joints, rig.body);
            if (!frame.ok) {
                std::copy(saved.begin(), saved.end(), joints);
                return false;
            }
            break;
        }
    // Limp, his back gives a little and his head drops.
    if (limp > 0) {
        guard_pose::turn(joints, rig.body.belowChest, Quat::around(frame.left, .22f * limp), frame.chest);
        guard_pose::turn(joints, rig.body.belowHead, Quat::around(frame.left, .45f * limp),
                         at(joints, rig.body.head));
    }
    for (unsigned i = 0; i < limbCount; ++i) {
        if (!rig.has(i))
            continue;
        const auto& limb = rig.limb(i);
        const Vec3 root = at(joints, limb.upper), mid = at(joints, limb.lower), end = at(joints, limb.hand);
        const Vec3 rootWorld = place.toWorld(root), endWorld = place.toWorld(end);
        const float reach = length(place.toWorld(mid) - rootWorld) + length(endWorld - place.toWorld(mid));
        if (!(reach > .1f) || !finite(rootWorld))
            continue;
        const Vec3 out = frame.left * (i % 2 == 0 ? 1.f : -1.f);
        // Elbows bend down and out, knees forward.
        // Stiff: a joint bends the way it is bent already.
        const Vec3 bend = mid - (root + end) * .5f;
        const Vec3 loose = i < 2 ? frame.up * -1.f + out * .6f - frame.forward * .3f : frame.forward + out * .15f;
        const Vec3 pole = s.stiff > 0 && length(bend) > .03f ? normalized(bend) : loose;
        auto& w = s.swings[i];
        if (!w.set || length(w.end - rootWorld) > reach * 3) {
            w = {endWorld, {}, true};
        } else if (now[i] && !s.dropped[i]) {
            // In the hand: let go, it swings on from here.
            const Vec3 inHand = endWorld + (s.at[i] - endWorld) * guard_pose::smooth01(s.held[i]);
            if (dt > 0)
                w.velocity = limited((inHand - w.end) / dt, 8);
            w.end = inHand;
        } else {
            w.velocity += Vec3{0, -gravity * dt, 0};
            w.velocity = w.velocity * std::exp(-(s.dropped[i] ? dropDrag : drag) * dt);
            Vec3 next = w.end + w.velocity * dt;
            const Vec3 line = next - rootWorld;
            const float far = length(line), most = reach * .97f, least = reach * .45f;
            if (far > most || (far < least && far > 1e-4f))
                next = rootWorld + line * ((far > most ? most : least) / far);
            if (dt > 0)
                w.velocity = limited((next - w.end) / dt, 12);
            w.end = next;
        }
        const float hang = std::max(limp * .9f, s.dropped[i] ? guard_pose::smooth01(s.stiff) : 0.f);
        if (hang > 0 && s.held[i] < 1)
            guard_pose::reach(joints, limb, place.toModel(w.end), pole, hang);
        if (s.held[i] > 0)
            guard_pose::reach(joints, limb, place.toModel(s.at[i]), pole, guard_pose::smooth01(s.held[i]));
    }
    for (size_t i = 0; i < floats; ++i)
        if (i % 16 != 15 && !std::isfinite(joints[i])) {
            std::copy(saved.begin(), saved.end(), joints);
            s = {};
            return false;
        }
    return true;
}
// What the module with the skeletons does for the one with the grabs.
struct Calls {
    std::uint32_t bytes = sizeof(Calls), reserved{};
    // The joints of the character whose model-space joints are at `address`.
    bool (*joints)(std::uint64_t address, Joints* out){};
    // Every enemy held or thrown now, up to `most`; again each step, or they let go.
    void (*hold)(const Hold* holds, std::uint32_t count){};
    // The weapon out of his hands, flying at `velocity` (game_extras).
    void (*disarm)(std::uint64_t record, Vec3 velocity){};
    // How far each of the player's hands is to be drawn from where it is, to
    // stop at an enemy's skin instead of going into him; again each step.
    void (*skin)(const Vec3 push[2]){};
    // A line for the session's log.
    void (*note)(const char* text){};
};
constexpr std::uint32_t most = 4;
// A weapon comes out of the hand of an arm the player pulls: this far from
// where he took hold of it, at this speed.
class Wrench {
  public:
    static constexpr float distance = .18f, speed = 1.1f;
    // Each step: whether that hand has an arm, and where it is from the
    // player's body and how fast. True once a hold.
    bool update(bool arm, Vec3 hand, Vec3 velocity) {
        if (!arm || !finite(hand)) {
            armed_ = false;
            return false;
        }
        if (!armed_) {
            armed_ = ready_ = true;
            from_ = hand;
            return false;
        }
        if (!ready_ || length(hand - from_) < distance || length(velocity) < speed)
            return false;
        ready_ = false;
        return true;
    }

  private:
    bool armed_{}, ready_{};
    Vec3 from_{};
};
} // namespace spidy::limbs
