#include "NSlib/D3D11/D3DCommonStates.h"

#include "NSlib/Core/Logger.h"

#include <CommonStates.h>
#include <memory>

namespace NS
{
    D3DCommonStates::D3DCommonStates(ID3D11Device* device) noexcept
    {
        if (device == nullptr)
        {
            NS_LOG_ERROR("null の device では共通ステートを作れない");
            return;
        }
        m_states = std::make_unique<DirectX::CommonStates>(device);

        D3D11_SAMPLER_DESC desc{};
        desc.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
        desc.AddressU = D3D11_TEXTURE_ADDRESS_BORDER;
        desc.AddressV = D3D11_TEXTURE_ADDRESS_BORDER;
        desc.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;
        desc.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
        desc.BorderColor[0] = 1.0f;
        desc.BorderColor[1] = 1.0f;
        desc.BorderColor[2] = 1.0f;
        desc.BorderColor[3] = 1.0f;
        desc.MaxLOD = D3D11_FLOAT32_MAX;
        if (FAILED(device->CreateSamplerState(&desc, m_shadowCompare.GetAddressOf())))
        {
            NS_LOG_ERROR("影と比べるサンプラーを作れない");
        }
    }

    D3DCommonStates::~D3DCommonStates() = default;

    bool D3DCommonStates::IsValid() const noexcept { return m_states != nullptr; }

    ID3D11SamplerState* D3DCommonStates::LinearWrap() const noexcept
    {
        if (m_states)
        {
            return m_states->LinearWrap();
        }
        return nullptr;
    }

    ID3D11SamplerState* D3DCommonStates::LinearClamp() const noexcept
    {
        if (m_states)
        {
            return m_states->LinearClamp();
        }

        return nullptr;
    }

    ID3D11SamplerState* D3DCommonStates::PointWrap() const noexcept
    {
        if (m_states)
        {
            return m_states->PointWrap();
        }

        return nullptr;
    }

    ID3D11SamplerState* D3DCommonStates::ShadowCompare() const noexcept { return m_shadowCompare.Get(); }

    ID3D11SamplerState* D3DCommonStates::PointClamp() const noexcept
    {
        if (m_states)
        {
            return m_states->PointClamp();
        }

        return nullptr;
    }
}
