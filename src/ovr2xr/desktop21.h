// Monitor-only rotational reprojection. No render poses, eye textures, or
// player state are modified. Input orientation uses the OpenXR -Z view axis.
#pragma once
#include <cmath>

namespace dlvr::desktop21 {

struct Settings {
    bool enabled = true;
    int smoothPct = 50;
    int fovDeg = 90;
    int blurPct = 0;
    int runPct = 55;
    int objectPct = 35;
    bool horizon = false;
    bool wide = true;
};
inline Settings tuning{};

struct Quat { float x, y, z, w; };

// Three float4 rows per transform for the D3D11 constant buffer. Dot xyz with
// (NDC x, NDC y, 1), +Y up. Divide xy by z to get top-left-origin UV within
// the selected eye. Project ray + blur the same way for the shutter endpoint.
struct Frame {
    float ray[3][4]{};
    float blur[3][4]{};
};
static_assert(sizeof(Frame) == 6 * 4 * sizeof(float), "Viewer constants must match HLSL");

namespace detail {

constexpr double rad = 0.01745329251994329577;
inline double Min(double a, double b) { return a < b ? a : b; }
inline double Limit(double x, double lo, double hi) { return x < lo ? lo : (x > hi ? hi : x); }

struct Vec {
    double x{}, y{}, z{};
    Vec operator+(Vec b) const { return {x+b.x, y+b.y, z+b.z}; }
    Vec operator*(double f) const { return {x*f,y*f,z*f}; }
    Vec Cross(Vec b) const { return {y*b.z-z*b.y, z*b.x-x*b.z, x*b.y-y*b.x}; }
    double Dot(Vec b) const { return x*b.x+y*b.y+z*b.z; }
    double Length() const { return std::sqrt(Dot(*this)); }
};

// Double precision keeps slow pans stable even for nearly equal orientations.
struct Rotation {
    Vec v{};
    double w = 1;
    Rotation Inverse() const { return {v * -1., w}; }
    Rotation operator*(Rotation b) const
    {
        return {b.v*w + v*b.w + v.Cross(b.v), w*b.w - v.Dot(b.v)};
    }
    Vec Rotate(Vec p) const { return p + v.Cross(p*w + v.Cross(p))*2.; }
    double Norm2() const { return w*w + v.Dot(v); }
    Rotation Unit() const
    {
        const double inv = 1. / std::sqrt(Norm2());
        return {v*inv, w*inv};
    }
    Rotation Shortest() const { return w < 0 ? Rotation{v * -1., -w} : *this; }
    double Angle() const { return 2. * std::atan2(v.Length(), std::abs(w)); }
    static Rotation Axis(Vec axis, double angle)
    {
        return {axis * std::sin(.5*angle), std::cos(.5*angle)};
    }
};

inline Rotation Slerp(Rotation a, Rotation b, double t)
{
    const Rotation delta = (a.Inverse()*b).Shortest();
    const double length = delta.v.Length();
    if (length < 1.e-12) { return a; }
    const double half = std::atan2(length, delta.w)*t;
    return (a * Rotation{delta.v*(std::sin(half)/length), std::cos(half)}).Unit();
}

struct Frustum {
    double left, right, up, down, x, y;

    // The four corner tests suffice for the whole projective quad when all
    // its depths are positive. Leave a small bilinear sampling guard.
    bool Fits(Rotation q) const
    {
        constexpr double guard = .997;
        for (int i=0; i<4; ++i) {
            const Vec p = q.Rotate({(i&1) ? x : -x, (i&2) ? y : -y, -1.});
            const double z = -p.z * guard;
            if (!(z > .0001 && p.x >= -left*z && p.x <= right*z &&
                  p.y >= -down*z && p.y <= up*z)) { return false; }
        }
        return true;
    }

    Rotation Bounded(Rotation good, Rotation desired) const
    {
        if (Fits(desired)) { return desired; }
        double lo = 0., hi = 1.;
        Rotation best = good;
        for (int i=0; i<15; ++i) {
            const double t = .5*(lo+hi);
            const Rotation trial = Slerp(good,desired,t);
            if (Fits(trial)) { lo=t; best=trial; }
            else { hi=t; }
        }
        return best;
    }

    void Project(Rotation q, float (&rows)[3][4]) const
    {
        const Vec basis[] = {{x,0,0},{0,y,0},{0,0,-1}};
        for (int i=0; i<3; ++i) {
            const Vec p = q.Rotate(basis[i]);
            const double z = -p.z;
            rows[0][i] = static_cast<float>((p.x + left*z)/(left+right));
            rows[1][i] = static_cast<float>((up*z - p.y)/(up+down));
            rows[2][i] = static_cast<float>(z);
        }
    }
};

inline Rotation Level(Rotation view)
{
    // Undo only roll. The horizontal direction is undefined looking straight
    // up or down, so fade this correction near either vertical pole.
    const double ry = view.Rotate({1,0,0}).y;
    const double uy = view.Rotate({0,1,0}).y;
    const double fade = Limit((std::sqrt(ry*ry+uy*uy)-.04)/.12, 0., 1.);
    return Rotation::Axis({0,0,1}, fade * std::atan2(-ry,uy));
}

} // namespace detail

struct Viewer {
    void Reset() { *this = Viewer{}; }
    bool Continuous() const { return continuous_; }

