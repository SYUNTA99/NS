#pragma once

#include "NSlib/Core/Windows/Gamepad.h"
#include "NSlib/Core/Windows/InputReader.h"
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

            void BeginNeutral() noexcept;

            void EndNeutral() noexcept;

            [[nodiscard]] bool IsNeutral() const noexcept { return m_neutralDepth > 0; }

            [[nodiscard]] PressCounts CurrentPressCounts() const noexcept;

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
            // OS の入力は中立の間も手元の機器へ書くので、読む側を通さずに手元の機器へ触れる
            friend void DispatchWin32MessageToInput(Input& input, UINT msg, WPARAM wparam, LPARAM lparam) noexcept;

            struct Devices
            {
                OS::Keyboard keyboard;
                OS::Mouse mouse;
                OS::Gamepad gamepad;
            };

            [[nodiscard]] Devices& ReadDevices() noexcept
            {
                if (IsNeutral())
                {
                    return m_neutral;
                }
                return m_own;
            }
            [[nodiscard]] const Devices& ReadDevices() const noexcept
            {
                if (IsNeutral())
                {
                    return m_neutral;
                }
                return m_own;
            }

            Devices m_own;

            UiCaptureDesc m_uiCapture{};

            Devices m_neutral;
            int m_neutralDepth = 0;

            bool m_absoluteMouseReported = false;
        };

        //! 有効期間中だけ入力を中立にし、破棄時に元へ戻す
        class ScopedNeutralInput
        {
        public:
            ScopedNeutralInput() noexcept { Input::Get().BeginNeutral(); }
            ~ScopedNeutralInput() { Input::Get().EndNeutral(); }

            ScopedNeutralInput(const ScopedNeutralInput&) = delete;
            ScopedNeutralInput& operator=(const ScopedNeutralInput&) = delete;
        };
    }
}
