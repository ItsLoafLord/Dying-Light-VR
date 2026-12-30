// Synthetic first-person rig. No headset, game or Windows runtime required.
#include "torso_pose.h"
#include <cstdio>
#include <cstdlib>

using namespace dlvr;
namespace ba = dlvr::alignment;
using ba::rad;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr,"line %d failed %s\n",__LINE__,#c); std::exit(1); } } while (0)
static bool nearTo(float a, float b) { return std::fabs(a-b)<.0001f; }

struct Offset { float side, back; };

// Project on the requested heading, independent of the actual solved basis.
static Offset measure(const float* joint, const float* anchor, float yaw)
{
    const float x=joint[3]-anchor[0], z=joint[11]-anchor[2];
    return {x*std::sin(yaw)+z*std::cos(yaw),x*std::cos(yaw)-z*std::sin(yaw)};
}

struct Rig {
    float pivot[3]{};
    ba::Posture p{};
    ba::Sample s{};
    torso::Aim aim{};

    Rig(float yaw, float turn, Offset hip, Offset chest, unsigned tick=1)
    {
        // The game, camera and animated joints travel together. The tracked
        // eye is deliberately offset from the walk origin on both axes.
        pivot[0]=12.f+.004f*tick;
        pivot[1]=3.f;
        pivot[2]=-21.f-.002f*tick;
        aim={yaw-turn,yaw,yaw,false};
        const float a=std::sin(yaw), b=std::cos(yaw);
        auto place=[&](float* m, float height, Offset offset) {
            const float u=std::sin(aim.body), v=std::cos(aim.body);
            const float joint[]={0,u,v,pivot[0]+a*offset.side+b*offset.back,
                                 1,0,0,pivot[1]+height,
                                 0,v,-u,pivot[2]+b*offset.side-a*offset.back};
            std::memcpy(m,joint,sizeof joint);
        };
        place(s.root,.9f,{});
        chest.side+=.011f;
        chest.back+=.07f;
        for (int i=ba::Hips;i<=ba::Chest;++i) {
            const float t=float(i)/ba::Chest;
            place(s.world[i],.9f+.11f*i,{hip.side+t*(chest.side-hip.side),hip.back+t*(chest.back-hip.back)});
        }
        place(s.top,1.54f,chest);
        for (int i=ba::Neck;i<ba::Count;++i) {
            place(s.world[i],1.65f+.02f*(i-ba::Eye),{.011f,-.11f});
        }
        for (int i=0;i<3;++i) { p.eye[i]=s.world[ba::Eye][4*i+3]; }
        p.contact={1,2,3,4,tick,1};
        p.centerPct=100;
        p.clearanceCm=18;
    }

    // Rebuild the game hierarchy from the exact locals that would be
    // committed. Check link lengths and the view anchors after propagation.
    void verify(const ba::Result& out) const
    {
        float world[12], link[12];
        coopik::WorldFromLocal(s.root,out.local.m[ba::Hips],world);
        CHECK(ba::ClosePose(world,out.hips));
        for (int i=ba::Spine;i<=ba::Chest;++i) {
            CHECK(coopik::LocalFromWorld(s.world[i-1],s.world[i],link));
            const float* used=(!out.shared && i>=ba::Lower && i<=ba::Upper) ? link : out.local.m[i];
            CHECK(nearTo(std::hypot(link[3],link[7],link[11]),std::hypot(used[3],used[7],used[11])));
            coopik::WorldFromLocal(world,used,world);
        }
        CHECK(ba::ClosePose(world,out.chest));
        CHECK(nearTo(torso::wrap(std::atan2(world[1],world[9])-aim.target),0));
        CHECK(coopik::LocalFromWorld(s.world[ba::Chest],s.top,link));
        coopik::WorldFromLocal(world,link,world);
        CHECK(ba::ClosePose(world,out.top));
        for (int i=ba::Neck;i<ba::Count;++i) {
            float child[12];
            coopik::WorldFromLocal(world,out.local.m[i],child);
            CHECK(ba::ClosePose(child,s.world[i]));
        }
    }
};

static void travel()
{
    physical::Settings cfg;
    CHECK(cfg.bodyPositionLock && cfg.bodySidePct==100 && cfg.bodyDepthPct==100);
    CHECK(cfg.bodyDistanceCm==18 && cfg.bodyReturnMs==120);
    const Offset shifts[]={{.04f,0},{-.04f,0},{0,.04f},{0,-.04f},{.04f,-.04f},{-.04f,.04f}};
    for (float yaw : {-179.f,-90.f,0.f,57.f,179.f}) {
        for (float turn : {0.f,20.f,-55.f}) {
            unsigned tick=0;
            ba::ChestFilter filter;
            for (auto offset : shifts) {
                // A full second each of walking, chest-only drift after stick
                // release and neutral. A low-pass filter alone fails here.
                for (int frame=0;frame<216;++frame) {
                    Rig r(yaw*rad,turn*rad,frame<72 ? offset : Offset{},frame<144 ? offset : Offset{},++tick);
                    r.p.down=frame<36 ? 0.f : 1.f;
                    ba::Result out;
                    torso::Pose pose;
                    const bool changed=torso::Prepare(r.s,r.pivot,r.aim,cfg,1,r.p,r.p.contact,out,pose,&filter,1.f/72);
                    CHECK(changed || out.aligned);
                    CHECK(out.positionLocked && !out.positionLimited);
                    if (changed) { r.verify(out); }
                    const auto hip=measure(changed ? out.hips : r.s.world[ba::Hips],r.pivot,r.aim.head);
                    const auto chest=measure(changed ? out.chest : r.s.world[ba::Chest],r.p.eye,r.aim.head);
                    CHECK(nearTo(hip.side,0) && nearTo(hip.back,0));
                    CHECK(nearTo(chest.side,0) && nearTo(chest.back,.18f));
                }
            }
        }
    }
}

