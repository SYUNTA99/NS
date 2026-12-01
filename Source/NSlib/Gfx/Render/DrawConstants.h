#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Gfx/Render/RenderSettings.h"

#include <array>

namespace NS
{
    namespace Gfx
    {
        struct alignas(16) ViewConstants
        {
            Matrix viewProj{};
            // 照明の既定値はプロジェクト描画既定値の RenderSettings と共有し、値の二重管理を避ける
            Vector3 lightDir = Gfx::RenderSettings{}.lightDir;
            float lightDirPad = 0.0f;
            Vector3 lightColor = Gfx::RenderSettings{}.lightColor;
            float lightColorPad = 0.0f;
            Vector3 ambientColor = Gfx::RenderSettings{}.ambientColor;
            float ambientColorPad = 0.0f;
            Vector3 groundColor = Gfx::RenderSettings{}.groundColor;
            float exposure = Gfx::RenderSettings{}.exposure;
            std::array<Vector4, 2> sceneValues{};
            Vector3 cameraPosition{};
            float sceneTimeSeconds = 0.0f;
        };
        static_assert(sizeof(ViewConstants) == 176, "ViewConstants の大きさは Common.hlsli の ViewCB と同じ 176 バイト");
        static_assert(alignof(ViewConstants) == 16, "ViewConstants は 16 バイト境界");

        struct alignas(16) ObjectConstants
        {
            Matrix world{};
            Vector3 baseColor{1.0f, 1.0f, 1.0f};
            float opacity = 1.0f;
            std::array<Vector4, 4> objectValues{};
            float sceneValuesWeight = 1.0f;
            float pad0 = 0.0f;
            float pad1 = 0.0f;
            float pad2 = 0.0f;
        };
        static_assert(sizeof(ObjectConstants) == 160, "ObjectConstants の大きさは Common.hlsli の ObjectCB と同じ 160 バイト");
        static_assert(alignof(ObjectConstants) == 16, "ObjectConstants は 16 バイト境界");
    }
}
