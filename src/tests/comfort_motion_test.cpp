#include "comfort_motion.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
using namespace dlvr::physical;

#define CHECK(x) do { if (!(x)) { std::printf("Failed at %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)
static bool closeEnough(float a, float b) { return std::fabs(a - b) < 0.0001f; }

static void stick()
{
    for (int degrees = -180; degrees <= 180; ++degrees) {
        const float t = degrees * 0.01745329252f;
        float x = std::sin(t) * 0.8f, y = std::cos(t) * 0.8f;
        float u = x, v = y;
        Straighten(u, v, 0);
        CHECK(x == u && y == v);
        Straighten(u, v, 8);
        CHECK(closeEnough(u*u + v*v, 0.64f));
        const int dist = std::abs((degrees + 225) % 90 - 45);
        const float minor = std::fmin(std::fabs(u), std::fabs(v));
        if (dist <= 8) { CHECK(closeEnough(minor, 0)); }
        if (dist >= 40) { CHECK(closeEnough(x, u) && closeEnough(y, v)); }
        if (dist > 8 && dist < 40) { CHECK(minor > 0 && minor < std::fmin(std::fabs(x), std::fabs(y))); }
        CHECK(u*x + v*y > 0.62f);
    }
    float x = 0.01f, y = 0.12f;
    Straighten(x, y, 8);
    CHECK(x == 0.01f && y == 0.12f);
}

static void lateral(int hz)
{
    CHECK(Classify(-1,0) == Travel::Left && Classify(1,0) == Travel::Right);
    CHECK(Classify(0,-1) == Travel::Reverse && Classify(0,1) == Travel::Forward);
    CHECK(Classify(0,0.1f) == Travel::Idle);
    const Travel directions[] = {Travel::Left, Travel::Right, Travel::Reverse, Travel::Forward};
    for (auto direction : directions) {
        Sample s;
        GroundFilter filter;
        Settings cfg;
        s.player=1; s.vis=2; s.walk=3; s.body=4;
        s.moving=true; s.travel=direction; s.dt=1.0f/hz;
        const bool sideways = direction == Travel::Left || direction == Travel::Right;
        const int axis = sideways ? 0 : 2;
        const float speed = direction == Travel::Left || direction == Travel::Reverse ? -3.0f : 3.0f;
        for (int i=0; i<2*hz; ++i) {
            s.tick++;
            const float noise = i<hz ? 0.0f : (i%2 ? 0.003f : -0.003f);
            s.root[axis] = i*speed*s.dt + noise;
            const auto d = filter.update(s,cfg);
            const auto repeat = filter.update(s,cfg);
            CHECK(repeat.offsetX == d.offsetX && repeat.offsetZ == d.offsetZ);
            CHECK(closeEnough(sideways ? d.offsetZ : d.offsetX,0));
            const float offset = sideways ? d.offsetX : d.offsetZ;
            if (i<hz) { CHECK(closeEnough(offset,0)); }
            if (i>=hz+10) { CHECK(std::fabs(noise+offset)<0.001f); }
        }
        ++s.tick;
        s.root[axis] += speed*s.dt*0.1f;
        const auto cap = filter.update(s,cfg);
        CHECK(std::hypot(cap.offsetX,cap.offsetZ) <= 0.00601f);
        ++s.tick;
        if (direction == Travel::Forward) { cfg.forwardPct=0; }
        else { cfg.strafePct=0; }
        const auto off=filter.update(s,cfg);
        CHECK(off.offsetX==0 && off.offsetZ==0);
        ++s.tick;
        cfg.forwardPct=cfg.strafePct=100;
        s.travel=Travel::Idle; s.moving=false;
        const auto stop=filter.update(s,cfg);
        CHECK(stop.offsetX==0 && stop.offsetZ==0);
    }
}

