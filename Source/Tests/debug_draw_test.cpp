#include "NSlib/Core/Math.h"
#include "NSlib/Core/Types.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/Gfx/D3DDevice.h"
#include "NSlib/Gfx/Render/DebugDraw.h"
#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/Core/Windows/Window.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <vector>

// 半透明の面の口: 線と別に積む・上限で古い物から捨てる・消す

namespace
{
    using NS::Color;
    using NS::Vector3;

    constexpr std::size_t k_MaxFaceTriangles = 12960;

    const Color k_FaceColor{1.0f, 0.0f, 0.0f, 0.2f};

    void PushTriangle(int index)
    {
        const float x = static_cast<float>(index);
        NS::Gfx::DrawDebugTriangle(
            Vector3{x, 0.0f, 0.0f}, Vector3{x + 1.0f, 0.0f, 0.0f}, Vector3{x, 1.0f, 0.0f}, k_FaceColor);
    }
}

TEST(DebugDrawTest, TriangleAddsThreeFaceVerticesApartFromLines)
{
    NS::Gfx::ClearDebugDraw();
    PushTriangle(0);
    EXPECT_EQ(NS::Gfx::DebugDrawFaceVertexCount(), std::size_t{3});
    EXPECT_EQ(NS::Gfx::DebugDrawVertexCount(), std::size_t{0});
}

TEST(DebugDrawTest, ClearDropsFacesToo)
{
    NS::Gfx::ClearDebugDraw();
    PushTriangle(0);
    NS::Gfx::ClearDebugDraw();
    EXPECT_EQ(NS::Gfx::DebugDrawFaceVertexCount(), std::size_t{0});
}

TEST(DebugDrawTest, BeginDebugDrawStepDropsTheFacesOfThePreviousStep)
{
    NS::Gfx::ClearDebugDraw();
    PushTriangle(0);
    NS::Gfx::BeginDebugDrawStep();
    EXPECT_EQ(NS::Gfx::DebugDrawFaceVertexCount(), std::size_t{0});
}

TEST(DebugDrawTest, ForegroundLineAddsTwoVerticesApartFromDepthTestedLines)
{
    NS::Gfx::ClearDebugDraw();
    NS::Gfx::DrawDebugForegroundLine(Vector3{0.0f, 0.0f, 0.0f}, Vector3{1.0f, 0.0f, 0.0f}, k_FaceColor);
    EXPECT_EQ(NS::Gfx::DebugDrawForegroundVertexCount(), std::size_t{2});
    EXPECT_EQ(NS::Gfx::DebugDrawVertexCount(), std::size_t{0});
    NS::Gfx::ClearDebugDraw();
    EXPECT_EQ(NS::Gfx::DebugDrawForegroundVertexCount(), std::size_t{0});
}

TEST(DebugDrawTest, BeginDebugDrawStepDropsTheForegroundLinesOfThePreviousStep)
{
    NS::Gfx::ClearDebugDraw();
    NS::Gfx::DrawDebugForegroundLine(Vector3{0.0f, 0.0f, 0.0f}, Vector3{1.0f, 0.0f, 0.0f}, k_FaceColor);
    NS::Gfx::BeginDebugDrawStep();
    EXPECT_EQ(NS::Gfx::DebugDrawForegroundVertexCount(), std::size_t{0});
}

TEST(DebugDrawTest, FacesHoldUpToTheirCapacity)
{
    NS::Gfx::ClearDebugDraw();
    for (std::size_t i = 0; i < k_MaxFaceTriangles; ++i)
    {
        PushTriangle(static_cast<int>(i));
    }
    EXPECT_EQ(NS::Gfx::DebugDrawFaceVertexCount(), k_MaxFaceTriangles * 3);
    NS::Gfx::ClearDebugDraw();
}

// 上限を超えたら古い物から 1 枚ずつ捨て、上限の枚数で止まる
TEST(DebugDrawTest, FaceOverflowDropsTheOldestAndStaysAtTheCapacity)
{
    NS::Gfx::ClearDebugDraw();
    for (std::size_t i = 0; i < k_MaxFaceTriangles + 5; ++i)
    {
        PushTriangle(static_cast<int>(i));
    }
    EXPECT_EQ(NS::Gfx::DebugDrawFaceVertexCount(), k_MaxFaceTriangles * 3);
    NS::Gfx::ClearDebugDraw();
}

// 図形の入れ物 DebugShapes: ステップの図形とは別の溜め場で、互いに数を動かさない

namespace
{
    constexpr std::size_t k_CircleVertices = 12 * 2;
    constexpr std::size_t k_MaxLineVertices = 4096;

    const Color k_LineColor{0.0f, 1.0f, 0.0f, 1.0f};
}

