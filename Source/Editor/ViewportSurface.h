#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/NonCopyable.h"

#include <memory>
#include <optional>

struct ImVec2;

namespace NS
{
    namespace Gfx
    {
        class D3DRenderTarget;
    }
}

namespace NS
{
    struct SceneView;
    struct CameraPose;
}

namespace NS
{
    namespace Ed
    {
        class ViewportSurface : public NonCopyable
        {
        public:
            // D3DRenderTarget の完全型が必要なため、構築と破棄は .cpp で定義する
            ViewportSurface();
            ~ViewportSurface();

            void SetInitialSize(const Size2D& size) noexcept { m_size = size; }

            void SetFixedAspect(float aspect) noexcept { m_fixedAspect = aspect; }

            //! フレーム先頭で可視状態と焦点を false にする
            void ResetVisibility() noexcept
            {
                m_visible = false;
                m_focused = false;
                m_tabClicked = false;
            }

            [[nodiscard]] bool BeginView(const char* windowName,
                                         ImVec2& outMin,
                                         ImVec2& outMax,
                                         bool& outHovered) noexcept;

            void EndView() noexcept;

            [[nodiscard]] std::optional<SceneView> CollectView(std::optional<CameraPose> pose) noexcept;

            [[nodiscard]] std::optional<SceneView> CurrentView(std::optional<CameraPose> pose) const noexcept;

            //! 描画先を破棄する
            void Release() noexcept;

            [[nodiscard]] bool IsVisible() const noexcept { return m_visible; }

            [[nodiscard]] bool IsFocused() const noexcept { return m_focused; }

            [[nodiscard]] bool WasTabClicked() const noexcept { return m_tabClicked; }

        private:
            std::unique_ptr<Gfx::D3DRenderTarget> m_target;
            Size2D m_size{0, 0};
            float m_fixedAspect = 0.0f;
            bool m_visible = false;
            bool m_focused = false;
            bool m_tabPressed = false;
            bool m_tabClicked = false;
        };
    }
}
