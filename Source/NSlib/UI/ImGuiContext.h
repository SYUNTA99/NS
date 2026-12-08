#pragma once

#include "NSlib/Core/NonCopyable.h"

#include "NSlib/Core/Types.h"
#include <memory>

namespace NS
{
    class Window;
    class D3DDevice;
}

namespace NS
{
    namespace UI
    {
        //! ウィンドウと D3DDevice に対応する開発用 ImGui
        class ImGuiContext : public NonCopyable
        {
        public:
            struct Impl;

            ImGuiContext(Window& window, D3DDevice& device) noexcept;
            ~ImGuiContext() noexcept;

            [[nodiscard]] bool IsValid() const noexcept;

            [[nodiscard]] bool IsUsingFallback() const noexcept;

            void BeginFrame() noexcept;

            void EndFrame() noexcept;

            //! OSからのウィンドウメッセージをUI側へ転送して処理する
            [[nodiscard]] bool ForwardWndProc(void* hwnd,
                                              uint32 msg,
                                              uintptr wParam,
                                              intptr lParam) noexcept;

            [[nodiscard]] bool WantCaptureMouse() const noexcept;

            [[nodiscard]] bool WantCaptureKeyboard() const noexcept;

        private:
            std::unique_ptr<Impl> m_pImpl;
        };
    }
}
