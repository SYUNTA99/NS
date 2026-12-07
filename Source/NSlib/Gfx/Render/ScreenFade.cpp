#include "NSlib/Gfx/Render/ScreenFade.h"

#include "NSlib/Gfx/Render/ScreenOverlay.h"

#include <algorithm>

namespace NS
{
    namespace Gfx
    {
        void ScreenFade::Render(ScreenOverlay& overlay) const noexcept
        {
            const float alpha = Alpha();
            if (alpha <= 0.0f)
            {
                return;
            }
            const Color black{0.0f, 0.0f, 0.0f, 1.0f};
            if (m_drawShape.kind == FadeShapeKind::Wipe && IsFading())
            {
                overlay.DrawFullscreenWipe(
                    black, Progress(), m_stage == Stage::In, m_drawShape.angleDegrees, m_drawShape.softness);
                return;
            }
            overlay.DrawFullscreenColor(Color{0.0f, 0.0f, 0.0f, alpha});
        }

        void ScreenFade::BeginOut(float seconds, const FadeShape& shape) noexcept
        {
            if (m_stage != Stage::None && m_stage != Stage::In)
            {
                return;
            }
            // 明けている途中なら、今覆っている割合から黒へ進め、覆っていた所を一度透明へ戻さない
            const float covered = Alpha();
            if (m_stage == Stage::In)
            {
                // 明けの形のまま覆い直す。抜けるワイプは奥側が黒いので、向きを反対にすると同じ境界から覆える
                if (m_drawShape.kind == FadeShapeKind::Wipe)
                {
                    m_drawShape.angleDegrees += 180.0f;
                }
            }
            else
            {
                m_drawShape = shape;
            }
            // 頼まれた形は次の明けと Shape() の読み手に渡す
            m_shape = shape;
            if (seconds <= 0.0f)
            {
                m_stage = Stage::Hold;
                return;
            }
            m_stage = Stage::Out;
            m_duration = seconds;
            m_timer = covered * seconds;
        }

        void ScreenFade::BeginIn(float seconds) noexcept
        {
            if (m_stage != Stage::Hold)
            {
                return;
            }
            if (seconds <= 0.0f)
            {
                m_stage = Stage::None;
                return;
            }
            m_stage = Stage::In;
            m_drawShape = m_shape;
            m_duration = seconds;
            m_timer = 0.0f;
        }

        void ScreenFade::Cancel() noexcept
        {
            m_stage = Stage::None;
            m_timer = 0.0f;
        }

        void ScreenFade::Update(float dt) noexcept
        {
            if (!IsFading())
            {
                return;
            }
            m_timer += dt;
            if (m_timer < m_duration)
            {
                return;
            }
            if (m_stage == Stage::Out)
            {
                m_stage = Stage::Hold;
            }
            else
            {
                m_stage = Stage::None;
            }
        }

        float ScreenFade::Progress() const noexcept
        {
            return std::clamp(m_timer / m_duration, 0.0f, 1.0f);
        }

        float ScreenFade::Alpha() const noexcept
        {
            switch (m_stage)
            {
            case Stage::Hold:
                return 1.0f;
            case Stage::Out:
                return Progress();
            case Stage::In:
                return 1.0f - Progress();
            default:
                return 0.0f;
            }
        }
    }
}
