#include "NSlib/Core/Types.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/D3D11/D3DCommandList.h"
#include "NSlib/D3D11/D3DShader.h"
#include "NSlib/CoreRender/Bloom.h"
#include "NSlib/CoreRender/BuiltinShaders.h"
#include "NSlib/CoreRender/ScreenOverlay.h"
#include "NSlib/D3D11/D3DDevice.h"
#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/Core/Windows/Window.h"

#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <system_error>
#include <vector>

namespace
{
    bool WriteText(const std::string& path, const std::string& text)
    {
        return NS::FileSystem::WriteAllBytes(path, std::as_bytes(std::span<const char>{text.data(), text.size()}));
    }

    std::array<NS::D3DShader*, 21> AllShaders(const NS::BuiltinShaders& shaders)
    {
        return {shaders.fullscreenVs,
                shaders.fadePs,
                shaders.fadeWipePs,
                shaders.screenRectVs,
                shaders.screenRectPs,
                shaders.screenLineVs,
                shaders.screenLinePs,
                shaders.screenImageVs,
                shaders.screenImagePs,
                shaders.skyboxVs,
                shaders.skyboxPs,
                shaders.debugLineVs,
                shaders.debugLinePs,
                shaders.bloomThresholdPs,
                shaders.bloomDownPs,
                shaders.bloomUpPs,
                shaders.bloomCompositePs,
                shaders.screenDistortionPs,
                shaders.screenFlashPs,
                shaders.bodyMaskPs,
                shaders.outlinePs};
    }

    // バックバッファの中央のピクセルを青・緑・赤・不透明度の順で返す
    std::vector<NS::uint8> ReadCenter(NS::D3DDevice& device)
    {
        std::vector<NS::uint8> pixels;
        NS::Size2D size{};
        if (!device.ReadBackbufferPixels(pixels, size))
        {
            return {};
        }
        const std::size_t index =
            (static_cast<std::size_t>(size.height / 2) * static_cast<std::size_t>(size.width) +
             static_cast<std::size_t>(size.width / 2)) *
            4;
        return {pixels[index], pixels[index + 1], pixels[index + 2], pixels[index + 3]};
    }

    std::vector<NS::uint8> DrawFullscreenAndReadCenter(NS::D3DDevice& device, NS::ScreenOverlay& overlay)
    {
        device.BeginFrame(0.0f, 0.0f, 0.0f, 1.0f);
        overlay.DrawFullscreenColor(NS::Color{1.0f, 1.0f, 1.0f, 1.0f});
        return ReadCenter(device);
    }

    std::vector<NS::uint8> DrawBloomAndReadCenter(NS::D3DDevice& device, NS::Bloom& bloom)
    {
        device.BeginFrame(0.0f, 0.0f, 0.0f, 1.0f);
        bloom.BeginWorld(device, NS::Color{0.0f, 0.0f, 0.0f, 1.0f});
        bloom.EndWorld(device);
        return ReadCenter(device);
    }

    bool IsPink(const std::vector<NS::uint8>& bgra)
    {
        return bgra.size() == 4u && bgra[0] == 255 && bgra[1] == 0 && bgra[2] == 255;
    }

