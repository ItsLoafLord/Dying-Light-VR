// Exercise the grounded camera with both native eye writes at VR frame rates.
#include "ground_anchor.h"
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <limits>

using namespace dlvr::physical;
namespace hf = dlvr::headfollow;
#define CHECK(x) do { if (!(x)) { std::printf("Failed at %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)
static bool closeEnough(float a, float b) { return std::fabs(a-b) < 0.00001f; }
static bool zero(Delta d)
{
    return !d.local[0] && !d.local[1] && !d.local[2] && !d.stepY && !d.offsetX && !d.offsetZ;
}

constexpr float standing[] = {0.02f, 1.56f, -0.06f};

struct Run {
    Settings cfg{};
    GroundAnchor lock{};
    Sample s{};
    unsigned hz;
    float forward = 0.06f, up = 0.01f;

    explicit Run(unsigned rate) : hz(rate)
    {
        s.player=1; s.vis=2; s.walk=3; s.body=4; s.dt=1.f/hz;
        s.spine[1]=1.42f;
        for (int i=0; i<3; ++i) { s.point[i]=standing[i]; }
    }
    void tick(unsigned count=1)
    {
        s.tick+=count;
        s.stampMs=5000 + s.tick*1000ull/hz;
    }
    Delta write(bool quiet=true, bool airborne=false)
    {
        return lock.update(s,cfg,quiet,airborne,forward,up);
    }
    void warmup()
    {
        for (unsigned i=0; i<hz/2; ++i) { tick(); write(); }
        CHECK(lock.ready && lock.weight==1);
    }
};

static void defaults()
{
    Settings cfg;
    CHECK(cfg.groundAnchor && cfg.lockAnimation && !cfg.eyeAnchor && cfg.gapMs==80);
    CHECK(cfg.strength==100 && !cfg.bob && !cfg.sway && cfg.stairs);
    CHECK(cfg.forwardPct==100 && cfg.strafePct==100);
    CHECK(UseGroundAnchor(cfg,false,false) && UseGroundAnchor(cfg,true,true));
    CHECK(!UseGroundAnchor(cfg,true,false));
    cfg.eyeAnchor=true; CHECK(!UseGroundAnchor(cfg,true,true));
    cfg.eyeAnchor=false; cfg.lockAnimation=false; CHECK(!UseGroundAnchor(cfg,true,true));
    cfg.lockAnimation=true; cfg.groundAnchor=false; CHECK(!UseGroundAnchor(cfg,false,true));
}

static void calibration(unsigned hz)
{
    // No calibration from stick movement, external motion, a questionable
    // walk state, a jump, a slow frame, a drifting root or an unstable eye.
    for (int mode=0; mode<7; ++mode) {
        Run r(hz);
        for (unsigned i=0; i<hz/2; ++i) {
            r.tick();
            r.s.moving=mode==0;
            r.s.uncertainWalk=mode==2;
            if (mode==4) { r.s.dt=0.060f; }
            if (mode==5) { r.s.root[0]+=0.005f; }
            if (mode==6) { r.s.point[1]=standing[1]+(i%2 ? 0.020f : -0.020f); }
            CHECK(zero(r.write(mode!=1,mode==3)) && !r.lock.ready);
        }
    }
    Run r(hz);
    for (unsigned i=0; i<hz/8; ++i) { r.tick(); r.write(); }
    r.tick(); r.write(false);
    CHECK(!r.lock.samples);
    float sum=0;
    for (unsigned i=0; i<=hz/5+2; ++i) {
        r.tick();
        r.s.point[1]=standing[1]+0.004f*std::sin(i*0.3f);
        sum+=r.s.point[1];
        r.write();
        const float weight=r.lock.weight;
        CHECK(r.lock.ready == r.lock.motion.seeded);
        r.s.point[1]+=0.05f; // Post-pitch eye never becomes a second calibration sample.
        r.write();
        CHECK(r.lock.samples==i+1 && weight==r.lock.weight);
        if (r.lock.ready) {
            CHECK(i*r.s.dt>=0.19999f && i*r.s.dt<=0.20001f+r.s.dt);
            CHECK(closeEnough(r.lock.neutral[1],sum/(i+1)));
            return;
        }
    }
    CHECK(false);
}

