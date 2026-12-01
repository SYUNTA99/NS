#pragma once

#include "NSlib/CoreObject/Object.h"

#pragma warning(push, 0)
#include "ThirdParty/nlohmann/json.hpp"
#pragma warning(pop)

namespace NS
{
    [[nodiscard]] nlohmann::json SerializeSubObjFields(const Object* comp);

    std::size_t ApplyJsonFields(Object* comp, const nlohmann::json& fields);

    [[nodiscard]] nlohmann::json SerializeReflectedFields(const void* owner, const ReflectionInfo& info);

    std::size_t ApplyReflectedFields(void* owner, const ReflectionInfo& info, const nlohmann::json& fields);
}
