// 出来上がった絵の歪みの輪の所を、 輪の内側の絵を引いて外へ押し出したように見せる。 輪の真ん中が一番強く、 縁で 0
// 歪めない画素は元の通り 1 画素ずつ読み、 絵を変えない
// 頂点は fade.vs の全画面三角形で、 画素の位置から UV を出す

#include "ScreenPass.hlsli"

// 大きさは画面の高さに対する割合
cbuffer MaterialParams : register(b2)
{
    float radius = 0.3;
    float push = 0.04;
    float halfWidth = 0.05;
};

float4 PSMain(float4 position : SV_Position) : SV_Target
{
    float4 original = g_scene.Load(int3(position.xy, 0));
    if (g_originValid <= 0.0 || g_mask.Load(int3(position.xy, 0)) > 0.5)
    {
        return original;
    }
    float2 pixel = position.xy;
    float pushPixels = push * g_scale * g_screenSize.y;
    if (pushPixels > 0.0 && halfWidth > 0.0)
    {
        float2 fromCenter = pixel - g_originPixel;
        float distanceFromCenter = length(fromCenter);
        float slot = (distanceFromCenter - radius * g_screenSize.y) / (halfWidth * g_screenSize.y);
        if (abs(slot) < 1.0 && distanceFromCenter > 1.0e-3)
        {
            float crest = 1.0 - slot * slot;
            pixel -= fromCenter / distanceFromCenter * pushPixels * crest * crest;
            return g_scene.Sample(g_linear, pixel / g_screenSize);
        }
    }
    return original;
}
