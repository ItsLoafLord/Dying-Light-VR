// Build 17 first-person animation. Synthetic rig, no live process required.
#include "torso_pose.h"
#include <cstdio>
#include <cstdlib>
using namespace dlvr;
namespace ba = dlvr::alignment;
using ba::rad;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr,"line %d failed %s\n",__LINE__,#c); std::exit(1); } } while (0)
static constexpr float pivot[] = {12,3,-21};
static bool closeTo(float a, float b) { return std::fabs(a-b)<.00005f; }

static void setPose(float* m, float yaw, float y, float x=0, float z=0)
{
    const float s=std::sin(yaw), c=std::cos(yaw);
    const float a[] = {0,s,c,pivot[0]+x, 1,0,0,pivot[1]+y, 0,c,-s,pivot[2]+z};
    std::memcpy(m,a,sizeof a);
}

static ba::Sample sample(float base=0, float drift=0)
{
    ba::Sample s;
    setPose(s.root,base,.90f);
    for (int i=ba::Hips;i<=ba::Chest;++i) {
        setPose(s.world[i],base,.9f+i*.105f,i*.003f,drift);
    }
    setPose(s.top,base,1.515f,.015f,drift);
    for (int i=ba::Neck;i<ba::Count;++i) { setPose(s.world[i],base,1.65f,.02f,.005f); }
    return s;
}

static void sharing()
{
    for (float base : {-170.f,0.f,170.f}) {
        const auto s=sample(base*rad);
        for (float turn : {-60.f,-30.f,30.f,60.f}) {
            const float goal=(base+turn)*rad;
            const torso::Aim aim{base*rad,goal,goal,false};
            for (int share : {0,15,65,100}) {
                physical::Settings cfg;
                cfg.spineSharePct=share;
                ba::Result out;
                torso::Pose pose;
                CHECK(torso::Prepare(s,pivot,aim,cfg,1,{},{},out,pose));
                CHECK(out.shared==(share>0));
                const float hip=base*rad+pose.assist;
                CHECK(closeTo(pose.shared,(turn*rad-pose.assist)*share*.01f));
                float m[12];
                coopik::WorldFromLocal(s.root,out.local.m[ba::Hips],m);
                CHECK(ba::ClosePose(m,out.hips));
                for (int i=ba::Spine; i<=ba::Chest; ++i) {
                    float local[12];
                    CHECK(coopik::LocalFromWorld(s.world[i-1],s.world[i],local));
                    const bool keep = i>=ba::Lower && i<=ba::Upper && !out.shared;
                    coopik::WorldFromLocal(m,keep ? local : out.local.m[i],m);
                    const float expected = i==ba::Chest ? goal : hip+pose.shared*(i-ba::Spine)/3.f;
                    CHECK(closeTo(torso::wrap(std::atan2(m[1],m[9])-expected),0));
                    float unshared[12];
                    std::memcpy(unshared,s.world[i],sizeof unshared);
                    ba::Turn(unshared,pivot,pose.assist);
                    for (int j : {3,7,11}) { CHECK(closeTo(m[j],unshared[j])); }
                }
                CHECK(ba::ClosePose(m,out.chest));
                for (int i=ba::Neck; i<ba::Count; ++i) {
                    float child[12];
                    coopik::WorldFromLocal(out.top,out.local.m[i],child);
                    CHECK(ba::ClosePose(child,s.world[i]));
                }
                cfg.torsoGrabLock=false;
                CHECK(torso::Prepare(s,pivot,{base*rad,goal,goal,true},cfg,1,{},{},out,pose));
                CHECK(!out.shared && !pose.assist);
            }
        }
    }
}

