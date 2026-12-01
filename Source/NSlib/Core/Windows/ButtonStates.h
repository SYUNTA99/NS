#pragma once

#include "NSlib/Core/Types.h"

#include <array>
#include <cstddef>

namespace NS
{
    namespace OS
    {
        //! 機器のボタンごとに、押している間と押した回数を持つ
        template <typename TEnum, TEnum First>
        class ButtonStates
        {
        public:
            [[nodiscard]] bool IsHeld(TEnum button) const noexcept
            {
                return IsValid(button) && m_held[static_cast<std::size_t>(button)];
            }

            [[nodiscard]] uint32 PressCount(TEnum button) const noexcept
            {
                if (!IsValid(button))
                {
                    return 0;
                }
                return m_presses[static_cast<std::size_t>(button)];
            }

        protected:
            void Press(TEnum button) noexcept
            {
                if (!IsValid(button))
                {
                    return;
                }
                const std::size_t i = static_cast<std::size_t>(button);
                if (!m_held[i])
                {
                    ++m_presses[i];
                }
                m_held[i] = true;
            }

            void Release(TEnum button) noexcept
            {
                if (IsValid(button))
                {
                    m_held[static_cast<std::size_t>(button)] = false;
                }
            }

            void ReleaseAll() noexcept { m_held.fill(false); }

            void CopyPressCounts(const ButtonStates& previous) noexcept { m_presses = previous.m_presses; }

        private:
            static constexpr std::size_t k_Count = static_cast<std::size_t>(TEnum::Count);

            // 整数のキャストで作った不正な値による、配列の範囲の外へのアクセスを防ぐ
            [[nodiscard]] static constexpr bool IsValid(TEnum button) noexcept
            {
                const std::size_t i = static_cast<std::size_t>(button);
                return i >= static_cast<std::size_t>(First) && i < k_Count;
            }

            std::array<bool, k_Count> m_held{};
            std::array<uint32, k_Count> m_presses{};
        };
    }
}
