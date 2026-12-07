#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/CoreObject/Asset/Material.h"
#include "NSlib/CoreObject/Asset/MaterialFile.h"
#include "NSlib/CoreObject/Asset/Shader.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"
#include "NSlib/Gfx/D3DMaterial.h"
#include "NSlib/Gfx/D3DDevice.h"
#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/Core/Windows/Window.h"
#include "TestLogCapture.h"

#include <gtest/gtest.h>

#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace
{
    std::string ReadStringField(const NS::Material& material, const char* name)
    {
        const NS::FieldDesc* field = NS::FindField(material.GetReflection(), name);
        if (field == nullptr || field->type != NS::FieldType::String)
        {
            ADD_FAILURE() << "文字列の欄が無い: " << name;
            return {};
        }
        std::string value;
        field->get(&material, &value);
        return value;
    }

    void WriteStringField(NS::Material& material, const char* name, const std::string& value)
    {
        const NS::FieldDesc* field = NS::FindField(material.GetReflection(), name);
        ASSERT_NE(field, nullptr) << name;
        ASSERT_EQ(field->set(&material, &value), NS::FieldWriteResult::Written) << name;
    }

    std::string ContentPath(const char* relative)
    {
        return NS::OS::FileSystem::Normalize(NS::OS::FileSystem::Combine(NS::OS::FileSystem::ContentRoot(), relative));
    }
}

TEST(MaterialFile, MaterialLoadedFromAPathHoldsTheValuesOfTheFile)
{
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    const NS::Material* material = assets.LoadMaterial("Assets/Materials/goal_flag.mat");
    ASSERT_NE(material, nullptr);
    EXPECT_EQ(ReadStringField(*material, "頂点シェーダー"), "Shaders/standard.vs.hlsl");
    EXPECT_EQ(ReadStringField(*material, "ピクセルシェーダー"), "Shaders/lit.ps.hlsl");
    EXPECT_EQ(ReadStringField(*material, "混ぜ方"), "Opaque");
    EXPECT_EQ(ReadStringField(*material, "テクスチャ 1"), "Assets/Textures/goal_flag.png");
    EXPECT_EQ(ReadStringField(*material, "テクスチャ 2"), "");

    const NS::Material* stone = assets.LoadMaterial("Assets/Materials/stone.mat");
    ASSERT_NE(stone, nullptr);
    const NS::FieldDesc* colorField = NS::FindField(stone->GetReflection(), "基本の色");
    ASSERT_NE(colorField, nullptr);
    ASSERT_EQ(colorField->type, NS::FieldType::Color);
    NS::Color color;
    colorField->get(stone, &color);
    EXPECT_FLOAT_EQ(color.r, 0.6f);
    EXPECT_FLOAT_EQ(color.g, 0.6f);
    EXPECT_FLOAT_EQ(color.b, 0.65f);
    EXPECT_EQ(ReadStringField(*stone, "混ぜ方"), "Opaque");
}

TEST(MaterialFile, MaterialPointsAtTheShaderOfItsPath)
{
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    const NS::Material* flag = assets.LoadMaterial("Assets/Materials/goal_flag.mat");
    const NS::Material* stone = assets.LoadMaterial("Assets/Materials/stone.mat");
    ASSERT_NE(flag, nullptr);
    ASSERT_NE(stone, nullptr);
    ASSERT_NE(flag->VertexShader(), nullptr);
    EXPECT_EQ(flag->VertexShader()->Path(), ContentPath("Shaders/standard.vs.hlsl"));
    EXPECT_EQ(flag->PixelShader()->Path(), ContentPath("Shaders/lit.ps.hlsl"));
    EXPECT_EQ(flag->VertexShader(), stone->VertexShader());
}

TEST(MaterialFile, PlayerAndShadowFilesHoldTheValuesTheyWereBuiltFrom)
{
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    const NS::Material* shadow = assets.LoadMaterial("Assets/Materials/shadow.mat");
    ASSERT_FALSE(shadow->IsEmpty());
    EXPECT_EQ(ReadStringField(*shadow, "頂点シェーダー"), "Shaders/standard.vs.hlsl");
    EXPECT_EQ(ReadStringField(*shadow, "ピクセルシェーダー"), "Shaders/soft_circle.ps.hlsl");
    EXPECT_EQ(ReadStringField(*shadow, "混ぜ方"), "Alpha");
    EXPECT_EQ(ReadStringField(*shadow, "テクスチャ 1"), "");
    const NS::Material* player = assets.LoadMaterial("Assets/Materials/player.mat");
    ASSERT_FALSE(player->IsEmpty());
    EXPECT_EQ(ReadStringField(*player, "頂点シェーダー"), "Shaders/standard.vs.hlsl");
    EXPECT_EQ(ReadStringField(*player, "ピクセルシェーダー"), "Shaders/lit.ps.hlsl");
    EXPECT_EQ(ReadStringField(*player, "混ぜ方"), "Opaque");
    EXPECT_EQ(ReadStringField(*player, "テクスチャ 1"), "Assets/Textures/cube_test.png");
    EXPECT_EQ(ReadStringField(*player, "テクスチャ 2"), "");
}

