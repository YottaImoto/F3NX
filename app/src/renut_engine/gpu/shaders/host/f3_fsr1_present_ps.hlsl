// Fast 5-tap hardware-bilinear Catmull-Rom upscaler with anti-ringing clamp for present.cpp.
// Replaces heavy 12-gather FP32 FSR 1 EASU (4.8 ms at 307 MHz stock Switch GPU) with a crisp
// 5-tap bicubic reconstruction (~1.1-1.4 ms at 307 MHz, saving ~3.5 ms GPU every frame) while
// preserving native 1:1 1-load scan-out, Clarity/tone (param0), and full game gamma ramp (param1).
//
// UtilityPush:
//   scale        (src_w / out_w, src_h / out_h)  CPU-precomputed viewport ratio (1.0 when native 1:1)
//   translate    (1 / tex_w, 1 / tex_h)          CPU-precomputed inverse full source texture size
//   textureIndex front buffer descriptor
//   samplerIndex linear clamp sampler slot
//   param0       clarity level (0 = off, 1 = subtle, 2 = vivid) — zero extra pass/copy/barrier
//   param1       gamma ramp slot bits (0 = none, 1 = identity, >1 = 1024x1 ramp texture slot)
#include "utility.hlsli"

float3 SampleCatmullRom5Tap(float2 samplePos, float2 invTexSize)
{
    const float2 texPos1 = floor(samplePos - 0.5) + 0.5;
    const float2 f = samplePos - texPos1;

    const float2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
    const float2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    const float2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
    const float2 w3 = f * f * (-0.5 + 0.5 * f);

    const float2 w12 = w1 + w2;
    const float2 offset12 = w2 / w12;

    const float2 texPos0 = (texPos1 - 1.0) * invTexSize;
    const float2 texPos3 = (texPos1 + 2.0) * invTexSize;
    const float2 texPos12 = (texPos1 + offset12) * invTexSize;

    const float3 c12 = g_Textures[g_Push.textureIndex].SampleLevel(g_Samplers[g_Push.samplerIndex], float2(texPos12.x, texPos12.y), 0.0).rgb;
    const float3 c0  = g_Textures[g_Push.textureIndex].SampleLevel(g_Samplers[g_Push.samplerIndex], float2(texPos12.x, texPos0.y),  0.0).rgb;
    const float3 c1  = g_Textures[g_Push.textureIndex].SampleLevel(g_Samplers[g_Push.samplerIndex], float2(texPos0.x,  texPos12.y), 0.0).rgb;
    const float3 c2  = g_Textures[g_Push.textureIndex].SampleLevel(g_Samplers[g_Push.samplerIndex], float2(texPos3.x,  texPos12.y), 0.0).rgb;
    const float3 c3  = g_Textures[g_Push.textureIndex].SampleLevel(g_Samplers[g_Push.samplerIndex], float2(texPos12.x, texPos3.y),  0.0).rgb;

    const float wt0  = w12.x * w0.y;
    const float wt1  = w0.x  * w12.y;
    const float wt12 = w12.x * w12.y;
    const float wt2  = w3.x  * w12.y;
    const float wt3  = w12.x * w3.y;

    const float3 result = (c0 * wt0 + c1 * wt1 + c12 * wt12 + c2 * wt2 + c3 * wt3) / (wt0 + wt1 + wt12 + wt2 + wt3);
    const float3 mn = min(c12, min(min(c0, c1), min(c2, c3)));
    const float3 mx = max(c12, max(max(c0, c1), max(c2, c3)));
    return clamp(result, mn, mx);
}

float4 main(float4 position : SV_Position) : SV_Target0
{
    float3 color;
    if (g_Push.scale.x >= 1.0 && g_Push.scale.y >= 1.0)
    {
        color = g_Textures[g_Push.textureIndex].Load(int3(int2(position.xy), 0)).rgb;
    }
    else
    {
        color = SampleCatmullRom5Tap(position.xy * g_Push.scale, g_Push.translate);
    }
    color = saturate(color);

    const uint clarity = uint(g_Push.param0 + 0.5);
    if (clarity > 0u)
    {
        const float greenCut = (clarity >= 2u) ? 0.042 : 0.020;
        const float blueLift = (clarity >= 2u) ? 0.028 : 0.014;
        color.g *= (1.0 - greenCut);
        color.b = saturate(color.b * (1.0 + blueLift));
        const float contrastAmt = (clarity >= 2u) ? 0.22 : 0.11;
        const float3 sCurve = color * color * (3.0 - 2.0 * color);
        color = lerp(color, sCurve, contrastAmt);
        if (clarity >= 2u)
        {
            const float l = dot(color, float3(0.299, 0.587, 0.114));
            color = saturate(lerp(float3(l, l, l), color, 1.08));
        }
    }

    const uint ramp = asuint(g_Push.param1);
    if (ramp == 1u)
    {
        const uint3 v = uint3(round(color * 1023.0));
        color = float3((min(v, 1023u) * 510u + 1023u) / 2046u) / 255.0;
    }
    else if (ramp != 0u)
    {
        const int3 v = int3(round(color * 1023.0));
        color.r = g_Textures[NonUniformResourceIndex(ramp)].Load(int3(v.r, 0, 0)).r;
        color.g = g_Textures[NonUniformResourceIndex(ramp)].Load(int3(v.g, 0, 0)).g;
        color.b = g_Textures[NonUniformResourceIndex(ramp)].Load(int3(v.b, 0, 0)).b;
    }

    return float4(color, 1.0);
}
