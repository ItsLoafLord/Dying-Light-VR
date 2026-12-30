// Local first-person body. Only the visual hierarchy below bip01 turns.
// Camera, neck and controller targets stay in the original world frame.
#pragma once
#include "rootyaw_logic.h"
#include "coopik_logic.h"
#include <cmath>
#include <cstdint>
#include <cstring>

namespace dlvr::alignment {

constexpr float rad = rootyaw::kPi / 180.0f;

// The view and body must agree on a brief loss of walk contact. The
// camera publishes only its validated contact confidence, never a pose.
struct Contact {
    uintptr_t owner = 0, vis = 0, walk = 0, body = 0;
    unsigned tick = 0;
    float weight = 0;
    bool valid() const { return owner && vis && walk && body; }
    bool sameRig(const Contact& other) const
    {
        return valid() && owner == other.owner && vis == other.vis &&
               walk == other.walk && body == other.body;
    }
};

struct Continuity {
    Contact last{};
    uint64_t stamp = 0;

    // Called once per player update. A blocked step clears the history
    // before the next call. Carry only a scalar, never the old heading.
    float advance(Contact now, uint64_t ms, float dt, int recoveryMs,
                  bool uncertain, const Contact& camera)
    {
        if (!(dt > 0 && dt <= 0.10f) || !now.valid()) { *this = {}; return 0; }
        const bool continuous = now.sameRig(last) && now.tick-last.tick == 1 && ms-stamp <= 80;
        float gain = continuous ? last.weight : 0;
        if (uncertain) {
            // Only a live match on this exact tick can sustain an existing
            // correction. Follow the camera fade after its grace expires.
            if (!now.sameRig(camera) || camera.tick != now.tick ||
                !(camera.weight > 0 && camera.weight <= 1)) { *this = {}; return 0; }
            if (gain > camera.weight) { gain = camera.weight; }
        } else {
            const float step = dt < 0.025f ? dt : 0.025f;
            gain = recoveryMs <= 0 ? 1 : gain + step * 1000.f/recoveryMs;
            if (gain > 1) { gain = 1; }
        }
        last = now;
        last.weight = gain;
        stamp = ms;
        return gain;
    }
};

// Reject an ambiguous or unrelated pose.
inline float Correction(float target, float measured, int pct)
{
    if (pct <= 0 || !std::isfinite(target) || !std::isfinite(measured)) { return 0; }
    const float gap = std::remainder(target - measured, 2 * rootyaw::kPi);
    if (!(std::fabs(gap) <= 120 * rad)) { return 0; }
    const float limit = 90 * rad;
    return (gap < -limit ? -limit : gap > limit ? limit : gap) * (pct >= 100 ? 1.0f : pct * 0.01f);
}

// Rigid yaw about the walk origin, never the current eye or animated hips.
// Keep every y component, authored scale, and pitch/roll.
inline void Turn(float pose[12], const float pivot[3], float radians)
{
    if (radians == 0) { return; }
    const float c = std::cos(radians), s = std::sin(radians);
    for (int i = 0; i < 4; ++i) {
        const float px = i == 3 ? pivot[0] : 0, pz = i == 3 ? pivot[2] : 0;
        const float x = pose[i] - px, z = pose[i+8] - pz;
        pose[i] = px + (c*x + s*z);
        pose[i+8] = pz + (c*z - s*x);
    }
}

inline bool Valid(const float m[12])
{
    for (int i = 0; i < 12; ++i) {
        if (!std::isfinite(m[i]) || std::fabs(m[i]) > (i%4 == 3 ? 100000.0f : 4.0f)) { return false; }
    }
    float inverse[9];
    return rootyaw::Inverse3(m, inverse);
}

inline bool NearPivot(const float m[12], const float p[3], float radius)
{
    const float x = m[3] - p[0], z = m[11] - p[2];
    return x*x + z*z <= radius*radius && std::fabs(m[7] - p[1]) < 3;
}

inline bool ClosePose(const float a[12], const float b[12])
{
    for (int i = 0; i < 12; ++i) {
        if (!(std::fabs(a[i]-b[i]) < (i%4 == 3 ? 0.002f : 0.001f))) { return false; }
    }
    return true;
}

// A single pelvis edit carries the entire spine and the legs. The three
// direct children of the spine top holding head/view data counter-rotate.
// The arm chains remain descendants of the turned shoulder frame.
enum Slot { Hips, Neck, Eye, Reference, Count };
struct Locals { float m[Count][12]{}; };
struct Sample {
    float root[12]{}, chest[12]{}, top[12]{};
    float world[Count][12]{};
};
struct Result {
    Locals local{};
    float chest[12]{}, top[12]{}, hips[12]{};
    float before = 0, turn = 0;
    bool aligned = false;
};

inline bool Prepare(const Sample& in, const float pivot[3], int column, float target,
                    int pct, Result& out, float gain = 1)
{
    out = {};
    if (pct <= 0 || !(gain > 0 && gain <= 1) || column < 0 || column > 2 || !Valid(in.root) || !Valid(in.top) ||
        !Valid(in.chest) || !NearPivot(in.root,pivot,0.6f) || !NearPivot(in.chest,pivot,0.75f) ||
        !NearPivot(in.top,pivot,0.85f)) { return false; }
    for (const auto& m : in.world) {
        if (!Valid(m) || !NearPivot(m,pivot,1.0f)) { return false; }
    }
    const float x = in.chest[column], z = in.chest[8+column];
    if (!(x*x + z*z > 0.0625f)) { return false; }
    out.before = std::atan2(x,z);
    out.turn = Correction(target, out.before, pct) * gain;
    if (std::fabs(out.turn) < 0.00001f) {
        out.aligned = std::fabs(std::remainder(target-out.before,2*rootyaw::kPi)) <= 120*rad;
        return false;
    }
    std::memcpy(out.chest,in.chest,sizeof out.chest);
    std::memcpy(out.top,in.top,sizeof out.top);
    std::memcpy(out.hips,in.world[Hips],sizeof out.hips);
    Turn(out.chest,pivot,out.turn);
    Turn(out.top,pivot,out.turn);
    Turn(out.hips,pivot,out.turn);
    if (!coopik::LocalFromWorld(in.root,out.hips,out.local.m[Hips])) { return false; }
    for (int i = Neck; i < Count; ++i) {
        if (!coopik::LocalFromWorld(out.top,in.world[i],out.local.m[i])) { return false; }
    }
    for (const auto& m : out.local.m) {
        if (!Valid(m) || m[3]*m[3]+m[7]*m[7]+m[11]*m[11] > 1.0f) { return false; }
    }
    return true;
}

// Cache only the four local edits until the following animation update.
// Leave a joint alone if the game has already replaced its pose.
struct Edits {
    Locals original{}, applied{};
    unsigned pending = 0;

