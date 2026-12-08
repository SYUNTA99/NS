#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/Core/Windows/Window.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/CoreObject/Asset/Material.h"
#include "NSlib/CoreObject/Asset/Mesh.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/Gfx/D3DDevice.h"
#include "NSlib/Gfx/D3DMaterial.h"
#include "NSlib/Gfx/D3DMesh.h"
#include "NSlib/Gfx/Render/RenderContext.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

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

    std::vector<NS::Gfx::DrawItem> Collect(const NS::Model& model)
    {
        std::vector<NS::Gfx::DrawItem> items;
        model.Collect(NS::Gfx::RenderContext{}, NS::Matrix::Identity, items);
        return items;
    }

    // メッシュの素材のうち name の番号。無ければ空
    std::optional<NS::uint32> MaterialIndexOf(const NS::Model& model, const std::string& name)
    {
        const std::vector<NS::MeshMaterial>& materials = model.MeshField()->Materials();
        for (std::size_t i = 0; i < materials.size(); ++i)
        {
            if (materials[i].name == name)
            {
                return static_cast<NS::uint32>(i);
            }
        }
        return std::nullopt;
    }

    // 範囲の添字の先頭で、items からその範囲の DrawItem を探す
    const NS::Gfx::DrawItem* FindRange(const std::vector<NS::Gfx::DrawItem>& items, const NS::SubMesh& range)
    {
        const std::vector<NS::Gfx::DrawItem>::const_iterator found =
            std::ranges::find(items, range.indexStart, &NS::Gfx::DrawItem::indexStart);
        if (found == items.end())
        {
            return nullptr;
        }
        return &*found;
    }

    void ExpectSameColour(const NS::Float3& actual, const NS::Float3& expected, const std::string& name)
    {
        EXPECT_FLOAT_EQ(actual.x, expected.x) << name;
        EXPECT_FLOAT_EQ(actual.y, expected.y) << name;
        EXPECT_FLOAT_EQ(actual.z, expected.z) << name;
    }

    // エディタの Inspector と同じく、反映の関数から .mat の値を書く
    template <typename T> void SetMaterialField(NS::Material& material, const char* name, const T& value)
    {
        const NS::FieldDesc* field = NS::FindField(material.GetReflection(), name);
        ASSERT_NE(field, nullptr) << name;
        ASSERT_EQ(field->set(&material, &value), NS::FieldWriteResult::Written) << name;
    }
}

// visor のスロットに差した .mat は、その .mat の Material・混ぜ方・基本色で描き、glb の色と透明度を掛けない。
// 差していない範囲は、スロットが空の時と同じに描く
TEST(ModelMaterialSlots, ASlotDrawsItsRangeWithTheSlotMaterialAndLeavesTheOtherRanges)
{
    RobotFixture fixture;
    ASSERT_TRUE(fixture.device.IsValid());
    NS::Model model;
    LoadRobot(model);
    const std::vector<NS::Gfx::DrawItem> before = Collect(model);
    const std::optional<NS::uint32> visor = MaterialIndexOf(model, "visor");
    ASSERT_TRUE(visor.has_value());

    ApplySlots(model, nlohmann::json{{"visor", SKINNED_DEBUG_MATERIAL}});
    const NS::Material* slot = fixture.assets.LoadMaterial(SKINNED_DEBUG_MATERIAL);
    ASSERT_NE(slot->D3D(), nullptr);
    const std::vector<NS::Gfx::DrawItem> after = Collect(model);
    const std::vector<NS::SubMesh>& ranges = model.MeshField()->SubMeshes();
    ASSERT_EQ(after.size(), ranges.size());
    const float wholeOpacity = model.MakeDrawItem(NS::Matrix::Identity).constants.opacity;
    bool sawVisor = false;
    for (const NS::SubMesh& range : ranges)
    {
        const std::string& name = model.MeshField()->Materials()[range.materialIndex].name;
        const NS::Gfx::DrawItem* drawn = FindRange(after, range);
        const NS::Gfx::DrawItem* old = FindRange(before, range);
        ASSERT_NE(drawn, nullptr) << name;
        ASSERT_NE(old, nullptr) << name;
        EXPECT_EQ(drawn->indexCount, range.indexCount) << name;
        if (range.materialIndex == *visor)
        {
            EXPECT_EQ(drawn->material, slot->D3D()) << name;
            EXPECT_EQ(drawn->blend, slot->D3D()->Blend()) << name;
            ExpectSameColour(drawn->constants.baseColor, slot->DrawColor().ToFloat3(), name);
            EXPECT_FLOAT_EQ(drawn->constants.opacity, wholeOpacity) << name;
            sawVisor = true;
            continue;
        }
        EXPECT_EQ(drawn->material, old->material) << name;
        EXPECT_EQ(drawn->blend, old->blend) << name;
        ExpectSameColour(drawn->constants.baseColor, old->constants.baseColor, name);
        EXPECT_FLOAT_EQ(drawn->constants.opacity, old->constants.opacity) << name;
    }
    EXPECT_TRUE(sawVisor);
}

