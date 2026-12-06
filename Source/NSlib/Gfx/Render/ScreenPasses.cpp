#include "NSlib/Gfx/Render/ScreenPasses.h"

#include "NSlib/Core/Logger.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Gfx/D3DBuffer.h"
#include "NSlib/Gfx/D3DCommandList.h"
#include "NSlib/Gfx/D3DCommonStates.h"
#include "NSlib/Gfx/Render/DrawItem.h"
#include "NSlib/Gfx/D3DDevice.h"
#include "NSlib/Gfx/D3DMesh.h"
#include "NSlib/Gfx/D3DPipeline.h"
#include "NSlib/Gfx/Render/BuiltinShaders.h"
#include "NSlib/Gfx/D3DShader.h"
#include "NSlib/Gfx/D3DTexture.h"

namespace NS
{
    namespace Gfx
    {
        ScreenPasses::ScreenPasses(const BuiltinShaders& shaders) noexcept
            : m_vs(shaders.fullscreenVs), m_bodyMaskPs(shaders.bodyMaskPs)
        {
            const D3DDevice* gpu = D3DDevice::Current();
            if (gpu == nullptr || gpu->Native() == nullptr || gpu->NativeContext() == nullptr)
            {
                NS_LOG_WARN(Graphics, "ScreenPasses: D3DDevice が未構築のため無効のまま作る");
                return;
            }

            // 全画面三角形は裏向きなので面を捨てない
            D3DPipelineDesc writeDesc{};
            writeDesc.cull = CullMode::None;
            writeDesc.blend = BlendMode::Opaque;
            writeDesc.depth = DepthMode::Disabled;
            m_writePipeline = D3DPipeline::Create(writeDesc);
            // 世界の深度と同じ深度のピクセルも通すので、比べは以下
            m_bodyMaskPipelines[0] =
                D3DPipeline::Create(D3DPipelineDesc{.cull = CullMode::Back, .depth = DepthMode::ReadOnly});
            m_bodyMaskPipelines[1] =
                D3DPipeline::Create(D3DPipelineDesc{.cull = CullMode::None, .depth = DepthMode::ReadOnly});
            if (!m_writePipeline->IsValid() || !m_bodyMaskPipelines[0]->IsValid() || !m_bodyMaskPipelines[1]->IsValid())
            {
                NS_LOG_ERROR(Graphics, "ScreenPasses: パイプラインを作れなかった");
                return;
            }

            m_cb = D3DBuffer::Create(MakeConstantBufferDesc(sizeof(ScreenPassCB)));
            if (!m_cb->IsValid())
            {
                NS_LOG_ERROR(Graphics, "ScreenPasses: 定数バッファを作れなかった");
                return;
            }

            m_valid = true;
        }

        ScreenPasses::~ScreenPasses() = default;

        bool ScreenPasses::IsValid() const noexcept { return m_valid; }

        bool ScreenPasses::ApplyPass(D3DDevice& device,
                                     const D3DShader* shader,
                                     ScreenPassCB constants,
                                     std::span<const std::byte> params,
                                     const D3DTexture* mask,
                                     const D3DTexture* depth) noexcept
        {
            if (!m_valid || !CanDrawFromVertexId(m_vs) || !IsUsable(shader) || shader->IsUsingFallback() ||
                shader->Type() != ShaderType::Pixel || params.size() != shader->MaterialParams().bufferSize)
            {
                return false;
            }
            const Float3& origin = constants.originWorld;
            if (!IsFinite(origin.x) || !IsFinite(origin.y) || !IsFinite(origin.z) || !IsFinite(constants.originPixel.x) ||
                !IsFinite(constants.originPixel.y) || !IsFinite(constants.originValid) ||
                !IsFinite(constants.elapsedFrame) || !IsFinite(constants.totalFrames) ||
                !IsFinite(constants.progress) || !IsFinite(constants.scale))
            {
                return false;
            }
            if (!params.empty() && (m_paramBuffer == nullptr || m_paramBuffer->ByteSize() != params.size()))
            {
                auto buffer = D3DBuffer::Create(MakeConstantBufferDesc(params.size()));
                if (!buffer->IsValid())
                {
                    return false;
                }
                m_paramBuffer = std::move(buffer);
            }

            D3DCommandList& cmd = device.Commands();
            const SavedTargets saved = cmd.SaveTargets();
            const ComPtr<ID3D11Texture2D> texture = ViewTexture2D(saved.color.Get());
            if (!texture || !EnsureCopy(*texture.Get()))
            {
                return false;
            }

            cmd->CopyResource(m_copy->Native(), texture.Get());

            cmd.SetRenderTarget(saved.color.Get(), nullptr);
            cmd.SetViewport(static_cast<float>(m_copyDesc.Width), static_cast<float>(m_copyDesc.Height));

            constants.screenSize = {static_cast<float>(m_copyDesc.Width), static_cast<float>(m_copyDesc.Height)};
            cmd.UpdateSubresource(*m_cb, &constants, sizeof(constants));

            cmd.SetPipeline(*m_writePipeline);
            cmd.VSSetShader(*m_vs);
            cmd.PSSetShader(*shader);
            cmd.PSSetConstantBuffer(*m_cb, DRAW_CONSTANTS_SLOT);
            if (!params.empty())
            {
                cmd.UpdateSubresource(*m_paramBuffer, params.data(), params.size());
                cmd.PSSetConstantBuffer(*m_paramBuffer, MATERIAL_PARAMS_SLOT);
            }
            cmd.PSSetShaderResource(*m_copy, 0);
            cmd.UnbindPixelShaderResources(1, 1);
            if (mask != nullptr && mask->Srv() != nullptr && mask->Size() == m_copy->Size())
            {
                cmd.PSSetShaderResource(*mask, 1);
            }
            cmd.UnbindPixelShaderResources(SCENE_DEPTH_SLOT, 1);
            if (depth != nullptr && depth->Srv() != nullptr && depth->Size() == m_copy->Size())
            {
                cmd.PSSetShaderResource(*depth, SCENE_DEPTH_SLOT);
            }
            cmd.PSSetSampler(device.States().LinearClamp(), 0);

            cmd.DrawFromVertexId(3);

            cmd.UnbindPixelShaderResources(0, 2);
            cmd.UnbindPixelShaderResources(SCENE_DEPTH_SLOT, 1);
            cmd.RestoreTargets(saved);
            return true;
        }

