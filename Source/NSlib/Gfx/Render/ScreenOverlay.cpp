#include "NSlib/Gfx/Render/ScreenOverlay.h"
#include "NSlib/Gfx/detail/D3DDeviceAccess.h"

#include "NSlib/Core/Assert.h"
#include "NSlib/Core/Logger.h"
#include "NSlib/Gfx/D3DBuffer.h"
#include "NSlib/Gfx/D3DCommandList.h"
#include "NSlib/Gfx/D3DMesh.h"
#include "NSlib/Gfx/D3DPipeline.h"
#include "NSlib/Gfx/D3DCommonStates.h"
#include "NSlib/Gfx/D3DShader.h"
#include "NSlib/Gfx/D3DTexture.h"
#include "NSlib/Gfx/D3DDevice.h"
#include "NSlib/Gfx/Render/BuiltinShaders.h"

#include <algorithm>
#include <cmath>

namespace NS
{
    namespace Gfx
    {
        namespace
        {
            //! 左上原点のピクセル座標の矩形を、clip 空間の左上の x・y と幅・高さへ直す。描画先の大きさが 0 以下なら偽
            [[nodiscard]] bool
            MakeClipRect(float x, float y, float width, float height, Size2D targetSize, float (&outRect)[4]) noexcept
            {
                if (targetSize.width <= 0 || targetSize.height <= 0)
                {
                    return false;
                }
                const float targetWidth = static_cast<float>(targetSize.width);
                const float targetHeight = static_cast<float>(targetSize.height);
                outRect[0] = x / targetWidth * 2.0f - 1.0f;
                outRect[1] = 1.0f - y / targetHeight * 2.0f;
                outRect[2] = width / targetWidth * 2.0f;
                outRect[3] = height / targetHeight * 2.0f;
                return true;
            }
        }

        ScreenOverlay::ScreenOverlay(D3DDevice* device, const BuiltinShaders& shaders) noexcept
            : m_device(device), m_fullscreenVs(shaders.fullscreenVs), m_fadePs(shaders.fadePs),
              m_fadeWipePs(shaders.fadeWipePs),
              m_screenRectVs(shaders.screenRectVs), m_screenRectPs(shaders.screenRectPs),
              m_screenLineVs(shaders.screenLineVs), m_screenLinePs(shaders.screenLinePs),
              m_screenImageVs(shaders.screenImageVs), m_screenImagePs(shaders.screenImagePs)
        {
            NS_ASSERT(Graphics, device != nullptr, "null の device で ScreenOverlay を作っている");
        }

        ScreenOverlay::~ScreenOverlay() = default;

        bool ScreenOverlay::EnsurePass(Pass& pass,
                                       const D3DShader* vs,
                                       const D3DShader* ps,
                                       std::size_t constantBytes,
                                       std::string_view label) noexcept
        {
            if (!CanDrawFromVertexId(vs) || !IsUsable(ps))
            {
                return false;
            }
            if (!pass.tried)
            {
                pass.tried = true;
                if (detail::CurrentDevice() == nullptr)
                {
                    return false;
                }

                pass.cb = D3DBuffer::Create(MakeConstantBufferDesc(constantBytes));
                if (!pass.cb->IsValid())
                {
                    NS_LOG_ERROR(Graphics, "ScreenOverlay: {} ConstantBuffer 構築失敗", label);
                    return false;
                }

                D3DPipelineDesc pipeDesc{};
                pipeDesc.cull = CullMode::None;
                pipeDesc.blend = BlendMode::Alpha;
                pipeDesc.depth = DepthMode::Disabled;
                pass.pipeline = D3DPipeline::Create(pipeDesc);
                if (!pass.pipeline->IsValid())
                {
                    NS_LOG_ERROR(Graphics, "ScreenOverlay: {} D3DPipeline 構築失敗", label);
                    return false;
                }

                pass.ready = true;
            }
            return pass.ready && m_device->IsValid() && m_device->Commands().Native() != nullptr;
        }

