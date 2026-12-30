// Grounded view from the live walk transform and a standing camera offset.
// No headset/controller position or previous world-space eye is held here.
#pragma once
#include "comfort_motion.h"

namespace dlvr::physical {
inline bool UseGroundAnchor(const Settings& cfg, bool roomscale, bool bodyLock)
{
    return cfg.groundAnchor && cfg.lockAnimation && !cfg.eyeAnchor && (!roomscale || bodyLock);
}

struct GroundAnchor {
    // Keep the horizontal and vertical bounds independent. A torso swing
    // during a downward look can exceed 40 cm without moving the player.
    // A large height change must never reduce horizontal stabilization.
    static constexpr float maxHorizontal = 0.60f;
    static constexpr float maxVertical = 0.25f;
    static constexpr float worldLimit = 0.66f; // > hypot(0.60, 0.25) after rotation
    GroundFilter motion{}; // shares stride correction, sample history and event reporting
    uintptr_t player = 0, vis = 0;
    float forward = 0, up = 0;
    bool ready = false;
    float neutral[3]{}, start[3]{}, dwell = 0, weight = 0, uncertainTime = 0;
    unsigned samples = 0;
    bool confirmed = false, limited = false;

    // Across a new local player/visual, keep only a measured, head-free
    // offset. Candidate samples never overwrite this while the player moves.
    struct Standing {
        bool valid = false;
        float point[3]{};
        bool compatible(const Sample& s) const
        {
            const float x = point[0]-s.point[0], z = point[2]-s.point[2];
            return valid && x*x+z*z <= .45f*.45f && std::fabs(point[1]-s.point[1]) <= .20f;
        }
    } prior{};
    bool reused = false, compatibleLast = false;
    float refine = 1, phase = 0, fitPhase = 0;

    bool active() const { return ready || reused; }
    const char* source() const
    {
        if (ready) { return refine < 1 ? "refining" : "measured"; }
        return reused ? "reused" : "waiting";
    }
    static float ease(float t) { return t*t*(3-2*t); }
    static float advance(float t, bool on, float dt, int ms)
    {
        if (ms <= 0) { return on ? 1.f : 0.f; }
        const float step = dt*1000.f/Limit(static_cast<float>(ms),1,300);
        const float next = t + (on ? step : -step);
        return next < 1e-6f ? 0.f : next > .999999f ? 1.f : next;
    }
    float target(int i) const
    {
        if (reused) { return prior.point[i]; }
        if (refine >= 1) { return neutral[i]; }
        return prior.point[i] + (neutral[i]-prior.point[i])*ease(refine);
    }
    // The posture pass consumes the live, corrected view. It needs a valid
    // owner and contact, but does not need to learn a standing offset first.
    float fitWeight(const Settings& cfg, const Sample& s, bool tracking) const
    {
        if (!tracking || !confirmed || !motion.last.player) { return 0; }
        if (!ready && (!cfg.earlyPosture || s.uncertainWalk)) { return 0; }
        return cfg.earlyPosture ? ease(fitPhase) : weight;
    }

    // Only retain the local animation correction, before slider and contact
    // weights. The game and PhysCrouchReportLiftY already coordinate height.
    // Never blend the walk origin or a tracked head position.
    struct Crouch {
        bool active = false;
        float from = 0, last = 0, progress = 1;

        void advance(bool down, float dt, int ms)
        {
            if (active != down) {
                active = down;
                from = last;
                progress = 0;
            } else if (ms > 0) {
                progress = Limit(progress + dt*1000.f/ms, 0, 1);
            }
            if (ms <= 0) { progress = 1; }
        }

        float apply(float standing)
        {
            const float t = progress*progress*(3-2*progress);
            const float target = active ? 0.f : standing;
            last = (1-t)*from + t*target;
            return last;
        }
    } crouch{};

    // Traversal, fixed grabs and camera ownership guards must
    // immediately yield to the game. Keep only the standing calibration.
    void pause(const char* reason)
    {
        motion = {};
        motion.event = reason;
        samples = 0;
        dwell = weight = phase = fitPhase = uncertainTime = 0;
        compatibleLast = reused = false;
        refine = 1;
        confirmed = limited = false;
        crouch = {};
    }

