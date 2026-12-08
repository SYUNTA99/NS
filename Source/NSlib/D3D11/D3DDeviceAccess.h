#pragma once

#include "NSlib/D3D11/D3DDevice.h"

namespace NS
{
    // GPU の無い読み込みやテストでは nullptr
    [[nodiscard]] inline ID3D11Device* CurrentDevice() noexcept
    {
        const D3DDevice* device = D3DDevice::Current();
        if (device == nullptr)
        {
            return nullptr;
        }
        return device->Native();
    }

    [[nodiscard]] inline ID3D11DeviceContext* CurrentContext() noexcept
    {
        const D3DDevice* device = D3DDevice::Current();
        if (device == nullptr)
        {
            return nullptr;
        }
        return device->NativeContext();
    }
}
