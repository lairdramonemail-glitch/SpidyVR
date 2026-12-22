#pragma once
#include <algorithm>
#include <cmath>

// What a hand's fingers do in VR (body_ik's Targets::Hand): a fist, or
// Spider-Man's web-shooting hand, the two middle fingers on the web shooter's
// trigger in the palm with the first finger, the little one and the thumb
// out. The web button brings the two fingers down as it goes down, and the
// hand is the shooting hand while the web leaves the wrist: once the web
// holds, the hand closes on it, a fist for as long as the button keeps it. A
// web that missed leaves the shooting hand for as long as the button is held.
// A web ball makes the pose for a moment. A hand that takes hold of the other
// hand's web grips it: a fist. A fast hand is a fist too, a punch, and stays
// the shooting hand while it shoots unless there is somebody to punch. With
// AIR FISTS off it is a fist only with somebody to punch: from November 5 to
// 11 that was the only way ("if I don't do anything they just spam a grab
// motion" after a fight or a launch), and others missed punching the air ("I
// liked when even if there wasn't a enemy I could punch and it would go into
// a fist"), so AIR FISTS (on by default) keeps the fist of before.
// Until October 12 a squeezed grip was a fist and nothing else, so every web
// left a clenched hand; the first build with the pose kept it 0.3 s ("the web
// shooting pose turns almost immidiatly to a fist"), the next for as long as
// the button was held, all through a swing ("when web connects and held lets
// change the hand to fist and not keep the horn pose", October 15).
namespace spidy {
struct HandPoseInput {
    bool tracked{};
    // The web button, 0..1 (Input's grip: the controller's grip, or its
    // trigger when the player swapped them). Past `press` it shoots.
    float web{};
    // The controller's own grip, 0..1: a clenched hand.
    float squeeze{};
    // The hand's speed against the head, m/s.
    float speed{};
    // It is on the other hand's web, about to take hold of it or holding it:
    // its button grips, and shoots nothing.
    bool gripping{};
    // Its own web holds: it hangs from something, or holds what it caught.
    bool holding{};
    // A web ball left it since the last frame.
    bool shot{};
    // An enemy is marked or within a fist's reach: a fast hand is a punch.
    bool fighting{};
    // AIR FISTS: a fast hand is a fist with nobody to punch too.
    bool airFists{};
    bool wallContact{}; // sticky palm, never a fist or a web-shooting pose
};
struct HandPose {
    float fist{}, shoot{}; // each 0..1; the shooting pose goes over the fist
};
struct HandPoseTuning {
    // A hand faster than slowSpeed closes, to a fist at fistSpeed (m/s), and
    // opens again at `open` per second.
    float slowSpeed = 1.2f, fistSpeed = 2.5f, open = 3;
    // The web button shoots past `press` and has let go below `release`, as
    // the swing has it (Swing::inputs).
    float press = .65f, release = .35f;
    // A web ball's pose stays whole this long; the pose comes at `in` per
    // second and goes at `out`.
    float ballSeconds = .5f, in = 20, out = 5;
    // A web that holds is the shot's until connectSeconds after it took hold
    // (on its way to what it hangs from); then the pose goes and the hand
    // closes on the web.
    float connectSeconds = .15f;
};
class HandPoser {
  public:
    explicit HandPoser(const HandPoseTuning& tuning = {}) : t_(tuning) {}
    // One headset frame, `seconds` after the last.
    HandPose update(float seconds, const HandPoseInput& in) {
        if (!in.tracked || in.wallContact) {
            fist_ = shoot_ = ball_ = held_ = 0;
            pressed_ = false;
            return {};
        }
        const float dt = std::isfinite(seconds) ? std::clamp(seconds, 0.f, .1f) : 0.f;
        const auto share = [](float v) { return std::isfinite(v) ? std::clamp(v, 0.f, 1.f) : 0.f; };
        const float web = share(in.web), squeeze = share(in.squeeze);
        const float punch = in.fighting || in.airFists
                                ? share((in.speed - t_.slowSpeed) / (t_.fistSpeed - t_.slowSpeed))
                                : 0.f;
        pressed_ = pressed_ ? web > t_.release : web > t_.press;
        ball_ = in.shot ? t_.ballSeconds : std::max(0.f, ball_ - dt);
        // On a web: the other hand's, or its own once the shot got there.
        held_ = in.holding ? held_ + dt : 0.f;
        const bool onWeb = in.gripping || (in.holding && held_ > t_.connectSeconds);
        // The button held, or on its way down; a web ball's moment. Not a
        // hand on a web.
        const float wanted = onWeb ? 0.f : pressed_ || ball_ > 0 ? 1.f : std::min(web / t_.press, 1.f);
        shoot_ = wanted > shoot_ ? std::min(wanted, shoot_ + t_.in * dt) : std::max(wanted, shoot_ - t_.out * dt);
        // A clenched or a fast hand, and one that grips a web (with the
        // trigger as the web button the grip itself is open).
        const float closed = std::max({squeeze, punch, onWeb ? web : 0.f});
        fist_ = std::max(closed, fist_ - t_.open * dt);
        return {fist_, shoot_ * (in.fighting ? 1 - punch : 1.f)};
    }

