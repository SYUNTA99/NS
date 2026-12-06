#pragma once

#include "NSlib/Core/Types.h"
#include "NSlib/Gfx/Render/DrawConstants.h"
#include "NSlib/Gfx/D3DPipeline.h"
#include "NSlib/Gfx/D3DShader.h"

#include <cstddef>

namespace NS
{
    namespace Gfx
    {
        class D3DMesh;
        class D3DMaterial;
        class D3DBuffer;
        class D3DDevice;
        class D3DShader;

        enum class RenderPass : uint8
        {
            Opaque,
            AfterSky,
            Transparent
        };

        struct CustomConstantView
        {
            uint slot = FIRST_CUSTOM_CONSTANT_SLOT;
            const void* data = nullptr;
            std::size_t size = 0;
        };

        // ObjectConstants の 16 バイト整列を値で抱えるため DrawItem に想定どおりのパディングが入る
#pragma warning(push)
#pragma warning(disable : 4324)
        struct DrawItem
        {
            D3DMesh* mesh = nullptr;
            D3DMaterial* material = nullptr;
            BlendMode blend = BlendMode::Opaque;
            bool occludedOnly = false;
            bool twoSided = false;
            ObjectConstants constants{};

            const D3DBuffer* extraVsCb = nullptr;
            const void* extraVsData = nullptr;
            std::size_t extraVsSize = 0;
            uint extraVsSlot = BONE_PALETTE_SLOT;

            CustomConstantView customConstant{};
            bool suppressSceneCustomConstants = false;
        };
#pragma warning(pop)

        void IssueDrawItem(D3DDevice& device, const DrawItem& item) noexcept;

        void IssueDrawItemWith(D3DDevice& device,
                               const DrawItem& item,
                               const D3DPipeline& pipeline,
                               const D3DShader& pixelShader) noexcept;
    }
}
