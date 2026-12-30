// Build 17 visual jump transition, independent of the native movement and camera.
#include "jump17.h"
#include "ground_anchor.h"
#include <cstdio>
#include <cstdlib>
#include <limits>
using namespace dlvr;
#define CHECK(x) do { if (!(x)) { std::printf("Failed at %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

static void gates()
{
    for (int type : {-99,0,1,2,3,4,5,6,7,8,9,10,11}) {
        const bool loop = type == 3 || type == 4;
        CHECK(jump17::BlendAllowed(type,120,true,true,false) == loop);
        CHECK(!jump17::BlendAllowed(type,120,false,true,false)); // native pelvis
        CHECK(!jump17::BlendAllowed(type,0,true,true,false));
        CHECK(!jump17::BlendAllowed(type,120,true,false,false));
        CHECK(!jump17::BlendAllowed(type,120,true,true,true)); // fixed grab
    }
}

static void rates()
{
    for (unsigned hz : {60u,72u,90u,120u,144u}) {
        jump17::Continuity c;
        alignment::Contact now{1,2,3,4,0};
        const float dt = 1.f/hz;
        auto step = [&](bool air) {
            ++now.tick;
            return c.advance(now,1000*now.tick/hz,dt,120,false,{},air,120);
        };
        CHECK(!step(true)); // no first pose in midair
        for (unsigned i=0; i<hz; ++i) { step(false); }
        float prior = 1;
        for (unsigned i=1; i<=hz; ++i) {
            const float w = step(true);
            const float t = std::fmin(1.f,i*dt/.12f);
            CHECK(std::fabs(w-(1-t*t*(3-2*t)))<.00001f);
            CHECK(w<=prior);
            prior=w;
        }
        CHECK(prior==0);
        for (unsigned i=1; i<=hz; ++i) {
            const float w = step(false);
            CHECK(std::fabs(w-std::fmin(1.f,i*dt/.12f))<.00001f);
        }
        CHECK(step(true)<1);
        const float halfway=step(true);
        CHECK(std::fabs(step(false)-std::fmin(1.f,halfway+dt/.12f))<.00001f);
    }
}

static void ownership()
{
    for (int why=0; why<=13; ++why) {
        jump17::Continuity c;
        alignment::Contact now{1,2,3,4,10};
        CHECK(c.advance(now,100,.01f,0,false,{},false,120)==1);
        ++now.tick;
        alignment::Contact eye=now;
        eye.weight=.5f;
        float dt=.01f;
        unsigned ms=110;
        switch (why) {
        case 0: ++now.owner; break;
        case 1: ++now.vis; break;
        case 2: ++now.walk; break;
        case 3: ++now.body; break;
        case 4: ++now.tick; break;
        case 5: --now.tick; break;
        case 6: dt=0; break;
        case 7: dt=std::numeric_limits<float>::quiet_NaN(); break;
        case 8: ms=181; break;
        case 9: ++eye.owner; break;
        case 10: --eye.tick; break;
        case 11: eye.weight=0; break;
        case 12: eye.weight=1.1f; break;
        case 13: break; // slider off
        }
        CHECK(c.advance(now,ms,dt,120,why>=9 && why<=12,eye,true,why==13 ? 0 : 120)==0);
        CHECK(!c.body.last.valid());
    }
}

static void contact()
{
    jump17::Continuity c;
    alignment::Contact now{1,2,3,4,0};
    auto step = [&](bool air, bool uncertain, float weight) {
        ++now.tick;
        auto eye = now;
        eye.weight=weight;
        return c.advance(now,now.tick*10,.01f,100,uncertain,eye,air,120);
    };
    for (int i=0;i<4;++i) { step(false,false,1); }
    const float start=step(true,false,1);
    CHECK(.38f<start && start<.4f); // takeoff mid-recovery
    CHECK(step(true,true,.2f)==.2f);
    CHECK(step(true,false,1)==.2f); // clearing the walk bit cannot amplify the pose
    CHECK(std::fabs(step(false,false,1)-.3f)<.00001f);

    // Exercise the 150 ms live camera handoff alongside the visual fade.
    for (int i=0;i<12;++i) { step(false,false,1); }
    physical::GroundAnchor g;
    physical::Settings cfg;
    physical::Sample s{};
    s.player=g.player=now.owner; s.vis=g.vis=now.vis; s.walk=now.walk; s.body=now.body;
    s.dt=.01f; g.ready=true; g.phase=g.weight=1;
    float previous=1;
    for (int i=1;i<=18;++i) {
        s.tick=now.tick+1; s.stampMs=s.tick*10; s.uncertainWalk=true; s.root[1]+=.025f;
        g.update(s,cfg,false,true,0,0);
        const float gain=step(true,true,g.weight);
        CHECK(gain<=g.weight && gain<=previous);
        CHECK((gain>0)==(i<12));
        CHECK((g.weight>0)==(i<15));
        previous=gain;
    }
}
int main()
{
    gates(); rates(); ownership(); contact();
    std::puts("Jump 17 visual transitions passed");
}
