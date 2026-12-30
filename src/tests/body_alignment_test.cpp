// Synthetic first-person rig. The walk origin differs from the animated root.
#include "body_alignment.h"
#include "pelvisturn.h"
#include "ground_anchor.h"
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
    pose(p.world[Spine],.04f,1.05f,.02f,heading+.1f);
    pose(p.world[Lower],.05f,1.13f,.04f,heading);
    pose(p.world[Middle],.055f,1.20f,.06f,heading);
    pose(p.world[Upper],.06f,1.28f,.08f,heading);
    pose(p.world[Chest],.06f,1.45f,.10f,heading);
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
    Turn(p.world[Chest],pivot,90*rad);
    samePose(p.world[Chest],wanted);
    Turn(p.world[Chest],pivot,-90*rad);
    samePose(p.world[Chest],rig().world[Chest]);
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
    CHECK(dlvr::coopik::LocalFromWorld(p.world[Hips],p.world[Chest],spine));
    CHECK(dlvr::coopik::LocalFromWorld(p.world[Chest],p.top,upper));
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
            CHECK(nearValue(chest[7],p.world[Chest][7]));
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
    CHECK(out.aligned);
    reject(rig(),1,150*rad);
    CHECK(!out.aligned);
    auto p=rig();
    p.world[Chest][9]=.1f;  // nearly vertical heading column
    reject(p);
    CHECK(!out.aligned);
    p=rig();
    p.top[0]=std::numeric_limits<float>::quiet_NaN();
    reject(p);
    p=rig();
    p.root[0]=p.root[4]=p.root[8]=0;
    reject(p);
    p=rig();
    p.world[Chest][3]=pivot[0]+.8f;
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

static void contactAndRecovery()
{
    CHECK(dlvr::physical::Settings{}.alignmentReturnMs == 120);
    Contact c{11,22,33,44,0,1};
    Continuity state;
    auto step=[&](bool uncertain, float weight=1.f) {
        ++c.tick;
        Contact view=c;
        view.weight=weight;
        return state.advance(c,10*c.tick,.01f,120,uncertain,view);
    };
    CHECK(step(true)==0); // no trusted prior pose
    for(int i=1;i<=12;++i) { CHECK(nearValue(step(false),i/12.f)); }
    CHECK(nearValue(step(true),1));  // short contact flicker during reverse travel
    CHECK(nearValue(step(false),1));
    CHECK(nearValue(step(true,.6f),.6f));
    CHECK(nearValue(step(true,.9f),.6f)); // uncertainty cannot add strength
    CHECK(nearValue(step(false),.6f+1/12.f));
    CHECK(step(true,0)==0);
    CHECK(nearValue(step(false),1/12.f));
    Result out;
    CHECK(Prepare(rig(),pivot,1,55*rad,100,out,state.last.weight));
    CHECK(nearValue(out.turn,55*rad/12));
    CHECK(!Prepare(rig(),pivot,1,55*rad,100,out,0));
    CHECK(!Prepare(rig(),pivot,1,55*rad,100,out,std::numeric_limits<float>::quiet_NaN()));
    for (int reason=0;reason<8;++reason) {
        CHECK(step(false)>0);
        ++c.tick;
        Contact view=c;
        if(reason==0) { ++view.owner; }
        if(reason==1) { ++view.vis; }
        if(reason==2) { ++view.walk; }
        if(reason==3) { ++view.body; }
        if(reason==4) { --view.tick; }
        if(reason==5) { ++c.tick; ++view.tick; }
        if(reason==6) { view.weight=std::numeric_limits<float>::quiet_NaN(); }
        CHECK(state.advance(c,10*c.tick+(reason==7 ? 200 : 0),.01f,120,true,view)==0);
    }
    for (int hz : {60,72,90,120,144}) {
        state={};
        for (int i=1;i<=hz;++i) {
            c.tick=i;
            const float gain=state.advance(c,1000*i/hz,1.f/hz,120,false,{});
            CHECK(nearValue(gain,i*1000 < hz*120 ? i/(.12f*hz) : 1.f));
        }
    }
    state={};
    CHECK(state.advance(c,42,.014f,0,false,{})==1);
    CHECK(state.advance(c,43,0,120,false,{})==0);
}

