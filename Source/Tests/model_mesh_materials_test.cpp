#include "NSlib/Core/Geometry/MeshGeometry.h"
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

#include "GlbConverter.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace
{
    constexpr const char* ROBOT_MESH = "Assets/Models/robot.glb";
    constexpr const char* ROBOT_MATERIAL = "Assets/Materials/robot.mat";

    // Model を通さずに、変換済みのロボットのファイルを読む
    std::optional<NS::SkinnedMeshData> ReadRobotMesh()
    {
        const std::optional<std::string> path = NS::ResolveContentPath(ROBOT_MESH);
        if (!path)
        {
            return std::nullopt;
        }
        const std::optional<std::vector<std::byte>> bytes =
            NS::OS::FileSystem::ReadAllBytes(*path + std::string{NS::COMPILED_MESH_SUFFIX});
        if (!bytes)
        {
            return std::nullopt;
        }
        std::optional<NS::CompiledMesh> mesh = NS::LoadMeshData(*bytes);
        if (!mesh || !std::holds_alternative<NS::SkinnedMeshData>(*mesh))
        {
            return std::nullopt;
        }
        return std::get<NS::SkinnedMeshData>(std::move(*mesh));
    }

    std::optional<NS::SkinnedMeshGeometry> ReadRobotGeometry()
    {
        std::optional<NS::SkinnedMeshData> mesh = ReadRobotMesh();
        if (!mesh)
        {
            return std::nullopt;
        }
        return std::move(mesh->first);
    }

    // エディタの Inspector と同じく、反映の口から .mat の値を書く
    template <typename T> void SetMaterialField(NS::Material& material, const char* name, const T& value)
    {
        const NS::FieldDesc* field = NS::FindField(material.GetReflection(), name);
        ASSERT_NE(field, nullptr) << name;
        ASSERT_EQ(field->set(&material, &value), NS::FieldWriteResult::Written) << name;
    }

    // 材質の値 emissive の今の値。シェーダーに無ければ空
    std::vector<double> EmissiveOf(const NS::Material& material)
    {
        for (const NS::Gfx::ShaderParam& param : material.ParamLayout().params)
        {
            if (param.name == "emissive")
            {
                return material.ParamValue(param).numbers;
            }
        }
        return {};
    }

    bool Glows(const std::vector<double>& emissive)
    {
        for (const double value : emissive)
        {
            if (value > 0.0)
            {
                return true;
            }
        }
        return false;
    }

    bool EndsWith(const std::string& text, const std::string& tail)
    {
        return text.size() >= tail.size() && text.compare(text.size() - tail.size(), tail.size(), tail) == 0;
    }

    struct RobotFixture
    {
        NS::OS::Window window{NS::OS::WindowDesc{.title = "素材ごとの範囲の試し", .size = {64, 36}, .visible = false}};
        NS::Gfx::D3DDevice device{NS::Gfx::D3DDeviceDesc{}, window};
        NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
        NS::AssetManagerScope useAssets{assets};
    };
}

