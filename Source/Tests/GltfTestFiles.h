#pragma once

#include "NSlib/Core/Geometry/GltfParser.h"
#include "NSlib/Core/Windows/Filesystem.h"

#include <type_traits>

namespace NS::Test
{
    template <class Parse>
    [[nodiscard]] auto ParseGltfFile(std::string_view path, Parse parse)
        -> std::invoke_result_t<Parse, const GltfFileDesc&>
    {
        using OS::FileSystem;
        const auto bytes = FileSystem::ReadAllBytes(path);
        if (!bytes)
        {
            return {};
        }
        const std::string directory = FileSystem::ParentDirectory(path);
        return parse(GltfFileDesc{
            *bytes, path, directory, [](std::string_view bufferPath) { return FileSystem::ReadAllBytes(bufferPath); },
        });
    }
}
