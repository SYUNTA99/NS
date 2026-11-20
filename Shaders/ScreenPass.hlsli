#ifndef NS_SCREEN_PASS_HLSLI
#define NS_SCREEN_PASS_HLSLI

cbuffer ScreenPassConstants : register(b0)
{
    float2 g_screenSize;
    float2 g_originPixel;
    float3 g_originWorld;
    float  g_originValid;
    float  g_elapsedFrame;
    float  g_totalFrames;
    float  g_progress;
    float  g_scale;
};

Texture2D g_scene : register(t0);
Texture2D<float> g_mask : register(t1);
Texture2D<float> g_sceneDepth : register(t8);
SamplerState g_linear : register(s0);

#endif
