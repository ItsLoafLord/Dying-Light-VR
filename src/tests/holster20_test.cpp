#include <initializer_list>
#include "holster20.h"
#include "comfort_motion.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace dlvr::holster;
    const dlvr::physical::Settings cfg{};
    assert(cfg.holsterEntryPct == 50 && cfg.holsterDwellMs == 80);
    EntryPulse cue;
    Input hand{true, 0.f, true, {}};
    for (int hz : {60, 72, 80, 90, 120, 144, 250, 1000}) {
        int pulses = 0;
        for (int i = 0; i < hz; ++i) {
            const int now = 1000 * i / hz;
            const float strength = cue.Update(now, i == 0, true, hand, true, cfg.holsterEntryPct, cfg.holsterDwellMs);
            if (strength > 0.f) {
                assert(now >= 80 && now < 81 + 1000 / hz && strength == .25f);
                ++pulses;
            }
        }
        assert(pulses == 1 && !cue.Pending());
    }
    assert(cue.Update(0, true, true, hand, true, 100, 0) == .5f);
    assert(cue.Update(0, true, true, hand, true, 125, -1) == .5f);
    assert(cue.Update(0, true, true, hand, true, 0, 0) == 0.f);
    assert(cue.Update(1, false, true, hand, true, 50, 0) == 0.f);
    assert(cue.Update(0, true, true, hand, true, 50, 301) == 0.f);
    for (int t = 1; t < 300; ++t) { assert(cue.Update(t, false, true, hand, true, 50, 301) == 0.f); }
    assert(cue.Update(300, false, true, hand, true, 50, 301) == .25f);

    // Exit, pose loss, controller loss, grip, blocked UI/placement, mute,
    // explicit cancellation, input stall and clock reset all drop a queued cue.
    for (int reason = 0; reason < 9; ++reason) {
        Input interrupted = hand;
        interrupted.poseOk = reason != 1;
        interrupted.squeezeActive = reason != 2;
        if (reason == 3) { interrupted.squeeze = kGripThreshold; }
        assert(cue.Update(1000, true, true, hand, true, 100, 80) == 0.f && cue.Pending());
        if (reason == 6) { cue.Cancel(); }
        const int when = reason == 7 ? 1101 : reason == 8 ? 999 : 1080;
        assert(cue.Update(when, false, reason != 0, interrupted, reason != 4, reason == 5 ? 0 : 100, 80) == 0.f);
        assert(!cue.Pending() && cue.Update(1120, false, true, hand, true, 100, 0) == 0.f);
    }
    RateGate gate;
    EntryPulse other;
    assert(cue.Update(0, gate.Allow(0, 500), true, hand, true, 50, 80) == 0.f);
    assert(other.Update(0, true, true, hand, true, 100, 80) == 0.f);
    cue.Cancel(); // a cancelled zone cannot buzz on an exchanged hand
    assert(other.Update(80, false, true, hand, true, 100, 80) == .5f);
    assert(cue.Update(499, gate.Allow(499, 500), true, hand, true, 100, 0) == 0.f);
    assert(cue.Update(500, gate.Allow(500, 500), true, hand, true, 100, 0) == .5f);
    Machine zone;
    Params p{{}, .1f};
    auto st = zone.Update(hand, p);
    assert(st.entered && cue.Update(0, st.entered, st.inZone, hand, true, 50, 300) == 0.f);
    hand.squeeze = 1.f;
    st = zone.Update(hand, p);
    assert(st.pressHolster && st.ownsGrip && st.suppressR1);
    assert(cue.Update(1, st.entered, st.inZone, hand, true, 50, 300) == 0.f && !cue.Pending());
    hand.squeeze = 0.f;
    assert(zone.Update(hand, p).releaseSwitch);
    std::puts("Build 20 holster dwell, intensity, cancellation and immediate grip passed.");
}
