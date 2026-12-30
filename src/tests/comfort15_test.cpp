// Camera reference lifetime and independent visual posture on the two native eye writes.
#include "ground_anchor.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <limits>

using namespace dlvr::physical;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL %d: %s\n",__LINE__,#x); std::exit(1); } } while (0)
static bool closeTo(float a, float b) { return std::fabs(a-b)<.00001f; }

struct Player {
    GroundAnchor g{};
    Sample s{};
    Settings cfg{};
    unsigned hz;
    bool airborne=false, tracked=true;
    float f=1.15f, up=0, duck=0;
    explicit Player(unsigned rate) : hz(rate)
    {
        s.player=11; s.vis=22; s.walk=33; s.body=44;
        s.dt=1.f/hz;
        s.spine[1]=1.45f;
        s.point[1]=1.62f;
        s.point[2]=.15f;
    }
    Delta step()
    {
        s.stampMs=1000ull*(++s.tick)/hz+300;
        auto write=[&] { return g.update(s,cfg,true,airborne,f,up,duck,nullptr,tracked); };
        auto a=write();
        const float weight=g.weight, fit=g.fitWeight(cfg,s,tracked), refine=g.refine;
        const bool reused=g.reused;
        auto b=write();
        for(int i=0;i<3;++i) { CHECK(closeTo(a.local[i],b.local[i])); }
        CHECK(g.weight==weight && g.fitWeight(cfg,s,tracked)==fit && g.refine==refine && g.reused==reused);
        return b;
    }
    void measure()
    {
        for(unsigned n=0;n<hz;++n) { step(); }
        CHECK(g.ready && g.weight==1 && !g.reused && !std::strcmp(g.source(),"measured"));
    }
    void respawn()
    {
        s.player++; s.vis++; s.walk++; s.body++;
        s.root[0]=900; s.root[1]=-30; s.root[2]=400;
        s.point[2]=.27f;
        s.moving=true; s.travel=Travel::Left;
    }
};

static void respawn(unsigned hz)
{
    Player p(hz);
    p.measure();
    p.g.pause("controller-group");
    p.respawn();
    auto a=p.step();
    CHECK(!p.g.active() && p.g.prior.valid && !a.local[2] && !a.stepY && !a.offsetX);
    CHECK(p.g.fitWeight(p.cfg,p.s,true)>0);
    // Keep moving long enough to exercise the full delay seen after a death.
    for(unsigned n=0;n<31*hz;++n) {
        p.s.root[0]+=.02f;
        p.s.point[2]=.23f+.04f*std::cos(n*.28f);
        auto d=p.step();
        CHECK(!p.g.ready && p.g.reused && !std::strcmp(p.g.source(),"reused"));
        CHECK(!p.g.samples && !d.stepY);
        if(n>hz/4) { CHECK(closeTo(d.local[2]+p.s.point[2],.15f)); }
    }
    auto off=p;
    off.cfg.reuseNeutral=false;
    CHECK(!off.step().local[2] && !off.g.active() && !off.g.prior.valid);
    CHECK(off.g.fitWeight(off.cfg,off.s,true)>0);
    auto lost=p;
    lost.tracked=false;
    CHECK(!lost.step().local[2] && !lost.g.active() && !lost.g.fitWeight(lost.cfg,lost.s,false));
    lost.tracked=true;
    CHECK(!lost.step().local[2]);
    CHECK(lost.step().local[2]<0 && lost.g.reused);
    auto held=p;
    held.g.pause("fixed-grip");
    CHECK(!held.g.active() && !held.g.weight && !held.g.motion.last.player);
    CHECK(!held.step().local[2]);
    CHECK(held.step().local[2]<0 && held.g.reused);
    p.s.moving=false; p.s.travel=Travel::Idle;
    p.s.point[2]=.21f;
    float previous=-.06f;
    bool refining=false;
    for(unsigned i=0;i<hz;++i) {
        auto d=p.step();
        CHECK(d.local[2]>=previous-.00001f && d.local[2]-previous<.011f);
        CHECK(p.g.fitWeight(p.cfg,p.s,true)==1); // fresh measurement cannot restart body fit
        previous=d.local[2];
        if(p.g.ready && p.g.refine<1) { refining=true; CHECK(!std::strcmp(p.g.source(),"refining")); }
    }
    CHECK(refining && p.g.ready && !p.g.reused && closeTo(previous,0));
    p.respawn();
    p.step(); p.step();
    CHECK(p.g.reused && closeTo(p.g.prior.point[2],.21f));
}

