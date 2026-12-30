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
    GroundFilter motion{}; // shares stride correction, sample history and event reporting
    uintptr_t player = 0, vis = 0;
    float forward = 0, up = 0;
    bool ready = false;
    float neutral[3]{}, start[3]{}, dwell = 0, weight = 0, uncertainTime = 0;
    unsigned samples = 0;
    bool confirmed = false;

    // Traversal, crouch, fixed grabs and camera ownership guards must
    // immediately yield to the game. Keep only the standing calibration.
    void pause(const char* reason)
    {
        motion = {};
        motion.event = reason;
        samples = 0;
        dwell = weight = uncertainTime = 0;
        confirmed = false;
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
                 float eyeForward, float eyeUp)
    {
        if (!s.player || !s.vis || !s.walk || !s.body || !(s.dt > 0 && s.dt <= 0.10f)) {
            pause("invalid-sample");
            return {};
        }
        for (int i=0; i<3; ++i) {
            if (!std::isfinite(s.root[i]) || !(std::fabs(s.point[i]) <= 3) ||
                !(std::fabs(s.spine[i]) <= 3) || std::fabs(s.point[i]-s.spine[i]) > 0.55f) {
                pause("invalid-pose");
                return {};
            }
        }
        if (player != s.player || vis != s.vis || forward != eyeForward || up != eyeUp) {
            *this = {};
            player = s.player; vis = s.vis; forward = eyeForward; up = eyeUp;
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
            if (!continuous) { samples = 0; m.haveStride = false; m.stairs = 0; }
            calibrate(s, quiet && !airborne);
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
            m.bridging = ready && confirmed && s.uncertainWalk && gap &&
                s.stampMs-m.confirmedMs <= gap && uncertainTime*1000 <= gap+0.001f;
            const bool grounded = ready && confirmed && (!s.uncertainWalk || m.bridging);
            // Always follow live world travel, including the vertical part
            // of jumps. Only the local animation cancellation fades out.
            if (grounded && weight == 0 && !m.seeded) {
                m.resumed = true;
                m.event = "standing-return";
            }
            weight = Limit(weight + (grounded ? 1.f : -1.f)*s.dt/0.10f, 0, 1);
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
        }
        Delta out = m.output;
        if (!ready || weight <= 0) { return out; }
        float length2 = 0;
        for (int i=0; i<3; ++i) {
            const float keep = Percent(i == 1 ? cfg.bob : cfg.sway);
            out.local[i] = (neutral[i]-s.point[i]) * (1-keep) * Percent(cfg.strength) * weight;
            length2 += out.local[i]*out.local[i];
        }
        const float cap = 0.25f*weight;
        if (length2 > cap*cap) {
            const float scale = cap/std::sqrt(length2);
            for (auto& v : out.local) { v *= scale; }
        }
        return out;
    }
};
} // namespace dlvr::physical
