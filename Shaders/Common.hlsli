#ifndef NS_COMMON_HLSLI
#define NS_COMMON_HLSLI

// 物ごとの定数。 C++ の ObjectConstants と 1 対 1 に対応する 80 byte。 描く 1 回ごとに材質の定数バッファで送る
// row-major LH に揃え mul(float4(pos,1), world) の行ベクトル流派で使う
cbuffer ObjectCB : register(b0)
{
    row_major float4x4 world;
    float3 baseColor;
    // 描く 1 回ごとの不透明度。 lit と unlit が出力 alpha に出し、 soft_circle は濃さに使う。 混ぜ方が Alpha の描画だけに効く
    float  g_opacity;
};

// ビューごとの定数。 C++ の ViewConstants と 1 対 1 に対応する 224 byte。 SceneRenderer がビューを描き始める時に 1 回送る
// 空・エフェクト・画面の処理が b0 を差し直すので、 b3 に置く
cbuffer ViewCB : register(b3)
{
    row_major float4x4 viewProj;
    float3 lightDir;
    float  g_lightDirPad;
    float3 g_lightColor;
    float  g_lightColorPad;
    float3 g_ambientColor;
    float  g_ambientColorPad;
    float3 g_groundColor;
    float  g_exposure;
    float3 g_cameraPosition;
    float  g_sceneTimeSeconds;
    row_major float4x4 g_shadowViewProj;
    float  g_shadowStrength;
    float  g_shadowTexelWorld;
    // 遠くの面を空の色へ寄せる強さ。空のキューブマップを結んでいない描画では 0 にして、もやを黒くしない
    float  g_hazeStrength;
    float  g_hazePad;
};

// 平行光から見た深度と、それと比べるサンプラー。 SceneRenderer が物を描く前に差す
Texture2D<float>       g_shadowMap     : register(t10);
SamplerComparisonState g_shadowSampler : register(s2);

// 空のキューブマップ。 SceneRenderer が世界を描き始める時に差し、もやと水の映り込みが読む
TextureCube  g_skyCube    : register(t9);
SamplerState g_skySampler : register(s1);

// ゲーム固有の描画フックの口。 シェーダを読む時に渡したフォルダから先に探すので、 Game が中身を書いた物に差し替わる
#include "SurfaceHooks.hlsli"

// standard.vs / skinned.vs が出力し PS が受け取る補間子
struct SurfaceInterp
{
    float4 pos         : SV_POSITION;
    float2 uv          : TEXCOORD;
    float3 worldNormal : NORMAL;
    float3 worldPos    : TEXCOORD1;
};

// 比べる位置を面の向きへずらすテクセル数と、 深度から引く量。 ずらさないと、 光を受ける面が自分の深度と比べて縞の影が出る
static const float SHADOW_NORMAL_OFFSET_TEXELS = 1.5;
static const float SHADOW_DEPTH_BIAS = 0.0003;
// 影のテクスチャの端から内側へ、 影を薄めていく幅。 写す範囲の外へ出た所で影が急に切れないようにする
static const float SHADOW_EDGE_FADE = 0.15;

// 平行光が届く割合。 1 なら光が当たり、 0 ならほかの物の影に入っている
float ShadowVisibility(float3 worldPos, float3 worldNormal)
{
    if (g_shadowStrength <= 0.0)
    {
        return 1.0;
    }
    float3 n = normalize(worldNormal);
    float facing = dot(n, -normalize(lightDir));
    // 光を浅く受ける面ほど、 1 テクセルが面の上で長く伸びるので大きくずらす
    float offset = g_shadowTexelWorld * SHADOW_NORMAL_OFFSET_TEXELS * (1.0 + 2.0 * (1.0 - saturate(facing)));
    float4 clip = mul(float4(worldPos + n * offset, 1.0), g_shadowViewProj);
    float edge = max(abs(clip.x), abs(clip.y));
    float fade = saturate((1.0 - edge) / SHADOW_EDGE_FADE);
    if (fade <= 0.0 || clip.z >= 1.0)
    {
        return 1.0;
    }
    float2 uv = clip.xy * float2(0.5, -0.5) + 0.5;
    float depth = clip.z - SHADOW_DEPTH_BIAS;
    float width;
    float height;
    g_shadowMap.GetDimensions(width, height);
    float2 texel = 1.0 / float2(width, height);
    // 4x4 の点で比べて平均し、 影の縁をテクセルの段が見えない幅でぼかす
    float lit = 0.0;
    [unroll] for (int y = 0; y < 4; ++y)
    {
        [unroll] for (int x = 0; x < 4; ++x)
        {
            float2 tap = (float2(x, y) - 1.5) * texel;
            lit += g_shadowMap.SampleCmpLevelZero(g_shadowSampler, uv + tap, depth);
        }
    }
    lit /= 16.0;
    // 影の縁を陰影の境目と同じくらい細く切る。 ぼけた影は、 2 段階に塗った面の中で 1 つだけ写真のように見える
    lit = smoothstep(0.35, 0.65, lit);
    // 光に背を向ける面は、 平行光がもともと届かない明るさなので比べない。 比べると明暗の境に線が出る
    return lerp(1.0, lit, fade * g_shadowStrength * saturate(facing * 4.0));
}

