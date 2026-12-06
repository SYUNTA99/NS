#include "NSlib/Core/Types.h"
#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/Core/Windows/Window.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/Gfx/D3DCommandList.h"
#include "NSlib/Gfx/D3DDevice.h"
#include "NSlib/Gfx/D3DTexture.h"
#include "NSlib/Gfx/Render/BuiltinShaders.h"
#include "NSlib/Gfx/Render/ScreenOverlay.h"
#include "NSlib/UI/ImageRect.h"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <memory>
#include <vector>

namespace
{
    constexpr NS::Size2D k_WindowSize{16, 16};

    // バックバッファの (x, y) の画素を青・緑・赤・不透明度の順で返す
    std::vector<NS::uint8> ReadPixel(NS::Gfx::D3DDevice& device, int x, int y)
    {
        std::vector<NS::uint8> pixels;
        NS::Size2D size{};
        if (!device.ReadBackbufferPixels(pixels, size) || x >= size.width || y >= size.height)
        {
            return {};
        }
        const std::size_t index =
            (static_cast<std::size_t>(y) * static_cast<std::size_t>(size.width) + static_cast<std::size_t>(x)) * 4;
        return {pixels[index], pixels[index + 1], pixels[index + 2], pixels[index + 3]};
    }

    std::vector<NS::uint8> ReadCenter(NS::Gfx::D3DDevice& device)
    {
        return ReadPixel(device, k_WindowSize.width / 2, k_WindowSize.height / 2);
    }

    // 横 width・縦 1 の RGBA8 のテクスチャを作り、画素を左から pixels の順で書く
    std::unique_ptr<NS::Gfx::D3DTexture>
    MakeRowTexture(NS::Gfx::D3DDevice& device, const std::vector<std::array<NS::uint8, 4>>& pixels)
    {
        NS::Gfx::D3DTextureDesc desc{};
        desc.width = static_cast<UINT>(pixels.size());
        desc.height = 1;
        std::unique_ptr<NS::Gfx::D3DTexture> texture = NS::Gfx::D3DTexture::Create(desc);
        if (texture->Native() == nullptr)
        {
            return texture;
        }
        device.Commands()->UpdateSubresource(
            texture->Native(), 0, nullptr, pixels.data(), static_cast<UINT>(pixels.size() * 4), 0);
        return texture;
    }

    // 白い 2x2 のテクスチャを作る
    std::unique_ptr<NS::Gfx::D3DTexture> MakeWhiteTexture(NS::Gfx::D3DDevice& device)
    {
        NS::Gfx::D3DTextureDesc desc{};
        desc.width = 2;
        desc.height = 2;
        desc.bindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
        std::unique_ptr<NS::Gfx::D3DTexture> texture = NS::Gfx::D3DTexture::Create(desc);
        if (texture->Rtv() != nullptr)
        {
            device.Commands().ClearRenderTarget(texture->Rtv(), 1.0f, 1.0f, 1.0f, 1.0f);
        }
        return texture;
    }

    constexpr NS::Float4 k_WholeUv{0.0f, 0.0f, 1.0f, 1.0f};

    // 試しごとに窓・デバイス・組み込みのシェーダー・ScreenOverlay を揃える
    struct ImageFixture
    {
        NS::OS::Window window{NS::OS::WindowDesc{.title = "画像の描画の試し", .size = k_WindowSize, .visible = false}};
        NS::Gfx::D3DDevice device{NS::Gfx::D3DDeviceDesc{}, window};
        NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
        NS::Gfx::ScreenOverlay overlay{&device, assets.LoadBuiltinShaders()};
    };
}

TEST(UIImage, WhiteTextureDrawnOverTheWholeScreenTakesTheTint)
{
    ImageFixture fixture;
    ASSERT_TRUE(fixture.device.IsValid());
    const std::unique_ptr<NS::Gfx::D3DTexture> white = MakeWhiteTexture(fixture.device);
    ASSERT_NE(white->Srv(), nullptr);

    fixture.device.BeginFrame(0.0f, 0.0f, 0.0f, 1.0f);
    fixture.overlay.DrawScreenImage(0.0f,
                                    0.0f,
                                    static_cast<float>(k_WindowSize.width),
                                    static_cast<float>(k_WindowSize.height),
                                    *white,
                                    k_WholeUv,
                                    NS::Color{0.0f, 1.0f, 0.0f, 1.0f});

    const std::vector<NS::uint8> center = ReadCenter(fixture.device);
    ASSERT_EQ(center.size(), 4u);
    EXPECT_EQ(center[0], 0);
    EXPECT_EQ(center[1], 255);
    EXPECT_EQ(center[2], 0);
}

