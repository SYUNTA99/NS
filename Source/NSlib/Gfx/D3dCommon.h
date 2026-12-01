#pragma once

// NS::Gfx 公開ヘッダ共通の D3D11 / DXGI include と ComPtr 別名

#include <d3d11.h>
#include <dxgi.h>
#include <wrl/client.h>

namespace NS
{
    namespace Gfx
    {
        template <typename T> using ComPtr = Microsoft::WRL::ComPtr<T>;
    }
}
