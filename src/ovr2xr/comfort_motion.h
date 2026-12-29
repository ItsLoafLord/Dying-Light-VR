// Body-local animation filtering. Tracked head translation and the physical neck arc stay outside the filter.
#pragma once
#include "headfollow_logic.h"
#include <cmath>
#include <cstdint>

namespace dlvr::physical {

struct Settings {
    int standMs = 120;
    int walkMs = 80;
    int sprintMs = 60;
    int straightDeg = 8;
    int strength = 100;
    int bob = 0;
    int sway = 0;
    bool allowRotation = false;
    bool stairs = true;
    bool lockAnimation = true;
};
inline Settings tuning{};

inline float Limit(float x, float low, float high) { return x < low ? low : x > high ? high : x; }
inline float Percent(int value) { return Limit(static_cast<float>(value), 0, 100) / 100.0f; }

// Remap the remaining forward cone continuously back to 40 degrees.
// Radial speed, full diagonals and all rearward directions are untouched.
inline void Straighten(float& x, float& y, int degrees)
{
    if (degrees <= 0 || !(y > 0) || !(x*x + y*y > 0.04f) ||
        !std::isfinite(x) || !std::isfinite(y)) { return; }
    constexpr float radians = 0.01745329252f;
    constexpr float edge = 40.0f * radians;
    const float cone = Limit(static_cast<float>(degrees), 0, 20) * radians;
    const float angle = std::atan2(std::fabs(x), y);
    if (angle >= edge) { return; }
    const float a = angle <= cone ? 0.0f : (angle - cone) * edge / (edge - cone);
    const float length = std::sqrt(x*x + y*y);
    x = std::copysign(std::sin(a) * length, x);
    y = std::cos(a) * length;
}

// Remove the controller-driven twist from the *current* animation point.
// Htv already compensated both the spine and the pitched eye lever. The
// neutral target rotates with the look, independent of the player's hands.
inline void AnimationPoint(const float spine[3], const float eye[3], const float twist[3],
                           const float yaw[9], float point[3])
{
    const float x = spine[0] + eye[0] + twist[0];
    const float y = spine[1] + eye[1] + twist[1];
    const float z = spine[2] + eye[2] + twist[2];
    for (int i = 0; i < 3; ++i) {
        point[i] = yaw[i]*x + yaw[3+i]*y + yaw[6+i]*z;
    }
}

struct Sample {
    uintptr_t player = 0, vis = 0, walk = 0, body = 0;
    unsigned tick = 0;
    float dt = 0;
    float spine[3]{};     // body-space L + R - S
    float point[3]{};     // full animation offset, without hand twist, head or physical arc
    float root[3]{};      // world-space walk origin
    bool moving = false;
};
struct Delta {
    float local[3]{};
    float stepY = 0;
};
struct GroundFilter {
    Sample last{};
    float center[3]{}, stairs = 0;
    bool locked = false, seeded = false;
    Delta output{};

