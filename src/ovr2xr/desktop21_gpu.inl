#pragma once
#include "desktop21.h"

namespace dlvr::desktop21 {

// Keep all source coordinates local to the selected eye through reprojection
// and blur. Only the final lookup sees the stereo texture.
struct Constants {
    Frame frame;
    float atlas[4];    // selected rect as UV offset, dimensions
    float framing[4];  // NDC scales for bars, picture aspect, blur on
    float inset[4];    // half texel in eye-local UV
    float reproject[16]; // previous unjittered VP * inverse(current VP)
    float motion[4];     // running and object exposures, near plane, matched scene
    float geometry[4];   // scene width, height and jitter in eye UV
};
static_assert(sizeof(Constants) == 15 * 16, "Check desktop shader layout");

inline constexpr char kPixelSource[] = R"HLSL(
Texture2D sourceEye : register(t0);
Texture2D<float2> objectVelocity : register(t1);
Texture2D<float> sceneDepth : register(t2);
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
};

float3 sampleEye(float2 p) {
    float2 uv = atlas.xy + atlas.zw * clamp(p, inset.xy, 1.0 - inset.xy);
    return sourceEye.SampleLevel(linearFilter, uv, 0).rgb;
}

int3 scenePixel(float2 p) {
    return int3(int2(clamp((p + geometry.zw) * geometry.xy, 0.0, geometry.xy - 1.0)), 0);
}

float4 main(float4 position : SV_Position, float4 tint : COLOR0, float2 uv : TEXCOORD0) : SV_Target {
    float2 ndc = (uv - 0.5) * float2(2, -2) * framing.xy;
    if (any(abs(ndc) > 1.0)) return float4(0,0,0,1);
    float3 screenRay = float3(ndc, 1);
    float3 q = float3(dot(ray[0].xyz, screenRay), dot(ray[1].xyz, screenRay), dot(ray[2].xyz, screenRay));
    float2 center = q.xy / max(q.z, 1e-5);
    float3 color = sampleEye(center);
    [branch] if (framing.w > 0 || motion.w > 0) {
        float3 tip = q + float3(dot(blur[0].xyz, screenRay), dot(blur[1].xyz, screenRay), dot(blur[2].xyz, screenRay));
        // A forward change in gaze moves the displayed image the opposite way.
        float2 delta = center - tip.xy / max(tip.z, 1e-5);
        float depth = 0;
        [branch] if (motion.w > 0) {
            int3 pixel = scenePixel(center);
            depth = sceneDepth.Load(pixel);
            if (depth > 0 && depth <= 1.0) {
                float2 travel = 0;
                // Reversed-Z depth zero is a direction at infinity. Subtract
                // its rotation so turning can be controlled independently.
                float2 eyeNdc = center * float2(2,-2) + float2(-1,1);
                float4 farPos = mul(reproject, float4(eyeNdc, 0, 1));
                float4 prev = mul(reproject, float4(eyeNdc, depth, 1));
                if (farPos.w > 1e-5 && prev.w > 1e-5) {
                    float2 shift = (farPos.xy / farPos.w - prev.xy / prev.w) * float2(0.5,-0.5);
                    if (all(abs(shift) < 0.25)) travel += shift * motion.x;
                }
                // RT3 supplies the object component before DLSS camera correction.
                float2 velocity = objectVelocity.Load(pixel);
                if (all(abs(velocity) < 0.25)) travel += velocity * motion.y;
                delta += travel * smoothstep(1.15, 1.55, motion.z / depth);
            }
        }
        float edge = smoothstep(0.075, 0.42, length(ndc * float2(framing.z, 1) * 0.5));
        delta *= edge * min(1.0, 0.08 / max(length(delta), 1e-5));
        // Skip subpixel motion and keep the middle of the picture sharp.
        [branch] if (any(abs(delta) > inset.xy)) {
            float weight = 1;
            [unroll] for (int i = -2; i <= 2; ++i) {
                if (i == 0) continue;
                float t = i * 0.5;
                float2 tap = center + t * delta;
                if (all(tap >= inset.xy) && all(tap <= 1.0 - inset.xy)) {
                    // Reject taps across silhouettes, including foreground hands.
                    [branch] if (motion.w > 0) {
                        float z = sceneDepth.Load(scenePixel(tap));
                        if (!(abs(z - depth) <= 0.25 * max(depth, 1e-6))) continue;
                    }
                    float w = 1.0 - 0.35 * abs(t);
                    color += w * sampleEye(tap);
                    weight += w;
                }
            }
            color /= weight;
        }
    }
    return float4(color * tint.rgb, 1);
}
)HLSL";

} // namespace dlvr::desktop21
