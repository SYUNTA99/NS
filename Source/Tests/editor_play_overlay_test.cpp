#include "Editor/EditorController.h"
#include "Editor/PlacementCatalog.h"
#include "Game/Scene/GameScene.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/Gfx/Render/DebugDraw.h"

#include <gtest/gtest.h>

#include "NSlib/Core/Types.h"
#include <cstddef>
#include <vector>

using NS::Ed::EditorController;

// Scene タブを描く時に渡される溜め場へ、エディタが図形を積むことを縛る

namespace
{

    void PlaceGoal(EditorController& editor)
    {
        const std::optional<NS::Ed::PlacementItem> item = NS::Ed::FindPlacementItem("GoalActor");
        ASSERT_TRUE(item.has_value());
        editor.PlaceItem(*item);
    }
}

// 世界が 1 フレームも進まない間も、描くたびに当たり線が出る
TEST(EditorSceneViewShapes, PlayShapesNeedNoStepAndStayOutOfTheStepShapes)
{
    GL::Level::GameScene scene;
    EditorController editor(scene);
    ASSERT_NO_FATAL_FAILURE(PlaceGoal(editor));
    editor.EnterPlay();
    NS::Gfx::ClearDebugDraw();

    NS::Gfx::DebugShapes shapes;
    editor.DrawSceneViewShapes(shapes, NS::Matrix::Identity);
    const std::size_t lines = shapes.VertexCount();
    const std::size_t faces = shapes.FaceVertexCount();
    EXPECT_GT(lines, std::size_t{0});

    scene.SetSimulationPaused(true);
    for (int i = 0; i < 5; ++i)
    {
        scene.OnUpdate();
        shapes.Clear();
        editor.DrawSceneViewShapes(shapes, NS::Matrix::Identity);
        EXPECT_EQ(shapes.VertexCount(), lines);
        EXPECT_EQ(shapes.FaceVertexCount(), faces);
    }
    EXPECT_EQ(NS::Gfx::DebugDrawVertexCount(), std::size_t{0});
    EXPECT_EQ(NS::Gfx::DebugDrawFaceVertexCount(), std::size_t{0});
}

TEST(EditorSceneViewShapes, EditShapesDoNotPileUpOverManyDraws)
{
    NS::Scene scene;
    EditorController editor(scene);
    ASSERT_NO_FATAL_FAILURE(PlaceGoal(editor));
    NS::Gfx::ClearDebugDraw();

    NS::Gfx::DebugShapes first;
    editor.DrawSceneViewShapes(first, NS::Matrix::Identity);
    ASSERT_GT(first.VertexCount(), std::size_t{0});

    for (int i = 0; i < 100; ++i)
    {
        NS::Gfx::DebugShapes shapes;
        editor.DrawSceneViewShapes(shapes, NS::Matrix::Identity);
        EXPECT_EQ(shapes.VertexCount(), first.VertexCount());
        EXPECT_EQ(shapes.FaceVertexCount(), first.FaceVertexCount());
    }
    EXPECT_EQ(NS::Gfx::DebugDrawVertexCount(), std::size_t{0});
    EXPECT_EQ(NS::Gfx::DebugDrawFaceVertexCount(), std::size_t{0});
}

TEST(EditorSceneViewShapes, SelectionOutlinesLeaveOutThePrimary)
{
    NS::Scene scene;
    EditorController editor(scene);
    ASSERT_NO_FATAL_FAILURE(PlaceGoal(editor));
    const NS::uint32 first = editor.SelectedActorId();
    ASSERT_NO_FATAL_FAILURE(PlaceGoal(editor));
    const NS::uint32 second = editor.SelectedActorId();

    const auto countLines = [&editor](std::vector<NS::uint32> ids) {
        editor.SelectActors(std::move(ids), NS::k_NoActorId);
        NS::Gfx::DebugShapes shapes;
        editor.DrawSceneViewShapes(shapes, NS::Matrix::Identity);
        return shapes.VertexCount();
    };
    const std::size_t none = countLines({});
    const std::size_t onlyFirst = countLines({first});
    const std::size_t onlySecond = countLines({second});
    editor.SelectActors({first, second}, second);
    NS::Gfx::DebugShapes both;
    editor.DrawSceneViewShapes(both, NS::Matrix::Identity);

    const std::size_t outlines = both.VertexCount() + none - onlyFirst - onlySecond;
    EXPECT_EQ(outlines, std::size_t{24});
}
