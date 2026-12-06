// UI 画像の VS。 頂点バッファを使わず SV_VertexID から矩形 (三角形 2 枚) を生成する
// 矩形は CPU 側で clip 空間へ変換済みの値を cbuffer で受け取り、 Draw(6) で 1 枚描く
// テクスチャ座標は矩形の角から g_uvRect の範囲へ線形に割り当てる

cbuffer UiImageCB : register(b0)
{
    float4 g_rect;    // clip 空間の左上の x と y、幅と高さ。高さは画面下方向の量
    float4 g_uvRect;  // 左上の u と v、右下の u と v
    float4 g_tint;
    float g_flash;    // PS だけが使う。cbuffer の並びを PS とそろえる
    float3 g_padding;
};

struct VSOut
{
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
};

VSOut VSMain(uint vertexId : SV_VertexID)
{
    static const float2 k_Corners[6] = {
        float2(0.0, 0.0), float2(1.0, 0.0), float2(0.0, 1.0),
        float2(1.0, 0.0), float2(1.0, 1.0), float2(0.0, 1.0)
    };
    float2 corner = k_Corners[vertexId];

    VSOut output;
    // clip 空間は y が上向きなので、 下方向の高さは引き算で進める
    output.pos = float4(g_rect.x + corner.x * g_rect.z, g_rect.y - corner.y * g_rect.w, 0.0, 1.0);
    output.uv = lerp(g_uvRect.xy, g_uvRect.zw, corner);
    return output;
}
