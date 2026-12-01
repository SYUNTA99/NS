#pragma once

#include "NSlib/Core/NonCopyable.h"

namespace NS
{
    namespace Ed
    {
        //! フレーム統計と、溜めた警告とエラーのログを出すコンソールパネル
        class ConsolePanel : public NonCopyable
        {
        public:
            void Render() noexcept;
        };
    }
}