    bool Update(Frame& out, const Settings& cfg, Quat pose, double timeSeconds,
                float left, float right, float up, float down, float aspect)
    {
        using namespace detail;
        out = {};
        Rotation eye{{pose.x,pose.y,pose.z},pose.w};
        const auto tangent = [](float t) { return t > .001f && t < 32.f; };
        if (!cfg.enabled || !std::isfinite(timeSeconds) || !(eye.Norm2() > 1.e-8 && eye.Norm2() < 1.e8) ||
            !tangent(left) || !tangent(right) || !tangent(up) || !tangent(down) || !tangent(aspect)) {
            Reset();
            return false;
        }
        eye = eye.Unit();

        const double s = Limit(cfg.smoothPct,0.,100.)*.01;
        const double margin = s > 0 ? .04 + .06*s : (cfg.horizon ? .05 : 0.);
        const double available = Min(Min(left,right),Min(up,down)*aspect) * .996 * (1. - margin);
        const double x = Min(std::tan(.5*rad*Limit(cfg.fovDeg,50.,120.)),available);
        const Frustum fr{left,right,up,down,x,x/aspect};
        const double dt = timeSeconds - lastTime_;
        const double angle = (source_.Inverse()*eye).Angle();
        const bool snap = !valid_ || dt < 0 || dt > .100 || angle > 25.*rad ||
            (dt == 0 && angle > 1.e-6) || cfg.wide != lastCfg_.wide || cfg.fovDeg != lastCfg_.fovDeg ||
            cfg.smoothPct != lastCfg_.smoothPct || cfg.horizon != lastCfg_.horizon ||
            left != previous_.left || right != previous_.right || up != previous_.up ||
            down != previous_.down || aspect != aspect_;
        continuous_ = !snap;
        if (snap || s == 0.) {
            lead_ = smooth_ = eye;
        } else {
            // Bound both stages and feed back their actual results. A fast pan
            // must not store up lag that is released after reaching the margin.
            const double tau = .040 + .760*s*s;
            const auto filter = [&](Rotation a, Rotation b, double part) {
                const Rotation want = Slerp(a,b,1.-std::exp(-dt/(tau*part)));
                return (eye * fr.Bounded({},eye.Inverse()*want)).Unit();
            };
            lead_ = filter(lead_,eye,.2);
            smooth_ = filter(smooth_,lead_,.8);
        }

        Rotation relative = s > 0. && !snap ? (eye.Inverse()*smooth_).Unit() : Rotation{};
        if (cfg.horizon) {
            const Rotation target = relative.Inverse()*fr.Bounded(relative,relative*Level(smooth_));
            const Rotation correction = snap ? target : Slerp(level_,target,1.-std::exp(-dt/.085));
            const Rotation result = fr.Bounded(relative,relative*correction);
            level_ = (relative.Inverse()*result).Unit();
            relative = result;
        } else {
            level_ = {};
        }
        fr.Project(relative,out.ray);

        // Derive the blur from the displayed orientation, never the raw HMD
        // jitter that the two filters above already removed.
        const Rotation view = (eye*relative).Unit();
        if (snap || cfg.blurPct <= 0 || lastCfg_.blurPct <= 0) {
            velocity_ = {};
        } else if (dt > .0001) {
            const Rotation delta = (display_.Inverse()*view).Shortest();
            const double len = delta.v.Length();
            const Vec speed = len > 1.e-12 ? delta.v*(delta.Angle()/(len*dt)) : Vec{};
            const double retain = std::exp(-dt/.025);
            velocity_ = delta.Inverse().Rotate(velocity_)*retain + speed*(1.-retain);
        }
        const double omega = velocity_.Length();
        if (omega > .03 && cfg.blurPct > 0) {
            const double ramp = Limit((omega-.03)/.05,0.,1.);
            const double shutter = .036*Limit(cfg.blurPct,0.,100.)*.01;
            const double half = Min(4.5*rad,.5*omega*shutter*ramp);
            const Rotation end = relative*Rotation::Axis(velocity_*(1./omega),half);
            fr.Project(end,out.blur);
            for (int i=0; i<3; ++i) {
                for (int j=0; j<3; ++j) { out.blur[i][j] -= out.ray[i][j]; }
            }
        }
        valid_=true;
        lastTime_=timeSeconds;
        aspect_=aspect;
        lastCfg_=cfg;
        previous_=fr;
        source_=eye;
        display_=view;
        return true;
    }

private:
    bool valid_{}, continuous_{};
    double lastTime_{};
    float aspect_{};
    Settings lastCfg_{};
    detail::Frustum previous_{};
    detail::Rotation source_{}, lead_{}, smooth_{}, level_{}, display_{};
    detail::Vec velocity_{};
};

} // namespace dlvr::desktop21
