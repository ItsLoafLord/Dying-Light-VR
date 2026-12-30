#pragma once
#include "viewer_motion.h"

// Dying Light renders two parallel cameras into the same color atlas. A
// ray from their midpoint can use either eye's depth without another scene
// render. All offsets here are measured from the current game cameras.
namespace dlvr::desktop21 {

struct StereoProjection {
    float enabled{}, horizontal{}, up{}, down{};
    float ipd{}, nearLeft{}, nearRight{}, seam{};
    float leftRay[4]{}, rightRay[4]{};     // virtual UV to distant eye UV (scale, offset)
    float leftShift[4]{}, rightShift[4]{}; // UV displacement at 1m, axial offset, Z bias
};
static_assert(sizeof(StereoProjection) == 6 * 16, "Stereo constants occupy six float4 rows");

namespace stereo_detail {
using viewer_motion::detail::Geometry;
using viewer_motion::detail::Vec;

inline bool ReadEye(const viewer_motion::Projection& p, const float t[4], Geometry& g, Vec& origin)
{
    if (!g.Read(p.vp) || !(std::abs(g.nearM - p.nearM) < .00001) ||
        !std::isfinite(p.jitterUv[0]) || !std::isfinite(p.jitterUv[1])) return false;
    for (int k=0; k<4; ++k) if (!(t[k] > .001f && t[k] < 32.f)) return false;
    const double w = t[0]+t[1], h = t[2]+t[3];
    if (std::abs(g.cx-(t[0]-t[1])/w) > .002 || std::abs(g.cy-(t[3]-t[2])/h) > .002 ||
        std::abs(g.sx*w*.5-1.) > .05 || std::abs(g.sy*h*.5-1.) > .05) return false;

    // Solve rows x,y,w for the point projecting to (0,0,*,0). Subtract
    // the optical centers in double precision before converting to floats.
    const Vec x = viewer_motion::detail::Row(p.vp), y = viewer_motion::detail::Row(p.vp+4);
    const Vec a = y.cross(g.forward), b = g.forward.cross(x), c = x.cross(y);
    const double d = x.dot(a);
    if (std::abs(d) < 1.e-6) return false;
    origin = ((a * -p.vp[3]) - b * p.vp[7] - c * p.vp[15]) * (1./d);
    return true;
}

inline void Transform(const StereoProjection& s, const Geometry& g, Vec toMid, float ray[4], float shift[4])
{
    const double u = (1.+g.cx)*.5, v = (1.-g.cy)*.5;
    ray[0] = static_cast<float>(s.horizontal*g.sx);
    ray[1] = static_cast<float>((s.up+s.down)*.5*g.sy);
    ray[2] = static_cast<float>(u-.5*s.horizontal*g.sx);
    ray[3] = static_cast<float>(v-.5*s.up*g.sy);
    // At eye depth Z the source UV is p + (shift.xy - shift.z*p)/Z.
    // Accommodate small vertical / longitudinal offsets as well as IPD.
    const double dz = toMid.dot(g.forward);
    shift[0] = static_cast<float>(.5*toMid.dot(g.right) + u*dz);
    shift[1] = static_cast<float>(-.5*toMid.dot(g.up) + v*dz);
    shift[2] = static_cast<float>(dz);
    shift[3] = static_cast<float>(g.depthBias);
}
} // namespace stereo_detail

inline bool BuildStereo(StereoProjection& out, const viewer_motion::Projection& left,
                        const viewer_motion::Projection& right, const float tangents[2][4])
{
    using namespace stereo_detail;
    out = {};
    Geometry a, b;
    Vec lo{}, ro{};
    if (!tangents || left.eye != 0 || right.eye != 1 ||
        !ReadEye(left,tangents[0],a,lo) || !ReadEye(right,tangents[1],b,ro)) return false;
    const auto parallel = [](Vec x, Vec y) {
        const Vec diff = x - y;
        return diff.dot(diff) < 1.e-6;
    };
    if (!parallel(a.forward, b.forward) || !parallel(a.right*(1./a.sx), b.right*(1./b.sx)) ||
        !parallel(a.up*(1./a.sy), b.up*(1./b.sy)) || std::abs(a.nearM-b.nearM) > .001) return false;
    const Vec baseline = ro - lo;
    const double dx = baseline.dot(a.right)/a.sx;
    if (!(dx > .015 && dx < .15) || std::abs(baseline.dot(a.up)/a.sy) > .015 ||
        std::abs(baseline.dot(a.forward)) > .015) return false;

    // The joint horizontal aperture is symmetric. The vertical aperture
    // is the intersection, so both sides can cover the output corners.
    const auto smaller = [](float x, float y) { return x < y ? x : y; };
    out.horizontal = smaller(tangents[0][0], tangents[1][1]);
    out.up = smaller(tangents[0][2], tangents[1][2]);
    out.down = smaller(tangents[0][3], tangents[1][3]);
    out.ipd = static_cast<float>(dx);
    out.nearLeft = left.nearM;
    out.nearRight = right.nearM;
    // Keep the change of source away from an aiming reticle.
    out.seam = .5f - .25f*smaller(1.f,tangents[1][0]/out.horizontal);
    Transform(out,a,baseline*.5,out.leftRay,out.leftShift);
    Transform(out,b,baseline*-.5,out.rightRay,out.rightShift);
    out.enabled = 1.f;
    return true;
}
} // namespace dlvr::desktop21