static void cameraAndTorso(unsigned hz)
{
    dlvr::physical::GroundAnchor camera;
    dlvr::physical::Settings cfg;
    dlvr::physical::Sample s;
    s.player=11; s.vis=22; s.walk=33; s.body=44;
    s.dt=1.f/hz;
    s.spine[1]=1.45f; s.point[1]=1.6f;
    Continuity state;
    auto tick=[&](bool uncertain) {
        ++s.tick;
        s.stampMs=1000u*s.tick/hz;
        s.uncertainWalk=uncertain;
        for(int i=0;i<2;++i) { camera.update(s,cfg,true,false,0,0); }
        Contact now{s.player,s.vis,s.walk,s.body,s.tick,camera.weight};
        return state.advance(now,s.stampMs,s.dt,cfg.alignmentReturnMs,uncertain,now);
    };
    for (unsigned i=0;i<hz;++i) { tick(false); }
    CHECK(camera.ready && camera.weight==1);
    s.moving=true;
    s.travel=dlvr::physical::Travel::Reverse;
    CHECK(tick(true)==1 && camera.motion.bridging);
    Result out;
    CHECK(Prepare(rig(62.55f*rad),pivot,1,118.68f*rad,100,out,state.last.weight));
    CHECK(nearValue(out.turn,56.13f*rad));
    CHECK(tick(false)==1);
    for (unsigned i=0;i<hz/4;++i) {
        const float gain=tick(true);
        CHECK(nearValue(gain,camera.weight));
    }
    CHECK(state.last.weight==0);
    CHECK(tick(false)>0 && state.last.weight<.2f);
    for (unsigned i=0;i<hz/4;++i) { tick(false); }
    CHECK(state.last.weight==1);
    cfg.gapMs=0;
    CHECK(tick(true)<1 && !camera.motion.bridging);
}

// Reverse across the roof seam. The first gap outlasts the camera grace
// by one update. A second gap follows almost immediately. Missing targets
// are estimates from the last valid world offset and the body heading.
static void reverseContactFlicker()
{
    struct Step { int ms; bool uncertain; float viewWeight, native, target; };
    const Step steps[] = {
        {14,true, 1,    -139.39f,-164.31f}, {14,true, 1,    -140.14f,-164.96f},
        {14,true, 1,    -140.76f,-165.52f}, {15,true, 1,    -141.32f,-165.99f},
        {13,true, 1,    -141.63f,-166.40f}, {14,true, .86f, -141.88f,-166.67f},
        {15,false,1,    -142.21f,-166.91f}, {12,false,1,    -142.44f,-167.09f},
        {14,true, 1,    -142.77f,-167.18f}, {14,true, 1,    -142.66f,-167.40f},
        {15,false,1,    -142.01f,-167.40f}
    };
    Contact c{11,22,33,44,0,1};
    Continuity state;
    const dlvr::physical::Settings cfg;
    unsigned ms=0;
    for(int i=0;i<20;++i) {
        ++c.tick;
        ms+=14;
        state.advance(c,ms,.014f,cfg.alignmentReturnMs,false,{});
    }
    float previous=-163.63f;
    for(const auto& s : steps) {
        ++c.tick;
        ms+=s.ms;
        c.weight=s.viewWeight;
        const float gain=state.advance(c,ms,s.ms*.001f,cfg.alignmentReturnMs,s.uncertain,c);
        Result result;
        CHECK(Prepare(rig(s.native*rad),pivot,1,s.target*rad,cfg.alignmentPct,result,gain));
        const float heading=std::atan2(result.chest[1],result.chest[9])/rad;
        CHECK(std::fabs(heading-previous)<3.5f);
        CHECK(std::fabs(heading-s.target)<3.5f);
        previous=heading;
    }
    CHECK(nearValue(state.last.weight,1));
}