// meshMaterials を選んだ .mat では、ファイルの素材ごとに範囲を分け、素材の色・発光・テクスチャで描く
TEST(ModelMeshMaterials, OptedInMaterialDrawsOneRangePerFileMaterialWithItsColourAndGlow)
{
    RobotFixture fixture;
    ASSERT_TRUE(fixture.device.IsValid());
    const std::optional<NS::SkinnedMeshGeometry> geometry = ReadRobotGeometry();
    ASSERT_TRUE(geometry.has_value());
    ASSERT_EQ(geometry->subMeshes.size(), 7u);

    NS::Model model;
    model.SetMeshRef(ROBOT_MESH);
    model.SetMaterialRef(ROBOT_MATERIAL);
    ASSERT_TRUE(model.MaterialField()->File().meshMaterials);
    ASSERT_TRUE(model.DrawsMeshMaterials());

    std::vector<NS::Gfx::DrawItem> items;
    model.Collect(NS::Gfx::RenderContext{}, NS::Matrix::Identity, items);
    ASSERT_EQ(items.size(), geometry->subMeshes.size());

    const NS::MeshMaterialSet* set = fixture.assets.LoadMeshMaterials(*model.MaterialField(), *model.MeshField());
    ASSERT_NE(set, nullptr);
    NS::uint32 next = 0;
    bool sawGlow = false;
    for (std::size_t i = 0; i < items.size(); ++i)
    {
        const NS::Gfx::DrawItem& item = items[i];
        const NS::SubMesh& range = geometry->subMeshes[i];
        const NS::MeshMaterial& source = geometry->materials[range.materialIndex];
        // 範囲は添字の先頭から隙間なく続く
        EXPECT_EQ(item.indexStart, next) << source.name;
        EXPECT_EQ(item.indexStart, range.indexStart) << source.name;
        EXPECT_EQ(item.indexCount, range.indexCount) << source.name;
        next = item.indexStart + item.indexCount;
        EXPECT_EQ(item.mesh, model.GetMesh()->D3D());

        // 描く Material は素材ごとの組の物で、.mat の物ではない
        const NS::Material* material = set->lit[range.materialIndex];
        EXPECT_EQ(item.material, material->D3D()) << source.name;
        EXPECT_NE(item.material, model.MaterialField()->D3D()) << source.name;

        // 基本色は .mat の白にファイルの線形の色を表示の値へ寄せて掛けた物
        EXPECT_NEAR(item.constants.baseColor.x, std::pow(source.baseColor.x, 1.0f / 2.2f), 1e-5f) << source.name;
        EXPECT_NEAR(item.constants.baseColor.y, std::pow(source.baseColor.y, 1.0f / 2.2f), 1e-5f) << source.name;
        EXPECT_NEAR(item.constants.baseColor.z, std::pow(source.baseColor.z, 1.0f / 2.2f), 1e-5f) << source.name;

        const std::vector<double> emissive = EmissiveOf(*material);
        ASSERT_EQ(emissive.size(), 3u) << source.name;
        EXPECT_NEAR(emissive[2], source.emissive.z, 1e-5) << source.name;
        if (source.name == "seam" || source.name == "eye")
        {
            EXPECT_TRUE(Glows(emissive)) << source.name;
            sawGlow = true;
        }
        // ロボットは全部の素材が 1 枚の基本色アトラスを使う
        ASSERT_FALSE(source.baseColorTexture.empty()) << source.name;
        EXPECT_TRUE(EndsWith(material->TexturePath(0), "Models/" + source.baseColorTexture)) << material->TexturePath(0);
        if (!source.normalTexture.empty())
        {
            EXPECT_TRUE(EndsWith(material->TexturePath(1), "Models/" + source.normalTexture)) << material->TexturePath(1);
        }
        else
        {
            EXPECT_TRUE(EndsWith(material->TexturePath(1), "flat_normal.png")) << material->TexturePath(1);
        }
    }
    EXPECT_EQ(next, model.GetMesh()->D3D()->IndexCount());
    EXPECT_TRUE(sawGlow);
    EXPECT_EQ(model.Bounds(NS::Matrix::Identity).pass, NS::Gfx::RenderPass::Opaque);
    // 全体を 1 つで描く口は、前と同じく .mat の Material でメッシュ全体を描く
    const NS::Gfx::DrawItem whole = model.MakeDrawItem(NS::Matrix::Identity);
    EXPECT_EQ(whole.material, model.MaterialField()->D3D());
    EXPECT_EQ(whole.indexCount, 0u);
}