// 左の 2 画素が赤・右の 2 画素が青の並びから、UV の四角で片方だけを切り出す
TEST(UIImage, UvRectSelectsThePartOfTheTexture)
{
    ImageFixture fixture;
    ASSERT_TRUE(fixture.device.IsValid());
    const std::unique_ptr<NS::Gfx::D3DTexture> row =
        MakeRowTexture(fixture.device, {{255, 0, 0, 255}, {255, 0, 0, 255}, {0, 0, 255, 255}, {0, 0, 255, 255}});
    ASSERT_NE(row->Srv(), nullptr);
    const float width = static_cast<float>(k_WindowSize.width);
    const float height = static_cast<float>(k_WindowSize.height);
    const NS::Color noTint{1.0f, 1.0f, 1.0f, 1.0f};

    fixture.device.BeginFrame(0.0f, 0.0f, 0.0f, 1.0f);
    fixture.overlay.DrawScreenImage(0.0f, 0.0f, width, height, *row, NS::Float4{0.0f, 0.0f, 0.5f, 1.0f}, noTint);
    const std::vector<NS::uint8> left = ReadCenter(fixture.device);
    ASSERT_EQ(left.size(), 4u);
    EXPECT_EQ(left[0], 0);
    EXPECT_EQ(left[2], 255);

    fixture.device.BeginFrame(0.0f, 0.0f, 0.0f, 1.0f);
    fixture.overlay.DrawScreenImage(0.0f, 0.0f, width, height, *row, NS::Float4{0.5f, 0.0f, 1.0f, 1.0f}, noTint);
    const std::vector<NS::uint8> right = ReadCenter(fixture.device);
    ASSERT_EQ(right.size(), 4u);
    EXPECT_EQ(right[0], 255);
    EXPECT_EQ(right[2], 0);
}

TEST(UIImage, NothingIsDrawnWithoutTheImageShaders)
{
    NS::OS::Window window(NS::OS::WindowDesc{.title = "画像の描画の試し", .size = k_WindowSize, .visible = false});
    NS::Gfx::D3DDevice device(NS::Gfx::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());
    NS::Gfx::ScreenOverlay overlay(&device, NS::Gfx::BuiltinShaders{});
    const std::unique_ptr<NS::Gfx::D3DTexture> white = MakeWhiteTexture(device);

    device.BeginFrame(0.0f, 0.0f, 0.0f, 1.0f);
    overlay.DrawScreenImage(0.0f, 0.0f, 16.0f, 16.0f, *white, k_WholeUv, NS::Color{1.0f, 1.0f, 1.0f, 1.0f});

    const std::vector<NS::uint8> center = ReadCenter(device);
    ASSERT_EQ(center.size(), 4u);
    EXPECT_EQ(center[0], 0);
    EXPECT_EQ(center[1], 0);
    EXPECT_EQ(center[2], 0);
}

// 右半分に置いた ImageRect は右半分だけを塗り、左半分は消した色のまま残る
TEST(UIImage, ImageRectDrawsAtTheWidgetLayoutRect)
{
    ImageFixture fixture;
    ASSERT_TRUE(fixture.device.IsValid());
    const std::unique_ptr<NS::Gfx::D3DTexture> white = MakeWhiteTexture(fixture.device);
    NS::UI::ImageRect image;
    image.SetTexture(white.get());
    image.SetTint(NS::Color{1.0f, 0.0f, 0.0f, 1.0f});
    image.SetAnchor(NS::Vector2{0.5f, 0.0f});
    image.SetSize(NS::Vector2{8.0f, 16.0f});
    image.Layout(NS::UI::WidgetRect{0.0f, 0.0f, 16.0f, 16.0f});

    fixture.device.BeginFrame(0.0f, 0.0f, 0.0f, 1.0f);
    image.Draw(fixture.overlay, 1.0f, 1.0f);

    const std::vector<NS::uint8> left = ReadPixel(fixture.device, 3, 8);
    const std::vector<NS::uint8> right = ReadPixel(fixture.device, 12, 8);
    ASSERT_EQ(left.size(), 4u);
    ASSERT_EQ(right.size(), 4u);
    EXPECT_EQ(left[2], 0);
    EXPECT_EQ(right[0], 0);
    EXPECT_EQ(right[2], 255);
}

