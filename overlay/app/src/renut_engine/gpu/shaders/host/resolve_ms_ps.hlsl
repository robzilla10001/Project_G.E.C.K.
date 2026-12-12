// fo3 (2026-11-07): a 4x multisampled colour resolve drawn instead of blitted (draw.cpp, DrawResolveMs). deko3d resolves a region with
// the 2D engine, which needs the whole GPU idle before and after it (plume_deko3d_commands.cpp resolveTextureRegion); a draw is ordered
// like any other and overlaps the work around it. The Xenos resolve averages the samples: so does this (the same box filter as the blit).
// The destination pixel plus g_Push.translate is the source texel. present_vs draws the fullscreen triangle.
#define UTILITY_OWN_TEXTURE_TABLE
#include "utility.hlsli"

Texture2DMS<float4> g_Tex[] : register(t0, space0);

float4 main(float4 position : SV_Position) : SV_Target0
{
    const int2 texel = int2(position.xy) + int2(g_Push.translate);
    const uint index = NonUniformResourceIndex(g_Push.textureIndex);
    float4 sum = g_Tex[index].Load(texel, 0);
    sum += g_Tex[index].Load(texel, 1);
    sum += g_Tex[index].Load(texel, 2);
    sum += g_Tex[index].Load(texel, 3);
    return sum * 0.25;
}