TEST(DebugShapesTest, PushingIntoShapesDoesNotChangeTheStepShapes)
{
    NS::Gfx::ClearDebugDraw();
    NS::Gfx::DebugShapes shapes;
    shapes.Line(Vector3{0.0f, 0.0f, 0.0f}, Vector3{1.0f, 0.0f, 0.0f}, k_LineColor);
    shapes.Triangle(Vector3{0.0f, 0.0f, 0.0f}, Vector3{1.0f, 0.0f, 0.0f}, Vector3{0.0f, 1.0f, 0.0f}, k_FaceColor);
    EXPECT_EQ(shapes.VertexCount(), std::size_t{2});
    EXPECT_EQ(shapes.FaceVertexCount(), std::size_t{3});
    EXPECT_EQ(NS::Gfx::DebugDrawVertexCount(), std::size_t{0});
    EXPECT_EQ(NS::Gfx::DebugDrawFaceVertexCount(), std::size_t{0});
}

TEST(DebugShapesTest, StepShapesDoNotLandInAnIndependentShapes)
{
    NS::Gfx::ClearDebugDraw();
    const NS::Gfx::DebugShapes shapes;
    NS::Gfx::DrawDebugLine(Vector3{0.0f, 0.0f, 0.0f}, Vector3{1.0f, 0.0f, 0.0f}, k_LineColor);
    EXPECT_EQ(shapes.VertexCount(), std::size_t{0});
    EXPECT_EQ(NS::Gfx::DebugDrawVertexCount(), std::size_t{2});
    NS::Gfx::ClearDebugDraw();
}

TEST(DebugShapesTest, ShapesPushTheSameVertexCountsAsTheFreeFunctions)
{
    NS::Gfx::ClearDebugDraw();
    NS::Gfx::DebugShapes shapes;

    shapes.AABB(NS::AABB{}, k_LineColor);
    EXPECT_EQ(shapes.VertexCount(), std::size_t{24});
    shapes.Clear();

    shapes.OBB(NS::OBB{}, k_LineColor);
    EXPECT_EQ(shapes.VertexCount(), std::size_t{24});
    shapes.Clear();

    shapes.Circle(Vector3{}, Vector3{1.0f, 0.0f, 0.0f}, Vector3{0.0f, 1.0f, 0.0f}, k_LineColor);
    EXPECT_EQ(shapes.VertexCount(), k_CircleVertices);
    shapes.Clear();

    shapes.Sphere(NS::Sphere{Vector3{}, 1.0f}, k_LineColor);
    EXPECT_EQ(shapes.VertexCount(), k_CircleVertices * 3);
    shapes.Clear();

    shapes.Capsule(Vector3{}, Vector3{0.0f, 1.0f, 0.0f}, 0.5f, k_LineColor);
    EXPECT_EQ(shapes.VertexCount(), k_CircleVertices * 2 + 8);

    NS::Gfx::DrawDebugAABB(NS::AABB{}, k_LineColor);
    EXPECT_EQ(NS::Gfx::DebugDrawVertexCount(), std::size_t{24});
    NS::Gfx::ClearDebugDraw();
}

TEST(DebugShapesTest, ClearDropsLinesAndFaces)
{
    NS::Gfx::DebugShapes shapes;
    shapes.Line(Vector3{}, Vector3{1.0f, 0.0f, 0.0f}, k_LineColor);
    shapes.Triangle(Vector3{}, Vector3{1.0f, 0.0f, 0.0f}, Vector3{0.0f, 1.0f, 0.0f}, k_FaceColor);
    shapes.Clear();
    EXPECT_EQ(shapes.VertexCount(), std::size_t{0});
    EXPECT_EQ(shapes.FaceVertexCount(), std::size_t{0});
}

// 線も面も上限を超えたら古い物から捨て、上限で止まる
TEST(DebugShapesTest, ShapesStayAtTheirCapacityByDroppingTheOldest)
{
    NS::Gfx::DebugShapes shapes;
    for (std::size_t i = 0; i < k_MaxLineVertices; ++i)
    {
        shapes.Line(Vector3{}, Vector3{1.0f, 0.0f, 0.0f}, k_LineColor);
    }
    EXPECT_EQ(shapes.VertexCount(), k_MaxLineVertices);
    for (std::size_t i = 0; i < k_MaxFaceTriangles + 5; ++i)
    {
        shapes.Triangle(Vector3{}, Vector3{1.0f, 0.0f, 0.0f}, Vector3{0.0f, 1.0f, 0.0f}, k_FaceColor);
    }
    EXPECT_EQ(shapes.FaceVertexCount(), k_MaxFaceTriangles * 3);
    EXPECT_EQ(shapes.VertexCount(), k_MaxLineVertices);
}

// 前に出す線も上限を超えたら古い物から捨て、上限で止まる
TEST(DebugShapesTest, ForegroundLinesStayAtTheirCapacityByDroppingTheOldest)
{
    constexpr std::size_t k_MaxForegroundVertices = 512;
    NS::Gfx::DebugShapes shapes;
    for (std::size_t i = 0; i < k_MaxForegroundVertices / 2 + 3; ++i)
    {
        shapes.ForegroundLine(Vector3{}, Vector3{1.0f, 0.0f, 0.0f}, k_LineColor);
    }
    EXPECT_EQ(shapes.ForegroundVertexCount(), k_MaxForegroundVertices);
    EXPECT_EQ(shapes.VertexCount(), std::size_t{0});
}


