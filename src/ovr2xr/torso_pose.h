// Local, visual-only torso control. Input angles are the ones used in the
// look update. Neither the rendered view nor the previous edited bones feed back.
#pragma once
#include "body_alignment.h"
#include "comfort_motion.h"

namespace dlvr::torso {
namespace ba = ::dlvr::alignment;
using ba::rad;

inline float wrap(float angle) { return std::remainder(angle, 2 * rootyaw::kPi); }

// The pre-animation model on this tick still carries the last body turn.
// Both values are engine degrees (the headset flip is already included).
struct Frame {
    uintptr_t owner = 0;
    unsigned tick = 0;
    uint64_t stamp = 0;
    float headDeg = 0, bodyDeg = 0, previousDeg = 0;
    bool interaction = false;

    void publish(uintptr_t id, unsigned seq, uint64_t ms, float head, float folded, bool hold)
    {
        if (!id || !std::isfinite(head) || !std::isfinite(folded)) { *this = {}; return; }
        const bool continuous = owner == id && seq-tick == 1 && ms-stamp <= 80 &&
            std::fabs(headfollow::Wrap180(folded-bodyDeg)) <= headfollow::kTorsoJumpDeg;
        const float previous = continuous ? bodyDeg : folded;
        *this = {id,seq,ms,head,folded,previous,hold};
    }

    bool fresh(uintptr_t id, unsigned seq, uint64_t ms) const
    {
        return id && owner == id && tick == seq && ms-stamp <= 100;
    }
};

struct Aim {
    float body = 0, head = 0, target = 0;
    bool fixed = false;
};

struct Filter {
    ba::Contact last{};
    float angle = 0;
    bool held = false;

    Aim step(const Frame& f, const physical::Settings& cfg, float base,
             const ba::Contact& now, float dt)
    {
        // Move from last tick's object frame into this tick's world frame.
        // Only the part of the head turn missing from the body goes on top.
        const float body = wrap(base + headfollow::BodyFacingDeltaRad(
            headfollow::Wrap180(f.bodyDeg - f.previousDeg)));
        const float gap = headfollow::BodyFacingDeltaRad(headfollow::Wrap180(f.headDeg - f.bodyDeg));
        const float head = wrap(body+gap);
        const float zone = physical::Limit(float(cfg.torsoDeadzoneDeg),0,40)*rad;
        const float outside = std::fmax(0.f,std::fabs(gap)-zone);
        const float desired = std::copysign(outside,gap)*physical::Percent(cfg.torsoFollowPct);
        const float target = wrap(body + desired);
        const float tau = .001f * physical::Limit(float(cfg.torsoSmoothingMs),0,250);
        const float delta = wrap(target-angle);
        const bool follow = last.sameRig(now) && now.tick-last.tick == 1 && held == f.interaction &&
                            std::fabs(delta) <= headfollow::kTorsoJumpDeg*rad;
        angle = follow && tau>0 && dt>0 && dt<=.1f && cfg.torsoFollowPct>0
            ? wrap(angle+delta*(1.f-std::exp(-dt/tau))) : target;
        last = now;
        held = f.interaction;
        return {body,head,angle,held};
    }
};

struct Pose {
    float target = 0, twist = 0, assist = 0, tilt = 0, armDelta = 0, shared = 0;
};

constexpr float minChestUp = .25f;

// The crouch clip can fold the spine far enough that Level or Fit has to
// yield to the animation. Approach each guard continuously from its safe
// side. Only the gain is carried through recovery, never a joint or eye.
struct CrouchLimits {
    bool active = false;
    float alignment = 1, position = 1;
    const char* reason = "none";

