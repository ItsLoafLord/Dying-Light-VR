#include "desktop21_gpu.inl"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

using namespace dlvr::desktop21;
using dlvr::viewer_motion::Projection;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x); std::exit(1); } } while (0)

namespace {
// Logged Quest 3 eye tangents, GBuffer dimensions and reversed depth format.
constexpr float fov[2][4]={{1.3810f,.8419f,.9657f,1.4281f},{.8419f,1.3810f,.9657f,1.4281f}};
constexpr int W=1452, H=1562;

Projection Eye(int e, double yaw=0., double x=0., double y=0., double z=0.,
               double dx=.064, double dy=0., double dz=0., double bias=0.)
{
    const double s=std::sin(yaw), c=std::cos(yaw);
    const double l=fov[e][0], r=fov[e][1], u=fov[e][2], d=fov[e][3];
    const double jx = e ? .4375 : -.4375, jy=e ? .3889 : -.3889;
    const double cx=(l-r)/(l+r)+2.*jx/W, cy=(d-u)/(u+d)-2.*jy/H;
    const double half = e ? .5 : -.5;
    const double right[4]={c,0,-s,s*z-c*x-dx*half};
    const double up[4]={0,1,0,-y-dy*half};
    const double forward[4]={s,0,c,-s*x-c*z-dz*half};
    float vp[16]{};
    for (int i=0; i<4; ++i) {
        vp[i] = static_cast<float>(2.*right[i]/(l+r) + cx*forward[i]);
        vp[4+i] = static_cast<float>(2.*up[i]/(u+d) + cy*forward[i]);
        vp[8+i] = static_cast<float>(bias*forward[i] + (i==3 ? .05 : 0.));
        vp[12+i] = static_cast<float>(forward[i]);
    }
    Projection p;
    CHECK(Identify(p,vp,W,H,fov) && p.eye == e);
    CHECK(std::abs(p.jitterUv[0]*W-jx)<.001 && std::abs(p.jitterUv[1]*H-jy)<.001);
    return p;
}
}

int main()
{
    StereoProjection stereo;
    auto a=Eye(0), b=Eye(1);
    CHECK(BuildStereo(stereo,a,b,fov) && stereo.enabled);
    CHECK(std::abs(stereo.ipd - .064) < 1.e-6);
    CHECK(stereo.horizontal==1.381f && stereo.up==fov[0][2] && stereo.down==fov[0][3]);
    CHECK(stereo.leftShift[0]>0 && stereo.rightShift[0]<0);
    Viewer viewer;
    Settings cfg;
    cfg.fovDeg=100;
    Frame frame;
    CHECK(viewer.Update(frame,cfg,{0,0,0,1},1.,stereo.horizontal,stereo.horizontal,stereo.up,stereo.down,16.f/9.f));
    CHECK(std::abs(viewer.EffectiveHFov()-100.f) < .001f);
    CHECK(std::abs(frame.ray[0][2]-.5f)<1.e-6f);
    // Both far corners are available without shifting the center. A single
    // eye cannot see both sides of this aperture.
    const float leftU=.5f-frame.ray[0][0], rightU=.5f+frame.ray[0][0];
    CHECK(leftU*stereo.leftRay[0]+stereo.leftRay[2]>0);
    CHECK(leftU*stereo.rightRay[0]+stereo.rightRay[2]<0);
    CHECK(rightU*stereo.leftRay[0]+stereo.leftRay[2]>1);
    CHECK(rightU*stereo.rightRay[0]+stereo.rightRay[2]<1);

    // Project world points independently into both views, then compare
    // with the shader's midpoint -> single-eye transform. Include jitter,
    // off-axis eyes, nonzero depth bias, yaw wrap and large map coordinates.
    int count=0;
    for (int n=-70; n<=70; ++n) {
        const double yaw=n*.08, sn=std::sin(yaw), cs=std::cos(yaw);
        const double x=1873.25, y=23., z=-3024.1;
        const double dx=.063, dy=.003, dz=-.002, bias=-1.e-6;
        a=Eye(0,yaw,x,y,z,dx,dy,dz,bias);
        b=Eye(1,yaw,x,y,z,dx,dy,dz,bias);
        CHECK(BuildStereo(stereo,a,b,fov));
        CHECK(std::abs(stereo.ipd-dx)<.0015);
        for (int e=0; e<2; ++e) for (int j=1; j<=22; ++j) {
            const double dist=.025*j*j+.325, tx=.56*std::sin(.31*j), ty=.21*std::cos(.21*j);
            const double pt[]={x+(cs*tx+sn)*dist, y+ty*dist, z+(cs-sn*tx)*dist, 1.};
            const float* vp=e?b.vp:a.vp;
            double q[4]{};
            for (int i=0; i<4; ++i) for (int k=0; k<4; ++k) q[i]+=vp[4*i+k]*pt[k];
            const double depth=q[2]/q[3];
            const float* ray=e?stereo.rightRay:stereo.leftRay;
            const float* shift=e?stereo.rightShift:stereo.leftShift;
            const double u=(tx/(2.*stereo.horizontal)+.5)*ray[0]+ray[2];
            const double v=((stereo.up-ty)/(stereo.up+stereo.down))*ray[1]+ray[3];
            const double iz=(depth-shift[3])/(e?stereo.nearRight:stereo.nearLeft);
            CHECK(std::abs(u+(shift[0]-u*shift[2])*iz - (.5+.5*q[0]/q[3])) < .001);
            CHECK(std::abs(v+(shift[1]-v*shift[2])*iz - (.5-.5*q[1]/q[3])) < .001);
            ++count;
        }
    }
    a=Eye(0); b=Eye(1);
    CHECK(!BuildStereo(stereo,b,a,fov) && !stereo.enabled);
    CHECK(!BuildStereo(stereo,a,a,fov));
    CHECK(!BuildStereo(stereo,a,b,nullptr));
    CHECK(!BuildStereo(stereo,a,Eye(1,.05),fov));
    CHECK(!BuildStereo(stereo,a,Eye(1,0.,0.,.10),fov));
    CHECK(!BuildStereo(stereo,a,Eye(1,0.,0.,0.,.10),fov));
    CHECK(!BuildStereo(stereo,a,Eye(1,0.,-.10),fov));
    CHECK(!BuildStereo(stereo,a,Eye(1,0.,-.064),fov));
    CHECK(!BuildStereo(stereo,a,Eye(1,0.,.35),fov));
    for (int i=0; i<16; ++i) {
        auto bad=b;
        bad.vp[i]=std::numeric_limits<float>::quiet_NaN();
        CHECK(!BuildStereo(stereo,a,bad,fov) && !stereo.enabled);
    }
    auto bad=b;
    bad.nearM=.0001f;
    CHECK(!BuildStereo(stereo,a,bad,fov));
    std::printf("Stereo projection passed centered 100 degree Quest 3 coverage, %d projections and invalid pairs.\n",count);
}
