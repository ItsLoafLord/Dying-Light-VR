#pragma once
#include "holster_logic.h"
#include <cstdint>

namespace dlvr::holster {

// One per zone on the input thread. Only the light entry cue waits. The grip
// machine, wheel, loot decisions and firm action pulse never consult this timer.
class EntryPulse {
    bool pending_ = false;
    std::uint64_t start_ = 0, last_ = 0;
public:
    void Cancel() { pending_ = false; }
    bool Pending() const { return pending_; }

    // arm is a fresh, permitted entry edge. Stay silent after a cancellation
    // until the next edge, even if tracking or the vibration slider recovers.
    float Update(std::uint64_t now, bool arm, bool inside, const Input& hand,
                 bool allowed, int percent, int delayMs)
    {
        if (!inside || !allowed || !hand.poseOk || !hand.squeezeActive ||
            !(hand.squeeze < kGripThreshold) || percent <= 0) {
            Cancel();
            return 0.f;
        }
        if (arm) {
            pending_ = true;
            start_ = last_ = now;
        }
        if (!pending_) { return 0.f; }
        if (now < last_ || now - last_ > 100) {
            Cancel(); // no evidence that the hand stayed inside across a stall
            return 0.f;
        }
        last_ = now;
        const int delay = delayMs < 0 ? 0 : (delayMs > 300 ? 300 : delayMs);
        if (now - start_ < static_cast<std::uint64_t>(delay)) { return 0.f; }
        Cancel();
        return 0.5f * (percent > 100 ? 100 : percent) / 100.f;
    }
};
}