// meshMaterials を選んでいない .mat でも、スロットが 1 つ効けば範囲ごとに描く。
// 差していない範囲は、元の .mat の Material とメッシュ全体を 1 つで描く時の値で描く
TEST(ModelMaterialSlots, ASlotSplitsTheRangesEvenWhenTheBaseMaterialDoesNotOptIn)
{
    RobotFixture fixture;
    ASSERT_TRUE(fixture.device.IsValid());
    NS::Model model;
    model.SetMeshRef(ROBOT_MESH);
    model.SetMaterialRef(SKINNED_DEBUG_MATERIAL);
    ASSERT_FALSE(model.MaterialField()->File().meshMaterials);
    ASSERT_EQ(Collect(model).size(), 1u);
    const std::optional<NS::uint32> visor = MaterialIndexOf(model, "visor");
    ASSERT_TRUE(visor.has_value());

    ApplySlots(model, nlohmann::json{{"visor", ROBOT_MATERIAL}});
    EXPECT_TRUE(model.DrawsMeshMaterials());
    const NS::Material* slot = fixture.assets.LoadMaterial(ROBOT_MATERIAL);
    const NS::Gfx::DrawItem whole = model.MakeDrawItem(NS::Matrix::Identity);
    const std::vector<NS::Gfx::DrawItem> items = Collect(model);
    const std::vector<NS::SubMesh>& ranges = model.MeshField()->SubMeshes();
    ASSERT_EQ(items.size(), ranges.size());
    for (const NS::SubMesh& range : ranges)
    {
        const std::string& name = model.MeshField()->Materials()[range.materialIndex].name;
        const NS::Gfx::DrawItem* drawn = FindRange(items, range);
        ASSERT_NE(drawn, nullptr) << name;
        if (range.materialIndex == *visor)
        {
            EXPECT_EQ(drawn->material, slot->D3D()) << name;
            continue;
        }
        EXPECT_EQ(drawn->material, model.MaterialField()->D3D()) << name;
        ExpectSameColour(drawn->constants.baseColor, whole.constants.baseColor, name);
        EXPECT_FLOAT_EQ(drawn->constants.opacity, whole.constants.opacity) << name;
    }
}

// メッシュに無い名前のスロットは、描く物を変えない
TEST(ModelMaterialSlots, ASlotTheMeshDoesNotHaveChangesNothingOnScreen)
{
    RobotFixture fixture;
    ASSERT_TRUE(fixture.device.IsValid());
    NS::Model model;
    model.SetMeshRef(ROBOT_MESH);
    model.SetMaterialRef(SKINNED_DEBUG_MATERIAL);
    ApplySlots(model, nlohmann::json{{"antenna", ROBOT_MATERIAL}});
    EXPECT_FALSE(model.DrawsMeshMaterials());
    const std::vector<NS::Gfx::DrawItem> items = Collect(model);
    ASSERT_EQ(items.size(), 1u);
    EXPECT_EQ(items[0].material, model.MaterialField()->D3D());
}