// 色の上書きは全部の範囲を同じ色で塗り、発光を消す。写しも同じ範囲で半透明に描く
TEST(ModelMeshMaterials, ColourOverridePaintsEveryRangeAndTurnsTheGlowOff)
{
    RobotFixture fixture;
    ASSERT_TRUE(fixture.device.IsValid());
    NS::Model model;
    model.SetMeshRef(ROBOT_MESH);
    model.SetMaterialRef(ROBOT_MATERIAL);
    const NS::MeshMaterialSet* set = fixture.assets.LoadMeshMaterials(*model.MaterialField(), *model.MeshField());
    ASSERT_NE(set, nullptr);
    const std::vector<NS::SubMesh>& ranges = model.MeshField()->SubMeshes();
    const NS::Color paint{NS::Vector3{1.0f, 0.25f, 0.0f}};
    model.SetColorOverride(paint);

    std::vector<NS::Gfx::DrawItem> items;
    model.Collect(NS::Gfx::RenderContext{}, NS::Matrix::Identity, items);
    ASSERT_EQ(items.size(), ranges.size());
    bool sawGlowRemoved = false;
    for (std::size_t i = 0; i < items.size(); ++i)
    {
        const NS::uint32 materialIndex = ranges[i].materialIndex;
        EXPECT_FLOAT_EQ(items[i].constants.baseColor.x, 1.0f);
        EXPECT_FLOAT_EQ(items[i].constants.baseColor.y, 0.25f);
        EXPECT_FLOAT_EQ(items[i].constants.baseColor.z, 0.0f);
        const NS::Material* plain = set->plain[materialIndex];
        EXPECT_EQ(items[i].material, plain->D3D());
        EXPECT_FALSE(Glows(EmissiveOf(*plain)));
        if (set->plain[materialIndex] != set->lit[materialIndex])
        {
            EXPECT_TRUE(Glows(EmissiveOf(*set->lit[materialIndex])));
            sawGlowRemoved = true;
        }
    }
    EXPECT_TRUE(sawGlowRemoved);

    const NS::ModelDraw copy{.offset = NS::Vector3{1.0f, 0.0f, 0.0f}, .opacity = 0.5f};
    model.SetCopies(std::span<const NS::ModelDraw>{&copy, 1}, 0);
    std::vector<NS::Gfx::DrawItem> copies;
    model.CollectCopies(NS::Gfx::RenderContext{}, NS::Matrix::Identity, copies);
    ASSERT_EQ(copies.size(), ranges.size());
    for (std::size_t i = 0; i < copies.size(); ++i)
    {
        EXPECT_EQ(copies[i].blend, NS::Gfx::BlendMode::Alpha);
        EXPECT_FLOAT_EQ(copies[i].constants.opacity, 0.5f);
        EXPECT_EQ(copies[i].indexStart, items[i].indexStart);
        EXPECT_EQ(copies[i].material, items[i].material);
    }
}

// meshMaterials を選ばない .mat と、範囲を持たないメッシュは、前と同じくメッシュ全体を 1 つで描く
TEST(ModelMeshMaterials, WithoutTheOptInOrRangesTheWholeMeshDrawsOnce)
{
    RobotFixture fixture;
    ASSERT_TRUE(fixture.device.IsValid());
    NS::Model model;
    model.SetMeshRef(ROBOT_MESH);
    model.SetMaterialRef("Assets/Materials/skinned_debug.mat");
    ASSERT_FALSE(model.MeshField()->SubMeshes().empty());
    EXPECT_FALSE(model.DrawsMeshMaterials());
    std::vector<NS::Gfx::DrawItem> items;
    model.Collect(NS::Gfx::RenderContext{}, NS::Matrix::Identity, items);
    ASSERT_EQ(items.size(), 1u);
    EXPECT_EQ(items[0].indexCount, 0u);
    EXPECT_EQ(items[0].material, model.MaterialField()->D3D());

    // 選んだ .mat でも、組み込みの箱は範囲を持たない
    model.SetMaterialRef(ROBOT_MATERIAL);
    model.SetMeshRef("cube");
    EXPECT_FALSE(model.DrawsMeshMaterials());
    items.clear();
    model.Collect(NS::Gfx::RenderContext{}, NS::Matrix::Identity, items);
    EXPECT_EQ(items.size(), 1u);

    // 描くメッシュだけを差し替えた間は、組を作ったメッシュと違うので全体を 1 つで描く
    model.SetMeshRef(ROBOT_MESH);
    ASSERT_TRUE(model.DrawsMeshMaterials());
    model.SetMesh(fixture.assets.LoadMesh("cube"));
    EXPECT_FALSE(model.DrawsMeshMaterials());
    items.clear();
    model.Collect(NS::Gfx::RenderContext{}, NS::Matrix::Identity, items);
    EXPECT_EQ(items.size(), 1u);
}

