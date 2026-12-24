#pragma once
#include "math.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
// The guns of the body the player is in (docs/TAKEOVER.md; the player, December
// 23): the trigger fires, down at the waist it is reloaded, and the magazine is
// the weapon's. Engine independent.
namespace spidy::guns {
enum class Kind : std::uint32_t { none, pistol, rifle, sniper, rocket, count };
struct Spec {
    const char* name;
    int rounds;
    float between;  // s from one shot to the next
    bool holds;     // goes on for as long as the trigger is held
    float damage, reach, blast, reload, length, kick;
};
constexpr Spec specs[] = {{"", 0, 1, false, 0, 0, 0, 1, 0, 0},
                          {"PISTOL", 12, .16f, false, 18, 60, 0, 1.1f, .24f, .6f},
                          {"RIFLE", 30, .11f, true, 9, 90, 0, 1.6f, .62f, .45f},
                          {"SNIPER", 5, .9f, false, 60, 200, 0, 1.9f, .85f, 1.f},
                          {"ROCKET", 1, .8f, false, 70, 120, 4.5f, 2.2f, .8f, 1.f}};
static_assert(std::size(specs) == static_cast<unsigned>(Kind::count));
constexpr const Spec& of(Kind k) {
    return specs[static_cast<unsigned>(k) < static_cast<unsigned>(Kind::count) ? static_cast<unsigned>(k) : 0];
}
// Whether a hand is down at the waist: well under the eyes, and by the body.
inline bool atWaist(Vec3 head, Vec3 hand, float eye) {
    const Vec3 to = hand - head;
    return finite(to) && -to.y > std::max(.5f, eye * .37f) && std::hypot(to.x, to.z) < .5f;
}
class Gun {
  public:
    static constexpr float lowered = .12f, pulled = .55f, eased = .3f;
    enum class Does { nothing, fires, clicks, reloads, loaded };
    void take(Kind kind, int rounds = -1) {
        *this = {};
        kind_ = kind;
        rounds_ = rounds < 0 ? of(kind).rounds : std::min(rounds, of(kind).rounds);
        down_ = true; // a trigger held as it is taken is no shot
    }
    Does update(float dt, float trigger, bool waist) {
        dt = std::isfinite(dt) ? std::clamp(dt, 0.f, .1f) : 0.f;
        if (kind_ == Kind::none)
            return Does::nothing;
        const auto& s = of(kind_);
        wait_ = std::max(0.f, wait_ - dt);
        const bool was = down_;
        down_ = trigger > (down_ ? eased : pulled);
        if (left_ > 0) {
            if ((left_ -= dt) > 0)
                return Does::nothing;
            left_ = 0;
            rounds_ = s.rounds;
            return Does::loaded;
        }
        low_ = waist ? low_ + dt : 0;
        if (low_ > lowered && rounds_ < s.rounds) {
            left_ = s.reload;
            return Does::reloads;
        }
        if (!down_ || waist || wait_ > 0 || (was && !(s.holds && rounds_ > 0)))
            return Does::nothing;
        wait_ = s.between;
        if (rounds_ <= 0)
            return Does::clicks;
        --rounds_;
        return Does::fires;
    }
    Kind kind() const {
        return kind_;
    }
    int rounds() const {
        return rounds_;
    }
    // How far the reload is, 0..1; 0 when none is under way.
    float loading() const {
        return left_ > 0 ? 1 - left_ / of(kind_).reload : 0.f;
    }
    bool reloading() const {
        return left_ > 0;
    }
    bool low() const {
        return kind_ != Kind::none && rounds_ * 4 <= of(kind_).rounds;
    }

  private:
    Kind kind_{};
    int rounds_{};
    float wait_{}, left_{}, low_{};
    bool down_{};
};
// How far along a shot from `from` meets somebody who stands at `feet`, so tall;
// below 0: past him.
inline float meets(Vec3 from, Vec3 way, Vec3 feet, float tall, float wide = .3f) {
    const Vec3 up{0, std::max(.4f, tall - .25f), 0}, base = feet + Vec3{0, .15f, 0}, w = from - base;
    const float b = dot(way, up), c = dot(up, up), d = dot(way, w), e = dot(up, w), D = c - b * b;
    if (!finite(from) || !finite(feet) || std::abs(length(way) - 1) > .05f)
        return -1;
    float t = D > 1e-5f ? std::clamp((e - b * d) / D, 0.f, 1.f) : .5f;
    const float s = b * t - d;
    if (s < 0)
        return -1;
    return length(w + way * s - up * t) <= wide ? std::max(0.f, s - wide * .5f) : -1.f;
}
// Something pointed at, gripped and pulled to the hand: it comes as the hand
// draws back a little, or after a moment of the grip held.
class Pull {
  public:
    static constexpr float back = .06f, quick = .9f, wait = .35f;
    void begin(Vec3 hand) { // the hand, from the head
        on_ = true;
        from_ = was_ = hand;
        for_ = 0;
    }
    // True once: it comes now.
    bool update(float dt, Vec3 hand, Vec3 way) {
        if (!on_ || !(dt > 0))
            return false;
        for_ += std::min(dt, .1f);
        const float speed = length(hand - was_) / std::max(dt, .004f);
        was_ = hand;
        if (dot(from_ - hand, way) < back && !(speed > quick && for_ > .03f) && for_ < wait)
            return false;
        on_ = false;
        return true;
    }
    bool on() const {
        return on_;
    }
    void stop() {
        on_ = false;
    }

