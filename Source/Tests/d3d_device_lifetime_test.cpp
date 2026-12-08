#include "NSlib/Core/Windows/Window.h"
#include "NSlib/D3D11/D3DDevice.h"
#include "NSlib/D3D11/D3DTexture.h"
#include "TestLogCapture.h"

#include <dxgi1_6.h>
#include <gtest/gtest.h>

TEST(D3DDeviceLifetime, ASecondDeviceDoesNotReplaceTheActiveDevice)
{
    NS::Window window(NS::WindowDesc{.title = "描画装置の寿命", .size = {16, 16}, .visible = false});
    NS::D3DDevice first(NS::D3DDeviceDesc{}, window);
    ASSERT_TRUE(first.IsValid());

    const TestLogCapture log;
    {
        NS::D3DDevice second(NS::D3DDeviceDesc{}, window);
        EXPECT_FALSE(second.IsValid());
        EXPECT_EQ(NS::D3DDevice::Current(), &first);
    }
    EXPECT_EQ(NS::D3DDevice::Current(), &first);
    EXPECT_TRUE(first.IsValid());
    EXPECT_GT(log.ErrorCount(), 0);
}

TEST(D3DDeviceLifetime, AHeadlessDeviceCreatesResourcesAndReleasesTheCurrentReference)
{
    ASSERT_EQ(NS::D3DDevice::Current(), nullptr);
    {
        NS::D3DDevice device(NS::D3DDeviceDesc{}, D3D_DRIVER_TYPE_WARP);
        ASSERT_TRUE(device.IsValid());
        EXPECT_EQ(NS::D3DDevice::Current(), &device);
        device.Resize({16, 16});
        EXPECT_EQ(device.Size(), NS::Size2D{});

        const std::unique_ptr<NS::D3DTexture> texture = NS::D3DTexture::Create({.width = 8, .height = 8});
        ASSERT_TRUE(texture->IsValid());
        NS::ComPtr<ID3D11Device> owner;
        texture->Native()->GetDevice(owner.GetAddressOf());
        EXPECT_EQ(owner.Get(), device.Native());
    }
    EXPECT_EQ(NS::D3DDevice::Current(), nullptr);

    NS::D3DDevice next(NS::D3DDeviceDesc{}, D3D_DRIVER_TYPE_WARP);
    EXPECT_TRUE(next.IsValid());
    EXPECT_EQ(NS::D3DDevice::Current(), &next);
}

// 窓のある装置は、DXGI が性能の高い順に並べた 1 番目のアダプタで作る
TEST(D3DDeviceLifetime, AWindowDeviceUsesTheHighPerformanceAdapter)
{
    NS::ComPtr<IDXGIFactory6> factory;
    if (FAILED(::CreateDXGIFactory1(IID_PPV_ARGS(factory.GetAddressOf()))))
    {
        GTEST_SKIP() << "IDXGIFactory6 の無い Windows では性能の順に並べられない";
    }
    NS::ComPtr<IDXGIAdapter1> expected;
    ASSERT_TRUE(SUCCEEDED(factory->EnumAdapterByGpuPreference(
        0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(expected.GetAddressOf()))));
    DXGI_ADAPTER_DESC1 expectedDesc{};
    ASSERT_TRUE(SUCCEEDED(expected->GetDesc1(&expectedDesc)));

    NS::Window window(NS::WindowDesc{.title = "性能の高い GPU", .size = {16, 16}, .visible = false});
    NS::D3DDevice device(NS::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());
    NS::ComPtr<IDXGIDevice> dxgiDevice;
    ASSERT_TRUE(SUCCEEDED(device.Native()->QueryInterface(IID_PPV_ARGS(dxgiDevice.GetAddressOf()))));
    NS::ComPtr<IDXGIAdapter> used;
    ASSERT_TRUE(SUCCEEDED(dxgiDevice->GetAdapter(used.GetAddressOf())));
    DXGI_ADAPTER_DESC usedDesc{};
    ASSERT_TRUE(SUCCEEDED(used->GetDesc(&usedDesc)));

    EXPECT_EQ(usedDesc.AdapterLuid.LowPart, expectedDesc.AdapterLuid.LowPart);
    EXPECT_EQ(usedDesc.AdapterLuid.HighPart, expectedDesc.AdapterLuid.HighPart);
}