// .mat を書き換えて作り直すと、素材ごとの組も同じ組のまま今の値で作り直し、meshMaterials を外せば全体を 1 つで描く
TEST(ModelMeshMaterials, EditingTheBaseMaterialReachesEveryRange)
{
    RobotFixture fixture;
    ASSERT_TRUE(fixture.device.IsValid());
    NS::Model model;
    model.SetMeshRef(ROBOT_MESH);
    model.SetMaterialRef(ROBOT_MATERIAL);
    NS::Material* base = fixture.assets.LoadMaterial(ROBOT_MATERIAL);
    ASSERT_EQ(base, model.MaterialField());
    const NS::MeshMaterialSet* set = fixture.assets.LoadMeshMaterials(*base, *model.MeshField());
    ASSERT_NE(set, nullptr);
    const std::size_t rangeCount = model.MeshField()->SubMeshes().size();

    SetMaterialField(*base, "混ぜ方", std::string{"Alpha"});
    ASSERT_TRUE(fixture.assets.RebuildMaterial(*base));
    EXPECT_EQ(fixture.assets.LoadMeshMaterials(*base, *model.MeshField()), set);
    std::vector<NS::Gfx::DrawItem> items;
    model.Collect(NS::Gfx::RenderContext{}, NS::Matrix::Identity, items);
    ASSERT_EQ(items.size(), rangeCount);
    for (const NS::Gfx::DrawItem& item : items)
    {
        EXPECT_EQ(item.blend, NS::Gfx::BlendMode::Alpha);
    }
    EXPECT_EQ(model.Bounds(NS::Matrix::Identity).pass, NS::Gfx::RenderPass::Transparent);

    SetMaterialField(*base, "メッシュの素材で描く", false);
    ASSERT_TRUE(fixture.assets.RebuildMaterial(*base));
    EXPECT_FALSE(model.DrawsMeshMaterials());
    items.clear();
    model.Collect(NS::Gfx::RenderContext{}, NS::Matrix::Identity, items);
    EXPECT_EQ(items.size(), 1u);

    // 選び直した後に組を引き直すと、また範囲ごとに描く
    SetMaterialField(*base, "メッシュの素材で描く", true);
    ASSERT_TRUE(fixture.assets.RebuildMaterial(*base));
    model.LoadMeshMaterials();
    EXPECT_TRUE(model.DrawsMeshMaterials());
    items.clear();
    model.Collect(NS::Gfx::RenderContext{}, NS::Matrix::Identity, items);
    EXPECT_EQ(items.size(), rangeCount);
}