    void calibrate(const Sample& s, bool quiet)
    {
        if (ready) { return; }
        if (!quiet || s.moving || s.uncertainWalk || s.dt > 0.05f) {
            samples = 0;
            return;
        }
        const float x = s.root[0]-start[0], y = s.root[1]-start[1], z = s.root[2]-start[2];
        if (x*x+y*y+z*z > 0.015f*0.015f) { samples = 0; }
        for (int i=0; i<3; ++i) {
            if (std::fabs(s.point[i]-neutral[i]) > 0.035f) { samples = 0; }
        }
        if (!samples) {
            dwell = 0;
            for (int i=0; i<3; ++i) { start[i] = s.root[i]; neutral[i] = s.point[i]; }
        } else {
            dwell += s.dt;
        }
        ++samples;
        for (int i=0; i<3; ++i) { neutral[i] += (s.point[i]-neutral[i])/samples; }
        if (dwell >= 0.20f && samples >= 6) {
            ready = true;
            motion.seeded = true;
            motion.event = "standing-neutral";
        }
    }

    Delta update(const Sample& s, const Settings& cfg, bool quiet, bool airborne,
                 float eyeForward, float eyeUp, float duck = 0, const float* yaw = nullptr, bool tracking = true)
    {
        if (!s.player || !s.vis || !s.walk || !s.body || !(s.dt > 0 && s.dt <= 0.10f) ||
            !(duck >= 0 && duck <= 1) || !std::isfinite(eyeForward) || !std::isfinite(eyeUp)) {
            pause("invalid-sample");
            return {};
        }
        for (int i=0; i<3; ++i) {
            // The standing eye is in the view frame, the spine in body
            // space. A crouch can lower the eye by another 80 cm while the
            // spine sample is still catching up. Never apply that drop as
            // a correction, even when the pose is valid.
            const float spine = yaw ? yaw[i]*s.spine[0]+yaw[i+3]*s.spine[1]+yaw[i+6]*s.spine[2] : s.spine[i];
            const float allowance = 0.55f + (i == 1 ? 0.80f*duck : 0.f);
            if (!std::isfinite(s.root[i]) || !(std::fabs(s.point[i]) <= 3) ||
                !(std::fabs(s.spine[i]) <= 3) || !(std::fabs(s.point[i]-spine) <= allowance)) {
                pause("invalid-pose");
                return {};
            }
        }
        if (player != s.player || vis != s.vis || forward != eyeForward || up != eyeUp) {
            Standing saved{};
            if (cfg.reuseNeutral && player && forward == eyeForward && up == eyeUp) {
                saved = prior;
                if (ready) {
                    saved.valid = true;
                    for (int i=0; i<3; ++i) { saved.point[i] = neutral[i]; }
                }
            }
            *this = {};
            prior = saved;
            player = s.player; vis = s.vis; forward = eyeForward; up = eyeUp;
        }
        // A held XR pose may outlive the valid locate. Keep the cache,
        // but require two fresh confirmations before using it again.
        if (!tracking && !ready) {
            if (reused) { pause("reuse-tracking"); }
            compatibleLast = false;
            samples = 0;
        }
        if (!cfg.reuseNeutral && prior.valid) {
            if (reused) { pause("reuse-off"); }
            prior = {};
            refine = 1;
        }
        auto& m = motion;
        m.seeded = m.resumed = false;
        m.event = nullptr;
        const auto& last = m.last;
        const unsigned ticks = s.tick - last.tick;
        const float dx = s.root[0]-last.root[0], dz = s.root[2]-last.root[2], dy = s.root[1]-last.root[1];
        const float distance2 = dx*dx + dz*dz;
        const float maxTravel = 0.16f + 14.0f*Limit(s.dt*(ticks ? ticks : 1), 0, 0.16f);
        if (last.player && (last.walk != s.walk || last.body != s.body || !m.recent(s) ||
                            distance2 > maxTravel*maxTravel || std::fabs(dy) > 0.26f)) {
            pause("walk-discontinuity");
        }

        // Two writes per update, before and after pitch. Recompute the
        // animation term for each write, but advance all clocks only once.
        if (!last.player || ticks) {
            const bool continuous = last.player && ticks == 1;
            const bool wasGrounded = confirmed && !last.uncertainWalk;
            // Keep an in-progress height transition across a short gap.
            // pause() already clears it on a stale or discontinuous walk.
            if (!continuous) { samples = 0; m.resetStride(); m.stairs = 0; }
            // Two different ticks with compatible eye geometry are needed.
            // The second native eye write cannot grant or renew permission.
            if (!ready) {
                const bool match = tracking && !s.uncertainWalk && !airborne && duck == 0 &&
                                   s.dt <= .05f && prior.compatible(s);
                if (!reused && continuous && match && compatibleLast) { reused = true; }
                compatibleLast = match;
                calibrate(s, tracking && quiet && !airborne && duck == 0);
                if (ready && reused) {
                    reused = false;
                    refine = 0;
                }
            }
            if (refine < 1) { refine = advance(refine,true,s.dt,cfg.parkourMs); }
            crouch.advance(duck > 0, s.dt, cfg.crouchMs);
            if (airborne) {
                confirmed = false;
            } else if (!s.uncertainWalk) {
                confirmed = true;
                m.confirmedMs = s.stampMs;
                uncertainTime = 0;
            } else {
                uncertainTime += s.dt;
            }
            const auto gap = static_cast<unsigned>(Limit(static_cast<float>(cfg.gapMs), 0, 150));
            m.bridging = active() && confirmed && s.uncertainWalk && gap &&
                s.stampMs-m.confirmedMs <= gap && uncertainTime*1000 <= gap+0.001f;
            const bool contact = confirmed && (!s.uncertainWalk || m.bridging);
            const bool grounded = active() && contact;
            // Always follow live world travel, including the vertical part
            // of jumps. Only the local animation cancellation fades out.
            if (grounded && weight == 0 && !m.seeded) {
                m.resumed = true;
                m.event = "standing-return";
            }
            phase = advance(phase,grounded,s.dt,cfg.parkourMs);
            weight = ease(phase);
            // Separate ramp so finding the first neutral never restarts
            // a posture correction already active on the same walk.
            fitPhase = advance(fitPhase,contact && tracking,s.dt,cfg.parkourMs);
            const float gain = Percent(cfg.strength)*weight;
            const int stride = s.travel == Travel::Forward ? cfg.forwardPct : cfg.strafePct;
            m.smoothStride(s, dx, dz, continuous && grounded ? gain*Percent(stride) : 0);
            // The walk transform already contains real stairs and ramps.
            // Ease only abrupt grounded steps, never smooth headset height.
            const bool step = continuous && wasGrounded && grounded && !s.uncertainWalk && s.moving &&
                distance2 > 0.000001f && std::fabs(dy) >= 0.035f && dy*dy > 0.36f*distance2;
            m.stairs = cfg.stairs && grounded
                ? Limit((m.stairs - (step ? dy : 0))*std::exp(-s.dt/0.080f), -0.08f, 0.08f) : 0;
            m.output.stepY = gain*m.stairs;
            m.last = s;
        } else if (crouch.active != (duck > 0)) {
            // A posture change can land between the two native writes.
            // Do not age the transition or cancel new crouch height.
            if (!ready) { samples = 0; }
            crouch.advance(duck > 0, 0, cfg.crouchMs);
        }
        limited = false;
        Delta out = m.output;
        if (!active() || weight <= 0) { return out; }
        // At full strength, eye + residual = calibrated offset, even if
        // the torso realigns between the two eye writes. Keep the actual
        // head, neck arc, walk position and held-item transforms live.
        const float x = target(0)-s.point[0], z = target(2)-s.point[2];
        const float length2 = x*x+z*z;
        const float gain = Percent(cfg.strength)*weight;
        float horizontal = gain*(1-Percent(cfg.sway));
        if (length2 > maxHorizontal*maxHorizontal) {
            horizontal *= maxHorizontal/std::sqrt(length2);
            limited = true;
        }
        out.local[0] = x*horizontal;
        out.local[2] = z*horizontal;
        const float y = target(1)-s.point[1];
        if (!crouch.active && std::fabs(y) > maxVertical) { limited = true; }
        out.local[1] = crouch.apply(Limit(y,-maxVertical,maxVertical))*gain*(1-Percent(cfg.bob));
        return out;
    }
};
} // namespace dlvr::physical