static void camera(unsigned hz)
{
    Run r(hz);
    r.warmup();
    Sample& s=r.s;
    for (unsigned i=0; i<4*hz; ++i) {
        r.tick();
        const float t=i*s.dt;
        s.moving=i>=hz && i<3*hz;
        s.travel=s.moving ? Travel::Forward : Travel::Idle;
        if (s.moving) { s.root[2]+=6*s.dt; s.root[1]+=0.4f*s.dt; }
        float yaw[9], target[3];
        hf::FoldYawMat(45*std::sin(3*t),yaw);
        hf::Mat3MulVecHt(yaw,standing,target);
        for (int pass=0; pass<2; ++pass) {
            const float wave=std::cos(19*t+pass);
            const float head[]={0.14f*std::sin(t), -0.22f*std::sin(2*t), 0.09f*std::cos(t)};
            const float face[]={0,0.008f+pass*0.02f,0.06f}, twist[]={0.013f*wave,0,-0.008f*wave};
            const float animation[]={0.024f*wave,0.043f*wave,0.018f*std::sin(13*t+pass)};
            float base[3], correction[3];
            for (int a=0; a<3; ++a) { base[a]=target[a]+head[a]+animation[a]-face[a]-twist[a]; }
            EyeAnchorPoint(base,head,face,twist,yaw,s.point);
            const auto d=r.write(false);
            CHECK(!d.stepY && closeEnough(d.offsetX,0) && closeEnough(d.offsetZ,0));
            hf::Mat3MulVecHt(yaw,d.local,correction);
            for (int a=0; a<3; ++a) {
                const float view=s.root[a]+base[a]+face[a]+twist[a]+correction[a];
                CHECK(closeEnough(view,s.root[a]+target[a]+head[a]));
            }
        }
    }
    CHECK(std::fabs(s.root[2]-12.f)<0.0001f);
    CHECK(closeEnough(s.root[1],0.8f));
}

static void gapsAndAir(unsigned hz)
{
    Run r(hz);
    r.warmup();
    Sample& s=r.s;
    s.moving=true; s.travel=Travel::Right; s.point[1]+=0.043f;
    r.tick(3); s.root[0]+=18*s.dt; s.root[1]+=0.10f;
    auto d=r.write();
    CHECK(d.stepY==0 && !d.offsetX && closeEnough(d.local[1],-0.043f));
    // A short walk-state gap can span a real step. Do not flatten
    // the rise or let post-pitch writes extend the timeout.
    s.uncertainWalk=true;
    Run late=r;
    late.tick(); late.s.stampMs+=90;
    late.write();
    CHECK(!late.lock.motion.bridging && late.lock.weight<1);
    for (unsigned i=1; i<=hz/4; ++i) {
        r.tick(); s.root[0]+=3*s.dt;
        if (i==1) { s.root[1]+=0.12f; }
        d=r.write();
        CHECK(!d.stepY && r.lock.motion.bridging==(i*1000<=80*hz));
        CHECK(r.write().local[1]==d.local[1]);
        if (r.lock.motion.bridging) { CHECK(closeEnough(d.local[1],-0.043f)); }
    }
    CHECK(r.lock.weight==0 && zero(d));
    s.uncertainWalk=false;
    r.warmup();
    r.cfg.gapMs=0;
    s.uncertainWalk=true; r.tick(); r.write();
    CHECK(!r.lock.motion.bridging && r.lock.weight<1 && r.lock.weight>0);
    r.cfg.gapMs=80;
    s.uncertainWalk=false; r.tick(); r.write();
    // The local correction follows the parkour curve. Vertical travel stays
    // native in flight, even when walking flags are momentarily valid.
    for (bool airborne : {true,false}) {
        for (unsigned i=1; i<=hz/5; ++i) {
            r.tick(); s.root[0]+=3*s.dt;
            if (airborne) { s.root[1]+=i<=hz/10 ? 0.09f : -0.09f; }
            if (!airborne && i==1) { s.root[1]-=0.08f; } // Landing is not a stair.
            d=r.write(false,airborne);
            const float t=std::fmin(1.f,1000.f*i*s.dt/r.cfg.parkourMs);
            const float fade=t*t*(3-2*t);
            CHECK(closeEnough(d.local[1],-0.043f*(airborne ? 1-fade : fade)));
            CHECK(!d.stepY && !r.lock.motion.bridging);
            CHECK(r.write(false,airborne).local[1]==d.local[1]);
        }
    }
}