// 透ける素材 (glTF の BLEND で透明度が 1 未満) の範囲は、不透明の .mat からでも混ぜて描き、Model は半透明の組へ入る
TEST(ModelMeshMaterials, ATranslucentFileMaterialMovesTheModelToTheTransparentPass)
{
    using NS::OS::FileSystem;
    RobotFixture fixture;
    ASSERT_TRUE(fixture.device.IsValid());
    std::optional<NS::SkinnedMeshData> mesh = ReadRobotMesh();
    ASSERT_TRUE(mesh.has_value());
    constexpr std::size_t TRANSLUCENT = 3;
    ASSERT_GT(mesh->first.materials.size(), TRANSLUCENT);
    mesh->first.materials[TRANSLUCENT].baseAlpha = 0.5f;
    // テクスチャはロボットのフォルダにあるので、書き出す先では引かない
    for (NS::MeshMaterial& material : mesh->first.materials)
    {
        material.normalTexture.clear();
    }

    const std::string name = "Assets/TestOutput/TranslucentRobot.glb";
    const std::string meshPath =
        FileSystem::Combine(FileSystem::ContentRoot(), name) + std::string{NS::COMPILED_MESH_SUFFIX};
    struct Output
    {
        std::string path;
        ~Output()
        {
            if (FileSystem::Exists(path))
            {
                (void)FileSystem::RemoveFile(path);
            }
        }
    } output{meshPath};
    ASSERT_TRUE(FileSystem::CreateDirectories(FileSystem::ParentDirectory(meshPath)));
    ASSERT_TRUE(FileSystem::WriteAllBytes(meshPath, NS::EncodeMesh(NS::CompiledMesh{*mesh})));

    NS::Model model;
    model.SetMeshRef(name);
    model.SetMaterialRef(ROBOT_MATERIAL);
    ASSERT_EQ(model.MaterialField()->File().blend, NS::Gfx::BlendMode::Opaque);
    ASSERT_TRUE(model.DrawsMeshMaterials());
    std::vector<NS::Gfx::DrawItem> items;
    model.Collect(NS::Gfx::RenderContext{}, NS::Matrix::Identity, items);
    ASSERT_EQ(items.size(), mesh->first.subMeshes.size());
    // 透ける範囲 (3 番) はファイルでは不透明の範囲の間にあるが、同じ Model の不透明の範囲を全部描いた後に描く
    bool sawTranslucent = false;
    for (std::size_t i = 0; i < items.size(); ++i)
    {
        const std::vector<NS::SubMesh>::const_iterator range =
            std::ranges::find(mesh->first.subMeshes, items[i].indexStart, &NS::SubMesh::indexStart);
        ASSERT_NE(range, mesh->first.subMeshes.end()) << i;
        if (range->materialIndex == TRANSLUCENT)
        {
            EXPECT_EQ(items[i].blend, NS::Gfx::BlendMode::Alpha) << i;
            EXPECT_FLOAT_EQ(items[i].constants.opacity, 0.5f) << i;
            sawTranslucent = true;
        }
        else
        {
            EXPECT_EQ(items[i].blend, NS::Gfx::BlendMode::Opaque) << i;
            EXPECT_FALSE(sawTranslucent) << i;
        }
    }
    EXPECT_TRUE(sawTranslucent);
    EXPECT_EQ(model.Bounds(NS::Matrix::Identity).pass, NS::Gfx::RenderPass::Transparent);
}

// 保存の口から別のマテリアルを書いた時は、前のマテリアルから作った組で描かず、新しいマテリアルでメッシュ全体を描く
TEST(ModelMeshMaterials, WritingAnotherMaterialThroughTheFieldStopsUsingTheOldSet)
{
    RobotFixture fixture;
    ASSERT_TRUE(fixture.device.IsValid());
    NS::Model model;
    model.SetMeshRef(ROBOT_MESH);
    model.SetMaterialRef(ROBOT_MATERIAL);
    ASSERT_TRUE(model.DrawsMeshMaterials());

    const nlohmann::json written{{"マテリアル", "Assets/Materials/skinned_debug.mat"}};
    ASSERT_EQ(NS::ApplyJsonFields(&model, written), 0u);
    EXPECT_FALSE(model.DrawsMeshMaterials());
    std::vector<NS::Gfx::DrawItem> items;
    model.Collect(NS::Gfx::RenderContext{}, NS::Matrix::Identity, items);
    ASSERT_EQ(items.size(), 1u);
    EXPECT_EQ(items[0].material, model.MaterialField()->D3D());
}
