#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/CoreObject/Asset/MaterialFile.h"
#include "NSlib/D3D11/D3DMaterial.h"

#pragma warning(push, 0)
#include "ThirdParty/nlohmann/json.hpp"
#pragma warning(pop)

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace
{
    std::string ReadContentFile(const std::string& relative)
    {
        std::ifstream in(std::filesystem::path(NS::FileSystem::ContentRoot()) / relative, std::ios::binary);
        std::ostringstream text;
        text << in.rdbuf();
        return text.str();
    }

    NS::MaterialFileDesc ReadMaterial(const std::string& relative)
    {
        NS::MaterialFileDesc desc{};
        std::string error;
        EXPECT_TRUE(NS::ParseMaterialJson(ReadContentFile(relative), desc, error)) << relative << ": " << error;
        return desc;
    }

    bool EndsWith(const std::string& text, const std::string& tail)
    {
        return text.size() >= tail.size() && text.compare(text.size() - tail.size(), tail.size(), tail) == 0;
    }
}

// 書いていない .mat は、前と同じく影を落とす
TEST(ToonLook, MaterialCastsShadowUnlessTheFileSaysNot)
{
    NS::MaterialFileDesc desc{};
    std::string error;
    ASSERT_TRUE(NS::ParseMaterialJson(R"({"vs": "a.hlsl", "ps": "b.hlsl"})", desc, error)) << error;
    EXPECT_TRUE(desc.castShadow);

    ASSERT_TRUE(NS::ParseMaterialJson(R"({"vs": "a.hlsl", "ps": "b.hlsl", "castShadow": false})", desc, error))
        << error;
    EXPECT_FALSE(desc.castShadow);
}

// 書き出すと、影を落とさない設定が残る。影を落とす時は書かず、前からある .mat の字面を変えない
TEST(ToonLook, WritingKeepsTheCastShadowSetting)
{
    NS::MaterialFileDesc desc{};
    desc.vertexShader = "a.hlsl";
    desc.pixelShader = "b.hlsl";
    const std::optional<std::string> casting = NS::MakeMaterialJson(desc);
    ASSERT_TRUE(casting.has_value());
    EXPECT_EQ(casting->find("castShadow"), std::string::npos);

    desc.castShadow = false;
    const std::optional<std::string> notCasting = NS::MakeMaterialJson(desc);
    ASSERT_TRUE(notCasting.has_value());
    NS::MaterialFileDesc read{};
    std::string error;
    ASSERT_TRUE(NS::ParseMaterialJson(*notCasting, read, error)) << error;
    EXPECT_FALSE(read.castShadow);
}

// 光を受ける物は、影を落とすかに関わらず輪郭線の深度に入る。自機は影を切っても輪郭線を持つ
TEST(ToonLook, LitByTheSceneDoesNotDependOnCastingAShadow)
{
    EXPECT_TRUE(NS::D3DMaterial::IsLitByScene(NS::BlendMode::Opaque, true));
    EXPECT_FALSE(NS::D3DMaterial::IsLitByScene(NS::BlendMode::Opaque, false));
    EXPECT_FALSE(NS::D3DMaterial::IsLitByScene(NS::BlendMode::Alpha, true));
}

// 自機は斜めの影を落とさず、真下の丸い影だけで着地する所を示す
TEST(ToonLook, PlayerMaterialsDoNotCastShadows)
{
    EXPECT_FALSE(ReadMaterial("Assets/Materials/robot.mat").castShadow);
}

// 衝突の演出は、当たった (輪) と飛び出す (弾かれ線) のエフェクトだけを出し、押している間は自機のつぶれを見せる
TEST(ToonLook, ReboundImpactShowsAtMostTwoEffectsAndNoPaintSplash)
{
    const nlohmann::json actor =
        nlohmann::json::parse(ReadContentFile("Assets/Actors/PlayerActor.actor"), nullptr, false);
    ASSERT_FALSE(actor.is_discarded());
    int impacts = 0;
    for (const nlohmann::json& action : actor["actions"])
    {
        const std::string name = action.value("name", "");
        for (const nlohmann::json& event : action["events"])
        {
            if (event.value("type", "") != "TerrainImpact")
            {
                continue;
            }
            ++impacts;
            int effects = 0;
            const nlohmann::json& fields = event["fields"];
            for (nlohmann::json::const_iterator it = fields.begin(); it != fields.end(); ++it)
            {
                if (!EndsWith(it.key(), "の資産") || !it.value().is_string() || it.value().get<std::string>().empty())
                {
                    continue;
                }
                ++effects;
                EXPECT_EQ(it.value().get<std::string>().find("impact.dust"), std::string::npos)
                    << name << " " << it.key();
            }
            EXPECT_LE(effects, 2) << name;
            // 輪と弾かれ線は中心の当たりにだけ出るので、中心を外した反動は擦れた火花で当たった事を見せる
            if (!fields.value("中心を出す", true))
            {
                EXPECT_FALSE(fields.value("火花の資産", std::string{}).empty()) << name;
            }
        }
    }
    EXPECT_GE(impacts, 1);
}
