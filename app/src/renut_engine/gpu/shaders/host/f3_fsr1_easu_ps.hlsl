// AMD FidelityFX Super Resolution 1, EASU pass for UI upscale (ui_scale.cpp).
// Ported from FNV-NX v1.1 (MIT-licensed AMD ffx_fsr1).
#include "utility.hlsli"

#define A_GPU 1
#define A_HLSL 1
#define FSR_EASU_F 1
#include "ffx_fsr1/ffx_a.h"
#include "ffx_fsr1/ffx_fsr1.h"

AF4 FsrEasuRF(AF2 uv)
{
    return g_Textures[g_Push.textureIndex].GatherRed(g_Samplers[g_Push.samplerIndex], uv);
}

AF4 FsrEasuGF(AF2 uv)
{
    return g_Textures[g_Push.textureIndex].GatherGreen(g_Samplers[g_Push.samplerIndex], uv);
}

AF4 FsrEasuBF(AF2 uv)
{
    return g_Textures[g_Push.textureIndex].GatherBlue(g_Samplers[g_Push.samplerIndex], uv);
}

float4 main(float4 position : SV_Position, float2 uv : TEXCOORD0) : SV_Target0
{
    // Full-viewport FsrEasuCon, precomputed on CPU by ui_scale.cpp (zero per-pixel divisions).
    const float2 inv = g_Push.scale;
    const uint4 con0 = asuint(float4(g_Push.translate, g_Push.param0, g_Push.param1));
    const uint4 con1 = asuint(float4(inv, inv.x, -inv.y));
    const uint4 con2 = asuint(float4(-inv.x, 2.0 * inv.y, inv.x, 2.0 * inv.y));
    const uint4 con3 = asuint(float4(0.0, 4.0 * inv.y, 0.0, 0.0));
    AF3 color;
    FsrEasuF(color, AU2(position.xy), con0, con1, con2, con3);
    const float alpha = g_Textures[g_Push.textureIndex].SampleLevel(g_Samplers[g_Push.samplerIndex], uv, 0).a;
    return float4(color, alpha);
}
