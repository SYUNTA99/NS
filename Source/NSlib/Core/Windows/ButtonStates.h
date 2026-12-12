#pragma once

#include <array>
#include <cstddef>

namespace NS
{
    //! 機器のボタンごとに、押している間と押した瞬間を持つ
    template <typename TEnum, TEnum First>
    class ButtonStates
    {
    public:
        [[nodiscard]] bool IsHeld(TEnum button) const noexcept
        {
            return IsValid(button) && m_held[static_cast<std::size_t>(button)];
        }

        //! 離れた所から押してから、ClearPresses か手放しまでの間だけ真になる
        [[nodiscard]] bool WasPressed(TEnum button) const noexcept
        {
            return IsValid(button) && m_pressed[static_cast<std::size_t>(button)];
        }

        //! どれか 1 つでも WasPressed が真なら真
        [[nodiscard]] bool WasAnyPressed() const noexcept
        {
            for (const bool pressed : m_pressed)
            {
                if (pressed)
                {
                    return true;
                }
            }
            return false;
        }

        void ClearPresses() noexcept { m_pressed.fill(false); }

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
                m_pressed[i] = true;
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

        void ReleaseAll() noexcept
        {
            m_held.fill(false);
            m_pressed.fill(false);
        }

    private:
        static constexpr std::size_t COUNT = static_cast<std::size_t>(TEnum::Count);

        // 整数のキャストで作った不正な値による、配列の範囲の外へのアクセスを防ぐ
        [[nodiscard]] static constexpr bool IsValid(TEnum button) noexcept
        {
            const std::size_t i = static_cast<std::size_t>(button);
            return i >= static_cast<std::size_t>(First) && i < COUNT;
        }

        std::array<bool, COUNT> m_held{};
        std::array<bool, COUNT> m_pressed{};
    };
}