static void reject(unsigned hz)
{
    Player base(hz);
    base.measure();
    for(int reason=0;reason<11;++reason) {
        auto p=base;
        p.respawn();
        switch(reason) {
        case 0: p.cfg.reuseNeutral=false; break;
        case 1: p.tracked=false; break;
        case 2: p.f+=.1f; break;
        case 3: p.up+=10; break;
        case 4: p.duck=.01f; break;
        case 5: p.airborne=true; break;
        case 6: p.s.uncertainWalk=true; break;
        case 7: p.s.point[1]+=.21f; break;
        case 8: p.s.point[0]+=.45f; break;
        case 9: p.s.root[1]=std::numeric_limits<float>::quiet_NaN(); break;
        case 10: p.s.dt=.06f; break;
        }
        for(unsigned i=0;i<hz;++i) {
            auto d=p.step();
            CHECK(!d.local[0] && !d.local[1] && !d.local[2] && !p.g.weight && !p.g.reused);
            // An invalid pose cannot bind a new owner or invalidate the last good measurement.
            if (reason==9) { CHECK(!p.g.motion.last.player && p.g.player==base.s.player); }
            else { CHECK(!p.g.active()); }
            if(reason==1 || reason==5 || reason==6 || reason==9) {
                CHECK(!p.g.fitWeight(p.cfg,p.s,p.tracked));
            }
        }
    }
    auto p=base;
    p.respawn();
    p.step();
    p.s.tick+=2;
    CHECK(!p.step().local[2]); // the prior confirmation was too old
    ++p.s.walk; CHECK(!p.step().local[2]);
    p.s.uncertainWalk=true; CHECK(!p.step().local[2]);
    p.s.uncertainWalk=false; CHECK(!p.step().local[2]);
    CHECK(p.step().local[2]<0);
    p.cfg.earlyPosture=false;
    CHECK(p.step().local[2]<0 && !p.g.fitWeight(p.cfg,p.s,true));
}

static void firstLoad(unsigned hz)
{
    Player p(hz);
    p.s.moving=true;
    for(unsigned i=0;i<hz;++i) { p.step(); }
    CHECK(!p.g.active() && p.g.fitWeight(p.cfg,p.s,true)==1);
    p.cfg.earlyPosture=false;
    CHECK(!p.g.fitWeight(p.cfg,p.s,true));
    p.cfg.earlyPosture=true;
    p.s.moving=false;
    for(unsigned i=0;i<hz;++i) {
        p.step();
        CHECK(p.g.fitWeight(p.cfg,p.s,true)==1);
    }
    CHECK(p.g.ready);
}

static void parkour(unsigned hz,int ms)
{
    Player p(hz);
    p.cfg.parkourMs=ms;
    p.measure();
    p.s.point[0]=.1f;
    CHECK(closeTo(p.step().local[0],-.1f));
    for(bool air : {true,false}) {
        p.airborne=air;
        for(unsigned n=1;n<=hz/2;++n) {
            p.s.root[1]+=(air ? .03f : 0.f);
            const auto d=p.step();
            const float t=ms ? std::fmin(1.f,n*1000.f/(hz*ms)) : 1.f;
            const float expected=t*t*(3-2*t);
            CHECK(closeTo(p.g.weight,air ? 1-expected : expected));
            CHECK(closeTo(d.local[0],-.1f*p.g.weight));
            CHECK(!d.stepY && !d.offsetX && !d.offsetZ);
        }
    }
    p.airborne=true; p.step();
    const float partial=p.g.weight;
    p.airborne=false; p.step();
    CHECK(p.g.weight>=partial && closeTo(p.g.weight,1));
    p.g.pause("climbing");
    CHECK(!p.g.weight && !p.g.fitWeight(p.cfg,p.s,true));
}

int main()
{
    Settings cfg;
    CHECK(cfg.reuseNeutral && cfg.earlyPosture && cfg.correctionLog && !cfg.motionTrace && cfg.parkourMs==150);
    for (unsigned hz : {60u,72u,80u,90u,120u,144u}) {
        firstLoad(hz);
        respawn(hz);
        reject(hz);
        for(int ms : {0,1,50,100,150,300}) { parkour(hz,ms); }
    }
    std::puts("Build 15 respawn, early posture, calibration replacement, dual eye writes and parkour passed at 60-144 Hz.");
}
