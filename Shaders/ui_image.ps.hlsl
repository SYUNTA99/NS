// UI 画像の PS。 t0 を s0 で読んだ色に UiImageCB の g_tint を掛け、 g_flash の割合だけ白へ寄せて、 アルファブレンドで描画済みの絵に重ねる

cbuffer UiImageCB : register(b0)
{
    float4 g_rect;
    float4 g_uvRect;
    float4 g_tint;
    float g_flash;    // 掛けた後の色を白へ寄せる割合 (0〜1)。不透明度は変えない
    float3 g_padding;
};

Texture2D t0 : register(t0);
SamplerState s0 : register(s0);

struct PSIn
{
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
};

float4 PSMain(PSIn input) : SV_Target
{
    float4 color = t0.Sample(s0, input.uv) * g_tint;
    return float4(lerp(color.rgb, float3(1.0, 1.0, 1.0), g_flash), color.a);
}
