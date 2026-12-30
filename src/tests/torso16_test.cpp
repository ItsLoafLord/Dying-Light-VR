// Synthetic local FPP rig and recorded turn conventions. No game or HMD required.
#include "torso_pose.h"
#include <cstdio>
#include <cstdlib>
#include <limits>
using namespace dlvr;
namespace ba = dlvr::alignment;
using ba::rad;
#define CHECK(x) do { if (!(x)) { std::printf("Failed at %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

static const float origin[] = {18, 2, -29};
static void axes(float* m, float yaw, float height)
{
    const float s=std::sin(yaw), c=std::cos(yaw);
    const float a[] = {0,s,c,origin[0], 1,0,0,origin[1]+height, 0,c,-s,origin[2]};
    std::memcpy(m,a,sizeof a);
}
static ba::Sample rig(float hip, float chest, float tilt=0)
{
    ba::Sample p{};
    axes(p.root,hip,.9f);
    axes(p.world[ba::Hips],hip,.9f);
    axes(p.world[ba::Spine],hip,1.01f);
    axes(p.world[ba::Lower],hip,1.10f);
    axes(p.world[ba::Middle],hip,1.18f);
    axes(p.world[ba::Upper],hip,1.27f);
    auto& m = p.world[ba::Chest];
    axes(m,chest,1.43f);
    float q[4];
    coopik::QAxis(0,tilt,q);
    ba::Swing(m,m,q);
    const float link[] = {1,0,0,.09f, 0,1,0,0, 0,0,1,0};
    coopik::WorldFromLocal(m,link,p.top);
    for (int i=ba::Neck; i<ba::Count; ++i) { axes(p.world[i],-.1f*i,1.44f+.03f*i); }
    return p;
}
static void nearAngle(float a, float b)
{
    CHECK(std::fabs(torso::wrap(a-b)) < .00005f);
}
static float angle(const float* m) { return std::atan2(m[1],m[9]); }
static void chain(const ba::Sample& p, const ba::Result& out)
{
    float mid[12], upper[12], hips[12], spine[12], parent[12], chest[12], top[12], child[12];
    CHECK(coopik::LocalFromWorld(p.world[ba::Spine],p.world[ba::Upper],mid));
    CHECK(coopik::LocalFromWorld(p.world[ba::Chest],p.top,upper));
    rootyaw::ComposeRT(p.root,out.local.m[ba::Hips],hips);
    rootyaw::ComposeRT(hips,out.local.m[ba::Spine],spine);
    if (out.shared) {
        std::memcpy(parent,spine,sizeof parent);
        for (int i=ba::Lower; i<=ba::Upper; ++i) {
            coopik::WorldFromLocal(parent,out.local.m[i],parent);
        }
    } else {
        rootyaw::ComposeRT(spine,mid,parent);
    }
    rootyaw::ComposeRT(parent,out.local.m[ba::Chest],chest);
    rootyaw::ComposeRT(chest,upper,top);
    CHECK(ba::ClosePose(hips,out.hips) && ba::ClosePose(chest,out.chest) && ba::ClosePose(top,out.top));
    for (int i=ba::Neck; i<ba::Count; ++i) {
        rootyaw::ComposeRT(top,out.local.m[i],child);
        CHECK(ba::ClosePose(child,p.world[i]));
    }
}
static void turns()
{
    physical::Settings cfg;
    CHECK(cfg.vrTorso && cfg.torsoUpright && cfg.torsoGrabLock && cfg.torsoTwistDeg==35);
    CHECK(cfg.torsoFollowPct==100 && !cfg.torsoDeadzoneDeg && !cfg.torsoSmoothingMs);
    for (unsigned hz : {60,72,80,90,120,144}) {
        torso::Frame f;
        torso::Filter filter;
        ba::Contact live{1,2,3,4,0,1};
        float body=0;
        for (unsigned i=0; i<3*hz; ++i) {
            const float old=body;
            const float head=headfollow::Wrap180(192.f*i/hz);
            body=headfollow::Wrap180(head-5*std::sin(.07f*i));
            f.publish(1,++live.tick,1000*i/hz,head,body,false);
            const auto aim=filter.step(f,cfg,(73-old)*rad,live,1.f/hz);
            nearAngle(aim.head,(73-head)*rad);
            nearAngle(aim.body,(73-body)*rad);
            const auto p=rig(aim.body,aim.body+12*rad,.24f);
            ba::Result out;
            torso::Pose solved;
            CHECK(torso::Prepare(p,origin,aim,cfg,1,{},live,out,solved));
            nearAngle(angle(out.chest),aim.head);
            nearAngle(angle(out.top),aim.head);
            nearAngle(solved.armDelta,(body-head)*rad);
            CHECK(out.chest[4]>.999f);
            CHECK(ba::ClosePose(out.hips,p.world[ba::Hips]));
            chain(p,out);
        }
    }
}
static void settings()
{
    torso::Frame f;
    torso::Filter filter;
    physical::Settings cfg;
    ba::Contact live{1,2,3,4,0,1};
    auto sample=[&](float head){
        ++live.tick; f.publish(1,live.tick,10*live.tick,head,0,false);
        return filter.step(f,cfg,0,live,.01f).target;
    };
    cfg.torsoDeadzoneDeg=5;
    nearAngle(sample(4),0);
    nearAngle(sample(15),-10*rad);
    cfg.torsoFollowPct=50;
    nearAngle(sample(-15),5*rad);
    cfg.torsoFollowPct=0;
    nearAngle(sample(20),0);
    cfg.torsoDeadzoneDeg=0;
    cfg.torsoFollowPct=100;
    cfg.torsoSmoothingMs=100;
    for (int i=1;i<=10;++i) { nearAngle(sample(-30),30*rad*(1-std::exp(-i*.1f))); }
    ++live.vis;
    nearAngle(sample(-30),30*rad);
    CHECK(f.fresh(1,live.tick,f.stamp+80) && !f.fresh(1,live.tick,f.stamp+101));
    f.publish(1,live.tick+1,200,115,100,false); // recenter
    CHECK(f.previousDeg==100);
    f.publish(2,live.tick+2,210,130,110,false);
    CHECK(f.previousDeg==110 && !f.fresh(1,live.tick+2,210));
    f.publish(2,live.tick+3,220,std::numeric_limits<float>::quiet_NaN(),0,false);
    CHECK(!f.owner);
}
static void limits()
{
    physical::Settings cfg;
    ba::Result out;
    torso::Pose pose;
    for (int limit : {0,1,35,70}) {
        cfg.torsoTwistDeg=limit;
        for (float dir : {-1.f,1.f}) {
            const auto p=rig(0,-5*rad*dir,.1f);
            const float desired=dir*55*rad;
            torso::Aim goal{0,desired,desired,false};
            CHECK(torso::Prepare(p,origin,goal,cfg,1,{},{},out,pose));
            nearAngle(angle(out.chest),desired);
            nearAngle(angle(out.chest)-angle(out.hips),dir*std::fmin(55.f,float(limit))*rad);
            chain(p,out);
            goal.fixed=true;
            cfg.torsoGrabLock=true;
            CHECK(!torso::Prepare(p,origin,goal,cfg,1,{},{},out,pose));
            cfg.torsoGrabLock=false;
            CHECK(torso::Prepare(p,origin,goal,cfg,1,{},{},out,pose));
            CHECK(ba::ClosePose(out.hips,p.world[ba::Hips]) && pose.assist==0);
            nearAngle(angle(out.chest),dir*std::fmin(55.f,float(limit))*rad);
            chain(p,out);
        }
    }
    cfg.torsoTwistDeg=0;
    CHECK(torso::Prepare(rig(0,110*rad),origin,{0,110*rad,110*rad,false},cfg,1,{},{},out,pose));
    nearAngle(angle(out.chest),angle(out.hips));
    nearAngle(pose.assist,90*rad);
}
static void fit()
{
    physical::Settings cfg;
    const ba::Contact live{1,2,3,4,12,1};
    ba::Posture p;
    p.contact=live;
    p.clearanceCm=18; p.centerPct=100; p.neckX=.03f; p.down=.92f;
    for (int j=0;j<3;++j) { p.eye[j]=origin[j]; }
    p.eye[1]+=1.68f;
    auto s=rig(0,0,.16f);
    torso::Aim aim{0,.4f,.4f,false};
    ba::Result out;
    torso::Pose pose;
    CHECK(torso::Prepare(s,origin,aim,cfg,1,p,live,out,pose));
    CHECK(out.clearance>.10f && out.bend>0 && out.chest[4]>.9999f);
    nearAngle(angle(out.chest),.4f);
    chain(s,out);
    cfg.torsoUpright=false;
    CHECK(torso::Prepare(s,origin,aim,cfg,.5f,p,live,out,pose));
    CHECK(out.chest[4]<.99f && pose.tilt==0);
    nearAngle(angle(out.chest),.2f);
    chain(s,out);
    CHECK(!torso::Prepare(s,origin,aim,cfg,0,p,live,out,pose));
    s.world[ba::Eye][7]=std::numeric_limits<float>::infinity();
    CHECK(!torso::Prepare(s,origin,aim,cfg,1,p,live,out,pose));
}
int main()
{
    turns(); settings(); limits(); fit();
    std::puts("Build 16 torso heading, wrap, tracking anchors, controls, upright fit and grip limits passed.");
}
