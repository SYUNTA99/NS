#pragma once

#include "NSlib/Core/NonCopyable.h"
#include "NSlib/D3D11/D3dCommon.h"

#include <memory>

namespace DirectX
{
    inline namespace DX11
    {
        class CommonStates;
    }
}

namespace NS
{
    class D3DDevice;

    //! 所有は D3DDevice
    class D3DCommonStates : public NonCopyable
    {
    public:
        ~D3DCommonStates();

        [[nodiscard]] bool IsValid() const noexcept;

        [[nodiscard]] ID3D11SamplerState* LinearWrap() const noexcept;  // 線形補間＋UV繰り返し
        [[nodiscard]] ID3D11SamplerState* LinearClamp() const noexcept; // 線形補間＋端で固定
        [[nodiscard]] ID3D11SamplerState* PointWrap() const noexcept;
        [[nodiscard]] ID3D11SamplerState* PointClamp() const noexcept;
        //! 深度と比べて、比べた結果を周りの 4 テクセルで混ぜる。外側は光が当たる側にする
        [[nodiscard]] ID3D11SamplerState* ShadowCompare() const noexcept;

    private:
        std::unique_ptr<DirectX::CommonStates> m_states;
        ComPtr<ID3D11SamplerState> m_shadowCompare;

        friend class D3DDevice;
        explicit D3DCommonStates(ID3D11Device* device) noexcept;
    };
}
