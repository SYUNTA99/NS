#pragma once

#include "NSlib/Core/NonCopyable.h"

#include <string>
#include <string_view>
#include <utility>

namespace NS
{

    class Layer : public NonCopyable
    {
    public:
        explicit Layer(std::string name = "Layer") noexcept : m_name(std::move(name)) {}
        virtual ~Layer() = default;

        virtual void OnAttach() {}

        virtual void OnDetach() {}

        virtual void OnUpdate() {}

        virtual void OnRender() {}

        [[nodiscard]] std::string_view Name() const noexcept { return m_name; }
        [[nodiscard]] bool IsActive() const noexcept { return m_active; }
        void SetActive(bool active) noexcept { m_active = active; }

    private:
        std::string m_name;
        bool m_active = true;
    };

}
