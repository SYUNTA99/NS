#pragma once

#include "NSlib/Core/NonCopyable.h"

namespace NS
{
    namespace OS
    {
        //! 作ったスレッドで COM を初期化し、壊す時に初期化を 1 回戻す
        class ComInitialization : private NonCopyable
        {
        public:
            ComInitialization() noexcept;
            ~ComInitialization();

            [[nodiscard]] bool IsValid() const noexcept
            {
                return m_initialized;
            }

        private:
            bool m_initialized = false;
        };
    }
}
