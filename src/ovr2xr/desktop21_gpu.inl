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
};
static_assert(sizeof(Constants) == 9 * 16, "Check desktop shader layout");

inline constexpr char kPixelSource[] = R"HLSL(
Texture2D sourceEye : register(t0);
SamplerState linearFilter : register(s0);
cbuffer Viewer : register(b0) {
    float4 ray[3];
    float4 blur[3];
    float4 atlas;
    float4 framing;
    float4 inset;
};

float3 sampleEye(float2 p) {
    float2 uv = atlas.xy + atlas.zw * clamp(p, inset.xy, 1.0 - inset.xy);
    return sourceEye.SampleLevel(linearFilter, uv, 0).rgb;
}

float4 main(float4 position : SV_Position, float4 tint : COLOR0, float2 uv : TEXCOORD0) : SV_Target {
    float2 ndc = (uv - 0.5) * float2(2, -2) * framing.xy;
    if (any(abs(ndc) > 1.0)) return float4(0,0,0,1);
    float3 screenRay = float3(ndc, 1);
    float3 q = float3(dot(ray[0].xyz, screenRay), dot(ray[1].xyz, screenRay), dot(ray[2].xyz, screenRay));
    float2 center = q.xy / max(q.z, 1e-5);
    float3 color = sampleEye(center);
    [branch] if (framing.w > 0) {
        float3 tip = q + float3(dot(blur[0].xyz, screenRay), dot(blur[1].xyz, screenRay), dot(blur[2].xyz, screenRay));
        float2 delta = tip.xy / max(tip.z, 1e-5) - center;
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
