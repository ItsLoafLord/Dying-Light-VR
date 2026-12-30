// Compare samples from one OpenXR observation, before measuring a stroke.
// The runtime can move its origin several samples before notifying the app.
#pragma once

#include "swing_logic.h"

namespace dlvr::swing {

struct SwingPose {
    unsigned long long epoch;
    long long displayNs;
    int hand;
    Vec3 head, grip;
    float qx, qy, qz, qw;
};

struct SwingContinuity {
    SwingPose last{};

    // Called only with validated head and grip poses. A change of appSpace
    // handle alone is routine during roomscale movement and preserves epoch.
    bool interrupted(const SwingPose& now)
    {
        const SwingPose prev = last;
        last = now;
        if (!prev.epoch) { return false; }
        if (prev.epoch != now.epoch || prev.hand != now.hand ||
            now.displayNs < prev.displayNs || now.displayNs - prev.displayNs > 100000000LL) {
            return true;
        }
        const float dt = static_cast<float>(now.displayNs - prev.displayNs) * 1.e-9f;
        // Use the full orientation, so a yaw wrap, steep pitch, or sign change
        // of the same quaternion cannot look like a sudden tracking-space turn.
        const float dot = prev.qx*now.qx + prev.qy*now.qy + prev.qz*now.qz + prev.qw*now.qw;
        if (std::fabs(dot) < (dt <= 0.030f ? 0.965926f : 0.707107f)) { return true; } // 30 or 90 degrees
        const float headStep = Len(Sub(now.head, prev.head));
        if (headStep > 0.10f && headStep > dt * 6.f) { return true; }
        // The captured recenter had a 500 mm jump in 13.5 ms. Apply this
        // ceiling to one raw segment, never to an entire fast, valid stroke.
        const float gripStep = Len(Sub(now.grip, prev.grip));
        return gripStep > 0.20f && gripStep > dt * 18.f;
    }
};

} // namespace dlvr::swing
