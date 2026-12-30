// Physical turning and camera checks with the live Build 09 math.
#include "comfort_motion.h"
#include "holster_logic.h"
#include <cstdio>
#include <cstdlib>
#include <initializer_list>

using namespace dlvr;
using namespace dlvr::physical;
#define CHECK(x) do { if (!(x)) { std::printf("Failed at %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)
constexpr float rad = 0.01745329252f;

static void heading()
{
    Settings cfg;
    CHECK(cfg.sharedHeading && cfg.armedHeading && cfg.downDeg == 65 && !cfg.motionTrace);
    for (const bool flip : {true,false}) {
        // Rotate about world Z by one degree while looking down. Include
        // crossing vertical, a turn across the seam and both yaw signs.
        for (const float deg : {-179.f,-91.f,0.f,124.f,179.f}) {
            for (const float pitch : {-92.f,-89.f,-85.f,-82.f,-70.f,-68.f,-65.f,-60.f,-55.f,-20.f,0.f}) {
                const float p = pitch*rad/2, r = rad/2;
                const float x = std::sin(p)*std::cos(r), y = std::sin(p)*std::sin(r);
                const float z = std::cos(p)*std::sin(r), w = std::cos(p)*std::cos(r);
                const float raw = holster::HeadYaw(x,y,z,w);
                const float a = std::cos(raw/2), b = std::sin(raw/2);
                const float stripped[] = {a*x-b*z, a*y-b*w, a*z+b*x, a*w+b*y};
                const float h = headfollow::Wrap180(deg + raw/rad)*(flip ? -1 : 1);
                const float body = BodyHeading(h,flip,stripped,cfg.downDeg);
                CHECK(BodyHeading(h,flip,stripped,0)==h);
                if (pitch <= -82) {
                    CHECK(std::fabs(headfollow::Wrap180(body - (flip ? -deg : deg))) < 0.01f);
                }
                if (pitch >= -cfg.downDeg) { CHECK(std::fabs(body-h)<0.001f); }
                if (pitch == -89) { CHECK(std::fabs(headfollow::Wrap180(body-h)) > 44.9f); }
                headfollow::GrabTurn grip{};
                headfollow::State s{};
                for (int i=0; i<100; ++i) {
                    const bool held = i>=1 && i<=12;
                    const float target = i ? body : 0;
                    auto st = grip.update(s, 1, target, 1.f/72, held, true);
                    if (held) { CHECK(st.addToFields==0); }
                    const float view = headfollow::Wrap180(st.addend + headfollow::Wrap180(h-target));
                    CHECK(std::fabs(headfollow::Wrap180(s.folded+view-h))<0.001f);
                }
                CHECK(std::fabs(headfollow::Wrap180(s.folded-body))<0.001f);
            }
        }
    }
}

static void holsters()
{
    Settings cfg;
    float y=0;
    CHECK(!SharedFacing(cfg,true,true,true,90,true,y));
    CHECK(!SharedFacing(cfg,true,false,false,90,true,y));
    cfg.sharedHeading=false;
    CHECK(!SharedFacing(cfg,false,false,true,90,true,y));
    CHECK(SharedFacing(cfg,true,false,true,90,true,y));
    CHECK(std::fabs(y+90*rad)<0.0001f);
    cfg.armedHeading=false;
    CHECK(!SharedFacing(cfg,true,false,true,90,true,y));
    cfg={};
    holster::Facing f{};
    headfollow::NeckHoldState body{};
    holster::Facing legacy{};
    for (int i=0;i<=72;++i) {
        const float t=i/72.f;
        const float aim=std::fmin(90.f,180*t);
        auto palm=[&](float d,float a) {
            const float phi=(aim+a)*rad;
            return holster::Vec3{-std::sin(phi)*d,-.34f,-std::cos(phi)*d};
        };
        holster::FacingStepV2(legacy,{},palm(.25f,29.f),palm(.38f,-23.f),true,true,aim*rad,0,false,false,true,t,1.f/72,true);
        headfollow::NeckHoldStep(body,1,aim,false,1.f/72,5,.060f);
        CHECK(SharedFacing(cfg,i>=5 && i<70,false,true,-body.yaw,true,y));
        holster::FollowApplied(f,y,t);
        CHECK(std::fabs(f.yaw/rad-body.yaw)<0.001f && !f.following);
    }
    CHECK(legacy.yaw==0 && std::fabs(f.yaw/rad-90)<0.001f);
    // At either hip, the centre must stay on the torso as the wrist
    // moves through the rest of a full circle. Verify legacy fallback too.
    for (const float side : {-1.f,1.f}) {
        const holster::Vec3 hip{side*.22f,-.6f,0};
        for (int deg=-180;deg<=180;deg+=5) {
            const auto palm=holster::ToWorldYaw(hip,f.yaw+rad*deg);
            const auto zone=holster::ZoneYaw(true,{},hip,palm,f.yaw);
            const auto old=holster::ZoneYaw(false,{},hip,palm,f.yaw);
            CHECK(zone==f.yaw);
            CHECK(std::fabs(holster::WrapPi(old-f.yaw-rad*deg))<.0001f);
            auto local=holster::LocalOffsetYaw({},zone,palm);
            if (deg==0) { CHECK(std::fabs(local.x-hip.x)<.0001f); }
            if (std::abs(deg)==180) { CHECK(std::fabs(local.x-hip.x)>.4f); }
        }
    }
}

