// 空を描いた後の深度から、物の外形と面の折れ目を見つけて、今の描画先に暗い線を重ねる
// 線は手前の物の側のピクセルに引く。奥の面や空に線がはみ出すと、物の形が太って見える

// C++ の OutlineCB とバイト一致させる
cbuffer OutlineCB : register(b0)
{
    float2 g_depthTexel;
    float g_nearPlane;
    float g_farPlane;
    float g_widthPixels;
    float g_depthEdge;
    float g_creaseEdge;
    float g_darkness;
};

Texture2D<float> g_depth : register(t0);

// 夕暮れの空と石の色の両方に乗る、黒より少し紫に寄せた線の色。真っ黒は明るい石の上で穴に見える
static const float3 LINE_COLOR = float3(0.10, 0.06, 0.12);
// この距離 (m) から線を薄め、FADE_END で消す。遠くの小さな物まで線が入ると、画面が細かい線で埋まる
static const float FADE_START = 60.0;
static const float FADE_END = 140.0;
// 閾値の前後で線をなめらかに出す幅。0 にするとピクセルの階段が見える
static const float EDGE_SOFTNESS = 0.5;

// 空は遠くの面の深度 1 で描く
bool IsSky(float depth)
{
    return depth >= 0.99999;
}

// 左手系の透視射影の 0〜1 の深度を、視点からの距離へ戻す
float ViewDepth(float depth)
{
    return g_nearPlane * g_farPlane / (g_farPlane - depth * (g_farPlane - g_nearPlane));
}

int2 DepthSize()
{
    return int2(round(1.0 / g_depthTexel));
}

// 視点からの距離の逆数。平らな面の上では画面の位置に対して直線に変わるので、2 階の差分が 0 になる
float InverseDepth(int2 pixel)
{
    float depth = g_depth.Load(int3(clamp(pixel, 0, DepthSize() - 1), 0));
    return IsSky(depth) ? 0.0 : 1.0 / ViewDepth(depth);
}

// 1 本の軸の両隣との、距離の逆数の 2 階の差分を自分の値で割った物。平らな面で 0、折れ目で大きくなる
// 深度から面の向きを戻して比べると、角のピクセルで向きがぶれて線が点線になった
float Bend(int2 pixel, int2 step, float center)
{
    float before = InverseDepth(pixel - step);
    float after = InverseDepth(pixel + step);
    if (before <= 0.0 || after <= 0.0)
    {
        return 0.0; // 空と接する所は外形の線が引く
    }
    return abs(before + after - 2.0 * center) / center;
}

float4 PSMain(float4 position : SV_Position) : SV_Target
{
    int2 pixel = int2(position.xy);
    float depth = g_depth.Load(int3(pixel, 0));
    if (IsSky(depth))
    {
        discard;
    }
    float z = ViewDepth(depth);
    int width = max(1, (int)round(g_widthPixels));
    int2 offsets[4] = {int2(width, 0), int2(-width, 0), int2(0, width), int2(0, -width)};

    float silhouette = 0.0;
    [unroll]
    for (int i = 0; i < 4; ++i)
    {
        int2 tap = clamp(pixel + offsets[i], 0, DepthSize() - 1);
        float tapDepth = g_depth.Load(int3(tap, 0));
        // 隣が空か、自分より奥なら、自分は手前の物の縁にいる
        float farther = IsSky(tapDepth) ? 1e6 : (ViewDepth(tapDepth) - z) / z;
        silhouette = max(silhouette, smoothstep(g_depthEdge, g_depthEdge * (1.0 + EDGE_SOFTNESS), farther));
    }
    float center = 1.0 / z;
    float bend = max(Bend(pixel, int2(width, 0), center), Bend(pixel, int2(0, width), center));
    float crease = smoothstep(g_creaseEdge, g_creaseEdge * (1.0 + EDGE_SOFTNESS), bend);
    float edge = max(silhouette, crease);
    float fade = 1.0 - smoothstep(FADE_START, FADE_END, z);
    float amount = edge * fade * g_darkness;
    if (amount <= 0.0)
    {
        discard;
    }
    return float4(LINE_COLOR, amount);
}
