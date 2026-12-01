#pragma once

#pragma warning(push, 0)
#include "ThirdParty/nlohmann/json.hpp"
#pragma warning(pop)

#include <string_view>

namespace NS
{
    class Scene;

    struct ActorInitInfo
    {
        const nlohmann::json* placement = nullptr;
        Scene* scene = nullptr;
        std::string_view actorFile;
    };

}