static void controls()
{
    physical::Settings cfg;
    const Offset drift{.04f,-.04f};
    Rig r(.7f,10*rad,drift,drift);
    auto live=r.p.contact;
    auto solve=[&](float side, float depth, float gain=1) {
        ba::Result out;
        torso::Pose pose;
        CHECK(torso::Prepare(r.s,r.pivot,r.aim,cfg,1,r.p,live,out,pose,nullptr,1.f/72,gain));
        r.verify(out);
        const auto hip=measure(out.hips,r.pivot,r.aim.head);
        const auto chest=measure(out.chest,r.p.eye,r.aim.head);
        CHECK(nearTo(hip.side,drift.side*(1-side)) && nearTo(hip.back,drift.back*(1-depth)));
        CHECK(nearTo(chest.side,drift.side*(1-side)));
        CHECK(nearTo(chest.back,.14f+depth*(.01f*cfg.bodyDistanceCm-.14f)));
    };
    cfg.bodyPositionLock=false;
    solve(0,0);
    cfg.bodyPositionLock=true;
    for (bool* flag : {&cfg.vrTorso,&cfg.groundAnchor,&cfg.lockAnimation,&cfg.eyeAnchor}) {
        *flag=!*flag;
        solve(0,0);
        *flag=!*flag;
    }
    for (int side : {0,25,100}) {
        for (int depth : {0,75,100}) {
            cfg.bodySidePct=side;
            cfg.bodyDepthPct=depth;
            solve(side*.01f,depth*.01f);
        }
    }
    solve(0,0,0);
    solve(.5f,.5f,.5f);
    ++live.tick;
    solve(0,0);
    live=r.p.contact;
    ++live.owner;
    solve(0,0);
    live=r.p.contact;
    r.aim.fixed=true;
    cfg.torsoGrabLock=false;
    solve(0,0);
    r.aim.fixed=false;
    r.p.down=1;
    for (int distance : {0,10,18,25}) {
        cfg.bodyDistanceCm=distance;
        solve(1,1);
    }
    // Turning the old fit controls down to zero must not disable the lock.
    cfg.bodyDistanceCm=18;
    r.p.clearanceCm=cfg.chestClearanceCm=0;
    r.p.centerPct=cfg.hipCenterPct=0;
    solve(1,1);
}

static void limits()
{
    physical::Settings cfg;
    ba::ChestFilter filter;
    ba::Result out;
    torso::Pose pose;
    unsigned tick=0;
    auto solve=[&](Offset hip, Offset chest) {
        Rig r(-.8f,0,hip,chest,++tick);
        const bool changed=torso::Prepare(r.s,r.pivot,r.aim,cfg,1,r.p,r.p.contact,out,pose,&filter,1.f/72);
        CHECK(changed || out.aligned);
        if (changed) { r.verify(out); }
        return r;
    };
    for (float sign : {-1.f,1.f}) {
        const Offset extreme{.24f*sign,.18f*sign};
        const auto translated=solve(extreme,extreme);
        CHECK(out.positionLocked && out.positionLimited);
        CHECK(nearTo(std::hypot(out.centerX,out.centerZ),.18f));
        const auto hip=measure(out.hips,translated.pivot,translated.aim.head);
        CHECK(nearTo(std::hypot(hip.side,hip.back),.12f));
        solve({},{.36f*sign,0});
        CHECK(out.positionLocked && out.positionLimited && nearTo(out.bend,25*rad));
        const auto recovered=solve({},{.04f*sign,0});
        CHECK(out.positionLocked && !out.positionLimited);
        const auto chest=measure(out.chest,recovered.p.eye,recovered.aim.head);
        CHECK(nearTo(chest.side,0) && nearTo(chest.back,.18f));
        cfg.bodyPositionLock=false;
        solve(extreme,extreme);
        CHECK(out.aligned && !out.positionLocked && !out.positionLimited);
        cfg.bodyPositionLock=true;
    }
}

static void neckCompensation()
{
    physical::Settings cfg;
    for (float heading : {-90.f,0.f,90.f,180.f}) {
        for (float sign : {-1.f,1.f}) {
            Rig r(.42f,0,{.04f*sign,0},{.04f*sign,0});
            r.p.bodyYaw=heading*rad;
            r.p.neckX=.008f;
            r.p.neckZ=-.084f;
            ba::Result out;
            torso::Pose pose;
            CHECK(torso::Prepare(r.s,r.pivot,r.aim,cfg,1,r.p,r.p.contact,out,pose));
            r.verify(out);
            const auto hip=measure(out.hips,r.pivot,r.aim.head);
            const auto chest=measure(out.chest,r.p.eye,r.aim.head);
            const float a=std::sin(r.p.bodyYaw), b=std::cos(r.p.bodyYaw);
            CHECK(nearTo(hip.side,r.p.neckX*b-r.p.neckZ*a));
            CHECK(nearTo(hip.back,-r.p.neckX*a-r.p.neckZ*b));
            CHECK(nearTo(chest.side,0) && nearTo(chest.back,.18f));
        }
    }
}

int main()
{
    travel();
    controls();
    limits();
    neckCompensation();
    std::puts("Build 18 body centering, direction reversals, holds, view anchors and live settings passed.");
}
