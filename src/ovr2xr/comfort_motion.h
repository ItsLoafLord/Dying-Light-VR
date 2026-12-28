// Build 02. The inputs to the stabilizer exclude tracked pose and camera pitch.
#pragma once
#include "headfollow_logic.h"
#include <cmath>
#include <cstdint>

namespace dlvr::physical {

struct Settings {
    int walkMs = 80;
    int sprintMs = 60;
    int straightDeg = 8;
    int strength = 100;
    int bob = 0;
    int sway = 0;
    bool allowRotation = false;
    bool stairs = true;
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

struct Sample {
    uintptr_t player = 0, vis = 0, walk = 0, body = 0;
    unsigned tick = 0;
    float dt = 0;
    float spine[3]{};     // body-space L + R - S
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
    Delta output{};

    Delta update(const Sample& s, const Settings& cfg)
    {
        if (!s.player || !s.vis || !s.walk || !s.body || !(s.dt > 0 && s.dt <= 0.1f) || cfg.strength <= 0) {
            *this = {};
            return {};
        }
        bool same = last.player == s.player && last.vis == s.vis && last.walk == s.walk && last.body == s.body;
        if (same && last.tick == s.tick) { return output; }
        const float dx = s.root[0] - last.root[0], dz = s.root[2] - last.root[2], dy = s.root[1] - last.root[1];
        const float travel2 = dx*dx + dz*dz;
        const float maxTravel = 0.16f + s.dt * 14.0f;
        same = same && s.tick == last.tick + 1 && std::fabs(dy) <= 0.26f && travel2 <= maxTravel * maxTravel;
        for (int i = 0; i < 3; ++i) {
            if (!(std::fabs(s.spine[i]) <= 3) || !std::isfinite(s.root[i])) {
                *this = {};
                return {};
            }
            same = same && std::fabs(s.spine[i] - last.spine[i]) < 0.14f;
        }
        last = s;
        output = {};
        if (!same) {
            for (int i = 0; i < 3; ++i) { center[i] = s.spine[i]; }
            stairs = 0;
            return {};
        }
        // Only the animated spine term is filtered. Preserve a sustained posture
        // change and settle quickly to neutral after stopping.
        const float gain = Percent(cfg.strength);
        const float decay = std::exp(-s.dt / (s.moving ? 0.24f : 0.045f));
        for (int i = 0; i < 3; ++i) {
            const float residual = (center[i] - s.spine[i]) * decay;
            center[i] = s.spine[i] + residual;
            const float keep = Percent(i == 1 ? cfg.bob : cfg.sway);
            const float cap = i == 1 ? 0.05f : 0.035f;
            output.local[i] = gain * (1 - keep) * Limit(residual, -cap, cap);
        }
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