        bool ScreenPasses::BeginBodyMask(D3DDevice& device) noexcept
        {
            m_bodyMaskDrawn = false;
            if (!m_valid || m_saved.color != nullptr || !IsUsable(m_bodyMaskPs))
            {
                return false;
            }

            D3DCommandList& cmd = device.Commands();
            SavedTargets saved = cmd.SaveTargets();
            D3D11_TEXTURE2D_DESC desc{};
            if (!ViewTexture2D(saved.color.Get(), &desc) || !EnsureBodyMask(desc))
            {
                return false;
            }

            // 型を描画先にするので、先に読む側から外す
            cmd.UnbindPixelShaderResources(0, 2);
            cmd.ClearRenderTarget(m_bodyMask->Rtv(), 0.0f, 0.0f, 0.0f, 0.0f);
            // 型は描画先と同じ大きさなので、差してあるビューポートをそのまま使う
            cmd.SetRenderTarget(m_bodyMask->Rtv(), saved.depth.Get());
            if (!saved.hasViewport)
            {
                cmd.SetViewport(static_cast<float>(desc.Width), static_cast<float>(desc.Height));
            }
            m_saved = std::move(saved);
            return true;
        }

        void ScreenPasses::DrawBodyMaskItem(D3DDevice& device, const DrawItem& item) noexcept
        {
            if (m_saved.color == nullptr)
            {
                return;
            }
            int sided = 0;
            if (item.twoSided)
            {
                sided = 1;
            }
            IssueDrawItemWith(device, item, *m_bodyMaskPipelines[sided], *m_bodyMaskPs);
        }

        void ScreenPasses::EndBodyMask(D3DDevice& device) noexcept
        {
            if (m_saved.color == nullptr)
            {
                return;
            }
            device.Commands().RestoreTargets(m_saved);
            m_saved = SavedTargets{};
            m_bodyMaskDrawn = true;
        }

        const D3DTexture* ScreenPasses::BodyMask() const noexcept
        {
            if (!m_bodyMaskDrawn)
            {
                return nullptr;
            }
            return m_bodyMask.get();
        }

        bool ScreenPasses::EnsureBodyMask(const D3D11_TEXTURE2D_DESC& target) noexcept
        {
            if (m_bodyMask != nullptr)
            {
                const Size2D size = m_bodyMask->Size();
                if (size.width == static_cast<int>(target.Width) && size.height == static_cast<int>(target.Height))
                {
                    return true;
                }
            }

            m_bodyMask.reset();
            D3DTextureDesc maskDesc{};
            maskDesc.width = target.Width;
            maskDesc.height = target.Height;
            maskDesc.format = DXGI_FORMAT_R8_UNORM;
            maskDesc.bindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
            std::unique_ptr<D3DTexture> mask = D3DTexture::Create(maskDesc);
            if (!mask->IsValid())
            {
                NS_LOG_ERROR(Graphics, "ScreenPasses: {}x{} の体の型を作れなかった", target.Width, target.Height);
                return false;
            }
            m_bodyMask = std::move(mask);
            return true;
        }

        bool ScreenPasses::EnsureCopy(ID3D11Texture2D& target) noexcept
        {
            D3D11_TEXTURE2D_DESC desc{};
            target.GetDesc(&desc);
            if (desc.SampleDesc.Count != 1 || desc.ArraySize != 1 || desc.MipLevels != 1)
            {
                return false;
            }
            if (m_copy != nullptr && desc.Width == m_copyDesc.Width && desc.Height == m_copyDesc.Height &&
                desc.Format == m_copyDesc.Format)
            {
                return true;
            }

            m_copy.reset();
            D3DTextureDesc copyDesc{};
            copyDesc.width = desc.Width;
            copyDesc.height = desc.Height;
            copyDesc.format = desc.Format;
            copyDesc.bindFlags = D3D11_BIND_SHADER_RESOURCE;
            std::unique_ptr<D3DTexture> copy = D3DTexture::Create(copyDesc);
            if (!copy->IsValid())
            {
                NS_LOG_ERROR(Graphics, "ScreenPasses: {}x{} の描画先の写しを作れなかった", desc.Width, desc.Height);
                return false;
            }
            m_copy = std::move(copy);
            m_copyDesc = desc;
            return true;
        }
    }
}
