#pragma once

#include "NSlib/UI/Widget.h"

namespace NS
{
    namespace UI
    {
        struct UICanvas
        {
            static constexpr float k_ReferenceHeight = 1080.0f;

            float scale = 1.0f;
            WidgetRect rect{};  // 基準解像度単位の全画面の矩形
        };

        [[nodiscard]] UICanvas MakeUICanvas(float viewportWidth, float viewportHeight) noexcept;
    }
}
