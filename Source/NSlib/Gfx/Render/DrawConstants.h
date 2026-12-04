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
            Float4x4 viewProj = Matrix::Identity.ToFloat4x4();
            // 照明の既定値はプロジェクト描画既定値の RenderSettings と共有し、値の二重管理を避ける
            Float3 lightDir = Gfx::RenderSettings{}.lightDir.ToFloat3();
            float lightDirPad = 0.0f;
            Float3 lightColor = Gfx::RenderSettings{}.lightColor.ToFloat3();
            float lightColorPad = 0.0f;
            Float3 ambientColor = Gfx::RenderSettings{}.ambientColor.ToFloat3();
            float ambientColorPad = 0.0f;
            Float3 groundColor = Gfx::RenderSettings{}.groundColor.ToFloat3();
            float exposure = Gfx::RenderSettings{}.exposure;
            Float3 cameraPosition{};
            float sceneTimeSeconds = 0.0f;
        };
        static_assert(sizeof(ViewConstants) == 144, "ViewConstants の大きさは Common.hlsli の ViewCB と同じ 144 バイト");
        static_assert(alignof(ViewConstants) == 16, "ViewConstants は 16 バイト境界");

        struct alignas(16) ObjectConstants
        {
            Float4x4 world = Matrix::Identity.ToFloat4x4();
            Float3 baseColor{1.0f, 1.0f, 1.0f};
            float opacity = 1.0f;
        };
        static_assert(sizeof(ObjectConstants) == 80, "ObjectConstants の大きさは Common.hlsli の ObjectCB と同じ 80 バイト");
        static_assert(alignof(ObjectConstants) == 16, "ObjectConstants は 16 バイト境界");
    }
}