    // Cap the proposed continuity weights before they are saved. A quick
    // return to a safe pose must still respect both recovery sliders.
    void apply(float& gain, float& recovery, ba::Posture& fit) const
    {
        if (!active) { return; }
        gain = std::fmin(gain,alignment);
        recovery = std::fmin(recovery,position*fit.contact.weight);
        // During a crouch, bring clearance and hip compensation back with
        // the position lock. They must not fill in for a fading axis.
        fit.contact.weight = recovery;
    }
};

inline float Margin(float value, float edge, float width)
{
    if (!(value > edge)) { return 0; }
    if (value >= edge+width) { return 1; }
    const float t = (value-edge)/width;
    return t*t*(3-2*t);
}

inline CrouchLimits CrouchHandoff(const ba::Sample& in, const ba::Posture& p,
                                 const ba::Contact& live, const physical::Settings& cfg,
                                 bool fixed, bool jumping)
{
    CrouchLimits limits;
    if (fixed || jumping || !cfg.lockPosition() || !(p.crouch > 0 && p.crouch <= 1) ||
        !p.contact.sameRig(live) || p.contact.tick != live.tick) { return limits; }
    limits.active = true;
    const auto& chest = in.world[ba::Chest];
    if (cfg.torsoUpright) {
        float up[] = {chest[0],chest[4],chest[8]};
        if (!coopik::Norm3(up)) { return limits; } // still rejected by Level
        // Blend from about 57 degrees to the existing 75.5 degree cutoff.
        limits.alignment = Margin(up[1],minChestUp,.30f);
        if (limits.alignment < 1) { limits.reason = "chest-tilt"; }
    }
    limits.position = limits.alignment;
    if (!p.usable(live,true)) { return limits; }
    const auto& hip = in.world[ba::Hips];
    const float spine[] = {chest[3]-hip[3],chest[7]-hip[7],chest[11]-hip[11]};
    // Hip assist rotates both joints around the same vertical axis. These
    // lengths are invariant, so they can be checked before editing the pose.
    auto reduce = [&](float value, float edge, const char* reason) {
        const float safe = Margin(value,edge,.08f);
        if (safe < limits.position) { limits.position = safe; limits.reason = reason; }
    };
    reduce(spine[1],ba::minSpineRise,"spine-rise");
    reduce(coopik::Len3(spine),ba::minSpineLength,"spine-length");
    reduce(p.eye[1]-hip[7],ba::minEyeHeight,"eye-height");
    return limits;
}

// spine3's local X goes to hspine1, Y faces left and -Z faces forward.
// Rotate the original columns together to retain scale. A final yaw below
// removes the small heading change that leveling a tilted pose can introduce.
inline bool Level(float m[12], float weight, float& tilt)
{
    float up[] = {m[0],m[4],m[8]};
    if (!coopik::Norm3(up) || up[1] < minChestUp) { return false; }
    float axis[] = {-up[2],0,up[0]};
    const float sine = coopik::Len3(axis);
    if (sine < .00001f) { return true; }
    tilt = weight*std::atan2(sine,up[1]);
    const float k = std::sin(.5f*tilt)/sine;
    const float q[] = {axis[0]*k,0,axis[2]*k,std::cos(.5f*tilt)};
    // Only the basis rotates. Keep the chest pivot at its animated position.
    for (int i=0; i<3; ++i) {
        const float v[] = {m[i],m[i+4],m[i+8]};
        float u[3];
        coopik::QRotate(q,v,u);
        for (int j=0; j<3; ++j) { m[i+4*j]=u[j]; }
    }
    return true;
}

// Split the remaining chest correction over spine, spine1 and spine2.
// Start from the post-fit hspine. Turn each basis at its own joint, then
// rebuild the child local against that basis. This preserves all world
// joint positions, including the final chest placement and shoulder frame.
inline bool ShareTurn(const ba::Sample& in, ba::Result& out, float angle)
{
    float base[12], parent[12];
    coopik::WorldFromLocal(out.hips,out.local.m[ba::Spine],base);
    std::memcpy(parent,base,sizeof parent);
    for (int i=ba::Lower; i<=ba::Upper; ++i) {
        float link[12], turned[12];
        if (!coopik::LocalFromWorld(in.world[i-1],in.world[i],link)) { return false; }
        coopik::WorldFromLocal(base,link,base);
        const float fraction = float(i-ba::Lower+1)/3.f;
        coopik::TurnWorldY(angle*fraction,base,turned);
        if (!coopik::LocalFromWorld(parent,turned,out.local.m[i])) { return false; }
        std::memcpy(parent,turned,sizeof parent);
    }
    if (!coopik::LocalFromWorld(parent,out.chest,out.local.m[ba::Chest])) { return false; }
    out.shared = true;
    return true;
}

inline bool Prepare(const ba::Sample& in, const float pivot[3], const Aim& aim,
                    const physical::Settings& cfg, float gain, const ba::Posture& posture,
                    ba::Contact live, ba::Result& out, Pose& pose,
                    ba::ChestFilter* chestFilter = nullptr, float dt = 0, float positionGain = 1)
{
    pose = {};
    if (!ba::ReadPose(in,pivot,1,out)) { return false; }
    if (!ba::NearPivot(in.world[ba::Upper],pivot,.8f)) { return out.reject("spine-range"); }
    if (!std::isfinite(aim.body) || !std::isfinite(aim.target)) { return out.reject("aim"); }
    if (!(gain > 0 && gain <= 1) || cfg.alignmentPct <= 0) { return out.reject("strength"); }
    if (aim.fixed && cfg.torsoGrabLock) { return out.reject("grip"); }
    const auto& hip = in.world[ba::Hips];
    if (!(hip[1]*hip[1]+hip[9]*hip[9] > .0625f)) { return out.reject("hip-axis"); }
    const float hipYaw = std::atan2(hip[1],hip[9]);
    const float limit = physical::Limit(float(cfg.torsoTwistDeg),0,70)*rad;
    const float gap = wrap(aim.target-hipYaw);
    // The motor and fixed-grip facing are never written. Limit the free
    // visual hip turn to 90 degrees even with a zero twist preference.
    const float reach = limit + (aim.fixed ? 0.f : 90*rad);
    pose.target = wrap(hipYaw + physical::Limit(gap,-reach,reach));
    if (std::fabs(wrap(pose.target-out.before)) > 120*rad) { return out.reject("chest-angle"); }
    if (!aim.fixed && std::fabs(gap) > 120*rad) { return out.reject("hip-angle"); }
    const float weight = gain*physical::Percent(cfg.alignmentPct);
    const float turn = ba::Correction(pose.target,out.before,cfg.alignmentPct)*gain;
    const float finalYaw = wrap(out.before+turn);
    // Limit the solved pose first, then fade back from the unmodified
    // animation during recovery. Carry only the excess through the hips.
    const float full = wrap(out.before+ba::Correction(pose.target,out.before,100)-hipYaw);
    const float assist = full - physical::Limit(full,-limit,limit);
    if (std::fabs(assist) > (aim.fixed ? .0001f : 90*rad+.0001f)) { return out.reject("hip-assist"); }
    pose.assist = aim.fixed ? 0.f : weight*assist;
    pose.twist = wrap(finalYaw - hipYaw - pose.assist);
    pose.armDelta = wrap(finalYaw-aim.body);
    if (std::fabs(pose.armDelta)>120*rad) { return out.reject("arm-angle"); }

    float upper[12], parent[12];
    if (!coopik::LocalFromWorld(in.world[ba::Chest],in.top,upper)) { return out.reject("upper-local"); }
    std::memcpy(out.hips,hip,sizeof out.hips);
    std::memcpy(parent,in.world[ba::Upper],sizeof parent);
    std::memcpy(out.chest,in.world[ba::Chest],sizeof out.chest);
    for (float* m : {out.hips,parent,out.chest}) { ba::Turn(m,pivot,pose.assist); }
    if (cfg.torsoUpright && !Level(out.chest,weight,pose.tilt)) { return out.reject("chest-tilt"); }
    float heading = 0;
    if (!rootyaw::HeadingOfCol(out.chest,1,&heading)) { return out.reject("chest-heading"); }
    rootyaw::PreRotY(wrap(finalYaw-heading),out.chest);
    coopik::WorldFromLocal(out.chest,upper,out.top);
    if (!coopik::LocalFromWorld(in.world[ba::Hips],in.world[ba::Spine],out.local.m[ba::Spine]) ||
        !coopik::LocalFromWorld(parent,out.chest,out.local.m[ba::Chest])) { return out.reject("spine-local"); }

    // Reuse the existing positional fit once. Its lower links follow the
    // hip turn. The chest retains its independent heading during the bend.
    bool bent = false;
    ba::Position lock{};
    if (cfg.lockPosition() && positionGain > 0 && positionGain <= 1) {
        lock = {positionGain*physical::Percent(cfg.bodySidePct),
                positionGain*physical::Percent(cfg.bodyDepthPct),
                .01f*physical::Limit(float(cfg.bodyDistanceCm),0,25)};
    }
    if (!aim.fixed && posture.usable(live,lock.active())) {
        auto p = posture;
        p.bodyYaw += pose.armDelta;
        auto candidate = out;
        candidate.turn = pose.assist;
        const float fit = std::fmin(gain,p.contact.weight)*physical::Percent(cfg.alignmentPct);
        if (ba::Fit(in,pivot,p,fit,candidate,chestFilter,dt,cfg.chestStabilityMs,lock)) {
            out=candidate;
            bent=true;
        } else {
            // A centered pose needs no bone edits but still has a live lock.
            out.positionLocked = candidate.positionLocked;
            out.fitIssue = candidate.fitIssue;
            if (!out.positionLocked && lock.active() && chestFilter) { *chestFilter = {}; }
        }
    } else if (chestFilter) {
        *chestFilter = {};
    }
    out.turn = turn;
    if (!bent && std::fabs(turn)<.00001f && std::fabs(pose.assist)<.00001f && pose.tilt<.00001f) {
        out.aligned = true;
        return false;
    }
    out.fitted = true; // includes a new spine3 local even on pure heading changes
    if (!aim.fixed && cfg.spineSharePct > 0) {
        // Cap the contribution of an extreme native clip. The final chest
        // keeps the remaining correction, so the requested yaw is unchanged.
        const float cap = weight*45*rad;
        pose.shared = physical::Percent(cfg.spineSharePct) *
                      physical::Limit(wrap(turn-pose.assist),-cap,cap);
        if (std::fabs(pose.shared) > .00001f && !ShareTurn(in,out,pose.shared)) {
            return out.reject("share-local");
        }
    }
    return ba::FinishPose(in,out);
}
} // namespace dlvr::torso
