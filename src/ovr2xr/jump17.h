// Only the local visual skeleton may ease out during an ordinary jump.
// Native pelvis turns, hand holds and the headset still use the native gates.
#pragma once
#include "body_alignment.h"

namespace dlvr::jump17 {

// MoveController +448. 1/2 are low vaults, 7 extends a jump and 8-10
// are dodges. Only the two Jump_Loop states have free shoulders and hips.
inline bool FreeJump(int type) { return type == 3 || type == 4; }

inline bool BlendAllowed(int type, int durationMs, bool visual, bool independent, bool fixed)
{
    return visual && independent && !fixed && durationMs > 0 && FreeJump(type);
}

struct Continuity {
    alignment::Continuity body{};
    float initial = 0, phase = 0;

    float advance(alignment::Contact now, uint64_t ms, float dt, int recoveryMs,
                  bool uncertain, const alignment::Contact& camera, bool jumping, int takeoffMs)
    {
        if (!jumping) {
            initial = phase = 0;
            // A short hop returns from its actual last gain, including any
            // reduction imposed by the current camera contact.
            return body.advance(now,ms,dt,recoveryMs,uncertain,camera);
        }

        // Never start or restore a correction in the air. Continuity only
        // carries a scalar from the same owner's last verified pose.
        const auto& last = body.last;
        if (takeoffMs <= 0 || !(dt > 0 && dt <= .10f) || !now.sameRig(last) ||
            now.tick-last.tick != 1 || ms-body.stamp > 80 || !(last.weight > 0 && last.weight <= 1)) {
            *this = {};
            return 0;
        }
        if (!phase) { initial = last.weight; }
        phase += dt*1000.f/(takeoffMs > 300 ? 300 : takeoffMs);
        if (phase >= .999999f) { *this = {}; return 0; }

        const float remaining = initial*(1.f-phase*phase*(3.f-2.f*phase));
        // Apply the existing same-tick checks on uncertain walk samples.
        // Even if the walk bit clears, never grow the weight until landing.
        const float ceiling = std::fmin(last.weight,remaining);
        const float current = body.advance(now,ms,dt,recoveryMs,uncertain,camera);
        if (!(current > 0)) { *this = {}; return 0; }
        body.last.weight = std::fmin(current,ceiling);
        return body.last.weight;
    }
};

} // namespace dlvr::jump17
