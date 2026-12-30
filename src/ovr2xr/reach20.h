// Extra calibrated shoulder reach. The original controller target stays fixed.
#pragma once
#include "arm17.h"

namespace dlvr::reach20 {

// Even a small contact correction must win. A pinned wrist can also
// coincide exactly with the tracked wrist on the first frame of a grab.
inline bool Unconstrained(const float wrist[3], const float tracked[3], bool pinned, bool held)
{
    return !pinned && !held &&
           wrist[0] == tracked[0] && wrist[1] == tracked[1] && wrist[2] == tracked[2];
}

// A native edge grab yields the torso entirely, so its own allowance
// applies independently. The existing Slide only uses the missing length.
inline float FollowCap(float manualM, int freeCm, int climbCm, float torso, bool ledge)
{
    const int cm = ledge ? climbCm : freeCm;
    return arm17::FollowCap(manualM, cm > 6 ? 6 : cm, ledge ? 1.f : torso);
}

} // namespace dlvr::reach20
