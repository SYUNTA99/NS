#pragma once

#include "NSlib/Core/NonCopyable.h"

#include <cstddef>

namespace NS
{
    namespace Ed
    {
        class ICommand : public NonCopyable
        {
        public:
            virtual ~ICommand() = default;

            virtual void Do() noexcept = 0;
            virtual void Undo() noexcept = 0;

            [[nodiscard]] virtual std::size_t EstimatedBytes() const noexcept = 0;

            //! シーンから外して持っているアクターを、OnEndPlay を呼んでから解放する
            virtual void ReleaseHeldActors() noexcept {}

            [[nodiscard]] virtual bool ChangesScene() const noexcept { return true; }

        protected:
            ICommand() = default;
        };
    }
}
