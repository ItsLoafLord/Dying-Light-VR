// Exercise the visual rig only. The native eye, character and camera are inputs.
#include "torso_pose.h"
#include "jump17.h"
#include <cstdio>
#include <cstdlib>

using namespace dlvr;
namespace ba = dlvr::alignment;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr,"line %d failed %s\n",__LINE__,#c); std::exit(1); } } while (0)
static bool closeTo(float x, float y) { return std::fabs(x-y) < .00005f; }
static constexpr float origin[] = {0,0,0};

struct Rig {
    ba::Posture p{};
    ba::Sample in{};

    Rig(float degrees, float rise, unsigned tick, float duck=1)
    {
        p.contact = {1,2,3,4,tick,1};
        p.contact.weight = p.crouchWeight(duck,true);
        p.eye[1] = 1.55f;
        p.down = 1;
        p.clearanceCm = 18;
        // +X is back and +Z is left. Use the observed post-slide offset.
        auto place = [](float* m,float x,float y,float z) {
            const float a[] = {0,0,1,x, 1,0,0,y, 0,1,0,z};
            std::memcpy(m,a,sizeof a);
        };
        place(in.root,0,.90f,0);
        for (int i=ba::Hips;i<=ba::Chest;++i) {
            const float t=float(i)/ba::Chest;
            place(in.world[i],t*.29142f,.90f+t*rise,-t*.02150f);
        }
        auto& chest = in.world[ba::Chest];
        float q[4];
        coopik::QAxis(2,degrees*ba::rad,q);
        ba::Swing(chest,chest,q);
        const float link[] = {1,0,0,.09f, 0,1,0,0, 0,0,1,0};
        coopik::WorldFromLocal(chest,link,in.top);
        for (int i=ba::Neck;i<ba::Count;++i) { place(in.world[i],0,1.55f,0); }
    }
};

static void guards()
{
    physical::Settings cfg;
    Rig r(70,.5f,42);
    auto live = r.p.contact;
    auto check = [&]() { return torso::CrouchHandoff(r.in,r.p,live,cfg,false,false); };
    const auto tilt = check();
    CHECK(tilt.active && tilt.alignment > 0 && tilt.alignment < 1);
    CHECK(tilt.position == tilt.alignment && !std::strcmp(tilt.reason,"chest-tilt"));
    for (int i : {0,4,8}) { r.in.world[ba::Chest][i]*=.8f; }
    CHECK(closeTo(check().alignment,tilt.alignment)); // authored scale
    CHECK(!torso::CrouchHandoff(r.in,r.p,live,cfg,true,false).active);
    CHECK(!torso::CrouchHandoff(r.in,r.p,live,cfg,false,true).active);
    ++live.tick;
    CHECK(!check().active);
    live=r.p.contact;
    ++live.owner;
    CHECK(!check().active);
    live=r.p.contact;
    cfg.bodyPositionLock=false;
    CHECK(!check().active);
    cfg.bodyPositionLock=true;
    cfg.torsoUpright=false;
    CHECK(check().alignment==1);
    cfg.torsoUpright=true;
    r.p.contact.weight=0; // first post-slide eye unavailable
    CHECK(closeTo(check().alignment,tilt.alignment));
    CHECK(!r.p.usable(live,true));
    r=Rig(70,.5f,42,0);
    CHECK(!check().active);
    r=Rig(0,.29f,42);
    CHECK(check().alignment==1 && closeTo(check().position,.5f));
    CHECK(!std::strcmp(check().reason,"spine-rise"));
    r=Rig(0,.34f,42);
    r.in.world[ba::Hips][3]=r.in.world[ba::Chest][3];
    r.in.world[ba::Hips][11]=r.in.world[ba::Chest][11];
    CHECK(!std::strcmp(check().reason,"spine-length") && closeTo(check().position,.5f));
    r=Rig(0,.5f,42);
    r.p.eye[1]=1.14f;
    CHECK(!std::strcmp(check().reason,"eye-height") && check().position==0);
    ba::Result out;
    torso::Pose pose;
    torso::Prepare(r.in,origin,{},cfg,1,r.p,live,out,pose);
    CHECK(!out.positionLocked && out.fitIssue && !std::strcmp(out.fitIssue,"eye-height"));
}

// Sweep into both guards, including complete rejection. Verify the recovery
// from each last accepted weight, with no dependency on an old bone matrix.
static void sweep(bool tilt, unsigned hz, int ms)
{
    physical::Settings cfg;
    cfg.alignmentReturnMs=cfg.bodyReturnMs=ms;
    const float dt=1.f/hz;
    const float step=ms>0 ? dt*1000/ms : 1;
    jump17::Continuity angle,position;
    float lastGain=0,lastPosition=0;
    bool sawFade=false, sawReject=false;
    for (unsigned i=0;i<4*hz;++i) {
        const float x=physical::Limit(1-std::fabs(i*dt-2),0,1);
        Rig r(tilt ? 80*x : 0,tilt ? .5f : .5f-.28f*x,i+1,x>0 ? 1.f : 0.f);
        auto live=r.p.contact;
        auto limits=torso::CrouchHandoff(r.in,r.p,live,cfg,false,false);
        const auto stamp=1000*i/hz;
        angle.advance(live,stamp,dt,cfg.alignmentReturnMs,false,{},false,0);
        position.advance(live,stamp,dt,cfg.bodyReturnMs,false,{},false,0);
        auto fit=r.p;
        auto& gain=angle.body.last.weight;
        auto& recovery=position.body.last.weight;
        limits.apply(gain,recovery,fit);
        CHECK(gain<=lastGain+step+.00001f && recovery<=lastPosition+step+.00001f);
        CHECK(gain<=limits.alignment && recovery<=limits.position);
        if (limits.position>0 && limits.position<1) { sawFade=true; }
        if (limits.position==0) { sawReject=true; }
        lastGain=gain;
        lastPosition=recovery;
        if (gain==0) {
            CHECK(tilt && !recovery);
            angle={}; position={}; continue;
        }
        const float weight=std::fmin(gain,fit.contact.weight);
        const float fraction=weight>0 ? std::fmin(1.f,recovery/weight) : 0;
        ba::Result out;
        torso::Pose pose;
        const bool changed=torso::Prepare(r.in,origin,{},cfg,gain,fit,live,out,pose,nullptr,dt,fraction);
        CHECK(changed || out.aligned);
        CHECK(out.positionLocked==(recovery>0));
        CHECK(closeTo(pose.tilt,tilt ? x*80*ba::rad*gain : 0));
        const float lock=std::fmin(recovery,weight);
        CHECK(std::fabs(out.chest[3]-(.29142f+(.18f-.29142f)*lock))<.00011f);
        CHECK(std::fabs(out.chest[11]+.02150f*(1-lock))<.00011f);
        CHECK(ba::ClosePose(out.hips,r.in.world[ba::Hips]));
        if (changed) {
            for (int slot=ba::Neck;slot<ba::Count;++slot) {
                float world[12];
                coopik::WorldFromLocal(out.top,out.local.m[slot],world);
                CHECK(ba::ClosePose(world,r.in.world[slot]));
            }
        }
        if (!out.positionLocked) { position={}; }
    }
    CHECK(sawFade && sawReject && lastGain==1 && lastPosition==1);
}

int main()
{
    guards();
    for (unsigned hz : {60u,72u,80u,90u,120u,144u}) {
        for (int ms : {0,120,250}) {
            sweep(false,hz,ms); sweep(true,hz,ms);
        }
    }
    std::puts("Build 19 crouch guards, slide recovery, grip exclusions and view anchors passed.");
}
