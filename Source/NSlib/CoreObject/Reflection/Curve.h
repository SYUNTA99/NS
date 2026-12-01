#pragma once

#include "NSlib/Core/Math.h"

#include "NSlib/Core/Types.h"
#include <cmath>
#include <cstddef>

namespace NS
{
    struct Curve
    {
        static constexpr std::size_t k_MaxKeys = 8;

        //! 点ごとの補間モード
        enum class InterpMode : uint8
        {
            Linear = 0,
            AutoSmooth = 1,
            Manual = 2,
        };

        struct Key
        {
            float x = 0.0f;
            float y = 0.0f;
            InterpMode mode = InterpMode::Linear;
            float inTangent = 0.0f;
            float outTangent = 0.0f;

            [[nodiscard]] bool IsFinite() const noexcept
            {
                return std::isfinite(x) && std::isfinite(y) && std::isfinite(inTangent) && std::isfinite(outTangent);
            }

            [[nodiscard]] constexpr bool operator==(const Key&) const noexcept = default;
        };

        Key keys[k_MaxKeys]{};
        uint32 count = 0;

        //! 空なら 0、範囲外は端点、区間内は両端のモードで補間する
        [[nodiscard]] float Evaluate(float x) const noexcept;

        void SortKeys() noexcept;

        //! i 番目と i + 1 番目の点の間を x でエルミート補間した y を返す
        [[nodiscard]] float EvaluateHermite(uint32 i, float x, float width) const noexcept;

        [[nodiscard]] float AutoTangentAt(uint32 i) const noexcept;

        [[nodiscard]] constexpr Curve Scaled(float scale) const noexcept
        {
            Curve scaled = *this;
            for (uint32 i = 0; i < scaled.count; ++i)
            {
                scaled.keys[i].y *= scale;
                scaled.keys[i].inTangent *= scale;
                scaled.keys[i].outTangent *= scale;
            }
            return scaled;
        }

        [[nodiscard]] constexpr bool operator==(const Curve&) const noexcept = default;
    };

    inline float Curve::Evaluate(float x) const noexcept
    {
        if (count == 0)
        {
            return 0.0f;
        }
        // 外挿すると手で置いた形の外で値が暴れるため、範囲の外は端の値で止める
        if (x <= keys[0].x)
        {
            return keys[0].y;
        }
        const uint32 last = count - 1;
        if (x >= keys[last].x)
        {
            return keys[last].y;
        }
        for (uint32 i = 0; i < last; ++i)
        {
            if (x <= keys[i + 1].x)
            {
                const float width = keys[i + 1].x - keys[i].x;
                // 同じ x が並ぶと 0 除算になるため、後の点の値を返す
                if (width <= 0.0f)
                {
                    return keys[i + 1].y;
                }
                // 両端が直線の区間は従来の線形補間の経路を通す
                if (keys[i].mode == InterpMode::Linear && keys[i + 1].mode == InterpMode::Linear)
                {
                    const float t = (x - keys[i].x) / width;
                    return Lerp(keys[i].y, keys[i + 1].y, t);
                }
                return EvaluateHermite(i, x, width);
            }
        }
        return keys[last].y;
    }

    inline float Curve::EvaluateHermite(uint32 i, float x, float width) const noexcept
    {
        const float slope = (keys[i + 1].y - keys[i].y) / width;
        float tangentOut = slope;
        switch (keys[i].mode)
        {
        case InterpMode::Linear:
            tangentOut = slope;
            break;
        case InterpMode::AutoSmooth:
            tangentOut = AutoTangentAt(i);
            break;
        case InterpMode::Manual:
            tangentOut = keys[i].outTangent;
            break;
        }
        float tangentIn = slope;
        switch (keys[i + 1].mode)
        {
        case InterpMode::Linear:
            tangentIn = slope;
            break;
        case InterpMode::AutoSmooth:
            tangentIn = AutoTangentAt(i + 1);
            break;
        case InterpMode::Manual:
            tangentIn = keys[i + 1].inTangent;
            break;
        }
        const float t = (x - keys[i].x) / width;
        const float t2 = t * t;
        const float t3 = t2 * t;
        const float weightY0 = 2.0f * t3 - 3.0f * t2 + 1.0f;
        const float weightOut = t3 - 2.0f * t2 + t;
        const float weightY1 = -2.0f * t3 + 3.0f * t2;
        const float weightIn = t3 - t2;
        // 接線は dy/dx の傾きなので、t の空間へ持ち込むために区間の幅を掛ける
        return weightY0 * keys[i].y + weightOut * width * tangentOut + weightY1 * keys[i + 1].y +
               weightIn * width * tangentIn;
    }

    inline float Curve::AutoTangentAt(uint32 i) const noexcept
    {
        // 幅 0 の隣は傾きを作れないので隣が無い扱いにする
        bool hasPrev = false;
        float slopePrev = 0.0f;
        if (i > 0)
        {
            const float widthPrev = keys[i].x - keys[i - 1].x;
            if (widthPrev > 0.0f)
            {
                hasPrev = true;
                slopePrev = (keys[i].y - keys[i - 1].y) / widthPrev;
            }
        }
        bool hasNext = false;
        float slopeNext = 0.0f;
        if (i + 1 < count)
        {
            const float widthNext = keys[i + 1].x - keys[i].x;
            if (widthNext > 0.0f)
            {
                hasNext = true;
                slopeNext = (keys[i + 1].y - keys[i].y) / widthNext;
            }
        }
        if (!hasPrev && !hasNext)
        {
            return 0.0f;
        }
        if (!hasPrev)
        {
            return slopeNext;
        }
        if (!hasNext)
        {
            return slopePrev;
        }
        if (slopePrev * slopeNext <= 0.0f)
        {
            return 0.0f;
        }
        // 割線の平均のままだと、急な区間の隣の平らな区間で両端の y の間から飛び出す
        const float magnitudePrev = std::fabs(slopePrev);
        const float magnitudeNext = std::fabs(slopeNext);
        float limit = 3.0f * magnitudePrev;
        if (magnitudeNext < magnitudePrev)
        {
            limit = 3.0f * magnitudeNext;
        }
        return Clamp((slopePrev + slopeNext) * 0.5f, -limit, limit);
    }

    inline void Curve::SortKeys() noexcept
    {
        // 最大 8 個なので挿入で足りる
        for (uint32 i = 1; i < count; ++i)
        {
            const Key inserted = keys[i];
            uint32 j = i;
            while (j > 0 && inserted.x < keys[j - 1].x)
            {
                keys[j] = keys[j - 1];
                --j;
            }
            keys[j] = inserted;
        }
    }
}
