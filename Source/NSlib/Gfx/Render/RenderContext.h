#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Gfx/Render/RenderSettings.h"

#include <array>
#include <cmath>

namespace NS
{
    namespace Gfx
    {
        class D3DDevice;
        class ScreenOverlay;

        struct RenderContext
        {
            D3DDevice* device = nullptr;
            ScreenOverlay* overlay = nullptr;
            Matrix viewProjection{};
            Vector3 cameraPosition{};
            float alpha = 1.0f; // 固定ステップ更新と描画の補間係数
            float sceneTimeSeconds = 0.0f;
            RenderSettings resolvedSettings{};
            std::array<Vector4, 2> sceneValues{};
        };

        //! ワールド座標を描画先の左上原点ピクセル座標へ投影する
        [[nodiscard]] inline bool TryProjectToPixels(const Matrix& viewProjection,
                                                     const Vector3& point,
                                                     float width,
                                                     float height,
                                                     Vector2& outPixel,
                                                     float& outW) noexcept
        {
            const Vector4 clip =
                Vector4::Transform(Vector4{point.x, point.y, point.z, 1.0f}, viewProjection);
            if (!IsPositive(clip.w))
            {
                return false;
            }
            const float ndcX = clip.x / clip.w;
            const float ndcY = clip.y / clip.w;
            outPixel = Vector2{(ndcX + 1.0f) * 0.5f * width, (1.0f - ndcY) * 0.5f * height};
            outW = clip.w;
            return true;
        }

        //! TryProjectToPixels が返した正の projectedW におけるワールド空間の長さ length をピクセル数へ変換する
        [[nodiscard]] inline float ProjectedLengthPixels(const Matrix& viewProjection,
                                                         float length,
                                                         float projectedW,
                                                         float height) noexcept
        {
            const float verticalScale =
                std::sqrt(viewProjection._12 * viewProjection._12 + viewProjection._22 * viewProjection._22 +
                          viewProjection._32 * viewProjection._32);
            return length * verticalScale / projectedW * height * 0.5f;
        }
    }
}
