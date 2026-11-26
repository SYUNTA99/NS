#include "Game/Level/ReboundPreview.h"

#include "NSlib/Gfx/Render/DebugDraw.h"

#include <cmath>

namespace GL
{
    namespace Level
    {
        namespace
        {
            [[nodiscard]] bool IsValidDesc(const ReboundPreviewLook& desc) noexcept
            {
                return NS::IsPositiveFinite(desc.assignedLength) && NS::IsPositiveFinite(desc.choiceLength) &&
                       NS::IsNonNegativeFinite(desc.headLengthRatio) && std::isfinite(desc.headAngleDegrees);
            }

            // 1 本の矢印の形。長さは世界の m
            struct ArrowLook
            {
                float length;
                NS::Color color;
            };

            // 矢じりを開く向き。矢印の向きと世界の上向きに垂直な向きで、矢印が上か下を向く時は世界の X 軸
            [[nodiscard]] NS::Vector3 HeadSide(const NS::Vector3& direction) noexcept
            {
                const NS::Vector3 side = NS::Vector3::Up.Cross(direction);
                const float length = side.Length();
                if (!NS::HasPositiveMagnitude(length))
                {
                    return NS::Vector3{1.0f, 0.0f, 0.0f};
                }
                return side / length;
            }

            // 当たる点から direction へ伸びる矢印の、軸と矢じりの 2 本を足す
            void AppendArrow(const NS::Vector3& origin,
                             const NS::Vector3& direction,
                             const ArrowLook& look,
                             const ReboundPreviewLook& desc,
                             std::vector<ReboundArrowLine>& outLines)
            {
                const NS::Vector3 tip = origin + direction * look.length;
                outLines.push_back(ReboundArrowLine{.start = origin, .end = tip, .color = look.color});
                // 矢じりは先から軸を戻る向きを、左右へ開いた 2 本
                const float headLength = look.length * desc.headLengthRatio;
                const float open = NS::DegreesToRadians(desc.headAngleDegrees);
                const NS::Vector3 side = HeadSide(direction);
                for (const float angle : {open, -open})
                {
                    const NS::Vector3 head = (side * std::sin(angle) - direction * std::cos(angle)) * headLength;
                    outLines.push_back(ReboundArrowLine{.start = tip, .end = tip + head, .color = look.color});
                }
            }
        } // namespace

        bool BuildReboundArrowLines(const ReboundPreviewArrows& arrows,
                                    const ReboundPreviewLook& desc,
                                    std::vector<ReboundArrowLine>& outLines)
        {
            if (!IsValidDesc(desc))
            {
                return false;
            }
            const ArrowLook choice{.length = desc.choiceLength, .color = desc.choiceColor};
            ArrowLook assigned{.length = desc.assignedLength, .color = desc.assignedColor};
            if (arrows.assignedOnTable)
            {
                assigned.color = desc.assignedOnTableColor;
            }
            outLines.clear();
            for (const NS::Vector3& direction : arrows.choices)
            {
                AppendArrow(arrows.origin, direction, choice, desc, outLines);
            }
            AppendArrow(arrows.origin, arrows.assigned, assigned, desc, outLines);
            return true;
        }

        void ReboundPreview::Show(const ReboundPreviewArrows& arrows)
        {
            m_shown = arrows;
            m_hasShown = true;
        }

        void ReboundPreview::Hide() noexcept
        {
            m_hasShown = false;
        }

        const ReboundPreviewArrows* ReboundPreview::ShownArrows() const noexcept
        {
            if (!m_hasShown)
            {
                return nullptr;
            }
            return &m_shown;
        }

        void ReboundPreview::Draw()
        {
#if !defined(NS_SHIPPING)
            if (!m_hasShown || !BuildReboundArrowLines(m_shown, m_desc, m_lineScratch))
            {
                return;
            }
            // 床へ落ちる時の下向きの矢印は自機の体の中を通るので、奥行きを比べずに前へ出す
            for (const ReboundArrowLine& line : m_lineScratch)
            {
                NS::Gfx::DrawDebugForegroundLine(line.start, line.end, line.color);
            }
#endif
        }
    } // namespace Level
} // namespace GL
