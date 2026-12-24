#pragma once
#include "tracking.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

// The black suit's tendrils as the player's own mod has them (TangoTed's PS5
// symbiote; December 23: "The feature works but wrong suit and tendrils
// style"): its model has four, seven joints each, on the iron spider arms' rig.
// Each one's joints are laid along a line of ours. Joints: model space, sixteen
// floats each, the three axes and then the place, as body_ik has them.
namespace spidy::tendril_rig {
constexpr unsigned legs = 4, joints = 7, points = joints + 1;
// The first two are the hands', left and right; the others the idle ones.
constexpr const char* names[legs][joints] = {
    {"LF_spiderlegA_root", "LF_spiderlegA_A", "LF_spiderlegA_B", "LF_spiderlegA_C", "LF_spiderlegA_D", "LF_spiderlegA_E", "LF_spiderlegA_F"},
    {"RT_spiderlegA_root", "RT_spiderlegA_A", "RT_spiderlegA_B", "RT_spiderlegA_C", "RT_spiderlegA_D", "RT_spiderlegA_E", "RT_spiderlegA_F"},
    {"LF_spiderlegB_root", "LF_spiderlegB_A", "LF_spiderlegB_B", "LF_spiderlegB_C", "LF_spiderlegB_D", "LF_spiderlegB_E", "LF_spiderlegB_F"},
    {"RT_spiderlegB_root", "RT_spiderlegB_A", "RT_spiderlegB_B", "RT_spiderlegB_C", "RT_spiderlegB_D", "RT_spiderlegB_E", "RT_spiderlegB_F"},
};
struct Line {
    std::array<Vec3, points> at{};
    float thick = 1;
    // Given from where the player stood, `from`: his end goes with him to the
    // image drawn, and the far end stays where it holds, as much as `held` says.
    Vec3 from{};
    float held{};
    Vec3 seen(unsigned k, Vec3 hero) const {
        const float stays = held * static_cast<float>(k) / (points - 1);
        return at[k] + hero * (1 - stays) + from * stays;
    }
};
using Lines = std::array<Line, legs>;
// As many of the mod's as are ever out at once: one for the hands, all of them
// for the slam and while the suit takes him over.
constexpr unsigned most = 3;
using Sets = std::array<Lines, most>;
// Two of them wound about each other for the web of one hand (the player,
// December 24: the black suit's webs, for the swing and the pull): from `path`'s
// first point through the edges it bends round to its last. `slack`: how far it
// hangs, m; `go`: how far out of the hand it is by now, 0 to 1.
inline void web(Lines& out, unsigned hand, const Vec3* path, unsigned count, float slack, float go, float seconds, Vec3 anchor,
                float thick = 1) {
    if (hand > 1 || !path || count < 2)
        return;
    float whole{};
    for (unsigned i = 1; i < count; ++i)
        whole += length(path[i] - path[i - 1]);
    const auto on = [&](float u) {
        float left = std::clamp(u, 0.f, 1.f) * whole;
        for (unsigned i = 1; i < count; ++i) {
            const float part = length(path[i] - path[i - 1]);
            if (left <= part || i + 1 == count)
                return path[i - 1] + (path[i] - path[i - 1]) * (part > 1e-4f ? std::min(left / part, 1.f) : 0.f);
            left -= part;
        }
        return path[count - 1];
    };
    const Vec3 way = whole > 1e-3f && length(path[count - 1] - path[0]) > 1e-3f ? normalized(path[count - 1] - path[0]) : Vec3{0, 1, 0};
    const Vec3 a = normalized(cross(way, std::abs(way.y) < .9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0})), b = cross(way, a);
    go = std::clamp(go, 0.f, 1.f);
    for (unsigned n = 0; n < 2; ++n) {
        auto& line = out[hand + 2 * n];
        const float side = n ? -1.f : 1.f;
        for (unsigned k = 0; k < points; ++k) {
            const float u = go * static_cast<float>(k) / (points - 1);
            const float bow = std::sin(3.14159265f * static_cast<float>(k) / (points - 1));
            const float angle = 3.4f * u * side + n * 3.14159265f + .25f * std::sin(seconds * 4 + k);
            const float round = bow * std::min(.14f, .012f + .012f * whole) * (1 + .25f * std::sin(seconds * 6 + k * 1.7f + n));
            line.at[k] = on(u) + (a * std::cos(angle) + b * std::sin(angle)) * round - Vec3{0, slack * bow, 0} - anchor;
        }
        line.thick = std::max(.001f, thick * (n ? .75f : 1.f) * std::min(1.f, go * 5));
        line.from = anchor;
        line.held = go;
    }
}
// No strand is left over for his back (the player, December 24: "extra tendrils
// following me on my back"): those of a hand with no web lie along the other's.
inline void onlyWebs(Lines& out, bool left, bool right) {
    if (left == right)
        return;
    for (unsigned n = 0; n < 2; ++n)
        out[(left ? 1 : 0) + 2 * n] = out[(left ? 0 : 1) + 2 * n];
}
struct Rig {
    std::array<std::array<int, joints>, legs> joint{};
    std::vector<float> rest;
};
// Where its joints are in the mod's model (30 of them, the first its body).
inline Rig known(const float* rest) {
    Rig r;
    for (unsigned l = 0; l < legs; ++l)
        for (unsigned k = 0; k < joints; ++k)
            r.joint[l][k] = static_cast<int>(1 + l * joints + k);
    r.rest.assign(rest, rest + 30 * 16);
    return r;
}
// The least turn that takes one direction to another.
inline Quat leastTurn(Vec3 a, Vec3 b) {
    const float d = dot(a, b);
    if (d < -.9995f) {
        const Vec3 side = normalized(std::abs(a.y) < .9f ? cross(a, {0, 1, 0}) : cross(a, {1, 0, 0}));
        return {side.x, side.y, side.z, 0};
    }
    const Vec3 c = cross(a, b);
    Quat q{c.x, c.y, c.z, 1 + d};
    const float n = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return {q.x / n, q.y / n, q.z / n, q.w / n};
}
// `out`: the skeleton's joints; `lines`: in its model space.
inline bool lay(float* out, const Rig& rig, const Lines& lines) {
    const auto place = [&](int j) { return Vec3{rig.rest[j * 16 + 12], rig.rest[j * 16 + 13], rig.rest[j * 16 + 14]}; };
    bool any{};
    for (unsigned l = 0; l < legs; ++l) {
        const auto& line = lines[l];
        const auto& j = rig.joint[l];
        if (std::any_of(line.at.begin(), line.at.end(), [](Vec3 p) { return !finite(p); }))
            continue;
        Quat turn{};
        for (unsigned k = 0; k < joints; ++k) {
            const unsigned from = k + 1 < joints ? k : k - 1;
            const Vec3 was = place(j[from + 1]) - place(j[from]);
            const Vec3 next = line.at[k + 1] - (k ? line.at[k - 1] : line.at[k]);
            if (length(was) > 1e-5f && length(next) > 1e-5f) {
                const Vec3 now = turn.rotate(normalized(was));
                turn = leastTurn(now, normalized(next)) * turn;
            }
            float* m = out + j[k] * 16;
            const float* r = rig.rest.data() + j[k] * 16;
            for (int a = 0; a < 3; ++a) {
                const Vec3 axis = turn.rotate({r[a * 4], r[a * 4 + 1], r[a * 4 + 2]}) * std::max(line.thick, .001f);
                m[a * 4] = axis.x;
                m[a * 4 + 1] = axis.y;
                m[a * 4 + 2] = axis.z;
            }
            m[12] = line.at[k].x;
            m[13] = line.at[k].y;
            m[14] = line.at[k].z;
        }
        any = true;
    }
    // As webs, the model's own body is nothing but a point in the hand.
    if (any && lines[0].held > 0) {
        std::uint32_t used{};
        for (const auto& leg : rig.joint)
            for (const int j : leg)
                if (j >= 0 && j < 32)
                    used |= 1u << j;
        for (std::size_t j = 0; j < 32 && (j + 1) * 16 <= rig.rest.size(); ++j)
            if (!(used >> j & 1)) {
                float* m = out + j * 16;
                for (int a = 0; a < 12; ++a)
                    m[a] = a % 5 == 0 ? .001f : 0.f;
                m[12] = lines[0].at[0].x;
                m[13] = lines[0].at[0].y;
                m[14] = lines[0].at[0].z;
            }
    }
    return any;
}
} // namespace spidy::tendril_rig
