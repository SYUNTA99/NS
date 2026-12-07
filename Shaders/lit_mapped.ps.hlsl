// 法線テクスチャと発光を持つ、 光を受ける面の PS。 光とかすみは lit.ps と同じ
// 法線テクスチャは接線空間で緑が上向き (glTF の決まり)。 D3D の uv の v も glTF と同じく下向きなので、 緑を反転しない
// 発光は ToDisplay の後に足す。 ToDisplay は 1 で頭打ちになるので、 前に足すと光のにじみの閾値 1 を越えない

#include "Common.hlsli"
#include "MappedSurface.hlsli"

Texture2D    diffuse   : register(t0);
Texture2D    normalMap : register(t1);
SamplerState samp      : register(s0);

// 材質の値。 .mat の params に名前で書く。 emissive はメッシュの素材から AssetManager が入れる
cbuffer MaterialParams : register(b2)
{
    float  textureScale = 1.0;           // uv に掛ける
    float  alphaCutoff = 0.0;            // テクスチャの alpha がこれより小さいピクセルは描かない
    float3 emissive = float3(0, 0, 0);   // 線形の発光の色に強さを掛けた値。 1 を越えてよい
};

// 遠くの面が寄るかすみの色と、始まりと終わりの距離 (m)、一番遠い所で色へ寄る割合。 lit.ps と同じ値
static const float3 HAZE_COLOR = float3(0.66, 0.79, 0.81);
static const float  HAZE_START = 100.0;
static const float  HAZE_END = 320.0;
static const float  HAZE_MAX = 0.32;

// 接線空間の法線を世界へ移す。 補間で縮んだ法線と接線を直交に戻してから並べる。
// 接線が 0 か法線と平行で基底を作れない所は、 非数を出さないよう面の法線のまま描く
float3 MappedNormal(float3 worldNormal, float4 worldTangent, float3 tangentNormal)
{
    float3 n = normalize(worldNormal);
    float3 across = worldTangent.xyz - n * dot(worldTangent.xyz, n);
    float acrossLengthSq = dot(across, across);
    if (acrossLengthSq < 1e-12)
    {
        return n;
    }
    float3 t = across * rsqrt(acrossLengthSq);
    float3 b = worldTangent.w * cross(n, t);
    return normalize(tangentNormal.x * t + tangentNormal.y * b + tangentNormal.z * n);
}

float4 PSMain(MappedInterp input) : SV_TARGET
{
    float2 uv = input.uv * textureScale;
    float4 texel = diffuse.Sample(samp, uv);
    if (texel.a < alphaCutoff)
    {
        discard;
    }
    float3 tangentNormal = normalMap.Sample(samp, uv).xyz * 2.0 - 1.0;
    float3 mapped = MappedNormal(input.worldNormal, input.worldTangent, tangentNormal);
    // 光を受ける面の向きと、 足す光は口のファイル SurfaceHooks.hlsli が決める
    float3 normal = SurfaceNormal(input.worldPos, mapped);
    float3 lit = texel.rgb * baseColor * DirectionalLight(normal) +
                 SurfaceAddedLight(input.worldPos, input.worldNormal);
    // 発光は表示の値へ 1/2.2 乗で寄せ、 1 を越えた分を光のにじみに渡す
    float3 glow = pow(max(emissive, 0.0), 1.0 / 2.2);
    float haze = smoothstep(HAZE_START, HAZE_END, distance(input.worldPos, g_cameraPosition)) * HAZE_MAX;
    return float4(lerp(ToDisplay(lit) + glow, HAZE_COLOR, haze), saturate(g_opacity));
}