TEST(MaterialFile, BlendFieldKeepsItsValueForAnUnknownSpelling)
{
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    NS::Material* material = assets.LoadMaterial("Assets/Materials/shadow.mat");
    ASSERT_NE(material, nullptr);
    WriteStringField(*material, "混ぜ方", "alpha");
    EXPECT_EQ(ReadStringField(*material, "混ぜ方"), "Alpha");
    const std::optional<std::string> written = assets.MakeMaterialFileJson(*material);
    ASSERT_TRUE(written.has_value());
    NS::MaterialFileDesc reread{};
    std::string error;
    ASSERT_TRUE(NS::ParseMaterialJson(*written, reread, error)) << error;
    EXPECT_EQ(reread.blend, NS::Gfx::BlendMode::Alpha);

    WriteStringField(*material, "混ぜ方", "Additive");
    EXPECT_EQ(ReadStringField(*material, "混ぜ方"), "Additive");
}

TEST(MaterialFile, WritingWhatWasReadGivesTheSameFile)
{
    const std::vector<std::string> files =
        NS::OS::FileSystem::ListFiles(ContentPath("Assets/Materials"), ".mat");
    ASSERT_FALSE(files.empty());
    for (const std::string& file : files)
    {
        const std::optional<std::string> text = NS::OS::FileSystem::ReadAllText(file);
        ASSERT_TRUE(text.has_value()) << file;
        NS::MaterialFileDesc read{};
        std::string error;
        ASSERT_TRUE(NS::ParseMaterialJson(*text, read, error)) << file << ": " << error;

        const std::optional<std::string> written = NS::MakeMaterialJson(read);
        ASSERT_TRUE(written.has_value()) << file;
        EXPECT_EQ(*written, *text) << file;

        NS::MaterialFileDesc reread{};
        ASSERT_TRUE(NS::ParseMaterialJson(*written, reread, error)) << file << ": " << error;
        EXPECT_EQ(reread.vertexShader, read.vertexShader) << file;
        EXPECT_EQ(reread.pixelShader, read.pixelShader) << file;
        EXPECT_EQ(reread.textures, read.textures) << file;
        EXPECT_EQ(reread.baseColor, read.baseColor) << file;
        EXPECT_EQ(reread.blend, read.blend) << file;
        EXPECT_EQ(reread.meshMaterials, read.meshMaterials) << file;
    }
}

// meshMaterials は選んだ .mat にだけ書き、読み直すと同じ値に戻る
TEST(MaterialFile, MeshMaterialsIsWrittenOnlyWhenChosen)
{
    NS::MaterialFileDesc file{.vertexShader = "Shaders/skinned_mapped.vs.hlsl",
                              .pixelShader = "Shaders/lit_mapped.ps.hlsl"};
    const std::optional<std::string> plain = NS::MakeMaterialJson(file);
    ASSERT_TRUE(plain.has_value());
    EXPECT_EQ(plain->find("meshMaterials"), std::string::npos);

    file.meshMaterials = true;
    const std::optional<std::string> chosen = NS::MakeMaterialJson(file);
    ASSERT_TRUE(chosen.has_value());
    NS::MaterialFileDesc reread{};
    std::string error;
    ASSERT_TRUE(NS::ParseMaterialJson(*chosen, reread, error)) << error;
    EXPECT_TRUE(reread.meshMaterials) << *chosen;
}

// シェーダーの材質の値は params に名前で書き、読み直すと同じ値に戻る
TEST(MaterialFile, ParamsRoundTripByName)
{
    NS::MaterialFileDesc file{.vertexShader = "Shaders/standard.vs.hlsl", .pixelShader = "Shaders/lit.ps.hlsl"};
    file.params["textureScale"] = NS::MaterialParamValue{.numbers = {0.16}};
    file.params["tint"] = NS::MaterialParamValue{.numbers = {0.2, 0.4, 0.6}};
    file.params["enabled"] = NS::MaterialParamValue{.isBool = true, .numbers = {1.0}};
    file.params["mode"] = NS::MaterialParamValue{.numbers = {2.0}};

    const std::optional<std::string> written = NS::MakeMaterialJson(file);
    ASSERT_TRUE(written.has_value());
    NS::MaterialFileDesc reread{};
    std::string error;
    ASSERT_TRUE(NS::ParseMaterialJson(*written, reread, error)) << error;
    EXPECT_EQ(reread.params, file.params) << *written;
}