  private:
    bool on_{};
    Vec3 from_{}, was_{};
    float for_{};
};
// How well a hand at `from` that points along `way` is at something: 0 not at
// all; nearer to the line is better, and what is at the hand itself best.
inline float pointed(Vec3 from, Vec3 way, Vec3 at, float most = 7.f) {
    const Vec3 to = at - from;
    const float far_ = length(to), along = dot(to, way);
    if (!finite(at) || !(far_ < most))
        return 0;
    if (far_ < .35f)
        return 2 - far_;
    if (along < .2f)
        return 0;
    const float off = length(to - way * along), wide = .12f + along * .11f;
    return off < wide ? 1 - off / wide * .9f : 0.f;
}
// Two feet that step as he goes, rather than slide: each stays where it stands
// until he is too far from it, and swings on ahead.
class Gait {
  public:
    static constexpr float apart = .11f, far_ = .3f, still = .14f, lift = .11f;
    // at: the ground under him; facing level; v: how he goes.
    void update(float dt, Vec3 at, Vec3 facing, Vec3 v) {
        dt = std::isfinite(dt) ? std::clamp(dt, 0.f, .05f) : 0.f;
        facing.y = v.y = 0;
        facing = length(facing) > .1f ? normalized(facing) : Vec3{0, 0, 1};
        const Vec3 left{facing.z, 0, -facing.x};
        const float speed = length(v), swing = std::clamp(.36f - .046f * speed, .15f, .36f);
        const auto home = [&](int i) { return at + left * (i ? -apart : apart); };
        if (!known_ || length(foot_[0] - at) > 1.6f || length(foot_[1] - at) > 1.6f) {
            known_ = true;
            for (int i = 0; i < 2; ++i) {
                foot_[i] = home(i);
                t_[i] = 1;
            }
        }
        for (int i = 0; i < 2; ++i) {
            const Vec3 to = home(i) + v * (swing * .55f + .06f);
            if (t_[i] < 1) {
                t_[i] = std::min(1.f, t_[i] + dt / swing);
                foot_[i] = from_[i] + (to - from_[i]) * t_[i];
                foot_[i].y = at.y + lift * std::min(1.f, .5f + speed * .2f) * 4 * t_[i] * (1 - t_[i]);
                continue;
            }
            foot_[i].y = at.y;
            const Vec3 off = foot_[i] - home(i);
            const float over = std::hypot(off.x, off.z), most = speed > .25f ? std::clamp(far_ - .05f * speed, .08f, far_) : still;
            // The one further behind first, and never both.
            const Vec3 other = foot_[1 - i] - home(1 - i);
            if (over > most && t_[1 - i] >= 1 && over >= std::hypot(other.x, other.z) - 1e-4f) {
                from_[i] = foot_[i];
                t_[i] = 0;
            }
        }
    }
    void reset() {
        known_ = false;
    }
    Vec3 foot(int i) const {
        return foot_[i];
    }
    bool swings(int i) const {
        return t_[i] < 1;
    }

  private:
    Vec3 foot_[2]{}, from_[2]{};
    float t_[2]{1, 1};
    bool known_{};
};
// The lunge of his own (within 5 m): at the one he is after, a fist or, one in
// three, a kick.
class Lunge {
  public:
    static constexpr float from = 1.25f, reach = 5.f, speed = 9.5f, arm = 1.f, most = .8f;
    void go(std::uint64_t at, float hard) {
        at_ = at;
        hard_ = hard;
        for_ = 0;
        kicks_ = ++count_ % 3 == 0;
    }
    // to: where that one is from him. The velocity he goes at; lands: once, as he is there.
    Vec3 update(float dt, Vec3 to, bool there, bool& lands) {
        lands = false;
        if (!at_)
            return {};
        for_ += dt;
        to.y = 0;
        const float far_ = length(to);
        if (!there || for_ > most) {
            at_ = 0;
            return {};
        }
        if (far_ <= arm + .15f) {
            lands = true;
            at_ = 0;
            return {};
        }
        return to * (std::min(speed, (far_ - arm) * 14 + 1) / far_);
    }
    std::uint64_t at() const {
        return at_;
    }
    bool kicks() const {
        return kicks_;
    }
    float hard() const {
        return hard_;
    }
    void stop() {
        at_ = 0;
    }

