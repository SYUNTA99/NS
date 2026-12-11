#include "NSlib/CoreRender/Outline.h"

#include "NSlib/Core/Logger.h"
#include "NSlib/CoreRender/BuiltinShaders.h"
#include "NSlib/D3D11/D3DBuffer.h"
#include "NSlib/D3D11/D3DCommandList.h"
#include "NSlib/D3D11/D3DDevice.h"
#include "NSlib/D3D11/D3DPipeline.h"
#include "NSlib/D3D11/D3DShader.h"
#include "NSlib/D3D11/D3DTexture.h"

#include <algorithm>

namespace NS
{
    namespace
    {
        constexpr float REFERENCE_HEIGHT = 720.0f;
    }

    OutlineCB MakeOutlineConstants(const OutlineSettings& settings, const OutlineView& view, Size2D depthSize) noexcept
    {
        const float width = static_cast<float>(std::max(1, depthSize.width));
        const float height = static_cast<float>(std::max(1, depthSize.height));
        OutlineCB cb{};
        cb.depthTexel = {1.0f / width, 1.0f / height};
        cb.nearPlane = view.nearPlane;
        cb.farPlane = view.farPlane;
        cb.widthPixels = std::max(1.0f, settings.widthAt720 * height / REFERENCE_HEIGHT);
        cb.depthEdge = settings.depthEdge;
        cb.creaseEdge = settings.creaseEdge;
        cb.darkness = settings.darkness;
        return cb;
    }

    Outline::Outline(const OutlineSettings& settings, const BuiltinShaders& shaders) noexcept
        : m_settings(settings), m_vs(shaders.fullscreenVs), m_ps(shaders.outlinePs)
    {
        const D3DDevice* gpu = D3DDevice::Current();
        if (gpu == nullptr || gpu->Native() == nullptr || gpu->NativeContext() == nullptr)
        {
            NS_LOG_WARN("輪郭線を作れない。D3DDevice が無い");
            return;
        }

        // 全画面三角形は裏向きなので面を捨てない。線の色を今の色へ重ねる
        D3DPipelineDesc desc{};
        desc.cull = CullMode::None;
        desc.blend = BlendMode::Alpha;
        desc.depth = DepthMode::Disabled;
        m_pipeline = D3DPipeline::Create(desc);
        if (!m_pipeline->IsValid())
        {
            NS_LOG_ERROR("輪郭線のパイプラインを作れない");
            return;
        }

        m_cb = D3DBuffer::Create(MakeConstantBufferDesc(sizeof(OutlineCB)));
        if (!m_cb->IsValid())
        {
            NS_LOG_ERROR("輪郭線の定数バッファを作れない");
            return;
        }

        m_valid = true;
    }

    Outline::~Outline() = default;

    void Outline::Apply(D3DDevice& device, const D3DTexture& depth, const OutlineView& view) noexcept
    {
        if (!m_valid || !CanDrawFromVertexId(m_vs) || !IsUsable(m_ps) || m_ps->IsUsingFallback() ||
            m_settings.darkness <= 0.0f)
        {
            return;
        }
        const Size2D depthSize = depth.Size();
        D3DCommandList& cmd = device.Commands();
        const SavedTargets saved = cmd.SaveTargets();
        const OutlineCB cb = MakeOutlineConstants(m_settings, view, depthSize);
        cmd.UpdateSubresource(*m_cb, &cb, sizeof(cb));

        cmd.SetRenderTarget(saved.color.Get(), nullptr);
        cmd.SetViewport(static_cast<float>(depthSize.width), static_cast<float>(depthSize.height));
        cmd.SetPipeline(*m_pipeline);
        cmd.VSSetShader(*m_vs);
        cmd.PSSetShader(*m_ps);
        cmd.PSSetConstantBuffer(*m_cb, DRAW_CONSTANTS_SLOT);
        cmd.PSSetShaderResource(depth, 0);
        cmd.DrawFromVertexId(3);

        cmd.UnbindPixelShaderResources(0, 1);
        cmd.RestoreTargets(saved);
    }
}
