// 法線テクスチャを貼る Skinned 頂点 VS。 skinned.vs と同じ変形に、 接線の変形を足す
// 接線は法線と同じく skin と world の 3x3 を掛け、 従法線の向き w はそのまま渡す

#include "Common.hlsli"
#include "MappedSurface.hlsli"

cbuffer BonePalette : register(b1)
{
    row_major float4x4 bones[128];
};

struct VSIn
{
    float3 pos     : POSITION;
    float2 uv      : TEXCOORD;
    float3 normal  : NORMAL;
    uint4  joints  : BLENDINDICES;
    float4 weights : BLENDWEIGHT;
    float4 tangent : TANGENT;
};

MappedInterp VSMain(VSIn input)
{
    float4x4 skin = input.weights.x * bones[input.joints.x] +
                    input.weights.y * bones[input.joints.y] +
                    input.weights.z * bones[input.joints.z] +
                    input.weights.w * bones[input.joints.w];

    float4 skinnedPos     = mul(float4(input.pos, 1.0), skin);
    float3 skinnedNormal  = mul(input.normal, (float3x3)skin);
    float3 skinnedTangent = mul(input.tangent.xyz, (float3x3)skin);

    MappedInterp output;
    float4 worldPos = mul(skinnedPos, world);
    worldPos.xyz += SurfaceVertexOffset(worldPos.xyz);
    output.pos = mul(worldPos, viewProj);
    output.uv = input.uv;
    output.worldPos = worldPos.xyz;
    // skinned.vs と同じく等スケール前提で 3x3 をそのまま掛ける
    output.worldNormal = normalize(mul(skinnedNormal, (float3x3)world));
    // 長さ 0 の接線を normalize すると非数になるので 0 のまま渡し、 PS が法線テクスチャを使わずに描く
    float3 worldTangent = mul(skinnedTangent, (float3x3)world);
    float tangentLengthSq = dot(worldTangent, worldTangent);
    output.worldTangent = float4(tangentLengthSq > 1e-12 ? worldTangent * rsqrt(tangentLengthSq) : 0.0,
                                 input.tangent.w);
    return output;
}