static void ground(float dt)
{
    Settings cfg;
    cfg.lockAnimation = false;
    Sample s;
    s.player = 1; s.vis = 2; s.walk = 3; s.body = 4;
    s.dt = dt; s.moving = true; s.spine[1] = 1.2f;
    GroundFilter f;
    CHECK(f.update(s, cfg).local[1] == 0);
    ++s.tick;
    s.spine[1] += 0.03f; s.spine[0] -= 0.02f; s.spine[2] += 0.01f;
    s.root[0] += 4 * dt;
    auto d = f.update(s, cfg);
    CHECK(d.local[1] < -0.027f && d.local[0] > 0.018f && d.local[2] < -0.009f);
    CHECK(d.stepY == 0 && f.update(s, cfg).local[1] == d.local[1]);
    ++s.tick;
    cfg.bob = 100; cfg.sway = 100;
    s.root[1] += 0.16f; s.root[0] += 4 * dt;
    d = f.update(s, cfg);
    CHECK(d.stepY == -0.08f && d.local[1] == 0 && d.local[0] == 0);
    CHECK(f.update(s, cfg).stepY == d.stepY);
    s.moving = false;
    for (int n = 0; n < 6; ++n) { ++s.tick; d = f.update(s, cfg); }
    CHECK(closeEnough(d.stepY, -0.08f * std::exp(-6 * dt / 0.080f)));
    s.moving = true; s.root[1] -= 0.14f; s.root[0] += 4 * dt;
    ++s.tick;
    CHECK(f.update(s, cfg).stepY > 0);
    cfg.stairs = false;
    ++s.tick;
    CHECK(f.update(s, cfg).stepY == 0);
    cfg = {};
    cfg.lockAnimation = false;
    for (int i = 0; i < 60; ++i) {
        s.root[0] += dt * 4; s.root[1] += dt;
        ++s.tick;
        CHECK(f.update(s, cfg).stepY == 0);
    }
    ++s.tick; s.body++; s.root[1] += 0.12f; s.root[0] += 4 * dt;
    CHECK(f.update(s, cfg).stepY == 0);
    ++s.tick; s.spine[1] -= 0.04f; s.root[1] += 3;
    CHECK(f.update(s, cfg).local[1] == 0);
    ++s.tick; s.root[0] = NAN;
    CHECK(f.update(s, cfg).stepY == 0);
    ++s.tick; s.root[0] = 0;
    CHECK(f.update(s, cfg).local[1] == 0);
    ++s.tick; s.spine[1] += 0.04f; cfg.strength = 50;
    CHECK(closeEnough(f.update(s, cfg).local[1], -0.02f * std::exp(-dt / 0.24f)));
    ++s.tick; cfg.strength = 0;
    CHECK(f.update(s, cfg).local[1] == 0 && f.last.player == 0);
}

static void animation_lock(int hz)
{
    namespace hf = dlvr::headfollow;
    Settings cfg;
    CHECK(cfg.lockAnimation);
    Sample s;
    s.player = 1; s.vis = 2; s.walk = 3; s.body = 4;
    s.dt = 1.0f / hz;
    GroundFilter filter;
    const float anchor[3] = { 0.0f, 1.52f, -0.08f };
    // The game writes the camera on either side of a pitch operation.
    // First idle, then run a corridor, then stop. Include a hand twist
    // and an independent tracked head/neck arc on the second half.
    for (int frame = 0; frame < 10 * hz; ++frame) {
        const float t = frame * s.dt;
        s.tick = frame;
        s.moving = frame >= 3*hz && frame < 7*hz;
        if (s.moving) { s.root[2] += 6.0f*s.dt; }
        const float wave = s.moving ? std::sin(18.0f*t) : std::sin(1.8f*t);
        const float gap = frame < 5*hz ? 0.0f : 32.0f*std::sin(4.0f*t);
        float Y[9], target[3];
        hf::FoldYawMat(gap, Y);
        hf::Mat3MulVecHt(Y, anchor, target);
        for (int pass = 0; pass < 2; ++pass) {
            s.spine[0] = 0.012f*wave + 0.005f*pass;
            s.spine[1] = 1.38f + (s.moving ? 0.042f : 0.005f)*wave;
            s.spine[2] = 0.022f*wave;
            const float a = pass ? 0.62f*std::cos(2*t) : 0;
            const float c = std::cos(a), r = std::sin(a);
            const float P[9] = { 1,0,0, 0,c,-r, 0,r,c };
            const float arm[3] = { 0.015f*wave, 0.14f+0.011f*wave, -0.08f };
            float v[3], twist[3], compensation[3];
            hf::Mat3MulVecHt(P, arm, v);
            hf::HandTwistViewCorrection(gap, s.spine, v, pass ? P : nullptr, twist);
            AnimationPoint(s.spine, v, twist, Y, s.point);
            auto d = filter.update(s, cfg);
            CHECK(filter.seeded == (frame == 0 && pass == 0));
            CHECK(d.stepY == 0);
            hf::Mat3MulVecHt(Y, d.local, compensation);
            for (int i = 0; i < 3; ++i) {
                const float tracked = 0.17f*std::sin(t*3+i) + pass*0.001f;
                const float view = tracked + s.spine[i] + v[i] + twist[i] + compensation[i];
                CHECK(closeEnough(view, target[i] + tracked));
            }
        }
    }
    // Stair integration is once per tick even when the second camera write differs.
    ++s.tick; s.moving = true; s.root[0] += 0.02f; s.root[1] += 0.12f;
    const auto first = filter.update(s, cfg);
    s.point[0] += 0.015f;
    const auto second = filter.update(s, cfg);
    CHECK(first.stepY == -0.08f && first.stepY == second.stepY);
    CHECK(closeEnough(second.local[0], first.local[0] - 0.015f));
    ++s.tick;
    cfg.strength = 50; cfg.sway = 25; cfg.bob = 100;
    auto partial = filter.update(s, cfg);
    CHECK(closeEnough(partial.local[0], second.local[0]*0.375f) && partial.local[1] == 0);
    CHECK(closeEnough(partial.stepY, -0.04f*std::exp(-s.dt/0.080f)));
    cfg.sway = 100;
    CHECK(filter.update(s, cfg).local[0] == 0);
    cfg = {};
    ++s.tick; s.point[0] = 0.36f;
    auto bounded = filter.update(s, cfg);
    CHECK(bounded.local[0] < -0.20f && bounded.local[0] >= -0.25001f);
    s.point[0] = NAN;
    CHECK(filter.update(s, cfg).local[0] == 0 && !filter.last.player);
    s.point[0] = 0;
    CHECK(filter.update(s, cfg).local[0] == 0 && filter.seeded);
    ++s.tick; ++s.body; s.point[0] = 0.026f;
    CHECK(filter.update(s, cfg).local[0] == 0 && filter.seeded);
    ++s.tick; s.root[1] += 0.8f; s.point[0] = 0.01f;
    CHECK(filter.update(s, cfg).local[0] == 0 && filter.seeded);
    ++s.tick; s.spine[1] -= 0.25f;
    CHECK(filter.update(s, cfg).local[1] == 0 && filter.seeded);
    ++s.tick; s.dt = 0.2f;
    CHECK(filter.update(s, cfg).local[0] == 0 && !filter.last.player);
    ++s.tick; s.dt = 1.0f/hz;
    CHECK(filter.update(s, cfg).local[0] == 0 && filter.seeded);
    cfg.lockAnimation = false;
    CHECK(filter.update(s, cfg).local[0] == 0 && filter.seeded);
    cfg.lockAnimation = true;
    CHECK(filter.update(s, cfg).local[0] == 0 && filter.seeded);
    cfg.strength = 0;
    CHECK(filter.update(s, cfg).local[0] == 0 && !filter.last.player);
}

