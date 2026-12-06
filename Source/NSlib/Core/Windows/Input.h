#pragma once

#include "NSlib/Core/Windows/Gamepad.h"
#include "NSlib/Core/Windows/Keyboard.h"
#include "NSlib/Core/Windows/Mouse.h"

#include <windows.h>

namespace NS
{
    namespace OS
    {
        struct UiCaptureDesc
        {
            bool wantMouse = false;
            bool wantKeyboard = false;
            bool leftButtonToGame = false;
        };

        //! 読む側が使う機器の組。OS の入力を受ける手元の組と、プレビューが値を書く組がある
        struct InputDevices
        {
            OS::Keyboard keyboard;
            OS::Mouse mouse;
            OS::Gamepad gamepad;
        };

        //! キーボード、マウス、ゲームパッドへのアクセスを統合する入力管理クラス
        class Input
        {
        public:
            [[nodiscard]] static Input& Get() noexcept
            {
                static Input s_instance;
                return s_instance;
            }

            [[nodiscard]] OS::Keyboard& Keyboard() noexcept { return ReadDevices().keyboard; }
            [[nodiscard]] const OS::Keyboard& Keyboard() const noexcept { return ReadDevices().keyboard; }

            [[nodiscard]] OS::Mouse& Mouse() noexcept { return ReadDevices().mouse; }
            [[nodiscard]] const OS::Mouse& Mouse() const noexcept { return ReadDevices().mouse; }

            [[nodiscard]] OS::Gamepad& Gamepad() noexcept { return ReadDevices().gamepad; }
            [[nodiscard]] const OS::Gamepad& Gamepad() const noexcept { return ReadDevices().gamepad; }

            [[nodiscard]] bool SetGamepadUserIndex(int userIndex) noexcept;

            void Update() noexcept;

            void SetMouseRelativeMode(bool enabled) noexcept { m_own.mouse.SetRelativeMode(enabled); }

            void SetUiCapture(const UiCaptureDesc& desc) noexcept { m_uiCapture = desc; }

            [[nodiscard]] bool UiWantsMouse() const noexcept { return m_uiCapture.wantMouse; }

            [[nodiscard]] bool UiWantsKeyboard() const noexcept { return m_uiCapture.wantKeyboard; }

            [[nodiscard]] bool GameReceivesMouseButton(MouseButton button) const noexcept
            {
                if (!m_uiCapture.wantMouse)
                {
                    return true;
                }
                return button == MouseButton::Left && m_uiCapture.leftButtonToGame;
            }

        private:
            // OS の入力は差し込んだ間も手元の機器へ書くので、読む側を通さずに手元の機器へ触れる
            friend void DispatchWin32MessageToInput(Input& input, UINT msg, WPARAM wparam, LPARAM lparam) noexcept;
            friend class ScopedInputDevices;

            [[nodiscard]] InputDevices& ReadDevices() noexcept
            {
                if (m_given != nullptr)
                {
                    return *m_given;
                }
                return m_own;
            }
            [[nodiscard]] const InputDevices& ReadDevices() const noexcept
            {
                if (m_given != nullptr)
                {
                    return *m_given;
                }
                return m_own;
            }

            InputDevices m_own;

            UiCaptureDesc m_uiCapture{};

            // 差し込んだ機器。無い時は手元の機器を読む
            InputDevices* m_given = nullptr;

            bool m_absoluteMouseReported = false;
        };

        //! 有効期間中だけ、読む機器を渡した組にし、破棄時に前に読んでいた組へ戻す
        class ScopedInputDevices
        {
        public:
            explicit ScopedInputDevices(InputDevices& devices) noexcept : m_previous(Input::Get().m_given)
            {
                Input::Get().m_given = &devices;
            }
            ~ScopedInputDevices() { Input::Get().m_given = m_previous; }

            ScopedInputDevices(const ScopedInputDevices&) = delete;
            ScopedInputDevices& operator=(const ScopedInputDevices&) = delete;

        private:
            InputDevices* m_previous;
        };
    }
}
