// 光を受ける面の PS。 テクスチャと baseColor と平行光を掛ける。 模様の違いはテクスチャと .mat の値で出す
// water.ps は光が泡と反射の計算と一緒に変わるので、 この光とかすみを使わない
// 出力 alpha は描く 1 回ごとの不透明度 g_opacity。 混ぜ方が Alpha の描画 (残像の写し) だけが効かせる

#include "Common.hlsli"

Texture2D    diffuse : register(t0);
SamplerState samp    : register(s0);

// 材質の値。 .mat の params に名前で書く
cbuffer MaterialParams : register(b2)
{
    bool worldProjection = false; // uv の代わりに面に沿ったワールドの位置で貼る
    float textureScale = 1.0;     // uv かワールドの位置に掛ける。 ワールドの位置で貼る時は 1 m あたりのテクスチャの枚数
    float alphaCutoff = 0.0;      // テクスチャの alpha がこれより小さいピクセルは描かない
    float rimGlow = 0.0;          // 面を浅い角度で見る所ほど足す baseColor の光の強さ。 弾む素材の縁が内から光って見える
    float sheen = 0.0;            // 光とカメラの真ん中の向きを面が向く所に足す、 広く鈍いつやの強さ
    float textureFadeDistance = 1.0; // テクスチャの色が一番小さいミップの色 (平均の色) へ寄り切るカメラからの距離 (m)
    float textureFadeAmount = 0.0;   // 寄り切った所での寄せる割合。 遠くの床板の目地の明暗を弱め、 奥の面を静かにする
    float backRim = 0.0;             // 光の方を向いて見た時だけ、 面を浅い角度で見る縁に足す光の色の強さ。 逆光の輪郭を光らせる
};

// 縁の光とつやも陰影と同じく 2 段階で塗る。 縁はカメラへの向きの内積がこの値より小さい所、 つやは
// 光とカメラの真ん中の向きとの内積がこの値より大きい所だけを光らせ、 境目だけを細くつなぐ
static const float TOON_RIM_EDGE = 0.55;
static const float TOON_SHEEN_EDGE = 0.92;
static const float TOON_HIGHLIGHT_SOFTNESS = 0.05;

// 面に沿った 2 つの向きでの位置。 上の面も横の面も同じ大きさで貼れて、 面の大きさを変えても模様は伸びない
// 横と斜めの面は、 面に沿った水平の向きを法線から出す。 法線の一番大きい軸で分けると、 45 度に回した面で
// 2 つの軸の大きさが揃い、 ピクセルごとの誤差で選ぶ軸が入れ替わって点々が出た
float2 TilePlane(float3 worldPos, float3 worldNormal)
{
    float3 n = normalize(worldNormal);
    if (abs(n.y) > 0.999)
    {
        return worldPos.xz;
    }
    float3 across = normalize(float3(-n.z, 0.0, n.x));
    float3 along = cross(n, across);
    // 面を上る向きを正にする。 横の面では高さと同じ向きになる
    if (along.y < 0.0)
    {
        along = -along;
    }
    return float2(dot(worldPos, across), dot(worldPos, along));
}

float4 PSMain(SurfaceInterp input) : SV_TARGET
{
    float2 uv = input.uv;
    if (worldProjection)
    {
        uv = TilePlane(input.worldPos, input.worldNormal);
    }
    float4 texel = diffuse.Sample(samp, uv * textureScale);
    if (texel.a < alphaCutoff)
    {
        discard;
    }
    if (textureFadeAmount > 0.0)
    {
        // 段の数より大きい段を指すと、 一番小さいミップに留まる
        float3 average = diffuse.SampleLevel(samp, uv * textureScale, 16.0).rgb;
        float fade = smoothstep(0.0, textureFadeDistance, distance(input.worldPos, g_cameraPosition));
        texel.rgb = lerp(texel.rgb, average, fade * textureFadeAmount);
    }
    // 光を受ける面の向きと、 足す光は口のファイル SurfaceHooks.hlsli が決める
    float3 normal = SurfaceNormal(input.worldPos, input.worldNormal);
    float shadow = ShadowVisibility(input.worldPos, input.worldNormal);
    float3 lit = texel.rgb * baseColor * DirectionalLight(normal, shadow) +
                 SurfaceAddedLight(input.worldPos, input.worldNormal);
    if (backRim > 0.0)
    {
        float3 toCamera = normalize(g_cameraPosition - input.worldPos);
        float rim = 1.0 - smoothstep(TOON_RIM_EDGE - TOON_HIGHLIGHT_SOFTNESS, TOON_RIM_EDGE + TOON_HIGHLIGHT_SOFTNESS,
                                     saturate(dot(normalize(normal), toCamera)));
        float against = saturate(dot(toCamera, normalize(lightDir)));
        lit += g_lightColor * rim * against * backRim;
    }
    if (rimGlow > 0.0 || sheen > 0.0)
    {
        float3 n = normalize(normal);
        float3 toCamera = normalize(g_cameraPosition - input.worldPos);
        float rim = 1.0 - smoothstep(TOON_RIM_EDGE - TOON_HIGHLIGHT_SOFTNESS, TOON_RIM_EDGE + TOON_HIGHLIGHT_SOFTNESS,
                                     saturate(dot(n, toCamera)));
        float3 halfway = normalize(toCamera - normalize(lightDir));
        float gloss = smoothstep(TOON_SHEEN_EDGE - TOON_HIGHLIGHT_SOFTNESS, TOON_SHEEN_EDGE + TOON_HIGHLIGHT_SOFTNESS,
                                 saturate(dot(n, halfway)));
        lit += baseColor * rim * rimGlow + g_lightColor * gloss * sheen * shadow;
    }
    return float4(ApplyHaze(ToDisplay(lit), input.worldPos), saturate(g_opacity));
}