TEST(UIImage, ImageRectDrawsNothingWithoutATexture)
{
    ImageFixture fixture;
    ASSERT_TRUE(fixture.device.IsValid());
    NS::UI::ImageRect image;
    image.SetTint(NS::Color{1.0f, 1.0f, 1.0f, 1.0f});
    image.SetStretch(true);
    image.Layout(NS::UI::WidgetRect{0.0f, 0.0f, 16.0f, 16.0f});

    fixture.device.BeginFrame(0.0f, 0.0f, 0.0f, 1.0f);
    image.Draw(fixture.overlay, 1.0f, 1.0f);

    const std::vector<NS::uint8> center = ReadCenter(fixture.device);
    ASSERT_EQ(center.size(), 4u);
    EXPECT_EQ(center[0], 0);
    EXPECT_EQ(center[1], 0);
    EXPECT_EQ(center[2], 0);
}

// 掛ける色の不透明度と親から来る不透明度の積が 0 なら描かない
TEST(UIImage, ImageRectDrawsNothingWhenTheEffectiveAlphaIsZero)
{
    ImageFixture fixture;
    ASSERT_TRUE(fixture.device.IsValid());
    const std::unique_ptr<NS::Gfx::D3DTexture> white = MakeWhiteTexture(fixture.device);
    NS::UI::ImageRect image;
    image.SetTexture(white.get());
    image.SetTint(NS::Color{1.0f, 1.0f, 1.0f, 1.0f});
    image.SetStretch(true);
    image.Layout(NS::UI::WidgetRect{0.0f, 0.0f, 16.0f, 16.0f});

    fixture.device.BeginFrame(0.0f, 0.0f, 0.0f, 1.0f);
    image.Draw(fixture.overlay, 0.0f, 1.0f);
    image.SetTint(NS::Color{1.0f, 1.0f, 1.0f, 0.0f});
    image.Draw(fixture.overlay, 1.0f, 1.0f);

    const std::vector<NS::uint8> center = ReadCenter(fixture.device);
    ASSERT_EQ(center.size(), 4u);
    EXPECT_EQ(center[0], 0);
    EXPECT_EQ(center[1], 0);
    EXPECT_EQ(center[2], 0);
}

// 白く光らせる量は、掛けた色を白へ寄せる割合で、透けている画素は透けたまま描く
TEST(UIImage, ImageRectFlashBlendsTheTintedColorTowardWhite)
{
    ImageFixture fixture;
    ASSERT_TRUE(fixture.device.IsValid());
    // 左の 2 画素は不透明な青、右の 2 画素は透明
    const std::unique_ptr<NS::Gfx::D3DTexture> row =
        MakeRowTexture(fixture.device, {{0, 0, 255, 255}, {0, 0, 255, 255}, {0, 0, 0, 0}, {0, 0, 0, 0}});
    ASSERT_NE(row->Srv(), nullptr);
    NS::UI::ImageRect image;
    image.SetTexture(row.get());
    image.SetStretch(true);
    image.Layout(NS::UI::WidgetRect{0.0f, 0.0f, 16.0f, 16.0f});
    EXPECT_FLOAT_EQ(image.Flash(), 0.0f);

    image.SetFlash(1.0f);
    fixture.device.BeginFrame(0.0f, 0.0f, 0.0f, 1.0f);
    image.Draw(fixture.overlay, 1.0f, 1.0f);
    const std::vector<NS::uint8> white = ReadPixel(fixture.device, 2, 8);
    const std::vector<NS::uint8> clear = ReadPixel(fixture.device, 13, 8);
    ASSERT_EQ(white.size(), 4u);
    ASSERT_EQ(clear.size(), 4u);
    EXPECT_EQ(white[0], 255);
    EXPECT_EQ(white[1], 255);
    EXPECT_EQ(white[2], 255);
    EXPECT_EQ(clear[0], 0);
    EXPECT_EQ(clear[1], 0);
    EXPECT_EQ(clear[2], 0);

    image.SetFlash(0.5f);
    fixture.device.BeginFrame(0.0f, 0.0f, 0.0f, 1.0f);
    image.Draw(fixture.overlay, 1.0f, 1.0f);
    const std::vector<NS::uint8> half = ReadPixel(fixture.device, 2, 8);
    ASSERT_EQ(half.size(), 4u);
    EXPECT_NEAR(half[0], 255, 1);
    EXPECT_NEAR(half[1], 128, 2);
    EXPECT_NEAR(half[2], 128, 2);
}
