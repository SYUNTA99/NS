#pragma once

#include "NSlib/CoreObject/IStateMachine.h"
#include "NSlib/CoreObject/Object.h"

#include <memory>

namespace NS
{
    class StateMachine final : public Object
    {
    public:

        void Hold(std::unique_ptr<IStateMachine> machine) noexcept;

        [[nodiscard]] IStateMachine* Machine() noexcept { return m_machine.get(); }
        [[nodiscard]] const IStateMachine* Machine() const noexcept { return m_machine.get(); }

        void Update(float dt);

        NS_REFLECT_CLASS(StateMachine, Object)

    private:
        std::unique_ptr<IStateMachine> m_machine;
    };
}
