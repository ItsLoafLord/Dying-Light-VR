// Visual assistance for the free weapon arm on a calibrated local rig.
#pragma once
#include <cmath>

namespace dlvr::arm17 {

// The slot-56 item types already used by the held-item pose code.
inline bool SingleWeapon(int type)
{
    return type == 12 || type == 13 || type == 18; // knife, stick/pipe, pistol
}

// Rigging's manual follow runs before contacts. Only add what is still
// missing after contacts and fade that extra allowance with the torso.
inline float FollowCap(float manualM, int assistCm, float gain)
{
    if (assistCm <= 0 || !(gain > 0.f && gain <= 1.f)) { return manualM; }
    const float wanted = .01f * (assistCm > 10 ? 10 : assistCm);
    return wanted > manualM ? manualM + gain * (wanted - manualM) : manualM;
}

// Shift the shoulder along the existing line to the wrist. Keep the
// calibrated segment lengths, reach direction and wrist target unchanged.
inline float Slide(const float shoulder[3], const float wrist[3], float length, float cap, float delta[3])
{
    delta[0] = delta[1] = delta[2] = 0.f;
    if (!(cap > 1.e-4f && length > 0.f)) { return 0.f; }
    const float v[3]{wrist[0]-shoulder[0], wrist[1]-shoulder[1], wrist[2]-shoulder[2]};
    const float d = std::sqrt(v[0]*v[0] + v[1]*v[1] + v[2]*v[2]);
    if (!(d > length) || !std::isfinite(d)) { return 0.f; }
    const float moved = d - length < cap ? d - length : cap;
    for (int i=0; i<3; ++i) { delta[i] = (v[i]/d) * moved; }
    return moved;
}

// At full extension the available elbow circle shrinks to millimetres.
// Fade in a fallback cost over the final 5% of reach. A 60-degree swivel
// must recover at least 9 mm when no angle can clear both limits.
inline float ElbowCost(float distance, float length, float gain)
{
    if (!(length > 0.f && distance > .95f*length && gain > 0.f && gain <= 1.f)) { return 0.f; }
    const float t = distance >= length ? 1.f : (distance / length - .95f)*20.f;
    return .00015f * gain * t*t*(3.f-2.f*t);
}
} // namespace dlvr::arm17
