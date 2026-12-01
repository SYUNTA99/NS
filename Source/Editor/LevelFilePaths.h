#pragma once

#include <string>

namespace NS
{
    namespace Ed
    {
        [[nodiscard]] std::string StartLevelName() noexcept;

        [[nodiscard]] bool EnsureScenesDirectoryExists() noexcept;
    }
}