static void anchor(int hz)
{
    Settings cfg;
    cfg.groundAnchor = false; cfg.eyeAnchor = true; // Exercise the opt-in Build 09 path.
    CHECK(cfg.eyeAnchor && cfg.gapMs==80 && cfg.forwardPct==100);
    Sample s{};
    s.player=1; s.vis=2; s.walk=3; s.body=4; s.dt=1.f/hz;
    s.moving=true; s.travel=Travel::Forward;
    GroundFilter f{};
    auto tick=[&]() { ++s.tick; s.stampMs=s.tick*1000ull/hz; s.root[2]+=2*s.dt; };
    const float neutral[3]={.03f,1.56f,-.06f};
    for (int i=0;i<hz*2;++i) {
        tick();
        s.uncertainWalk=i%15>0 && i%15<=3;
        for (int pass=0;pass<2;++pass) {
            const float wave=std::sin(i*.21f+pass);
            float yaw[9], expected[3], world[3];
            headfollow::FoldYawMat(13*wave,yaw);
            headfollow::Mat3MulVecHt(yaw,neutral,expected);
            float h[]={.04f*wave,-.17f*wave,.02f*wave};
            float face[]={0,.006f,.06f}, twist[]={.01f*wave,0,-.02f*wave}, base[3];
            for (int a=0;a<3;++a) {
                s.spine[a]=neutral[a]+.018f*wave;
                base[a]=expected[a]+h[a]-face[a]-twist[a]+.03f*wave;
            }
            EyeAnchorPoint(base,h,face,twist,yaw,s.point);
            const auto d=f.update(s,cfg);
            CHECK(f.bridging==s.uncertainWalk && !f.paused);
            headfollow::Mat3MulVecHt(yaw,d.local,world);
            for(int a=0;a<3;++a) {
                CHECK(std::fabs(base[a]+face[a]+twist[a]+world[a]-expected[a]-h[a])<.00001f);
            }
        }
    }
    s.uncertainWalk=false; tick(); f.update(s,cfg);
    s.uncertainWalk=true; tick();
    CHECK(f.canBridge(s,cfg));
    auto check=s;
    check.root[1]+=.03f; CHECK(!f.canBridge(check,cfg));
    check=s; ++check.body; CHECK(!f.canBridge(check,cfg));
    check=s; check.root[0]+=1; CHECK(!f.canBridge(check,cfg));
    check=s; check.stampMs+=180; CHECK(!f.canBridge(check,cfg));
    cfg.gapMs=0; CHECK(!f.canBridge(s,cfg));
    cfg.gapMs=80;
    for (int i=0; i<hz/4; ++i) { f.update(s,cfg); tick(); }
    CHECK(!f.bridging && !f.last.player);
    s.uncertainWalk=false; f.update(s,cfg); CHECK(f.seeded);
    cfg.eyeAnchor=false; tick(); f.update(s,cfg); CHECK(f.seeded && !f.direct);
}
int main()
{
    heading();
    holsters();
    for (int hz : {60,72,80,90,120,144}) { anchor(hz); }
    std::puts("Build 09 heading, weapons, grips, tracking and ground continuity passed");
}
