#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/CoreObject/Asset/Effect.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "NSlib/D3D11/D3DEffect.h"
#include "Tests/TestWarpGpu.h"

#include <gtest/gtest.h>

namespace
{
    class EffectSettingsProbe : public NS::Object
    {
    public:
        NS_REFLECT_CLASS(EffectSettingsProbe, NS::Object)
        NS_SHARED("量", amount, NS::FieldRange::NonNegative());
        float amount = 1.0f;
        NS_SHARED("素材", effect);
        NS::Effect* effect = nullptr;
    };
}

TEST(EffectAssets, LoadEffectReturnsTheSameAssetForNormalizedPaths)
{
    const ScopedWarpGpu gpu;
    ASSERT_TRUE(gpu.Valid());
    NS::AssetManager assets{NS::FileSystem::ContentRoot()};
    NS::Effect* first = assets.LoadEffect("Assets/Effects/hit_flash_min.efkefc");
    NS::Effect* second = assets.LoadEffect("Assets\\Effects\\hit_flash_min.efkefc");
    ASSERT_NE(first, nullptr);
    EXPECT_EQ(first, second);
    EXPECT_TRUE(first->IsValid());
    EXPECT_EQ(first->Path(), "Assets/Effects/hit_flash_min.efkefc");
    ASSERT_NE(first->D3D(), nullptr);
    EXPECT_EQ(first->D3D()->Seed(), NS::D3DEffect::DefaultSeed("Assets/Effects/hit_flash_min.efkefc"));
}

TEST(EffectAssets, EmptyAndUnreadablePathsReturnInvalidAssetsThatPreserveTheirPath)
{
    const ScopedWarpGpu gpu;
    ASSERT_TRUE(gpu.Valid());
    NS::AssetManager assets{NS::FileSystem::ContentRoot()};
    NS::Effect* empty = assets.LoadEffect("");
    ASSERT_NE(empty, nullptr);
    EXPECT_FALSE(empty->IsValid());
    EXPECT_EQ(empty->Path(), "");

    NS::Effect* missing = assets.LoadEffect("Assets/Effects/missing.efkefc");
    ASSERT_NE(missing, nullptr);
    EXPECT_FALSE(missing->IsValid());
    EXPECT_EQ(missing->Path(), "Assets/Effects/missing.efkefc");

    NS::Effect* outside = assets.LoadEffect("../outside.efkefc");
    ASSERT_NE(outside, nullptr);
    EXPECT_FALSE(outside->IsValid());
    EXPECT_EQ(outside->Path(), "../outside.efkefc");
}

TEST(EffectAssets, MissingReferenceSurvivesSerialization)
{
    NS::AssetManager assets{NS::FileSystem::ContentRoot()};
    const NS::AssetManagerScope scope{assets};
    EffectSettingsProbe settings;
    NS::ApplyJsonFields(&settings, {{"素材", "Assets/Effects/missing.efkefc"}, {"量", 9.0f}});
    NS::Effect* missing = settings.effect;
    ASSERT_NE(missing, nullptr);
    EXPECT_FALSE(missing->IsValid());
    EXPECT_EQ(NS::SerializeSubObjFields(&settings)["素材"], "Assets/Effects/missing.efkefc");
    EXPECT_EQ(settings.amount, 9.0f);
}
