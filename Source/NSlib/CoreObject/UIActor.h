#pragma once

#include "NSlib/CoreObject/Object.h"
#include "NSlib/UI/WidgetTree.h"

namespace NS
{
    namespace Gfx
    {
        struct RenderContext;
    }
}

namespace NS
{
    class Scene;

    class UIActor : public Object
    {
    public:
        UIActor() noexcept = default;
        ~UIActor() noexcept override;
        [[nodiscard]] UI::WidgetTree* Widgets() noexcept { return &m_widgets; }
        NS_REFLECT_CLASS(UIActor, Object)

        void Open(Scene& scene);

        void Close() noexcept;

        [[nodiscard]] bool IsOpen() const noexcept { return m_scene != nullptr; }

        [[nodiscard]] Scene* OwningScene() const noexcept { return m_scene; }

        virtual void OnUpdate() {}

        virtual void OnDraw(const Gfx::RenderContext& context);

        [[nodiscard]] virtual int DrawOrder() const noexcept { return 0; }

    private:
        UI::WidgetTree m_widgets;
        Scene* m_scene = nullptr;
    };
}
