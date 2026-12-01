#pragma once

#include "NSlib/Core/NonCopyable.h"
#include "NSlib/Core/Types.h"

#include <array>
#include <memory>
#include <string_view>

namespace NS
{
    namespace Gfx
    {
        class D3DTexture;

        //! 今の描画先の深度をシェーダーから読めるテクスチャへコピーする
        class SceneDepthCopy : public NonCopyable
        {
        public:
            struct CaptureResult
            {
                const D3DTexture* texture = nullptr;
                uint32 textureId = 0;
                std::string_view failure{};
                uint32 width = 0;
                uint32 height = 0;
            };

            SceneDepthCopy() noexcept;
            ~SceneDepthCopy();

            [[nodiscard]] CaptureResult Capture() noexcept;

            [[nodiscard]] uint32 CopiesCreated() const noexcept { return m_copiesCreated; }

        private:
            struct Copy
            {
                std::unique_ptr<D3DTexture> texture;
                uint32 id = 0;
                uint32 width = 0;
                uint32 height = 0;
                uint32 lastUsed = 0;
            };

            [[nodiscard]] Copy* CopyFor(uint32 width, uint32 height) noexcept;

            std::array<Copy, 2> m_copies{};
            uint32 m_copiesCreated = 0;
            uint32 m_captureCount = 0;
        };
    }
}