        void ScreenOverlay::DrawPass(const Pass& pass,
                                     const D3DShader& vs,
                                     const D3DShader& ps,
                                     const void* constants,
                                     std::size_t constantBytes,
                                     uint vertexCount,
                                     bool vsReadsConstants) noexcept
        {
            D3DCommandList& cmd = m_device->Commands();
            cmd.UpdateSubresource(*pass.cb, constants, constantBytes);

            cmd.SetPipeline(*pass.pipeline);
            cmd.VSSetShader(vs);
            cmd.PSSetShader(ps);
            if (vsReadsConstants)
            {
                cmd.VSSetConstantBuffer(*pass.cb, k_DrawConstantsSlot);
            }
            cmd.PSSetConstantBuffer(*pass.cb, k_DrawConstantsSlot);
            cmd.DrawFromVertexId(vertexCount);
        }

        void ScreenOverlay::DrawFullscreenColor(const Color& color) noexcept
        {
            if (!EnsurePass(m_fullscreen, m_fullscreenVs, m_fadePs, sizeof(FullscreenColorCB), "全画面塗り"))
            {
                return;
            }

            FullscreenColorCB cbData{};
            cbData.color = color;
            DrawPass(m_fullscreen, *m_fullscreenVs, *m_fadePs, &cbData, sizeof(cbData), 3, false);
        }

        void ScreenOverlay::DrawFullscreenWipe(
            const Color& color, float progress, bool leaving, float angleDegrees, float softness) noexcept
        {
            const float clampedProgress = std::isfinite(progress) ? std::clamp(progress, 0.0f, 1.0f) : 0.0f;
            const Size2D targetSize = m_device->Size();
            const bool wipeUsable = IsUsable(m_fadeWipePs) && !m_fadeWipePs->IsUsingFallback();
            if (!wipeUsable || targetSize.width <= 0 || targetSize.height <= 0)
            {
                // 読めなかった事は AssetManager::LoadShader が ERROR で出している。暗転を止めないよう覆う割合で塗る
                const float covered = leaving ? 1.0f - clampedProgress : clampedProgress;
                DrawFullscreenColor(Color{color.R(), color.G(), color.B(), color.A() * covered});
                return;
            }
            if (!EnsurePass(m_fullscreenWipe, m_fullscreenVs, m_fadeWipePs, sizeof(FullscreenWipeCB), "全画面ワイプ"))
            {
                return;
            }

            const float radians = DegreesToRadians(std::isfinite(angleDegrees) ? angleDegrees : 0.0f);
            const float targetWidth = static_cast<float>(targetSize.width);
            FullscreenWipeCB cbData{};
            cbData.color = color;
            cbData.screenSize[0] = targetWidth;
            cbData.screenSize[1] = static_cast<float>(targetSize.height);
            cbData.direction[0] = std::cos(radians);
            cbData.direction[1] = std::sin(radians);
            cbData.progress = clampedProgress;
            cbData.softPixels = std::isfinite(softness) ? std::max(softness, 0.0f) * targetWidth : 0.0f;
            cbData.leaving = leaving ? 1.0f : 0.0f;
            DrawPass(m_fullscreenWipe, *m_fullscreenVs, *m_fadeWipePs, &cbData, sizeof(cbData), 3, false);
        }

        void ScreenOverlay::DrawScreenRect(float x, float y, float width, float height, const Color& color) noexcept
        {
            if (!EnsurePass(m_screenRect, m_screenRectVs, m_screenRectPs, sizeof(ScreenRectCB), "UI 矩形"))
            {
                return;
            }

            const Size2D targetSize = m_device->Size();
            ScreenRectCB cbData{};
            if (!MakeClipRect(x, y, width, height, targetSize, cbData.rect))
            {
                NS_LOG_WARN(Graphics,
                            "ScreenOverlay: DrawScreenRect 無効な描画先サイズ {}x{}",
                            targetSize.width,
                            targetSize.height);
                return;
            }
            cbData.color = color;
            DrawPass(m_screenRect, *m_screenRectVs, *m_screenRectPs, &cbData, sizeof(cbData), 6, true);
        }

