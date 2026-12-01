#pragma once

#include "NSlib/Core/Math.h"

#include "NSlib/Core/Types.h"

//! エディタのビューの矩形・画面から世界への光線・画面の上で大きさを保つ倍率を補助する数学ユーティリティ

namespace NS
{
    namespace Ed
    {
        struct ViewRect
        {
            int x = 0;
            int y = 0;
            int width = 0;
            int height = 0;
        };

        [[nodiscard]] bool ViewRectContains(const ViewRect& rect, int screenX, int screenY) noexcept;

        [[nodiscard]] Size2D ViewRectSize(const ViewRect& rect) noexcept;

        void ViewRectToLocal(const ViewRect& rect, int screenX, int screenY, int& outX, int& outY) noexcept;

        void WindowMouseToViewSpace(int mouseX, int mouseY, int& outX, int& outY) noexcept;

        //! スクリーンの2D座標からワールド空間へ向かう Ray を生成する
        [[nodiscard]] Ray ScreenToWorldRay(const Matrix& viewProjection,
                                               Size2D viewport,
                                               int mouseX,
                                               int mouseY) noexcept;

        [[nodiscard]] float ScreenConstantScale(const Vector3& point, const Matrix& viewProjection) noexcept;
    }
}
