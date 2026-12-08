#include "NSlib/CoreObject/Asset/Shader.h"
#include "NSlib/D3D11/D3DShader.h"
#include "NSlib/D3D11/D3DDevice.h"
#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/Core/Windows/Window.h"
#include "TestLogCapture.h"

#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <span>
#include <string>
#include <system_error>

namespace
{
    bool WriteText(const std::string& path, const std::string& text)
    {
        return NS::FileSystem::WriteAllBytes(path, std::as_bytes(std::span<const char>{text.data(), text.size()}));
    }
}

TEST(ShaderAsset, ReloadCompilesTheFileAtItsPath)
{
    NS::Window window(NS::WindowDesc{.title = "シェーダーの読み直しの試し", .size = {64, 64}, .visible = false});
    NS::D3DDevice device(NS::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());

    const std::filesystem::path directory =
        std::filesystem::temp_directory_path() /
        ("ns_shader_asset_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    ASSERT_TRUE(NS::FileSystem::CreateDirectories(directory.generic_string()));
    const std::string path = (directory / "reload.ps.hlsl").generic_string();

    ASSERT_TRUE(WriteText(path, "壊れたシェーダー"));
    const TestLogCapture log;
    NS::Shader shader{path};
    EXPECT_EQ(log.ErrorCount(), 2);
    EXPECT_EQ(shader.Path(), path);
    EXPECT_TRUE(shader.D3D()->IsUsingFallback());

    ASSERT_TRUE(WriteText(path, "float4 PSMain() : SV_Target { return float4(1.0, 1.0, 1.0, 1.0); }"));
    EXPECT_TRUE(shader.Reload());
    EXPECT_FALSE(shader.D3D()->IsUsingFallback());

    std::error_code error;
    std::filesystem::remove_all(directory, error);
}