static void continuity(int hz)
{
    Settings cfg;
    GroundFilter f;
    Sample s;
    s.player = 1; s.vis = 2; s.walk = 3; s.body = 4;
    s.dt = 1.0f / hz;
    s.moving = true;
    s.spine[1] = 1.38f; s.point[1] = 1.52f;
    auto step = [&](unsigned n = 1) {
        s.tick += n;
        s.stampMs = 5000 + (1000ull * s.tick) / hz;
        s.root[2] += 7.0f*s.dt*n;
    };
    step(); f.update(s, cfg);
    CHECK(f.seeded);
    step(); s.point[1] += 0.04f;
    CHECK(closeEnough(f.update(s, cfg).local[1], -0.04f));
    // Two missed updates without any unfiltered writes. Keep the original
    // reference even at running speed, and don't treat the gap as stairs.
    step(3);
    s.root[1] += 0.1f;
    auto d = f.update(s, cfg);
    CHECK(f.resumed && !f.seeded && d.stepY == 0 && closeEnough(d.local[1], -0.04f));
    step();
    f.interrupt(s, "walk-state-0x2", true);
    f.interrupt(s, "walk-state-0x2", true);
    CHECK(f.paused && f.last.player == s.player && f.output.local[1] == 0);
    step();
    s.point[1] = 1.58f;
    s.root[1] += 0.12f;
    d = f.update(s, cfg);
    CHECK(f.resumed && !f.seeded && !f.paused && d.stepY == 0 && closeEnough(d.local[1], 0));
    CHECK(std::strcmp(f.event, "walk-state-0x2") == 0);
    // Both eye writes share the same eased target despite breathing and
    // pitch. No overshoot, permanent drift or double integration.
    float prior = 1.58f;
    for (int i = 0; i < hz/4; ++i) {
        step();
        s.point[1] = 1.52f + 0.04f*std::sin(25*s.dt*i);
        d = f.update(s, cfg);
        const float view = s.point[1] + d.local[1];
        CHECK(!f.resumed && !f.seeded && view <= prior+0.00001f && view >= 1.51999f);
        CHECK(prior - view <= 0.91f*s.dt);
        s.point[1] -= 0.026f;
        CHECK(closeEnough(s.point[1] + f.update(s, cfg).local[1], view));
        prior = view;
    }
    CHECK(closeEnough(prior, 1.52f));

    // At 72 Hz an interval with 20 denied writes could contain ten
    // consecutive misses. Exercise this worst case and the first gap over
    // budget at every rate. The true grouping is unknown in the old logs.
    const unsigned ticksInWindow = (GroundFilter::graceMs * hz) / 1000;
    if (hz == 72) { CHECK(ticksInWindow == 11); }
    for (unsigned i = 1; i < ticksInWindow; ++i) {
        step();
        f.interrupt(s, "walk-state-0x2", true);
        f.interrupt(s, "walk-state-0x2", true);
        CHECK(f.paused && f.last.player && f.output.local[1] == 0);
    }
    step(); s.point[1] = 1.49f; f.update(s, cfg);
    CHECK(f.resumed && !f.seeded && closeEnough(f.center[1], 1.52f));
    step(ticksInWindow + 1); f.update(s, cfg);
    CHECK(f.seeded && !f.resumed && std::strcmp(f.event, "tick-gap") == 0);
    // A blocked read cannot renew its own timeout, even with a frozen tick.
    for (unsigned i = 0; i < GroundFilter::graceMs; i += 10) {
        s.stampMs += 10;
        f.interrupt(s, "eye-read", true);
        CHECK(f.paused && f.last.player);
    }
    ++s.stampMs;
    f.interrupt(s, "eye-read", true);
    CHECK(!f.last.player && !f.paused && std::strcmp(f.event, "grace-expired") == 0);
    step(hz); f.update(s, cfg); CHECK(f.seeded);
    step(); f.interrupt(s, "crouch"); CHECK(!f.last.player);
    step(); f.update(s, cfg); CHECK(f.seeded);
    step(); f.interrupt(s, "spine-read", true); ++s.body;
    step(); f.update(s, cfg);
    CHECK(f.seeded && !f.resumed && std::strcmp(f.event, "walk-body-changed") == 0);
    step(); f.interrupt(s, "eye-read", true);
    step(); s.root[0] += 3; f.update(s, cfg);
    CHECK(f.seeded && std::strcmp(f.event, "position-jump") == 0);
    step(hz); f.update(s, cfg); CHECK(f.seeded && std::strcmp(f.event, "tick-gap") == 0);
    step(); ++s.player; f.interrupt(s, "position-read", true);
    CHECK(!f.paused && !f.last.player);
    cfg.lockAnimation = false;
    step(); f.update(s, cfg);
    step(); f.interrupt(s, "eye-read", true);
    CHECK(!f.last.player);
}

