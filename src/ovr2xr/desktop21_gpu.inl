#pragma once
#include "desktop21.h"
#include "viewer_stereo.h"

namespace dlvr::desktop21 {

// Keep source coordinates local to each eye until the final color lookup.
// In dual mode the primary eye is the right one and both share an atlas.
struct Constants {
    Frame frame;
    float atlas[4];    // selected rect as UV offset, dimensions
    float framing[4];  // NDC scales for bars, picture aspect, blur on
    float inset[4];    // half texel in eye-local UV
    float reproject[16]; // previous unjittered VP * inverse(current VP)
    float motion[4];     // running and object exposures, near plane, matched scene
    float geometry[4];   // scene width, height and jitter in eye UV
    StereoProjection stereo{};
    float leftAtlas[4]{}, leftGeometry[4]{}, leftReproject[16]{};
    float focus[4]{.5f,.5f,.075f,.345f}; // X/Y within picture, sharp radius and feather / picture height
};
static_assert(sizeof(Constants) == 28 * 16, "Check desktop shader layout");

inline constexpr char kPixelSource[] = R"HLSL(
Texture2D sourceEye : register(t0);
Texture2D<float2> objectVelocity : register(t1);
Texture2D<float> sceneDepth : register(t2);
Texture2D<float2> leftVelocity : register(t3);
Texture2D<float> leftDepth : register(t4);
SamplerState linearFilter : register(s0);
cbuffer Viewer : register(b0) {
    float4 ray[3];
    float4 blur[3];
    float4 atlas;
    float4 framing;
    float4 inset;
    row_major float4x4 reproject;
    float4 motion;
    float4 geometry;
    float4 stereo, eyeInfo;
    float4 leftRay, rightRay, leftShift, rightShift;
    float4 leftAtlas, leftGeometry;
    row_major float4x4 leftReproject;
    float4 focus;
};

float3 sampleEye(float2 p, bool useLeft) {
    float4 rect = useLeft ? leftAtlas : atlas;
    float2 uv = rect.xy + rect.zw * clamp(p, inset.xy, 1.0 - inset.xy);
    return sourceEye.SampleLevel(linearFilter, uv, 0).rgb;
}

int3 scenePixel(float2 p, bool useLeft) {
    float4 g = useLeft ? leftGeometry : geometry;
    return int3(int2(clamp((p + g.zw) * g.xy, 0.0, g.xy - 1.0)), 0);
}

float readDepth(float2 p, bool useLeft) {
    int3 pixel = scenePixel(p, useLeft);
    return useLeft ? leftDepth.Load(pixel) : sceneDepth.Load(pixel);
}

bool inside(float2 p) {
    return all(p >= inset.xy) && all(p <= 1.0 - inset.xy);
}

// Find the image point whose surface projects back to this midpoint ray.
// The first lookup assumes infinity. Refine using the displaced depth,
// then test the return error against a source pixel. Do not drag the edge
// of a near weapon across an area that only the opposite eye can see.
struct Hit {
    float2 uv;
    float z;
    float error;
};
Hit traceEye(float2 p, bool useLeft) {
    float4 shift = useLeft ? leftShift : rightShift;
    float nearM = useLeft ? eyeInfo.y : eyeInfo.z;
    float2 scale = (shift.xy - p*shift.z) / nearM;
    float2 size = useLeft ? leftGeometry.xy : geometry.xy;
    Hit h;
    h.uv = p;
    h.z = 0;
    h.error = 1e6;
    // Coverage is a pixel footprint. sampleEye clamps the final lookup
    // to half a texel so filtering never borrows from the other eye.
    [branch] if (all(p >= 0) && all(p <= 1)) {
        float a = readDepth(p,useLeft);
        if (!(a >= 0 && a <= 1)) return h;
        float2 u = p + scale*max(0,a-shift.w);
        float b = readDepth(u,useLeft);
        if (!(b >= 0 && b <= 1)) return h;
        float2 v = p + scale*max(0,b-shift.w);
        float2 diff = abs((v-u)*size);
        float err = max(diff.x,diff.y);
        [branch] if (err > 0.5 && inside(v)) {
            float c = readDepth(v,useLeft);
            if (!(c >= 0 && c <= 1)) return h;
            diff = abs((p + scale*max(0,c-shift.w) - v)*size);
            // A foreground/background cycle means a disocclusion. If both
            // views fail here, keep the farther sample instead of a ghost.
            if (max(diff.x,diff.y) < err || c < b) {
                u = v;
                b = c;
                err = max(diff.x,diff.y);
            }
        }
        if (all(u >= 0) && all(u <= 1)) {
            h.uv = u;
            h.z = b;
            h.error = err;
        }
    }
    return h;
}

float3 renderHit(float2 center, float depth, float2 turn, float edge, bool useLeft) {
    float3 color = sampleEye(center,useLeft);
    [branch] if (edge > 0 && (framing.w > 0 || motion.w > 0)) {
        float2 delta = turn;
        [branch] if (motion.w > 0) {
            if (stereo.x == 0) depth = readDepth(center,false);
            if (depth > 0 && depth <= 1.0) {
                float2 travel = 0;
                [branch] if (motion.x > 0) {
                    // Subtract rotation at infinity so turning can be
                    // adjusted independently of camera translation.
                    float2 eyeNdc = center * float2(2,-2) + float2(-1,1);
                    float4x4 xform = useLeft ? leftReproject : reproject;
                    float4 farPos = mul(xform, float4(eyeNdc, 0, 1));
                    float4 prev = mul(xform, float4(eyeNdc, depth, 1));
                    if (farPos.w > 1e-5 && prev.w > 1e-5) {
                        float2 shift = (farPos.xy / farPos.w - prev.xy / prev.w) * float2(0.5,-0.5);
                        if (all(abs(shift) < 0.25)) travel += shift * motion.x;
                    }
                }
                [branch] if (motion.y > 0) {
                    int3 pixel = scenePixel(center,useLeft);
                    float2 velocity = useLeft ? leftVelocity.Load(pixel) : objectVelocity.Load(pixel);
                    if (all(abs(velocity) < 0.25)) travel += velocity * motion.y;
                }
                float nearM = useLeft ? eyeInfo.y : motion.z;
                delta += travel * smoothstep(1.15, 1.55, nearM / depth);
            }
        }
        delta *= edge * min(1.0, 0.08 / max(length(delta), 1e-5));
        [branch] if (any(abs(delta) > inset.xy)) {
            float weight = 1;
            [unroll] for (int i = -2; i <= 2; ++i) {
                if (i == 0) continue;
                float t = i * 0.5;
                float2 tap = center + t * delta;
                if (inside(tap)) {
                    [branch] if (motion.w > 0 || stereo.x > 0) {
                        float z = readDepth(tap,useLeft);
                        if (!(abs(z - depth) <= 0.25 * max(depth, 1e-6))) continue;
                    }
                    float w = 1.0 - 0.35 * abs(t);
                    color += w * sampleEye(tap,useLeft);
                    weight += w;
                }
            }
            color /= weight;
        }
    }
    return color;
}

float4 main(float4 position : SV_Position, float4 tint : COLOR0, float2 uv : TEXCOORD0) : SV_Target {
    float2 ndc = (uv - 0.5) * float2(2, -2) * framing.xy;
    if (any(abs(ndc) > 1.0)) return float4(0,0,0,1);
    float2 picture = ndc * float2(0.5,-0.5) + 0.5;
    float radius = length((picture - focus.xy)*float2(framing.z,1));
    float edge = focus.w > 0 ? smoothstep(focus.z,focus.z+max(focus.w,1e-6),radius) :
                 (focus.z == 0 || radius > focus.z ? 1.0 : 0.0);
    float3 screenRay = float3(ndc, 1);
    float3 q = float3(dot(ray[0].xyz, screenRay), dot(ray[1].xyz, screenRay), dot(ray[2].xyz, screenRay));
    float2 center = q.xy / max(q.z, 1e-5);
    float3 tip = q + float3(dot(blur[0].xyz, screenRay), dot(blur[1].xyz, screenRay), dot(blur[2].xyz, screenRay));
    float2 turn = center - tip.xy / max(tip.z, 1e-5);
    [branch] if (stereo.x == 0) return float4(renderHit(center,0,turn,edge,false) * tint.rgb, 1);

    Hit l = traceEye(center*leftRay.xy + leftRay.zw,true);
    Hit r = traceEye(center*rightRay.xy + rightRay.zw,false);
    bool validL = l.error <= 1.5, validR = r.error <= 1.5;
    float il = max(0,l.z-leftShift.w) / eyeInfo.y;
    float ir = max(0,r.z-rightShift.w) / eyeInfo.z;
    float nearest = max(il,ir);
    bool agree = abs(il-ir) <= 0.04 * max(nearest,0.01);
    float d = center.x - eyeInfo.w;
    bool useLeft = d < 0;
    if (validL != validR) useLeft = validL;
    else if (!validL) useLeft = l.error == r.error ? useLeft : l.error < r.error;
    else if (!agree) useLeft = il > ir;
    // Blend only matching distant surfaces inside a narrow band. This
    // also blends each eye's own motion without averaging motion vectors.
    [branch] if (abs(d) < 0.035 && validL && validR && agree && nearest < 0.5) {
        float3 a = renderHit(l.uv,l.z,turn*leftRay.xy,edge,true);
        float3 b = renderHit(r.uv,r.z,turn*rightRay.xy,edge,false);
        return float4(lerp(a,b,smoothstep(-0.035,0.035,d)) * tint.rgb, 1);
    }
    float2 pixel = useLeft ? l.uv : r.uv;
    float z = useLeft ? l.z : r.z;
    float2 scale = useLeft ? leftRay.xy : rightRay.xy;
    return float4(renderHit(pixel,z,turn*scale,edge,useLeft) * tint.rgb, 1);
}
)HLSL";

} // namespace dlvr::desktop21
