// fo3 (2026-11-07): resolve_ms_ps.hlsl for a 2x multisampled source (see there).
#define UTILITY_OWN_TEXTURE_TABLE
#include "utility.hlsli"

Texture2DMS<float4> g_Tex[] : register(t0, space0);

float4 main(float4 position : SV_Position) : SV_Target0
{
    const int2 texel = int2(position.xy) + int2(g_Push.translate);
    const uint index = NonUniformResourceIndex(g_Push.textureIndex);
    return (g_Tex[index].Load(texel, 0) + g_Tex[index].Load(texel, 1)) * 0.5;
}