// トゥーンの陰影の境目。 光への向きの内積がこの値を越えた面を明るい側にする
static const float TOON_THRESHOLD = 0.0;
// 境目をなめらかにする幅 (内積の差)。 0 だとピクセルの階段が見え、 広いと陰影がなめらかに戻る
static const float TOON_SOFTNESS = 0.04;
// 明るい側と暗い側が受ける平行光の割合。 暗い側にも少し残し、 影の中が黒く沈まないようにする
static const float TOON_LIT_LEVEL = 0.85;
static const float TOON_SHADE_LEVEL = 0.15;

// 環境光の上下 2 色の境目の幅。 上を向く面と下を向く面を 2 色に分け、 その間だけをつなぐ
static const float TOON_AMBIENT_SOFTNESS = 0.35;

// 光を受ける面の明るさを、 明るい側と暗い側の 2 段階に分けて返す。 albedo と baseColor は呼び出し側で掛ける
// 自機もステージも同じ段階で塗り、 べた塗りの床や海と 1 枚の絵にそろえる
// shadow は ShadowVisibility の値で、 平行光の分だけを消す。 影の中でも空と地面の色は残る
float3 DirectionalLight(float3 worldNormal, float shadow)
{
    float3 n = normalize(worldNormal);
    // 上を向く面には空の色、 下を向く面には地面の色を回す。 光が当たらない面でも上下の差で形を読める
    float3 ambient = lerp(g_groundColor, g_ambientColor, smoothstep(-TOON_AMBIENT_SOFTNESS, TOON_AMBIENT_SOFTNESS, n.y));
    float ndl = dot(n, -normalize(lightDir));
    float band = smoothstep(TOON_THRESHOLD - TOON_SOFTNESS, TOON_THRESHOLD + TOON_SOFTNESS, ndl) * shadow;
    return ambient + lerp(TOON_SHADE_LEVEL, TOON_LIT_LEVEL, band) * g_lightColor;
}

// 光の量で丸め始める明るさと、 丸めた先の上限。 上限を 1 より下に置き、 光を受けた面が光のにじみの閾値 1 を越えない
static const float DISPLAY_SHOULDER_START = 0.8;
static const float DISPLAY_SHOULDER_TOP = 0.98;

// 露出を掛けた後、 明るい所だけを丸めて画面へ出す色にする
// 中間を S 字で寝かせると、 塗った色が暗く濁ってトゥーンのべた塗りに見えないので、 丸め始めより暗い色は素通しにする
// 曲線は光の量に対して引くものなので、 素材の色をいったん光の量へ直してから通して画面の値へ戻す
float3 ToDisplay(float3 color)
{
    float3 x = pow(max(color, 0.0), 2.2) * g_exposure;
    float range = DISPLAY_SHOULDER_TOP - DISPLAY_SHOULDER_START;
    float3 rolled = DISPLAY_SHOULDER_START + range * (1.0 - exp(-(x - DISPLAY_SHOULDER_START) / range));
    x = x < DISPLAY_SHOULDER_START ? x : rolled;
    return pow(x, 1.0 / 2.2);
}

// もやが始まる距離 (m) と、もやの濃さが 1 - 1/e になるまでの長さ (m)。手前の遊ぶ面はほぼ澄んだまま、中景から薄く掛かる
static const float HAZE_START = 20.0;
static const float HAZE_SCALE = 180.0;
// 地平線より下を向く視線は海の色を拾うので、地平線のすぐ上の空の色を使う
static const float HAZE_HORIZON_Y = 0.03;

// 表示の色を、視線の向きに見える地平線の空の色へ距離に応じて寄せる。夕陽の側は暖色、反対側は空の桃色になる
float3 ApplyHaze(float3 display, float3 worldPos)
{
    if (g_hazeStrength <= 0.0)
    {
        return display;
    }
    float3 toSurface = worldPos - g_cameraPosition;
    float dist = length(toSurface);
    float amount = (1.0 - exp(-max(dist - HAZE_START, 0.0) / HAZE_SCALE)) * g_hazeStrength;
    float3 dir = toSurface / max(dist, 0.0001);
    dir.y = max(dir.y, HAZE_HORIZON_Y);
    float3 sky = g_skyCube.SampleLevel(g_skySampler, normalize(dir), 0.0).rgb;
    return lerp(display, sky, amount);
}

#endif