static void stride(unsigned hz)
{
    for (auto dir : {Travel::Left,Travel::Right,Travel::Reverse,Travel::Forward}) {
        Run r(hz);
        r.warmup();
        auto& s=r.s;
        s.moving=true; s.travel=dir;
        const int axis=dir==Travel::Left || dir==Travel::Right ? 0 : 2;
        const float speed=dir==Travel::Left || dir==Travel::Reverse ? -3.f : 3.f;
        for (unsigned i=1; i<=hz; ++i) {
            r.tick();
            const float travel=i*speed*s.dt;
            s.root[axis]=travel+(i%2 ? 0.003f : -0.003f);
            const auto d=r.write();
            const auto repeat=r.write();
            CHECK(d.offsetX==repeat.offsetX && d.offsetZ==repeat.offsetZ);
            CHECK((axis==0 ? d.offsetZ : d.offsetX)==0);
            // The four-step filter settles with <1 mm of the original
            // +/-3 mm jitter, regardless of axis, sign or refresh rate.
            if (i>=10) { CHECK(std::fabs(s.root[axis]+(axis==0 ? d.offsetX : d.offsetZ)-travel)<0.001f); }
        }
        if (dir==Travel::Forward) { r.cfg.forwardPct=0; } else { r.cfg.strafePct=0; }
        r.tick(); s.root[axis]+=speed*s.dt*0.5f;
        CHECK(zero(r.write()));
    }
}

static void transitions(unsigned hz)
{
    Run base(hz);
    base.warmup();
    base.s.moving=true; base.s.travel=Travel::Forward;
    base.s.point[0]+=0.02f; base.s.point[1]+=0.04f;
    base.tick(); base.s.root[1]+=0.12f; base.s.root[2]+=0.02f;
    const float step=base.write().stepY;
    CHECK(step<0 && base.write().stepY==step);
    // A different player, visual or eye setting needs a fresh calibration.
    auto recalibrate=[](Run r) {
        r.tick();
        CHECK(zero(r.write()) && !r.lock.ready);
    };
    Run changed=base;
    ++changed.s.player; recalibrate(changed);
    changed=base; ++changed.s.vis; recalibrate(changed);
    changed=base; changed.forward+=0.01f; recalibrate(changed);
    changed=base; changed.up+=0.01f; recalibrate(changed);

    // The same owner keeps its neutral but loses the previous stair and stride.
    auto resume=[](Run r) {
        r.tick();
        const auto d=r.write();
        CHECK(r.lock.ready && r.lock.motion.resumed && !d.stepY && !d.offsetX && !d.offsetZ);
        const float t=r.s.dt*1000.f/r.cfg.parkourMs;
        CHECK(closeEnough(d.local[1],-0.04f*t*t*(3-2*t)));
    };
    changed=base; changed.lock.pause("fixed-grab");
    CHECK(!changed.lock.motion.last.player && !changed.lock.weight && !changed.lock.confirmed);
    resume(changed);
    changed=base; ++changed.s.walk; resume(changed);
    changed=base; ++changed.s.body; resume(changed);
    changed=base; changed.s.root[0]+=3; resume(changed);
    changed=base; changed.s.root[1]+=0.4f; resume(changed);
    changed=base; changed.tick(hz); resume(changed);
    base.tick(); base.cfg.strength=50; base.cfg.bob=25; base.cfg.sway=100;
    const auto partial=base.write();
    CHECK(!partial.local[0] && closeEnough(partial.local[1],-0.015f));
    base.tick(); base.s.root[0]=std::numeric_limits<float>::quiet_NaN();
    CHECK(zero(base.write()) && !base.lock.motion.last.player);
}

int main()
{
    defaults();
    for (unsigned hz : {60u,72u,80u,90u,120u,144u}) {
        calibration(hz);
        camera(hz);
        gapsAndAir(hz);
        stride(hz);
        transitions(hz);
    }
    std::puts("Build 10 ground calibration, eye writes, travel, gaps and transitions passed at 60-144 Hz");
}