static void stability()
{
    physical::Settings cfg;
    cfg.bodyPositionLock=false; // Verify the original unlocked animation filter.
    CHECK(cfg.spineSharePct==65 && cfg.chestStabilityMs==80 && cfg.jumpBlendMs==120);
    CHECK(cfg.reachAssistCm==4 && cfg.elbowStability);
    for (int hz : {60,72,80,90,120,144}) {
        ba::ChestFilter filter;
        ba::Posture p;
        p.down=1; p.clearanceCm=18; p.centerPct=100; p.neckX=.05f;
        p.eye[0]=pivot[0]; p.eye[1]=pivot[1]+1.66f; p.eye[2]=pivot[2];
        p.contact={1,2,3,4,0,1};
        ba::Result out;
        torso::Pose pose;
        auto run=[&](float side) {
            ++p.contact.tick;
            CHECK(torso::Prepare(sample(0,side),pivot,{},cfg,1,p,p.contact,out,pose,&filter,1.f/hz));
            CHECK(ba::ClosePose(out.hips,sample(0,side).world[ba::Hips]) || p.hipScale>0);
            CHECK(out.bend<=25*rad && out.clearance>=0);
        };
        run(0);
        CHECK(closeTo(out.chest[3]-pivot[0],.18f));
        run(.025f);
        CHECK(out.chest[11]-pivot[2] > 0 && out.chest[11]-pivot[2] < .006f);
        CHECK(filter.damping>.019f);
        for (int i=0; i<hz; ++i) { run(.025f); }
        CHECK(closeTo(out.chest[11]-pivot[2],.025f));
        ++p.contact.tick;
        run(0);
        CHECK(!filter.damping);
        ++p.contact.owner;
        run(.01f);
        CHECK(!filter.damping);
        p.contact.weight=p.crouchWeight(1,true);
        CHECK(closeTo(p.contact.weight,.65f) && p.hipScale==0);
        run(.01f);
        CHECK(out.clearance>.10f && out.centerX==0 && out.centerZ==0);
        CHECK(!p.crouchWeight(1,false));
        p.contact.weight=p.crouchWeight(0,true);
        cfg.chestStabilityMs=0;
        run(-.02f);
        CHECK(!filter.last.valid() && closeTo(out.chest[11]-pivot[2],-.02f));
        cfg.chestStabilityMs=80;
    }
}

static void safeEdits()
{
    const auto s=sample();
    ba::Result out;
    torso::Pose pose;
    physical::Settings cfg;
    CHECK(!torso::Prepare(s,pivot,{0,0,130*rad,false},cfg,1,{},{},out,pose));
    CHECK(out.issue && std::strcmp(out.issue,"chest-angle")==0);
    auto hip=s;
    setPose(hip.world[ba::Hips],-90*rad,.90f);
    CHECK(!torso::Prepare(hip,pivot,{0,0,50*rad,false},cfg,1,{},{},out,pose));
    CHECK(out.issue && std::strcmp(out.issue,"hip-angle")==0);
    auto tilt=s;
    float q[4];
    coopik::QAxis(2,1.5f,q);
    auto& chest=tilt.world[ba::Chest];
    ba::Swing(chest,chest,q);
    CHECK(!torso::Prepare(tilt,pivot,{},cfg,1,{},{},out,pose));
    CHECK(out.issue && std::strcmp(out.issue,"chest-tilt")==0);
    CHECK(torso::Prepare(s,pivot,{0,0,.4f,false},cfg,1,{},{},out,pose));
    CHECK(out.shared && !out.issue);
    ba::Edits edits;
    ba::Locals before;
    for (int i=0;i<ba::Count;++i) {
        CHECK(coopik::LocalFromWorld(i==0?s.root:i>=ba::Neck?s.top:s.world[i-1],s.world[i],before.m[i]));
    }
    auto live=before;
    for (int failed=-1;failed<ba::Count;++failed) {
        int stop=failed;
        auto write=[&](int i,const float* m){
            std::memcpy(live.m[i],m,sizeof live.m[i]);
            if (i==stop) { stop=-1; return false; }
            return true;
        };
        auto read=[&](int i,float* m){ std::memcpy(m,live.m[i],sizeof live.m[i]); return true; };
        const bool ok=edits.commit(before,out.local,write,[]{return true;},true,false,true);
        CHECK(ok==(failed<0));
        if (ok) {
            CHECK(std::memcmp(&out.local,&live,sizeof live)==0);
            CHECK(edits.restore(read,write));
        }
        CHECK(!edits.pending && std::memcmp(&before,&live,sizeof live)==0);
    }
}
int main()
{
    sharing();
    stability();
    safeEdits();
    std::puts("Build 17 spine distribution, chest stability, crouch, anchors, diagnostics and rollback passed.");
}