  private:
    HandPoseTuning t_;
    float fist_{}, shoot_{}, ball_{}, held_{};
    bool pressed_{};
};

// The fingers themselves, live (the player, December 22: "the immersion of a
// real hand and fingers like Bonelab and Blade and Sorcery"): the trigger is
// the first finger, the grip the other three, and the thumb is where the
// controller feels it, on the stick going with the stick. What the hand has
// hold of stops them: they close round it, no further.
struct Fingers {
    float curl[4]{}; // 0 open to 1 closed, from the first finger to the little one
    float thumb{};   // 0 up to 1 down
    float aside{}, along{}; // the stick under it, -1..1
    float round{};   // the thickness (radius, metres) of what they close round; 0 nothing
};
struct FingerInput {
    bool tracked{}, flat{}; // flat: the palm on a wall
    float trigger{}, squeeze{};
    bool feels{}, onTrigger{}, thumbDown{}; // feels: this controller tells touches
    float stickX{}, stickY{};
    float held{};   // the radius of what the hand has hold of; 0 nothing
    bool reaching{}; // something to take hold of is in reach: the hand opens for it
    float punch{};  // 0..1: a fast hand, with AIR FISTS on: a fist begun is finished
};
class FingerPoser {
  public:
    Fingers update(float seconds, const FingerInput& in) {
        if (!in.tracked)
            return now_ = {};
        const float dt = std::isfinite(seconds) ? std::clamp(seconds, 0.f, .1f) : 0.f;
        const auto share = [](float v) { return std::isfinite(v) ? std::clamp(v, 0.f, 1.f) : 0.f; };
        const float trigger = share(in.trigger), squeeze = share(in.squeeze);
        Fingers to;
        // A finger that rests on its button is a little bent; off it, straight.
        to.curl[0] = in.feels && !in.onTrigger && trigger < .02f ? 0.f : .22f + .78f * trigger;
        for (int f = 1; f < 4; ++f) {
            const float rest = .1f + .05f * static_cast<float>(f);
            to.curl[f] = rest + (1 - rest) * squeeze;
        }
        to.thumb = in.feels ? (in.thumbDown ? 1.f : 0.f) : std::max(.35f, squeeze);
        if (in.thumbDown && !in.held) {
            to.aside = std::isfinite(in.stickX) ? std::clamp(in.stickX, -1.f, 1.f) : 0.f;
            to.along = std::isfinite(in.stickY) ? std::clamp(in.stickY, -1.f, 1.f) : 0.f;
        }
        if (in.held > 0) {
            for (auto& c : to.curl)
                c = 1;
            to.thumb = 1;
            to.round = in.held;
        } else if (in.flat) {
            to = {};
        } else {
            if (in.reaching)
                for (auto& c : to.curl)
                    c *= std::max(squeeze, .3f);
            if (const float begun = std::max(squeeze, trigger); begun > .12f && in.punch > 0) {
                for (auto& c : to.curl)
                    c = std::max(c, share(in.punch));
                to.thumb = std::max(to.thumb, share(in.punch));
            }
        }
        const float go = 1 - std::exp(-24 * dt);
        for (int f = 0; f < 4; ++f)
            now_.curl[f] += (to.curl[f] - now_.curl[f]) * go;
        now_.thumb += (to.thumb - now_.thumb) * go;
        now_.aside += (to.aside - now_.aside) * go;
        now_.along += (to.along - now_.along) * go;
        // Round it at once; opened again before it is forgotten.
        if (to.round > 0)
            now_.round = to.round;
        else if (now_.curl[1] < .5f || squeeze > .6f)
            now_.round = 0;
        return now_;
    }

  private:
    Fingers now_{};
};
} // namespace spidy
