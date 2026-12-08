#pragma once

#include "NSlib/Core/NonCopyable.h"
#include "NSlib/D3D11/D3DDevice.h"

//! ウィンドウのない WARP の装置をテストの間だけ所有する
struct ScopedWarpGpu : NS::NonCopyable
{
    NS::ComPtr<ID3D11Device> d3d11Device;
    NS::ComPtr<ID3D11DeviceContext> context;
    NS::D3DDevice device;

    ScopedWarpGpu() : device(NS::D3DDeviceDesc{}, D3D_DRIVER_TYPE_WARP)
    {
        if (device.IsValid())
        {
            d3d11Device = device.Native();
            context = device.NativeContext();
        }
    }

    [[nodiscard]] bool Valid() const { return device.IsValid(); }
};