static void yaw()
{
    Settings cfg;
    YawHold s;
    auto step = [&](float h, float cam, float look, bool forced, bool freeWalk) {
        return s.update(1, h, cam, look, 1.0f/72, forced, freeWalk, cfg);
    };
    CHECK(step(178, 30, 30, false, true).offset == 0);
    auto r = step(-178, 94, 94, true, false);
    CHECK(closeEnough(r.offset, -60) && r.handback == 0);
    r = step(-176, 96, 96, false, false);
    CHECK(closeEnough(r.offset, -60) && r.handback == 0);
    r = step(-174, 98, 100, false, true);
    CHECK(closeEnough(98 + r.offset + r.handback, 38) && closeEnough(100 + r.handback, 38));
    r = step(-172, 40, 40, false, true);
    CHECK(r.offset == 0 && r.handback == 0);
    cfg.strength = 50;
    CHECK(closeEnough(step(-172, 70, 70, true, false).offset, -15));
    cfg.allowRotation = true;
    CHECK(step(-172, 80, 80, true, false).offset == 0 && s.owner == 0);
    cfg = {};
    step(0, 0, 0, false, true);
    CHECK(step(150, 60, 60, true, false).offset == 0);
    CHECK(s.update(2, 155, 0, 0, 0.011f, true, false, cfg).offset == 0);
    CHECK(s.update(2, 156, 80, 80, NAN, true, false, cfg).offset == 0);
}

int main()
{
    CHECK(tuning.directionDeg == 5);
    CHECK(tuning.standMs == 60 && tuning.walkMs == 60 && tuning.sprintMs == 60 && tuning.straightDeg == 15 && tuning.strafePct == 100);
    CHECK(tuning.strength == 100 && !tuning.allowRotation && tuning.stairs && !tuning.bob && !tuning.sway);
    stick();
    const int rates[] = { 60, 72, 80, 90, 120, 144 };
    for (const int hz : rates) { lateral(hz); ground(1.0f / hz); animation_lock(hz); continuity(hz); }
    yaw();
    std::puts("Build 09 camera lock, recovery, dual camera writes, 60-144 Hz, motion and yaw tests passed");
}