    Delta update(const Sample& s, const Settings& cfg)
    {
        if (!s.player || !s.vis || !s.walk || !s.body || !(s.dt > 0 && s.dt <= 0.1f) || cfg.strength <= 0) {
            *this = {};
            return {};
        }
        const bool lock = cfg.lockAnimation;
        const float* input = lock ? s.point : s.spine;
        const bool owner = last.player == s.player && last.vis == s.vis &&
                           last.walk == s.walk && last.body == s.body && locked == lock;
        const bool repeat = owner && last.tick == s.tick;
        const float dx = s.root[0] - last.root[0], dz = s.root[2] - last.root[2], dy = s.root[1] - last.root[1];
        const float travel2 = dx*dx + dz*dz;
        const float maxTravel = 0.16f + s.dt * 14.0f;
        bool same = owner && (repeat || s.tick == last.tick + 1) &&
                    std::fabs(dy) <= 0.26f && travel2 <= maxTravel * maxTravel;
        for (int i = 0; i < 3; ++i) {
            if (!(std::fabs(s.spine[i]) <= 3) || !std::isfinite(s.root[i]) ||
                !(std::fabs(input[i]) <= 3) || (lock && std::fabs(input[i] - s.spine[i]) > 0.55f)) {
                *this = {};
                return {};
            }
            // Check the unpitched component only. The two eye samples can
            // legitimately differ by the full pitch lever in the same tick.
            same = same && (repeat || std::fabs(s.spine[i] - last.spine[i]) < 0.14f);
        }
        seeded = !same;
        if (seeded) {
            last = s;
            locked = lock;
            output = {};
            for (int i = 0; i < 3; ++i) { center[i] = input[i]; }
            stairs = 0;
            return {};
        }
        if (repeat && !lock) { return output; }
        const float gain = Percent(cfg.strength);
        // A lock keeps the first valid point through idle, walk, sprint
        // and stopping. No time integration or catch-up toward a breathing
        // animation. Off preserves the Build 04 moving spine filter.
        const float decay = lock ? 1.0f : std::exp(-s.dt / (s.moving ? 0.24f : 0.045f));
        float length2 = 0;
        for (int i = 0; i < 3; ++i) {
            float residual = (center[i] - input[i]) * decay;
            if (!lock) {
                center[i] = input[i] + residual;
                const float cap = i == 1 ? 0.05f : 0.035f;
                residual = Limit(residual, -cap, cap);
            }
            const float keep = Percent(i == 1 ? cfg.bob : cfg.sway);
            output.local[i] = gain * (1 - keep) * residual;
            length2 += output.local[i]*output.local[i];
        }
        // Bound exceptional poses without switching the lock off mid-turn.
        constexpr float maxCorrection = 0.25f;
        if (lock && length2 > maxCorrection*maxCorrection) {
            const float scale = maxCorrection / std::sqrt(length2);
            for (float& v : output.local) { v *= scale; }
        }
        // C75380 writes before AND after look pitch. Recompute the residual
        // for both writes, but integrate root travel just once per tick.
        if (repeat) {
            output.stepY = cfg.stairs ? gain * stairs : 0;
            return output;
        }
        last = s;
        // Only abrupt grounded height impulses count. Don't integrate smooth
        // ramp travel, horizontal motion, or an elevator moving at rest.
        const bool impulse = s.moving && travel2 > 0.000001f && std::fabs(dy) >= 0.035f &&
                             dy*dy > 0.36f * travel2;
        stairs = cfg.stairs ? Limit((stairs - (impulse ? dy : 0)) * std::exp(-s.dt / 0.080f), -0.08f, 0.08f) : 0;
        output.stepY = gain * stairs;
        return output;
    }
};

// Track native changes separately from headset yaw. During traversal only the
// camera receives a correction. On handback align the ordinary look once,
// then mask the remaining difference while the native camera spring settles.
struct YawResult {
    float offset = 0, handback = 0;
};
struct YawHold {
    uintptr_t owner = 0;
    float lastHead = 0, lastView = 0, lastNative = 0, settling = 0;
    bool held = false;

    YawResult update(uintptr_t id, float h, float view, float look, float dt, bool forced,
                     bool canReturn, const Settings& cfg)
    {
        using headfollow::Wrap180;
        if (!id || !(dt > 0 && dt <= 0.1f) || !std::isfinite(h) || !std::isfinite(view) ||
            !std::isfinite(look) || cfg.allowRotation || cfg.strength <= 0) {
            *this = {};
            return {};
        }
        const float turn = Wrap180(h - lastHead);
        YawResult out{};
        if (id != owner || std::fabs(turn) > headfollow::kTorsoJumpDeg) {
            *this = {};
            owner = id;
        } else if (forced || held) {
            const float external = Wrap180(view - lastNative - turn);
            const float target = lastView + turn + external * (1 - Percent(cfg.strength));
            out.offset = Wrap180(target - view);
            held = true;
            settling = 0;
            if (!forced && canReturn) {
                out.handback = Wrap180(target - look);
                out.offset = Wrap180(out.offset - out.handback);
                held = false;
                settling = std::fabs(out.offset);
            }
        } else if (settling > 0) {
            const float residual = Wrap180(look - view);
            settling = Limit(std::fabs(residual), 0, settling * std::exp(-dt / 0.12f));
            if (settling < 0.02f) { settling = 0; }
            out.offset = std::copysign(settling, residual);
        }
        lastHead = h;
        lastNative = Wrap180(view + out.handback);
        lastView = Wrap180(lastNative + out.offset);
        return out;
    }
};
} // namespace dlvr::physical
