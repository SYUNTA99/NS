#ifndef NS_SURFACE_HOOKS_HLSLI
#define NS_SURFACE_HOOKS_HLSLI

// Recoilot 固有の描画フック。 NSlib の Shaders/SurfaceHooks.hlsli と同じ関数を定義し、
// ゲーム専用の動的定数バッファ (b4: TremorCB / b5: GroundWaveCB) を直接読む

// 衝撃の震え (Game/HitReaction/BodyShake.h の BodyTremorCB と 1 対 1 に対応する 64 byte)
cbuffer TremorCB : register(b4)
{
    float3 g_tremorContactOffset;
    float  g_tremorAmplitude;
    float3 g_tremorRight;
    float  g_tremorElapsedFrames;
    float3 g_tremorUp;
    float  g_tremorFramesPerMeter;
    float  g_tremorRingFrames;
    float3 g_tremorPad;
};

// 床の波 (Game/HitReaction/ReboundActionItems.h の GroundWaveCB と 1 対 1 に対応する 16 byte)
cbuffer GroundWaveCB : register(b5)
{
    float2 g_groundWaveCenterXZ;
    float  g_groundWaveRadius;
    float  g_groundWaveStrength;
};

// 衝撃の震えで世界の位置へ足すずれ。 衝突点から遠い所ほど遅れて震え始め、 1 か所は震えるフレーム数で弱まって止まる
// 経過の小数は距離から来るので、 ほとんど動かない帯が衝突点から裏へ走り、 波に見える
float3 SurfaceVertexOffset(float3 worldPos)
{
    if (g_tremorAmplitude <= 0.0 || g_tremorRingFrames <= 0.0)
    {
        return float3(0.0, 0.0, 0.0);
    }
    // 衝突点は描く形と一緒に動く。 world 行列の位置からのずれで持つ
    float3 contact = world[3].xyz + g_tremorContactOffset;
    float t = g_tremorElapsedFrames - distance(worldPos, contact) * g_tremorFramesPerMeter;
    if (t < 0.0 || t >= g_tremorRingFrames)
    {
        return float3(0.0, 0.0, 0.0);
    }
    // 1 フレームに半周する。 横は cos で始まりのフレームから振れ幅いっぱい、 縦はその半分の速さ
    const float k_Pi = 3.14159265;
    float envelope = 1.0 - t / g_tremorRingFrames;
    return (g_tremorRight * cos(k_Pi * t) + g_tremorUp * sin(k_Pi * t * 0.5)) * g_tremorAmplitude * envelope;
}

// 床の波の輪の半分の幅 (m)。 真後ろのカメラから床を斜めに見下ろした時に、 輪が線ではなく帯に見える幅
static const float k_GroundWaveHalfWidth = 0.7;

// 床の波の輪の中の位置。 輪の真ん中が 0、 内の縁が -1、 外の縁が +1。 輪の外か上を向かない面は 2 を返す
// 床は頂点の少ない箱なので形は曲げず、 光と面の向きだけで、 波が床を走って見せる
float GroundWaveSlot(float3 worldPos, float3 worldNormal, out float3 outward)
{
    outward = float3(0.0, 0.0, 0.0);
    if (g_groundWaveStrength <= 0.0 || worldNormal.y < 0.5)
    {
        return 2.0;
    }
    float2 fromCenter = worldPos.xz - g_groundWaveCenterXZ;
    float distanceFromCenter = length(fromCenter);
    float slot = (distanceFromCenter - g_groundWaveRadius) / k_GroundWaveHalfWidth;
    if (abs(slot) >= 1.0)
    {
        return 2.0;
    }
    float2 direction = fromCenter / max(distanceFromCenter, 1.0e-4);
    outward = float3(direction.x, 0.0, direction.y);
    return slot;
}

// 床の波の盛り上がりの斜面の向き。 内の斜面は中心へ、 外の斜面は外へ倒す。 光の当たり方が輪の前後で入れ替わる
float3 SurfaceNormal(float3 worldPos, float3 worldNormal)
{
    float3 outward;
    float slot = GroundWaveSlot(worldPos, worldNormal, outward);
    if (slot >= 1.0)
    {
        return worldNormal;
    }
    const float k_Pi = 3.14159265;
    return normalize(worldNormal + outward * sin(k_Pi * slot) * g_groundWaveStrength);
}

// 床の波の頂に足す光。 輪の真ん中が一番明るく、 縁で 0
float3 SurfaceAddedLight(float3 worldPos, float3 worldNormal)
{
    float3 outward;
    float slot = GroundWaveSlot(worldPos, worldNormal, outward);
    if (slot >= 1.0)
    {
        return float3(0.0, 0.0, 0.0);
    }
    float crest = 1.0 - slot * slot;
    return crest * crest * g_groundWaveStrength * 0.6 * g_lightColor;
}

#endif
