// Synthetic first-person rig. The walk origin differs from the animated root.
#include "body_alignment.h"
#include "comfort_motion.h"
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <limits>

using namespace dlvr::alignment;
namespace ry = dlvr::rootyaw;
#define CHECK(x) do { if (!(x)) { std::printf("Failed at %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

static constexpr float pivot[3] = {12, 4, -8};
static bool nearValue(float a, float b) { return std::fabs(a-b)<0.00001f; }

static void samePose(const float a[12], const float b[12])
{
    for (int j=0; j<12; ++j) { CHECK(nearValue(a[j], b[j])); }
}

// Column 1 points along the chest heading. Include pitch and nonuniform scale.
static void pose(float m[12], float x, float y, float z, float heading)
{
    const float c=std::cos(heading), s=std::sin(heading);
    const float v[] = {
        c*1.1f, s*.8f, s*.6f*.9f, pivot[0]+x,
        0, .6f, -.8f*.9f, pivot[1]+y,
        -s*1.1f, c*.8f, c*.6f*.9f, pivot[2]+z
    };
    std::memcpy(m, v, sizeof(v));
}

static Sample rig(float heading=0)
{
    Sample p{};
    pose(p.root,.03f,.93f,-.02f,.3f);
    pose(p.world[Hips],.04f,.95f,.02f,heading+.1f);
    pose(p.chest,.06f,1.45f,.10f,heading);
    pose(p.top,.06f,1.51f,.10f,heading+.12f);
    pose(p.world[Neck],.02f,1.55f,.04f,-.3f);
    pose(p.world[Eye],-.02f,1.68f,.15f,.4f);
    pose(p.world[Reference],.01f,1.62f,.12f,-.6f);
    return p;
}

static void turnAroundWalkOrigin()
{
    auto p=rig();
    float wanted[12];
    pose(wanted,.10f,1.45f,-.06f,90*rad);
    Turn(p.chest,pivot,90*rad);
    samePose(p.chest,wanted);
    Turn(p.chest,pivot,-90*rad);
    samePose(p.chest,rig().chest);
    CHECK(nearValue(Correction(-179*rad,179*rad,100),2*rad));
    CHECK(nearValue(Correction(179*rad,-179*rad,100),-2*rad));
    CHECK(nearValue(Correction(110*rad,0,150),90*rad));
    CHECK(nearValue(Correction(-110*rad,0,50),-45*rad));
    CHECK(Correction(121*rad,0,100)==0 && Correction(-130*rad,0,100)==0);
    CHECK(Correction(1,0,0)==0 && Correction(1,0,-1)==0);
    CHECK(Correction(std::numeric_limits<float>::quiet_NaN(),0,100)==0);
    CHECK(Correction(0,std::numeric_limits<float>::infinity(),100)==0);
}

static void standingTurn()
{
    // The animation holds one pose while the facing swings through 120 degrees.
    const Sample p=rig();
    float spine[12], upper[12];
    CHECK(dlvr::coopik::LocalFromWorld(p.world[Hips],p.chest,spine));
    CHECK(dlvr::coopik::LocalFromWorld(p.chest,p.top,upper));
    Result out{};
    CHECK(!Prepare(p,pivot,1,60*rad,0,out));
    for (int pct : {50,100}) {
        for (float target : {-60*rad,60*rad}) {
            CHECK(Prepare(p,pivot,1,target,pct,out));
            CHECK(nearValue(out.turn,target*(pct*.01f)));
            float hips[12], chest[12], top[12], child[12];
            ry::ComposeRT(p.root,out.local.m[Hips],hips);
            ry::ComposeRT(hips,spine,chest);
            ry::ComposeRT(chest,upper,top);
            samePose(hips,out.hips);
            samePose(chest,out.chest);
            samePose(top,out.top);
            CHECK(nearValue(std::atan2(chest[1],chest[9]),out.turn));
            CHECK(nearValue(chest[7],p.chest[7]));
            for (int k=Neck; k<Count; ++k) {
                ry::ComposeRT(top,out.local.m[k],child);
                samePose(child,p.world[k]);
            }
        }
    }
}

