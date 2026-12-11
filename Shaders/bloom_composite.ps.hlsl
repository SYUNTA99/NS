// 世界の絵ににじみを足し、画面へ出せる 1 までに丸める
// 足す強さが 0 の時は段を作り直さないので読まない。前に残った値が無限大なら 0 倍しても非数になる

#include "bloom.hlsli"

Texture2D g_scene : register(t1);

// 丸め始める明るさ。これより暗い色は変えず、上は 1 へ近づくだけで届かない
static const float TONE_SHOULDER_START = 0.82;
// 1 を超えた明るさが、始まりの値から終わりの値までの間で白へ寄る。電球の芯が琥珀のまま鈍らず、白く光って見える
static const float TONE_WHITE_BLEND_START = 1.5;
static const float TONE_WHITE_BLEND_END = 5.0;
static const float TONE_WHITE_BLEND_MAX = 0.4;
// 丸めで薄まる色を戻す彩度の倍率
static const float TONE_SATURATION = 1.08;
// 暗い所を夕方の藍へ持ち上げる色と量。影が黒く濁らないようにする
static const float3 TONE_SHADOW_TINT = float3(0.157, 0.216, 0.376);
static const float TONE_SHADOW_TINT_AMOUNT = 0.06;
static const float TONE_SHADOW_RANGE = 0.35;

float3 Shoulder(float3 color)
{
    float3 over = max(color - TONE_SHOULDER_START, 0.0);
    float range = 1.0 - TONE_SHOULDER_START;
    float3 rolled = TONE_SHOULDER_START + range * (1.0 - exp(-over / range));
    return color < TONE_SHOULDER_START ? color : rolled;
}

float3 ToneMap(float3 color)
{
    color = max(color, 0.0);
    float brightest = max(color.r, max(color.g, color.b));
    float whiteBlend = smoothstep(TONE_WHITE_BLEND_START, TONE_WHITE_BLEND_END, brightest) * TONE_WHITE_BLEND_MAX;
    color = lerp(color, brightest.xxx, whiteBlend);
    color = Shoulder(color);
    float luminance = dot(color, float3(0.2126, 0.7152, 0.0722));
    color = max(lerp(luminance.xxx, color, TONE_SATURATION), 0.0);
    float shadow = 1.0 - smoothstep(0.0, TONE_SHADOW_RANGE, luminance);
    return color + TONE_SHADOW_TINT * shadow * TONE_SHADOW_TINT_AMOUNT;
}

// 元の絵は 1 画素ずつ読み、にじみを足してから明るさを丸める
float4 PSMain(float4 position : SV_Position) : SV_Target
{
    float2 uv = DestinationUv(position);
    float3 color = g_scene.Load(int3(position.xy, 0)).rgb;
    if (g_intensity > 0.0)
    {
        color += SampleTent(uv) * g_intensity;
    }
    return float4(saturate(ToneMap(color)), 1.0);
}
