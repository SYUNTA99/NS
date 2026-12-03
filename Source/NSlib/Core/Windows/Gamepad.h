#pragma once

#include "NSlib/Core/Types.h"
#include "NSlib/Core/Windows/ButtonStates.h"

#include <array>
#include <cstddef>

namespace NS
{
    namespace OS
    {
        enum class GamepadButton : int
        {
            A = 0,
            B,
            X,
            Y,
            LeftShoulder,
            RightShoulder,
            Back,
            Start,
            LeftThumb,
            RightThumb,
            DPadUp,
            DPadDown,
            DPadLeft,
            DPadRight,

            Count
        };

        enum class GamepadTrigger : int
        {
            Left = 0,
            Right,

            Count
        };

        struct Stick
        {
            float x = 0.0f;
            float y = 0.0f;
        };

        struct GamepadVibration
        {
            float left = 0.0f;
            float right = 0.0f;
        };

        class Gamepad : public ButtonStates<GamepadButton, GamepadButton::A>
        {
        public:
            Gamepad() = default;
            explicit Gamepad(int userIndex) noexcept;

            [[nodiscard]] bool IsConnected() const noexcept;

            using ButtonStates::WasPressed;

            //! しきい値を超えて引いてから、ClearPresses か接続が切れるまでの間だけ真になる
            [[nodiscard]] bool WasPressed(GamepadTrigger t) const noexcept;

            void ClearPresses() noexcept;

            //! ボタンを押している・離しているにする。離れた所から押した時だけ押した瞬間になる
            void SetButton(GamepadButton button, bool held) noexcept;

            //! しきい値で切った後の 0〜1 の値を受ける。0 から引いた時だけ押した瞬間になる
            void SetTrigger(GamepadTrigger trigger, float value) noexcept;

            //! 不感帯で切った後の -1〜1 の値を受ける
            void SetLeftStick(Stick stick) noexcept;

            [[nodiscard]] Stick LeftStick() const noexcept;

            [[nodiscard]] Stick RightStick() const noexcept;

            [[nodiscard]] float LeftTrigger() const noexcept;

            [[nodiscard]] float RightTrigger() const noexcept;

            [[nodiscard]] int UserIndex() const noexcept;

            [[nodiscard]] bool SetVibration(float left, float right) noexcept;

            [[nodiscard]] GamepadVibration Vibration() const noexcept;

            //! 更新を待たずに実機の振動を止める
            void StopVibration() noexcept;

            //! 入力を更新し、前回の更新後に指定されなかった振動を止める
            void Update() noexcept;

        private:
            int m_userIndex = 0;
            bool m_connected = false;
            std::array<bool, static_cast<std::size_t>(GamepadTrigger::Count)> m_triggerPressed{};
            Stick m_leftStick{};
            Stick m_rightStick{};
            float m_leftTrigger = 0.0f;
            float m_rightTrigger = 0.0f;
            GamepadVibration m_vibration{};
            bool m_vibrationWritten = false; // 前の Update の後に振動が書かれたか
            // 実機へ最後に送った速さ
            uint16 m_sentLeftMotor = 0;
            uint16 m_sentRightMotor = 0;
        };
    }
}
