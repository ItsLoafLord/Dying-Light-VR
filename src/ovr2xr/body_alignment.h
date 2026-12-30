// Local first-person body. Only the visual hierarchy below bip01 turns.
// Camera, neck and controller targets stay in the original world frame.
#pragma once
#include "rootyaw_logic.h"
#include "coopik_logic.h"
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>

namespace dlvr::alignment {

constexpr float rad = rootyaw::kPi / 180.0f;

// Identify the exact local walk update shared by camera and body.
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

// A same-update snapshot of the current eye. Never feed these visual
// offsets into the headset, the walk controller or either hand target.
struct Posture {
    Contact contact{};
    float eye[3]{}, down = 0, bodyYaw = 0, neckX = 0, neckZ = 0;
    int centerPct = 0, clearanceCm = 0;
    float hipScale = 1, crouch = 0;

    float crouchWeight(float duck, bool stabilize)
    {
        crouch = duck;
        const float standing = 1-duck;
        const float weight = stabilize ? 1-.35f*duck : standing;
        hipScale = weight > 0 ? standing / weight : 0;
        return weight;
    }

    bool usable(const Contact& live, bool position = false) const
    {
        return live.sameRig(contact) && live.tick == contact.tick &&
               contact.weight > 0 && contact.weight <= 1 && down >= -1 && down <= 1 &&
               std::isfinite(bodyYaw) && neckX*neckX + neckZ*neckZ <= .09f &&
               (position || centerPct > 0 || clearanceCm > 0);
    }
};

// The pelvis carries the legs. Bend the chain from hspine to spine3 and
// counter-rotate at spine3 so shoulder orientation and chest yaw survive.
enum Slot { Hips, Spine, Lower, Middle, Upper, Chest, Neck, Eye, Reference, Count };
struct Locals { float m[Count][12]{}; };
struct Sample {
    float root[12]{}, top[12]{};
    float world[Count][12]{};
};
struct Result {
    Locals local{};
    float chest[12]{}, top[12]{}, hips[12]{};
    float before = 0, turn = 0, centerX = 0, centerZ = 0, bend = 0, clearance = 0;
    bool aligned = false, fitted = false, shared = false;
    bool positionLocked = false, positionLimited = false;
    const char* fitIssue = nullptr;
    bool skipFit(const char* why) { fitIssue = why; return false; }
    const char* issue = nullptr;
    bool reject(const char* why) { issue = why; return false; }
};

// Rigidly swing a bone about the pelvis. Rotation acts on all three
// columns, preserving authored scale and the length of every spine link.
inline void Swing(float m[12], const float origin[12], const float q[4])
{
    for (int i=0; i<4; ++i) {
        float v[3], u[3];
        for (int j=0; j<3; ++j) { v[j] = m[4*j+i] - (i==3 ? origin[4*j+3] : 0); }
        coopik::QRotate(q,v,u);
        for (int j=0; j<3; ++j) { m[4*j+i] = u[j] + (i==3 ? origin[4*j+3] : 0); }
    }
}

// Smooth only the projected eye-to-chest offsets, in the current torso
// frame. Apply increasing clearance immediately. A jacket returning toward
// the eyes can ease in, even when the character changes world heading.
struct ChestFilter {
    Contact last{};
    float gap = 0, side = 0;
    float damping = 0;