// 半透明の .mat をスロットに差すと、元の .mat が不透明でも Model は半透明の組へ入り、その範囲を最後に描く
TEST(ModelMaterialSlots, ATranslucentSlotMaterialMovesTheModelToTheTransparentPass)
{
    RobotFixture fixture;
    ASSERT_TRUE(fixture.device.IsValid());
    NS::Material* glass = fixture.assets.LoadMaterial(SKINNED_DEBUG_MATERIAL);
    SetMaterialField(*glass, "混ぜ方", std::string{"Alpha"});
    ASSERT_TRUE(fixture.assets.RebuildMaterial(*glass));
    ASSERT_NE(glass->D3D(), nullptr);
    ASSERT_EQ(glass->D3D()->Blend(), NS::Gfx::BlendMode::Alpha);

    NS::Model model;
    LoadRobot(model);
    ASSERT_EQ(model.MaterialField()->File().blend, NS::Gfx::BlendMode::Opaque);
    ASSERT_EQ(model.Bounds(NS::Matrix::Identity).pass, NS::Gfx::RenderPass::Opaque);
    ApplySlots(model, nlohmann::json{{"visor", SKINNED_DEBUG_MATERIAL}});
    EXPECT_EQ(model.Bounds(NS::Matrix::Identity).pass, NS::Gfx::RenderPass::Transparent);
    const std::vector<NS::Gfx::DrawItem> items = Collect(model);
    ASSERT_FALSE(items.empty());
    EXPECT_EQ(items.back().material, glass->D3D());
    EXPECT_EQ(items.back().blend, NS::Gfx::BlendMode::Alpha);
}

// 色の上書きの間は、スロットを使わずに全部の範囲を同じ色で塗る
TEST(ModelMaterialSlots, TheColourOverrideIgnoresTheSlots)
{
    RobotFixture fixture;
    ASSERT_TRUE(fixture.device.IsValid());
    NS::Model model;
    LoadRobot(model);
    model.SetColorOverride(NS::Color{NS::Vector3{1.0f, 0.25f, 0.0f}});
    const std::vector<NS::Gfx::DrawItem> before = Collect(model);
    ApplySlots(model, nlohmann::json{{"visor", SKINNED_DEBUG_MATERIAL}});
    const std::vector<NS::Gfx::DrawItem> after = Collect(model);
    ASSERT_EQ(after.size(), before.size());
    for (std::size_t i = 0; i < after.size(); ++i)
    {
        EXPECT_EQ(after[i].material, before[i].material) << i;
        ExpectSameColour(after[i].constants.baseColor, before[i].constants.baseColor, std::to_string(i));
    }
}

// 元の .mat が範囲ごとに描かない Model では、色の上書きの間は範囲に分けずにメッシュ全体を 1 つで描く
TEST(ModelMaterialSlots, TheColourOverrideDrawsASlotOnlyModelAsOneItem)
{
    RobotFixture fixture;
    ASSERT_TRUE(fixture.device.IsValid());
    NS::Model model;
    model.SetMeshRef(ROBOT_MESH);
    model.SetMaterialRef(SKINNED_DEBUG_MATERIAL);
    ApplySlots(model, nlohmann::json{{"visor", ROBOT_MATERIAL}});
    ASSERT_TRUE(model.DrawsMeshMaterials());
    model.SetColorOverride(NS::Color{NS::Vector3{1.0f, 0.25f, 0.0f}});
    EXPECT_FALSE(model.DrawsMeshMaterials());
    EXPECT_EQ(Collect(model).size(), 1u);
}

// 名前が空のキーは、メッシュのどの範囲にも当たらないので読まない
TEST(ModelMaterialSlots, AnEmptySlotNameIsNotRead)
{
    RobotFixture fixture;
    ASSERT_TRUE(fixture.device.IsValid());
    NS::Model model;
    LoadRobot(model);
    ApplySlots(model, nlohmann::json{{"", SKINNED_DEBUG_MATERIAL}});
    EXPECT_TRUE(model.MaterialSlots().empty());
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
