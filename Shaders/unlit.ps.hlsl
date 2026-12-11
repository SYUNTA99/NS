// 光を受けない単色の PS。 光を掛けず baseColor をそのまま出力する
// テクスチャを sampling しないので texture を持たない .mat でも黒くならない
// 出力 alpha は描く 1 回ごとの不透明度 g_opacity。 混ぜ方が Alpha の描画 (残像の写し) だけが効かせる

#include "Common.hlsli"

// 材質の値。 .mat の params に名前で書く
cbuffer MaterialParams : register(b2)
{
    float3 fixedColor = float3(1.0, 1.0, 1.0); // useFixedColor の時に出す色
    bool useFixedColor = false;                // アクターの色を無視する。 読めないマテリアルをピンクのままにする missing.mat が使う
    float overflowGlow = 0.0;                  // 色の 1 を超えた分に掛け、S 字を通さずに足す倍率。 1 以下の色は変わらず、超えた分だけがブルームでにじむ
    float edgeDarken = 0.0;                    // 視線と横向きの面の色を下げる割合。 0 で一様、1 で輪郭が黒。 球の電球の芯だけを白く飛ばす
};

float4 PSMain(SurfaceInterp input) : SV_TARGET
{
    float3 color = baseColor;
    if (useFixedColor)
    {
        color = fixedColor;
    }
    if (edgeDarken > 0.0)
    {
        float facing = saturate(dot(normalize(input.worldNormal), normalize(g_cameraPosition - input.worldPos)));
        color *= lerp(1.0 - edgeDarken, 1.0, facing * facing);
    }
    float3 display = ToDisplay(color) + max(color - 1.0, 0.0) * overflowGlow;
    return float4(ApplyHaze(display, input.worldPos), saturate(g_opacity));
}
