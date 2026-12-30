// No GPU required. Exercise the same homogeneous divide as the mirror shader.
#include "desktop21.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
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

void framing()
{
    Settings cfg{};
    CHECK(cfg.enabled && cfg.smoothPct == 50 && cfg.fovDeg == 90 &&
          cfg.blurPct == 0 && !cfg.horizon && cfg.wide);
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
    const double spanX=(project(f,1,0).u-project(f,-1,0).u)*2.21;
    const double spanY=(project(f,0,-1).v-project(f,0,1).v)*1.5;
    CHECK(closeTo(spanX/spanY,1.5));
}

void motion()
{
    Viewer viewer;
    Settings cfg{};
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
    motion();
    roll();
    invalid();
    sweep();
    std::puts("Desktop 21 mirror framing, bounded pans, level horizon, shutter, resets and coverage passed.");
}
