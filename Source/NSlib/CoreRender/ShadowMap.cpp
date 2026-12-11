#include "NSlib/CoreRender/ShadowMap.h"

#include "NSlib/Core/Logger.h"
#include "NSlib/CoreRender/DrawItem.h"
#include "NSlib/D3D11/D3DCommandList.h"
#include "NSlib/D3D11/D3DDevice.h"
#include "NSlib/D3D11/D3DPipeline.h"
#include "NSlib/D3D11/D3DShader.h"
#include "NSlib/D3D11/D3DTexture.h"

#include <cmath>

namespace NS
{
    Matrix MakeShadowViewProjection(const Vector3& lightDir,
                                    const Vector3& focus,
                                    float radius,
                                    float depth,
                                    int resolution) noexcept
    {
        // 光の向きを奥 (z)、それに垂直な 2 つを横 (x) と縦 (y) にする。真下へ差す光では上の向きが光と重なるので、+z を上に使う
        Vector3 forward = lightDir;
        forward.Normalize();
        Vector3 up{0.0f, 1.0f, 0.0f};
        if (std::abs(forward.y) > 0.99f)
        {
            up = Vector3{0.0f, 0.0f, 1.0f};
        }
        Vector3 right = up.Cross(forward);
        right.Normalize();
        const Vector3 vertical = forward.Cross(right);

        const float texel = 2.0f * radius / static_cast<float>(resolution);
        const float centerX = std::round(focus.Dot(right) / texel) * texel;
        const float centerY = std::round(focus.Dot(vertical) / texel) * texel;
        const float nearZ = focus.Dot(forward) - depth * 0.5f;

        const float sx = 1.0f / radius;
        const float sz = 1.0f / depth;
        return Matrix{right.x * sx, vertical.x * sx, forward.x * sz, 0.0f,
                      right.y * sx, vertical.y * sx, forward.y * sz, 0.0f,
                      right.z * sx, vertical.z * sx, forward.z * sz, 0.0f,
                      -centerX * sx, -centerY * sx, -nearZ * sz, 1.0f};
    }

    ShadowMap::ShadowMap(int resolution) noexcept : m_resolution(resolution)
    {
        if (resolution <= 0)
        {
            NS_LOG_ERROR("大きさ {} では影のテクスチャを作れない", resolution);
            return;
        }
        // 書く時は深度、読む時は 1 チャンネルの値として見るので、型を決めずに作って 2 つのビューを付ける
        D3DTextureDesc desc{};
        desc.width = static_cast<UINT>(resolution);
        desc.height = static_cast<UINT>(resolution);
        desc.format = DXGI_FORMAT_R32_TYPELESS;
        desc.bindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
        desc.viewFormat = DXGI_FORMAT_R32_FLOAT;
        desc.depthViewFormat = DXGI_FORMAT_D32_FLOAT;
        m_depth = D3DTexture::Create(desc);
        if (m_depth->Dsv() == nullptr || m_depth->Srv() == nullptr)
        {
            m_depth.reset();
            return;
        }
        m_pipelines[0] = D3DPipeline::Create(D3DPipelineDesc{.cull = CullMode::Back});
        m_pipelines[1] = D3DPipeline::Create(D3DPipelineDesc{.cull = CullMode::None});
        m_valid = m_pipelines[0]->IsValid() && m_pipelines[1]->IsValid();
    }

    ShadowMap::~ShadowMap() = default;

    bool ShadowMap::Begin(D3DDevice& device) noexcept
    {
        if (!m_valid || m_drawing)
        {
            return false;
        }
        D3DCommandList& cmd = device.Commands();
        m_saved = cmd.SaveTargets();
        // 同じテクスチャを読む側と描画先に同時に付けられないので、読む側から外す
        cmd.UnbindPixelShaderResources(SHADOW_MAP_SLOT, 1);
        cmd.ClearDepth(m_depth->Dsv());
        cmd.SetRenderTarget(nullptr, m_depth->Dsv());
        cmd.SetViewport(static_cast<float>(m_resolution), static_cast<float>(m_resolution));
        m_drawing = true;
        return true;
    }

    void ShadowMap::Draw(D3DDevice& device, const DrawItem& item) noexcept
    {
        if (!m_drawing)
        {
            return;
        }
        int sided = 0;
        if (item.twoSided)
        {
            sided = 1;
        }
        IssueDrawItemWithPipeline(device, item, *m_pipelines[sided]);
    }

    void ShadowMap::End(D3DDevice& device) noexcept
    {
        if (!m_drawing)
        {
            return;
        }
        device.Commands().RestoreTargets(m_saved);
        m_saved = SavedTargets{};
        m_drawing = false;
    }

    const D3DTexture* ShadowMap::Texture() const noexcept
    {
        if (!m_valid)
        {
            return nullptr;
        }
        return m_depth.get();
    }
}
