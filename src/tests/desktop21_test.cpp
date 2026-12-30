// No GPU required. Exercise the same homogeneous divide as the mirror shader.
#include "desktop21.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <limits>

using namespace dlvr::desktop21;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#expr); std::exit(1); } } while (0)

namespace {
constexpr double deg = 3.141592653589793 / 180.;
constexpr Quat identity{0,0,0,1};

Quat axis(double x, double y, double z, double angle)
{
    const double k = std::sin(angle*deg*.5)/std::sqrt(x*x+y*y+z*z);
    return {float(k*x),float(k*y),float(k*z),float(std::cos(angle*deg*.5))};
}

struct UV { double u,v; };
UV project(const Frame& f, double x, double y, bool endpoint=false)
{
    double p[3]{};
    for (int i=0; i<3; ++i) {
        CHECK(f.ray[i][3] == 0 && f.blur[i][3] == 0);
        const auto component = [&](int j) { return f.ray[i][j]+(endpoint ? f.blur[i][j] : 0.f); };
        p[i] = x*component(0)+y*component(1)+component(2);
        CHECK(std::isfinite(p[i]));
    }
    CHECK(p[2] > 0.);
    return {p[0]/p[2],p[1]/p[2]};
}
double shutter(const Frame& f, double x=0., double y=0.)
{
    const UV a = project(f,x,y), b = project(f,x,y,true);
    return std::hypot(a.u-b.u,a.v-b.v);
}
void checkCover(const Frame& f)
{
    for (int i=0;i<9;++i) {
        const UV a = project(f,i%3-1,i/3-1);
        CHECK(a.u > 0 && a.u < 1 && a.v > 0 && a.v < 1);
    }
}
bool closeTo(double a, double b) { return std::abs(a-b)<2.e-6; }

// Reconstruct source rays before comparing angles. UV spans do not
// measure the picture aspect when the camera points away from center.
double field(const Frame& f, double l, double r, double u, double d, bool horizontal)
{
    const auto edge = [&](int sign) {
        const UV p = project(f,horizontal ? sign : 0,horizontal ? 0 : sign);
        const detail::Vec v{p.u*(l+r)-l, u-p.v*(u+d), -1.};
        return v * (1. / v.Length());
    };
    return std::acos(edge(1).Dot(edge(-1)));
}

void framing()
{
    Settings cfg{};
    CHECK(cfg.enabled && cfg.smoothPct == 50 && cfg.fovDeg == 100 && cfg.mode == 0 &&
          cfg.blurPct == 0 && !cfg.horizon && cfg.wide);
    cfg.fovDeg=90;
    cfg.smoothPct=0;
    Viewer viewer;
    Frame f;
    CHECK(viewer.Update(f,cfg,axis(0,1,0,113),.1,1.25f,1.75f,1.f,1.5f,2.f));
    const UV center=project(f,0,0), topLeft=project(f,-1,1), bottomRight=project(f,1,-1);
    CHECK(closeTo(center.u,1.25/3.) && closeTo(center.v,.4));
    CHECK(closeTo(topLeft.u,.25/3.) && closeTo(topLeft.v,.2));
    CHECK(closeTo(bottomRight.u,2.25/3.) && closeTo(bottomRight.v,.6));
    CHECK(shutter(f)==0.);
    cfg.fovDeg=50;
    CHECK(viewer.Update(f,cfg,identity,.12,1,1,1,1,1));
    CHECK(closeTo(project(f,1,0).u,.5+.5*std::tan(25.*deg)));
    cfg.fovDeg=120;
    CHECK(viewer.Update(f,cfg,identity,.14,.51f,1.7f,.35f,1.15f,1.5f));
    checkCover(f);
    const double h=field(f,.51,1.7,.35,1.15,true);
    const double v=field(f,.51,1.7,.35,1.15,false);
    CHECK(closeTo(std::tan(h*.5)/std::tan(v*.5),1.5));
}

void desktop23()
{
    // Actual Quest 3 log. Using the eye client to letterbox this mirror
    // produced a 32:9 active image instead of 16:9.
    constexpr float wide = 16.f/9.f;
    const auto output = [](int w, int h) { return PresentationAspect(w,h,4992,2688,2496,2688); };
    const float mirror = output(2496,2688);
    CHECK(closeTo(mirror,4992./2688.) && closeTo(output(0,0),mirror));
    CHECK(closeTo(output(2560,1440),wide));
    CHECK(closeTo(PresentationAspect(2496,2688,2496,2688,2496,2688),2496./2688.));
    CHECK(closeTo(PresentationAspect(2496,2688,4992,2688,2200,2520),2496./2688.));
    for (float a : {mirror,output(2560,1440),output(3440,1440),output(1080,1920),output(1024,768)}) {
        const Picture fit = FitPicture(a,true);
        CHECK(closeTo(fit.aspect,wide) && closeTo(a*fit.scaleY/fit.scaleX,wide));
        CHECK(fit.scaleX>=1 && fit.scaleY>=1 && (fit.scaleX==1 || fit.scaleY==1));
        const Picture fill = FitPicture(a,false);
        CHECK(fill.aspect==a && fill.scaleX==1 && fill.scaleY==1);
    }
    CHECK(FitPicture(mirror,true).scaleY==1 && FitPicture(mirror,true).scaleX < 1.05f);
    CHECK(FitPicture(output(2560,1440),true).scaleX==1 && FitPicture(output(2560,1440),true).scaleY==1);

    Settings cfg{};
    Viewer viewer;
    Frame f;
    constexpr float l=.8419f,r=1.3810f,u=.9657f,d=1.4281f;
    cfg.mode=1; // Build 23 wide right
    CHECK(viewer.EffectiveHFov()==0);
    for (int i=50;i<=120;++i) {
        cfg.fovDeg=i;
        CHECK(viewer.Update(f,cfg,identity,i*.02,l,r,u,d,wide));
        checkCover(f);
        const double hf=field(f,l,r,u,d,true), vf=field(f,l,r,u,d,false);
        CHECK(closeTo(std::tan(hf*.5)/std::tan(vf*.5),wide));
        CHECK(closeTo(viewer.EffectiveHFov()*deg,hf));
        if (i<=90) CHECK(closeTo(hf,i*deg));
        else CHECK(hf>90*deg && hf<91*deg);
        if (i<=75) CHECK(closeTo(project(f,0,0).u,l/(l+r)));
        CHECK(!viewer.Continuous() && shutter(f)==0);
    }
    cfg.smoothPct=0;
    CHECK(viewer.Update(f,cfg,identity,2.5,l,r,u,d,wide));
    CHECK(viewer.EffectiveHFov()>93 && viewer.EffectiveHFov()<95);
    checkCover(f);
    CHECK(viewer.Update(f,cfg,identity,2.6,r,l,u,d,wide));
    checkCover(f);
    CHECK(viewer.EffectiveHFov()>93 && viewer.EffectiveHFov()<95);
}

void desktop24()
{
    Settings cfg{};
    CHECK(cfg.followAim && cfg.PrimaryEye()==1 && cfg.Centered());
    float focus[4]{};
    cfg.ManualFocus(focus);
    CHECK(closeTo(focus[0],.5) && closeTo(focus[1],.5) &&
          closeTo(focus[2],.075) && closeTo(focus[3],.345));
    Viewer viewer;
    Frame f;
    constexpr float l=.8419f,r=1.3810f,u=.9657f,d=1.4281f,wide=16.f/9.f;
    const float gun[]={1,0,-2}, high[]={0,.5f,-2}, behind[]={0,0,1}, off[]={-8,0,-1};
    const float bad[]={std::numeric_limits<float>::quiet_NaN(),0,-2};
    CHECK(!viewer.ProjectAim(gun,focus));
    CHECK(viewer.Update(f,cfg,identity,1.,r,r,u,d,wide));
    CHECK(closeTo(viewer.EffectiveHFov(),100) && closeTo(project(f,0,0).u,.5));
    checkCover(f);
    CHECK(viewer.ProjectAim(gun,focus) && closeTo(focus[0],.5+.25/std::tan(50*deg)) && closeTo(focus[1],.5));
    CHECK(viewer.ProjectAim(high,focus) && closeTo(focus[0],.5) && closeTo(focus[1],.5-.125*wide/std::tan(50*deg)));
    CHECK(viewer.ProjectAim(high,focus,.032f) && focus[0]<.5f);
    cfg.focusXPct=35; cfg.focusYPct=65; cfg.focusRadiusPct=0; cfg.focusFadePct=0;
    cfg.ManualFocus(focus);
    CHECK(!viewer.ProjectAim(behind,focus) && !viewer.ProjectAim(off,focus) && !viewer.ProjectAim(bad,focus));
    CHECK(closeTo(focus[0],.35) && closeTo(focus[1],.65) && focus[2]==0 && focus[3]==0);
    // The new frame's forward target follows the actual rotation lag.
    CHECK(viewer.Update(f,cfg,axis(0,1,0,4),1.01,r,r,u,d,wide));
    const float forward[]={0,0,-1};
    CHECK(viewer.ProjectAim(forward,focus) && focus[0]<.5f);
    CHECK(closeTo(project(f,focus[0]*2-1,1-focus[1]*2).u,.5));
    // A missed pair must not apply a yaw offset or carry over a blur vector.
    CHECK(viewer.Update(f,cfg,identity,1.02,l,r,u,d,wide));
    CHECK(!viewer.Continuous() && closeTo(project(f,0,0).u,l/(l+r)));
    CHECK(viewer.EffectiveHFov()>76 && viewer.EffectiveHFov()<77);
    checkCover(f);
    cfg.mode=3;
    CHECK(viewer.Update(f,cfg,identity,1.03,l,r,u,d,wide) && !viewer.Continuous());
    CHECK(closeTo(project(f,0,0).u,l/(l+r)) && cfg.PrimaryEye()==1);
    cfg.mode=2;
    CHECK(viewer.Update(f,cfg,identity,1.04,r,l,u,d,wide));
    CHECK(project(f,0,0).u<r/(l+r) && cfg.PrimaryEye()==0);
    cfg.mode=0;
    cfg.fovDeg=120;
    CHECK(viewer.Update(f,cfg,identity,1.05,r,r,u,d,wide));
    CHECK(viewer.EffectiveHFov()>104 && viewer.EffectiveHFov()<105);
    checkCover(f);
    std::printf("Desktop 24 Quest 3 centered limit %.2f degrees with 50%% smoothing.\n",viewer.EffectiveHFov());
}

void motion()
{
    Viewer viewer;
    Settings cfg{};
    cfg.fovDeg=90; // preserve the original five-degree pan margin
    cfg.blurPct=50;
    Frame f;
    const auto step=[&](double t, Quat q) {
        CHECK(viewer.Update(f,cfg,q,t,1.4f,1.4f,1.4f,1.4f,1.6f));
        checkCover(f);
    };
    step(0,identity);
    CHECK(shutter(f)==0.);
    step(.01,axis(0,1,0,5));
    const UV lag=project(f,0,0);
    CHECK(lag.u>.52 && closeTo(lag.v,.5) && shutter(f)==0.); // below deadband after smoothing
    step(.02,axis(0,1,0,5));
    const double secondU=project(f,0,0).u;
    CHECK(secondU < lag.u && shutter(f)>0.);
    CHECK(project(f,0,0,true).u<secondU);
    const double firstShutter=shutter(f);
    step(.02,axis(0,1,0,5));
    CHECK(closeTo(project(f,0,0).u,secondU) && closeTo(shutter(f),firstShutter));
    for (int i=3;i<=220;++i) { step(.01*i,axis(0,1,0,5)); }
    CHECK(closeTo(project(f,0,0).u,.5) && shutter(f)==0.);
    step(2.21,axis(1,0,0,5));
    CHECK(project(f,0,0).v>.52);
    // Cuts, long gaps, backwards clock and recenter never retain prior blur.
    step(2.22,axis(0,1,0,60)); CHECK(shutter(f)==0. && closeTo(project(f,0,0).u,.5));
    step(2.23,axis(0,1,0,65)); step(2.24,axis(0,1,0,65)); CHECK(shutter(f)>0.);
    step(2.80,axis(0,1,0,64)); CHECK(shutter(f)==0.);
    step(2.60,axis(0,1,0,63)); CHECK(shutter(f)==0.);
    viewer.Reset();
    step(2.61,identity); CHECK(shutter(f)==0.);
    cfg.smoothPct=0;
    step(2.62,identity);
    step(2.63,axis(0,1,0,12));
    CHECK(closeTo(project(f,0,0).u,.5) && shutter(f)>0.);
    CHECK(shutter(f)<=std::tan(4.5*deg)/2.8+1.e-6);
    cfg.blurPct=0;
    step(2.64,axis(0,1,0,17)); CHECK(shutter(f,1,1)==0.);
    cfg.blurPct=100;
    step(2.65,axis(0,1,0,20)); CHECK(shutter(f)==0.);
    step(2.66,axis(0,1,0,25)); CHECK(shutter(f)>0.);
    CHECK(viewer.Update(f,cfg,axis(0,1,0,28),2.67,1.4f,1.4f,1.4f,1.4f,1.9f));
    CHECK(shutter(f)==0.);
    step(2.68,identity);
    step(2.69,axis(0,1,0,.005)); CHECK(shutter(f)==0.); // small hand tremor
    step(2.70,{0,0,0,-1}); CHECK(shutter(f)==0.);
}

void roll()
{
    Viewer viewer;
    Settings cfg{};
    cfg.smoothPct=0;
    cfg.horizon=true;
    cfg.fovDeg=90;
    Frame f;
    CHECK(viewer.Update(f,cfg,axis(0,0,1,10),.1,1.5f,1.5f,1.5f,1.5f,1.f));
    const UV right=project(f,1,0);
    CHECK(closeTo(right.u,.5+std::cos(10.*deg)/3.) && closeTo(right.v,.5+std::sin(10.*deg)/3.));
    CHECK(viewer.Update(f,cfg,axis(1,0,0,90),.2,1.5f,1.5f,1.5f,1.5f,1.f));
    CHECK(closeTo(project(f,1,0).v,.5));
    cfg.horizon=false;
    cfg.blurPct=100;
    CHECK(viewer.Update(f,cfg,identity,.3,1.5f,1.5f,1.5f,1.5f,1.f));
    CHECK(viewer.Update(f,cfg,axis(0,0,1,6),.31,1.5f,1.5f,1.5f,1.5f,1.f));
    CHECK(shutter(f)==0. && shutter(f,.9,.9)>.01);
}

void invalid()
{
    Viewer v;
    Frame f;
    Settings cfg{};
    const float nan=std::numeric_limits<float>::quiet_NaN();
    CHECK(!v.Update(f,cfg,identity,0.,0,1,1,1,1));
    CHECK(!v.Update(f,cfg,identity,0.,1,nan,1,1,1));
    CHECK(!v.Update(f,cfg,identity,0.,1,1,1,1,0));
    CHECK(!v.Update(f,cfg,identity,nan,1,1,1,1,1));
    CHECK(!v.Update(f,cfg,{0,0,0,0},0.,1,1,1,1,1));
    CHECK(!v.Update(f,cfg,{nan,0,0,1},0.,1,1,1,1,1));
    cfg.enabled=false;
    CHECK(!v.Update(f,cfg,identity,.01,1,1,1,1,1));
    cfg.enabled=true;
    CHECK(v.Update(f,cfg,{0,0,0,2},.02,1,1,1,1,1));
    CHECK(closeTo(project(f,0,0).u,.5) && shutter(f)==0.);
}

void sweep()
{
    // Asymmetric eyes, unusual desktop shapes, long pans across 180 degrees,
    // direction reversals, roll, vertical looks and alternating quaternion signs.
    const int rates[]={30,60,72,90,120,144};
    const float aspects[]={.5625f,1.f,16.f/9.f,2.4f};
    for (int hz:rates) for (float aspect:aspects) for (int mode=0;mode<4;++mode) {
        Viewer v;
        Frame f;
        const Settings cfg{true,mode&1?100:50,mode&2?120:70,100,bool(mode&2),true};
        for (int i=0;i<2*hz;++i) {
            const double t=double(i)/hz;
            Quat q=axis(std::sin(t*3.),1.,std::cos(t*4.),210.*std::sin(2.*t));
            if (i&1) { q={-q.x,-q.y,-q.z,-q.w}; }
            CHECK(v.Update(f,cfg,q,t,.75f,1.38f,1.15f,.81f,aspect));
            checkCover(f);
            CHECK(std::isfinite(shutter(f,1,-1)));
        }
    }
}
}

int main()
{
    framing();
    desktop23();
    desktop24();
    motion();
    roll();
    invalid();
    sweep();
    std::puts("Desktop 24 aim projection, mirror framing, asymmetric FOV, bounded pans, level horizon, shutter, resets and coverage passed.");
}