// .mat の値はシェーダーを反射した並びの項目に届く
TEST(MaterialFile, ValuesInTheFileReachTheReflectedShaderParams)
{
    NS::OS::Window window(NS::OS::WindowDesc{.title = "マテリアルの値の試し", .size = {64, 64}, .visible = false});
    NS::Gfx::D3DDevice device(NS::Gfx::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    const auto valueOf = [](const NS::Material& material, std::string_view name)
    {
        for (const NS::Gfx::ShaderParam& param : material.ParamLayout().params)
        {
            if (param.name == name)
            {
                return material.ParamValue(param).numbers;
            }
        }
        return std::vector<double>{};
    };

    const NS::Material* missing = assets.LoadMaterial("Assets/Materials/missing.mat");
    EXPECT_EQ(valueOf(*missing, "useFixedColor"), std::vector<double>{1.0});
    EXPECT_EQ(valueOf(*missing, "fixedColor"), (std::vector<double>{1.0, 0.0, 1.0}));

    const NS::Material* stone = assets.LoadMaterial("Assets/Materials/stone.mat");
    EXPECT_EQ(valueOf(*stone, "worldProjection"), std::vector<double>{1.0});
    EXPECT_EQ(valueOf(*stone, "textureScale"), std::vector<double>{0.16});
    EXPECT_EQ(valueOf(*stone, "alphaCutoff"), std::vector<double>{0.0});

    const NS::Material* leaves = assets.LoadMaterial("Assets/Materials/apricot_ruins/nature/leaf_sprays.mat");
    EXPECT_EQ(valueOf(*leaves, "alphaCutoff"), std::vector<double>{0.45});
    const NS::Material* contact = assets.LoadMaterial("Assets/Materials/apricot_ruins/crafted/contact.mat");
    EXPECT_EQ(valueOf(*contact, "strength"), std::vector<double>{0.54});

    // 値を書かない .mat はシェーダーの初期値で、UV で貼りアクターの色を使う
    const NS::Material* flag = assets.LoadMaterial("Assets/Materials/goal_flag.mat");
    EXPECT_EQ(valueOf(*flag, "worldProjection"), std::vector<double>{0.0});
    EXPECT_EQ(valueOf(*flag, "textureScale"), std::vector<double>{1.0});
    const NS::Material* flat = assets.LoadMaterial("Assets/Materials/flat.mat");
    EXPECT_EQ(valueOf(*flat, "useFixedColor"), std::vector<double>{0.0});
    assets.Clear();
}

TEST(MaterialFile, BadParamValuesAreDroppedOneByOne)
{
    constexpr const char* TEXT = R"({
  "vs": "Shaders/standard.vs.hlsl",
  "ps": "Shaders/lit.ps.hlsl",
  "blend": "Additive",
  "params": {
    "good": 1.5,
    "text": "abc",
    "five": [1.0, 2.0, 3.0, 4.0, 5.0],
    "empty": [],
    "mixed": [1.0, true],
    "pair": [0.25, 0.5]
  }
})";
    const TestLogCapture log;
    NS::MaterialFileDesc read{};
    std::string error;
    ASSERT_TRUE(NS::ParseMaterialJson(TEXT, read, error)) << error;
    EXPECT_EQ(read.blend, NS::Gfx::BlendMode::Additive);
    ASSERT_EQ(read.params.size(), 2u);
    EXPECT_EQ(read.params.at("good").numbers, std::vector<double>{1.5});
    EXPECT_EQ(read.params.at("pair").numbers, (std::vector<double>{0.25, 0.5}));
    EXPECT_EQ(log.WarningCount(), 4);
}

TEST(MaterialFile, SetParamValueKeepsOnlyValuesThatFitTheParam)
{
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    NS::Material* material = assets.LoadMaterial("Assets/Materials/stone.mat");
    NS::Gfx::ShaderParam scale;
    scale.name = "textureScale";
    scale.type = NS::Gfx::ShaderParamType::Float;
    scale.size = 4;
    scale.used = true;

    EXPECT_TRUE(material->SetParamValue(scale, NS::MaterialParamValue{.numbers = {0.16}}));
    {
        const TestLogCapture log;
        EXPECT_FALSE(material->SetParamValue(scale, NS::MaterialParamValue{.isBool = true, .numbers = {1.0}}));
        EXPECT_EQ(log.WarningCount(), 1);
    }
    EXPECT_EQ(material->ParamValue(scale).numbers, std::vector<double>{0.16});

    const std::optional<std::string> written = assets.MakeMaterialFileJson(*material);
    ASSERT_TRUE(written.has_value());
    NS::MaterialFileDesc reread{};
    std::string error;
    ASSERT_TRUE(NS::ParseMaterialJson(*written, reread, error)) << error;
    EXPECT_EQ(reread.params.at("textureScale").numbers, std::vector<double>{0.16});
}