  private:
    std::uint64_t at_{};
    float for_{}, hard_{};
    unsigned count_{};
    bool kicks_{};
};
// The way a gun in the hand points: its own axis that is nearest to where the
// hand does, and the hand's when none is.
inline Vec3 barrel(const Vec3 (&axes)[3], Vec3 aim) {
    Vec3 best = aim;
    float most = .8f;
    for (const auto& a : axes)
        for (const float sign : {1.f, -1.f}) {
            const float n = length(a);
            if (!(n > .5f && n < 2))
                continue;
            const Vec3 way = a * (sign / n);
            if (const float d = dot(way, aim); d > most) {
                most = d;
                best = way;
            }
        }
    return best;
}
// Its sounds where the game has none to give, 16-bit mono WAV made here: the
// magazine out, in, and the slide; a dry click; a shot.
enum class Sound { reload, click, shot, lockOn, lockOff }; // the last two: the lock's tones
inline std::vector<std::uint8_t> wave(Sound what, unsigned rate) {
    const float seconds = what == Sound::reload ? 1.05f : what == Sound::click ? .09f : what == Sound::shot ? .45f : .16f;
    const auto count = static_cast<std::uint32_t>(seconds * rate);
    std::vector<std::uint8_t> out(44 + count * 2ull);
    const auto put = [&](size_t at, std::uint32_t v, unsigned bytes) {
        for (unsigned b = 0; b < bytes; ++b)
            out[at + b] = static_cast<std::uint8_t>(v >> (8 * b));
    };
    const char riff[] = "RIFF", fmt[] = "WAVEfmt ", data[] = "data";
    std::copy_n(riff, 4, out.begin());
    put(4, 36 + count * 2, 4);
    std::copy_n(fmt, 8, out.begin() + 8);
    put(16, 16, 4);
    put(20, 1, 2);
    put(22, 1, 2);
    put(24, rate, 4);
    put(28, rate * 2, 4);
    put(32, 2, 2);
    put(34, 16, 2);
    std::copy_n(data, 4, out.begin() + 36);
    put(40, count * 2, 4);
    std::uint32_t seed = 77231u;
    float low{};
    const auto clack = [](float t, float at, float pitch, float hold) {
        const float s = t - at;
        return s < 0 ? 0.f : std::exp(-s / hold) * (std::sin(6.2831853f * pitch * s) + .6f * std::sin(6.2831853f * pitch * 2.76f * s));
    };
    const auto hiss = [](float t, float at, float hold) { return t < at ? 0.f : std::exp(-(t - at) / hold); };
    for (std::uint32_t i = 0; i < count; ++i) {
        const float t = static_cast<float>(i) / rate;
        seed = seed * 1664525u + 1013904223u;
        const float noise = static_cast<float>(seed >> 8) / 8388608.f - 1;
        float v{};
        if (what == Sound::reload)
            v = .35f * clack(t, .02f, 1150, .018f) + .3f * noise * hiss(t, .02f, .025f) + .4f * clack(t, .45f, 760, .025f) +
                .4f * noise * hiss(t, .45f, .03f) + .3f * clack(t, .78f, 1500, .016f) + .35f * noise * hiss(t, .78f, .03f) +
                .45f * clack(t, .9f, 980, .022f) + .4f * noise * hiss(t, .9f, .022f);
        else if (what == Sound::click)
            v = .4f * clack(t, .002f, 2100, .007f) + .2f * noise * hiss(t, .002f, .006f);
        else if (what == Sound::lockOn || what == Sound::lockOff) {
            // Two short tones, up for on and down for off.
            const bool on = what == Sound::lockOn, second = t >= .07f;
            const float pitch = on == second ? 1760.f : 1175.f, s = second ? t - .07f : t;
            v = .38f * std::sin(6.2831853f * pitch * s) * std::min(1.f, s / .003f) * std::exp(-s * (second ? 34.f : 24.f));
        }
        else {
            low += (noise - low) * (.08f + .5f * std::exp(-t * 40));
            v = std::tanh(3.f * low * std::exp(-t * 11) + 1.2f * noise * std::exp(-t * 60) + std::sin(6.2831853f * 95 * t) * std::exp(-t * 22));
        }
        v = std::clamp(v * std::clamp((seconds - t) / .02f, 0.f, 1.f) * .8f, -1.f, 1.f);
        put(44 + i * 2ull, static_cast<std::uint32_t>(static_cast<std::uint16_t>(static_cast<std::int16_t>(v * 32000))), 2);
    }
    return out;
}
// How far a hand (or what it holds, `long_` ahead of it) has to come back so as
// not to be in something `hit` m from where it starts; 0: it is clear.
inline float comesBack(float hit, float reach) {
    return hit >= 0 && hit < reach ? reach - hit : 0.f;
}
} // namespace spidy::guns
