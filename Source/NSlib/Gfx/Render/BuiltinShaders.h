#pragma once

#include "NSlib/Gfx/D3DShader.h"

namespace NS
{
    namespace Gfx
    {
        struct BuiltinShaders
        {
            D3DShader* fullscreenVs = nullptr;
            D3DShader* fadePs = nullptr;
            D3DShader* fadeWipePs = nullptr;
            D3DShader* screenRectVs = nullptr;
            D3DShader* screenRectPs = nullptr;
            D3DShader* screenLineVs = nullptr;
            D3DShader* screenLinePs = nullptr;
            D3DShader* screenImageVs = nullptr;
            D3DShader* screenImagePs = nullptr;
            D3DShader* skyboxVs = nullptr;
            D3DShader* skyboxPs = nullptr;
            D3DShader* debugLineVs = nullptr;
            D3DShader* debugLinePs = nullptr;
            D3DShader* bloomThresholdPs = nullptr;
            D3DShader* bloomDownPs = nullptr;
            D3DShader* bloomUpPs = nullptr;
            D3DShader* bloomCompositePs = nullptr;
            D3DShader* screenDistortionPs = nullptr;
            D3DShader* screenFlashPs = nullptr;
            D3DShader* bodyMaskPs = nullptr;
        };

        [[nodiscard]] inline bool IsUsable(const D3DShader* shader) noexcept
        {
            return shader != nullptr && shader->IsValid();
        }

        //! SV_VertexID で頂点を生成する頂点シェーダーが描画可能か判定する
        [[nodiscard]] inline bool CanDrawFromVertexId(const D3DShader* vertexShader) noexcept
        {
            return IsUsable(vertexShader) && !vertexShader->IsUsingFallback();
        }
    }
}
