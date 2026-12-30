#include "viewer_motion.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

using namespace dlvr::viewer_motion;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "FAIL %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace {
// Sampled from WRISTROUTE and JITTRUE. These dimensions belong to the
// DLSS input, not the 2496 x 2688 output or the 4992-wide stereo texture.
constexpr int W=1452, H=1562;
constexpr float fov[2][4]={{1.3810f,.8419f,.9657f,1.4281f},{.8419f,1.3810f,.9657f,1.4281f}};
bool closeTo(double a, double b, double tol=1.e-6) { return std::abs(a-b) < tol; }

struct Matrix { float v[16]{}; };
Matrix Camera(int e, double yaw=0., double x=0., double y=0., double z=0.,
              double jx=0., double jy=0., double nearPlane=.05, double bias=0.)
{
    const double l=fov[e][0], r=fov[e][1], u=fov[e][2], d=fov[e][3];
    const double sx=2./(l+r), sy=2./(u+d);
    const double cx=(l-r)/(l+r)+2.*jx/W, cy=(d-u)/(u+d)+2.*jy/H;
    const double s=std::sin(yaw), c=std::cos(yaw);
    const double forward[4]={s,0,c,-s*x-c*z};
    const double right[4]={c,0,-s,s*z-c*x};
    const double up[4]={0,1,0,-y};
    Matrix m;
    for (int i=0; i<4; ++i) {
        m.v[i]=float(sx*right[i]+cx*forward[i]);
        m.v[4+i]=float(sy*up[i]+cy*forward[i]);
        m.v[8+i]=float(bias*forward[i]+(i==3?nearPlane:0.));
        m.v[12+i]=float(forward[i]);
    }
    return m;
}

Projection Read(const Matrix& m, int eye)
{
    Projection p;
    CHECK(Identify(p,m.v,W,H,fov) && p.eye==eye);
    return p;
}

struct Screen { double x,y,depth; };
Screen Project(const float* m, double x, double y, double z)
{
    double v[4]{};
    for (int i=0; i<4; ++i) v[i]=m[i*4]*x+m[i*4+1]*y+m[i*4+2]*z+m[i*4+3];
    CHECK(v[3]>0);
    return {v[0]/v[3],v[1]/v[3],v[2]/v[3]};
}

void CheckEye()
{
    auto left=Camera(0);
    // Recorded total NDC offset before subtracting the optical centre.
    left.v[2]=float(175.6265*2/W);
    left.v[6]=float(151.2682*2/H);
    const Projection p=Read(left,0);
    CHECK(closeTo(p.jitterUv[0]*W,-.4375,.03) && closeTo(p.jitterUv[1]*H,-.3889,.03));
    CHECK(closeTo(p.vp[2],.242512,.00005) && closeTo(p.vp[6],.193187,.00005));
    const auto right=Read(Camera(1,.23,12.,-5.,31.,.45,-.4,.0976),1);
    CHECK(closeTo(right.nearM,.0976));
    CHECK(closeTo(right.jitterUv[0]*W,.45,.0001) && closeTo(right.jitterUv[1]*H,.4,.0001));
    auto clean=Camera(1,.23,12.,-5.,31.,0.,0.,.0976);
    for (int i=0;i<16;++i) CHECK(closeTo(right.vp[i],clean.v[i],.000005));
    Projection out=right;
    const float same[2][4]={{1.3810f,.8419f,.9657f,1.4281f},{1.3810f,.8419f,.9657f,1.4281f}};
    CHECK(!Identify(out,left.v,W,H,same) && out.eye == -1 && out.nearM==0.f);
    CHECK(!Identify(out,left.v,W*2,H*2,fov));
    CHECK(!Identify(out,nullptr,W,H,fov) && !Identify(out,left.v,0,H,fov));
    CHECK(!Identify(out,left.v,W,H,nullptr));
    for (int i=0; i<16; ++i) {
        auto bad=left;
        bad.v[i]=std::numeric_limits<float>::quiet_NaN();
        CHECK(!Identify(out,bad.v,W,H,fov));
    }
    auto bad=left;
    bad.v[10]=1.f; CHECK(!Identify(out,bad.v,W,H,fov)); // regular Z
    bad=left; bad.v[11]=0; CHECK(!Identify(out,bad.v,W,H,fov));
    bad=left; bad.v[14]=0; CHECK(!Identify(out,bad.v,W,H,fov));
    bad=left; bad.v[5]=0; CHECK(!Identify(out,bad.v,W,H,fov));
    bad=left; bad.v[4]=.7f; CHECK(!Identify(out,bad.v,W,H,fov));
    bad=left; bad.v[0]=2.f; CHECK(!Identify(out,bad.v,W,H,fov));
}