    // ContentRoot の Shaders を一時フォルダへコピーする
    std::filesystem::path CopyShadersToTemp()
    {
        const std::filesystem::path directory =
            std::filesystem::temp_directory_path() /
            ("ns_builtin_shaders_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        if (!NS::FileSystem::CreateDirectories(directory.generic_string()))
        {
            return {};
        }
        std::error_code error;
        std::filesystem::copy(std::filesystem::path{NS::FileSystem::ContentRoot()} / "Shaders",
                              directory / "Shaders",
                              std::filesystem::copy_options::recursive,
                              error);
        if (error)
        {
            return {};
        }
        return directory;
    }

    constexpr const char* BROKEN_HLSL = "これは HLSL ではない";
}

TEST(BuiltinShaders, ReloadAllShadersReachesTheShadersThePassesDraw)
{
    NS::Window window(NS::WindowDesc{.title = "描く段のシェーダーの試し", .size = {16, 16}, .visible = false});
    NS::D3DDevice device(NS::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());

    const std::filesystem::path directory = CopyShadersToTemp();
    ASSERT_FALSE(directory.empty());
    const std::string fadePs = (directory / "Shaders" / "fade.ps.hlsl").generic_string();
    ASSERT_TRUE(WriteText(fadePs, "float4 PSMain() : SV_Target { return float4(1.0, 0.0, 0.0, 1.0); }"));

    {
        NS::AssetManager assets{directory.generic_string()};
        NS::ScreenOverlay overlay(&device, assets.LoadBuiltinShaders());
        const std::vector<NS::uint8> red = DrawFullscreenAndReadCenter(device, overlay);
        ASSERT_EQ(red.size(), 4u);
        EXPECT_EQ(red[0], 0);
        EXPECT_EQ(red[1], 0);
        EXPECT_EQ(red[2], 255);

        ASSERT_TRUE(WriteText(fadePs, "float4 PSMain() : SV_Target { return float4(0.0, 1.0, 0.0, 1.0); }"));
        assets.ReloadAllShaders();
        const std::vector<NS::uint8> green = DrawFullscreenAndReadCenter(device, overlay);
        ASSERT_EQ(green.size(), 4u);
        EXPECT_EQ(green[0], 0);
        EXPECT_EQ(green[1], 255);
        EXPECT_EQ(green[2], 0);
    }

    std::error_code error;
    std::filesystem::remove_all(directory, error);
}

TEST(BuiltinShaders, BloomDrawsPinkWhileCompositeFailsAndRecoversOnReload)
{
    NS::Window window(NS::WindowDesc{.title = "描く段のシェーダーの試し", .size = {16, 16}, .visible = false});
    NS::D3DDevice device(NS::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());

    const std::filesystem::path directory = CopyShadersToTemp();
    ASSERT_FALSE(directory.empty());
    const std::string compositePs = (directory / "Shaders" / "bloom_composite.ps.hlsl").generic_string();
    const std::optional<std::vector<std::byte>> original = NS::FileSystem::ReadAllBytes(compositePs);
    ASSERT_TRUE(original.has_value());
    ASSERT_TRUE(WriteText(compositePs, BROKEN_HLSL));

    {
        NS::AssetManager assets{directory.generic_string()};
        NS::Bloom bloom(NS::BloomDesc{}, assets.LoadBuiltinShaders());
        EXPECT_TRUE(IsPink(DrawBloomAndReadCenter(device, bloom)));

        ASSERT_TRUE(NS::FileSystem::WriteAllBytes(compositePs, *original));
        assets.ReloadAllShaders();
        const std::vector<NS::uint8> recovered = DrawBloomAndReadCenter(device, bloom);
        ASSERT_EQ(recovered.size(), 4u);
        EXPECT_FALSE(IsPink(recovered));
    }

    std::error_code error;
    std::filesystem::remove_all(directory, error);
}

// 全画面の頂点シェーダーの代わりは POSITION を読むので、頂点の番号では形が出ない
TEST(BuiltinShaders, WorldStaysOnScreenWhileFullscreenVertexShaderFails)
{
    NS::Window window(NS::WindowDesc{.title = "描く段のシェーダーの試し", .size = {16, 16}, .visible = false});
    NS::D3DDevice device(NS::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());

    const std::filesystem::path directory = CopyShadersToTemp();
    ASSERT_FALSE(directory.empty());
    ASSERT_TRUE(WriteText((directory / "Shaders" / "fade.vs.hlsl").generic_string(), BROKEN_HLSL));

    {
        NS::AssetManager assets{directory.generic_string()};
        NS::Bloom bloom(NS::BloomDesc{}, assets.LoadBuiltinShaders());
        device.BeginFrame(0.0f, 0.0f, 0.0f, 1.0f);
        bloom.BeginWorld(device, NS::Color{0.0f, 0.0f, 0.0f, 1.0f});
        NS::D3DCommandList& cmd = device.Commands();
        const NS::SavedTargets world = cmd.SaveTargets();
        ASSERT_NE(world.color, nullptr);
        cmd.ClearRenderTarget(world.color.Get(), 0.0f, 1.0f, 0.0f, 1.0f);
        bloom.EndWorld(device);

        const std::vector<NS::uint8> center = ReadCenter(device);
        ASSERT_EQ(center.size(), 4u);
        EXPECT_EQ(center[1], 255);
    }

    std::error_code error;
    std::filesystem::remove_all(directory, error);
}

TEST(BuiltinShaders, FullscreenColorDrawsPinkWhileFadeFails)
{
    NS::Window window(NS::WindowDesc{.title = "描く段のシェーダーの試し", .size = {16, 16}, .visible = false});
    NS::D3DDevice device(NS::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());

    const std::filesystem::path directory = CopyShadersToTemp();
    ASSERT_FALSE(directory.empty());
    ASSERT_TRUE(WriteText((directory / "Shaders" / "fade.ps.hlsl").generic_string(), BROKEN_HLSL));

    {
        NS::AssetManager assets{directory.generic_string()};
        NS::ScreenOverlay overlay(&device, assets.LoadBuiltinShaders());
        EXPECT_TRUE(IsPink(DrawFullscreenAndReadCenter(device, overlay)));
    }

    std::error_code error;
    std::filesystem::remove_all(directory, error);
}

// ワイプのシェーダーが読めない時は、覆った割合の不透明度で全画面を塗る
TEST(BuiltinShaders, FullscreenWipeDrawsTheFillWhileTheWipeShaderFails)
{
    NS::Window window(NS::WindowDesc{.title = "描く段のシェーダーの試し", .size = {16, 16}, .visible = false});
    NS::D3DDevice device(NS::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());

    const std::filesystem::path directory = CopyShadersToTemp();
    ASSERT_FALSE(directory.empty());
    ASSERT_TRUE(WriteText((directory / "Shaders" / "fade_wipe.ps.hlsl").generic_string(), BROKEN_HLSL));

    {
        NS::AssetManager assets{directory.generic_string()};
        NS::ScreenOverlay overlay(&device, assets.LoadBuiltinShaders());
        device.BeginFrame(1.0f, 1.0f, 1.0f, 1.0f);
        overlay.DrawFullscreenWipe(NS::Color{0.0f, 0.0f, 0.0f, 1.0f}, 0.25f, false, 20.0f, 0.08f);
        const std::vector<NS::uint8> covering = ReadCenter(device);
        ASSERT_EQ(covering.size(), 4u);
        EXPECT_NEAR(covering[0], 191, 1);
        EXPECT_NEAR(covering[1], 191, 1);
        EXPECT_NEAR(covering[2], 191, 1);

        device.BeginFrame(1.0f, 1.0f, 1.0f, 1.0f);
        overlay.DrawFullscreenWipe(NS::Color{0.0f, 0.0f, 0.0f, 1.0f}, 0.25f, true, 20.0f, 0.08f);
        const std::vector<NS::uint8> leaving = ReadCenter(device);
        ASSERT_EQ(leaving.size(), 4u);
        EXPECT_NEAR(leaving[0], 64, 1);
        EXPECT_NEAR(leaving[1], 64, 1);
        EXPECT_NEAR(leaving[2], 64, 1);
    }

    std::error_code error;
    std::filesystem::remove_all(directory, error);
}

TEST(BuiltinShaders, EachFileIsLoadedOnceAndSharedByThePasses)
{
    NS::Window window(NS::WindowDesc{.title = "描く段のシェーダーの試し", .size = {16, 16}, .visible = false});
    NS::D3DDevice device(NS::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());

    NS::AssetManager assets{NS::FileSystem::ContentRoot()};
    const NS::BuiltinShaders first = assets.LoadBuiltinShaders();
    const NS::BuiltinShaders second = assets.LoadBuiltinShaders();

    const auto firstShaders = AllShaders(first);
    const auto secondShaders = AllShaders(second);
    EXPECT_EQ(firstShaders, secondShaders);
    const std::set<NS::D3DShader*> distinct(firstShaders.begin(), firstShaders.end());
    EXPECT_EQ(distinct.size(), firstShaders.size());
    EXPECT_EQ(distinct.count(nullptr), 0u);
    // 読み直せた本数で、AssetManager が持つシェーダーの数を見る
    EXPECT_EQ(assets.ReloadAllShaders(), firstShaders.size());
}
