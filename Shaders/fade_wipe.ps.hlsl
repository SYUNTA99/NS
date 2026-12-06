// 全画面ワイプの PS。 g_direction の向きへ進む境界の手前側を g_color で覆う。 アルファブレンドで描画済みシーンに重ねる
// 覆う時 (g_leaving = 0) は進み 0 で何も覆わず、 進み 1 で全部を覆う
// 抜ける時 (g_leaving = 1) は進み 0 で全部を覆い、 進み 1 で何も覆わない。 黒は覆った時と同じ向きへ出ていく

cbuffer FadeWipeCB : register(b0)
{
    float4 g_color;
    float2 g_screenSize;
    float2 g_direction;
    float  g_progress;
    float  g_softPixels;
    float  g_leaving;
    float  g_padding;
};

float4 PSMain(float4 position : SV_Position) : SV_Target
{
    // 画面の四隅を進む向きへ射影し、 画面が向きの上で占める範囲を求める
    float cornerA = 0.0;
    float cornerB = g_screenSize.x * g_direction.x;
    float cornerC = g_screenSize.y * g_direction.y;
    float cornerD = cornerB + cornerC;
    float nearest = min(min(cornerA, cornerB), min(cornerC, cornerD));
    float farthest = max(max(cornerA, cornerB), max(cornerC, cornerD));
    float span = max(farthest - nearest, 1.0);

    // 0 が画面の一番手前の角、 1 が一番奥の角
    float along = (dot(position.xy, g_direction) - nearest) / span;
    float soft = max(g_softPixels / span, 1.0e-4);

    float coverage;
    if (g_leaving < 0.5)
    {
        // 境界は 0 から 1 + ぼかしまで進み、 境界より手前を覆う
        float edge = g_progress * (1.0 + soft);
        coverage = saturate((edge - along) / soft);
    }
    else
    {
        // 境界は -ぼかしから 1 まで進み、 境界より奥を覆う
        float edge = g_progress * (1.0 + soft) - soft;
        coverage = saturate((along - edge) / soft);
    }
    return float4(g_color.rgb, g_color.a * coverage);
}
