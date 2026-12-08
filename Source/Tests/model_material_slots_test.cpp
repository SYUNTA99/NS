#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/Core/Windows/Window.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/CoreObject/Asset/Material.h"
#include "NSlib/CoreObject/Asset/Mesh.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/Gfx/D3DDevice.h"

#include <gtest/gtest.h>

#include <string>

namespace
{
    constexpr const char* ROBOT_MESH = "Assets/Models/robot.glb";
    constexpr const char* ROBOT_MATERIAL = "Assets/Materials/robot.mat";
    constexpr const char* SKINNED_DEBUG_MATERIAL = "Assets/Materials/skinned_debug.mat";
    constexpr const char* SLOTS_KEY = "マテリアルスロット";

    struct RobotFixture
    {
        NS::OS::Window window{
            NS::OS::WindowDesc{.title = "マテリアルスロットの試し", .size = {64, 36}, .visible = false}};
        NS::Gfx::D3DDevice device{NS::Gfx::D3DDeviceDesc{}, window};
        NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
        NS::AssetManagerScope useAssets{assets};
    };

    // .actor を読んだ時と同じく、保存の口から書いてから組を引き直す
    void ApplySlots(NS::Model& model, const nlohmann::json& slots)
    {
        ASSERT_EQ(NS::ApplyJsonFields(&model, nlohmann::json{{SLOTS_KEY, slots}}), 0u);
        model.LoadMeshMaterials();
    }

    void LoadRobot(NS::Model& model)
    {
        model.SetMeshRef(ROBOT_MESH);
        model.SetMaterialRef(ROBOT_MATERIAL);
    }
}

// スロットが空の .actor から作った Model は、スロットの並びを確保しない
TEST(ModelMaterialSlots, AnEmptySlotListAllocatesNothing)
{
    RobotFixture fixture;
    ASSERT_TRUE(fixture.device.IsValid());
    NS::Model model;
    LoadRobot(model);
    ApplySlots(model, nlohmann::json::object());
    EXPECT_TRUE(model.MaterialSlots().empty());
    EXPECT_EQ(model.MaterialSlots().capacity(), 0u);
}

// 保存では書いたスロットだけを名前の順に書き、空なら {} を書く。読み直すと同じ JSON になる
TEST(ModelMaterialSlots, SavesOnlyTheWrittenSlotsInNameOrderAndReadsThemBack)
{
    RobotFixture fixture;
    ASSERT_TRUE(fixture.device.IsValid());
    NS::Model model;
    LoadRobot(model);
    const nlohmann::json empty = NS::SerializeSubObjFields(&model);
    ASSERT_TRUE(empty.contains(SLOTS_KEY));
    EXPECT_EQ(empty[SLOTS_KEY], nlohmann::json::object());

    ApplySlots(model, nlohmann::json{{"visor", SKINNED_DEBUG_MATERIAL}, {"body", ROBOT_MATERIAL}});
    const nlohmann::json saved = NS::SerializeSubObjFields(&model)[SLOTS_KEY];
    EXPECT_EQ(saved.dump(),
              nlohmann::json({{"body", ROBOT_MATERIAL}, {"visor", SKINNED_DEBUG_MATERIAL}}).dump());

    NS::Model reread;
    LoadRobot(reread);
    ApplySlots(reread, saved);
    EXPECT_EQ(NS::SerializeSubObjFields(&reread)[SLOTS_KEY], saved);
}

// メッシュに無い名前のスロットは保存で消えない
TEST(ModelMaterialSlots, ASlotTheMeshDoesNotHaveIsStillSaved)
{
    RobotFixture fixture;
    ASSERT_TRUE(fixture.device.IsValid());
    NS::Model model;
    LoadRobot(model);
    ApplySlots(model, nlohmann::json{{"antenna", SKINNED_DEBUG_MATERIAL}});
    EXPECT_EQ(NS::SerializeSubObjFields(&model)[SLOTS_KEY], nlohmann::json({{"antenna", SKINNED_DEBUG_MATERIAL}}));
}

// 値が "" のスロットは読む時に飛ばし、保存に "" を書かない
TEST(ModelMaterialSlots, AnEmptyPathIsSkippedWhenReading)
{
    RobotFixture fixture;
    ASSERT_TRUE(fixture.device.IsValid());
    NS::Model model;
    LoadRobot(model);
    ApplySlots(model, nlohmann::json{{"visor", ""}, {"body", SKINNED_DEBUG_MATERIAL}});
    EXPECT_EQ(NS::SerializeSubObjFields(&model)[SLOTS_KEY], nlohmann::json({{"body", SKINNED_DEBUG_MATERIAL}}));
}
