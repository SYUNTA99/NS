#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/NonCopyable.h"
#include "NSlib/Core/Types.h"
#include "NSlib/Gfx/Render/EffectTypes.h"
#include "NSlib/Gfx/Render/SceneDepthCopy.h"

#pragma warning(push, 0)
#include <Effekseer.h>
#include <EffekseerRendererCommon/EffekseerRenderer.Renderer.h>
#pragma warning(pop)

#include <array>
#include <string>
#include <string_view>
#include <unordered_map>

namespace NS
{
    class CameraData;
}

namespace NS
{
    namespace Gfx
    {
        class D3DEffect;
        class D3DTexture;

        //! Effekseer の再生と描画
        class EffectSystem : public NonCopyable
        {
        public:
            EffectSystem() noexcept;
            ~EffectSystem();

            [[nodiscard]] bool IsValid() const noexcept;

            [[nodiscard]] EffectHandle Play(const D3DEffect* effect, std::string_view key, const EffectPlayDesc& desc) noexcept;

            void SetTransform(EffectHandle handle,
                              const Vector3& position,
                              const Quaternion& rotation,
                              const Vector3& scale) noexcept;

            void SetDynamicInput(EffectHandle handle, int index, float value) noexcept;

            void Stop(EffectHandle handle) noexcept;

            //! 新規生成を止め、既存のパーティクルは寿命まで残す
            void StopRoot(EffectHandle handle) noexcept;

            void StopAll() noexcept;

            [[nodiscard]] bool Exists(EffectHandle handle) const noexcept;

            void Update(float deltaSeconds) noexcept;

            void Draw(const CameraData& camera, float timeSeconds) noexcept;

            //! 直前の Draw でエフェクトへ深度を渡せたか
            [[nodiscard]] bool PassesDepth() const noexcept;

            //! 直前の Draw で深度コピー不可により深度なし描画へフォールバックしたか
            [[nodiscard]] bool IsUsingDepthFallback() const noexcept { return m_depthFallback; }

            [[nodiscard]] uint32 DepthCopiesCreated() const noexcept { return m_depth.CopiesCreated(); }

        private:
            //! SceneDepthCopy のテクスチャを Effekseer へ渡す形にした物
            struct DepthTextureRef
            {
                uint32 textureId = 0;
                Effekseer::Backend::TextureRef effekseerTexture;
            };

            void PassDepth(const CameraData& camera) noexcept;
            [[nodiscard]] Effekseer::Backend::TextureRef DepthTextureFor(const SceneDepthCopy::CaptureResult& capture) noexcept;
            void FallBackWithoutDepth(std::string_view reason, uint32 width, uint32 height) noexcept;

            Effekseer::ManagerRef m_manager;
            EffekseerRenderer::RendererRef m_renderer;
            std::unordered_map<std::string, uint32> m_playCounts;

            SceneDepthCopy m_depth;
            std::array<DepthTextureRef, 2> m_depthTextures{};
            uint32 m_nextDepthTexture = 0;
            bool m_depthFallback = false;
            std::string m_failedDepthKey;
        };
    }
}