static void restoreLocalEdits()
{
    Edits edits;
    const Sample p=rig();
    Locals original;
    for (int i=0; i<Count; ++i) {
        CHECK(dlvr::coopik::LocalFromWorld(i==Hips ? p.root : i<=Chest ? p.world[i-1] : p.top,p.world[i],original.m[i]));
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
    for(int fail : {Spine,Chest}) {
        auto fitted=out.local;
        fitted.m[Spine][3]=.4f;
        fitted.m[Chest][11]=.2f;
        badWrite=fail;
        CHECK(!edits.commit(live,fitted,write,valid,true));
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
    for (int i=0; i<Count; ++i) { samePose(live.m[i],i>=Spine && i<=Chest ? original.m[i] : out.local.m[i]); }
    badRead=-1;
    live.m[Neck][3]+=.05f;  // game has independently replaced this joint
    const Locals replacement=live;
    CHECK(edits.restore(read,write));
    CHECK(!edits.pending);
    for (int i=0; i<Count; ++i) {
        samePose(live.m[i],i==Neck ? replacement.m[i] : original.m[i]);
    }
}

static void directPelvis()
{
    using Scope = dlvr::PelvisTurnScope;
    int first=1, second=0;
    const auto open = [](void* vis) { return *static_cast<int*>(vis)==1; };
    CHECK(Scope::Filter(&first,true));
    {
        Scope outer(&first,true,open);
        CHECK(!Scope::Filter(&first,false));
        CHECK(Scope::Filter(&second,true));
        CHECK(!Scope::Filter(&first,true));
        first=0; // a grip becomes active during the same update
        CHECK(Scope::Filter(&first,true));
        first=1;
        {
            Scope disabled(&first,false,open);
            CHECK(Scope::Filter(&first,true));
            CHECK(disabled.calls==1 && disabled.allowed==1 && disabled.overridden==0);
        }
        CHECK(!Scope::Filter(&first,true));
        CHECK(outer.calls==4 && outer.allowed==3 && outer.overridden==2);
    }
    CHECK(Scope::Filter(&first,true));
}

static void visualPosture()
{
    const dlvr::physical::Settings defaults;
    CHECK(defaults.directPelvis && defaults.hipCenterPct==100 && defaults.chestClearanceCm==18);
    const Contact live{11,22,33,44,16,1};
    Posture p{live};
    p.neckX=.008f;
    p.neckZ=-.084f;
    p.centerPct=defaults.hipCenterPct;
    p.clearanceCm=defaults.chestClearanceCm;
    p.down=.90f;
    auto sample=rig();
    for (int i=0;i<3;++i) { p.eye[i]=sample.world[Eye][4*i+3]; }
    Result out;
    for (int angle : {0,15,55,-35}) {
        CHECK(Prepare(sample,pivot,1,angle*rad,100,out,1,&p,live));
        CHECK(out.fitted && out.bend>0 && out.bend<=25*rad);
        CHECK(nearValue(std::hypot(out.centerX,out.centerZ),std::hypot(p.neckX,p.neckZ)));
        float mid[12], upper[12], hips[12], spine[12], parent[12], chest[12], top[12], child[12];
        CHECK(dlvr::coopik::LocalFromWorld(sample.world[Spine],sample.world[Upper],mid));
        CHECK(dlvr::coopik::LocalFromWorld(sample.world[Chest],sample.top,upper));
        ry::ComposeRT(sample.root,out.local.m[Hips],hips);
        ry::ComposeRT(hips,out.local.m[Spine],spine);
        ry::ComposeRT(spine,mid,parent);
        ry::ComposeRT(parent,out.local.m[Chest],chest);
        ry::ComposeRT(chest,upper,top);
        samePose(hips,out.hips);
        samePose(chest,out.chest);
        samePose(top,out.top);
        CHECK(nearValue(std::atan2(chest[1],chest[9]),angle*rad));
        for (int i=Neck;i<Count;++i) {
            ry::ComposeRT(top,out.local.m[i],child);
            samePose(child,sample.world[i]);
        }
        // A bend preserves the authored distances, even with scaled parents.
        float start[3], end[3];
        for(int i=0;i<3;++i) {
            start[i]=sample.world[Chest][4*i+3]-sample.world[Hips][4*i+3];
            end[i]=chest[4*i+3]-hips[4*i+3];
        }
        CHECK(nearValue(dlvr::coopik::Len3(start),dlvr::coopik::Len3(end)));
    }
    CHECK(Prepare(sample,pivot,1,0,100,out,.5f,&p,live));
    CHECK(nearValue(out.centerX,.042f));
    CHECK(Prepare(sample,pivot,1,0,50,out,1,&p,live));
    CHECK(nearValue(out.centerX,.042f));
    for (int i=0;i<9;++i) {
        auto bad=p;
        if(i==0) ++bad.contact.tick;
        if(i==1) ++bad.contact.vis;
        if(i==2) ++bad.contact.walk;
        if(i==3) ++bad.contact.body;
        if(i==4) ++bad.contact.owner;
        if(i==5) bad.eye[2]=std::numeric_limits<float>::quiet_NaN();
        if(i==6) bad.bodyYaw=std::numeric_limits<float>::infinity();
        if(i==7) bad.contact.weight=0;
        if(i==8) bad.eye[1]+=3;
        CHECK(Prepare(sample,pivot,1,.3f,100,out,1,&bad,live));
        CHECK(!out.fitted && nearValue(out.turn,.3f)); // keep the yaw pass
    }
    p.centerPct=0;
    CHECK(Prepare(sample,pivot,1,0,100,out,1,&p,live));
    samePose(sample.world[Hips],out.hips);
    CHECK(nearValue(out.chest[3]-p.eye[0],.18f));
    CHECK(out.clearance>0 && nearValue(out.clearance,out.chest[3]-sample.world[Chest][3]));
    p.down=0;
    CHECK(!Prepare(sample,pivot,1,0,100,out,1,&p,live) && out.aligned);
    p.down=.9f;
    p.clearanceCm=0;
    CHECK(!Prepare(sample,pivot,1,0,100,out,1,&p,live) && out.aligned);
    p.centerPct=100;
    CHECK(Prepare(sample,pivot,1,0,100,out,1,&p,live));
    CHECK(nearValue(out.chest[3],sample.world[Chest][3]) && nearValue(out.chest[11],sample.world[Chest][11]));
    CHECK(out.clearance==0 && out.bend>0); // moving the hips alone also bends the spine
    CHECK(!Prepare(sample,pivot,1,125*rad,100,out,1,&p,live) && !out.aligned);
    CHECK(!Prepare(sample,pivot,1,0,0,out,1,&p,live));

    // Representative post-yaw offsets from two stationary headings
    // and a sprint. Only the positions are sampled, the rig is synthetic.
    struct Case {float body,heading,hipL,hipF,side,fore,h,eyeL,eyeF,eyeH;};
    const Case cases[]={
        {-175.12f,65.07f,.00008f,.02555f,-.00567f,.07156f,.4745f,.05060f,.34017f,.6723f},
        {-18.27f,-134.28f,-.00393f,.03163f,-.02771f,-.06279f,.4768f,-.02850f,.17417f,.6622f},
        {-87.32f,157.03f,.05803f,.08977f,.03737f,.29675f,.5234f,-.08703f,.24542f,.7723f}
    };
    p.clearanceCm=18;
    for (auto& c : cases) {
        const float a=c.heading*rad, s=std::sin(a), z=std::cos(a);
        sample=rig(a);
        auto place=[&](float m[12],float left,float front,float y) {
            m[3]=pivot[0]+s*left-z*front;
            m[7]=pivot[1]+.93f+y;
            m[11]=pivot[2]+z*left+s*front;
        };
        place(sample.world[Hips],c.hipL,c.hipF,0);
        place(sample.world[Chest],c.side,c.fore,c.h);
        place(sample.top,c.side,c.fore,c.h+.09f);
        place(sample.world[Upper],c.side,c.fore,c.h-.16f);
        p.eye[0]=pivot[0]+s*c.eyeL-z*c.eyeF;
        p.eye[1]=pivot[1]+.93f+c.eyeH;
        p.eye[2]=pivot[2]+z*c.eyeL+s*c.eyeF;
        p.bodyYaw=c.body*rad;
        CHECK(Prepare(sample,pivot,1,a,100,out,1,&p,live) && out.fitted);
        auto distance=[&](const float m[12]) { return (p.eye[2]-m[11])*s-(p.eye[0]-m[3])*z; };
        if(c.fore>c.eyeF) {
            CHECK(distance(sample.world[Chest])<-.05f);
            CHECK(distance(out.chest)>.14f && distance(out.chest)<.181f);
        } else {
            CHECK(distance(out.hips)>.22f && distance(out.hips)<.24f);
            CHECK(nearValue(distance(out.chest),distance(sample.world[Chest])));
        }
    }
}

int main()
{
    directPelvis();
    visualPosture();
    turnAroundWalkOrigin();
    standingTurn();
    rejectInvalidSamples();
    followAndRelease();
    contactAndRecovery();
    reverseContactFlicker();
    for (unsigned hz : {60u,72u,80u,90u,120u,144u}) { cameraAndTorso(hz); }
    restoreLocalEdits();
    std::puts("Body alignment tests passed.");
    return 0;
}