void CheckTravel()
{
    const Projection prev=Read(Camera(1),1);
    const Projection cur=Read(Camera(1,0.,0.,0.,.1),1);
    float m[16]{};
    CHECK(Reproject(m,cur,prev));
    // Forward run of 10 cm. A surface now at z=2m was at 2.1m. Motion
    // is outward from the actual optical centre, not from UV = (0.5,0.5).
    const double cx=cur.vp[2], cy=cur.vp[6], x=cx+.5, y=cy+.4;
    const auto far=Project(m,x,y,0);
    CHECK(closeTo(far.x,x) && closeTo(far.y,y));
    const auto point=Project(m,x,y,.05/2);
    CHECK(closeTo(point.x,cx+.5*2/2.1) && closeTo(point.y,cy+.4*2/2.1));
    CHECK(closeTo(point.depth,.05/2.1));
    const double u=.5*(far.x-point.x), v=-.5*(far.y-point.y);
    CHECK(closeTo(u,.011904762) && closeTo(v,-.009523810));
    const auto farther=Project(m,x,y,.05/20);
    CHECK((far.x-farther.x) < (far.x-point.x)*.11);
    const auto straight=Project(m,cx,cy,.05/2);
    CHECK(closeTo(straight.x,cx) && closeTo(straight.y,cy));
    // A head turn alone must contribute zero to running blur.
    CHECK(Reproject(m,Read(Camera(1,.15),1),prev));
    const auto a=Project(m,x,y,0), b=Project(m,x,y,.05/2);
    CHECK(closeTo(a.x,b.x) && closeTo(a.y,b.y) && !closeTo(a.x,x));
    const Projection pan=Read(Camera(1,0.,.1),1);
    CHECK(Reproject(m,pan,prev));
    CHECK(Project(m,x,y,.05/2).x>x); // moving right sends static geometry left
    CHECK(!Reproject(m,Read(Camera(0),0),prev));
    CHECK(!Reproject(m,Read(Camera(1,.5),1),prev));
    CHECK(!Reproject(m,Read(Camera(1,0.,2.),1),prev));
    CHECK(!Reproject(m,Read(Camera(1,0.,0.,0.,0.,0.,0.,.1),1),prev));
    auto bad=cur;
    bad.vp[7]=std::numeric_limits<float>::infinity();
    CHECK(!Reproject(m,bad,prev));
    CHECK(!Reproject(m,cur,{}) && !Reproject(nullptr,cur,prev));
    for (float f:m) CHECK(f==0.f);
}
} // namespace

int main()
{
    CheckEye();
    CheckTravel();
    // Compare the shader's homogeneous divide with independent world-space
    // projections for both eyes, including large map coordinates and jitter.
    for (int e=0; e<2; ++e) for (int i=-80; i<=80; ++i) {
        const double yaw=i*.031, bias=i%2 ? 0. : -.0000005;
        const auto cur=Read(Camera(e,yaw,2200.,8.,-1340.,.375,-.2,.05,bias),e);
        const auto prev=Read(Camera(e,yaw-.07,2199.9,8.07,-1340.08,-.25,.33,.05,bias),e);
        float m[16]{};
        CHECK(Reproject(m,cur,prev));
        for (int j=1; j<=25; ++j) {
            const double x=2200.+j*std::sin(yaw)+.35, y=8.2, z=-1340.+j*std::cos(yaw);
            const auto q=Project(cur.vp,x,y,z);
            const auto mapped=Project(m,q.x,q.y,q.depth);
            const auto expected=Project(prev.vp,x,y,z);
            CHECK(closeTo(mapped.x,expected.x) && closeTo(mapped.y,expected.y));
            CHECK(closeTo(mapped.depth,expected.depth));
        }
    }
    std::puts("Viewer motion passed eye pairing, jitter removal, reversed depth, travel, cuts and 8050 projected points.");
}
