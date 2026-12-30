// Dying Light's G-buffer projection. The monitor uses the same eye-local UV
// as the DLSS input, independent of the resolution of the desktop mirror.
#pragma once
#include <cmath>

namespace dlvr::viewer_motion {

struct Projection {
    float vp[16]{};       // row-major, optical offset preserved, jitter removed
    float jitterUv[2]{};  // add to clean UV when reading the raw depth and RT3
    float nearM{};
    int eye = -1;
};

namespace detail {
struct Vec {
    double x, y, z;
    Vec operator-(Vec v) const { return {x-v.x, y-v.y, z-v.z}; }
    Vec operator*(double s) const { return {x*s, y*s, z*s}; }
    double dot(Vec v) const { return x*v.x + y*v.y + z*v.z; }
    Vec cross(Vec v) const { return {y*v.z-z*v.y, z*v.x-x*v.z, x*v.y-y*v.x}; }
};
inline Vec Row(const float* v) { return {v[0],v[1],v[2]}; }

// Row 3 is view forward. Projecting rows 0 and 1 onto it yields the
// off-centre terms including subpixel jitter. A plausible near plane alone
// cannot distinguish the scene from a different camera such as a shadow pass.
struct Geometry {
    Vec forward{}, right{}, up{};
    double cx{}, cy{}, sx{}, sy{}, depthBias{}, nearM{};
    bool Read(const float* v)
    {
        for (int i=0; i<16; ++i) {
            if (!std::isfinite(v[i]) || std::abs(v[i]) > 1.e6f) return false;
        }
        forward = Row(v+12);
        const double ww = forward.dot(forward);
        if (std::abs(ww - 1.) > .002) return false;
        cx = Row(v).dot(forward)/ww;
        cy = Row(v+4).dot(forward)/ww;
        right = Row(v) - forward*cx;
        up = Row(v+4) - forward*cy;
        sx = std::sqrt(right.dot(right));
        sy = std::sqrt(up.dot(up));
        if (sx < .05 || sy < .05 || sx > 20. || sy > 20. ||
            std::abs(right.dot(up)) > .002*sx*sy) return false;

        // A reversed-depth perspective projection has raw = A + B / z.
        // Usually A=0. A distant finite far plane also gives a tiny A.
        depthBias = Row(v+8).dot(forward)/ww;
        const Vec residual = Row(v+8) - forward*depthBias;
        nearM = v[11] - depthBias*v[15];
        return std::abs(depthBias) <= 2.e-5 && residual.dot(residual) < 1.e-16 &&
               nearM > .005 && nearM < 1.;
    }
};
} // namespace detail

// Match both game eyes, in game order. Refuse symmetric/ambiguous optics
// rather than applying one eye's geometry to the other's color.
inline bool Identify(Projection& out, const float* vp, int width, int height, const float tangents[2][4])
{
    out = {};
    detail::Geometry g;
    if (!vp || !tangents || width < 1 || height < 1 || !g.Read(vp)) return false;
    int eye = -1;
    double jx = 0, jy = 0;
    for (int e=0; e<2; ++e) {
        for (int k=0; k<4; ++k) {
            if (!(tangents[e][k] > 0.f && tangents[e][k] < 32.f)) return false;
        }
        const double l=tangents[e][0], r=tangents[e][1], u=tangents[e][2], d=tangents[e][3];
        const double dx=g.cx - (l-r)/(l+r), dy=g.cy - (d-u)/(u+d);
        if (std::abs(dx)*width*.5 > .75 || std::abs(dy)*height*.5 > .75 ||
            std::abs(g.sx*(l+r)*.5 - 1.) > .05 || std::abs(g.sy*(u+d)*.5 - 1.) > .05) continue;
        if (eye >= 0) return false;
        eye=e;
        jx=dx;
        jy=dy;
    }
    if (eye < 0) return false;
    for (int i=0; i<4; ++i) {
        out.vp[i] = static_cast<float>(vp[i] - jx*vp[12+i]);
        out.vp[4+i] = static_cast<float>(vp[4+i] - jy*vp[12+i]);
        out.vp[8+i] = vp[8+i];
        out.vp[12+i] = vp[12+i];
    }
    out.eye = eye;
    out.jitterUv[0] = static_cast<float>(jx*.5);
    out.jitterUv[1] = static_cast<float>(-jy*.5); // texture Y points down
    out.nearM = static_cast<float>(g.nearM);
    return true;
}

// M = previousVP * inverse(currentVP). In the shader, project (x,y,depth,1)
// and (x,y,0,1). Their UV difference isolates running from view rotation.
// Invert the three independent spatial rows in double precision so large
// world coordinates cancel before converting the result to shader floats.
inline bool Reproject(float* matrix16, const Projection& cur, const Projection& prev)
{
    using namespace detail;
    if (!matrix16) return false;
    for (int i=0; i<16; ++i) matrix16[i]=0.f;
    Geometry a,b;
    if (cur.eye < 0 || cur.eye > 1 || cur.eye != prev.eye || !a.Read(cur.vp) || !b.Read(prev.vp) ||
        !(std::abs(a.nearM-cur.nearM) < .00001 && std::abs(b.nearM-prev.nearM) < .00001) ||
        std::abs(a.nearM-b.nearM) > .001 || std::abs(a.cx-b.cx) > .002 || std::abs(a.cy-b.cy) > .002 ||
        std::abs(a.sx-b.sx) > .01 || std::abs(a.sy-b.sy) > .01 ||
        a.forward.dot(b.forward) < .95 || a.right.dot(b.right) < .95*a.sx*b.sx ||
        a.up.dot(b.up) < .95*a.sy*b.sy) return false;

    const Vec x=Row(cur.vp), y=Row(cur.vp+4), w=a.forward;
    const Vec yz=y.cross(w), zx=w.cross(x), xy=x.cross(y);
    const double det=x.dot(yz);
    if (std::abs(det) < 1.e-6) return false;
    double m[16]{};
    for (int i=0; i<16; i+=4) {
        const Vec p=Row(prev.vp+i);
        m[i]=p.dot(yz)/det;
        m[i+1]=p.dot(zx)/det;
        m[i+3]=p.dot(xy)/det;
        m[i+2]=(prev.vp[i+3] - m[i]*cur.vp[3] - m[i+1]*cur.vp[7] - m[i+3]*cur.vp[15])/a.nearM;
        m[i+3]-=a.depthBias*m[i+2];
    }
    // The current optical origin projects to (0,0,B,0). Resolve its
    // displacement in the previous camera, rejecting teleports and cuts.
    const double dz=m[14]*a.nearM;
    const double dx=(m[2]*a.nearM - b.cx*dz)/b.sx;
    const double dy=(m[6]*a.nearM - b.cy*dz)/b.sy;
    if (!(dx*dx + dy*dy + dz*dz < 1.)) return false;
    for (int i=0; i<16; ++i) matrix16[i] = static_cast<float>(m[i]);
    return true;
}

} // namespace dlvr::viewer_motion
