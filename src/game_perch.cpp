// Off a perch by the stick (game_perch.hpp). Addresses are image offsets in
// the supported Spider-Man.exe.
#include "spidy/game_perch.hpp"
#include <MinHook.h>
#include <atomic>
#include <cstring>
#include <windows.h>
using namespace spidy;
namespace {
// HeroStatePerchIdleLocal's check of what to do next (its table's slot 12;
// its transition manager at +0x108), and the manager's way from the ground
// onto a perch or a beam (+0x4c0). The manager's flags at +0x154: 1<<26, no
// perch now.
constexpr uintptr_t idleRva = 0xad4890, fromGroundRva = 0x989a80, managerVtable = 0x38b4350, managerAt = 0x108,
                    runSlot = 0x70, runRva = 0x96dea0, flagsAt = 0x154;
constexpr uint32_t noPerch = 1u << 26;
using IdleFn = uint8_t(__fastcall*)(void*);
using GroundFn = uint8_t(__fastcall*)(void*, uint8_t);
using RunFn = uint8_t(__fastcall*)(void*, int, int, uint8_t, uint8_t, uint32_t, uint32_t, uint32_t, float, uint8_t);
IdleFn idle{};
GroundFn fromGround{};
uintptr_t base{};
void* hooks[2]{};
bool made{};
std::atomic<bool> enabled{};
std::atomic<uint64_t> perchedAt{}, leaveUntil{}, walkingUntil{};
std::atomic<uint32_t> leftCount{}, refusedCount{};
SRWLOCK lifecycle = SRWLOCK_INIT;
bool read(uintptr_t p, void* out, size_t n) {
    __try {
        if (p < 0x10000)
            return false;
        std::memcpy(out, reinterpret_cast<const void*>(p), n);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
uintptr_t pointer(uintptr_t p) {
    uintptr_t v{};
    return read(p, &v, sizeof(v)) ? v : 0;
}
// The walk, asked for as the game's own zip to a ledge asks for it.
bool walkOff(uintptr_t manager) {
    __try {
        return reinterpret_cast<RunFn>(base + runRva)(reinterpret_cast<void*>(manager), 1, 0, 0, 0, 0xccf0abb4,
                                                       0xbc424c14, 0x6c5e4010, 0.f, 0) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
uint8_t __fastcall idleHook(void* state) {
    if (enabled.load(std::memory_order_relaxed)) {
        const auto now = GetTickCount64();
        perchedAt = now;
        if (now < leaveUntil.load()) {
            const auto manager = pointer(reinterpret_cast<uintptr_t>(state) + managerAt);
            if (manager && pointer(manager) == base + managerVtable) {
                leaveUntil = 0;
                if (walkOff(manager)) {
                    ++leftCount;
                    perchedAt = 0;
                    return 1;
                }
                ++refusedCount;
            }
        }
    }
    return idle(state);
}
uint8_t __fastcall groundHook(void* manager, uint8_t beams) {
    if (!enabled.load(std::memory_order_relaxed) || GetTickCount64() >= walkingUntil.load())
        return fromGround(manager, beams);
    auto* flags = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(manager) + flagsAt);
    const uint32_t before = *flags & noPerch;
    *flags |= noPerch;
    const auto result = fromGround(manager, beams);
    if (!before)
        *flags &= ~noPerch;
    return result;
}
} // namespace
uint32_t game_perch::start(uintptr_t imageBase) {
    constexpr uint8_t a[] = {0x40, 0x53, 0x48, 0x83, 0xec, 0x70, 0x48, 0x8b, 0xd9, 0x48, 0x8d, 0x15};
    constexpr uint8_t b[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10, 0x56, 0x57, 0x41, 0x56};
    constexpr uint8_t c[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57};
    AcquireSRWLockExclusive(&lifecycle);
    uint32_t result{};
    uint8_t have[16]{};
    const auto is = [&](uintptr_t rva, const uint8_t* want, size_t n) {
        return read(imageBase + rva, have, n) && !std::memcmp(have, want, n);
    };
    do {
        if (enabled.load())
            break;
        if (!made) {
            if (!is(idleRva, a, sizeof(a)) || !is(fromGroundRva, b, sizeof(b)) || !is(runRva, c, sizeof(c)) ||
                pointer(imageBase + managerVtable + runSlot) != imageBase + runRva) {
                result = 9701;
                break;
            }
            base = imageBase;
            const auto s = MH_Initialize();
            if (s != MH_OK && s != MH_ERROR_ALREADY_INITIALIZED) {
                result = 9702;
                break;
            }
            hooks[0] = reinterpret_cast<void*>(base + idleRva);
            hooks[1] = reinterpret_cast<void*>(base + fromGroundRva);
            if (MH_CreateHook(hooks[0], reinterpret_cast<void*>(idleHook), reinterpret_cast<void**>(&idle)) != MH_OK) {
                result = 9703;
                break;
            }
            if (MH_CreateHook(hooks[1], reinterpret_cast<void*>(groundHook), reinterpret_cast<void**>(&fromGround)) !=
                MH_OK) {
                MH_RemoveHook(hooks[0]);
                result = 9703;
                break;
            }
            made = true;
        }
        perchedAt = leaveUntil = walkingUntil = 0;
        for (auto* h : hooks)
            if (const auto s = MH_EnableHook(h); s != MH_OK && s != MH_ERROR_ENABLED)
                result = 9704;
        if (result)
            for (auto* h : hooks)
                MH_DisableHook(h);
        else
            enabled = true;
    } while (false);
    ReleaseSRWLockExclusive(&lifecycle);
    return result;
}
void game_perch::stop() {
    AcquireSRWLockExclusive(&lifecycle);
    if (enabled.exchange(false))
        for (auto* h : hooks)
            MH_DisableHook(h);
    ReleaseSRWLockExclusive(&lifecycle);
}
bool game_perch::perched() {
    const auto at = perchedAt.load();
    return enabled.load() && at && GetTickCount64() - at < 120;
}
void game_perch::stick(float tilt, bool leaves) {
    const auto now = GetTickCount64();
    if (tilt >= Config{}.walks)
        walkingUntil = now + 250;
    if (leaves)
        leaveUntil = now + 150;
}
game_perch::Counts game_perch::counts() {
    return {leftCount.load(), refusedCount.load()};
}