namespace
{
    // 縦横を奇数にして、中央のピクセルの中心を画面の中心に置く
    constexpr int k_ViewSize = 17;

    void PushCenterRedLine(NS::Gfx::DebugShapes& shapes)
    {
        // ビュー射影を単位行列にして、座標をそのまま画面の座標として描く
        shapes.Line(Vector3{-1.0f, 0.0f, 0.5f}, Vector3{1.0f, 0.0f, 0.5f}, Color{1.0f, 0.0f, 0.0f, 1.0f});
    }

    // 隠した窓と装置と描く段を作り、shapes を描いて、中央のピクセルを青・緑・赤・不透明度の順で返す
    std::vector<NS::uint8> DrawShapesOnNewDeviceAndReadCenter(const NS::Gfx::DebugShapes& shapes)
    {
        NS::OS::Window window(
            NS::OS::WindowDesc{.title = "開発用の線の試し", .size = {k_ViewSize, k_ViewSize}, .visible = false});
        NS::Gfx::D3DDevice device(NS::Gfx::D3DDeviceDesc{}, window);
        if (!device.IsValid())
        {
            ADD_FAILURE() << "装置を作れない";
            return {};
        }
        NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};

        std::vector<NS::uint8> pixels;
        NS::Size2D size{};
        {
            NS::Gfx::DebugShapePass pass(assets.LoadBuiltinShaders());
            device.BeginFrame(0.0f, 0.0f, 0.0f, 1.0f);
            pass.Draw(device, shapes, NS::Matrix::Identity);
            if (!device.ReadBackbufferPixels(pixels, size))
            {
                pixels.clear();
            }
        }
        if (pixels.empty())
        {
            return {};
        }
        const std::size_t index =
            (static_cast<std::size_t>(size.height / 2) * static_cast<std::size_t>(size.width) +
             static_cast<std::size_t>(size.width / 2)) *
            4;
        return {pixels[index], pixels[index + 1], pixels[index + 2], pixels[index + 3]};
    }

    bool IsRed(const std::vector<NS::uint8>& bgra)
    {
        return bgra.size() == 4u && bgra[0] == 0 && bgra[1] == 0 && bgra[2] == 255;
    }

    bool IsGreen(const std::vector<NS::uint8>& bgra)
    {
        return bgra.size() == 4u && bgra[0] == 0 && bgra[1] == 255 && bgra[2] == 0;
    }

    const Vector3 k_BehindStart{-1.0f, 0.0f, 0.9f};
    const Vector3 k_BehindEnd{1.0f, 0.0f, 0.9f};
    const Color k_Green{0.0f, 1.0f, 0.0f, 1.0f};
}

TEST(DebugShapePassTest, LineReachesTheTargetAfterTheDeviceIsRebuilt)
{
    NS::Gfx::DebugShapes shapes;
    PushCenterRedLine(shapes);
    const std::vector<NS::uint8> first = DrawShapesOnNewDeviceAndReadCenter(shapes);
    ASSERT_EQ(first.size(), 4u);
    EXPECT_TRUE(IsRed(first)) << "1 つ目の装置: " << int{first[0]} << "," << int{first[1]} << "," << int{first[2]};

    const std::vector<NS::uint8> second = DrawShapesOnNewDeviceAndReadCenter(shapes);
    ASSERT_EQ(second.size(), 4u);
    EXPECT_TRUE(IsRed(second)) << "2 つ目の装置: " << int{second[0]} << "," << int{second[1]} << ","
                               << int{second[2]};
}

// 奥行きを比べる線は手前の線に隠れ、前に出す線は手前の線より上に描く
TEST(DebugShapePassTest, ForegroundLineIsDrawnOverANearerLineThatHidesADepthTestedLine)
{
    NS::Gfx::DebugShapes depthTested;
    PushCenterRedLine(depthTested);
    depthTested.Line(k_BehindStart, k_BehindEnd, k_Green);
    const std::vector<NS::uint8> hidden = DrawShapesOnNewDeviceAndReadCenter(depthTested);
    ASSERT_EQ(hidden.size(), 4u);
    EXPECT_TRUE(IsRed(hidden)) << "奥行きを比べる線: " << int{hidden[0]} << "," << int{hidden[1]} << ","
                               << int{hidden[2]};

    NS::Gfx::DebugShapes foreground;
    PushCenterRedLine(foreground);
    foreground.ForegroundLine(k_BehindStart, k_BehindEnd, k_Green);
    const std::vector<NS::uint8> shown = DrawShapesOnNewDeviceAndReadCenter(foreground);
    ASSERT_EQ(shown.size(), 4u);
    EXPECT_TRUE(IsGreen(shown)) << "前に出す線: " << int{shown[0]} << "," << int{shown[1]} << "," << int{shown[2]};
}
