// Ground camera regression tests. Stand-in poses are in metres. Tests
// exercise both camera writes without depending on an engine or XR runtime.
#include "ground_anchor.h"
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <limits>

using namespace dlvr::physical;
namespace hf = dlvr::headfollow;
#define CHECK(x) do { if (!(x)) { std::printf("Failed at %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)
static bool nearValue(float a, float b) { return std::fabs(a-b)<0.00001f; }

struct Camera {
    Sample s{};
    Settings cfg{};
    GroundAnchor g{};
    float yaw[9]{};

    explicit Camera(unsigned hz)
    {
        s.player=1; s.vis=2; s.walk=3; s.body=4; s.dt=1.f/hz;
        s.point[1]=1.6f; s.spine[1]=1.45f;
        hf::FoldYawMat(0,yaw);
    }
    Delta write(float duck=0)
    {
        return g.update(s,cfg,true,false,0,0,duck,yaw);
    }
    Delta tick(float duck=0)
    {
        ++s.tick;
        s.stampMs=10000+static_cast<uint64_t>(s.tick*s.dt*1000.f);
        return write(duck);
    }
    void warm()
    {
        for (float t=0; t<0.5f; t+=s.dt) { tick(); }
        CHECK(g.ready && g.weight==1);
    }
};

static void torso(unsigned hz)
{
    Camera c(hz);
    c.warm();
    // A stationary walk transform, small head translation, a torso shift
    // outside the previous 25 cm sphere, with and without a hand twist.
    for (float gap : {0.f,40.f,-35.f}) {
        hf::FoldYawMat(gap,c.yaw);
        for (float x : {0.43f,0.37f,0.273f,-0.30f}) {
            const float head[]={0.051f, -0.124f+(x-0.43f)*0.003f, 0.012f};
            const float face[]={0,0.01f,0.08f};
            const float base[]={x+head[0],1.62f+head[1],0.07f+head[2]};
            for (int pass=0; pass<2; ++pass) {
                const float twist[]={pass ? -0.02f : 0.f,0,pass ? -0.011f : 0.f};
                EyeAnchorPoint(base,head,face,twist,c.yaw,c.s.point);
                auto d=pass ? c.write() : c.tick();
                float local[3];
                hf::Mat3MulVecHt(c.yaw,d.local,local);
                CHECK(c.g.weight==1 && !c.g.limited);
                for (int i=0; i<3; ++i) {
                    CHECK(nearValue(base[i]+face[i]+twist[i]+local[i], head[i]+(i==1 ? 1.6f : 0.f)));
                    CHECK(std::fabs(local[i])<GroundAnchor::worldLimit);
                }
            }
        }
    }
    // A large XZ error cannot leak height or vice versa. Safety bounds
    // still apply to an extreme but finite sample.
    hf::FoldYawMat(0,c.yaw);
    c.s.point[0]=0.60f; c.s.point[2]=0.45f; c.s.point[1]=1.20f;
    c.s.spine[0]=0.10f;
    auto d=c.tick();
    CHECK(c.g.limited && nearValue(std::hypot(d.local[0],d.local[2]),0.60f));
    CHECK(nearValue(d.local[1],0.25f));
    CHECK(std::hypot(d.local[1],0.60f)<GroundAnchor::worldLimit);
    c.s.point[0]=0.4f; c.s.point[2]=0;
    d=c.tick();
    CHECK(nearValue(d.local[0],-0.4f) && nearValue(d.local[1],0.25f));
    c.cfg.sway=50; c.cfg.bob=100;
    d=c.tick();
    CHECK(nearValue(d.local[0],-0.2f) && d.local[1]==0);
}

static void crouch(unsigned hz,int ms)
{
    Camera c(hz);
    CHECK(c.cfg.crouchMs==100);
    c.cfg.crouchMs=ms;
    for (unsigned i=0;i<hz;++i) { c.tick(0.014f); }
    CHECK(!c.g.ready && !c.g.samples);
    c.warm();
    c.s.point[0]=0.228f;
    c.s.point[1]=1.52f;
    auto d=c.tick();
    CHECK(nearValue(d.local[1],0.08f));
    // A tiny first duck must never release horizontal lock. Check an
    // intervening second write and immediately reverse the transition.
    c.s.point[1]-=0.0112f;
    d=c.write(0.014f);
    CHECK(c.g.crouch.active && c.g.ready && c.g.weight==1);
    CHECK(nearValue(d.local[0],-0.228f) && nearValue(d.local[1],ms ? 0.08f : 0.f));
    d=c.tick(0.05f);
    c.s.point[1]=1.52f;
    CHECK(nearValue(c.tick().local[1],ms ? d.local[1] : 0.08f));
    for (unsigned i=0;i<hz/2;++i) { c.tick(); }
    for (bool down : {true,false}) {
        float prior=down ? 0.08f : 0.f;
        for (unsigned i=0;i<=hz/3;++i) {
            if (i==2) { ++c.s.tick; } // one missed camera update in both directions
            const float duck=down ? std::fmin(1.f,0.014f+i*0.18f) : 0;
            c.s.point[0]=i%2 ? 0.36f : -0.29f;
            c.s.point[1]=1.52f-0.8f*duck;
            d=c.tick(duck);
            const float progress=c.g.crouch.progress;
            const auto second=c.write(duck);
            CHECK(nearValue(progress,c.g.crouch.progress) && nearValue(d.local[1],second.local[1]));
            CHECK(c.g.ready && c.g.weight==1 && !c.g.limited);
            CHECK(nearValue(c.s.point[0]+d.local[0],0));
            CHECK(d.local[1]>=-0.00001f && d.local[1]<=0.08001f);
            CHECK(down ? d.local[1]<=prior+0.00001f : d.local[1]>=prior-0.00001f);
            if (i==0 && ms) { CHECK(nearValue(d.local[1],prior)); }
            if (i==2 && ms) { CHECK(d.local[1]>0 && d.local[1]<0.08f); }
            if (i*c.s.dt*1000.f>=ms) { CHECK(nearValue(d.local[1],down ? 0.f : 0.08f)); }
            prior=d.local[1];
        }
    }
    c.tick(0.014f);
    c.g.pause("fixed-grip");
    CHECK(!c.g.crouch.active && !c.g.crouch.last && !c.g.weight && !c.g.motion.last.player);
    CHECK(c.tick(1.f).local[1]==0);
    ++c.s.player;
    c.tick(1.f);
    CHECK(!c.g.ready && !c.g.samples);
}

static void guards()
{
    for (float duck : {-1.f,1.001f,std::numeric_limits<float>::quiet_NaN()}) {
        Camera c(72); c.warm(); c.s.point[0]=0.22f;
        CHECK(c.tick(duck).local[0]==0 && !c.g.motion.last.player);
    }
    Camera c(72); c.warm();
    hf::FoldYawMat(40.f,c.yaw);
    c.s.spine[0]=0.4f; c.s.spine[2]=-0.3f;
    c.s.point[0]=0.f; c.s.point[2]=0.35f;
    CHECK(nearValue(c.tick().local[2],-0.35f)); // both inputs checked in the same frame
    c.s.point[0]=2;
    CHECK(!c.tick(1).local[0] && !c.g.motion.last.player);
}

int main()
{
    for (unsigned hz : {60u,72u,80u,90u,120u,144u}) {
        torso(hz);
        for (int ms : {0,100,250}) { crouch(hz,ms); }
    }
    guards();
    std::puts("Build 11 ground, torso turns, crouch transitions and guards passed at 60-144 Hz");
}
