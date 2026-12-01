#pragma once

#include "Editor/Undo/ICommand.h"

#include <memory>
#include <vector>

namespace NS
{
    namespace Ed
    {
        class CompositeCommand final : public ICommand
        {
        public:
            explicit CompositeCommand(std::vector<std::unique_ptr<ICommand>> commands) noexcept;

            void Do() noexcept override;
            void Undo() noexcept override;

            [[nodiscard]] std::size_t EstimatedBytes() const noexcept override;
            void ReleaseHeldActors() noexcept override;
            [[nodiscard]] bool ChangesScene() const noexcept override;

        private:
            std::vector<std::unique_ptr<ICommand>> m_commands;
        };

        [[nodiscard]] std::unique_ptr<ICommand> MakeUndoUnit(std::vector<std::unique_ptr<ICommand>> commands);
    }
}
