#ifndef NS_MAPPED_SURFACE_HLSLI
#define NS_MAPPED_SURFACE_HLSLI

// skinned_mapped.vs が出力し lit_mapped.ps が受け取る補間子。 SurfaceInterp に接線を足した物
// SurfaceInterp は約 30 のマテリアルが使うので、 法線テクスチャのために変えず別に持つ
struct MappedInterp
{
    float4 pos          : SV_POSITION;
    float2 uv           : TEXCOORD;
    float3 worldNormal  : NORMAL;
    float3 worldPos     : TEXCOORD1;
    // xyz は世界の接線、 w は従法線の向き (+1 か -1)。 従法線は w * cross(法線, 接線)
    float4 worldTangent : TANGENT;
};

#endif
