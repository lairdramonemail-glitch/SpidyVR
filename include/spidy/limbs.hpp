#pragma once
#include "jolt.hpp"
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
// What a hand can have of him. An arm or a leg by its end (the wrist, the
// ankle) or by its middle (the elbow, the knee), or his head; by his neck or
// his trunk it has him whole (none).
enum Limb : std::uint32_t {
    none = 0, leftArm = 1, rightArm = 2, leftLeg = 3, rightLeg = 4,
    leftElbow = 5, rightElbow = 6, leftKnee = 7, rightKnee = 8, skull = 9
};
constexpr unsigned limbCount = 4, headPart = 8, partCount = 9;
// The middle of the head over the joint it turns on, against that joint's
// height over the chest.
constexpr float headOver = .3f;
inline Vec3 headCentre(Vec3 chest, Vec3 head) {
    return head + (head - chest) * headOver;
}
inline bool isArm(std::uint32_t limb) {
    return limb == leftArm || limb == rightArm || limb == leftElbow || limb == rightElbow;
}
// The joints by number, for a module that only reads them. -1: not there.
struct Joints {
    struct Chain {
        std::int16_t root = -1, mid = -1, end = -1;
    };
    Chain limb[limbCount]; // Limb - 1
    std::int16_t pelvis = -1, chest = -1, head = -1, count{};
    std::int16_t hold[2]{-1, -1}; // what the left and the right hand hold hangs on these
    std::int16_t shooter[2]{-1, -1}; // the web shooters' own
};
struct Rig {
    guard_pose::Rig body;
    std::array<guard_pose::Arm, 2> legs;
    std::array<std::vector<std::int16_t>, 2> feet; // each ankle and what is on it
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
        rig.feet[i] = guard_pose::subtree(parent, leg.hand);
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
    for (size_t i = 0; i < 2; ++i) {
        rig.joints.hold[i] = static_cast<std::int16_t>(find({std::string(side[i]) + "gunAttach"}));
        rig.joints.shooter[i] = static_cast<std::int16_t>(find({std::string(side[i]) + "webShooter"}));
    }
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
// A hand round his neck, from in front or behind.
template <class At> bool onNeck(const Joints& joints, Vec3 hand, At at) {
    if (joints.head < 0 || joints.chest < 0 || !finite(hand))
        return false;
    const Vec3 chest = at(joints.chest), head = at(joints.head);
    float s{};
    return toSegment(hand, chest + (head - chest) * .4f, head, s) < .17f;
}
// Squeezed by the trigger there, he weakens: `first` seconds in, and every
// `every` after, a blow of `share` of all his hit points (the player asked for
// choking, December 22). Let go of, he has his breath back.
class Choke {
  public:
    static constexpr float first = .7f, every = .5f, share = .09f, least = 5;
    // A blow is due.
    bool update(float dt, std::uint64_t whom, bool squeezed) {
        if (!whom || !squeezed || whom != whom_) {
            whom_ = squeezed ? whom : 0;
            left_ = first;
            return false;
        }
        if ((left_ -= dt) > 0)
            return false;
        left_ += every;
        return true;
    }

