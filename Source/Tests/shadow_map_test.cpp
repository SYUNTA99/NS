#include "NSlib/Core/Math.h"
#include "NSlib/CoreRender/ShadowMap.h"
#include "NSlib/D3D11/D3DShader.h"

#include <cstddef>
#include <span>

#include <gtest/gtest.h>

#include <cmath>

namespace
{
    const NS::Vector3 LIGHT_DIR{0.0f, -0.407f, -0.914f};
    constexpr float RADIUS = 60.0f;
    constexpr float DEPTH = 250.0f;
    constexpr int RESOLUTION = 4096;

    NS::Vector3 Project(const NS::Vector3& point, const NS::Matrix& viewProj)
    {
        return NS::Vector3::Transform(point, viewProj);
    }
}

TEST(ShadowMap, FocusLandsNearTheCenterOfTheMap)
{
    const NS::Vector3 focus{12.3f, 4.5f, 67.8f};
    const NS::Matrix viewProj = NS::MakeShadowViewProjection(LIGHT_DIR, focus, RADIUS, DEPTH, RESOLUTION);
    const NS::Vector3 ndc = Project(focus, viewProj);
    // 格子へ寄せるので、真ん中から 1 テクセルまでずれてよい
    const float texelNdc = 2.0f / static_cast<float>(RESOLUTION);
    EXPECT_LE(std::abs(ndc.x), texelNdc);
    EXPECT_LE(std::abs(ndc.y), texelNdc);
    EXPECT_NEAR(ndc.z, 0.5f, 1e-4f);
}

TEST(ShadowMap, PointTowardTheLightIsCloserInDepth)
{
    const NS::Vector3 focus{0.0f, 0.0f, 0.0f};
    const NS::Matrix viewProj = NS::MakeShadowViewProjection(LIGHT_DIR, focus, RADIUS, DEPTH, RESOLUTION);
    const NS::Vector3 towardLight = focus - LIGHT_DIR * 50.0f;
    EXPECT_LT(Project(towardLight, viewProj).z, Project(focus, viewProj).z);
    EXPECT_NEAR(Project(towardLight, viewProj).x, Project(focus, viewProj).x, 1e-4f);
    EXPECT_NEAR(Project(towardLight, viewProj).y, Project(focus, viewProj).y, 1e-4f);
}

TEST(ShadowMap, RadiusMapsToTheEdgeOfTheMap)
{
    const NS::Vector3 focus{0.0f, 0.0f, 0.0f};
    const NS::Matrix viewProj = NS::MakeShadowViewProjection(LIGHT_DIR, focus, RADIUS, DEPTH, RESOLUTION);
    // 光に垂直な横の向き (x 軸) に半径だけ離れた点は、マップの端に来る
    const NS::Vector3 side = Project(NS::Vector3{RADIUS, 0.0f, 0.0f}, viewProj);
    EXPECT_NEAR(std::abs(side.x), 1.0f, 2.0f / static_cast<float>(RESOLUTION));
}

TEST(ShadowMap, SmallCameraMovesDoNotShiftTheTexelGrid)
{
    // カメラの小さな動きで格子がずれると、影の縁が毎フレームちらつく
    const float texelWorld = 2.0f * RADIUS / static_cast<float>(RESOLUTION);
    const NS::Vector3 focus{3.0f, 1.0f, 5.0f};
    const NS::Matrix a = NS::MakeShadowViewProjection(LIGHT_DIR, focus, RADIUS, DEPTH, RESOLUTION);
    const NS::Matrix b =
        NS::MakeShadowViewProjection(LIGHT_DIR, focus + NS::Vector3{texelWorld * 3.4f, 0.0f, 0.0f}, RADIUS, DEPTH, RESOLUTION);
    const NS::Vector3 point{10.0f, 2.0f, -4.0f};
    const float shiftTexels = (Project(point, a).x - Project(point, b).x) * static_cast<float>(RESOLUTION) * 0.5f;
    EXPECT_NEAR(shiftTexels, std::round(shiftTexels), 1e-2f);
    EXPECT_GE(std::abs(shiftTexels), 3.0f - 1e-2f);
    EXPECT_LE(std::abs(shiftTexels), 4.0f + 1e-2f);
}

namespace
{
    bool PixelShaderReadsShadowMap(const char* path)
    {
        const NS::ComPtr<ID3DBlob> blob = NS::CompileShaderFile(path, "PSMain", "ps_5_0", {});
        if (blob == nullptr)
        {
            ADD_FAILURE() << path << " をコンパイルできない";
            return false;
        }
        return NS::ReadsShadowMap(std::span<const std::byte>(static_cast<const std::byte*>(blob->GetBufferPointer()),
                                                             blob->GetBufferSize()));
    }
}

// 光を受ける面だけが影を落とす。電球や遠景の板 (unlit) と水は、影のテクスチャに書かない
TEST(ShadowMap, OnlyShadersThatReceiveTheLightReadTheShadowMap)
{
    EXPECT_TRUE(PixelShaderReadsShadowMap("Shaders/lit.ps.hlsl"));
    EXPECT_TRUE(PixelShaderReadsShadowMap("Shaders/lit_mapped.ps.hlsl"));
    EXPECT_FALSE(PixelShaderReadsShadowMap("Shaders/unlit.ps.hlsl"));
    EXPECT_FALSE(PixelShaderReadsShadowMap("Shaders/water.ps.hlsl"));
}

TEST(ShadowMap, StraightDownLightGivesFiniteMatrix)
{
    const NS::Matrix viewProj =
        NS::MakeShadowViewProjection(NS::Vector3{0.0f, -1.0f, 0.0f}, NS::Vector3{1.0f, 2.0f, 3.0f}, RADIUS, DEPTH, RESOLUTION);
    const NS::Vector3 ndc = Project(NS::Vector3{1.0f, 2.0f, 3.0f}, viewProj);
    EXPECT_TRUE(std::isfinite(ndc.x) && std::isfinite(ndc.y) && std::isfinite(ndc.z));
    EXPECT_NEAR(ndc.z, 0.5f, 1e-4f);
}
