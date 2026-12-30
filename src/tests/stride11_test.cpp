// Horizontal travel per displayed update can fluctuate at fixed walking
// speed because game ticks are quantized to whole milliseconds.
#include "comfort_motion.h"
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <limits>

using namespace dlvr::physical;
#define CHECK(x) do { if (!(x)) { std::printf("Failed at %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

static bool nearValue(float a, float b) { return std::fabs(a-b)<0.000005f; }
static bool clear(Delta d) { return !d.offsetX && !d.offsetZ; }

struct Run {
    Settings cfg{};
    Sample s{};
    GroundFilter f{};

    explicit Run(Travel dir=Travel::Forward)
    {
        s.player=1; s.vis=2; s.walk=3; s.body=4;
        s.travel=dir; s.moving=true; s.dt=0.014f;
        f.update(s,cfg);
    }
    Delta step(float dx, float dz=0, float dt=0.014f)
    {
        ++s.tick;
        s.stampMs+=14;
        s.dt=dt;
        s.root[0]+=dx;
        s.root[2]+=dz;
        const auto first=f.update(s,cfg);
        const auto next=f.update(s,cfg);
        CHECK(first.offsetX==next.offsetX && first.offsetZ==next.offsetZ);
        CHECK(!first.local[0] && !first.local[1] && !first.local[2] && !first.stepY);
        CHECK(!f.last.player || (f.last.root[0]==s.root[0] && f.last.root[2]==s.root[2]));
        CHECK(std::hypot(first.offsetX,first.offsetZ)<=0.006001f);
        return first;
    }
    void prime()
    {
        for (unsigned i=0;i<4;++i) { CHECK(clear(step(0.084f))); }
    }
};

static void response()
{
    Run r;
    r.prime();
    const Delta shortStep=r.step(0.078f,0,0.013f);
    CHECK(nearValue(shortStep.offsetX,0.00330f));
    const Delta longStep=r.step(0.090f,0,0.015f);
    CHECK(nearValue(longStep.offsetX,0.5f*0.00330f+0.55f*(0.0825f-0.090f)));
    for (unsigned i=0;i<24;++i) { r.step(0.084f); }
    CHECK(nearValue(r.f.output.offsetX,0));
    CHECK(nearValue(r.s.root[0],30*0.084f));

    // Constant displacement needs no correction even if dt varies.
    Run even;
    for (unsigned i=0;i<72;++i) {
        CHECK(nearValue(even.step(0.084f,0,i%2 ? 0.015f : 0.013f).offsetX,0));
    }
    for (int pct : {0,25,50,100}) {
        Run cap;
        cap.cfg.forwardPct=pct;
        cap.prime();
        CHECK(nearValue(cap.step(0.096f).offsetX,-0.006f*Percent(pct)));
    }
}

static void cadence()
{
    // Repeated 72 Hz corridor pattern, including +/-2 ms excursions.
    const unsigned durations[]={13,15,14,14,13,14,15,13,14,13,14,14,14,14,14,13,15,13,14,15,13,14,14,14,14,13,14,16,12,14};
    for (auto dir : {Travel::Forward,Travel::Left,Travel::Right,Travel::Reverse}) {
        Run r(dir);
        if (dir==Travel::Forward) { r.cfg.strafePct=0; } else { r.cfg.forwardPct=0; }
        const float x=dir==Travel::Left || dir==Travel::Reverse ? -0.6f : 0.6f;
        const float z=dir==Travel::Reverse || dir==Travel::Right ? -0.8f : 0.8f;
        float previous=0, previousStep=0, previousOffset=0, raw=0, filtered=0;
        for (int pass=0;pass<4;++pass) {
            for (auto ms : durations) {
                const float dt=ms*0.001f, length=6*dt;
                const auto d=r.step(x*length,z*length,dt);
                CHECK(nearValue(x*d.offsetZ-z*d.offsetX,0));
                const float offset=x*d.offsetX+z*d.offsetZ;
                const float travel=length+offset-previousOffset;
                if (pass) {
                    raw+=std::fabs(length-previous);
                    filtered+=std::fabs(travel-previousStep);
                }
                previous=length;
                previousStep=travel;
                previousOffset=offset;
            }
        }
        CHECK(filtered<0.45f*raw);
    }
}

static void reset()
{
    Run active;
    active.prime();
    CHECK(!clear(active.step(0.078f)));
    for (int mode=0;mode<12;++mode) {
        Run r=active;
        switch (mode) {
        case 0: r.s.moving=false; break;
        case 1: r.s.travel=Travel::Idle; break;
        case 2: r.s.travel=Travel::Reverse; break;
        case 3: r.s.tick+=2; break;
        case 4: r.s.walk++; break;
        case 5: r.s.player++; break;
        case 6: r.cfg.forwardPct=0; break;
        case 7: r.cfg.strength=0; break;
        case 8: r.cfg.lockAnimation=false; break;
        case 9: r.f.interrupt(r.s,"read",true); break;
        case 10: r.f.interrupt(r.s,"climb"); break;
        case 11: r.s.vis++; break;
        }
        CHECK(clear(r.step(0.090f)));
        r.cfg={}; r.s.travel=Travel::Forward; r.s.moving=true;
        CHECK(clear(r.step(0.078f)));
    }
    // A reversal, sharp turn, wall stop, major change of speed, teleport
    // or long update immediately drops the correction, even with stick held.
    for (float dx : {-0.08f,0.0f,0.004f,0.041f,0.125f,2.f}) {
        Run r=active;
        CHECK(clear(r.step(dx)));
        CHECK(clear(r.step(0.078f)));
    }
    Run r=active;
    CHECK(clear(r.step(0.048f,0.064f)));
    CHECK(clear(r.step(0.078f,0,0.050f)));
    // Reject a smooth acceleration or deceleration after three steps.
    for (float sign : {-1.f,1.f}) {
        Run ramp;
        ramp.prime();
        ramp.step(0.084f+sign*0.002f);
        ramp.step(0.084f+sign*0.004f);
        CHECK(clear(ramp.step(0.084f+sign*0.006f)));
    }
    active.s.root[2]=std::numeric_limits<float>::quiet_NaN();
    CHECK(clear(active.f.update(active.s,active.cfg)));
    CHECK(!active.f.strideCount);
}

int main()
{
    response();
    cadence();
    reset();
    std::puts("Build 11 travel cadence, steering, caps, controls and resets passed");
}
