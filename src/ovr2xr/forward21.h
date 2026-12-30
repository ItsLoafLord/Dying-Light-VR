// Extra horizontal view clearance on the local walking camera only.
#pragma once
#include <cmath>
#include <cstdint>

namespace dlvr::forward21 {

// Captured on the game thread after the native camera chase and any
// forced-turn compensation. Uses the same yaw convention as WalkOnLook:
// game heading zero faces +X, +90 faces +Z. No head pitch, skeleton,
// smoothed body heading or travel direction enters this offset.
struct Heading {
    std::uintptr_t owner = 0;
    unsigned tick = 0;
    float degrees = 0;

    // Both native writes start from newly computed eye and hand deltas.
    // Add the same vector to each, never to a stored calibration or pose.
    int apply(std::uintptr_t player, unsigned update, int mm, bool available,
              float eye[3], float hands[3]) const
    {
        if (!available || mm <= 0 || !owner || player != owner || tick != update ||
            !std::isfinite(degrees)) { return 0; }
        for (int i = 0; i < 3; ++i) {
            if (!std::isfinite(eye[i]) || !std::isfinite(hands[i])) { return 0; }
        }
        if (mm > 40) { mm = 40; }
        const float yaw = std::fmod(degrees, 360.f) * 0.01745329252f;
        const float metres = mm * .001f;
        const float dx = std::cos(yaw) * metres, dz = std::sin(yaw) * metres;
        eye[0] += dx;
        eye[2] += dz;
        hands[0] += dx;
        hands[2] += dz;
        return mm;
    }
};
} // namespace dlvr::forward21
