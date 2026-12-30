#include "swing_recentre.h"
#include <cstdio>
#include <cstdlib>

using namespace dlvr::swing;

#define CHECK(test) do { if (!(test)) { std::printf("FAIL %d: %s\n", __LINE__, #test); std::exit(1); } } while (0)

// A grip being TRACKED does not mean it is still in yesterday's coordinates.
// Feed the same pose-loss signal as the live driver to the real detector.
struct Fixture {
    SwingContinuity continuity;
    Detector detector;
    SwingPose pose{ 1, 1000000000LL, 1, {}, {}, 0, 0, 0, 1 };
    Step tick(float dx, bool guard = true)
    {
        pose.displayNs += 13500000LL;
        pose.grip.x += dx;
        const bool ok = !guard || !continuity.interrupted(pose);
        return detector.Update({ static_cast<double>(pose.displayNs) * 1.e-6, pose.grip, ok, false },
                               { 1.f, 2.5f, 1.f, 40.f, 600.f, 0.25f });
    }
    void arm()
    {
        for (int i = 0; i < 6; ++i) { CHECK(!tick(0.0001f).fired); }
        CHECK(detector.state() == State::Armed);
    }
};

int main()
{
    // Reproduce the pre-event attack from a single 500 mm, 13.5 ms segment.
    Fixture old;
    old.arm();
    CHECK(old.tick(0.5f, false).fired);
    Fixture hand;
    hand.arm();
    CHECK(hand.tick(0.5f).state == State::Idle);
    CHECK(!hand.tick(-0.5f).fired);
    hand.arm();
    CHECK(hand.tick(0.14f).state == State::Candidate);
    CHECK(hand.tick(0.14f).fired);
    ++hand.pose.epoch;
    const Step end = hand.tick(0.02f);
    CHECK(end.ended && end.reason == End::PoseLost && !end.fired);

    Fixture left;
    left.pose.hand = 0;
    left.arm();
    CHECK(left.tick(0.14f).state == State::Candidate);
    left.pose.qw = 0;
    left.pose.qy = 1;
    const Step drop = left.tick(0.14f);
    CHECK(drop.dropped && drop.dropWhy == Drop::PoseLost && !drop.fired);
    left.arm();
    ++left.pose.epoch;
    CHECK(left.tick(0.15f).state == State::Idle);
    left.arm();
    left.pose.head.z += 0.117f;
    CHECK(left.tick(0.16f).state == State::Idle);
    left.arm();
    left.pose.hand = 1;
    CHECK(left.tick(0.14f).state == State::Idle);
    left.arm();
    left.pose.qy = -1; // Quaternion sign change, identical orientation.
    CHECK(left.tick(0.14f).state == State::Candidate);
    CHECK(left.tick(0.14f).fired);
    left.pose.displayNs += 200000000;
    CHECK(left.tick(0.03f).ended);
    std::puts("Swing recenter tests passed");
}
