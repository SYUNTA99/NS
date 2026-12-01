#pragma once

#include "NSlib/Core/NonCopyable.h"

#include "NSlib/Core/Types.h"

namespace NS
{
    namespace Gfx
    {
        class ScreenOverlay;

        class ScreenFade final : public NonCopyable
        {
        public:
            ScreenFade() noexcept = default;

            //! seconds 秒かけて透明から全黒へ暗転を開始する
            void BeginOut(float seconds) noexcept;

            void BeginIn(float seconds) noexcept;

            void Cancel() noexcept;

            void Update(float dt) noexcept;

            void Render(ScreenOverlay& overlay) const noexcept;

            [[nodiscard]] bool IsFading() const noexcept { return m_stage == Stage::Out || m_stage == Stage::In; }

            [[nodiscard]] bool IsBlack() const noexcept { return m_stage == Stage::Hold; }

            [[nodiscard]] float Alpha() const noexcept;

        private:
            enum class Stage : uint8
            {
                None,
                Out,
                Hold,
                In
            };

            Stage m_stage = Stage::None;
            float m_duration = 0.0f;
            float m_timer = 0.0f;
        };
    }
}
