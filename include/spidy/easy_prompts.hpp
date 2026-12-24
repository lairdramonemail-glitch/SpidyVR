#pragma once
#include <cstddef>
#include <cstdint>
// The prompts that are mashed, and the ones of the stick, pass by themselves; one
// that asks for a press is still the player's (his, December 23: "disable the
// button spam during car chases, make it pass automatically"; "same for the one
// where I have to move the left stick to center"; "except for the ones where it
// says press a button").
//
// The game has it all but the choice between them. Its options SkipQTEs (bit 1 of
// 6d0b510) and ButtonMashUseHold (bit 0) are asked as follows:
//   629f50, bit 1: by every prompt of a scene (CineQTEShotController...). It says
//     yes to those that ask from the mash's own code or the stick's.
//   bit 0, by the hero's struggles (a car stopped, a grip broken): a button held
//     counts as pressed over and over. It is set, and the button "held" for the
//     one question each of them asks of it (16990f0, 16980d0).
// Told apart by where the question comes from: the image offset it returns to.
// Engine independent (tests/core_tests.cpp).
namespace spidy::easy_prompts {
constexpr std::uintptr_t skipRva = 0x629f50, heldRva = 0x16990f0, downRva = 0x16980d0, optionsRva = 0x6d0b510;
constexpr std::uint32_t mashByHold = 1;
struct Span {
    std::uintptr_t from, to;
};
// CineQTEShotControllerAimAtPointsAction (the stick dragged to a circle, then a
// web: "drag the left stick to the circle still appears", December 24),
// ...ButtonMashAction and ...StickMotionAction.
constexpr Span scenes[] = {{0x62a740, 0x62d1b0}, {0x62d450, 0x62e720}, {0x632770, 0x633d00}};
// HeroStruggleButtonMash's states, and the car's (HeroStateVehicleTakedownLocal).
constexpr Span struggles[] = {{0xa60480, 0xa606c0}, {0xa79430, 0xa7955b}, {0xad7c40, 0xad8000}, {0xad8020, 0xad8140}, {0x9f9101, 0x9f91c3}};
template <std::size_t N> constexpr bool within(const Span (&spans)[N], std::uintptr_t at) {
    for (const auto& s : spans)
        if (at >= s.from && at < s.to)
            return true;
    return false;
}
constexpr bool passes(std::uintptr_t at) {
    return within(scenes, at);
}
constexpr bool holds(std::uintptr_t at) {
    return within(struggles, at);
}
} // namespace spidy::easy_prompts