// Inspector の枠より多いテクスチャと、JSON に書けない色と、読む時に捨てる材質の値は書かない
TEST(MaterialFile, ValuesTheFieldsCannotHoldAreNotWritten)
{
    NS::MaterialFileDesc file{.vertexShader = "Shaders/standard.vs.hlsl", .pixelShader = "Shaders/lit.ps.hlsl"};
    file.textures.assign(4, "Assets/Textures/cube_test.png");
    EXPECT_TRUE(NS::MakeMaterialJson(file).has_value());
    file.textures.push_back("Assets/Textures/cube_test.png");
    EXPECT_FALSE(NS::MakeMaterialJson(file).has_value());

    file.textures.clear();
    file.baseColor.y = std::numeric_limits<float>::quiet_NaN();
    EXPECT_FALSE(NS::MakeMaterialJson(file).has_value());

    file.baseColor.y = 1.0f;
    for (const NS::MaterialParamValue& bad :
         {NS::MaterialParamValue{},
          NS::MaterialParamValue{.numbers = {1.0, 2.0, 3.0, 4.0, 5.0}},
          NS::MaterialParamValue{.numbers = {std::numeric_limits<double>::infinity()}},
          NS::MaterialParamValue{.isBool = true, .numbers = {1.0, 0.0}}})
    {
        file.params["bad"] = bad;
        EXPECT_FALSE(NS::MakeMaterialJson(file).has_value()) << bad.numbers.size();
    }
}

TEST(MaterialFile, OnlyMaterialsReadFromAFileAreWritten)
{
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    EXPECT_TRUE(assets.MakeMaterialFileJson(*assets.LoadMaterial("Assets/Materials/stone.mat")).has_value());
    EXPECT_FALSE(assets.MakeMaterialFileJson(*assets.LoadMaterial("")).has_value());
    const TestLogCapture log;
    EXPECT_FALSE(
        assets.MakeMaterialFileJson(*assets.LoadMaterial("Assets/Materials/__ns_missing__.mat")).has_value());
    // 読めないマテリアルは ReadAllBytes の 1 行だけで、同じ失敗を書き直さない
    EXPECT_EQ(log.ErrorCount(), 1);
}

TEST(MaterialFile, FailedRebuildKeepsThePreviousD3DMaterial)
{
    ASSERT_EQ(NS::Gfx::D3DDevice::Current(), nullptr);
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    NS::Material* material = assets.LoadMaterial("Assets/Materials/stone.mat");
    const NS::Gfx::D3DMaterial* drawn = material->D3D();
    ASSERT_NE(drawn, nullptr);

    WriteStringField(*material, "混ぜ方", "Additive");
    EXPECT_FALSE(assets.RebuildMaterial(*material));
    EXPECT_EQ(material->D3D(), drawn);
    EXPECT_EQ(assets.LoadMaterial("Assets/Materials/stone.mat"), material);
}

TEST(MaterialFile, RebuildDrawsTheNewValues)
{
    NS::OS::Window window(NS::OS::WindowDesc{.title = "マテリアルの作り直しの試し", .size = {64, 64}, .visible = false});
    NS::Gfx::D3DDevice device(NS::Gfx::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    NS::Material* material = assets.LoadMaterial("Assets/Materials/shadow.mat");
    ASSERT_TRUE(material->D3D()->IsValid());
    ASSERT_EQ(material->D3D()->Blend(), NS::Gfx::BlendMode::Alpha);

    WriteStringField(*material, "混ぜ方", "Additive");
    WriteStringField(*material, "ピクセルシェーダー", "Shaders/lit.ps.hlsl");
    EXPECT_TRUE(assets.RebuildMaterial(*material));
    EXPECT_EQ(material->D3D()->Blend(), NS::Gfx::BlendMode::Additive);
    EXPECT_EQ(material->PixelShader()->Path(), ContentPath("Shaders/lit.ps.hlsl"));
    EXPECT_EQ(assets.LoadMaterial("Assets/Materials/shadow.mat"), material);
    assets.Clear();
}
