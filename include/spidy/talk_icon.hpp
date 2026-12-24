#pragma once
#include "overlay_text.hpp"
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace spidy {
// The picture and name of an ally while he speaks, as the game shows a caller's.
// The picture is the player's own: talkIconSide x talkIconSide RGB bytes, top
// row first, drawn as one small square of colour a pixel, cut to a circle.
constexpr unsigned talkIconSide = 96;
inline void appendTalkIcon(std::vector<Vertex>& out, std::span<const uint8_t> rgb, std::string_view name,
                           Vec3 centre, Vec3 right, Vec3 up, float size) {
    constexpr unsigned n = talkIconSide;
    const float radius = size / 2;
    const auto at = [&](float x, float y) { return centre + right * x + up * y; };
    const auto quad = [&](Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 color) {
        for (const Vec3 p : {a, b, c, a, c, d})
            out.push_back({p, color, 1});
    };
    // A white ring round it.
    constexpr unsigned sides = 64;
    for (unsigned k = 0; k < sides; ++k) {
        const float a = 6.2831853f * k / sides, b = 6.2831853f * (k + 1) / sides;
        const float in = radius * .985f, rim = radius * 1.07f;
        quad(at(std::cos(a) * in, std::sin(a) * in), at(std::cos(a) * rim, std::sin(a) * rim),
             at(std::cos(b) * rim, std::sin(b) * rim), at(std::cos(b) * in, std::sin(b) * in), {.8f, .8f, .8f});
    }
    if (rgb.size() == std::size_t{n} * n * 3) {
        const auto light = [](uint8_t v) {
            const float s = v / 255.f;
            return s <= .04045f ? s / 12.92f : std::pow((s + .055f) / 1.055f, 2.4f);
        };
        const float cell = size / n;
        for (unsigned row = 0; row < n; ++row)
            for (unsigned col = 0; col < n; ++col) {
                const float x = (col + .5f) * cell - radius, y = radius - (row + .5f) * cell;
                if (x * x + y * y > radius * radius)
                    continue;
                const uint8_t* p = &rgb[(std::size_t{row} * n + col) * 3];
                const float h = cell / 2;
                quad(at(x - h, y - h), at(x + h, y - h), at(x + h, y + h), at(x - h, y + h),
                     {light(p[0]), light(p[1]), light(p[2])});
            }
    }
    TextStyle style;
    style.height = size * .16f;
    style.round = true;
    appendText(out, name, at(-textWidth(name, style.height) / 2, -radius - size * .26f), right, up, style);
}
} // namespace spidy
