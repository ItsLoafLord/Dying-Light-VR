#include "headfollow_logic.h"
#include <cstdio>
#include <cstdlib>

using namespace dlvr::headfollow;
#define CHECK(x) do { if (!(x)) { std::printf("Failed at %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)
static bool nearAngle(float a, float b) { return std::fabs(Wrap180(a - b)) < 0.001f; }

struct Run {
    NeckHoldState body;
    MovementDirection travel;
    float dt = 1.0f / 72.0f, tau = 0.080f;
    int direction = 5;
    float bodyRange = 5;
    unsigned player = 1;

    float step(float head, bool walking = true)
    {
        const NeckOut pose = NeckHoldStep(body, player, head, walking, dt, bodyRange, tau);
        const float gap = travel.update(body, pose, walking, dt, direction, tau);
        if (direction == 0 || !walking) { CHECK(gap == pose.gapXrDeg); }
        return Wrap180(head + gap);
    }
};

static void corridor(int hz, float tau)
{
    Run r;
    r.dt = 1.0f / static_cast<float>(hz);
    r.tau = tau;
    r.step(0, false);
    r.step(4, false);
    CHECK(nearAngle(r.step(4), 0)); // first stride mid-glance
    r.bodyRange = 0; // body may follow every glance independently
    for (int i = 0; i < hz; ++i) {
        const float glance = (i % 2) ? 5.0f : -5.0f;
        CHECK(nearAngle(r.step(glance), 0));
        CHECK(nearAngle(r.body.yaw, glance));
    }
    r.bodyRange = 40;
    float heading = r.step(20);
    CHECK(heading > 0 && heading < 20);
    CHECK(nearAngle(r.body.yaw, 5));
    for (int i = 0; i < hz; ++i) {
        const float next = r.step(20);
        CHECK(next >= heading && next <= 20.001f);
        heading = next;
    }
    CHECK(nearAngle(heading, 20)); // no permanent offset after a turn
    CHECK(nearAngle(r.step(16), 20));
    r.direction = 0;
    CHECK(nearAngle(r.step(16), r.body.yaw));
}

static void resets()
{
    Run r;
    r.direction = 30;
    r.bodyRange = 0;
    r.step(179, false);
    CHECK(nearAngle(r.step(-170), 179)); // hold across the yaw seam
    CHECK(nearAngle(r.step(-170, false), -170));
    CHECK(nearAngle(r.step(-166), -170));
    ++r.player;
    CHECK(nearAngle(r.step(-167), -167));
    CHECK(nearAngle(r.step(45), 45)); // recenter / teleport
    CHECK(nearAngle(r.step(60), 45));
    r.travel = {}; // fixed grip or controller ownership changed
    CHECK(nearAngle(r.step(62), 62));
    r.direction = 5;
    CHECK(r.step(75) < 75);
    r.dt = 0.2f;
    CHECK(nearAngle(r.step(80), 80)); // stale frame
    r.dt = 1.0f / 90.0f;
    r.tau = 0;
    CHECK(nearAngle(r.step(88), 88)); // instant turn beyond threshold
    CHECK(nearAngle(r.step(86), 88));
}

static void walkVectors()
{
    const float root[12] = {0,0,1,0, 0,1,0,0, -1,0,0,0};
    const float vectors[][3] = {{0,0,5}, {3,0,4}, {-3,0,4}, {5,0,0}, {0,1,-2}};
    for (int sign = 0; sign < 2; ++sign) {
        Run r;
        r.bodyRange = 0;
        r.step(0, false);
        const float yaw = r.step(4);
        const float travel = FacingGap(4, sign != 0) + FacingGap(yaw - 4, sign != 0);
        for (const auto& local : vectors) {
            const float world[] = {local[2], local[1], -local[0]};
            const WalkOut o = WalkOnLook(root, local, world, travel);
            CHECK(o.why == kWalkFixed);
            for (int i = 0; i < 3; ++i) { CHECK(std::fabs(o.w[i] - world[i]) < 0.001f); }
        }
    }
}

int main()
{
    const int rates[] = {60, 72, 90, 120, 144};
    for (int hz : rates) { corridor(hz, 0.080f); corridor(hz, 0.060f); }
    resets();
    walkVectors();
    std::puts("movement direction tests passed");
}
