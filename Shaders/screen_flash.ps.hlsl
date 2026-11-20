#include "ScreenPass.hlsli"

cbuffer MaterialParams : register(b2)
{
    float4 color = float4(1.0, 1.0, 1.0, 1.0);
    float alpha = 0.5;
};

float4 PSMain(float4 position : SV_Position) : SV_Target
{
    float4 original = g_scene.Load(int3(position.xy, 0));
    return lerp(original, float4(color.rgb, 1.0), saturate(alpha * color.a * g_scale));
}
