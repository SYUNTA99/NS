#include "NSlib/Core/Math.h"
#include "NSlib/CoreRender/Outline.h"

#include <gtest/gtest.h>

#include <cmath>

TEST(Outline, ConstantsCarryTheDepthSizeAndTheClipPlanes)
{
    const NS::OutlineCB cb = NS::MakeOutlineConstants(
        NS::OutlineSettings{}, NS::OutlineView{.nearPlane = 0.1f, .farPlane = 500.0f}, NS::Size2D{1920, 1080});

    EXPECT_NEAR(cb.depthTexel.x, 1.0f / 1920.0f, 1e-9f);
    EXPECT_NEAR(cb.depthTexel.y, 1.0f / 1080.0f, 1e-9f);
    EXPECT_FLOAT_EQ(cb.nearPlane, 0.1f);
    EXPECT_FLOAT_EQ(cb.farPlane, 500.0f);
}

// 線の太さは高さ 720 の画面でのピクセル数で決め、画面の高さに比例させる。大きい画面で線が細く見えないようにする
TEST(Outline, LineWidthScalesWithTheScreenHeight)
{
    NS::OutlineSettings settings{};
    settings.widthAt720 = 1.5f;

    EXPECT_FLOAT_EQ(NS::MakeOutlineConstants(settings, NS::OutlineView{}, NS::Size2D{1280, 720}).widthPixels, 1.5f);
    EXPECT_FLOAT_EQ(NS::MakeOutlineConstants(settings, NS::OutlineView{}, NS::Size2D{1920, 1080}).widthPixels, 2.25f);
}

// 小さい画面でも線は 1 ピクセルより細くしない。細いと隣のピクセルを見ずに線が消える
TEST(Outline, LineWidthIsAtLeastOnePixel)
{
    NS::OutlineSettings settings{};
    settings.widthAt720 = 1.0f;
    EXPECT_FLOAT_EQ(NS::MakeOutlineConstants(settings, NS::OutlineView{}, NS::Size2D{320, 180}).widthPixels, 1.0f);
}

TEST(Outline, EdgeThresholdsAndDarknessComeFromTheSettings)
{
    NS::OutlineSettings settings{};
    settings.depthEdge = 0.05f;
    settings.creaseEdge = 0.02f;
    settings.darkness = 0.7f;
    const NS::OutlineCB cb = NS::MakeOutlineConstants(settings, NS::OutlineView{}, NS::Size2D{1280, 720});
    EXPECT_FLOAT_EQ(cb.depthEdge, 0.05f);
    EXPECT_FLOAT_EQ(cb.creaseEdge, 0.02f);
    EXPECT_FLOAT_EQ(cb.darkness, 0.7f);
}

TEST(Outline, ZeroSizedDepthDoesNotDivideByZero)
{
    const NS::OutlineCB cb = NS::MakeOutlineConstants(NS::OutlineSettings{}, NS::OutlineView{}, NS::Size2D{0, 0});
    EXPECT_TRUE(std::isfinite(cb.depthTexel.x));
    EXPECT_TRUE(std::isfinite(cb.depthTexel.y));
    EXPECT_TRUE(std::isfinite(cb.widthPixels));
}