    template<class Read, class Write>
    bool restore(Read read, Write write)
    {
        unsigned own = 0;
        for (int i = 0; i < Count; ++i) {
            if (!(pending & (1u << i))) { continue; }
            float local[12];
            if (!read(i,local)) { return false; }
            if (coopik::SameLocal(local,applied.m[i])) { own |= 1u << i; }
        }
        pending = own;
        for (int i = 0; i < Count; ++i) {
            if ((own & (1u << i)) && write(i,original.m[i])) { pending &= ~(1u << i); }
        }
        return !pending;
    }

    template<class Write, class Verify>
    bool commit(const Locals& before, const Locals& after, Write write, Verify verify)
    {
        if (pending) { return false; }
        original = before;
        applied = after;
        for (int i = 0; i < Count; ++i) {
            pending |= 1u << i;
            if (!write(i,applied.m[i])) { break; }
            if (i == Count-1 && verify()) { return true; }
        }
        // A guarded setter may have failed partway through a write.
        for (int i = 0; i < Count; ++i) {
            if ((pending & (1u << i)) && write(i,original.m[i])) { pending &= ~(1u << i); }
        }
        return false;
    }
};

inline bool Allowed(bool walkingFrame, bool fixed, bool returning, bool climbing,
                    bool specialMove, bool menu)
{
    return walkingFrame && !fixed && !returning && !climbing && !specialMove && !menu;
}

// Keep the pre-animation object heading and the visual pose in the same
// frame. Prior to the first idle latch, use only the known neutral chest
// column if the local chain confirms it. No inferred XR-to-world constant.
inline bool Target(float object, float localChest, int column, bool latched,
                   float standing, float& out)
{
    if (column < 0 || column > 2 || !std::isfinite(object) || !std::isfinite(localChest)) { return false; }
    if (!latched) {
        if (column != 1 || std::fabs(localChest - 90*rad) > 2*rad) { return false; }
        standing = 90*rad;
    }
    if (!std::isfinite(standing)) { return false; }
    out = std::remainder(object + standing, 2*rootyaw::kPi);
    return std::isfinite(out);
}

} // namespace dlvr::alignment
