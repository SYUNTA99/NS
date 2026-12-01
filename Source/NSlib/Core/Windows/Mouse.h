#pragma once

#include "NSlib/Core/Windows/ButtonStates.h"

namespace NS
{
    namespace OS
    {
        enum class MouseButton : int
        {
            Left = 0,
            Right,
            Middle,
            X1,
            X2,

            Count
        };

        class Mouse : public ButtonStates<MouseButton, MouseButton::Left>
        {
        public:
            [[nodiscard]] int GetX() const noexcept { return m_x; }

            [[nodiscard]] int GetY() const noexcept { return m_y; }

            [[nodiscard]] int GetDeltaX() const noexcept
            {
                if (m_relativeMode)
                {
                    return m_rawDeltaX;
                }
                return m_x - m_prevX;
            }

            [[nodiscard]] int GetDeltaY() const noexcept
            {
                if (m_relativeMode)
                {
                    return m_rawDeltaY;
                }
                return m_y - m_prevY;
            }

            [[nodiscard]] int GetWheelDelta() const noexcept { return m_wheel; }

            void Update() noexcept;

            void OnMove(int x, int y) noexcept;

            void OnButtonDown(MouseButton b) noexcept { Press(b); }

            //! OSのマウスボタン解放イベントを受け取る内部API
            void OnButtonUp(MouseButton b) noexcept { Release(b); }

            void OnWheel(int delta) noexcept;

            void SetRelativeMode(bool enabled) noexcept;

            [[nodiscard]] bool IsRelativeMode() const noexcept { return m_relativeMode; }

            void OnRawMove(int dx, int dy) noexcept;

            void OnRawMoveAbsolute(int screenX, int screenY) noexcept;

            //! フォーカス消失時の押しっぱなしを防ぐため入力を解除する
            void ClearState() noexcept;

        private:
            int m_x = 0;
            int m_y = 0;
            int m_prevX = 0;
            int m_prevY = 0;
            int m_wheel = 0;
            int m_rawDeltaX = 0;
            int m_rawDeltaY = 0;
            int m_absX = 0;
            int m_absY = 0;
            bool m_absOriginSet = false;
            bool m_relativeMode = false;
        };
    }
}
