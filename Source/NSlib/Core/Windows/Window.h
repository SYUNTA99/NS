#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/NonCopyable.h"

#include <windows.h>

#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace NS
{
    namespace OS
    {
        class Input;

        struct WindowDesc
        {
            std::string title = "NS";

            Size2D size{1920, 1080};

            bool visible = true;
        };

        class Window : public NonCopyable
        {
        public:
            //! OS のメッセージをそのまま受け取るコールバック型
            using MessageHook = std::function<void(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)>;

            explicit Window(const WindowDesc& desc);
            ~Window();

            [[nodiscard]] bool IsValid() const noexcept;

            void PollMessages() noexcept;

            [[nodiscard]] bool ShouldClose() const noexcept;

            [[nodiscard]] Size2D Size() const noexcept;

            [[nodiscard]] HWND NativeHandle() const noexcept;

            void SetTitle(std::string_view utf8Title) noexcept;

            void SetCursorVisible(bool visible) noexcept;

            [[nodiscard]] bool IsCursorVisible() const noexcept;

            void SetCursorLocked(bool locked) noexcept;

            [[nodiscard]] bool IsCursorLocked() const noexcept;

            void SetCursorLockPoint(int clientX, int clientY) noexcept;

            void RequestClose() noexcept;

            void SetResizeCallback(std::function<void(Size2D)> cb);

            void SetCloseCallback(std::function<void()> cb);

            void AttachInput(Input* input) noexcept;

            void SetMessageHook(MessageHook hook);

        private:
            static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);

            HWND m_hwnd = nullptr;
            ATOM m_classAtom = 0;
            HINSTANCE m_hInstance = nullptr;

            Size2D m_size{0, 0};
            bool m_shouldClose = false;

            std::function<void(Size2D)> m_onResize;
            std::function<void()> m_onClose;

            Input* m_input = nullptr;
            MessageHook m_messageHook;

            // false の間はクライアント領域のカーソルを消す
            bool m_cursorVisible = true;

            bool m_cursorLocked = false;
            // 一度も前に出ない窓には WM_SETFOCUS が来ない
            bool m_hasFocus = false;
            std::optional<POINT> m_lockPoint;
        };
    }
}