static void rejectInvalidSamples()
{
    Result out{};
    auto reject = [&](const Sample& p, int column=1, float target=60*rad) {
        CHECK(!Prepare(p,pivot,column,target,100,out));
    };
    reject(rig(),-1);
    reject(rig(),3);
    reject(rig(),1,0);
    reject(rig(),1,150*rad);
    auto p=rig();
    p.chest[9]=.1f;  // nearly vertical heading column
    reject(p);
    p=rig();
    p.top[0]=std::numeric_limits<float>::quiet_NaN();
    reject(p);
    p=rig();
    p.root[0]=p.root[4]=p.root[8]=0;
    reject(p);
    p=rig();
    p.chest[3]=pivot[0]+.8f;
    reject(p);
    p=rig();
    p.world[Eye][7]=pivot[1]+4;
    reject(p);
    p=rig();
    p.world[Reference][3]=pivot[0]+1.1f;
    reject(p);
    p=rig();
    p.world[Neck][7]=pivot[1]-.5f; // nearby in XZ, impossible parent distance
    reject(p);
}

static void followAndRelease()
{
    CHECK(dlvr::physical::Settings{}.alignmentPct == 100);
    float out = 0;
    CHECK(Target(150*rad,89*rad,1,false,0,out));
    CHECK(nearValue(out,-120*rad));
    CHECK(!Target(0,80*rad,1,false,0,out));
    CHECK(!Target(0,90*rad,2,false,0,out));
    CHECK(Target(-170*rad,10*rad,2,true,-30*rad,out));
    CHECK(nearValue(out,160*rad));
    CHECK(!Target(0,90*rad,-1,true,0,out));
    CHECK(!Target(0,90*rad,1,true,std::numeric_limits<float>::quiet_NaN(),out));
    CHECK(!Allowed(true,true,false,false,false,false)); // attached
    CHECK(!Allowed(true,false,true,false,false,false)); // release catch-up
    CHECK(Allowed(true,false,false,false,false,false));
    CHECK(!Allowed(false,false,false,false,false,false));
    CHECK(!Allowed(true,false,false,true,false,false));
    CHECK(!Allowed(true,false,false,false,true,false));
    CHECK(!Allowed(true,false,false,false,false,true));
}

static void restoreLocalEdits()
{
    Edits edits;
    const Sample p=rig();
    Locals original;
    for (int i=0; i<Count; ++i) {
        CHECK(dlvr::coopik::LocalFromWorld(i==Hips ? p.root : p.top,p.world[i],original.m[i]));
    }
    Result out;
    CHECK(Prepare(p,pivot,1,60*rad,100,out));
    Locals live=original;
    int badRead=-1, badWrite=-1;
    auto read=[&](int i,float* m) {
        if (i==badRead) { return false; }
        std::memcpy(m,live.m[i],sizeof live.m[i]);
        return true;
    };
    auto write=[&](int i,const float* m) {
        std::memcpy(live.m[i],m,sizeof live.m[i]);
        if (i==badWrite) { badWrite=-1; return false; }
        return true;
    };
    auto valid=[] { return true; };
    auto checkNative=[&]() {
        CHECK(!edits.pending);
        for (int i=0; i<Count; ++i) { samePose(live.m[i],original.m[i]); }
    };
    for (int i=0; i<120; ++i) {
        CHECK(edits.commit(live,out.local,write,valid));
        CHECK(!edits.commit(live,out.local,write,valid));
        CHECK(edits.restore(read,write));
        checkNative();
    }
    badWrite=Eye;
    CHECK(!edits.commit(live,out.local,write,valid));
    checkNative();
    CHECK(!edits.commit(live,out.local,write,[] { return false; }));
    checkNative();
    CHECK(edits.commit(live,out.local,write,valid));
    badRead=Reference;
    CHECK(!edits.restore(read,write));
    for (int i=0; i<Count; ++i) { samePose(live.m[i],out.local.m[i]); }
    badRead=-1;
    live.m[Neck][3]+=.05f;  // game has independently replaced this joint
    const Locals replacement=live;
    CHECK(edits.restore(read,write));
    CHECK(!edits.pending);
    for (int i=0; i<Count; ++i) {
        samePose(live.m[i],i==Neck ? replacement.m[i] : original.m[i]);
    }
}

int main()
{
    turnAroundWalkOrigin();
    standingTurn();
    rejectInvalidSamples();
    followAndRelease();
    restoreLocalEdits();
    std::puts("Body alignment tests passed.");
    return 0;
}
