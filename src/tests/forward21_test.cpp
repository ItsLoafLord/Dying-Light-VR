#include "forward21.h"
#include "ground_anchor.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <limits>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d failed %s\n", __LINE__, #x); std::exit(1); } } while (0)
using namespace dlvr;

static bool nearEnough(float a, float b) { return std::fabs(a-b) < 0.000001f; }

static void checkHeading(float degrees, float x, float z)
{
    const forward21::Heading h{7,1,degrees};
    float eye[3]{}, hands[3]{};
    CHECK(h.apply(7,1,15,true,eye,hands)==15);
    CHECK(nearEnough(eye[0],x) && eye[1]==0 && nearEnough(eye[2],z));
    CHECK(std::memcmp(eye,hands,sizeof eye)==0);
}

// The camera and controller offsets have different inputs (neck arc vs
// arm anchor). A held weapon's target relative to the eye must not drift.
static void checkRig(int hz)
{
    physical::Settings cfg{};
    physical::GroundAnchor ground;
    physical::Sample s{};
    s.player=10; s.vis=11; s.walk=12; s.body=13;
    s.dt=1.f/hz;
    s.point[1]=s.spine[1]=1.6f;
    for (int frame=0; frame<4*hz; ++frame) {
        s.tick=static_cast<unsigned>(frame+1);
        s.stampMs=1000+s.tick*1000/hz;
        const float t=frame*s.dt;
        const float angle=360.f*t;
        const forward21::Heading look{s.player,s.tick,angle};
        const bool moving=t>1.f;
        const bool jump=t>=2.f && t<2.25f;
        s.uncertainWalk=jump;
        s.moving=moving;
        s.root[0]=moving ? (t-1.f)*3.f : 0;
        const float duck=t>=2.6f && t<=3.4f ? 0.7f : 0.f;
        for (int write=0; write<2; ++write) {
            s.point[0]=moving ? .06f*std::cos(15*t)+.012f*write : 0;
            s.point[1]=1.6f-duck*.66f;
            const auto delta=ground.update(s,cfg,!moving,jump,1.15f,0.f,duck);
            if (moving) { CHECK(ground.ready); }
            const float fitEye[3]={s.point[0]+delta.local[0],s.point[1]+delta.local[1],.3f};
            float eye[3]={fitEye[0],fitEye[1],fitEye[2]};
            float hands[3]={fitEye[0]+.02f,fitEye[1]-.05f,fitEye[2]-.04f};
            const float gun[3]={.35f,-.21f,.14f};
            const float before[3]={hands[0]+gun[0]-eye[0],hands[1]+gun[1]-eye[1],hands[2]+gun[2]-eye[2]};
            const int mm=t>3.6f ? 0 : cfg.eyeForwardMm;
            CHECK(look.apply(s.player,s.tick,mm,true,eye,hands)==mm);
            const float dx=eye[0]-fitEye[0], dz=eye[2]-fitEye[2];
            CHECK(nearEnough(std::hypot(dx,dz),mm*.001f));
            CHECK(eye[1]==fitEye[1]);
            for (int i=0;i<3;++i) { CHECK(nearEnough(hands[i]+gun[i]-eye[i],before[i])); }
            if (moving) { CHECK(nearEnough(ground.neutral[0],0)); }
        }
    }
}

int main()
{
    CHECK(physical::Settings{}.eyeForwardMm==15);
    checkHeading(0,.015f,0);
    checkHeading(90,0,.015f);
    checkHeading(-90,0,-.015f);
    checkHeading(180,-.015f,0);
    checkHeading(-540,-.015f,0);
    checkHeading(3600+90,0,.015f);
    for (int hz : {60,72,80,90,120,144}) { checkRig(hz); }
    const forward21::Heading h{7,12,0};
    float eye[3]={1,2,3}, hands[3]={4,5,6};
    const float before[3]={1,2,3}, other[3]={4,5,6};
    CHECK(!h.apply(7,12,0,true,eye,hands));
    CHECK(!h.apply(7,12,-3,true,eye,hands));
    CHECK(!h.apply(7,12,15,false,eye,hands)); // blocked view or fixed grip
    CHECK(!h.apply(8,12,15,true,eye,hands));  // ownership changed
    CHECK(!h.apply(7,13,15,true,eye,hands));  // stale heading
    CHECK(!forward21::Heading{}.apply(0,0,15,true,eye,hands));
    const forward21::Heading bad{7,12,std::numeric_limits<float>::quiet_NaN()};
    CHECK(!bad.apply(7,12,15,true,eye,hands));
    CHECK(!std::memcmp(eye,before,sizeof eye) && !std::memcmp(hands,other,sizeof hands));
    hands[1]=std::numeric_limits<float>::infinity();
    CHECK(!h.apply(7,12,15,true,eye,hands) && !std::memcmp(eye,before,sizeof eye));
    hands[1]=other[1];
    CHECK(h.apply(7,12,500,true,eye,hands)==40);
    CHECK(nearEnough(eye[0],1.04f) && nearEnough(hands[0],4.04f));
    std::puts("Forward clearance, dual writes, held weapon alignment and tracking guards passed.");
}