  private:
    std::uint64_t whom_{};
    float left_ = first;
};
// `at`: a joint's place in the world by its number.
// `easy`: a limb is this much thicker to reach for than it is, so that a hand
// near an arm has the arm and not the trunk behind it.
template <class At> Touch touch(const Joints& joints, Vec3 hand, At at, float easy = 0) {
    Touch best;
    float s{};
    constexpr float trunk = .17f, round = .12f, neck = .07f, arm = .06f, leg = .09f;
    if (joints.pelvis >= 0 && joints.chest >= 0) {
        const Vec3 low = at(joints.pelvis), high = at(joints.chest);
        best.gap = toSegment(hand, low, high, s) - trunk;
        best.toHand = fromSkin(hand, low + (high - low) * s, trunk);
    }
    if (joints.head >= 0 && joints.chest >= 0) {
        const Vec3 chest = at(joints.chest), head = at(joints.head), centre = headCentre(chest, head);
        // The neck stands out of the shoulders: at it, it is the neck.
        if (const float gap = toSegment(hand, chest, head, s) - neck; s > .45f && gap < std::max(best.gap, .06f)) {
            best.gap = std::min(gap, best.gap);
            best.toHand = fromSkin(hand, chest + (head - chest) * s, neck);
        }
        if (const float gap = length(hand - centre) - round; gap < best.gap) {
            best.gap = gap;
            best.toHand = fromSkin(hand, centre, round);
            best.limb = skull;
            best.root = chest;
            best.end = centre;
            best.reach = length(centre - chest);
        }
    }
    for (unsigned i = 0; i < limbCount; ++i) {
        const auto& c = joints.limb[i];
        if (c.root < 0 || c.mid < 0 || c.end < 0)
            continue;
        const Vec3 root = at(c.root), mid = at(c.mid), end = at(c.end);
        const float thick = i < 2 ? arm : leg;
        // Near the shoulder or the hip it is the trunk the hand has.
        const float upper = toSegment(hand, root, mid, s) - thick;
        const bool nearRoot = s < .5f, highMid = s > .55f;
        const Vec3 onUpper = root + (mid - root) * s;
        const float lower = toSegment(hand, mid, end, s) - thick;
        const Vec3 onLower = mid + (end - mid) * s;
        const bool lowMid = s < .2f;
        const float gap = std::min(upper, lower);
        if (!(gap - easy < best.gap))
            continue;
        best.gap = gap - easy;
        best.toHand = fromSkin(hand, upper < lower ? onUpper : onLower, thick);
        const bool middle = upper < lower ? highMid : lowMid;
        best.limb = upper < lower && nearRoot ? none : static_cast<Limb>(i + (middle ? 5 : 1));
        best.root = root;
        best.end = middle ? mid : end;
        best.reach = length(mid - root) + (middle ? 0.f : length(end - mid));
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
        part(at(joints.head), joints.chest >= 0 ? headCentre(at(joints.chest), at(joints.head)) : at(joints.head), .12f);
    for (const auto& c : joints.limb)
        if (c.root >= 0 && c.mid >= 0 && c.end >= 0) {
            part(at(c.root), at(c.mid), .07f);
            part(at(c.mid), at(c.end), .06f);
        }
    return limited(best, .4f);
}

// The whole hand, palm to fingertips, out of him; and an arm that goes in at
// his front does not come out of his back (the player, December 23: "I don't
// want my hands passing through anything"): from the shoulder on, it stops where
// it first meets his trunk or his head.
template <class At> Vec3 handOut(const Joints& joints, Vec3 palm, Vec3 tip, Vec3 eyes, Vec3 shoulder, At at) {
    const Vec3 arm = palm - shoulder;
    const float span = length(arm);
    Vec3 out;
    if (finite(arm) && span > .25f && span < 2.5f && joints.pelvis >= 0 && joints.chest >= 0) {
        const Vec3 low = at(joints.pelvis), high = at(joints.chest);
        const Vec3 skull = joints.head >= 0 ? headCentre(high, at(joints.head)) : high;
        const auto inside = [&](Vec3 p) {
            float s{};
            return toSegment(p, low, high, s) < .145f || (joints.head >= 0 && length(p - skull) < .1f);
        };
        // Someone already in his face: the skin alone, below.
        if (!inside(shoulder + arm * (.2f / span)))
            for (float d = .22f; d < span; d += .02f)
                if (inside(shoulder + arm * (d / span))) {
                    out = arm * ((d - .02f) / span - 1);
                    break;
                }
    }
    out += outOf(joints, palm + out, eyes, at);
    out += outOf(joints, (palm + tip) * .5f + out, eyes, at);
    out += outOf(joints, tip + out, eyes, at);
    return finite(out) ? limited(out, .8f) : Vec3{};
}
// The same out of a thing about as wide as it is high.
inline Vec3 outOfBall(Vec3 hand, Vec3 centre, float round, Vec3 eyes) {
    Vec3 d = hand - centre;
    if (!finite(d) || !(length(d) < round))
        return {};
    const Vec3 way = normalized(eyes - centre);
    d -= way * dot(d, way);
    return limited(centre + d + way * std::sqrt(std::max(round * round - dot(d, d), 0.f)) - hand, .4f);
}
// Somebody whose bones are not known: as a post of his own height and width.
inline Vec3 outOfPost(Vec3 hand, Vec3 middle, float half, float round, Vec3 eyes) {
    return outOfBall(hand, middle + Vec3{0, std::clamp(hand.y - middle.y, -half, half), 0}, round, eyes);
}
// A palm pushed into somebody, slower than a blow: a shove, which sends him
// back; with both palms at once, further. One at a time, with a pause.
struct Shove {
    std::uint64_t who{};
    unsigned hand{};
    bool both{};
    Vec3 way{};
};
class Shoves {
  public:
    static constexpr float slowest = .55f, fastest = 2.1f, deep = .015f, together = .12f, pause = .7f;
    // `into`: how far, and which way, the palm is in him.
    void press(unsigned hand, std::uint64_t who, Vec3 into, Vec3 velocity) {
        const float in = length(into);
        if (hand > 1 || !(in > deep) || !finite(velocity))
            return;
        // By the way it goes: his skin is found on the side of the eyes.
        const Vec3 flat{velocity.x, 0, velocity.z};
        const float speed = length(flat);
        if (speed < slowest || speed > fastest || dot(flat, into) <= 0)
            return;
        pressed_[hand] = {who, normalized(flat), together};
    }
    Shove update(float dt) {
        wait_ = std::max(0.f, wait_ - dt);
        Shove out;
        for (unsigned i = 0; i < 2; ++i) {
            auto& p = pressed_[i];
            if (!p.who)
                continue;
            const auto& o = pressed_[1 - i];
            const bool both = o.who == p.who;
            p.left -= dt;
            // A moment for the other palm.
            if (!both && p.left > 0)
                continue;
            if (!wait_ && !out.who) {
                out = {p.who, i, both, both ? normalized(p.way + o.way) : p.way};
                wait_ = pause;
            }
            if (both)
                pressed_[1 - i] = {};
            p = {};
        }
        return out;
    }

  private:
    struct Press {
        std::uint64_t who{};
        Vec3 way{};
        float left{};
    };
    Press pressed_[2]{};
    float wait_{};
};

// What the hands do to him now.
struct Hold {
    std::uint64_t record{};
    std::uint32_t limb[2]{}; // Limb, by the player's hand
    Vec3 at[2]{};            // where that limb's end is held, world
    std::uint32_t limp{};    // off his feet, in a hand or thrown: his loose limbs hang
    // In a hand: he keeps the pose he was taken in, and only what a hand moves
    // moves, and drops when it is let go of (the player, December 22: "sturdy but only move when I move them").
    std::uint32_t stiff{};
    // Awake: he struggles a little meanwhile, everybody the same way (the
    // player, December 22, of a pose alone: "may leave them looking solid").
    std::uint32_t awake{};
    // His balance (balance.hpp): how far his weight is off his feet, where those
    // stand (left, right; `feet` of the way there) and how unsteady he is.
    Vec3 lean{};
    Vec3 foot[2]{};
    float feet{}, unsteady{};
    jolt::Pose jolt; // what blows do to the parts of him they land on, world
    // Held by one arm, or by his neck, his free hand goes for the hand that has
    // him: that arm (Limb, 0 none), and where.
    std::uint32_t fend{};
    Vec3 fendAt{};
    // The player is in him (ride.hpp): the way he faces, and his head gone (1);
    // or was a moment ago, and he runs (2): the way he faces alone.
    std::uint32_t ridden{};
    Vec3 facing{};
};
// The motion of one enemy's limbs, kept from pose to pose.
struct State {
    struct Swing {
        Vec3 end{}, velocity{};
        bool set{};
    };
    std::array<Swing, limbCount> swings{};
    std::array<float, partCount> held{};  // 0..1: how far each part (Limb - 1) is in the hand
    std::array<Vec3, partCount> at{};     // where, world
    float limp{}, stiff{}, awake{}, time{};
    Vec3 lean{}, foot[2]{}, fendAt{};
    float feet{}, unsteady{}, fend{};
    jolt::Pose jolt;
    std::uint32_t fendArm{};
    std::vector<float> kept; // the pose a stiff one keeps
    // Moved by a hand and let go of while he is still held: it drops, and hangs.
    std::array<bool, limbCount> dropped{};
    bool idle() const {
        return limp <= 0 && stiff <= 0 && feet <= 0 && fend <= 0 && length(lean) < 1e-3f && !jolt.any && std::all_of(held.begin(), held.end(), [](float w) { return w <= 0; });
    }
};
constexpr float holdRise = .08f, holdFall = .25f, limpRise = .2f, limpFall = .35f, stiffRise = .06f,
                stiffFall = .15f, awakeRise = .4f, awakeFall = .2f;
constexpr float gravity = 9.81f, drag = 1.6f, dropDrag = 4;

// His weight off his feet: the whole of him leans from the ankles, more so his
// chest, his head keeps level; his feet are where they stand, his hips come
// down as far as his legs need, and his arms go out.
inline void sway(float* joints, const Rig& rig, const Place& place, const State& s, const std::array<bool, partCount>& now) {
    using guard_pose::at;
    if (!rig.hasLegs || rig.all.empty())
        return;
    auto frame = guard_pose::measure(joints, rig.body);
    if (!frame.ok)
        return;
    const Vec3 up = normalized(place.way({0, 1, 0}));
    Vec3 lean = place.way(s.lean);
    lean -= up * dot(lean, up);
    const float d = length(lean);
    Vec3 ankle[2]{at(joints, rig.legs[0].hand), at(joints, rig.legs[1].hand)};
    // The feet as the animation has them, whole.
    static thread_local std::vector<float> kept[2];
    for (unsigned i = 0; i < 2; ++i) {
        kept[i].resize(rig.feet[i].size() * 16);
        for (size_t k = 0; k < rig.feet[i].size(); ++k)
            std::copy_n(joints + rig.feet[i][k] * 16, 16, kept[i].data() + k * 16);
    }
    if (d > 1e-3f) {
        const Vec3 axis = normalized(cross(up, lean / d));
        const float angle = std::atan2(d, .95f);
        guard_pose::turn(joints, rig.all, Quat::around(axis, angle * .6f), (ankle[0] + ankle[1]) * .5f);
        guard_pose::turn(joints, rig.body.belowChest, Quat::around(axis, angle * .6f), at(joints, rig.body.chest));
        guard_pose::turn(joints, rig.body.belowHead, Quat::around(axis, -angle * .7f), at(joints, rig.body.head));
    }
    float buckle{};
    if (s.jolt.any) {
        const auto bend = [&](std::span<const std::int16_t> list, Vec3 off, int pivot, float arm) {
            const float n = length(off);
            if (n < 1e-4f)
                return;
            const Vec3 spine = at(joints, rig.body.head) - at(joints, pivot);
            const Vec3 along = length(spine) > .05f ? normalized(spine) : up;
            const Vec3 axis = cross(along, off / n);
            if (length(axis) > .05f)
                guard_pose::turn(joints, list, Quat::around(normalized(axis), std::min(n / arm, 1.f)), at(joints, pivot));
        };
        const Vec3 gut = place.way(s.jolt.gut);
        // Folded round it: his hips go with the blow, his chest over it.
        if (length(gut) > 1e-4f) {
            for (const auto j : rig.all) {
                joints[j * 16 + 12] += gut.x * .8f;
                joints[j * 16 + 13] += gut.y * .8f;
                joints[j * 16 + 14] += gut.z * .8f;
            }
            bend(rig.body.belowChest, gut * -1.f, rig.body.pelvis, .3f);
        }
        const Vec3 chest = place.way(s.jolt.chest);
        bend(rig.body.belowChest, chest, rig.body.pelvis, .4f);
        // Struck at the breast he turns a little, whichever side it was.
        if (const float side = dot(chest, frame.left); std::abs(side) > 1e-4f)
            guard_pose::turn(joints, rig.body.belowChest, Quat::around(up, std::clamp(-side * 2.2f, -.5f, .5f)), at(joints, rig.body.chest));
        // The head on its neck; a blow from below sends it back.
        const Vec3 head = place.way(s.jolt.head);
        if (length(head) > 1e-4f) {
            const float lift = std::max(0.f, dot(head, up));
            const Vec3 off = head - up * dot(head, up) - frame.forward * lift;
            if (const float n = length(off); n > 1e-4f)
                guard_pose::turn(joints, rig.body.belowHead, Quat::around(normalized(cross(up, off / n)), std::min(n / .17f, .95f)),
                                 at(joints, rig.body.head));
        }
        for (unsigned i = 0; i < 2; ++i) {
            const Vec3 off = place.way(s.jolt.arm[i]);
            if (length(off) > 1e-3f && !now[i] && !now[i + limbCount] && s.held[i] <= 0)
                guard_pose::reach(joints, rig.body.arms[i], at(joints, rig.body.arms[i].hand) + off, up * -1.f - frame.forward * .3f, 1);
        }
        // A knee that gives lets that side of him down, and him over it.
        const float left = std::clamp(s.jolt.knee[0], 0.f, 1.f), right = std::clamp(s.jolt.knee[1], 0.f, 1.f);
        buckle = std::max(left, right) * .3f * frame.scale;
        if (const float side = left - right; std::abs(side) > 1e-3f)
            guard_pose::turn(joints, rig.all, Quat::around(frame.forward, side * .22f * (dot(cross(frame.forward, up), frame.left) > 0 ? 1.f : -1.f)),
                             (at(joints, rig.legs[0].upper) + at(joints, rig.legs[1].upper)) * .5f);
    }
    Vec3 to[2];
    float drop = buckle;
    for (unsigned i = 0; i < 2; ++i) {
        const auto& leg = rig.legs[i];
        const Vec3 meant = place.toModel(s.foot[i]);
        to[i] = s.feet > 0 && finite(meant) ? ankle[i] + (meant - ankle[i]) * guard_pose::smooth01(s.feet) : ankle[i];
        const Vec3 hip = at(joints, leg.upper), knee = at(joints, leg.lower);
        const float most = (length(knee - hip) + length(at(joints, leg.hand) - knee)) * .985f;
        const Vec3 off = to[i] - hip;
        const float down = -dot(off, up), flat = length(off + up * down);
        if (flat < most)
            drop = std::max(drop, down - std::sqrt(most * most - flat * flat));
        else
            drop = std::max(drop, .3f);
    }
    if (drop = std::clamp(drop, 0.f, .42f); drop > 0)
        for (const auto j : rig.all) {
            joints[j * 16 + 12] -= up.x * drop;
            joints[j * 16 + 13] -= up.y * drop;
            joints[j * 16 + 14] -= up.z * drop;
        }
    for (unsigned i = 0; i < 2; ++i) {
        guard_pose::reach(joints, rig.legs[i], to[i], frame.forward, 1);
        // Flat on the ground as it was, whichever way the shin leans.
        const Vec3 moved = at(joints, rig.legs[i].hand) - ankle[i];
        for (size_t k = 0; k < rig.feet[i].size(); ++k) {
            float* m = joints + rig.feet[i][k] * 16;
            std::copy_n(kept[i].data() + k * 16, 16, m);
            m[12] += moved.x;
            m[13] += moved.y;
            m[14] += moved.z;
        }
    }
    if (const float w = guard_pose::smooth01(s.unsteady) * .7f; w > .02f) {
        const Vec3 breast = at(joints, rig.body.chest);
        const Vec3 against = d > 1e-3f ? lean / d : Vec3{};
        for (unsigned i = 0; i < 2; ++i)
            if (!now[i] && !now[i + limbCount] && s.held[i] <= 0) {
                const float side = i == 0 ? 1.f : -1.f;
                guard_pose::reach(joints, rig.body.arms[i],
                                  breast + (frame.left * (side * .5f) + frame.forward * .12f + up * (.08f + .1f * side * dot(against, frame.left)) -
                                            against * .15f) * frame.scale,
                                  up * -1.f - frame.forward * .3f, w);
            }
    }
}
// His place turned so that his front looks along `facing`, and by how much.
inline Place turned(const Place& place, Vec3 facing, float& angle) {
    const Vec3 f = place.way(facing);
    angle = std::hypot(f.x, f.z) > 1e-3f ? std::atan2(f.x, f.z) : 0.f;
    const float c = std::cos(angle), s = std::sin(angle);
    return {place.x * c - place.z * s, place.y, place.x * s + place.z * c, place.at};
}
// The joints that were posed in that turned place, back in his own; and his
// head to nothing, where it was.
inline void ride(float* joints, const Rig& rig, float angle, bool headless = true) {
    const float c = std::cos(angle), s = std::sin(angle);
    if (headless && rig.body.head >= 0) {
        const Vec3 head = guard_pose::at(joints, rig.body.head);
        for (const auto j : rig.body.belowHead) {
            float* m = joints + static_cast<size_t>(j) * 16;
            for (int k = 0; k < 12; ++k)
                m[k] *= k % 4 == 3 ? 1.f : 1e-3f;
            m[12] = head.x;
            m[13] = head.y;
            m[14] = head.z;
        }
    }
    for (int j = 0; j < rig.body.joints; ++j)
        for (int r = 0; r < 4; ++r) {
            float* v = joints + static_cast<size_t>(j) * 16 + r * 4;
            const float x = v[0], z = v[2];
            v[0] = x * c + z * s;
            v[2] = z * c - x * s;
        }
}
// Poses him for `dt` more seconds. False, and the joints as they were, when
// there is nothing to do or it came out no number.
inline bool pose(float* joints, const Rig& rig, const Hold* hold, const Place& place, float dt, State& s) {
    dt = std::isfinite(dt) ? std::clamp(dt, 0.f, .05f) : 0.f;
    const auto ease = [dt](float& w, bool on, float rise, float fall) {
        w = std::clamp(w + (on ? dt / rise : -dt / fall), 0.f, 1.f);
    };
    std::array<bool, partCount> now{};
    const bool stiff = hold && hold->stiff;
    if (hold)
        for (int h = 0; h < 2; ++h)
            if (const auto l = hold->limb[h]; l >= 1 && l <= partCount && finite(hold->at[h])) {
                now[l - 1] = true;
                s.at[l - 1] = hold->at[h];
            }
    for (unsigned i = 0; i < partCount; ++i)
        ease(s.held[i], now[i], holdRise, holdFall);
    ease(s.limp, hold && hold->limp, limpRise, limpFall);
    ease(s.stiff, stiff, stiffRise, stiffFall);
    ease(s.awake, stiff && hold->awake, awakeRise, awakeFall);
    {
        const bool on = hold && finite(hold->lean) && !hold->limp;
        s.lean += ((on ? limited(hold->lean, .6f) : Vec3{}) - s.lean) * (1 - std::exp(-(on ? 45.f : 9.f) * dt));
        if (!on && length(s.lean) < 2e-3f)
            s.lean = {};
        const float feet = on && finite(hold->foot[0]) && finite(hold->foot[1]) ? std::clamp(hold->feet, 0.f, 1.f) : 0.f;
        if (feet > 0)
            for (int i = 0; i < 2; ++i)
                s.foot[i] = hold->foot[i];
        s.feet = feet > 0 ? feet : std::max(0.f, s.feet - dt / .2f);
        s.unsteady += ((on ? std::clamp(hold->unsteady, 0.f, 1.f) : 0.f) - s.unsteady) * (1 - std::exp(-10 * dt));
        if (on && hold->jolt.any) {
            s.jolt = hold->jolt;
        } else if (s.jolt.any) {
            // Let go of in the middle of it: it dies away.
            const float w = std::exp(-12 * dt);
            auto& j = s.jolt;
            float left = 0;
            for (Vec3* v : {&j.head, &j.chest, &j.gut, &j.arm[0], &j.arm[1]}) {
                *v = *v * w;
                left = std::max(left, length(*v));
            }
            for (float& k : j.knee)
                left = std::max(left, k *= w);
            if (left < 4e-3f)
                j = {};
        }
        const bool fends = hold && (hold->fend == leftArm || hold->fend == rightArm) && finite(hold->fendAt);
        if (fends) {
            s.fendArm = hold->fend;
            s.fendAt = hold->fendAt;
        }
        ease(s.fend, fends, .35f, .2f);
    }
    // Nobody in step with another.
    if (s.awake <= 0)
        s.time = hold ? static_cast<float>(hold->record / 64 % 97) * .37f : 0.f;
    s.time += dt;
    if (s.stiff <= 0) {
        s.kept.clear();
        s.dropped = {};
    }
    for (unsigned i = 0; i < limbCount; ++i) {
        const unsigned mid = i + limbCount;
        if (stiff && !now[i] && !now[mid] && (s.held[i] > 0 || s.held[mid] > 0)) {
            s.dropped[i] = true;
            s.held[i] = s.held[mid] = 0;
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
    if (s.limp <= 0 && (s.feet > 0 || length(s.lean) > 1e-3f || s.jolt.any)) {
        sway(joints, rig, place, s, now);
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
            const unsigned by = s.held[i] > 0 ? i : i + limbCount;
            const Vec3 up = s.at[by] - place.toWorld(hip);
            if (s.held[by] <= 0 || length(up) < .05f)
                continue;
            const float over = off * guard_pose::smooth01(s.held[by]) *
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
    const float awake = guard_pose::smooth01(s.awake) * guard_pose::smooth01(s.stiff), t = s.time;
    const float headHeld = guard_pose::smooth01(s.held[headPart]);
    if (awake > 0) {
        // He twists and breathes, and looks about.
        const float w = awake * (1 - .7f * headHeld);
        guard_pose::turn(joints, rig.body.belowChest,
                         Quat::around(frame.up, (.09f * std::sin(1.9f * t) + .05f * std::sin(3.1f * t + 1)) * w) *
                             Quat::around(frame.left, .05f * std::sin(2.4f * t) * w),
                         frame.chest);
        guard_pose::turn(joints, rig.body.belowHead,
                         Quat::around(frame.up, (.2f * std::sin(.9f * t) + .08f * std::sin(2.3f * t)) * w),
                         at(joints, rig.body.head));
    }
    if (headHeld > 0) {
        // His head goes with the hand: most of it in his back, the rest in
        // his neck, neither further than it bends.
        const auto toward = [&](const std::vector<std::int16_t>& list, Vec3 pivot, float share, float most) {
            const Vec3 centre = headCentre(at(joints, rig.body.chest), at(joints, rig.body.head));
            const Vec3 from = centre - pivot, to = place.toModel(s.at[headPart]) - pivot;
            const float angle = std::acos(std::clamp(dot(from, to) / std::max(length(from) * length(to), 1e-6f), -1.f, 1.f));
            if (!(angle > 1e-3f))
                return;
            guard_pose::turn(joints, list, guard_pose::partial(guard_pose::between(from, to),
                                                               headHeld * std::min(share, most / angle)), pivot);
        };
        toward(rig.body.belowChest, at(joints, rig.body.chest), .6f, .5f);
        toward(rig.body.belowHead, at(joints, rig.body.head), 1.f, .7f);
    }
    const Vec3 breast = at(joints, rig.body.chest);
    for (unsigned i = 0; i < limbCount; ++i) {
        if (!rig.has(i))
            continue;
        const auto& limb = rig.limb(i);
        const unsigned middle = i + limbCount;
        if (awake > 0 && !s.dropped[i] && s.held[i] <= 0 && s.held[middle] <= 0) {
            // His free hands half up before him, his legs treading the air.
            const float side = i % 2 == 0 ? 1.f : -1.f, beat = t * (i < 2 ? 2.7f : 3.3f) + (i % 2) * 2.6f;
            const Vec3 from = at(joints, limb.upper);
            const float span = length(at(joints, limb.lower) - from) + length(at(joints, limb.hand) - at(joints, limb.lower));
            if (i < 2)
                guard_pose::reach(joints, limb,
                                  breast + (frame.forward * (.36f + .04f * std::sin(beat)) + frame.left * (side * (.2f + .03f * std::sin(beat * .7f))) +
                                            frame.up * (.02f + .05f * std::sin(beat + 1))) * frame.scale,
                                  frame.up * -1.f + frame.left * (side * .7f), awake * .85f);
            else if (off > 0)
                guard_pose::reach(joints, limb,
                                  from + frame.up * (-span * (.88f + .05f * std::sin(beat))) +
                                      frame.forward * (span * .16f * std::sin(beat + 1.2f)),
                                  frame.forward, awake * off * .85f);
        }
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
        if (i < 2 && s.fend > 0 && s.fendArm == i + 1 && s.held[i] <= 0 && s.held[middle] <= 0)
            guard_pose::reach(joints, limb, place.toModel(s.fendAt), loose, guard_pose::smooth01(s.fend) * .95f);
        const float midHeld = guard_pose::smooth01(s.held[middle]);
        if (midHeld > 0) {
            // By the elbow or the knee: that goes to the hand, and below it he
            // hangs if he hangs at all.
            const Vec3 pivot = at(joints, limb.upper);
            guard_pose::turn(joints, limb.belowUpper,
                             guard_pose::partial(guard_pose::between(at(joints, limb.lower) - pivot,
                                                                     place.toModel(s.at[middle]) - pivot), midHeld), pivot);
            const float below = midHeld * std::max(limp, s.dropped[i] ? 1.f : .6f * off);
            const Vec3 joint = at(joints, limb.lower);
            guard_pose::turn(joints, limb.belowLower,
                             guard_pose::partial(guard_pose::between(at(joints, limb.hand) - joint,
                                                                     place.way({0, -1, 0})), below), joint);
        }
        if (s.held[i] > 0) {
            // With his elbow in the other hand, it bends that way.
            const Vec3 to = place.toModel(s.at[i]), from = at(joints, limb.upper);
            const Vec3 by = midHeld > 0 ? place.toModel(s.at[middle]) - (from + to) * .5f : pole;
            guard_pose::reach(joints, limb, to, by, guard_pose::smooth01(s.held[i]));
        }
        if (midHeld > 0 || (awake > 0 && !s.dropped[i] && s.held[i] <= 0)) {
            // Let go, it falls from where it is now.
            w.end = place.toWorld(at(joints, limb.hand));
            w.velocity = {};
        }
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
    // How far each empty palm is from the nearest person or thing it could take
    // hold of, metres; again each step.
    void (*nearby)(const float gap[2]){};
    // A line for the session's log.
    void (*note)(const char* text){};
    // How thick what each hand has is where it has it (a radius, metres; 0
    // nothing): its fingers close round that.
    void (*holding)(const float thick[2]){};
};
constexpr std::uint32_t most = 8;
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
