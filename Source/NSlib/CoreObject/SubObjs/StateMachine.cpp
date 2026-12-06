#include "NSlib/CoreObject/SubObjs/StateMachine.h"

#include "NSlib/Core/Assert.h"

#include <utility>

namespace NS
{
    void StateMachine::Hold(std::unique_ptr<IStateMachine> machine) noexcept
    {
        NS_ASSERT(m_machine == nullptr, "状態機械を 2 回預けた");
        NS_ASSERT(machine != nullptr, "預ける状態機械が null");
        m_machine = std::move(machine);
    }

    void StateMachine::Update(float dt)
    {
        if (m_machine == nullptr)
        {
            return;
        }
        m_machine->Step(dt);
    }
}