    void step(const Contact& now, float dt, int ms, float current, float lateral,
              float influence, float& back, float& sideways)
    {
        damping = 0;
        if (ms <= 0 || !(dt > 0 && dt <= .080f) || !(influence > 0) || !now.valid()) {
            *this = {};
            return;
        }
        const float goal = current+back;
        if (now.sameRig(last) && now.tick-last.tick == 1) {
            const float retain = std::exp(-1000.f*dt/(ms>250 ? 250 : ms));
            const float extra = std::fmin(.04f,std::fmax(0.f,(gap-goal)*retain));
            const float shift = std::fmin(.03f,std::fmax(-.03f,(side-lateral)*retain));
            back += extra*influence;
            sideways = shift*influence;
            damping = std::hypot(extra,shift)*influence;
        }
        gap = current+back;
        side = lateral+sideways;
        last = now;
    }
};

// Fraction of the animation to replace on each horizontal axis.
// No world-space target persists from one update to the next.
struct Position {
    float side = 0, depth = 0, distance = 0;
    bool active() const { return side > 0 || depth > 0; }
};

// Hard bounds shared with the visual crouch handoff, in metres.
constexpr float minEyeHeight = .25f, minSpineRise = .25f, minSpineLength = .30f;

inline bool Fit(const Sample& in, const float pivot[3], const Posture& p, float strength, Result& out,
                ChestFilter* filter = nullptr, float dt = 0, int stabilityMs = 0, Position lock = {})
{
    if (!(strength > 0 && strength <= 1) || !Valid(in.world[Upper]) ||
        !NearPivot(in.world[Upper],pivot,.8f)) { return false; }
    const float height = p.eye[1]-out.hips[7];
    const float dx = p.eye[0]-out.chest[3], dz = p.eye[2]-out.chest[11];
    if (!(height > minEyeHeight && height < 1.2f)) { return out.skipFit("eye-height"); }
    if (!(dx*dx+dz*dz < .65f*.65f)) { return out.skipFit("eye-range"); }

    // The horizontal neck reference stays in playspace as the body
    // turns. Move the hips by only that component, never by the raw HMD
    // position. Column 1 faces left. Forward is (-left.z, 0, left.x).
    const float len = std::hypot(out.chest[1],out.chest[9]);
    if (!(len > .25f)) { return out.skipFit("chest-axis"); }
    const float lx=out.chest[1]/len, lz=out.chest[9]/len;
    const float s=std::sin(p.bodyYaw), c=std::cos(p.bodyYaw);
    const float scale = strength * p.hipScale * (p.centerPct > 100 ? 1.f : p.centerPct > 0 ? p.centerPct*.01f : 0);
    const float left = (p.neckX*c - p.neckZ*s)*scale;
    const float forward = (p.neckX*s + p.neckZ*c)*scale;
    const float radius = std::hypot(left,forward);
    const float cap = radius > .10f ? .10f/radius : 1.f;
    float x = (left*lx-forward*lz)*cap, z = (left*lz+forward*lx)*cap;

    // The pelvis follows the current walk origin plus neck compensation.
    // Cancel only drift along enabled axes. Never move collision or
    // translate the pelvis to chase a tracked lean. Keep crouch leg travel.
    if (lock.active()) {
        const float hx = out.hips[3]-pivot[0], hz = out.hips[11]-pivot[2];
        const float side = (hx*lx+hz*lz)*lock.side;
        const float rear = (hx*lz-hz*lx)*lock.depth;
        const float drift = std::hypot(side,rear);
        const float weight = strength*p.hipScale;
        const float bounded = drift > .18f ? .18f/drift : 1.f;
        x -= (side*lx+rear*lz)*bounded*weight;
        z -= (side*lz-rear*lx)*bounded*weight;
        out.positionLimited = bounded < 1 && weight > 0;
    }

    // Ease in between 20 and 45 degrees below level. Only push the
    // chest away while it intrudes on the unlocked part of the pose.
    float t = (p.down-std::sin(20*rad))/(std::sin(45*rad)-std::sin(20*rad));
    t = t<0 ? 0 : t>1 ? 1 : t;
    const float gap = -dx*lz + dz*lx;
    const float target = p.clearanceCm > 25 ? .25f : p.clearanceCm*.01f;
    const float blend = target>0 ? strength*t*t*(3-2*t) : 0;
    float back = gap<target ? (target-gap)*blend : 0;
    float sideways = 0;
    const float lateral = -dx*lx-dz*lz;
    if (filter) {
        if (lock.side >= 1 && lock.depth >= 1) { *filter = {}; }
        else { filter->step(p.contact,dt,stabilityMs,gap,lateral,blend,back,sideways); }
    }
    if (lock.active()) {
        // Project the corrected eye onto the solved horizontal chest axes.
        // At full gain this cancels a persistent offset as well as sway,
        // even after the stick returns to neutral.
        sideways = sideways*(1-lock.side) - lateral*strength*lock.side;
        back = back*(1-lock.depth) + (lock.distance-gap)*strength*lock.depth;
    }
    if (std::fabs(x)+std::fabs(z)+std::fabs(back)+std::fabs(sideways) < .0001f) {
        out.positionLocked = lock.active();
        return false;
    }

    // Aim from the shifted hips to the original chest position, with
    // extra clearance only if needed. Preserve the hip-to-chest length.
    float from[3];
    for (int j=0; j<3; ++j) { from[j]=out.chest[4*j+3]-out.hips[4*j+3]; }
    const float length = coopik::Len3(from);
    if (!(length > minSpineLength && length < .8f)) { return out.skipFit("spine-length"); }
    if (!(from[1] > minSpineRise)) { return out.skipFit("spine-rise"); }
    float to[] = {from[0]+back*lz+sideways*lx-x,0,from[2]-back*lx+sideways*lz-z};
    const float vertical2 = length*length-to[0]*to[0]-to[2]*to[2];
    to[1] = std::sqrt(vertical2 > 0 ? vertical2 : 0);
    if (!coopik::Norm3(from) || !coopik::Norm3(to)) { return false; }
    float axis[3];
    coopik::Cross3(from,to,axis);
    float angle = std::atan2(coopik::Len3(axis),coopik::Dot3(from,to));
    if (angle > 25*rad) {
        angle = 25*rad;
        if (lock.active()) { out.positionLimited = true; }
    }
    const float k = coopik::Norm3(axis) ? std::sin(angle*.5f) : 0;
    const float q[] = {axis[0]*k,axis[1]*k,axis[2]*k,std::cos(angle*.5f)};

    float spine[12], parent[12], chest[12];
    std::memcpy(spine,in.world[Spine],sizeof spine);
    std::memcpy(parent,in.world[Upper],sizeof parent);
    std::memcpy(chest,out.chest,sizeof chest);
    Turn(spine,pivot,out.turn);
    Turn(parent,pivot,out.turn);
    for (float* bone : {spine,parent,chest}) {
        Swing(bone,out.hips,q);
        bone[3]+=x;
        bone[11]+=z;
    }
    out.hips[3]+=x;
    out.hips[11]+=z;
    for (int j=3; j<12; j+=4) {
        out.top[j]+=chest[j]-out.chest[j];
        out.chest[j]=chest[j];
    }
    out.centerX=x;
    out.centerZ=z;
    out.bend=angle;
    // The bend also compensates for hip translation. Measure just the
    // additional forward clearance actually achieved by the chest.
    const float after = -(p.eye[0]-out.chest[3])*lz + (p.eye[2]-out.chest[11])*lx;
    out.clearance = back>0 && after>gap ? after-gap : 0.f;
    if (!coopik::LocalFromWorld(out.hips,spine,out.local.m[Spine]) ||
        !coopik::LocalFromWorld(parent,out.chest,out.local.m[Chest])) { return false; }
    out.positionLocked = lock.active();
    return true;
}

// Both pose modes share the same hierarchy, scale and camera checks.
inline bool ReadPose(const Sample& in, const float pivot[3], int column, Result& out)
{
    out = {};
    if (column < 0 || column > 2) { return out.reject("axis"); }
    if (!Valid(in.root) || !Valid(in.top)) { return out.reject("root-matrix"); }
    if (!NearPivot(in.root,pivot,.6f)) { return out.reject("root-range"); }
    if (!NearPivot(in.world[Chest],pivot,.75f)) { return out.reject("chest-range"); }
    if (!NearPivot(in.top,pivot,.85f)) { return out.reject("upper-range"); }
    for (const auto& m : in.world) {
        if (!Valid(m)) { return out.reject("joint-matrix"); }
        if (!NearPivot(m,pivot,1.f)) { return out.reject("joint-range"); }
    }
    const float x = in.world[Chest][column], z = in.world[Chest][8+column];
    if (!(x*x + z*z > .0625f)) { return out.reject("chest-axis"); }
    out.before = std::atan2(x,z);
    return true;
}

inline bool FinishPose(const Sample& in, Result& out)
{
    if (!coopik::LocalFromWorld(in.root,out.hips,out.local.m[Hips])) { return out.reject("hip-local"); }
    for (int i = Neck; i < Count; ++i) {
        if (!coopik::LocalFromWorld(out.top,in.world[i],out.local.m[i])) { return out.reject("anchor-local"); }
    }
    for (int i=0; i<Count; ++i) {
        if (!out.fitted && (i == Spine || i == Chest)) { continue; }
        if (!out.shared && i >= Lower && i <= Upper) { continue; }
        const auto& m = out.local.m[i];
        if (!Valid(m)) { return out.reject("local-matrix"); }
        if (m[3]*m[3]+m[7]*m[7]+m[11]*m[11] > 1.0f) { return out.reject("local-length"); }
    }
    return true;
}

inline bool Prepare(const Sample& in, const float pivot[3], int column, float target,
                    int pct, Result& out, float gain = 1, const Posture* posture = nullptr, Contact live = {})
{
    if (!ReadPose(in,pivot,column,out) || pct <= 0 || !(gain > 0 && gain <= 1)) { return false; }
    out.turn = Correction(target, out.before, pct) * gain;
    if (!(std::fabs(std::remainder(target-out.before,2*rootyaw::kPi)) <= 120*rad)) { return out.reject("target-angle"); }
    std::memcpy(out.chest,in.world[Chest],sizeof out.chest);
    std::memcpy(out.top,in.top,sizeof out.top);
    std::memcpy(out.hips,in.world[Hips],sizeof out.hips);
    Turn(out.chest,pivot,out.turn);
    Turn(out.top,pivot,out.turn);
    Turn(out.hips,pivot,out.turn);
    if (posture && column == 1 && posture->usable(live)) {
        const float weight = gain < posture->contact.weight ? gain : posture->contact.weight;
        Result candidate = out;
        if (Fit(in,pivot,*posture,weight*(pct >= 100 ? 1.f : pct*.01f),candidate)) {
            out = candidate;
            out.fitted = true;
        }
    }
    if (!out.fitted && std::fabs(out.turn) < .00001f) { out.aligned = true; return false; }
    return FinishPose(in,out);
}

// Cache only the local edits until the following animation update.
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
    bool commit(const Locals& before, const Locals& after, Write write, Verify verify, bool fitted = false,
                bool keepHips = false, bool shared = false)
    {
        if (pending) { return false; }
        original = before;
        applied = after;
        for (int i = 0; i < Count; ++i) {
            if ((!fitted && (i == Spine || i == Chest)) || (keepHips && (i == Hips || i == Spine))) { continue; }
            if ((!shared || keepHips) && i >= Lower && i <= Upper) { continue; }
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
