#include "NSlib/D3D11/D3DDevice.h"
#include "NSlib/D3D11/D3DRenderTarget.h"
#include "NSlib/Core/Windows/Window.h"

#include <gtest/gtest.h>

#include <memory>

// Size は最後に差したビューの大きさを返す
TEST(DeviceTarget, SizeFollowsTheLastBoundView)
{
    NS::Window window(NS::WindowDesc{.title = "描き先の大きさの試し", .size = {16, 16}, .visible = false});
    NS::D3DDevice device(NS::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());
    const std::unique_ptr<NS::D3DRenderTarget> target = NS::D3DRenderTarget::Create({8, 4});
    ASSERT_TRUE(target->IsValid());

    device.SetSceneTarget(target.get());
    device.BeginFrame();
    EXPECT_EQ(device.Size().width, 8);
    EXPECT_EQ(device.Size().height, 4);

    device.BindBackbuffer();
    EXPECT_EQ(device.Size().width, 16);
    EXPECT_EQ(device.Size().height, 16);

    device.BeginSceneView(target.get());
    EXPECT_EQ(device.Size().width, 8);
    EXPECT_EQ(device.Size().height, 4);

    device.BindBackbuffer();
    device.SetSceneTarget(nullptr);
}
