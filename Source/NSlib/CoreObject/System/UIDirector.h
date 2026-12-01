#pragma once

#include "NSlib/Core/NonCopyable.h"
#include "NSlib/UI/UICanvas.h"

#include <vector>

namespace NS
{
    namespace Gfx
    {
        struct RenderContext;
    }
}

namespace NS
{
    class UIActor;

    //! 開いている画面を束ね、固定フレームごとに動かし、描く順に描く
    class UIDirector final : public NonCopyable
    {
    public:
        void Add(UIActor& screen);
        void Remove(UIActor& screen) noexcept;

        void Update();

        [[nodiscard]] std::vector<UIActor*> DrawOrdered() const;

        void Draw(const Gfx::RenderContext& context);

        [[nodiscard]] const UI::UICanvas& Canvas() const noexcept { return m_canvas; }

    private:
        std::vector<UIActor*> m_screens;
        UI::UICanvas m_canvas{};
    };
}
