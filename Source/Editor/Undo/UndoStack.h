#pragma once

#include "Editor/Undo/ICommand.h"
#include "NSlib/Core/NonCopyable.h"

#include "NSlib/Core/Types.h"
#include <deque>
#include <memory>

namespace NS
{
    namespace Ed
    {
        class UndoStack : public NonCopyable
        {
        public:
            static constexpr std::size_t k_MaxOps = 200;
            static constexpr std::size_t k_MaxBytes = 50ull * 1024ull * 1024ull;

            UndoStack() = default;
            ~UndoStack() = default;

            void Push(std::unique_ptr<ICommand> cmd) noexcept;

            void Record(std::unique_ptr<ICommand> cmd) noexcept;

            bool Undo() noexcept;
            bool Redo() noexcept;
            void Clear() noexcept;

            //! 全部のコマンドが持つアクターを解放し、コマンドは前後の JSON だけで残す
            void ReleaseHeldActors() noexcept;

            [[nodiscard]] bool NextUndoChangesScene() const noexcept { return !m_undo.empty() && m_undo.back()->ChangesScene(); }
            [[nodiscard]] bool NextRedoChangesScene() const noexcept { return !m_redo.empty() && m_redo.back()->ChangesScene(); }

            [[nodiscard]] std::size_t UndoSize() const noexcept { return m_undo.size(); }
            [[nodiscard]] std::size_t RedoSize() const noexcept { return m_redo.size(); }

        private:
            std::deque<std::unique_ptr<ICommand>> m_undo;
            std::deque<std::unique_ptr<ICommand>> m_redo;
            std::size_t m_undoBytes = 0;

            void PushRecorded(std::unique_ptr<ICommand> cmd) noexcept;
            void TrimOldest() noexcept;
        };
    }
}