        void ScreenOverlay::DrawScreenImage(float x,
                                            float y,
                                            float width,
                                            float height,
                                            const D3DTexture& texture,
                                            const Float4& uvRect,
                                            const Color& tint,
                                            float flash) noexcept
        {
            if (!EnsurePass(m_screenImage, m_screenImageVs, m_screenImagePs, sizeof(ScreenImageCB), "UI 画像"))
            {
                return;
            }
            if (texture.Srv() == nullptr)
            {
                return;
            }

            const Size2D targetSize = m_device->Size();
            ScreenImageCB cbData{};
            if (!MakeClipRect(x, y, width, height, targetSize, cbData.rect))
            {
                NS_LOG_WARN(Graphics,
                            "ScreenOverlay: DrawScreenImage 無効な描画先サイズ {}x{}",
                            targetSize.width,
                            targetSize.height);
                return;
            }
            cbData.uvRect[0] = uvRect.x;
            cbData.uvRect[1] = uvRect.y;
            cbData.uvRect[2] = uvRect.z;
            cbData.uvRect[3] = uvRect.w;
            cbData.tint = tint;
            cbData.flash = std::isnan(flash) ? 0.0f : std::clamp(flash, 0.0f, 1.0f);

            D3DCommandList& cmd = m_device->Commands();
            cmd.PSSetShaderResource(texture, 0);
            cmd.PSSetSampler(m_device->States().LinearClamp(), 0);
            DrawPass(m_screenImage, *m_screenImageVs, *m_screenImagePs, &cbData, sizeof(cbData), 6, true);
            cmd.UnbindPixelShaderResources(0, 1);
        }

        bool MakeScreenLineConstants(float startX,
                                     float startY,
                                     float endX,
                                     float endY,
                                     float thickness,
                                     const Color& color,
                                     Size2D targetSize,
                                     ScreenLineCB& outLine) noexcept
        {
            if (targetSize.width <= 0 || targetSize.height <= 0 || !IsPositiveFinite(thickness))
            {
                return false;
            }
            const float dx = endX - startX;
            const float dy = endY - startY;
            const float length = std::sqrt(dx * dx + dy * dy);
            if (!IsPositiveFinite(length))
            {
                return false;
            }
            const float halfX = -dy / length * thickness * 0.5f;
            const float halfY = dx / length * thickness * 0.5f;
            const float targetWidth = static_cast<float>(targetSize.width);
            const float targetHeight = static_cast<float>(targetSize.height);
            const auto toClipX = [targetWidth](float x) { return x / targetWidth * 2.0f - 1.0f; };
            const auto toClipY = [targetHeight](float y) { return 1.0f - y / targetHeight * 2.0f; };

            ScreenLineCB line{};
            line.cornersA[0] = toClipX(startX + halfX);
            line.cornersA[1] = toClipY(startY + halfY);
            line.cornersA[2] = toClipX(startX - halfX);
            line.cornersA[3] = toClipY(startY - halfY);
            line.cornersB[0] = toClipX(endX + halfX);
            line.cornersB[1] = toClipY(endY + halfY);
            line.cornersB[2] = toClipX(endX - halfX);
            line.cornersB[3] = toClipY(endY - halfY);
            line.color = color;
            outLine = line;
            return true;
        }

        void ScreenOverlay::DrawScreenLine(
            float startX, float startY, float endX, float endY, float thickness, const Color& color) noexcept
        {
            if (!EnsurePass(m_screenLine, m_screenLineVs, m_screenLinePs, sizeof(ScreenLineCB), "UI 線"))
            {
                return;
            }
            ScreenLineCB cbData{};
            if (!MakeScreenLineConstants(startX, startY, endX, endY, thickness, color, m_device->Size(), cbData))
            {
                return;
            }
            DrawPass(m_screenLine, *m_screenLineVs, *m_screenLinePs, &cbData, sizeof(cbData), 6, true);
        }
    }
}
