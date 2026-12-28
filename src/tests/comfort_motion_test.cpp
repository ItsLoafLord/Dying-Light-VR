#include "comfort_motion.h"
#include <cstdio>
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
        if (std::abs(degrees) <= 8) { CHECK(closeEnough(u, 0) && closeEnough(v, 0.8f)); }
        if (std::abs(degrees) >= 40) { CHECK(closeEnough(x, u) && closeEnough(y, v)); }
        if (std::abs(degrees) > 8 && std::abs(degrees) < 40) { CHECK(u*x > 0 && std::fabs(u) < std::fabs(x)); }
    }
    float x = 0.01f, y = 0.12f;
    Straighten(x, y, 8);
    CHECK(x == 0.01f && y == 0.12f);
}

static void ground(float dt)
{
    Settings cfg;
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
    CHECK(tuning.walkMs == 80 && tuning.sprintMs == 60 && tuning.straightDeg == 8);
    CHECK(tuning.strength == 100 && !tuning.allowRotation && tuning.stairs && !tuning.bob && !tuning.sway);
    stick();
    const int rates[] = { 60, 72, 80, 90, 120, 144 };
    for (const int hz : rates) { ground(1.0f / hz); }
    yaw();
    std::puts("Build 02 comfort motion tests passed");
}
